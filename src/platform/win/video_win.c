#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#ifdef RGB
#undef RGB
#endif
#include "core/video.h"
#include "core/store.h"
#include "ui/gfx.h"
#include "ui/format_hud.h"
#include "../tools/hdrpipe/hdrpipe.h"
#include <dlfcn.h>
#include <SDL2/SDL.h>
#include <SDL2/SDL_syswm.h>
#include <mpv/client.h>
#include <mpv/render.h>
#include <mpv/render_gl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

/* ---- Rust hdrpipe.dll integration ---- */
static const hdrpipe_api *g_hp;
static void *g_hp_ctx;
static int g_hp_tried;
static hdrpipe_display_info g_disp;
static hdrpipe_input g_in;
static hdrpipe_plan g_plan;
static int g_plan_valid;
static int g_dv_error_seen;
static int g_dv_mode_override = -1; /* -1 = read from store("winDvMode") */
static char g_last_vf_dv[32];       /* tracks whether we applied @sbdv:format=dolbyvision=no */
static char g_last_badge[128];
static char g_last_detail[160];
static Uint32 g_loaded_at_ms;
static Uint32 g_last_eval_ms;
static Uint32 g_last_disp_ms;

/* ---- Win32 child HWND for vo=gpu-next native HDR10 PQ swapchain ---- */
static SDL_Window *g_sdl_win;
static HWND g_parent_hwnd;
static HWND g_child_hwnd;
static int g_child_registered;
static int g_vo_gpu_next; /* 1 when g_mpv runs vo=gpu-next, 0 when vo=libmpv */
static int g_vo_gpu_api_active; /* HDRPIPE_GPU_D3D11 or HDRPIPE_GPU_VULKAN */
static int g_vo_fallback_stage; /* 0 = primary, 1 = retried vulkan, 2 = retried libmpv */
static int g_vo_init_failed;    /* latched from mpv log when vo/gpu-next fails to init */
static int g_vo_dv5_upgraded;   /* 1 after auto-upgrading SDR DV Profile 5 to vo=gpu-next */
static int g_track_dv_profile;  /* dolby-vision-profile from selected video track in track-list */
static int g_vparam_dv_profile; /* dolby-vision-profile from video-params (if exposed) */
static char g_last_url[2048];

/* ---- libmpv core state ---- */
static mpv_handle *g_mpv;
static mpv_render_context *g_mpv_gl;
static GLuint g_mpv_fbo, g_mpv_tex;
static int g_mpv_fbo_w, g_mpv_fbo_h;
static int g_sw = 1280, g_sh = 720;

static volatile int g_redraw;
static int g_has_frame;
static int g_active, g_loading, g_has_media, g_playing, g_paused, g_buffering, g_ended, g_error;
static int g_settling, g_rate_refused, g_start_silent;
static double g_pos, g_dur, g_cache, g_fps;
static int g_w, g_h, g_raw_w, g_raw_h;
static char g_err[256];
static char g_hdr[32];

static float wx = 0, wy = 0, ww = SB_W, wh = SB_H;
static int crop_on; static float cx, cy, cw, ch; /* (to a fraction of a pixel: video_plane_step) */

static float vol = 100.0f, volTo = 100.0f, volStep = 0.0f;
static Uint32 lastPumpMs = 0;

#define MAX_TRACKS 32
static VidTrack g_audios[MAX_TRACKS], g_subs[MAX_TRACKS];
static int g_n_audio, g_n_sub, g_audio_cur, g_sub_cur = -1;
static int g_audio_ids[MAX_TRACKS], g_sub_ids[MAX_TRACKS];
static double g_sub_delay;
static double g_aud_delay; /* the sound moved against the picture, seconds (+ later) */

/* ---- Property observation reply_userdata IDs ---- */
enum {
  OBS_TIME_POS = 1,
  OBS_DURATION = 2,
  OBS_CACHE_DUR = 3,
  OBS_PAUSE = 4,
  OBS_PAUSED_CACHE = 5,
  OBS_DWIDTH = 6,
  OBS_DHEIGHT = 7,
  OBS_RAW_W = 8,
  OBS_RAW_H = 9,
  OBS_FPS = 10,
  OBS_SEEKING = 11,
  OBS_VIDEO_PARAMS = 12,
  OBS_VIDEO_OUT_PARAMS = 13,
  OBS_HWDEC_CURRENT = 14,
  OBS_TRACK_LIST = 15,
  OBS_DEC_DROPS = 16,
  OBS_FRAME_DROPS = 17,
  OBS_VIDEO_CODEC = 18,
  OBS_AUDIO_CODEC_NAME = 19,
  OBS_AUDIO_PARAMS = 20,
  OBS_AUDIO_OUT_PARAMS = 21,
  OBS_CURRENT_AO = 22,
  OBS_EOF = 23
};

static FormatRawInput g_hud_in;
static int g_hud_dirty;

static void hud_push_snapshot(Uint32 now_ms) {
  g_hud_in.dv_profile = g_in.dv_profile;
  snprintf(g_hud_in.el_type, sizeof g_hud_in.el_type, "%s", g_in.el_type);
  snprintf(g_hud_in.colormatrix, sizeof g_hud_in.colormatrix, "%s", g_in.colormatrix);
  snprintf(g_hud_in.primaries, sizeof g_hud_in.primaries, "%s", g_in.primaries);
  snprintf(g_hud_in.gamma, sizeof g_hud_in.gamma, "%s", g_in.gamma);
  snprintf(g_hud_in.out_gamma, sizeof g_hud_in.out_gamma, "%s", g_in.out_gamma);
  g_hud_in.has_hdr10_plus = g_in.has_hdr10_plus;
  g_hud_in.vf_strip_dv = g_plan_valid ? g_plan.vf_strip_dv : 0;
  g_hud_in.hdr_display = g_disp.hdr_enabled;
  g_hud_in.width = g_in.width > 0 ? g_in.width : g_w;
  g_hud_in.height = g_in.height > 0 ? g_in.height : g_h;
  format_hud_notify_change(&g_hud_in, now_ms);
}

static void parse_audio_params_node(const mpv_node *node, int is_out) {
  if (!node || node->format != MPV_FORMAT_NODE_MAP || !node->u.list) return;
  for (int i = 0; i < node->u.list->num; i++) {
    const char *k = node->u.list->keys[i];
    const mpv_node *v = &node->u.list->values[i];
    if (!k || !v) continue;
    if (!strcmp(k, "format") && v->format == MPV_FORMAT_STRING) {
      if (is_out) snprintf(g_hud_in.audio_out_fmt, sizeof g_hud_in.audio_out_fmt, "%s", v->u.string);
      else snprintf(g_hud_in.audio_format, sizeof g_hud_in.audio_format, "%s", v->u.string);
    } else if (!strcmp(k, "channel-count") && v->format == MPV_FORMAT_INT64 && !is_out) {
      g_hud_in.audio_channels = (int)v->u.int64;
    }
  }
}

static const hdrpipe_api *hp_load(void) {
  if (g_hp_tried) return g_hp;
  g_hp_tried = 1;
  const char *names[] = { "libhdrpipe.dll", "hdrpipe.dll", "build\\win\\libhdrpipe.dll" };
  void *h = NULL;
  for (int i = 0; i < 3 && !h; i++) h = dlopen(names[i], RTLD_NOW);
  if (!h) {
    fprintf(stderr, "[hdrpipe] libhdrpipe.dll not loaded (%s); using built-in defaults\n", dlerror());
    return NULL;
  }
  hdrpipe_get_fn g = (hdrpipe_get_fn)dlsym(h, "hdrpipe_get");
  const hdrpipe_api *api = g ? g() : NULL;
  if (!api || !api->api || api->api() != HDRPIPE_API_VERSION) {
    fprintf(stderr, "[hdrpipe] ABI mismatch\n");
    return NULL;
  }
  g_hp = api;
  g_hp_ctx = api->create ? api->create() : NULL;
  fprintf(stderr, "[hdrpipe] loaded v%s (api %d)\n", api->version ? api->version() : "?", api->api());
  return g_hp;
}

static void refresh_display_info(int force) {
  Uint32 now = SDL_GetTicks();
  if (!force && g_last_disp_ms && now - g_last_disp_ms < 4000) return;
  g_last_disp_ms = now;
  const hdrpipe_api *hp = hp_load();
  if (hp && hp->query_display) {
    hdrpipe_display_info d;
    memset(&d, 0, sizeof d);
    if (hp->query_display(g_parent_hwnd, &d) == 0) {
      int changed = (d.hdr_enabled != g_disp.hdr_enabled ||
                     d.hdr_supported != g_disp.hdr_supported ||
                     d.bits_per_channel != g_disp.bits_per_channel);
      g_disp = d;
      if (changed) {
        fprintf(stderr, "[hdrpipe] display '%s': hdr_sup=%d hdr_on=%d wcg=%d bpc=%d sdr_white=%d nits\n",
                g_disp.monitor_name, g_disp.hdr_supported, g_disp.hdr_enabled,
                g_disp.wcg_enabled, g_disp.bits_per_channel, g_disp.sdr_white_nits);
      }
    }
  } else {
    g_disp.bits_per_channel = 8;
    g_disp.sdr_white_nits = 80;
  }
}

/* ---- User setting helpers ---- */
static int cfg_dv_mode(void) {
  if (g_dv_mode_override >= 0) return g_dv_mode_override;
  const char *env = getenv("SB_DV_MODE");
  if (env && *env) {
    if (!strcasecmp(env, "hdr10")) return HDRPIPE_DV_FORCE_HDR10;
    if (!strcasecmp(env, "sw")) return HDRPIPE_DV_FORCE_SW;
    return HDRPIPE_DV_AUTO;
  }
  const char *m = store_get("winDvMode", "auto");
  if (!strcmp(m, "hdr10")) return HDRPIPE_DV_FORCE_HDR10;
  if (!strcmp(m, "sw")) return HDRPIPE_DV_FORCE_SW;
  return HDRPIPE_DV_AUTO;
}

static int cfg_render_mode(void) {
  const char *env = getenv("SB_RENDER_MODE");
  if (env && *env) {
    if (!strcasecmp(env, "gpu-next") || !strcasecmp(env, "hdr")) return HDRPIPE_RENDER_GPU_NEXT;
    if (!strcasecmp(env, "libmpv") || !strcasecmp(env, "angle")) return HDRPIPE_RENDER_LIBMPV;
    return HDRPIPE_RENDER_AUTO;
  }
  const char *m = store_get("winRenderMode", "auto");
  if (!strcmp(m, "gpu-next")) return HDRPIPE_RENDER_GPU_NEXT;
  if (!strcmp(m, "libmpv")) return HDRPIPE_RENDER_LIBMPV;
  return HDRPIPE_RENDER_AUTO;
}

static int cfg_gpu_api(void) {
  const char *env = getenv("SB_GPU_API");
  if (env && *env) {
    if (!strcasecmp(env, "vulkan") || !strcasecmp(env, "vk")) return HDRPIPE_GPU_VULKAN;
    return HDRPIPE_GPU_D3D11;
  }
  const char *m = store_get("winGpuApi", "d3d11");
  return !strcmp(m, "vulkan") ? HDRPIPE_GPU_VULKAN : HDRPIPE_GPU_D3D11;
}

static int cfg_hwdec_pref(void) {
  const char *env = getenv("SB_HWDEC");
  if (!env || !*env) env = getenv("NUVIO_HWDEC");
  if (env && *env) {
    if (!strcmp(env, "no")) return 2;
    if (strstr(env, "cuda") || strstr(env, "nvdec")) return 1;
    return 0;
  }
  const char *m = store_get("winHwdec", "copy");
  if (!strcmp(m, "cuda")) return 1;
  if (!strcmp(m, "sw")) return 2;
  return 0;
}

static int cfg_dv7_mitigation(void) {
  const char *env = getenv("SB_DV7_EL_MIT");
  if (env && *env) return atoi(env) != 0;
  return strcmp(store_get("winDvElMit", "true"), "false") != 0;
}

static int want_gpu_next_now(void) {
  /* Never open a child HWND for background silent Home trailers */
  if (g_start_silent) return 0;
  if (!g_parent_hwnd) return 0;
  int rm = cfg_render_mode();
  if (rm == HDRPIPE_RENDER_GPU_NEXT) return 1;
  if (rm == HDRPIPE_RENDER_LIBMPV) return 0;
  /* auto: only switch to native gpu-next child HWND when Windows HDR is active */
  return g_disp.hdr_enabled != 0;
}

/* ---- Child HWND for vo=gpu-next ---- */
static void ov_release(void);
static void ov_ensure(void);
static void ov_on_resize(uint32_t w, uint32_t h);
static Uint32 g_ov_hud_until;

static LRESULT CALLBACK mpv_child_wndproc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
  switch (msg) {
    case WM_KEYDOWN:
    case WM_KEYUP:
    case WM_SYSKEYDOWN:
    case WM_SYSKEYUP:
    case WM_CHAR:
      if (g_parent_hwnd) {
        PostMessageW(g_parent_hwnd, msg, wParam, lParam);
        return 0;
      }
      break;
    case WM_LBUTTONDOWN:
    case WM_RBUTTONDOWN:
      if (g_parent_hwnd) SetFocus(g_parent_hwnd);
      break;
    case WM_ERASEBKGND:
      return 1;
    default:
      break;
  }
  return DefWindowProcW(hwnd, msg, wParam, lParam);
}

static HWND ensure_child_hwnd(void) {
  if (!g_parent_hwnd) return NULL;
  if (g_child_hwnd && IsWindow(g_child_hwnd)) return g_child_hwnd;
  const wchar_t *cls = L"StremioOriginMpvHdrChild";
  if (!g_child_registered) {
    WNDCLASSW wc;
    memset(&wc, 0, sizeof wc);
    wc.lpfnWndProc = mpv_child_wndproc;
    wc.hInstance = GetModuleHandleW(NULL);
    wc.lpszClassName = cls;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
    RegisterClassW(&wc);
    g_child_registered = 1;
  }
  RECT rc;
  GetClientRect(g_parent_hwnd, &rc);
  int cw_ = rc.right - rc.left;
  int ch_ = rc.bottom - rc.top;
  if (cw_ < 16) cw_ = 1280;
  if (ch_ < 16) ch_ = 720;
  g_child_hwnd = CreateWindowExW(
      0, cls, L"",
      WS_CHILD | WS_CLIPSIBLINGS | WS_CLIPCHILDREN,
      0, 0, cw_, ch_,
      g_parent_hwnd, NULL, GetModuleHandleW(NULL), NULL);
  if (g_child_hwnd) {
    fprintf(stderr, "[video] created gpu-next child HWND %p (%dx%d)\n", (void *)g_child_hwnd, cw_, ch_);
  }
  return g_child_hwnd;
}

void video_win_set_window_handle(void *sdlWindow) {
  g_sdl_win = (SDL_Window *)sdlWindow;
  if (!g_sdl_win) {
    g_parent_hwnd = NULL;
    return;
  }
  SDL_SysWMinfo wm;
  SDL_VERSION(&wm.version);
  if (SDL_GetWindowWMInfo(g_sdl_win, &wm) && wm.subsystem == SDL_SYSWM_WINDOWS) {
    g_parent_hwnd = wm.info.win.window;
    refresh_display_info(1);
  }
}

void video_win_sync_bounds(void) {
  if (!g_parent_hwnd || !g_child_hwnd || !IsWindow(g_child_hwnd)) return;
  RECT rc;
  if (!GetClientRect(g_parent_hwnd, &rc)) return;
  int w = rc.right - rc.left;
  int h = rc.bottom - rc.top;
  if (w > 0 && h > 0) {
    SetWindowPos(g_child_hwnd, HWND_TOP, 0, 0, w, h,
                 SWP_NOACTIVATE | (g_active && g_vo_gpu_next ? SWP_SHOWWINDOW : SWP_HIDEWINDOW));
    ov_on_resize((uint32_t)w, (uint32_t)h);
  }
  refresh_display_info(0);
}

static void show_child_hwnd(int vis) {
  if (!g_child_hwnd || !IsWindow(g_child_hwnd)) return;
  if (vis) {
    video_win_sync_bounds();
    ShowWindow(g_child_hwnd, SW_SHOWNA);
  } else {
    ShowWindow(g_child_hwnd, SW_HIDE);
  }
}

/* ---- Subtitle styling ---- */
static int parse_rgb_hex(const char *s, int *r, int *g, int *b) {
  if (!s || !*s) return 0;
  if (*s == '#') s++;
  unsigned v = 0;
  if (sscanf(s, "%6x", &v) != 1) return 0;
  *r = (int)((v >> 16) & 0xFF);
  *g = (int)((v >> 8) & 0xFF);
  *b = (int)(v & 0xFF);
  return 1;
}

/* the audio menu's Delay: libmpv moves the sound itself, at once (the TV has to send the file through its converter) */
void video_win_audio_delay(double s) {
  if (s == g_aud_delay) return;
  g_aud_delay = s;
  if (g_mpv) mpv_set_property_async(g_mpv, 0, "audio-delay", MPV_FORMAT_DOUBLE, &g_aud_delay);
  fprintf(stderr, "[audio] delay %+.2f s\n", s);
}

void video_win_sub_style(double delaySec) {
  g_sub_delay = delaySec;
  if (!g_mpv) return;
  static const int SUB_SZ[] = { 72, 80, 100, 120, 140, 160, 180, 200, 225, 250, 300 };
  int si = atoi(store_get("subtitleSize", "2"));
  if (si < 0 || si > 10) si = 2;
  double fsz = 42.0 * (double)SUB_SZ[si] / 100.0;
  if (fsz < 20.0) fsz = 20.0;
  if (fsz > 150.0) fsz = 150.0;
  mpv_set_property_async(g_mpv, 0, "sub-font-size", MPV_FORMAT_DOUBLE, &fsz);

  int bright = atoi(store_get("subsBright", "100"));
  if (bright < 20) bright = 20;
  if (bright > 100) bright = 100;
  int r = 255, g = 255, b = 255;
  parse_rgb_hex(store_get("subsColor", "#ffffff"), &r, &g, &b);
  r = r * bright / 100; g = g * bright / 100; b = b * bright / 100;
  char col[16];
  snprintf(col, sizeof col, "#FF%02X%02X%02X", r, g, b);
  mpv_set_property_string(g_mpv, "sub-color", col);

  const char *bg = store_get("subsBgStyle", "0");
  const char *backCol = !strcmp(bg, "1") ? "#FF000000" : !strcmp(bg, ".6") ? "#99000000" : "#00000000";
  mpv_set_property_string(g_mpv, "sub-back-color", backCol);

  const char *ol = store_get("subsOutlineColor", "#000000");
  if (!strcmp(ol, "none")) {
    double bz = 0.0;
    mpv_set_property_async(g_mpv, 0, "sub-border-size", MPV_FORMAT_DOUBLE, &bz);
  } else {
    int or_ = 0, og = 0, ob = 0;
    parse_rgb_hex(ol, &or_, &og, &ob);
    or_ = or_ * bright / 100; og = og * bright / 100; ob = ob * bright / 100;
    char bcol[16];
    snprintf(bcol, sizeof bcol, "#FF%02X%02X%02X", or_, og, ob);
    double bz = 2.5;
    mpv_set_property_string(g_mpv, "sub-border-color", bcol);
    mpv_set_property_async(g_mpv, 0, "sub-border-size", MPV_FORMAT_DOUBLE, &bz);
  }

  const char *sh = store_get("subsShadow", "medium");
  double so = !strcmp(sh, "off") ? 0.0 : !strcmp(sh, "light") ? 1.0 : !strcmp(sh, "strong") ? 3.5 : 2.0;
  mpv_set_property_async(g_mpv, 0, "sub-shadow-offset", MPV_FORMAT_DOUBLE, &so);

  int pct = atoi(store_get("subsPosPct", "8"));
  if (pct < 0) pct = 0;
  if (pct > 50) pct = 50;
  double pos = (double)(100 - pct);
  mpv_set_property_async(g_mpv, 0, "sub-pos", MPV_FORMAT_DOUBLE, &pos);

  mpv_set_property_async(g_mpv, 0, "sub-delay", MPV_FORMAT_DOUBLE, &g_sub_delay);

  const char *bold = store_get("subsBold", "false");
  mpv_set_property_string(g_mpv, "sub-bold", (!strcmp(bold, "true") || !strcmp(bold, "1")) ? "yes" : "no");
}

static void *mpv_gl_get_proc(void *ctx, const char *name) {
  (void)ctx;
  return SDL_GL_GetProcAddress(name);
}

static void mpv_on_render_update(void *ctx) {
  (void)ctx;
  g_redraw = 1;
}

/* ---- Property parsing helpers ---- */
static void copy_str(char *dst, size_t cap, const char *src) {
  if (!dst || cap == 0) return;
  if (!src) { dst[0] = 0; return; }
  snprintf(dst, cap, "%s", src);
}

static void parse_video_params_node(const mpv_node *node) {
  if (!node || node->format != MPV_FORMAT_NODE_MAP || !node->u.list) return;
  g_in.has_hdr10_plus = 0;
  g_vparam_dv_profile = 0;
  g_in.el_type[0] = 0;
  for (int i = 0; i < node->u.list->num; i++) {
    const char *k = node->u.list->keys[i];
    const mpv_node *v = &node->u.list->values[i];
    if (!k || !v) continue;
    if (!strcmp(k, "primaries") && v->format == MPV_FORMAT_STRING) copy_str(g_in.primaries, sizeof g_in.primaries, v->u.string);
    else if (!strcmp(k, "gamma") && v->format == MPV_FORMAT_STRING) copy_str(g_in.gamma, sizeof g_in.gamma, v->u.string);
    else if (!strcmp(k, "colormatrix") && v->format == MPV_FORMAT_STRING) copy_str(g_in.colormatrix, sizeof g_in.colormatrix, v->u.string);
    else if (!strcmp(k, "pixelformat") && v->format == MPV_FORMAT_STRING) copy_str(g_in.pixelformat, sizeof g_in.pixelformat, v->u.string);
    else if (!strcmp(k, "hw-pixelformat") && v->format == MPV_FORMAT_STRING) copy_str(g_in.hw_pixelformat, sizeof g_in.hw_pixelformat, v->u.string);
    else if (!strcmp(k, "sig-peak") && v->format == MPV_FORMAT_DOUBLE) g_in.sig_peak = v->u.double_;
    else if (!strcmp(k, "max-luma") && v->format == MPV_FORMAT_DOUBLE) g_in.max_luma = v->u.double_;
    else if (!strcmp(k, "w") && v->format == MPV_FORMAT_INT64) { g_raw_w = (int)v->u.int64; g_in.width = g_raw_w; }
    else if (!strcmp(k, "h") && v->format == MPV_FORMAT_INT64) { g_raw_h = (int)v->u.int64; g_in.height = g_raw_h; }
    else if ((!strcmp(k, "dolby-vision-profile") || !strcmp(k, "dv-profile")) && v->format == MPV_FORMAT_INT64) {
      g_vparam_dv_profile = (int)v->u.int64;
    } else if (!strcmp(k, "el-type") && v->format == MPV_FORMAT_STRING) {
      copy_str(g_in.el_type, sizeof g_in.el_type, v->u.string);
    } else if (!strcmp(k, "dv-el") && v->format == MPV_FORMAT_FLAG && v->u.flag) {
      g_in.has_dv_el_track = 1;
    } else if ((!strcmp(k, "scene-max-r") || !strcmp(k, "scene-max-g") || !strcmp(k, "scene-max-b") ||
                !strcmp(k, "hdr10-plus") || !strcmp(k, "st2094-40")) &&
               ((v->format == MPV_FORMAT_DOUBLE && v->u.double_ > 0.0) ||
                (v->format == MPV_FORMAT_FLAG && v->u.flag) ||
                (v->format == MPV_FORMAT_INT64 && v->u.int64 > 0))) {
      g_in.has_hdr10_plus = 1;
    }
  }
  g_in.dv_profile = g_vparam_dv_profile > 0 ? g_vparam_dv_profile : g_track_dv_profile;
}

static void parse_video_out_params_node(const mpv_node *node) {
  if (!node || node->format != MPV_FORMAT_NODE_MAP || !node->u.list) return;
  for (int i = 0; i < node->u.list->num; i++) {
    const char *k = node->u.list->keys[i];
    const mpv_node *v = &node->u.list->values[i];
    if (!k || !v) continue;
    if (!strcmp(k, "primaries") && v->format == MPV_FORMAT_STRING) copy_str(g_in.out_primaries, sizeof g_in.out_primaries, v->u.string);
    else if (!strcmp(k, "gamma") && v->format == MPV_FORMAT_STRING) copy_str(g_in.out_gamma, sizeof g_in.out_gamma, v->u.string);
  }
}

static void parse_track_list_node(const mpv_node *tl) {
  g_n_audio = 0;
  g_n_sub = 0;
  g_audio_cur = 0;
  g_sub_cur = -1;
  int video_tracks = 0;
  int has_el = 0;
  if (!tl || tl->format != MPV_FORMAT_NODE_ARRAY || !tl->u.list) return;
  for (int i = 0; i < tl->u.list->num; i++) {
    mpv_node *it = &tl->u.list->values[i];
    if (it->format != MPV_FORMAT_NODE_MAP || !it->u.list) continue;
    const char *type = "", *lang = "", *title = "", *codec = "", *cdesc = "";
    int64_t tid = 0;
    int sel = 0, forced = 0, chn = 2, dv_prof = 0;
    for (int j = 0; j < it->u.list->num; j++) {
      const char *k = it->u.list->keys[j];
      mpv_node *v = &it->u.list->values[j];
      if (!strcmp(k, "type") && v->format == MPV_FORMAT_STRING) type = v->u.string;
      else if (!strcmp(k, "lang") && v->format == MPV_FORMAT_STRING) lang = v->u.string;
      else if (!strcmp(k, "title") && v->format == MPV_FORMAT_STRING) title = v->u.string;
      else if (!strcmp(k, "codec") && v->format == MPV_FORMAT_STRING) codec = v->u.string;
      else if (!strcmp(k, "codec-desc") && v->format == MPV_FORMAT_STRING) cdesc = v->u.string;
      else if (!strcmp(k, "id") && v->format == MPV_FORMAT_INT64) tid = v->u.int64;
      else if (!strcmp(k, "selected") && v->format == MPV_FORMAT_FLAG) sel = v->u.flag;
      else if (!strcmp(k, "forced") && v->format == MPV_FORMAT_FLAG) forced = v->u.flag;
      else if ((!strcmp(k, "dolby-vision-profile") || !strcmp(k, "dv-profile") || !strcmp(k, "dolbyvision-profile")) && v->format == MPV_FORMAT_INT64) {
        dv_prof = (int)v->u.int64;
      } else if (!strcmp(k, "demux-channels") && v->format == MPV_FORMAT_STRING) {
        int c = atoi(v->u.string);
        if (c > 0) chn = c;
      } else if (!strcmp(k, "demux-channel-count") && v->format == MPV_FORMAT_INT64 && v->u.int64 > 0) {
        chn = (int)v->u.int64;
      }
    }
    if (!strcmp(type, "video")) {
      video_tracks++;
      if (sel && dv_prof > 0) {
        g_track_dv_profile = dv_prof;
        g_in.dv_profile = g_vparam_dv_profile > 0 ? g_vparam_dv_profile : g_track_dv_profile;
      }
      if ((title[0] && (strcasestr(title, "enhancement") || strcasestr(title, "dovi") || strcasestr(title, "el"))) ||
          (video_tracks >= 2 && !strcasecmp(codec, "hevc"))) {
        has_el = 1;
      }
    } else if (!strcmp(type, "audio") && g_n_audio < MAX_TRACKS) {
      int idx = g_n_audio++;
      VidTrack *t = &g_audios[idx];
      memset(t, 0, sizeof *t);
      snprintf(t->lang, sizeof t->lang, "%s", lang);
      snprintf(t->name, sizeof t->name, "%s", title[0] ? title : (lang[0] ? lang : "Audio"));
      snprintf(t->codec, sizeof t->codec, "%s", codec);
      t->idx = idx;
      t->channels = chn;
      g_audio_ids[idx] = (int)tid;
      if (sel) {
        g_audio_cur = idx;
        snprintf(g_hud_in.audio_title, sizeof g_hud_in.audio_title, "%s", title);
        snprintf(g_hud_in.audio_profile, sizeof g_hud_in.audio_profile, "%s", cdesc);
        if (codec[0] && !g_hud_in.audio_codec[0]) snprintf(g_hud_in.audio_codec, sizeof g_hud_in.audio_codec, "%s", codec);
        if (chn > 0 && g_hud_in.audio_channels == 0) g_hud_in.audio_channels = chn;
      }
    } else if (!strcmp(type, "sub") && g_n_sub < MAX_TRACKS) {
      int idx = g_n_sub++;
      VidTrack *t = &g_subs[idx];
      memset(t, 0, sizeof *t);
      snprintf(t->lang, sizeof t->lang, "%s", lang);
      snprintf(t->name, sizeof t->name, "%s", title[0] ? title : (lang[0] ? lang : "Subtitle"));
      snprintf(t->codec, sizeof t->codec, "%s", codec);
      t->idx = idx;
      t->forced = forced;
      g_sub_ids[idx] = (int)tid;
      if (sel) g_sub_cur = idx;
    }
  }
  if (has_el) g_in.has_dv_el_track = 1;
}

static void read_tracks(void) {
  mpv_node tl;
  if (!g_mpv || mpv_get_property(g_mpv, "track-list", MPV_FORMAT_NODE, &tl) < 0) return;
  parse_track_list_node(&tl);
  mpv_free_node_contents(&tl);
}

static void apply_vf_strip_dv(int strip) {
  if (!g_mpv) return;
  const char *want = strip ? "strip" : "";
  if (!strcmp(g_last_vf_dv, want)) return;
  snprintf(g_last_vf_dv, sizeof g_last_vf_dv, "%s", want);
  if (strip) {
    const char *cmd[] = { "vf", "add", "@sbdv:format=dolbyvision=no", NULL };
    mpv_command_async(g_mpv, 0, cmd);
    fprintf(stderr, "[hdrpipe] applied vf=@sbdv:format=dolbyvision=no (HDR10 base layer)\n");
  } else {
    const char *cmd[] = { "vf", "remove", "@sbdv", NULL };
    mpv_command_async(g_mpv, 0, cmd);
    fprintf(stderr, "[hdrpipe] removed vf=@sbdv (DV processing active)\n");
  }
}

static void apply_plan_to_mpv(const hdrpipe_plan *p) {
  if (!g_mpv || !p) return;

  /* Decoder & threads */
  if (p->hwdec[0]) mpv_set_property_string(g_mpv, "hwdec", p->hwdec);
  if (p->vd_lavc_threads > 0) {
    int64_t thr = p->vd_lavc_threads;
    mpv_set_property_async(g_mpv, 0, "vd-lavc-threads", MPV_FORMAT_INT64, &thr);
  } else {
    int64_t zero = 0;
    mpv_set_property_async(g_mpv, 0, "vd-lavc-threads", MPV_FORMAT_INT64, &zero);
  }

  /* DV stripping filter (never set for DV Profile 5 — guarded in Rust FSM) */
  apply_vf_strip_dv(p->vf_strip_dv);

  /* Color / HDR pipeline options */
  if (p->hdr_compute_peak[0]) mpv_set_property_string(g_mpv, "hdr-compute-peak", p->hdr_compute_peak);
  if (p->tone_mapping[0]) mpv_set_property_string(g_mpv, "tone-mapping", p->tone_mapping);

  if (g_vo_gpu_next) {
    mpv_set_property_string(g_mpv, "target-colorspace-hint", p->target_colorspace_hint ? "yes" : "no");
    if (p->target_hint_mode[0]) mpv_set_property_string(g_mpv, "target-colorspace-hint-mode", p->target_hint_mode);
    if (p->target_prim[0]) mpv_set_property_string(g_mpv, "target-prim", p->target_prim);
    if (p->target_trc[0]) mpv_set_property_string(g_mpv, "target-trc", p->target_trc);
  } else {
    mpv_set_property_string(g_mpv, "target-prim", "bt.709");
    mpv_set_property_string(g_mpv, "target-trc", "srgb");
  }

  /* demuxer-lavf DV7 EL audio-switch delay mitigation */
  if (p->demuxer_max_mib > 0) {
    char bmax[32], bback[32], bread[16];
    snprintf(bmax, sizeof bmax, "%dMiB", p->demuxer_max_mib);
    snprintf(bback, sizeof bback, "%dMiB", p->demuxer_back_mib);
    snprintf(bread, sizeof bread, "%d", p->demuxer_readahead_secs);
    mpv_set_property_string(g_mpv, "demuxer-max-bytes", bmax);
    mpv_set_property_string(g_mpv, "demuxer-max-back-bytes", bback);
    mpv_set_property_string(g_mpv, "demuxer-readahead-secs", bread);
  } else {
    mpv_set_property_string(g_mpv, "demuxer-readahead-secs", "20");
  }
}

static void evaluate_pipeline(int force_apply) {
  const hdrpipe_api *hp = hp_load();
  Uint32 now = SDL_GetTicks();
  g_in.now_ms = (int64_t)now;
  g_in.is_playing = (g_playing && !g_paused && !g_buffering && !g_loading) ? 1 : 0;
  g_in.is_seeking = g_settling ? 1 : 0;
  g_in.dv_render_error = g_dv_error_seen;
  g_in.active_vo_gpu_next = g_vo_gpu_next;
  g_in.file_loaded_ms_ago = g_loaded_at_ms ? (int32_t)(now - g_loaded_at_ms) : 0;
  g_in.hw_copy_mode = strstr(g_in.hwdec_current, "-copy") != NULL ? 1 : 0;
  g_in.user_dv_mode = cfg_dv_mode();
  g_in.user_render_mode = cfg_render_mode();
  g_in.user_gpu_api = cfg_gpu_api();
  g_in.user_hwdec_pref = cfg_hwdec_pref();
  g_in.dv7_el_mitigation = cfg_dv7_mitigation() ? 1 : 0;
  g_in.cpu_threads = SDL_GetCPUCount();

  if (hp && hp->evaluate && g_hp_ctx) {
    hdrpipe_plan p;
    memset(&p, 0, sizeof p);
    if (hp->evaluate(g_hp_ctx, &g_disp, &g_in, &p) == 0) {
      int badgeChanged = strcmp(g_last_badge, p.badge) != 0;
      g_plan = p;
      g_plan_valid = 1;
      copy_str(g_hdr, sizeof g_hdr, p.short_hdr);
      copy_str(g_last_badge, sizeof g_last_badge, p.badge);
      copy_str(g_last_detail, sizeof g_last_detail, p.detail);
      if (force_apply || p.dirty) {
        apply_plan_to_mpv(&p);
      }
      if (badgeChanged || p.dirty) {
        fprintf(stderr, "[hdrpipe] %s | %s (reason=%d)\n", p.badge, p.detail, p.transition_reason);
      }
      return;
    }
  }

  /* Safe built-in fallback if libhdrpipe.dll is absent */
  const char *hw = (cfg_dv_mode() == HDRPIPE_DV_FORCE_SW || cfg_hwdec_pref() == 2) ? "no"
                 : (cfg_hwdec_pref() == 1) ? "cuda-copy"
                 : g_vo_gpu_next ? "auto-safe"
                 : "d3d11va-copy,dxva2-copy,auto-copy";
  if (force_apply && g_mpv) {
    mpv_set_property_string(g_mpv, "hwdec", hw);
    apply_vf_strip_dv(cfg_dv_mode() == HDRPIPE_DV_FORCE_HDR10 && g_in.dv_profile != 5);
  }
  snprintf(g_last_badge, sizeof g_last_badge, "%s (%s)",
           g_in.dv_profile ? "Dolby Vision" : (!strcasecmp(g_in.gamma, "pq") ? "HDR10" : "SDR"),
           !strcmp(hw, "no") ? "SW" : "HW");
  snprintf(g_last_detail, sizeof g_last_detail, "%s · hw=%s", g_vo_gpu_next ? "gpu-next" : "libmpv", hw);
}

/* ---- Render context creation (vo=libmpv only) ---- */
static void ensure_render_ctx(void) {
  if (!g_mpv || g_vo_gpu_next || g_mpv_gl) return;
  mpv_opengl_init_params gl_init = { mpv_gl_get_proc, NULL };
  mpv_render_param params[] = {
    { MPV_RENDER_PARAM_API_TYPE, (void *)MPV_RENDER_API_TYPE_OPENGL },
    { MPV_RENDER_PARAM_OPENGL_INIT_PARAMS, &gl_init },
    { MPV_RENDER_PARAM_INVALID, NULL }
  };
  int rrc = mpv_render_context_create(&g_mpv_gl, g_mpv, params);
  if (rrc >= 0) {
    mpv_render_context_set_update_callback(g_mpv_gl, mpv_on_render_update, NULL);
    fprintf(stderr, "[video] mpv_render_context_create ok\n");
    gfx_invalidate_state();
  } else {
    fprintf(stderr, "[video] mpv_render_context_create FAILED: %d (%s)\n", rrc, mpv_error_string(rrc));
  }
}

static void destroy_mpv(void) {
  ov_release();
  if (g_mpv_gl) {
    mpv_render_context_free(g_mpv_gl);
    g_mpv_gl = NULL;
  }
  if (g_mpv) {
    mpv_terminate_destroy(g_mpv);
    g_mpv = NULL;
  }
  g_last_vf_dv[0] = 0;
  ov_release();
  show_child_hwnd(0);
}

static int init_mpv_backend_ex(int use_gpu_next, int force_gpu_api) {
  int want_api = (force_gpu_api >= 0) ? force_gpu_api : cfg_gpu_api();
  if (g_mpv && g_vo_gpu_next == use_gpu_next && (!use_gpu_next || g_vo_gpu_api_active == want_api)) return 1;
  if (g_mpv) destroy_mpv();

  refresh_display_info(1);
  g_vo_gpu_next = use_gpu_next ? 1 : 0;
  g_vo_gpu_api_active = want_api;
  g_vo_init_failed = 0;

  g_mpv = mpv_create();
  if (!g_mpv) return 0;

  int hwpref = cfg_hwdec_pref();
  int dvmode = cfg_dv_mode();
  const char *init_hw = (dvmode == HDRPIPE_DV_FORCE_SW || hwpref == 2) ? "no"
                      : (hwpref == 1) ? "cuda-copy"
                      : g_vo_gpu_next ? "auto-safe"
                      : "d3d11va-copy,dxva2-copy,auto-copy";

  if (g_vo_gpu_next) {
    HWND ch = ensure_child_hwnd();
    if (!ch) {
      fprintf(stderr, "[video] gpu-next requested but child HWND unavailable; falling back to vo=libmpv\n");
      g_vo_gpu_next = 0;
    } else {
      int64_t wid = (int64_t)(intptr_t)ch;
      const char *api = (want_api == HDRPIPE_GPU_VULKAN) ? "vulkan" : "d3d11";
      const char *ctx = (want_api == HDRPIPE_GPU_VULKAN) ? "winvk" : "d3d11";
      mpv_set_option_string(g_mpv, "vo", "gpu-next");
      mpv_set_option(g_mpv, "wid", MPV_FORMAT_INT64, &wid);
      mpv_set_option_string(g_mpv, "gpu-api", api);
      mpv_set_option_string(g_mpv, "gpu-context", ctx);
      if (!strcmp(api, "d3d11")) {
        /* Use window mode (NOT composition) so mpv derives swapchain dimensions
           directly from the child HWND passed via wid (fixes "Failed to get height and width!"). */
        mpv_set_option_string(g_mpv, "d3d11-output-mode", "window");
        mpv_set_option_string(g_mpv, "d3d11-output-format", "auto");
        mpv_set_option_string(g_mpv, "d3d11-output-csp", "auto");
        mpv_set_option_string(g_mpv, "d3d11-flip", "yes");
      }
      mpv_set_option_string(g_mpv, "target-colorspace-hint", g_disp.hdr_enabled ? "yes" : "no");
      mpv_set_option_string(g_mpv, "target-colorspace-hint-mode", g_disp.hdr_enabled ? "source-dynamic" : "target");
      mpv_set_option_string(g_mpv, "gamut-mapping-mode", "perceptual");
      mpv_set_option_string(g_mpv, "hdr-compute-peak", "auto");
      mpv_set_option_string(g_mpv, "tone-mapping", g_disp.hdr_enabled ? "auto" : "bt.2446a");
      mpv_set_option_string(g_mpv, "sub-hdr-peak", "auto");
      mpv_set_option_string(g_mpv, "image-subs-hdr-peak", "1000");
      mpv_set_option_string(g_mpv, "osd-level", "1");
    }
  }

  if (!g_vo_gpu_next) {
    mpv_set_option_string(g_mpv, "vo", "libmpv");
    mpv_set_option_string(g_mpv, "opengl-pbo", "no");
    mpv_set_option_string(g_mpv, "vd-lavc-dr", "no");
    mpv_set_option_string(g_mpv, "target-prim", "bt.709");
    mpv_set_option_string(g_mpv, "target-trc", "srgb");
    mpv_set_option_string(g_mpv, "tone-mapping", "bt.2446a");
    mpv_set_option_string(g_mpv, "hdr-compute-peak", "auto");
    mpv_set_option_string(g_mpv, "target-peak", "auto");
    mpv_set_option_string(g_mpv, "osc", "no");
    mpv_set_option_string(g_mpv, "osd-level", "0");
  }

  mpv_set_option_string(g_mpv, "hwdec", init_hw);
  mpv_set_option_string(g_mpv, "hwdec-codecs", "h264,hevc,vp9,av1");
  mpv_set_option_string(g_mpv, "video-sync", "audio");
  mpv_set_option_string(g_mpv, "interpolation", "no");
  mpv_set_option_string(g_mpv, "scale", g_vo_gpu_next ? "spline36" : "bilinear");
  mpv_set_option_string(g_mpv, "cscale", "bilinear");
  mpv_set_option_string(g_mpv, "dscale", "mitchell");
  mpv_set_option_string(g_mpv, "dither-depth", "auto");
  mpv_set_option_string(g_mpv, "demuxer-readahead-secs", "20");
  mpv_set_option_string(g_mpv, "keep-open", "yes"); /* the last frame stays, and no END_FILE comes: the end is told by eof-reached */
  mpv_set_option_string(g_mpv, "keep-open-pause", "no");
  mpv_set_option_string(g_mpv, "idle", "yes");
  mpv_set_option_string(g_mpv, "input-default-bindings", "no");
  mpv_set_option_string(g_mpv, "input-vo-keyboard", "no");
  mpv_set_option_string(g_mpv, "ytdl", "no");
  mpv_set_option_string(g_mpv, "audio-display", "no");
  mpv_set_option_string(g_mpv, "sub-auto", "fuzzy");
  mpv_set_option_string(g_mpv, "keepaspect", g_vo_gpu_next ? "yes" : "no");

  if (mpv_initialize(g_mpv) < 0) {
    mpv_destroy(g_mpv);
    g_mpv = NULL;
    return 0;
  }

  mpv_request_log_messages(g_mpv, "warn");
  mpv_observe_property(g_mpv, OBS_TIME_POS, "time-pos", MPV_FORMAT_DOUBLE);
  mpv_observe_property(g_mpv, OBS_DURATION, "duration", MPV_FORMAT_DOUBLE);
  mpv_observe_property(g_mpv, OBS_CACHE_DUR, "demuxer-cache-duration", MPV_FORMAT_DOUBLE);
  mpv_observe_property(g_mpv, OBS_PAUSE, "pause", MPV_FORMAT_FLAG);
  mpv_observe_property(g_mpv, OBS_EOF, "eof-reached", MPV_FORMAT_FLAG);
  mpv_observe_property(g_mpv, OBS_PAUSED_CACHE, "paused-for-cache", MPV_FORMAT_FLAG);
  mpv_observe_property(g_mpv, OBS_DWIDTH, "dwidth", MPV_FORMAT_INT64);
  mpv_observe_property(g_mpv, OBS_DHEIGHT, "dheight", MPV_FORMAT_INT64);
  mpv_observe_property(g_mpv, OBS_RAW_W, "video-params/w", MPV_FORMAT_INT64);
  mpv_observe_property(g_mpv, OBS_RAW_H, "video-params/h", MPV_FORMAT_INT64);
  mpv_observe_property(g_mpv, OBS_FPS, "container-fps", MPV_FORMAT_DOUBLE);
  mpv_observe_property(g_mpv, OBS_SEEKING, "seeking", MPV_FORMAT_FLAG);
  mpv_observe_property(g_mpv, OBS_VIDEO_PARAMS, "video-params", MPV_FORMAT_NODE);
  mpv_observe_property(g_mpv, OBS_VIDEO_OUT_PARAMS, "video-out-params", MPV_FORMAT_NODE);
  mpv_observe_property(g_mpv, OBS_HWDEC_CURRENT, "hwdec-current", MPV_FORMAT_STRING);
  mpv_observe_property(g_mpv, OBS_TRACK_LIST, "track-list", MPV_FORMAT_NODE);
  mpv_observe_property(g_mpv, OBS_DEC_DROPS, "decoder-frame-drop-count", MPV_FORMAT_INT64);
  mpv_observe_property(g_mpv, OBS_FRAME_DROPS, "frame-drop-count", MPV_FORMAT_INT64);
  mpv_observe_property(g_mpv, OBS_VIDEO_CODEC, "video-codec", MPV_FORMAT_STRING);
  mpv_observe_property(g_mpv, OBS_AUDIO_CODEC_NAME, "audio-codec-name", MPV_FORMAT_STRING);
  mpv_observe_property(g_mpv, OBS_AUDIO_PARAMS, "audio-params", MPV_FORMAT_NODE);
  mpv_observe_property(g_mpv, OBS_AUDIO_OUT_PARAMS, "audio-out-params", MPV_FORMAT_NODE);
  mpv_observe_property(g_mpv, OBS_CURRENT_AO, "current-ao", MPV_FORMAT_STRING);

  if (!g_vo_gpu_next) ensure_render_ctx();
  video_win_sub_style(g_sub_delay);
  mpv_set_property_async(g_mpv, 0, "audio-delay", MPV_FORMAT_DOUBLE, &g_aud_delay);
  fprintf(stderr, "[video] libmpv initialized (vo=%s api=%s hwdec=%s hdr_display=%d)\n",
          g_vo_gpu_next ? "gpu-next" : "libmpv",
          g_vo_gpu_next ? (g_vo_gpu_api_active == HDRPIPE_GPU_VULKAN ? "vulkan" : "d3d11") : "angle",
          init_hw, g_disp.hdr_enabled);
  return 1;
}

static int init_mpv_backend(int use_gpu_next) {
  return init_mpv_backend_ex(use_gpu_next, -1);
}

/* ---- Public Runtime Control APIs ---- */
void video_win_apply_pipeline(void);

void video_win_apply_hwdec(void) {
  video_win_apply_pipeline();
}

void video_win_apply_pipeline(void) {
  refresh_display_info(1);
  if (!g_mpv) return;
  evaluate_pipeline(1);
  if (g_vo_gpu_next && g_active && g_last_badge[0]) {
    const char *cmd[] = { "show-text", g_last_badge, "2500", NULL };
    mpv_command_async(g_mpv, 0, cmd);
  }
}

void video_win_set_dv_mode(int mode) {
  if (mode < HDRPIPE_DV_AUTO || mode > HDRPIPE_DV_FORCE_SW) mode = HDRPIPE_DV_AUTO;
  g_dv_mode_override = mode;
  store_set("winDvMode", mode == HDRPIPE_DV_FORCE_HDR10 ? "hdr10" : mode == HDRPIPE_DV_FORCE_SW ? "sw" : "auto");
  video_win_apply_pipeline();
}

int video_win_get_dv_mode(void) {
  return cfg_dv_mode();
}

int video_win_telemetry(char *badge, int badgeCap, char *detail, int detailCap) {
  if (badge && badgeCap > 0) snprintf(badge, (size_t)badgeCap, "%s", g_last_badge);
  if (detail && detailCap > 0) snprintf(detail, (size_t)detailCap, "%s", g_last_detail);
  return g_active && g_has_media;
}

int video_win_using_gpu_next(void) {
  return g_vo_gpu_next;
}

/* ---- Blood D3D11/DXGI/DirectComposition HDR overlay (libd3d11_overlay.dll) ---- */
typedef struct {
  int32_t (*thread_enter)(void);
  uint32_t (*version)(void);
  uint64_t (*create)(uint64_t hwnd, uint32_t w, uint32_t h);
  void (*destroy)(uint64_t id);
  int32_t (*is_hdr)(uint64_t id);
  int32_t (*resize)(uint64_t id, uint32_t w, uint32_t h);
  void (*set_sdr_white)(uint64_t id, float nits);
  void (*begin)(uint64_t id, uint32_t clear_argb);
  int32_t (*end)(uint64_t id);
  void (*rect)(uint64_t id, float x, float y, float w, float h, uint32_t color);
  void (*rrect)(uint64_t id, float x, float y, float w, float h, float r, uint32_t color);
  void (*rrect_h)(uint64_t id, float x, float y, float w, float h, float r, uint32_t left, uint32_t right);
  void (*ring)(uint64_t id, float x, float y, float w, float h, float r, float thick, uint32_t color);
  void (*shadow)(uint64_t id, float x, float y, float w, float h, float r, float blur, uint32_t color);
  void (*glare)(uint64_t id, float x, float y, float w, float h, float r, float pos, uint32_t color);
  void (*circle)(uint64_t id, float cx, float cy, float r, uint32_t color);
  void (*image)(uint64_t id, uint32_t tex_id, float x, float y, float w, float h, float r, uint32_t tint, float u0, float v0, float u1, float v1);
  uint32_t (*tex_create)(uint64_t id, const uint8_t *px, uint32_t w, uint32_t h, uint32_t channels);
  void (*tex_free)(uint64_t id, uint32_t tex_id);
} OvApi;

typedef struct {
  char name[24];
  uint32_t tex_id;
  int w, h;
} OvBadgeTex;
static OvBadgeTex g_ov_btex[24];
static int g_ov_nbtex;

static OvApi g_ov;
static int g_ov_tried;
static int g_ov_ok;
static uint64_t g_ov_id;

static int ov_load(void) {
  if (g_ov_tried) return g_ov_ok;
  g_ov_tried = 1;
  const char *names[] = { "libd3d11_overlay.dll", "build\\win\\libd3d11_overlay.dll", "d3d11_overlay.dll" };
  void *h = NULL;
  for (int i = 0; i < 3 && !h; i++) h = dlopen(names[i], RTLD_NOW);
  if (!h) {
    fprintf(stderr, "[d3d11_ov] libd3d11_overlay.dll not loaded (%s)\n", dlerror());
    return 0;
  }
  g_ov.thread_enter = (int32_t (*)(void))dlsym(h, "blood_thread_enter");
  g_ov.version = (uint32_t (*)(void))dlsym(h, "d3d11_ov_version");
  g_ov.create = (uint64_t (*)(uint64_t, uint32_t, uint32_t))dlsym(h, "d3d11_ov_create");
  g_ov.destroy = (void (*)(uint64_t))dlsym(h, "d3d11_ov_destroy");
  g_ov.is_hdr = (int32_t (*)(uint64_t))dlsym(h, "d3d11_ov_is_hdr");
  g_ov.resize = (int32_t (*)(uint64_t, uint32_t, uint32_t))dlsym(h, "d3d11_ov_resize");
  g_ov.set_sdr_white = (void (*)(uint64_t, float))dlsym(h, "d3d11_ov_set_sdr_white");
  g_ov.begin = (void (*)(uint64_t, uint32_t))dlsym(h, "d3d11_ov_begin");
  g_ov.end = (int32_t (*)(uint64_t))dlsym(h, "d3d11_ov_end");
  g_ov.rect = (void (*)(uint64_t, float, float, float, float, uint32_t))dlsym(h, "d3d11_ov_rect");
  g_ov.rrect = (void (*)(uint64_t, float, float, float, float, float, uint32_t))dlsym(h, "d3d11_ov_rrect");
  g_ov.rrect_h = (void (*)(uint64_t, float, float, float, float, float, uint32_t, uint32_t))dlsym(h, "d3d11_ov_rrect_h");
  g_ov.ring = (void (*)(uint64_t, float, float, float, float, float, float, uint32_t))dlsym(h, "d3d11_ov_ring");
  g_ov.shadow = (void (*)(uint64_t, float, float, float, float, float, float, uint32_t))dlsym(h, "d3d11_ov_shadow");
  g_ov.glare = (void (*)(uint64_t, float, float, float, float, float, float, uint32_t))dlsym(h, "d3d11_ov_glare");
  g_ov.circle = (void (*)(uint64_t, float, float, float, uint32_t))dlsym(h, "d3d11_ov_circle");
  g_ov.image = (void (*)(uint64_t, uint32_t, float, float, float, float, float, uint32_t, float, float, float, float))dlsym(h, "d3d11_ov_image");
  g_ov.tex_create = (uint32_t (*)(uint64_t, const uint8_t *, uint32_t, uint32_t, uint32_t))dlsym(h, "d3d11_ov_tex_create");
  g_ov.tex_free = (void (*)(uint64_t, uint32_t))dlsym(h, "d3d11_ov_tex_free");
  if (!g_ov.version || !g_ov.create || !g_ov.begin || !g_ov.end || !g_ov.destroy) {
    fprintf(stderr, "[d3d11_ov] missing required exports\n");
    return 0;
  }
  if (g_ov.thread_enter) g_ov.thread_enter();
  g_ov_ok = 1;
  fprintf(stderr, "[d3d11_ov] loaded Blood D3D11/DXGI overlay v%u\n", (unsigned)g_ov.version());
  return 1;
}

static void ov_ensure(void) {
  if (!g_child_hwnd || !IsWindow(g_child_hwnd) || !ov_load()) return;
  RECT rc;
  GetClientRect(g_child_hwnd, &rc);
  uint32_t w = (uint32_t)(rc.right - rc.left > 16 ? rc.right - rc.left : 1280);
  uint32_t h = (uint32_t)(rc.bottom - rc.top > 16 ? rc.bottom - rc.top : 720);
  if (!g_ov_id) {
    g_ov_id = g_ov.create((uint64_t)(uintptr_t)g_child_hwnd, w, h);
    if (g_ov_id) {
      if (g_ov.set_sdr_white) g_ov.set_sdr_white(g_ov_id, (float)(g_disp.sdr_white_nits > 0 ? g_disp.sdr_white_nits : 160));
      fprintf(stderr, "[d3d11_ov] attached DirectComposition overlay (%ux%u, scrgb_hdr=%d, sdr_white=%d nits)\n",
              w, h, g_ov.is_hdr ? (int)g_ov.is_hdr(g_ov_id) : 0, g_disp.sdr_white_nits);
    }
  } else if (g_ov.resize) {
    g_ov.resize(g_ov_id, w, h);
    if (g_ov.set_sdr_white) g_ov.set_sdr_white(g_ov_id, (float)(g_disp.sdr_white_nits > 0 ? g_disp.sdr_white_nits : 160));
  }
}

static void ov_release(void) {
  g_ov_nbtex = 0;
  memset(g_ov_btex, 0, sizeof g_ov_btex);
  if (g_ov_id && g_ov.destroy) {
    g_ov.destroy(g_ov_id);
    g_ov_id = 0;
  }
}

static const OvBadgeTex *ov_get_badge(const char *name) {
  if (!g_ov_id || !g_ov.tex_create || !name || !*name) return NULL;
  for (int i = 0; i < g_ov_nbtex; i++) {
    if (!strcmp(g_ov_btex[i].name, name)) return g_ov_btex[i].tex_id ? &g_ov_btex[i] : NULL;
  }
  if (g_ov_nbtex >= 24) return NULL;
  OvBadgeTex *bt = &g_ov_btex[g_ov_nbtex++];
  memset(bt, 0, sizeof *bt);
  snprintf(bt->name, sizeof bt->name, "%s", name);
  int w = 0, h = 0;
  unsigned char *px = format_hud_load_png(name, &w, &h);
  if (px) {
    bt->tex_id = g_ov.tex_create(g_ov_id, px, (uint32_t)w, (uint32_t)h, 4);
    bt->w = w;
    bt->h = h;
    format_hud_free_png(px);
  }
  return bt->tex_id ? bt : NULL;
}

static void ov_on_resize(uint32_t w, uint32_t h) {
  if (g_ov_id && g_ov.resize) g_ov.resize(g_ov_id, w, h);
}

void video_win_overlay_tick(int active_player, int btn_hover) {
  if (!g_vo_gpu_next || !g_active || !active_player) return;
  ov_ensure();
  if (!g_ov_id) return;
  Uint32 now = SDL_GetTicks();
  int en_hud = strcmp(store_get("showFormatHudOnStart", "true"), "false") != 0;
  int sdr_hud = !strcmp(store_get("showFormatHudSdr", "false"), "true");
  format_hud_tick(now, en_hud, sdr_hud);
  float ha = 0.0f, hsx = 0.0f;
  MediaBadgeState hst;
  int show_badge = format_hud_anim_state(now, &ha, &hsx, &hst);
  int show_hud = g_paused || g_buffering || g_settling || btn_hover || (now < g_ov_hud_until);

  g_ov.begin(g_ov_id, 0x00000000u);
  if (show_badge && ha > 0.01f && g_ov.image) {
    const OvBadgeTex *tr = (hst.video != VB_NONE && hst.res_png[0]) ? ov_get_badge(hst.res_png) : NULL;
    const OvBadgeTex *tv = (hst.video != VB_NONE && hst.video_png[0]) ? ov_get_badge(hst.video_png) : NULL;
    const OvBadgeTex *ta = (hst.audio != AB_NONE && hst.audio_png[0]) ? ov_get_badge(hst.audio_png) : NULL;
    const OvBadgeTex *tc = (hst.audio != AB_NONE && hst.ch_png[0]) ? ov_get_badge(hst.ch_png) : NULL;
    const float PAD = 20.0f, GAP = 14.0f, DG = 16.0f, IH = 26.0f, RH = 28.0f, CH = 24.0f;
    float rw = tr && tr->h > 0 ? RH * (float)tr->w / (float)tr->h : 0.0f;
    float vw = tv && tv->h > 0 ? IH * (float)tv->w / (float)tv->h : 0.0f;
    float aw = ta && ta->h > 0 ? IH * (float)ta->w / (float)ta->h : 0.0f;
    float cw_ = tc && tc->h > 0 ? CH * (float)tc->w / (float)tc->h : 0.0f;
    float vb = (rw > 0 ? rw + GAP : 0) + vw;
    float ab = aw + (cw_ > 0 ? GAP + cw_ : 0);
    float card_w = PAD * 2.0f + vb + ab + (vb > 0 && ab > 0 ? DG * 2.0f + 1.0f : 0.0f);
    if (card_w > PAD * 2.0f) {
      float card_h = 52.0f;
      float cx = 1920.0f - 24.0f - card_w + hsx;
      float cy = 44.0f;
      uint32_t bgA = ((uint32_t)(212.0f * ha) << 24) | 0x111111u;
      uint32_t bdA = ((uint32_t)(68.0f * ha) << 24) | 0xFFCC55u;
      uint32_t tin = ((uint32_t)(255.0f * ha) << 24) | 0xFFFFFFu;
      g_ov.rrect(g_ov_id, cx, cy, card_w, card_h, 8.0f, bgA);
      g_ov.ring(g_ov_id, cx, cy, card_w, card_h, 8.0f, 1.0f, bdA);
      float px_ = cx + PAD;
      if (tr) { g_ov.image(g_ov_id, tr->tex_id, px_, cy + (card_h - RH) * 0.5f, rw, RH, 0, tin, 0, 0, 1, 1); px_ += rw + GAP; }
      if (tv) { g_ov.image(g_ov_id, tv->tex_id, px_, cy + (card_h - IH) * 0.5f, vw, IH, 0, tin, 0, 0, 1, 1); px_ += vw; }
      if (vb > 0 && ab > 0) { px_ += DG; g_ov.rect(g_ov_id, px_, cy + 12.0f, 1.0f, card_h - 24.0f, bdA); px_ += 1.0f + DG; }
      if (ta) { g_ov.image(g_ov_id, ta->tex_id, px_, cy + (card_h - IH) * 0.5f, aw, IH, 0, tin, 0, 0, 1, 1); px_ += aw; }
      if (tc) { px_ += GAP; g_ov.image(g_ov_id, tc->tex_id, px_, cy + (card_h - CH) * 0.5f, cw_, CH, 0, tin, 0, 0, 1, 1); }
    }
  }
  if (show_hud) {
    g_ov.circle(g_ov_id, 1829.0f, 27.0f, 9.0f, btn_hover ? 0xF5FFBD2Eu : 0x91FFBD2Eu);
    g_ov.circle(g_ov_id, 1859.0f, 27.0f, 9.0f, btn_hover ? 0xF528C840u : 0x9128C840u);
    g_ov.circle(g_ov_id, 1889.0f, 27.0f, 9.0f, btn_hover ? 0xF5FF5F57u : 0x91FF5F57u);

    if (g_ov.shadow) g_ov.shadow(g_ov_id, 36.0f, 34.0f, 210.0f, 44.0f, 22.0f, 12.0f, 0x66000000u);
    if (g_ov.rrect) g_ov.rrect(g_ov_id, 36.0f, 34.0f, 210.0f, 44.0f, 22.0f, 0x99101218u);
    if (g_ov.ring) g_ov.ring(g_ov_id, 36.0f, 34.0f, 210.0f, 44.0f, 22.0f, 1.5f, 0x4DFFFFFFu);
    if (g_ov.glare) g_ov.glare(g_ov_id, 36.0f, 34.0f, 210.0f, 44.0f, 22.0f, 0.35f, 0x28FFFFFFu);
    uint32_t dotCol = (g_plan_valid && g_plan.format >= 4) ? 0xFFFFB020u : (g_plan_valid && g_plan.format >= 1) ? 0xFF38BDF8u : 0xFF94A3B8u;
    g_ov.circle(g_ov_id, 60.0f, 56.0f, 6.0f, dotCol);

    if (g_dur > 0.5) {
      float bx = 80.0f, by = 1020.0f, bw = 1760.0f, bh = 8.0f;
      float frac = (float)(g_pos / g_dur);
      if (frac < 0.0f) frac = 0.0f;
      if (frac > 1.0f) frac = 1.0f;
      float bufFrac = (float)((g_pos + g_cache) / g_dur);
      if (bufFrac < frac) bufFrac = frac;
      if (bufFrac > 1.0f) bufFrac = 1.0f;
      g_ov.rrect(g_ov_id, bx, by, bw, bh, 4.0f, 0x55FFFFFFu);
      if (bufFrac > 0.002f) g_ov.rrect(g_ov_id, bx, by, bw * bufFrac, bh, 4.0f, 0x66FFFFFFu);
      if (frac > 0.002f && g_ov.rrect_h) g_ov.rrect_h(g_ov_id, bx, by, bw * frac, bh, 4.0f, 0xFF8B5CF6u, 0xFF38BDF8u);
      g_ov.circle(g_ov_id, bx + bw * frac, by + bh * 0.5f, 9.0f, 0xFFFFFFFFu);
    }
  }
  g_ov.end(g_ov_id);
}

int video_win_overlay_is_hdr(void) {
  return (g_ov_id && g_ov.is_hdr) ? (int)g_ov.is_hdr(g_ov_id) : 0;
}

/* ---- core/video.h interface ---- */
int video_init(const char *appId) {
  (void)appId;
  hp_load();
  ov_load();
  refresh_display_info(1);
  return init_mpv_backend(0); /* Start in lightweight vo=libmpv; upgrade to gpu-next on HDR load */
}

void video_set_live(int on) { (void)on; }
void video_live_rejoin(void) {
  if (!g_mpv) return;
  int f = 0;
  mpv_set_property(g_mpv, "pause", MPV_FORMAT_FLAG, &f);
}

void video_load(const char *url) {
  if (!url || !*url) return;
  snprintf(g_last_url, sizeof g_last_url, "%s", url);
  g_vo_fallback_stage = 0;
  g_vo_init_failed = 0;
  g_vo_dv5_upgraded = 0;
  g_track_dv_profile = 0;
  g_vparam_dv_profile = 0;
  refresh_display_info(1);
  int need_gn = want_gpu_next_now();
  if (!g_mpv || g_vo_gpu_next != need_gn) {
    if (!init_mpv_backend(need_gn) && !init_mpv_backend(0)) return;
  } else if (!g_vo_gpu_next) {
    ensure_render_ctx();
  }

  if (g_hp && g_hp->reset && g_hp_ctx) g_hp->reset(g_hp_ctx);
  memset(&g_in, 0, sizeof g_in);
  memset(&g_hud_in, 0, sizeof g_hud_in);
  g_hud_dirty = 0;
  format_hud_reset();
  g_dv_error_seen = 0;
  g_loaded_at_ms = 0;
  g_last_vf_dv[0] = 0;
  g_last_badge[0] = 0;
  g_last_detail[0] = 0;
  g_plan_valid = 0;

  g_active = 1;
  g_loading = 1;
  g_has_media = 0;
  g_playing = 0;
  g_paused = 0;
  g_buffering = 0;
  g_ended = 0;
  g_error = 0;
  g_settling = 0;
  g_has_frame = 0;
  g_pos = 0.0;
  g_dur = 0.0;
  g_cache = 0.0;
  g_fps = 0.0;
  g_w = 0;
  g_h = 0;
  g_raw_w = 0;
  g_raw_h = 0;
  g_err[0] = 0;
  g_hdr[0] = 0;
  g_n_audio = 0;
  g_n_sub = 0;
  g_audio_cur = 0;
  g_sub_cur = -1;
  crop_on = 0;
  mpv_set_property_string(g_mpv, "video-crop", "");

  if (g_vo_gpu_next) {
    show_child_hwnd(1);
    g_ov_hud_until = SDL_GetTicks() + 4000u;
    ov_ensure();
  } else {
    show_child_hwnd(0);
    ov_release();
  }

  if (g_start_silent) {
    double z = 0.0;
    vol = 0.0f;
    volTo = 0.0f;
    volStep = 0.0f;
    mpv_set_property_async(g_mpv, 0, "volume", MPV_FORMAT_DOUBLE, &z);
  }
  int flag = 0;
  mpv_set_property(g_mpv, "pause", MPV_FORMAT_FLAG, &flag);
  const char *cmd[] = { "loadfile", url, "replace", NULL };
  mpv_command_async(g_mpv, 0, cmd);
}

void video_load_timed(const char *base, double durSec) {
  (void)durSec;
  video_load(base);
}

void video_unload(void) {
  if (g_mpv) {
    const char *cmd[] = { "stop", NULL };
    mpv_command_async(g_mpv, 0, cmd);
  }
  ov_release();
  show_child_hwnd(0);
  format_hud_reset();
  g_active = 0;
  g_loading = 0;
  g_has_media = 0;
  g_playing = 0;
  g_paused = 0;
  g_buffering = 0;
  g_ended = 0;
  g_error = 0;
  g_has_frame = 0;
  g_n_audio = 0;
  g_n_sub = 0;
  g_last_badge[0] = 0;
  g_last_detail[0] = 0;
  g_hdr[0] = 0;
}

void video_play(void) {
  int f = 0;
  g_paused = 0;
  if (g_mpv) mpv_set_property(g_mpv, "pause", MPV_FORMAT_FLAG, &f);
}

void video_pause(void) {
  int f = 1;
  g_paused = 1;
  if (g_mpv) mpv_set_property(g_mpv, "pause", MPV_FORMAT_FLAG, &f);
}

void video_set_rate(float rate) {
  if (!g_mpv) return;
  double r = (double)rate;
  if (r < 0.25) r = 0.25;
  if (r > 4.0) r = 4.0;
  mpv_set_property_async(g_mpv, 0, "speed", MPV_FORMAT_DOUBLE, &r);
}

int video_rate_refused(void) {
  int r = g_rate_refused;
  g_rate_refused = 0;
  return r;
}

void video_seek(double sec) {
  if (!g_mpv) return;
  char buf[48];
  snprintf(buf, sizeof buf, "%.3f", sec < 0 ? 0.0 : sec);
  const char *cmd[] = { "seek", buf, "absolute", NULL };
  mpv_command_async(g_mpv, 0, cmd);
}

double video_time(void) { return g_pos; }
double video_duration(void) { return g_dur; }
double video_buffered_end(void) { return g_pos + g_cache; }

VidState video_state(void) {
  if (!g_active) return VID_IDLE;
  if (g_error) return VID_ERROR;
  if (g_ended) return VID_ENDED;
  if (g_loading) return VID_LOADING;
  if (g_buffering) return VID_BUFFERING;
  if (g_paused) return VID_PAUSED;
  if (g_playing) return VID_PLAYING;
  return VID_LOADING;
}

const char *video_error(void) { return g_err; }
int video_live(void) { return g_active && (g_has_frame || (g_vo_gpu_next && g_has_media)); }
int video_has_media(void) { return g_has_media; }

void video_set_volume(int pct, int easeMs) {
  if (pct < 0) pct = 0;
  if (pct > 100) pct = 100;
  volTo = (float)pct;
  if (easeMs <= 0) {
    vol = volTo;
    volStep = 0.0f;
    if (g_mpv) {
      double v = (double)vol;
      mpv_set_property_async(g_mpv, 0, "volume", MPV_FORMAT_DOUBLE, &v);
    }
  } else {
    volStep = (volTo - vol) / (easeMs / 1000.0f);
  }
}

void video_start_silent(int on) { g_start_silent = on ? 1 : 0; }
int video_settling(void) { return g_settling; }
int video_width(void) { return g_w > 0 ? g_w : g_raw_w; }
int video_height(void) { return g_h > 0 ? g_h : g_raw_h; }
double video_fps(void) { return g_fps; }

int video_hdr(char *out, int cap) {
  if (!out || cap <= 0) return 0;
  if (!g_has_media || !g_hdr[0]) {
    out[0] = 0;
    return 0;
  }
  snprintf(out, (size_t)cap, "%s", g_hdr);
  return strcmp(g_hdr, "none") != 0 ? 1 : 0;
}

int video_audio_tracks(VidTrack *out, int max) {
  int n = g_n_audio < max ? g_n_audio : max;
  if (n > 0 && out) memcpy(out, g_audios, (size_t)n * sizeof *out);
  return n;
}
int video_audio_current(void) { return g_audio_cur; }

void video_select_audio(int idx) {
  if (!g_mpv || idx < 0 || idx >= g_n_audio) return;
  g_audio_cur = idx;
  int64_t tid = g_audio_ids[idx];
  mpv_set_property_async(g_mpv, 0, "aid", MPV_FORMAT_INT64, &tid);
  /* Mitigation for mpv demuxer-lavf DV7 EL stream-splitting audio-switch delay */
  if (g_plan_valid && g_plan.refresh_seek_on_audio) {
    const char *scmd[] = { "seek", "0", "relative+exact", NULL };
    mpv_command_async(g_mpv, 0, scmd);
    fprintf(stderr, "[hdrpipe] DV7 EL audio-switch mitigation: issued refresh seek after aid=%lld\n",
            (long long)tid);
  }
}

int video_text_tracks(VidTrack *out, int max) {
  int n = g_n_sub < max ? g_n_sub : max;
  if (n > 0 && out) memcpy(out, g_subs, (size_t)n * sizeof *out);
  return n;
}

void video_select_text(int idx) {
  if (!g_mpv) return;
  if (idx < 0) {
    g_sub_cur = -1;
    mpv_set_property_string(g_mpv, "sid", "no");
  } else if (idx < g_n_sub) {
    g_sub_cur = idx;
    int64_t tid = g_sub_ids[idx];
    mpv_set_property_async(g_mpv, 0, "sid", MPV_FORMAT_INT64, &tid);
    video_win_sub_style(g_sub_delay);
  }
}

VidPlaneCaps video_plane_caps(void) {
  VidPlaneCaps c = { 1, 0, 0, 0 };
  return c;
}
int video_partial_plane(void) { return g_vo_gpu_next ? 0 : 1; }
void video_set_window(float x, float y, float w, float h) {
  wx = x; wy = y; ww = w; wh = h; crop_on = 0;
}
int video_set_crop(int sx, int sy, int sw, int sh, float dx, float dy, float dw, float dh) {
  wx = dx; wy = dy; ww = dw; wh = dh;
  crop_on = 1; cx = (float)sx; cy = (float)sy; cw = (float)sw; ch = (float)sh;
  return 1;
}
/* Home's trailer growing to the whole screen and back (screens/player.c): the picture is a texture under the page, so
   each frame takes its own step. In its own window (gpu-next) it can't: -1, one move as before */
int video_plane_glide(int on) { (void)on; return video_partial_plane() ? 0 : -1; }
int video_plane_pending(void) { return 0; }
int video_plane_step(const float s[4], const float d[4]) {
  wx = d[0]; wy = d[1]; ww = d[2]; wh = d[3];
  crop_on = 1; cx = s[0]; cy = s[1]; cw = s[2]; ch = s[3];
  return 1;
}
void video_set_surface(int w, int h) {
  if (w > 0) g_sw = w;
  if (h > 0) g_sh = h;
}
int video_audio_unsupported(void) { return 0; }
int video_edge_colors(uint32_t *out4) { (void)out4; return 0; }
void video_ss_tick(void) {}

void video_pump(void) {
  if (!g_mpv) return;
  Uint32 now = SDL_GetTicks();
  float dt = lastPumpMs ? (now - lastPumpMs) / 1000.0f : 0.0f;
  lastPumpMs = now;
  if (volStep != 0.0f && dt > 0.0f) {
    vol += volStep * dt;
    if ((volStep > 0.0f && vol >= volTo) || (volStep < 0.0f && vol <= volTo)) {
      vol = volTo;
      volStep = 0.0f;
    }
    double v = (double)vol;
    mpv_set_property_async(g_mpv, 0, "volume", MPV_FORMAT_DOUBLE, &v);
  }

  int dirty_eval = 0;
  for (;;) {
    mpv_event *ev = mpv_wait_event(g_mpv, 0);
    if (!ev || ev->event_id == MPV_EVENT_NONE) break;
    switch (ev->event_id) {
      case MPV_EVENT_START_FILE:
        g_loading = 1;
        g_active = 1;
        g_ended = 0;
        g_error = 0;
        break;
      case MPV_EVENT_FILE_LOADED: {
        g_loading = 0;
        g_has_media = 1;
        g_playing = 1;
        g_loaded_at_ms = now;
        read_tracks();
        video_win_sub_style(g_sub_delay);
        char *hw = mpv_get_property_string(g_mpv, "hwdec-current");
        char *vc = mpv_get_property_string(g_mpv, "video-codec");
        char *pf = mpv_get_property_string(g_mpv, "video-params/pixelformat");
        char *hf = mpv_get_property_string(g_mpv, "video-params/hw-pixelformat");
        copy_str(g_in.hwdec_current, sizeof g_in.hwdec_current, hw);
        copy_str(g_in.video_codec, sizeof g_in.video_codec, vc);
        copy_str(g_in.pixelformat, sizeof g_in.pixelformat, pf);
        copy_str(g_in.hw_pixelformat, sizeof g_in.hw_pixelformat, hf);
        fprintf(stderr, "[video] loaded: vo=%s codec=%s hwdec=%s pixfmt=%s hwpix=%s\n",
                g_vo_gpu_next ? "gpu-next" : "libmpv",
                vc ? vc : "?", hw ? hw : "none", pf ? pf : "?", hf ? hf : "none");
        if (hw) mpv_free(hw);
        if (vc) mpv_free(vc);
        if (pf) mpv_free(pf);
        if (hf) mpv_free(hf);
        dirty_eval = 1;
        g_hud_dirty = 1;
        break;
      }
      case MPV_EVENT_LOG_MESSAGE: {
        mpv_event_log_message *lm = (mpv_event_log_message *)ev->data;
        if (lm && lm->text) {
          fprintf(stderr, "[mpv/%s] %s", lm->prefix, lm->text);
          if (strstr(lm->text, "Failed initializing any suitable GPU context") ||
              strstr(lm->text, "Failed to get height and width") ||
              strstr(lm->text, "Error opening/initializing the selected video_out")) {
            g_vo_init_failed = 1;
          }
          if (g_hp && g_hp->notify_dv_error && g_hp_ctx) {
            g_hp->notify_dv_error(g_hp_ctx, lm->text);
          }
          if (strstr(lm->text, "dolby") || strstr(lm->text, "Dolby") || strstr(lm->text, "dovi") || strstr(lm->text, "NLQ")) {
            if (strstr(lm->text, "fail") || strstr(lm->text, "Fail") || strstr(lm->text, "error") || strstr(lm->text, "Error")) {
              g_dv_error_seen = 1;
              dirty_eval = 1;
            }
          }
        }
        break;
      }
      case MPV_EVENT_END_FILE: {
        mpv_event_end_file *ef = (mpv_event_end_file *)ev->data;
        g_loading = 0;
        g_playing = 0;
        if (ef && ef->reason == MPV_END_FILE_REASON_EOF) {
          g_ended = 1;
        } else if (ef && ef->reason == MPV_END_FILE_REASON_ERROR) {
          /* Automatic VO fallback: gpu-next/d3d11 -> gpu-next/vulkan -> libmpv (Never Black-Screens) */
          if (g_vo_gpu_next && !g_has_media && g_last_url[0] &&
              (g_vo_init_failed || ef->error == -16) && g_vo_fallback_stage < 2) {
            char retry_url[2048];
            snprintf(retry_url, sizeof retry_url, "%s", g_last_url);
            int next_gn = 0, next_api = HDRPIPE_GPU_VULKAN;
            if (g_vo_fallback_stage == 0 && g_vo_gpu_api_active == HDRPIPE_GPU_D3D11) {
              g_vo_fallback_stage = 1;
              next_gn = 1;
              next_api = HDRPIPE_GPU_VULKAN;
              fprintf(stderr, "[video] gpu-next/d3d11 failed (%d); retrying with gpu-next/vulkan...\n", ef->error);
            } else {
              g_vo_fallback_stage = 2;
              next_gn = 0;
              fprintf(stderr, "[video] gpu-next failed (%d); falling back to vo=libmpv...\n", ef->error);
            }
            if (init_mpv_backend_ex(next_gn, next_api)) {
              g_active = 1; g_loading = 1; g_ended = 0; g_error = 0; g_err[0] = 0;
              if (g_vo_gpu_next) { show_child_hwnd(1); g_ov_hud_until = SDL_GetTicks() + 4000u; ov_ensure(); }
              else { ov_release(); show_child_hwnd(0); }
              int flag = 0;
              mpv_set_property(g_mpv, "pause", MPV_FORMAT_FLAG, &flag);
              const char *rcmd[] = { "loadfile", retry_url, "replace", NULL };
              mpv_command_async(g_mpv, 0, rcmd);
              return;
            }
          }
          g_error = 1;
          snprintf(g_err, sizeof g_err, "%s", mpv_error_string(ef->error));
          fprintf(stderr, "[video] end error %d: %s\n", ef->error, g_err);
        }
        break;
      }
      case MPV_EVENT_PROPERTY_CHANGE: {
        mpv_event_property *p = (mpv_event_property *)ev->data;
        if (!p || !p->data) break;
        switch (ev->reply_userdata) {
          case OBS_TIME_POS:
            if (p->format == MPV_FORMAT_DOUBLE) g_pos = *(double *)p->data;
            break;
          case OBS_DURATION:
            if (p->format == MPV_FORMAT_DOUBLE) g_dur = *(double *)p->data;
            break;
          case OBS_CACHE_DUR:
            if (p->format == MPV_FORMAT_DOUBLE) g_cache = *(double *)p->data;
            break;
          case OBS_PAUSE:
            if (p->format == MPV_FORMAT_FLAG) g_paused = *(int *)p->data;
            break;
          case OBS_EOF:
            if (p->format != MPV_FORMAT_FLAG) break;
            if (!*(int *)p->data) { g_ended = 0; break; } /* (gone back from the end) */
            if (g_dur > 0 && g_pos < g_dur - 20) { /* the source stopped sending well before the end: never "watched", held there */
              fprintf(stderr, "[video] the file ended at %.0f of %.0f s: paused\n", g_pos, g_dur);
              video_pause();
            } else if (!g_ended) {
              g_ended = 1;
              fprintf(stderr, "[video] the end, at %.0f of %.0f s\n", g_pos, g_dur);
            }
            break;
          case OBS_PAUSED_CACHE:
            if (p->format == MPV_FORMAT_FLAG) g_buffering = *(int *)p->data;
            break;
          case OBS_DWIDTH:
            if (p->format == MPV_FORMAT_INT64) g_w = (int)*(int64_t *)p->data;
            break;
          case OBS_DHEIGHT:
            if (p->format == MPV_FORMAT_INT64) g_h = (int)*(int64_t *)p->data;
            break;
          case OBS_RAW_W:
            if (p->format == MPV_FORMAT_INT64) { g_raw_w = (int)*(int64_t *)p->data; g_in.width = g_raw_w; }
            break;
          case OBS_RAW_H:
            if (p->format == MPV_FORMAT_INT64) { g_raw_h = (int)*(int64_t *)p->data; g_in.height = g_raw_h; }
            break;
          case OBS_FPS:
            if (p->format == MPV_FORMAT_DOUBLE) g_fps = *(double *)p->data;
            break;
          case OBS_SEEKING:
            if (p->format == MPV_FORMAT_FLAG) g_settling = *(int *)p->data;
            break;
          case OBS_VIDEO_PARAMS:
            if (p->format == MPV_FORMAT_NODE) {
              parse_video_params_node((const mpv_node *)p->data);
              dirty_eval = 1;
              g_hud_dirty = 1;
            }
            break;
          case OBS_VIDEO_OUT_PARAMS:
            if (p->format == MPV_FORMAT_NODE) {
              parse_video_out_params_node((const mpv_node *)p->data);
              dirty_eval = 1;
              g_hud_dirty = 1;
            }
            break;
          case OBS_HWDEC_CURRENT:
            if (p->format == MPV_FORMAT_STRING) {
              copy_str(g_in.hwdec_current, sizeof g_in.hwdec_current, *(char **)p->data);
              dirty_eval = 1;
            }
            break;
          case OBS_TRACK_LIST:
            if (p->format == MPV_FORMAT_NODE) {
              parse_track_list_node((const mpv_node *)p->data);
              dirty_eval = 1;
              g_hud_dirty = 1;
            }
            break;
          case OBS_DEC_DROPS:
            if (p->format == MPV_FORMAT_INT64) g_in.decoder_drops = *(int64_t *)p->data;
            break;
          case OBS_FRAME_DROPS:
            if (p->format == MPV_FORMAT_INT64) g_in.frame_drops = *(int64_t *)p->data;
            break;
          case OBS_VIDEO_CODEC:
            if (p->format == MPV_FORMAT_STRING) copy_str(g_in.video_codec, sizeof g_in.video_codec, *(char **)p->data);
            break;
          case OBS_AUDIO_CODEC_NAME:
            if (p->format == MPV_FORMAT_STRING) {
              copy_str(g_hud_in.audio_codec, sizeof g_hud_in.audio_codec, *(char **)p->data);
              g_hud_dirty = 1;
            }
            break;
          case OBS_AUDIO_PARAMS:
            if (p->format == MPV_FORMAT_NODE) {
              parse_audio_params_node((const mpv_node *)p->data, 0);
              g_hud_dirty = 1;
            }
            break;
          case OBS_AUDIO_OUT_PARAMS:
            if (p->format == MPV_FORMAT_NODE) {
              parse_audio_params_node((const mpv_node *)p->data, 1);
              g_hud_dirty = 1;
            }
            break;
          case OBS_CURRENT_AO:
            if (p->format == MPV_FORMAT_STRING) {
              copy_str(g_hud_in.ao_current, sizeof g_hud_in.ao_current, *(char **)p->data);
              g_hud_dirty = 1;
            }
            break;
          default:
            break;
        }
        break;
      }
      default:
        break;
    }
  }

  /* Run fallback state machine on metadata change or every 500 ms while active */
  if (g_active && g_has_media && (dirty_eval || !g_last_eval_ms || now - g_last_eval_ms >= 500)) {
    g_last_eval_ms = now;
    refresh_display_info(0);
    evaluate_pipeline(0);
    /* Auto-upgrade DV Profile 5 (or unknown DV without EL) to vo=gpu-next even with Windows HDR off,
       since vo=libmpv (ANGLE GLES) cannot reliably reshape IPTPQc2 without libplacebo/gpu-next. */
    if (!g_vo_gpu_next && !g_start_silent && g_parent_hwnd && !g_vo_dv5_upgraded &&
        g_vo_fallback_stage == 0 && cfg_render_mode() == HDRPIPE_RENDER_AUTO && g_last_url[0] &&
        (g_in.dv_profile == 5 ||
         (g_in.dv_profile == 0 && !strcasecmp(g_in.colormatrix, "dolbyvision") && !g_in.has_dv_el_track))) {
      char retry_url[2048];
      snprintf(retry_url, sizeof retry_url, "%s", g_last_url);
      g_vo_dv5_upgraded = 1;
      fprintf(stderr, "[video] DV Profile %s detected on SDR display; upgrading auto renderer to vo=gpu-next...\n",
              g_in.dv_profile == 5 ? "5" : "(unknown)");
      if (init_mpv_backend_ex(1, -1)) {
        g_active = 1; g_loading = 1; g_has_media = 0; g_ended = 0; g_error = 0; g_err[0] = 0;
        g_track_dv_profile = 0; g_vparam_dv_profile = 0;
        memset(&g_in, 0, sizeof g_in);
        show_child_hwnd(1);
        g_ov_hud_until = SDL_GetTicks() + 4000u;
        ov_ensure();
        int flag = 0;
        mpv_set_property(g_mpv, "pause", MPV_FORMAT_FLAG, &flag);
        const char *rcmd[] = { "loadfile", retry_url, "replace", NULL };
        mpv_command_async(g_mpv, 0, rcmd);
        return;
      }
    }
  }
  if (g_active && g_has_media && g_hud_dirty) {
    g_hud_dirty = 0;
    hud_push_snapshot(now);
  }
}

/* ---- OpenGL ES FBO rendering (vo=libmpv only) ---- */
static void prepare_gl_frame(void) {
  if (g_vo_gpu_next || !g_mpv || !g_active || g_sw <= 0 || g_sh <= 0) return;
  ensure_render_ctx();
  if (!g_mpv_gl) return;
  uint64_t flags = mpv_render_context_update(g_mpv_gl);
  if (!(flags & MPV_RENDER_UPDATE_FRAME) && !g_redraw) return;
  g_redraw = 0;

  static int isEs3 = -1;
  if (isEs3 < 0) {
    const char *ver = (const char *)glGetString(GL_VERSION);
    isEs3 = (ver && strstr(ver, "OpenGL ES 3.") != NULL) ? 1 : 0;
  }

  int vw = video_width(), vh = video_height();
  int w = (vw > 0 && vw < g_sw) ? vw : g_sw;
  int h = (vh > 0 && vh < g_sh) ? vh : g_sh;
  if (w < 640) w = 640;
  if (w > 3840) w = 3840;
  if (h < 360) h = 360;
  if (h > 2160) h = 2160;
  if (!g_mpv_fbo) glGenFramebuffers(1, &g_mpv_fbo);
  if (!g_mpv_tex) {
    glGenTextures(1, &g_mpv_tex);
    glBindTexture(GL_TEXTURE_2D, g_mpv_tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  }

  if (isEs3) glBindBuffer(0x88EC /* GL_PIXEL_UNPACK_BUFFER */, 0);
  glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
  if (isEs3) {
    glPixelStorei(0x0CF2 /* GL_UNPACK_ROW_LENGTH */, 0);
    glPixelStorei(0x0CF3 /* GL_UNPACK_SKIP_ROWS */, 0);
    glPixelStorei(0x0CF4 /* GL_UNPACK_SKIP_PIXELS */, 0);
  }

  if (w != g_mpv_fbo_w || h != g_mpv_fbo_h) {
    glBindTexture(GL_TEXTURE_2D, g_mpv_tex);
    glTexImage2D(GL_TEXTURE_2D, 0, isEs3 ? 0x8058 /* GL_RGBA8 */ : GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    glBindFramebuffer(GL_FRAMEBUFFER, g_mpv_fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, g_mpv_tex, 0);
    GLenum fboSt = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    if (fboSt != GL_FRAMEBUFFER_COMPLETE) {
      static int fboErrLogged;
      if (!fboErrLogged) {
        fboErrLogged = 1;
        fprintf(stderr, "[video] FBO incomplete: 0x%x (%dx%d)\n", (unsigned)fboSt, w, h);
      }
    }
    g_mpv_fbo_w = w;
    g_mpv_fbo_h = h;
  }

  GLint prevFbo = 0, prevVp[4] = { 0 };
  glGetIntegerv(GL_FRAMEBUFFER_BINDING, &prevFbo);
  glGetIntegerv(GL_VIEWPORT, prevVp);

  mpv_opengl_fbo fbo = { (int)g_mpv_fbo, w, h, isEs3 ? 0x8058 /* GL_RGBA8 */ : GL_RGBA };
  int flip_y = 0;
  mpv_render_param rparams[] = {
    { MPV_RENDER_PARAM_OPENGL_FBO, &fbo },
    { MPV_RENDER_PARAM_FLIP_Y, &flip_y },
    { MPV_RENDER_PARAM_INVALID, NULL }
  };
  int rc = mpv_render_context_render(g_mpv_gl, rparams);
  if (rc < 0) {
    static Uint32 lastErrLog;
    Uint32 nowMs = SDL_GetTicks();
    if (!lastErrLog || nowMs - lastErrLog > 5000) {
      lastErrLog = nowMs;
      fprintf(stderr, "[video] mpv_render_context_render error %d (%s)\n", rc, mpv_error_string(rc));
    }
  }
  g_has_frame = 1;

  glBindFramebuffer(GL_FRAMEBUFFER, (GLuint)prevFbo);
  glViewport(prevVp[0], prevVp[1], prevVp[2], prevVp[3]);
  gfx_invalidate_state();
}

static void frame_uv(float *u0, float *v0, float *u1, float *v1) {
  *u0 = 0.0f; *v0 = 0.0f; *u1 = 1.0f; *v1 = 1.0f;
  int vw = video_width(), vh = video_height();
  if (crop_on && vw > 0 && vh > 0) {
    *u0 = cx / vw;
    *v0 = cy / vh;
    *u1 = (cx + cw) / vw;
    *v1 = (cy + ch) / vh;
  }
}

void video_win_underlay(void) {
  if (!g_active || g_vo_gpu_next) return;
  prepare_gl_frame();
  if (!g_has_frame || !g_mpv_tex) return;
  float u0, v0, u1, v1;
  frame_uv(&u0, &v0, &u1, &v1);
  gfx_image(g_mpv_tex, wx, wy, ww, wh, 0, 0xffffffffu, u0, v0, u1, v1);
}

void video_win_hole(float x, float y, float w, float h, float r, float a) {
  if (!g_active || g_vo_gpu_next || !g_has_frame || !g_mpv_tex || ww <= 0 || wh <= 0) return;
  float u0, v0, u1, v1;
  frame_uv(&u0, &v0, &u1, &v1);
  float fu = (x - wx) / ww, fv = (y - wy) / wh;
  float gu = (x + w - wx) / ww, gv = (y + h - wy) / wh;
  gfx_image(g_mpv_tex, x, y, w, h, r,
            ((unsigned)(255 * (a > 1 ? 1 : a)) << 24) | 0xffffffu,
            u0 + (u1 - u0) * fu, v0 + (v1 - v0) * fv,
            u0 + (u1 - u0) * gu, v0 + (v1 - v0) * gv);
}

int video_win_real(void) {
  return g_active && g_has_media;
}
