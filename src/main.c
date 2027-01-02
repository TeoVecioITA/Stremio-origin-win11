/* The formatting is rough and I'm not going to bother. Pull requests that fix it are welcome; complaints without one help neither me nor the end user. */
#include <stdint.h>
#include <math.h>
/* Stremio Origin, native. The window, the GL context, the frame loop; everything else is in
   core/, ui/ and screens/. */
#include <SDL2/SDL.h>
#include <stdio.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <locale.h>
#include <unistd.h>
#include <signal.h>
#ifdef SB_MAC
#include <execinfo.h>
static void on_alarm(int sig) { (void)sig; void *fr[48]; int n = backtrace(fr, 48); backtrace_symbols_fd(fr, n, 2); _exit(3); }
static volatile int profN; /* the profiler is the TV's */
#elif defined(SB_WIN)
static volatile int profN;
#else
#include <ucontext.h>
#include <time.h>
/* a crash on the TV: the fault address, the program counter and the link register plus where the binary is
   mapped, enough to resolve the place from the unstripped build (build/webos/stremioorigin.dbg) */
/* SB_PROF=1: a sampling profiler (SIGPROF every 2 ms records the program counter; the frame log prints the
   hottest addresses as offsets into the binary, to resolve with `nm -n build/webos/stremioorigin.dbg`) */
#include <sys/time.h>
#define PROF_N 8192
static unsigned long profPc[PROF_N], profLr[PROF_N], profUp[PROF_N][3]; static volatile int profN; static unsigned long profBase; static unsigned long stackLo, stackHi;
#include <sys/syscall.h>
static long profTid; /* SB_PROF=main: only the drawing thread's samples */
static void on_prof(int sig, siginfo_t *si, void *uc) { (void)sig; (void)si; if (profTid && syscall(SYS_gettid) != profTid) return; ucontext_t *u = uc; int n = profN; if (n < PROF_N) { profPc[n] = u->uc_mcontext.arm_pc; profLr[n] = u->uc_mcontext.arm_lr;
    /* three callers up the frame-pointer chain (a build with SB_FP=1: [fp] = the caller's fp, [fp + 4] = its return address) */
    unsigned long fp = u->uc_mcontext.arm_fp; for (int k = 0; k < 3; k++) { if (fp < stackLo || fp + 8 > stackHi || (fp & 3)) { profUp[n][k] = 0; fp = 0; continue; } profUp[n][k] = ((unsigned long *)fp)[1]; fp = ((unsigned long *)fp)[0]; }
    profN = n + 1; } }
static void prof_maps(void) { FILE *m = fopen("/proc/self/maps", "r"); if (!m) return; char l[300]; while (fgets(l, sizeof l, m)) if (strstr(l, "r-xp") && strchr(l, '/')) fprintf(stderr, "[maps] %s", l); fclose(m); }
/* the hottest 64-byte buckets, and for the hottest one the callers (link register) in our own binary */
static void prof_report(void) {
  static int once; if (!once) { once = 1; prof_maps(); }
  int n = profN; if (!n) return;
  struct { unsigned long a; int c; } b[256]; int nb = 0;
  for (int i = 0; i < n; i++) { unsigned long k = profPc[i] & ~63ul; int j; for (j = 0; j < nb; j++) if (b[j].a == k) break; if (j == nb) { if (nb == 256) continue; b[nb].a = k; b[nb].c = 0; nb++; } b[j].c++; }
  for (int i = 1; i < nb; i++) for (int j = i; j > 0 && b[j].c > b[j - 1].c; j--) { __typeof__(b[0]) t = b[j]; b[j] = b[j - 1]; b[j - 1] = t; }
  fprintf(stderr, "[prof] %d samples, base %lx:", n, profBase); for (int i = 0; i < nb && i < 24; i++) fprintf(stderr, " %lx=%d", b[i].a, b[i].c); fprintf(stderr, "\n");
  if (nb) { struct { unsigned long a; int c; } c[64]; int nc = 0; for (int i = 0; i < n; i++) { if ((profPc[i] & ~63ul) != b[0].a) continue; unsigned long k = profLr[i] & ~15ul; int j; for (j = 0; j < nc; j++) if (c[j].a == k) break; if (j == nc) { if (nc == 64) continue; c[nc].a = k; c[nc].c = 0; nc++; } c[j].c++; }
    for (int i = 1; i < nc; i++) for (int j = i; j > 0 && c[j].c > c[j - 1].c; j--) { __typeof__(c[0]) t = c[j]; c[j] = c[j - 1]; c[j - 1] = t; }
    fprintf(stderr, "[prof] callers of %lx:", b[0].a); for (int i = 0; i < nc && i < 8; i++) fprintf(stderr, " %lx(+%lx)=%d", c[i].a, c[i].a - profBase, c[i].c); fprintf(stderr, "\n"); }
  if (getenv("SB_PROF_RAW")) for (int i = 0; i < n; i += 8) { char l[400]; int k = 0; for (int j = i; j < n && j < i + 8; j++) k += snprintf(l + k, sizeof l - k, " %lx:%lx:%lx:%lx:%lx", profPc[j], profLr[j], profUp[j][0], profUp[j][1], profUp[j][2]); fprintf(stderr, "[praw]%s\n", l); } /* every sample, for resolving offline */
  profN = 0;
}
static void prof_start(void) {
  if (strcmp(getenv("SB_PROF"), "1")) profTid = syscall(SYS_gettid); /* main / slow: the drawing thread only */
  { FILE *m = fopen("/proc/self/maps", "r"); char l[300]; while (m && fgets(l, sizeof l, m)) if (strstr(l, "[stack]")) { stackLo = strtoul(l, NULL, 16); stackHi = strtoul(strchr(l, '-') + 1, NULL, 16); } if (m) fclose(m); }
  FILE *m = fopen("/proc/self/maps", "r"); if (m) { char l[300]; while (fgets(l, sizeof l, m)) { if (strstr(l, "r-xp") && strchr(l, '/')) { if (!profBase && strstr(l, "stremioorigin")) profBase = strtoul(l, NULL, 16); fprintf(stderr, "[maps] %s", l); } } fclose(m); } /* where each library sits: the samples are absolute */
  struct sigaction sa; memset(&sa, 0, sizeof sa); sa.sa_sigaction = on_prof; sa.sa_flags = SA_SIGINFO | SA_RESTART; sigaction(SIGPROF, &sa, NULL);
  if (!strcmp(getenv("SB_PROF"), "wall") || !strcmp(getenv("SB_PROF"), "slow")) {
    /* wall-clock samples of the drawing thread alone, waiting included (a frame lost to a lock or the driver shows
       where it waits; CPU-time samples miss it) */
    struct { union { int i; void *p; } v; int signo, notify; int tid; int pad[12]; } ev; memset(&ev, 0, sizeof ev);
    ev.signo = SIGPROF; ev.notify = 4 /* SIGEV_THREAD_ID */; ev.tid = (int)profTid; int timer = -1;
    if (syscall(SYS_timer_create, CLOCK_MONOTONIC, &ev, &timer) == 0) { struct itimerspec ts = { { 0, 2000000 }, { 0, 2000000 } }; syscall(SYS_timer_settime, timer, 0, &ts, NULL); return; }
    fprintf(stderr, "[prof] no thread timer, CPU time instead\n"); }
  struct itimerval it = { { 0, 2000 }, { 0, 2000 } }; setitimer(ITIMER_PROF, &it, NULL);
}
static void on_crash(int sig, siginfo_t *si, void *uc) {
  ucontext_t *u = uc; char b[512]; int n = snprintf(b, sizeof b, "[crash] signal %d addr %p pc %p lr %p sp %p\n", sig, si ? si->si_addr : NULL, (void *)u->uc_mcontext.arm_pc, (void *)u->uc_mcontext.arm_lr, (void *)u->uc_mcontext.arm_sp);
  if (write(2, b, n) < 0) {}
  FILE *m = fopen("/proc/self/maps", "r"); if (m) { char l[300]; while (fgets(l, sizeof l, m)) if (strstr(l, "stremioorigin")) fputs(l, stderr); fclose(m); }
  fflush(stderr); _exit(4);
}
#endif
#include "core/castlink.h"
#include "core/applog.h"
#include "core/crashrep.h"
#include "core/live.h"
#include "platform/plat.h"
#include "ui/gfx.h"
#include "ui/text.h"
#include "ui/img.h"
#include "ui/nerds.h"
#include "platform/mem.h"
#include "ui/asssubs.h"
#include "ui/icon.h"
#include "core/keys.h"
#include "core/app.h"
#include "core/pace.h"
#include "core/stress.h"
#include "core/video.h"
#include "core/p2p.h"
static int vsyncOn __attribute__((unused));   /* SB_VSYNC=1: let the driver wait for the screen instead of pacing ourselves */
#include "core/net.h"
#include "core/store.h"
#include "core/i18n.h"
#include "core/stremio.h"
#include "screens/board.h"
#include "screens/login.h"
#include "screens/detail.h"
#include "screens/similar.h"
#include "screens/cal.h"
#include "screens/folders.h"
#include "screens/cwmenu.h"
#include "screens/search.h"
#include "screens/settings.h"
#include "screens/downloads_scr.h"
#include "screens/splash.h"
#include "screens/player.h"
#include "core/away.h"
#ifdef SB_WIN
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include "screens/devpanel.h"
#ifdef RGB
#undef RGB
#define RGB(r, g, b) RGBA(r, g, b, 255)
#endif
#include <SDL2/SDL_syswm.h>
#include <dlfcn.h>
#include "../tools/smtc/sbsmtc.h"
#include "../tools/winux/winux.h"
#include "core/kids.h"
#include "platform/win/discord_win.h"

/* ---- Rust libwinux.dll loader (chrome hit-test, 4K TV DPI rescale, SMTC gating) ---- */
static const winux_api *g_wx;
static int g_wx_tried;

static const winux_api *wx_load(void) {
  if (g_wx_tried) return g_wx;
  g_wx_tried = 1;
  const char *names[] = { "libwinux.dll", "build\\win\\libwinux.dll", "winux.dll" };
  void *h = NULL;
  for (int i = 0; i < 3 && !h; i++) h = dlopen(names[i], RTLD_NOW);
  if (!h) {
    fprintf(stderr, "[winux] libwinux.dll not loaded (%s)\n", dlerror());
    return NULL;
  }
  winux_get_fn g = (winux_get_fn)dlsym(h, "winux_get");
  const winux_api *api = g ? g() : NULL;
  if (api && api->api && api->api() == WINUX_API_VERSION) {
    g_wx = api;
    fprintf(stderr, "[winux] loaded Rust winux v%d\n", api->api());
  }
  return g_wx;
}

/* ---- Windows 11 SMTC (Control Center / Media Keys) ---- */
static const sbsmtc_api *g_smtc;
static int g_smtc_tried;
static Uint32 g_smtc_last_ms;

static void win_smtc_init(SDL_Window *win) {
  if (g_smtc_tried) return;
  g_smtc_tried = 1;
  const char *names[] = { "libsbsmtc.dll", "build\\win\\libsbsmtc.dll", "sbsmtc.dll" };
  void *h = NULL;
  for (int i = 0; i < 3 && !h; i++) h = dlopen(names[i], RTLD_NOW);
  if (!h) {
    fprintf(stderr, "[smtc] libsbsmtc.dll not loaded (%s)\n", dlerror());
    return;
  }
  sbsmtc_get_fn g = (sbsmtc_get_fn)dlsym(h, "sbsmtc_get");
  const sbsmtc_api *api = g ? g() : NULL;
  if (!api || !api->api || api->api() != SBSMTC_API_VERSION) return;
  SDL_SysWMinfo wm;
  SDL_VERSION(&wm.version);
  if (SDL_GetWindowWMInfo(win, &wm) && wm.subsystem == SDL_SYSWM_WINDOWS && api->init) {
    if (api->init((uint64_t)(uintptr_t)wm.info.win.window)) {
      g_smtc = api;
      fprintf(stderr, "[smtc] Windows Control Center / SMTC active\n");
    }
  }
}

static void win_smtc_tick(void) {
  if (!g_smtc) return;
  int cmd = g_smtc->poll_cmd ? g_smtc->poll_cmd() : SBSMTC_CMD_NONE;
  if (cmd == SBSMTC_CMD_PLAY) player_cast(2, 0);
  else if (cmd == SBSMTC_CMD_PAUSE) player_cast(1, 0);
  else if (cmd == SBSMTC_CMD_STOP) player_cast(4, 0);
  else if (cmd == SBSMTC_CMD_FF) video_seek(video_time() + 10.0);
  else if (cmd == SBSMTC_CMD_REW) video_seek(video_time() - 10.0);

  Uint32 now = SDL_GetTicks();
  if (g_smtc_last_ms && now - g_smtc_last_ms < 250u) return;
  g_smtc_last_ms = now;

  if (!player_open()) {
    g_smtc->update(SBSMTC_CLOSED, "", "", 0.0, 0.0);
    return;
  }
  double pos = 0.0, dur = 0.0;
  char title[256] = "";
  char info[128] = "";
  int st = player_cast_state(&pos, &dur, title, sizeof title);
  player_cast_info(info, sizeof info);
  int smtc_st = (st == 2) ? SBSMTC_PLAYING : (st == 3) ? SBSMTC_PAUSED : (st == 1) ? SBSMTC_LOADING : (st == 4) ? SBSMTC_STOPPED : SBSMTC_CLOSED;
  const winux_api *wx = wx_load();
  if (wx && wx->smtc_should_push && !wx->smtc_should_push(smtc_st, title, pos, dur)) return;
  g_smtc->update(smtc_st, title[0] ? title : "Stremio Origin", info[0] ? info : "Stremio Origin", pos, dur);
}

static void win_smtc_shutdown(void) {
  if (g_smtc && g_smtc->shutdown) g_smtc->shutdown();
  g_smtc = NULL;
}

/* ---- Discord: what plays, for the friends of who is watching, when this profile asked for it (core/presence.h) ---- */
static void win_discord_tick(void) {
  static Uint32 at; Uint32 now = SDL_GetTicks();
  if (!discord_built() || (at && now - at < 500u)) return;
  at = now ? now : 1;
  #define DC_ON(k, d) (!strcmp(store_get(k, d), "true"))
  PresOpts o = { DC_ON("discordOn", "false"), kids_on(), DC_ON("discordTitle", "true"), DC_ON("discordPoster", "true"), DC_ON("discordPaused", "true"), DC_ON("discordBrowse", "false"), DC_ON("discordLink", "true") };
  #undef DC_ON
  PresWords w = { T("Watching something"), T("Playing"), T("Paused"), T("Live"), T("Choosing something to watch"), T("View on IMDb") };
  static PresView v; static PresNow n;
  if (!player_presence(&n)) memset(&n, 0, sizeof n); /* (PRES_IDLE) */
  FILETIME ft; GetSystemTimeAsFileTime(&ft); /* (100 ns since 1601) */
  presence_next(&v, &n, &o, &w, (long long)(((unsigned long long)ft.dwHighDateTime << 32 | ft.dwLowDateTime) / 10000u) - 11644473600000LL);
  discord_show(&v.act, o.on && !o.kids);
}

/* ---- the window: Windows' own frame and buttons (nothing of the app's drawn over the pages); F11: full screen and back ---- */
static int winIsFull = -1; /* -1 = uninitialized, 0 = windowed, 1 = fullscreen */
static HMONITOR winLastMon = NULL;
static UINT winLastDpi = 0;
static WINDOWPLACEMENT winPlace; static int winHasPlace; /* where the window was, maximized or not, before full screen */
static Uint32 winHintAt; /* when to say how to leave full screen */

static void win_attr(HWND hwnd, DWORD attr, DWORD v) {
  HMODULE dwm = GetModuleHandleA("dwmapi.dll");
  if (!dwm) dwm = LoadLibraryA("dwmapi.dll");
  if (!dwm) return;
  typedef HRESULT (WINAPI *DwmSetAttrFn)(HWND, DWORD, LPCVOID, DWORD);
  DwmSetAttrFn fn = (DwmSetAttrFn)GetProcAddress(dwm, "DwmSetWindowAttribute");
  if (fn) fn(hwnd, attr, &v, sizeof v);
}
/* DWMWA_WINDOW_CORNER_PREFERENCE = 33: 0 as Windows likes, 1 square (full screen) */
static void win_set_corners(HWND hwnd, int windowed) { win_attr(hwnd, 33u, windowed ? 0u : 1u); }

static void win_get_hwnd(SDL_Window *win, HWND *out) {
  *out = NULL;
  SDL_SysWMinfo wm;
  SDL_VERSION(&wm.version);
  if (SDL_GetWindowWMInfo(win, &wm) && wm.subsystem == SDL_SYSWM_WINDOWS) *out = wm.info.win.window;
}

static void win_sync_is_full(SDL_Window *win) {
  if (winIsFull < 0) winIsFull = (SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN_DESKTOP) ? 1 : 0;
}

/* the window the first time it is left full screen: a page of 16:9 inside the frame, in the middle of the screen */
static void win_first_rect(HWND hwnd, const MONITORINFO *mi, LONG_PTR style, RECT *o) {
  const winux_api *wx = wx_load();
  winux_rect work = { mi->rcWork.left, mi->rcWork.top, mi->rcWork.right - mi->rcWork.left, mi->rcWork.bottom - mi->rcWork.top };
  winux_rect rr = { work.x + 80, work.y + 60, 1280, 720 };
  if (wx && wx->compute_restore_rect) wx->compute_restore_rect(&work, &rr);
  RECT f = { 0, 0, rr.w, rr.h };
  typedef BOOL (WINAPI *AdjFn)(LPRECT, DWORD, BOOL, DWORD, UINT); typedef UINT (WINAPI *DpiFn)(HWND);
  HMODULE u32 = GetModuleHandleA("user32.dll");
  AdjFn adj = u32 ? (AdjFn)GetProcAddress(u32, "AdjustWindowRectExForDpi") : NULL; DpiFn dpi = u32 ? (DpiFn)GetProcAddress(u32, "GetDpiForWindow") : NULL;
  if (!adj || !dpi || !adj(&f, (DWORD)style, FALSE, 0, dpi(hwnd))) AdjustWindowRectEx(&f, (DWORD)style, FALSE, 0);
  int fw = f.right - f.left, fh = f.bottom - f.top;
  if (fw > work.w) fw = work.w;
  if (fh > work.h) fh = work.h;
  o->left = work.x + (work.w - fw) / 2; o->top = work.y + (work.h - fh) / 2; o->right = o->left + fw; o->bottom = o->top + fh;
}

#define WIN_HINT "F11: back to a window  \xc2\xb7  Alt+F4: close"
static void win_toggle_fullscreen_resize(SDL_Window *win) {
  HWND hwnd = NULL;
  win_get_hwnd(win, &hwnd);
  if (!hwnd) return;
  win_sync_is_full(win);
  MONITORINFO mi;
  mi.cbSize = sizeof mi;
  HMONITOR hm = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
  int hasMon = GetMonitorInfoW(hm, &mi);

  if (winIsFull) {
    winIsFull = 0;
    if (SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN_DESKTOP) SDL_SetWindowFullscreen(win, 0);
    LONG_PTR style = WS_VISIBLE | WS_OVERLAPPEDWINDOW | WS_CLIPSIBLINGS | WS_CLIPCHILDREN;
    SetWindowLongPtrW(hwnd, GWL_STYLE, style);
    win_set_corners(hwnd, 1);
    if (winHasPlace) { /* as it was: its place, its size, maximized again */
      winPlace.showCmd = winPlace.showCmd == SW_SHOWMAXIMIZED ? SW_SHOWMAXIMIZED : SW_SHOWNORMAL;
      SetWindowPlacement(hwnd, &winPlace);
      SetWindowPos(hwnd, NULL, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED | SWP_SHOWWINDOW);
    } else if (hasMon) {
      RECT r;
      win_first_rect(hwnd, &mi, style, &r);
      SetWindowPos(hwnd, NULL, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_NOZORDER | SWP_FRAMECHANGED | SWP_SHOWWINDOW);
    }
    winHintAt = 0; toast_end(T(WIN_HINT));
    fprintf(stderr, "[window] in a window%s\n", IsZoomed(hwnd) ? ", maximized" : "");
  } else {
    winPlace.length = sizeof winPlace;
    winHasPlace = GetWindowPlacement(hwnd, &winPlace) != 0;
    winIsFull = 1;
    win_set_corners(hwnd, 0);
    SDL_SetWindowFullscreen(win, SDL_WINDOW_FULLSCREEN_DESKTOP); /* (SDL's own way in, as at the start: a style set here by hand it put back at the next change, a title bar over the full screen) */
    LONG_PTR style = GetWindowLongPtrW(hwnd, GWL_STYLE);
    RECT r = { 0, 0, 0, 0 };
    GetWindowRect(hwnd, &r);
    fprintf(stderr, "[window] full screen %ldx%ld at (%ld,%ld)%s\n", (long)(r.right - r.left), (long)(r.bottom - r.top), (long)r.left, (long)r.top, (style & WS_CAPTION) == WS_CAPTION ? ", with a title bar" : "");
    winHintAt = SDL_GetTicks() + 300;
  }
}

/* full screen has no frame: how to leave it is said each time it is asked for, and at the first starts */
static void win_start(SDL_Window *win) {
  HWND hwnd = NULL;
  win_get_hwnd(win, &hwnd);
  if (hwnd) win_attr(hwnd, 20u, 1u); /* DWMWA_USE_IMMERSIVE_DARK_MODE: a dark title bar, as the pages under it */
  SDL_SetWindowMinimumSize(win, 640, 360);
  win_sync_is_full(win);
  int said = atoi(store_get("fullHint", "0"));
  if (winIsFull && said < 5) { char b[8]; snprintf(b, sizeof b, "%d", said + 1); store_set("fullHint", b); winHintAt = SDL_GetTicks() + 6000; }
}
static void win_hint_tick(void) {
  if (!winHintAt || (Sint32)(SDL_GetTicks() - winHintAt) < 0) return;
  winHintAt = 0; if (winIsFull > 0) toast(T(WIN_HINT), 4000, NULL);
}

/* the page at the window's size now */
static void win_apply_size(SDL_Window *win, int *w, int *h, int *dw, int *dh) {
  SDL_GetWindowSize(win, w, h);
  SDL_GL_GetDrawableSize(win, dw, dh);
  if (*dw <= 0 || *dh <= 0) return;
  const winux_api *wx = wx_load();
  gfx_resize(*dw, *dh);
  int vw, vh; gfx_view(NULL, NULL, &vw, &vh); /* (the page keeps its shape: what is left of the window is a band) */
  video_set_surface(vw, vh);
  { extern void video_win_sync_bounds(void); video_win_sync_bounds(); }
  img_set_draw_scale(gfx_scale());
  float ts = (wx && wx->text_scale) ? wx->text_scale(vw, SB_W) : (gfx_scale() < 1.0f ? 1.0f : gfx_scale());
  text_set_scale(ts);
}

/* the frame or the title bar dragged: Windows keeps the loop for itself until the button is let go, and the last picture
   was smeared over the new size. The page is drawn from here meanwhile, at every new size and on a timer */
static struct { SDL_Window *win; int *w, *h, *dw, *dh, busy, vsync, n; Uint32 last, at; UINT_PTR timer; } winLive;
static int win_dragged(void) { GUITHREADINFO g; memset(&g, 0, sizeof g); g.cbSize = sizeof g; return GetGUIThreadInfo(GetCurrentThreadId(), &g) && (g.flags & GUI_INMOVESIZE); }
static void win_live_frame(float dt) {
  text_frame_begin(); app_tick(dt); splash_tick(dt);
  { extern void video_win_page_begin(void); video_win_page_begin(); }
  { extern uint32_t hub_frame_clear(uint32_t page, int live); int lv = player_live(); gfx_begin(hub_frame_clear(lv ? RGBA(0, 0, 0, 0) : PAGE, lv)); }
  { extern void video_win_underlay(void); video_win_underlay(); }
  app_draw(); splash_draw(); app_clock_top(); castlink_draw(); nerds_draw();
  { extern void format_hud_draw(void); format_hud_draw(); }
  devpanel_draw(dt);
  gfx_end(); img_release_unused(0);
  { extern void video_win_page_swap(SDL_Window *w); video_win_page_swap(winLive.win); }
}
static void win_live(void) {
  if (winLive.busy || !winLive.win || app_behind() || (SDL_GetWindowFlags(winLive.win) & SDL_WINDOW_MINIMIZED)) return;
  winLive.busy = 1;
  Uint32 now = SDL_GetTicks(); float dt = (now - winLive.last) / 1000.0f; if (dt > 0.05f) dt = 0.05f;
  if (now - winLive.last > 1000) { winLive.n = 0; winLive.at = now; }
  winLive.last = now; winLive.n++;
  int cw = 0, ch = 0; SDL_GL_GetDrawableSize(winLive.win, &cw, &ch);
  if (cw > 0 && ch > 0) {
    if (cw != *winLive.dw || ch != *winLive.dh) win_apply_size(winLive.win, winLive.w, winLive.h, winLive.dw, winLive.dh);
    applog_heartbeat(app_focused() && !app_behind() && crashrep_power_on()); /* (a long drag is no freeze) */
    net_pump(); sb_meta_tick(); store_pump(); img_frame(); img_pump();
    extern int video_win_page_stale(int w, int h); int twice = video_win_page_stale(cw, ch);
    SDL_GL_SetSwapInterval(0); /* (the drag never waits for the screen) */
    win_live_frame(dt); if (twice) win_live_frame(0);
    SDL_GL_SetSwapInterval(winLive.vsync);
  }
  winLive.busy = 0;
}
static void CALLBACK win_live_timer(HWND h, UINT m, UINT_PTR id, DWORD t) { (void)h; (void)m; (void)t;
  if (!win_dragged()) { KillTimer(NULL, id); winLive.timer = 0; fprintf(stderr, "[window] let go: %d frames drawn in %.1f s of dragging, page %dx%d\n", winLive.n, (SDL_GetTicks() - winLive.at) / 1000.0, *winLive.dw, *winLive.dh); return; }
  if (SDL_GetTicks() - winLive.last >= 12) win_live(); }
static int SDLCALL win_live_watch(void *ud, SDL_Event *e) { (void)ud;
  if (e->type != SDL_WINDOWEVENT || winLive.busy || !win_dragged()) return 1;
  if (!winLive.timer) winLive.timer = SetTimer(NULL, 0, 15, win_live_timer);
  if (e->window.event == SDL_WINDOWEVENT_SIZE_CHANGED || e->window.event == SDL_WINDOWEVENT_RESIZED || e->window.event == SDL_WINDOWEVENT_EXPOSED) win_live();
  return 1; }

/* Fix 4K TV connect -> disconnect DPI/scale drift by checking live monitor rect & DPI */
static void win_rescale_sync(SDL_Window *win, int *w, int *h, int *dw, int *dh, int force) {
  HWND hwnd = NULL;
  win_get_hwnd(win, &hwnd);
  if (!hwnd) return;
  HMONITOR hm = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
  UINT dpi = 96;
  typedef UINT (WINAPI *GetDpiFn)(HWND);
  static GetDpiFn getDpi = (GetDpiFn)-1;
  if (getDpi == (GetDpiFn)-1) {
    HMODULE u32 = GetModuleHandleA("user32.dll");
    getDpi = u32 ? (GetDpiFn)GetProcAddress(u32, "GetDpiForWindow") : NULL;
  }
  if (getDpi) dpi = getDpi(hwnd);

  const winux_api *wx = wx_load();
  MONITORINFO mi;
  mi.cbSize = sizeof mi;
  int monChanged = (hm != winLastMon) || (dpi != winLastDpi);
  win_sync_is_full(win);
  if (GetMonitorInfoW(hm, &mi)) {
    Uint32 wf = SDL_GetWindowFlags(win);
    int cw_ = 0, ch_ = 0;
    SDL_GetWindowSize(win, &cw_, &ch_);
    RECT cur;
    GetWindowRect(hwnd, &cur);
    if (wx && wx->compute_rescale) {
      winux_rect monR = { mi.rcMonitor.left, mi.rcMonitor.top, mi.rcMonitor.right - mi.rcMonitor.left, mi.rcMonitor.bottom - mi.rcMonitor.top };
      winux_rect wrkR = { mi.rcWork.left, mi.rcWork.top, mi.rcWork.right - mi.rcWork.left, mi.rcWork.bottom - mi.rcWork.top };
      winux_rect curR = { cur.left, cur.top, cur.right - cur.left, cur.bottom - cur.top };
      winux_layout_action act = { 0 };
      wx->compute_rescale(winIsFull, (wf & SDL_WINDOW_MINIMIZED) != 0,
                          &monR, &wrkR, &curR, cw_, ch_, (uint64_t)(uintptr_t)hm, (uint32_t)dpi, force, &act);
      if (!force && !act.mon_changed && !act.move_resize) return;
      monChanged = act.mon_changed;
      if (act.move_resize) {
        SetWindowPos(hwnd, NULL, act.x, act.y, act.w, act.h,
                     SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
      }
    }
  }
  winLastMon = hm;
  winLastDpi = dpi;

  win_apply_size(win, w, h, dw, dh);
  if (monChanged && *dw > 0 && *dh > 0)
    fprintf(stderr, "[dpi] monitor/DPI sync: win=%dx%d draw=%dx%d scale=%.2f dpi=%u\n",
            *w, *h, *dw, *dh, gfx_scale(), (unsigned)dpi);
}

#endif
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"
#include <sys/stat.h>

#ifndef SB_APP_ID
#define SB_APP_ID "tv.stremioorigin.app"
#endif
#define APP_ID SB_APP_ID   /* the package id: tools/build.sh APPID=... */

static void screenshot(const char *path, int w, int h) {
  unsigned char *px = malloc((size_t)w * h * 4), *flip = malloc((size_t)w * h * 4);
  glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, px);
  for (int y = 0; y < h; y++) memcpy(flip + (size_t)y * w * 4, px + (size_t)(h - 1 - y) * w * 4, (size_t)w * 4);
  for (size_t i = 3; i < (size_t)w * h * 4; i += 4) flip[i] = 255;
  stbi_write_png(path, w, h, 4, flip, w * 4); free(px); free(flip);
  fprintf(stderr, "[shot] %s\n", path);
}
/* SB_PLAY_FROM="Mock Addon" (with SB_PLAY_TYPE / SB_PLAY_ID / SB_PLAY_VID): plays that addon's first stream */
__attribute__((weak)) int plat_display_hz(void) { return 0; } /* (the screen's rate as the platform composes at, 0 unknown: then timed) */
static int playFromDone; static Stream pfBest; static double pfScore = -1e30;
static void pf_part(StreamGroup *g, int gi, void *ud) { (void)gi; (void)ud;
  if (getenv("SB_PLAY_FROM")[0] == '*') { int big = !strcmp(getenv("SB_PLAY_FROM"), "*big"); /* (development: "*big" the biggest debrid stream of all addons, "*mid" the one nearest 8 GB) */
    for (int i = 0; i < g->n; i++) { const Stream *s = &g->items[i]; if (s->p2p || strncmp(s->url, "http", 4) || s->size <= 0) continue; double sc = big ? s->size : -fabs(s->size - 8e9); if (big && s->size > 70e9) continue; if (sc > pfScore) { pfScore = sc; pfBest = *s; } }
    free(g->items); return; }
  int nth = getenv("SB_PLAY_NTH") ? atoi(getenv("SB_PLAY_NTH")) : 0; /* the nth of its streams (an externalUrl one too) */
  for (int i = 0; i < g->n && !playFromDone; i++) if (!strcmp(g->items[i].addon, getenv("SB_PLAY_FROM")) && (nth ? i == nth : g->items[i].url[0] != 0)) { playFromDone = 1; Stream s = g->items[i];
    const char *ty = getenv("SB_PLAY_TYPE") ? getenv("SB_PLAY_TYPE") : "movie", *id = getenv("SB_PLAY_ID") ? getenv("SB_PLAY_ID") : "tt0111161"; app_play(&s, ty, id, getenv("SB_PLAY_VID") ? getenv("SB_PLAY_VID") : id, 0); }
  free(g->items); }
static void pf_done(int total, void *ud) { (void)ud;
  if (getenv("SB_PLAY_FROM")[0] == '*' && pfScore > -1e18 && pfBest.url[0]) { playFromDone = 1; const char *ty = getenv("SB_PLAY_TYPE") ? getenv("SB_PLAY_TYPE") : "movie", *id = getenv("SB_PLAY_ID") ? getenv("SB_PLAY_ID") : "tt0111161"; fprintf(stderr, "[dev] playing %.1f GB from %s: %.80s\n", pfBest.size / 1e9, pfBest.addon, pfBest.title); app_play(&pfBest, ty, id, getenv("SB_PLAY_VID") ? getenv("SB_PLAY_VID") : id, 0); return; }
  if (!playFromDone) fprintf(stderr, "[dev] no stream from %s (%d in all)\n", getenv("SB_PLAY_FROM"), total); }
static void play_from_addon(void) { const char *id = getenv("SB_PLAY_ID") ? getenv("SB_PLAY_ID") : "tt0111161"; sb_streams(getenv("SB_PLAY_TYPE") ? getenv("SB_PLAY_TYPE") : "movie", getenv("SB_PLAY_VID") ? getenv("SB_PLAY_VID") : id, pf_part, pf_done, NULL); }
/* SB_SCRIPT="40:right,60:down,80:ok" presses keys at those frames (for screenshots of deeper screens) */
static int script_key(const char *name) {
  static const struct { const char *n; int k; } M[] = { { "left", K_LEFT }, { "right", K_RIGHT }, { "up", K_UP }, { "down", K_DOWN }, { "ok", K_OK }, { "back", K_BACK }, { "red", K_RED }, { "green", K_GREEN }, { "yellow", K_YELLOW }, { "blue", K_BLUE }, { "play", K_PLAYPAUSE }, { "chup", K_CH_UP }, { "chdown", K_CH_DOWN } };
  for (size_t i = 0; i < sizeof M / sizeof M[0]; i++) if (!strcmp(M[i].n, name)) return M[i].k; return 0;
}
__attribute__((noinline)) static void crash_deep(int n) { volatile int *z = (volatile int *)(uintptr_t)0x8; if (n > 0) { crash_deep(n - 1); __asm__ volatile(""); } else *z = 1; } /* development: a crash a few calls deep (SB_CRASH_AT) */
static void run_script(const char *script, int frame) {
  if (!script) return;
  { static int hunting; static double moveAt; extern int lpk_shown_now(void); /* "300:hunt": right along the row until a preview shows, then OK (development: films the grow) */
    if (strstr(script, ":hunt")) { char b[32]; for (const char *q = script; (q = strstr(q, ":hunt")); q++) { const char *st = q; while (st > script && st[-1] != ',') st--; snprintf(b, sizeof b, "%.*s", (int)(q - st), st); if (atoi(b) == frame) { hunting = 1; moveAt = SDL_GetTicks() / 1000.0; } } }
    if (hunting) { double t = SDL_GetTicks() / 1000.0;
      if (lpk_shown_now() && t - moveAt > 1.5) { hunting = 0; fprintf(stderr, "[dev] hunt: a preview shows, OK\n"); app_key(K_OK, 1, 0); app_key(K_OK, 0, 0); }
      else if (t - moveAt > 14) { moveAt = t; fprintf(stderr, "[dev] hunt: next channel\n"); app_key(K_RIGHT, 1, 0); app_key(K_RIGHT, 0, 0); } } } char buf[1024]; snprintf(buf, sizeof buf, "%s", script);
  for (char *tok = strtok(buf, ","); tok; tok = strtok(NULL, ",")) { int f = atoi(tok); char *c = strchr(tok, ':'); if (!c) continue;
    if (f == frame && !strncmp(c + 1, "move ", 5)) { float x, y; if (sscanf(c + 6, "%f %f", &x, &y) == 2) app_pointer_move(x, y); continue; } /* "300:move 400 600", "320:click 400 600", "340:wheel -1" */
    if (f == frame && !strncmp(c + 1, "click ", 6)) { float x, y; if (sscanf(c + 7, "%f %f", &x, &y) == 2) { app_pointer_button(1, x, y); app_pointer_button(0, x, y); } continue; }
    if (f == frame && (!strncmp(c + 1, "press ", 6) || !strncmp(c + 1, "release ", 8))) { float x, y; int dn = c[1] == 'p'; if (sscanf(c + (dn ? 7 : 9), "%f %f", &x, &y) == 2) app_pointer_button(dn, x, y); continue; } /* (a held click) */
    if (f == frame && !strncmp(c + 1, "wheel ", 6)) { app_pointer_wheel(0, (float)atof(c + 7)); continue; }
#ifdef SB_WIN
    if (f == frame && !strncmp(c + 1, "dev", 3)) { if (c[4] == ' ') devpanel_run(c + 5); else devpanel_toggle(); continue; } /* "300:dev" the test panel, "320:dev still" one of its events */
#endif
    if (f == frame && !strcmp(c + 1, "marks")) { extern void tasteoffer_show(const Item *); Item it; memset(&it, 0, sizeof it); snprintf(it.id, sizeof it.id, "tt1375666"); snprintf(it.type, sizeof it.type, "movie"); tasteoffer_show(&it); continue; } /* "300:marks": the marks offered at a film's end */
    if (f == frame && !strncmp(c + 1, "say ", 4)) { toast(T(c + 5), 5000, NULL); continue; } /* "300:say No trailer available": a notice, in the app's language */
    if (f == frame && !strcmp(c + 1, "hub")) { extern void hub_open(int, const char *); hub_open(0, NULL); continue; } /* "200:hub": All channels opened as from Home */
    if (f == frame) { if (!strcmp(c + 1, "okdown")) app_key(K_OK, 1, 0); else if (!strcmp(c + 1, "okup")) app_key(K_OK, 0, 0); else { int k = script_key(c + 1); if (k) { app_key(k, 1, 0); app_key(k, 0, 0); } } } /* (okdown/okup: a held OK, for the holds) */
    else if (f + 40 == frame && !strncmp(c + 1, "hold", 4)) { app_key(K_OK, 0, 0); }
    else if (f == frame + 0 && 0) {}
    if (f == frame && !strncmp(c + 1, "hold", 4)) app_key(K_OK, 1, 0); }
}

/* development: SB_P2PTEST=p2p://<hash>/<idx> resolves a torrent; with SB_P2PCYCLES=N it then reads it like a player
   (the head, the tail, a seek to 40 %, SB_P2PREADMB MB each), closes it, and does it again N times (SB_P2PIDLE=5 stops
   the engine between cycles), then quits: start/stop cycles for leak checks (leaks --atExit on the Mac) */
static struct { int cycle, cycles; double next; volatile int readDone; char url[600]; uint64_t size; } PT;
static void *p2p_test_read(void *a) { (void)a;
#ifdef SB_MAC
  uint64_t mb = getenv("SB_P2PREADMB") ? (uint64_t)atoi(getenv("SB_P2PREADMB")) : 8, n = mb << 20, s = PT.size, mid = s / 5 * 2;
  uint64_t r[3][2] = { { 0, n - 1 }, { s > (2u << 20) ? s - (2u << 20) : 0, s - 1 }, { mid, mid + n - 1 } };
  for (int i = 0; i < 3; i++) { char cmd[1000]; Uint32 t0 = SDL_GetTicks();
    snprintf(cmd, sizeof cmd, "curl -s -o /dev/null --max-time 180 -r %llu-%llu -w '%%{http_code} %%{size_download}' '%s'", (unsigned long long)r[i][0], (unsigned long long)r[i][1], PT.url);
    FILE *f = popen(cmd, "r"); char out[64] = ""; if (f) { if (!fgets(out, sizeof out, f)) out[0] = 0; pclose(f); }
    fprintf(stderr, "[p2ptest] cycle %d read %s: %s in %.1f s\n", PT.cycle + 1, i == 0 ? "head" : i == 1 ? "tail" : "seek 40%", out, (SDL_GetTicks() - t0) / 1000.0); }
#endif
  PT.readDone = 1; return NULL; }
static void p2p_test_done(void *ud, const char *url, const char *err, uint64_t size) { (void)ud;
  if (!url) { fprintf(stderr, "[p2ptest] failed: %s\n", err); PT.readDone = 1; return; }
  fprintf(stderr, "[p2ptest] url %s %llu MB\n", url, (unsigned long long)(size >> 20));
  if (PT.cycles) { snprintf(PT.url, sizeof PT.url, "%s", url); PT.size = size; pthread_t th; if (!pthread_create(&th, NULL, p2p_test_read, NULL)) pthread_detach(th); else PT.readDone = 1; }
}
static void p2p_test_tick(int frame) {
  if (!getenv("SB_P2PTEST")) return;
  if (frame == 30) { PT.cycles = getenv("SB_P2PCYCLES") ? atoi(getenv("SB_P2PCYCLES")) : 0; p2p_resolve(getenv("SB_P2PTEST"), p2p_test_done, NULL); }
  if (frame % 120 == 0 && p2p_status()[0]) fprintf(stderr, "[p2ptest] %s\n", p2p_status());
  if (!PT.cycles) return;
  double t = SDL_GetTicks() / 1000.0;
  if (PT.readDone) { PT.readDone = 0; p2p_player_closed(); PT.cycle++; fprintf(stderr, "[p2ptest] cycle %d done\n", PT.cycle);
    double idle = getenv("SB_P2PIDLE") ? atof(getenv("SB_P2PIDLE")) : 300; PT.next = t + (PT.cycle % 2 ? idle + 4 : 2); } /* every other gap lets the engine stop */
  if (PT.next > 0 && t >= PT.next) { PT.next = 0;
    if (PT.cycle < PT.cycles) p2p_resolve(getenv("SB_P2PTEST"), p2p_test_done, NULL);
    else { fprintf(stderr, "[p2ptest] %d cycles done, quitting\n", PT.cycles); app_quit(); } }
}
static void gl_config(int cfg) { /* 0 RGBA8, 1 RGB8 (no alpha), 2 RGB565; never depth, stencil or multisampling */
  if (cfg == 2) { SDL_GL_SetAttribute(SDL_GL_RED_SIZE, 5); SDL_GL_SetAttribute(SDL_GL_GREEN_SIZE, 6); SDL_GL_SetAttribute(SDL_GL_BLUE_SIZE, 5); SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE, 0); }
  else { SDL_GL_SetAttribute(SDL_GL_RED_SIZE, 8); SDL_GL_SetAttribute(SDL_GL_GREEN_SIZE, 8); SDL_GL_SetAttribute(SDL_GL_BLUE_SIZE, 8); SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE, cfg == 1 ? 0 : 8); }
  SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 0); SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 0); SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS, 0); SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES, 0);
}
/* the memory guard, every 2 s: the TV ends an app that grows too big (it did at 340 MB of 641), so what can be made
   again goes before that: the pictures of the pages under a playing video, then more as the app or the TV gets tight
   (in front, and behind another app: #69) */
static void mem_guard(void) {
  {
      static Uint32 gAt; static int gLvl; if (SDL_GetTicks() - gAt >= 2000) { gAt = SDL_GetTicks(); int rss, swp; plat_mem_self(&rss, &swp); int fr = plat_mem_free_mb(), tot = plat_mem_total_mb();
        int lvl = 0; if (tot > 0 && rss > 0) { if (rss > tot * 30 / 100) lvl = 1; if (rss > tot * 40 / 100) lvl = 2; }
        if (fr >= 0 && fr < 60 && lvl < 1) lvl = 1; if (fr >= 0 && fr < 35) lvl = 2; /* (a 641 MB TV runs with 70-120 MB free on its own: only real shortage counts) */
        int film = player_open() && !player_page_under();
        if (lvl >= 2) { img_release_unused(4); gfx_pool_clear(); }
        else if (lvl == 1) { img_release_unused(img_budget_mb() / 2); gfx_pool_clear(); }
        else if (film) { img_release_unused(12); gfx_pool_clear(); } /* (back on the page, they come again as they are drawn) */
        { extern void sp_mem_level(int); sp_mem_level(lvl); } /* the seek previews' decoders rest while the TV is nearly out */
        if (lvl != gLvl) { fprintf(stderr, "[mem] guard %d -> %d: app %d MB, TV free %d MB of %d%s\n", gLvl, lvl, rss, fr, tot, film ? " (a film plays)" : ""); gLvl = lvl; } } }
}
static int SDLCALL bg_watch(void *ud, SDL_Event *e) { (void)ud; if (e->type == SDL_APP_WILLENTERBACKGROUND || e->type == SDL_APP_DIDENTERBACKGROUND) applog_heartbeat(0);
#if defined(SB_PHONE) || defined(SB_ANDROIDTV)
  /* a phone (and an Android TV: Home, another app, the box asleep) says when it goes behind and comes back ([life], as webOS does): a session the system ends later, out of
     sight (Home, swiped away, the film's small window closed, reclaimed), is then never taken for a kill while playing
     (crashrep.c's light_report). Straight into the log: libVLC may hold stderr at that moment */
  { static int behind; extern void applog_line(const char *);
    if (e->type == SDL_APP_WILLENTERBACKGROUND && !behind) { behind = 1; applog_line("[life] behind (out of sight)"); }
    else if (e->type == SDL_APP_DIDENTERFOREGROUND && behind) { behind = 0; applog_line("[life] back in front"); } }
#endif
  return 0; } /* (Android: the loop then stops inside SDL_PollEvent) */
int main(int argc, char **argv) {
  (void)argc; (void)argv;
  /* webOS hands a native app its launch parameters as JSON in its first argument: a phone opening it to play something
     says {"cast":1} (Android TV: the link's ?cast=1, or SB_LAUNCH_CAST) */
  app_launch_params(getenv("SB_LAUNCH_CAST") ? "{\"cast\":1}" : argc > 1 ? argv[1] : NULL);
  setlocale(LC_NUMERIC, "C");
#ifdef SB_MAC
  signal(SIGABRT, on_alarm); signal(SIGSEGV, on_alarm); signal(SIGBUS, on_alarm); /* a crash leaves a backtrace in the log */
  if (getenv("SB_ALARM")) { signal(SIGALRM, on_alarm); alarm(atoi(getenv("SB_ALARM"))); }
#elif defined(SB_WIN)
  (void)0;
#else
  if (getenv("SB_PROF")) prof_start();
  { struct sigaction sa; memset(&sa, 0, sizeof sa); sa.sa_sigaction = on_crash; sa.sa_flags = SA_SIGINFO; sigaction(SIGSEGV, &sa, NULL); sigaction(SIGBUS, &sa, NULL); sigaction(SIGILL, &sa, NULL); sigaction(SIGABRT, &sa, NULL); sigaction(SIGFPE, &sa, NULL); }
#endif /* development: a stuck run stops itself (under a debugger: with a backtrace) */
  plat_pre_init(APP_ID);
#ifdef SB_WIN
  { const char *ap = getenv("SB_ANGLE_PLATFORM"); if (!ap || !*ap) ap = getenv("NUVIO_ANGLE_PLATFORM");
    if (ap && *ap) _putenv_s("ANGLE_DEFAULT_PLATFORM", ap); }
#endif
#ifdef SB_MAC
  if (!getenv("SB_SHOW")) SDL_SetHint(SDL_HINT_MAC_BACKGROUND_APP, "1"); /* the preview takes no Dock icon and no focus */
#endif
  if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) != 0) { fprintf(stderr, "SDL_Init: %s\n", SDL_GetError()); return 1; }
#ifdef SB_MAC
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_COMPATIBILITY);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2); SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1);
#elif defined(SB_WIN)
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
#else
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
#endif
  gl_config(getenv("SB_GLCFG") ? atoi(getenv("SB_GLCFG")) : 0); /* 0 RGBA8, 1 RGB8 (no alpha), 2 RGB565: which surface the compositor takes without a copy */
  store_init(plat_data_dir()); /* before the window: the drawing size is a setting */
  if (getenv("SB_SP_SELFTEST")) { extern int sp_selftest(void); exit(sp_selftest() ? 0 : 3); } /* development: the seek previews' file rules (core/seekprev.c) */
  { extern void profiles_account_enter(const char *); extern const char *sb_user_id(void); sb_profiles_init(); { extern void p2p_server_init(void); p2p_server_init(); } profiles_account_enter(sb_user_id());
    { const char *pa = getenv("SB_PROF_ADD"); extern int profiles_add(const char *, unsigned, int, char *, size_t); char pid[12]; if (pa && *pa && sb_user_id() && profiles_add(pa, 0x7f3a9c21u, 3, pid, sizeof pid)) fprintf(stderr, "[profiles] development: a profile added (%s)\n", pid); } } /* (SB_PROF_ADD=Name: a test profile, for the account carrier's test) */ /* the person last in use (with one profile: nothing at all) */
  { extern void crashrep_start(void); crashrep_start(); } /* (a refused report dropped; one from a crash at start sent now, before the window) */
  { extern void supportcard_start(int autoReload); supportcard_start(argc > 1 && argv[1] && strstr(argv[1], "autoReload") != NULL); } /* (a real start counted for the support card; the TV relaunching it on its own is not one) */
  int memMb = plat_mem_total_mb();
  int w, h; Uint32 flags; plat_window_size(&w, &h, &flags);
  { /* always the TV's own resolution (a saved "uiRes" from older versions is ignored); SB_RES=720 draws at 1280x720
       and lets the TV scale it up, for development only */
    const char *res = getenv("SB_RES") ? getenv("SB_RES") : "full";
    int light = !strcmp(res, "720");
#ifdef SB_WEBOS
    if (light && !getenv("SB_WIN")) { w = 1280; h = 720; flags |= SDL_WINDOW_FULLSCREEN; } /* measured on a 43LK5900: a fullscreen window gets a 1280x720 surface the TV scales to the panel */
#else
    if (light) { w = 1280; h = 720; flags &= ~SDL_WINDOW_ALLOW_HIGHDPI; } /* the preview shows the real 1280x720 drawing */
#endif
    fprintf(stderr, "[start] %d MB of RAM, drawing size %s%s\n", memMb, light ? "720p light" : "full", ""); }
  crashrep_stage("window"); /* (where a start that never comes up stopped: the next start reports it) */
  SDL_Window *win = SDL_CreateWindow("Stremio Origin", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, w, h, flags);
  SDL_GLContext ctx = win ? SDL_GL_CreateContext(win) : NULL;
#ifdef SB_WIN
  if (!ctx) {
    fprintf(stderr, "[start] GLES 3.0 context failed (%s): falling back to GLES 2.0\n", SDL_GetError());
    if (win) SDL_DestroyWindow(win);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    win = SDL_CreateWindow("Stremio Origin", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, w, h, flags);
    ctx = win ? SDL_GL_CreateContext(win) : NULL;
  }
#endif
  /* a TV that refuses the surface asked for gets plainer ones (8-bit colour with alpha, then 16-bit), as apps known to
     start on the oldest sets do; a TV that takes the first never comes here */
  for (int i = 0; !ctx && i < 2; i++) {
    fprintf(stderr, "[start] surface refused (%s): trying %s\n", SDL_GetError(), i ? "RGB565" : "RGBA8888, nothing else");
    if (win) SDL_DestroyWindow(win);
    gl_config(i ? 2 : 0); win = SDL_CreateWindow("Stremio Origin", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, w, h, flags); ctx = win ? SDL_GL_CreateContext(win) : NULL;
  }
#ifdef SB_MAC
  if (win && getenv("SB_SHOW")) { SDL_ShowWindow(win); SDL_RaiseWindow(win); } /* (started from a terminal it could stay behind, a Dock icon with no window in view) */
#endif
  if (!win) { fprintf(stderr, "window: %s\n", SDL_GetError()); return 1; }
  if (!ctx) { fprintf(stderr, "context: %s\n", SDL_GetError()); return 1; }
#ifdef SB_MAC
  SDL_GL_SetSwapInterval(0); /* the Mac swap blocks for ever on an occluded window with vsync; the loop paces itself */
#elif defined(SB_WIN)
  fprintf(stderr, "[gpu] GL_VENDOR=%s | GL_RENDERER=%s | GL_VERSION=%s\n",
          glGetString(GL_VENDOR), glGetString(GL_RENDERER), glGetString(GL_VERSION));
  vsyncOn = getenv("SB_VSYNC") ? atoi(getenv("SB_VSYNC")) : 1;
  SDL_GL_SetSwapInterval(vsyncOn);
  pace_init();
#else
  vsyncOn = getenv("SB_VSYNC") ? atoi(getenv("SB_VSYNC")) : 0;
  SDL_GL_SetSwapInterval(vsyncOn); /* measured on the TV: with vsync the driver blocks a whole extra frame at the first GL call; the loop paces itself instead */
  pace_init();
#endif
  plat_post_window(win);
  SDL_StopTextInput();
  int dw, dh; SDL_GL_GetDrawableSize(win, &dw, &dh);
  fprintf(stderr, "[start] %s window %dx%d drawable %dx%d\n", plat_device_name(), w, h, dw, dh);
  crashrep_stage("gpu"); if (!gfx_init(dw, dh)) return 1;
#ifdef SB_WIN
  { extern void video_win_set_window_handle(void *sdlWindow); video_win_set_window_handle(win); }
  win_smtc_init(win);
#endif
#ifdef SB_WIN
  { int vw, vh; gfx_view(NULL, NULL, &vw, &vh); video_set_surface(vw, vh); }
#else
  video_set_surface(dw, dh); /* the TV reads the video plane's rectangle in the drawable's pixels (720p light: 1280x720) */
#endif
#ifdef SB_MAC
  if (SDL_GetWindowFlags(win) & SDL_WINDOW_HIDDEN) { /* a hidden window has no screen to draw to: draw into a picture the size the window would have */
    if (getenv("SB_SHOW") == NULL) { float k = (flags & SDL_WINDOW_ALLOW_HIGHDPI) ? 2.0f : 1.0f; dw = (int)(w * k); dh = (int)(h * k); gfx_resize(dw, dh); }
    static GfxTarget screen; if (gfx_target_create(&screen, dw, dh)) gfx_set_screen_fbo(screen.fbo); else fprintf(stderr, "[start] no offscreen picture: the window stays hidden and blank\n"); }
#endif
  /* data + the services */
  crashrep_stage("network"); char p[1100]; snprintf(p, sizeof p, "%s/cacert.pem", plat_asset_dir()); net_init(p);
#ifdef SB_WEBOS
  cache_prune_start(40); /* the app partition is small and shared with every app's install */
#elif defined(SB_WIN)
  cache_prune_start(1000);
#else
  cache_prune_start(400);
#endif
  snprintf(p, sizeof p, "%s/cache", store_data_dir()); img_init(p); img_set_draw_scale(gfx_scale());
  if (memMb > 0) img_set_budget_mb(memMb < 1200 ? 40 : memMb < 3000 ? 128 : 192); /* pictures under the RAM the TV has (the shared atlas, backdrop and text add ~20 MB) */
  sb_img_quality_apply();
  i18n_init(plat_asset_dir(), getenv("SB_LANG") ? getenv("SB_LANG") : store_get("uiLang", "auto")); /* SB_LANG=ar: development */
#ifdef SB_WIN
  crashrep_stage("fonts"); if (!text_init(plat_asset_dir(), gfx_scale() < 1.0f ? 1.0f : gfx_scale())) return 1;
#else
  crashrep_stage("fonts"); if (!text_init(plat_asset_dir(), gfx_scale())) return 1;
#endif
  if (getenv("SB_WHOS_FIT")) { extern int whos_fit_check(const char *assetDir); int bad = whos_fit_check(plat_asset_dir()); return bad ? 2 : 0; } /* (development / test: the words of the profiles pages in every language) */
  if (getenv("SB_CRASHCARD_FIT")) { extern int crashcard_fit_check(const char *assetDir); int bad = crashcard_fit_check(plat_asset_dir()); return bad ? 2 : 0; } /* (development / test: the crash card's words in every language) */
  if (getenv("SB_STUDIO_FIT")) { extern int studio_fit_check(const char *assetDir); int bad = studio_fit_check(plat_asset_dir()); return bad ? 2 : 0; } /* (development / test: the Appearance studio's words in every language against their boxes) */
  if (getenv("SB_PSTUDIO_FIT")) { extern int pstudio_fit_check(const char *assetDir); int bad = pstudio_fit_check(plat_asset_dir()); return bad ? 2 : 0; } /* (development / test: the Player studio's words in every language) */
  if (getenv("SB_TASTE_FIT")) { extern int taste_fit_check(const char *assetDir); return taste_fit_check(plat_asset_dir()) ? 2 : 0; } /* (development / test: Taste's words in every language against their places) */
  if (getenv("SB_SUPCARD_FIT")) { extern int supportcard_fit_check(const char *assetDir); int bad = supportcard_fit_check(plat_asset_dir()); return bad ? 2 : 0; } /* (development / test: the support card's words in every language against the card) */
  text_set_rtl(i18n_rtl()); icon_init(plat_asset_dir()); sb_init(); { extern void taste_init(void); taste_init(); } /* (Taste: after the store and the profiles) */
  crashrep_stage("account"); app_init(); player_init(); crashrep_stage("frame");
  app_register(SCR_LOGIN, &loginScreen); app_register(SCR_HOME, &homeScreen); app_register(SCR_DISC, &discScreen); app_register(SCR_LIB, &libScreen);
  app_register(SCR_DETAIL, &detailScreen); app_register(SCR_SIM, &simScreen); app_register(SCR_SEARCH, &searchScreen); app_register(SCR_SET, &setScreen); app_register(SCR_CAL, &calScreen); app_register(SCR_FOLD, &foldScreen); app_register(SCR_FOLDER, &folderScreen); app_register(SCR_DL, &downloadsScreen); app_card_menu_hook = cwmenu_show;
  if (sb_signed_in() || getenv("SB_SKIP_LOGIN")) { app_go(SCR_HOME, NULL, 1); splash_start(1, 0); } /* SB_SKIP_LOGIN: the default rows without an account (development) */
  else { app_splash_done = 1; app_go(SCR_LOGIN, NULL, 1); }

  const char *shot = getenv("SB_SHOT"); int shotAt = shot ? atoi(getenv("SB_SHOT_FRAME") ? getenv("SB_SHOT_FRAME") : "40") : -1;
  const char *script = getenv("SB_SCRIPT");
  Uint32 last = SDL_GetTicks(), fpsT = last; int frames = 0, fps = 0, frame = 0;
  fprintf(stderr, "[loop] start, signed in: %d\n", sb_signed_in());
  stress_init();
#ifdef SB_MAC
  if (stress_on()) pace_init();
#endif
#ifdef SB_WIN
  win_start(win);
  #define PTR_X(x) gfx_page_x((float)(x) * dw / w)
  #define PTR_Y(y) gfx_page_y((float)(y) * dh / h)
#else
  #define PTR_X(x) ((x) * SB_W / w)
  #define PTR_Y(y) ((y) * SB_H / h)
#endif
#ifdef SB_WIN
  winLive.win = win; winLive.w = &w; winLive.h = &h; winLive.dw = &dw; winLive.dh = &dh; winLive.vsync = vsyncOn; SDL_AddEventWatch(win_live_watch, NULL);
#endif
  SDL_AddEventWatch(bg_watch, NULL); /* (going behind: the watchdog told at once, before a system that stops the loop does) */
  while (!app_quitting()) {
    SDL_Event e; Uint32 tEv0 = SDL_GetTicks();
    while (SDL_PollEvent(&e)) {
      if (getenv("SB_EVLOG") || frame < 120) if (e.type == SDL_QUIT || e.type == SDL_KEYDOWN || e.type == SDL_KEYUP || e.type == SDL_WINDOWEVENT) fprintf(stderr, "[ev] type=%d%s sc=%d sym=%d win=%d\n", e.type, e.type == SDL_QUIT ? " QUIT" : "", e.type == SDL_KEYDOWN || e.type == SDL_KEYUP ? e.key.keysym.scancode : 0, e.type == SDL_KEYDOWN || e.type == SDL_KEYUP ? e.key.keysym.sym : 0, e.type == SDL_WINDOWEVENT ? e.window.event : 0);
      if (e.type == SDL_QUIT) { fprintf(stderr, "[exit] SDL_QUIT\n"); app_quit(); }
      else if (e.type == SDL_KEYDOWN || e.type == SDL_KEYUP) {
#ifdef SB_WIN
        if (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_F12) { if (!e.key.repeat) devpanel_toggle(); continue; } /* the test panel */
        if (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_F11 && !e.key.repeat) {
          win_toggle_fullscreen_resize(win);
          continue;
        }
        if (devpanel_key(e.key.keysym.sym, e.type == SDL_KEYDOWN)) continue;
        if (e.type == SDL_KEYDOWN && SDL_IsTextInputActive()) {
          SDL_Keymod mod = SDL_GetModState();
          SDL_Keycode sym = e.key.keysym.sym;
          if (((mod & KMOD_CTRL) && sym == SDLK_v) || ((mod & KMOD_SHIFT) && sym == SDLK_INSERT)) {
            char *clip = SDL_GetClipboardText();
            if (clip) { if (clip[0]) app_text(clip); SDL_free(clip); }
            continue;
          }
        }
#endif
        int k = plat_map_key(&e.key);
        if (k == K_BACK && e.key.keysym.sym == SDLK_ESCAPE && e.type == SDL_KEYDOWN && SCR == SCR_LOGIN) app_quit();
        if (!k && e.type == SDL_KEYDOWN && SDL_IsTextInputActive() && (e.key.keysym.sym == SDLK_BACKSPACE || e.key.keysym.sym == SDLK_DELETE || e.key.keysym.scancode == SDL_SCANCODE_BACKSPACE)) { app_text("\b"); continue; } /* (#113: the TV's on-screen keyboard's delete, typing: a character off, as the remote's Back does) */
        if (k) app_key(k, e.type == SDL_KEYDOWN, e.key.repeat);
        /* the remote's number keys: digits typed into whatever takes text (a sign-in field, Search, a profile's name,
           the lock's code); with a real keyboard's text input on, its own text event brings them instead */
        else if (e.type == SDL_KEYDOWN && !SDL_IsTextInputActive()) { SDL_Scancode sc = e.key.keysym.scancode; SDL_Keycode sy = e.key.keysym.sym; int d = -1;
          if (sy >= SDLK_0 && sy <= SDLK_9) d = (int)(sy - SDLK_0); else if (sc >= SDL_SCANCODE_1 && sc <= SDL_SCANCODE_9) d = 1 + (int)(sc - SDL_SCANCODE_1); else if (sc == SDL_SCANCODE_0) d = 0;
          else if (sc >= SDL_SCANCODE_KP_1 && sc <= SDL_SCANCODE_KP_9) d = 1 + (int)(sc - SDL_SCANCODE_KP_1); else if (sc == SDL_SCANCODE_KP_0) d = 0;
          if (d >= 0) { char t[2] = { (char)('0' + d), 0 }; app_text(t); } } }
#ifdef SB_WIN
      else if (devpanel_on() && e.type == SDL_TEXTINPUT) {}
#endif
      else if (e.type == SDL_TEXTINPUT) app_text(e.text.text);
      else if (script && (e.type == SDL_MOUSEMOTION || e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEBUTTONUP || e.type == SDL_MOUSEWHEEL)) {} /* a scripted run: the real mouse stays out */
#ifdef SB_WIN
      else if (devpanel_on() && e.type == SDL_MOUSEMOTION) { if (e.motion.x || e.motion.y) devpanel_ptr(PTR_X(e.motion.x), PTR_Y(e.motion.y)); }
      else if (devpanel_on() && e.type == SDL_MOUSEBUTTONDOWN) {}
      else if (devpanel_on() && e.type == SDL_MOUSEBUTTONUP) { if (e.button.button == SDL_BUTTON_LEFT) devpanel_click(PTR_X(e.button.x), PTR_Y(e.button.y)); }
      else if (devpanel_on() && e.type == SDL_MOUSEWHEEL) devpanel_wheel(e.wheel.y ? (float)e.wheel.y : 0);
#endif
      else if (e.type == SDL_MOUSEMOTION) { if (e.motion.x || e.motion.y) app_pointer_move(PTR_X(e.motion.x), PTR_Y(e.motion.y)); }
      else if (e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEBUTTONUP) { if (e.button.button == SDL_BUTTON_LEFT) app_pointer_button(e.type == SDL_MOUSEBUTTONDOWN, PTR_X(e.button.x), PTR_Y(e.button.y)); }
#ifdef SB_WIN
      else if (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_LEAVE) app_pointer_system(0); /* (on the title bar or out: Windows' own pointer alone) */
#endif
      else if (e.type == SDL_MOUSEWHEEL) app_pointer_wheel((float)e.wheel.x, (float)e.wheel.y);
      else if (e.type == SDL_WINDOWEVENT && (e.window.event == SDL_WINDOWEVENT_SIZE_CHANGED || e.window.event == SDL_WINDOWEVENT_RESIZED || e.window.event == SDL_WINDOWEVENT_DISPLAY_CHANGED || e.window.event == SDL_WINDOWEVENT_RESTORED || e.window.event == SDL_WINDOWEVENT_MAXIMIZED || e.window.event == SDL_WINDOWEVENT_MOVED)) {
#ifdef SB_WIN
        win_rescale_sync(win, &w, &h, &dw, &dh, e.window.event != SDL_WINDOWEVENT_MOVED);
#else
        if (e.window.event == SDL_WINDOWEVENT_SIZE_CHANGED) {
          SDL_GetWindowSize(win, &w, &h); SDL_GL_GetDrawableSize(win, &dw, &dh); gfx_resize(dw, dh); video_set_surface(dw, dh);
        }
#endif
      }
    }
#ifdef SB_WIN
    {
      static Uint32 lastMonPoll;
      Uint32 n_ = SDL_GetTicks();
      if (!lastMonPoll || n_ - lastMonPoll >= 500u) {
        lastMonPoll = n_;
        win_rescale_sync(win, &w, &h, &dw, &dh, 0);
      }
      win_smtc_tick(); win_discord_tick(); win_hint_tick();
    }
#endif
    Uint32 now = SDL_GetTicks(); float dt = (now - last) / 1000.0f, dtReal = dt; last = now; /* (dtReal: behind another app, the time as it went: #69) */
    { float pp = (float)pace_period() / 1000.0f; if (pp <= 0) pp = 1 / 60.0f; /* motion on the 60 Hz clock: an on-time frame is one period (no millisecond jitter); a slow one moves it 3 periods at most (no jump) */
      if (dt > pp * 0.5f && dt < pp * 1.5f) dt = pp; else if (dt > pp * 3) dt = pp * 3; }
    static int profSlow = -1; if (profSlow < 0) profSlow = getenv("SB_PROF") && !strcmp(getenv("SB_PROF"), "slow"); int profMark = profN; /* SB_PROF=slow: only frames over 30 ms keep their samples */
    Uint32 tEv = SDL_GetTicks() - tEv0;
    applog_heartbeat(app_focused() && !app_behind() && crashrep_power_on()); /* (the freeze watchdog: a pass of the loop; watched only in front, with the focus, the TV on) */
    Uint32 tP0 = SDL_GetTicks(); net_pump(); sb_meta_tick(); Uint32 tNet = SDL_GetTicks() - tP0; store_pump(); { extern void coll_pump(void); coll_pump(); } p2p_pump();
    if (app_behind()) { app_tick_behind(dtReal < 0.25f ? dtReal : 0.25f); mem_guard(); if (app_behind()) SDL_WaitEventTimeout(NULL, 100); continue; } /* behind another app (#69): nothing drawn, no pictures, no pace; a key or the focus wakes it at once (and back in front: drawn at once) */
    img_frame(); Uint32 tI0 = SDL_GetTicks(); img_pump(); Uint32 tImg = SDL_GetTicks() - tI0; static double accPre; double accPreFrame = SDL_GetTicks() - tP0 + tEv; accPre += accPreFrame;
    run_script(script, frame); stress_tick();
    { static int hangAt = -2; if (hangAt == -2) hangAt = getenv("SB_HANG_AT") ? atoi(getenv("SB_HANG_AT")) : -1; if (frame == hangAt) { fprintf(stderr, "[dev] a 20 s freeze, to test its report\n"); SDL_Delay(20000); } } /* development: the main loop stuck at that frame */
    { static int crashAt = -2; if (crashAt == -2) crashAt = getenv("SB_CRASH_AT") ? atoi(getenv("SB_CRASH_AT")) : -1; /* development: a crash at that frame, to test its report */
      if (crashAt >= 0 && frame == crashAt) crash_deep(3);
      static int bundleAt = -2; if (bundleAt == -2) bundleAt = getenv("SB_BUNDLE_OUT") ? 400 : -1; /* development: what Share logs would send, written to a file */
      { static int shareAt = -2, said; if (shareAt == -2) shareAt = getenv("SB_SHARE_AT") ? atoi(getenv("SB_SHARE_AT")) : -1; /* development: Share logs at that frame, its code in the log */
        if (shareAt >= 0 && frame == shareAt) { if (getenv("SB_SHARE_NOTE")) applog_share_note(getenv("SB_SHARE_NOTE")); applog_share_start(); } /* (SB_SHARE_NOTE: the optional line, for testing) */
        if (shareAt >= 0 && frame > shareAt && !said) { char o[64]; int st = applog_share_state(o, sizeof o); if (st != 0) { said = 1; fprintf(stderr, "[dev] share %s: %s\n", st > 0 ? "code" : "failed", o); } } }
      if (frame == bundleAt) { extern char *applog_bundle(void); char *bb = applog_bundle(); FILE *bf = fopen(getenv("SB_BUNDLE_OUT"), "w"); if (bf && bb) fputs(bb, bf); if (bf) fclose(bf); free(bb); } }
    p2p_test_tick(frame); /* development: SB_P2PTEST / SB_P2PCYCLES */
    { static int lt = -1; if (lt < 0) lt = getenv("SB_LIVE_TEST") ? 0 : 9; /* development: SB_LIVE_TEST=1 tunes in to the first channel of the first live catalog after 9 s, SB_LIVE_ZAP=1 then switches to the next one 12 s later */
      if (lt == 0 && frame == 90) { live_refresh(1); lt = 1; fprintf(stderr, "[live] test: %d live catalogs\n", live_catalogs()); }
      else if (lt == 1 && SDL_GetTicks() > 9000) { for (int c = 0; c < live_catalogs(); c++) { const LiveCh *ch; int n = live_catalog(c, NULL, &ch); if (n > 0) { fprintf(stderr, "[live] test: catalog %d, %d channels\n", c, n); Item t; live_item(&ch[0], &t); live_start(&t, NULL, 0, 0); lt = 2; break; } } }
      else if (lt == 2 && getenv("SB_LIVE_ZAP") && SDL_GetTicks() > 21000) { live_zap(1); lt = 9; } }
    if (frame == (getenv("SB_OPEN_AT") ? atoi(getenv("SB_OPEN_AT")) : 120) && getenv("SB_OPEN")) { /* development: SB_OPEN="detail:movie:tt0241527" | "lib" | "coll:t1241" opens that screen */
      const char *o = getenv("SB_OPEN"); DetailParams dp; memset(&dp, 0, sizeof dp);
      if (!strncmp(o, "rev:", 4)) { Item ri; memset(&ri, 0, sizeof ri); char ty[16]; char rid[64]; int ss = 0, ee = 0; /* (development: SB_OPEN="rev:series:tt123:1:2" opens an episode's reviews, "rev:movie:tt123" a film's) */
        if (sscanf(o + 4, "%15[^:]:%63[^:]:%d:%d", ty, rid, &ss, &ee) >= 2) { snprintf(ri.type, sizeof ri.type, "%s", ty); snprintf(ri.id, sizeof ri.id, "%s", rid); if (ee > 0) { snprintf(ri.videoId, sizeof ri.videoId, "%s:%d:%d", rid, ss, ee); ri.ep = 1; } else snprintf(ri.videoId, sizeof ri.videoId, "%s", rid);
          extern void revpanel_show(const Item *, int, float, float, float, float, float); revpanel_show(&ri, 0, 0, 0, 0, 0, 0); } }
      if (!strncmp(o, "detail:", 7)) { const char *c = strchr(o + 7, ':'); if (c) { snprintf(dp.it.type, sizeof dp.it.type, "%.*s", (int)(c - o - 7), o + 7); snprintf(dp.it.id, sizeof dp.it.id, "%s", c + 1); app_go(SCR_DETAIL, &dp, 0); } }
      else if (!strncmp(o, "coll:", 5)) { snprintf(dp.it.type, sizeof dp.it.type, "collection"); snprintf(dp.it.id, sizeof dp.it.id, "%s", o); app_go(SCR_SIM, &dp, 0); }
      else if (!strcmp(o, "lib")) app_go(SCR_LIB, NULL, 0);
      else if (!strcmp(o, "disc")) app_go(SCR_FOLD, NULL, 0); else if (!strcmp(o, "cats")) app_go(SCR_DISC, NULL, 0); else if (!strcmp(o, "cal")) app_go(SCR_CAL, NULL, 0); else if (!strcmp(o, "dl")) app_go(SCR_DL, NULL, 0);
      else if (!strncmp(o, "streams:", 8) || !strncmp(o, "menu:", 5)) { /* "streams:movie:tt1375666:Inception" its sources, "menu:..." its card's menu */
        Item si; memset(&si, 0, sizeof si); int sm = o[0] == 's'; if (sscanf(o + (sm ? 8 : 5), "%15[^:]:%63[^:]:%99[^\n]", si.type, si.id, si.name) >= 2) { extern void streams_show(const char *, const char *, const char *, const char *, const char *), cwmenu_show(const Item *); if (sm) streams_show(si.type, si.id, si.id, si.name, NULL); else cwmenu_show(&si); } }
      else if (!strncmp(o, "night:", 6)) { extern void nightcard_open(const Item *); char nb[300], *np; snprintf(nb, sizeof nb, "%s", o + 6); /* "night:tt1375666:Inception,tt0816692:Interstellar" */
        for (np = strtok(nb, ","); np; np = strtok(NULL, ",")) { Item ni; memset(&ni, 0, sizeof ni); snprintf(ni.type, sizeof ni.type, "movie"); if (sscanf(np, "%63[^:]:%99[^\n]", ni.id, ni.name) == 2) nightcard_open(&ni); } }
      else if (!strcmp(o, "whos")) { extern void whos_open(int manage); whos_open(0); }
      else if (!strcmp(o, "logs")) { extern void logcard_show(void); logcard_show(); } /* (the Share logs card) */
      else if (!strncmp(o, "settings:", 9)) { extern void settings_dev_open(const char *spec); app_go(SCR_SET, NULL, 0); settings_dev_open(o + 9); }
      else if (!strncmp(o, "search:", 7)) { extern void search_dev_query(const char *q); app_go(SCR_SEARCH, NULL, 0); search_dev_query(o + 7); }
      fprintf(stderr, "[dev] opened %s\n", o); }
    { static const char *sl = (const char *)1; if (sl == (const char *)1) sl = getenv("SB_SHOTS"); /* development: SB_SHOTS="600:/tmp/a.png,900:/tmp/b.png" */
      for (const char *q = sl; q && *q;) { int fr = atoi(q); const char *c = strchr(q, ':'), *e = strchr(q, ','); if (!c) break; if (fr == (int)frame) { char pth[512]; size_t n = e ? (size_t)(e - c - 1) : strlen(c + 1); if (n >= sizeof pth) n = sizeof pth - 1; memcpy(pth, c + 1, n); pth[n] = 0; screenshot(pth, dw, dh); } q = e ? e + 1 : NULL; } }
    if (frame >= 90 && app_dev_play[0]) { Stream st; memset(&st, 0, sizeof st); snprintf(st.url, sizeof st.url, "%s", app_dev_play); snprintf(st.name, sizeof st.name, "Dev\n1080p"); snprintf(st.title, sizeof st.title, "%s", app_dev_title[0] ? app_dev_title : "Development stream"); snprintf(st.addon, sizeof st.addon, "Torrentio"); app_dev_play[0] = 0; app_play(&st, "movie", "tt0000009", "", 0); } /* development builds: launch params devPlay (on screen, through the TV's launcher) */
    if (frame == 90 && getenv("SB_PLAY_FROM")) play_from_addon(); /* development: the first stream an addon gives, as its row would play it */
    if (frame == 90 && getenv("SB_PLAY")) { Stream st; memset(&st, 0, sizeof st); snprintf(st.url, sizeof st.url, "%s", getenv("SB_PLAY")); snprintf(st.name, sizeof st.name, "Dev\n1080p"); snprintf(st.title, sizeof st.title, "%s", getenv("SB_PLAY_TITLE") ? getenv("SB_PLAY_TITLE") : "Development stream HDR10 DDP 5.1"); snprintf(st.addon, sizeof st.addon, "Torrentio"); if (getenv("SB_PLAY_HDRS")) { snprintf(st.hdrs, sizeof st.hdrs, "%s", getenv("SB_PLAY_HDRS")); for (char *c = st.hdrs; *c; c++) if (*c == '|') *c = '\n'; } /* SB_PLAY_HDRS="Name: v|Name2: v": the stream's own headers */ app_play(&st, getenv("SB_PLAY_TYPE") ? getenv("SB_PLAY_TYPE") : "movie", getenv("SB_PLAY_ID") ? getenv("SB_PLAY_ID") : "tt27369017", getenv("SB_PLAY_VID") ? getenv("SB_PLAY_VID") : "", 0); } /* development: play a stream straight away */
    Uint32 tCpu0 = SDL_GetTicks();
    text_frame_begin();
    video_ss_tick(); /* (the TV's screen-saver request from the first menu: a few flag checks a frame) */
    { extern void crashrep_tick(void); crashrep_tick(); } /* (a waiting crash report, once the app has run a few seconds) */
    app_tick(dt); splash_tick(dt);
    Uint32 tA = SDL_GetTicks();
#ifdef SB_WIN
    { extern void video_win_page_begin(void); video_win_page_begin(); } /* (in the app's window, or over the film's own) */
#endif
    { extern uint32_t hub_frame_clear(uint32_t page, int live); int lv = player_live(); gfx_begin(hub_frame_clear(lv ? RGBA(0, 0, 0, 0) : PAGE, lv)); } /* the video plane shows through the transparent window; All channels covering it all: cleared to its own colour (its base then costs nothing) */
#ifdef SB_MAC
    { extern void video_mac_underlay(void); video_mac_underlay(); } /* the preview's playing picture, first, where the TV's plane would be under the window */
#elif defined(SB_WIN)
    { extern void video_win_underlay(void); video_win_underlay(); }
#endif
    { static int bench = -2, benchCalls = 0; if (bench == -2) { bench = getenv("SB_BENCH") ? atoi(getenv("SB_BENCH")) : -1; benchCalls = getenv("SB_BENCHCALLS") ? atoi(getenv("SB_BENCHCALLS")) : 0; }
      static GLuint bt[64]; static int btN = -1; if (btN < 0) { btN = getenv("SB_BENCHTEX") ? atoi(getenv("SB_BENCHTEX")) : 0; if (btN > 64) btN = 64; int ch = getenv("SB_BENCHTEX_ALPHA") ? 1 : 4, tw = getenv("SB_BENCHTEX_W") ? atoi(getenv("SB_BENCHTEX_W")) : 300, th = getenv("SB_BENCHTEX_H") ? atoi(getenv("SB_BENCHTEX_H")) : 40; int lin = getenv("SB_BENCHTEX_NEAREST") ? 0 : 1;
        unsigned char *px = malloc((size_t)tw * th * ch); for (int i = 0; i < btN; i++) { memset(px, 40 + i * 5, (size_t)tw * th * ch); bt[i] = gfx_tex_create(px, tw, th, ch, lin); } free(px); } /* SB_BENCHTEX=N: N distinct textures bound per frame */
      if (bench >= 0) { for (int i = 0; i < btN; i++) { if (getenv("SB_BENCHTEX_ALPHA")) gfx_alpha_tex(bt[i], 40 + (i % 8) * 230, 100 + (i / 8) * 60, 200, 40, WHITE_A(255)); else gfx_image(bt[i], 40 + (i % 8) * 230, 100 + (i / 8) * 60, 200, 40, 0, WHITE_A(255), 0, 0, 1, 1); }
        for (int i = 0; i < bench; i++) gfx_rrect(40 + (i % 40) * 46, 40 + (i / 40) * 46, 40, 40, 8, RGB(60 + i % 100, 80, 160)); /* one call, many small quads */
        for (int i = 0; i < benchCalls; i++) { gfx_rrect(40 + (i % 40) * 46, 600 + (i / 40) * 46, 40, 40, 8, RGB(160, 80, 60)); gfx_flush(); } /* many calls */
        { extern void bench_uniform(int, int, int); static int nu = -1; if (nu < 0) nu = getenv("SB_BENCHUNI") ? atoi(getenv("SB_BENCHUNI")) : 0; if (nu) { int dw, dh; SDL_GL_GetDrawableSize(win, &dw, &dh); bench_uniform(nu, dw, dh); } }
        if (getenv("SB_BENCHBIG")) for (int i = 0; i < atoi(getenv("SB_BENCHBIG")); i++) { gfx_rect(0, 0, SB_W, SB_H, RGBA(20, 20, 40, 120)); gfx_flush(); } } /* full-screen layers */
      else { app_draw(); splash_draw(); app_clock_top(); castlink_draw(); nerds_draw(); if (getenv("SB_FONTCARD")) { extern void player_dev_fontcard(int k); player_dev_fontcard(atoi(getenv("SB_FONTCARD"))); } } }
    Uint32 tB = SDL_GetTicks(); static double accTick, accDraw, accEnd, accPump; accTick += tA - tCpu0; accDraw += tB - tA;
    if (getenv("SB_STATS")) { char fs[96]; snprintf(fs, sizeof fs, "%d fps  %d calls  %d quads  %d MB", fps, gfx_draw_calls(), gfx_quads(), img_used_mb()); text_draw(fs, 1870, 1030, 22, 500, WHITE_A(120), 0, 0, ALIGN_RIGHT); }
#ifdef SB_WIN
    { extern void format_hud_draw(void); format_hud_draw(); }
    if (!devpanel_on()) app_pointer_draw();
    devpanel_draw(dt);
#endif
    gfx_end();
    Uint32 tC = SDL_GetTicks(); accEnd += tC - tB;
    img_release_unused(0);
    Uint32 tCpu1 = SDL_GetTicks(); accPump += tCpu1 - tC;
    static int glFinishDev = -1; if (glFinishDev < 0) glFinishDev = getenv("SB_GLFINISH") != NULL; /* development: the GPU's own time shows as "gpu" */
    Uint64 tG0 = SDL_GetPerformanceCounter(); if (glFinishDev) glFinish(); Uint64 tG1 = SDL_GetPerformanceCounter();
#ifdef SB_WIN
    { extern void video_win_page_swap(SDL_Window *w); video_win_page_swap(win); }
#else
    SDL_GL_SwapWindow(win);
#endif
    Uint32 tSwap = SDL_GetTicks();
    { /* the rate the screen really takes frames at: a webOS 4 TV takes 48 a second, not its panel's 60 (paced at 60, a
         fifth of the frames were never shown and all motion ran at four fifths of its speed). Measured once, at the first
         quiet moment (nothing pressed for 3 s, after the start): 60 frames with the driver waiting for the screen, their
         median; then the loop paces itself again, at that rate */
#if !defined(SB_MAC) && !defined(SB_WIN)
      extern int app_pace_again_asked(void); static int hzState = -1, hzTries; static Uint64 hzLast; static float hzIv[60]; static int hzN; static Uint32 hzNext;
      if (hzState < 0) hzState = !vsyncOn && !getenv("SB_HZ") && !getenv("SB_PACE") ? (plat_display_hz() > 0 ? 4 : 0) : 3;
      /* a platform that knows the rate it composes at (Android TV: the display mode, the video's own while one plays
         with its rate matched) is paced by it, read again every 2 s while no film is open, never timed: a busy box or an
         emulator timed 20 ms frames on a 60 Hz display and ran the app at 50. Only 48, 50 or 60, as timing finds them
         (any other rate keeps the pace as it is: a 120 Hz panel stays at 60) */
      if (hzState == 4 && SDL_GetTicks() >= hzNext && !player_open()) { static int hzCur = 60; hzNext = SDL_GetTicks() + 2000; int dh = plat_display_hz();
        int hz = dh == 48 || dh == 50 || dh == 60 ? dh : 0; /* (rounded: 47.95, 59.94 too) */ if (hz && hz != hzCur) { hzCur = hz; pace_set_hz(hz); } }
      if (hzState == 2 && app_pace_again_asked()) { hzState = 0; hzTries = 0; hzNext = SDL_GetTicks() + 1500; } /* the TV may have changed its rate (LG sets its panel to the last video's: 50 or 60): measured again */
      if (hzState == 0 && frame > 300 && SDL_GetTicks() >= hzNext && app_idle() > 3 && !player_open() && app_focused()) { int q, w; img_queue_stats(&q, &w); if (q || w) goto hzDone; /* (pictures still coming: not quiet) */ hzState = 1; hzLast = 0; hzN = 0; SDL_GL_SetSwapInterval(1); }
      else if (hzState == 1) { Uint64 c = SDL_GetPerformanceCounter(); if (hzLast) hzIv[hzN++] = (float)((double)(c - hzLast) * 1000.0 / (double)SDL_GetPerformanceFrequency()); hzLast = c;
        if (app_idle() < 0.5f || !app_focused()) { hzState = 0; SDL_GL_SetSwapInterval(0); } /* a key, or the TV's focus elsewhere (an overlay, another app): measured again at the next quiet moment */
        else if (hzN == 60) { hzState = 2; SDL_GL_SetSwapInterval(0);
          for (int i = 1; i < hzN; i++) { float x = hzIv[i]; int j = i - 1; while (j >= 0 && hzIv[j] > x) { hzIv[j + 1] = hzIv[j]; j--; } hzIv[j + 1] = x; }
          float med = hzIv[hzN / 4], best = 1e9f; /* (the quicker quarter: a frame that waits on the app is not the screen) */
#ifdef SB_WEBOS
          med = hzIv[hzN / 2]; /* (webOS: the middle one. Its quicker quarter came out at 20.1 ms on a TV that shows 48 (20.8 ms): paced at 50 its frames still came every 20.9 ms, the worst ones 24-25 ms; at 48 they come in step) */
#endif
          static const int R[] = { 48, 50, 60 }; int hz = 0;
          for (int i = 0; i < 3; i++) { float d = fabsf(1000.0f / R[i] - med); if (d < best && d < 0.6f) { best = d; hz = R[i]; } }
          fprintf(stderr, "[pace] frames reach the screen every %.1f ms (%.1f to %.1f)\n", med, hzIv[hzN / 10], hzIv[hzN - 1 - hzN / 10]); if (hz) pace_set_hz(hz); else { if (++hzTries < 30) { hzState = 0; hzNext = SDL_GetTicks() + 20000; }
#ifdef SB_WEBOS
            if (med > 1000.0f / 48 + 0.6f && hzTries == 1) { pace_set_hz(48); fprintf(stderr, "[pace] no rate matched (busy): paced at 48 meanwhile, measured again later\n"); } /* (webOS shows an app's frames at 48 at most, and its frames came slower still: aimed at 60 they alternate 21 and 33 ms, a judder; held at 48 each comes in step with the screen) */
#endif
          } } } /* (no rate matched: something was still busy; again in 20 s) */
      hzDone:;
#endif
    }
    { static int first = 1, ms = 30; if (first) { first = 0; ms = getenv("SB_PROF_MS") ? atoi(getenv("SB_PROF_MS")) : 30; if (profSlow) profMark = 0; } /* start-up is not a frame */
      if (profSlow && (double)(tSwap - tCpu0) + accPreFrame < ms) profN = profMark; }
    { /* SB_SLOWLOG: every frame over the period says where its time went (at most 20 lines a second) */
      static int slowLog = -1; if (slowLog < 0) slowLog = getenv("SB_SLOWLOG") != NULL;
      if (slowLog) { double hz = (double)SDL_GetPerformanceFrequency(), gpu = (tG1 - tG0) * 1000.0 / hz; double tot = (double)(tSwap - tCpu0) + accPreFrame;
        static Uint32 logT; static int logN; if (SDL_GetTicks() - logT > 1000) { logT = SDL_GetTicks(); logN = 0; }
        if (tot > 15.0 && logN++ < 20) fprintf(stderr, "[slow] f%d %s %.0f ms: pumps %.0f (events %u net %u pictures %u) tick %u draw %u end %u evict %u gpu %.1f swap %u | %d calls %d quads\n", frame, stress_screen(), tot, accPreFrame, tEv, tNet, tImg, tA - tCpu0, tB - tA, tC - tB, tCpu1 - tC, gpu, tSwap - tCpu1, gfx_draw_calls(), gfx_quads()); } }
    nerds_frame((float)(tCpu1 - tCpu0), gfx_draw_calls(), gfx_quads());
    static double accCpu, accSwap; static int accN; accCpu += tCpu1 - tCpu0; accSwap += tSwap - tCpu1; accN++;
#ifdef SB_MAC
    if (stress_on()) pace_wait((double)(tSwap - tCpu0) + accPreFrame); else SDL_Delay(16); /* a stress run on the Mac checks the run itself (its numbers are not the TV's) */
#else
    { int pm = profN; if (!vsyncOn) pace_wait((double)(tSwap - tCpu0) + accPreFrame); else pace_observe(); if (profSlow) profN = pm; } /* the wait is not the frame's */
#endif
    frames++; frame++; if (frame == 10) crashrep_stage(NULL); /* (up: no start to report) */ if (frame == 1 || frame == 10 || frame % 300 == 0) { { int q, w; img_queue_stats(&q, &w); fprintf(stderr, "[frame] pictures: %d queued, %d to upload\n", q, w); } fprintf(stderr, "[frame] %d drawn, %d fps, %d MB of pictures, cpu %.1f ms (pumps %.1f tick %.1f draw %.1f flush %.1f evict %.1f), swap %.1f ms, %d calls %d quads\n", frame, fps, img_used_mb(), accN ? accCpu / accN : 0, accN ? accPre / accN : 0, accN ? accTick / accN : 0, accN ? accDraw / accN : 0, accN ? accEnd / accN : 0, accN ? accPump / accN : 0, accN ? accSwap / accN : 0, gfx_draw_calls(), gfx_quads()); { char pr[256]; pace_report(pr, sizeof pr); fprintf(stderr, "[frame] %s\n", pr); } if (getenv("SB_MIDLOG")) { extern int gfx_mid_switches(void); fprintf(stderr, "[mid] %d mid-frame target switches since the last line\n", gfx_mid_switches()); } if (getenv("SB_FILL")) { char fr[300]; gfx_fill_report(fr, sizeof fr); fprintf(stderr, "[fill] %s %s\n", stress_screen(), fr); } { double lm, wm; int r, sh, lk; text_stats(&lm, &wm, &r, &sh, &lk); fprintf(stderr, "[frame] gl flushes %.1f ms per frame; text: lines %.1f ms, widths %.1f ms, %d rasterised, %d shaped, %d lookups (per frame over %d)\n", accN ? gfx_flush_ms(1) / accN : 0, accN ? lm / accN : 0, accN ? wm / accN : 0, r, sh, lk, accN); } accCpu = accSwap = accPre = accTick = accDraw = accEnd = accPump = 0; accN = 0;
#if !defined(SB_MAC) && !defined(SB_WIN)
      if (getenv("SB_PROF")) prof_report();
#endif
    }
    if (SDL_GetTicks() - fpsT >= 1000) { fps = frames; frames = 0; fpsT = SDL_GetTicks();
      { extern const char *app_share_screen(void); static int fakeFps = -1; if (fakeFps < 0) fakeFps = getenv("SB_PERF_FAKE_FPS") ? atoi(getenv("SB_PERF_FAKE_FPS")) : 0; /* (development: a slow TV's frame rate) */ int dipFps = 0; { const char *d = getenv("SB_PERF_FAKE_DIP"); double at, len; int f; if (d && sscanf(d, "%lf:%lf:%d", &at, &len, &f) == 3) { double t = SDL_GetTicks() / 1000.0; if (t >= at && t < at + len) dipFps = f; } } /* (development: "at:seconds:fps", a short hiccup) */
      crashrep_perf_second(dipFps ? dipFps : fakeFps ? fakeFps : fps, pace_target_fps(), player_open() && !player_page_under(), app_share_screen()); } } /* (the reports' perf line: a few counters, once a second) */
    mem_guard();
    { /* every 30 s a line of where the memory is (the TV ends an app that takes too much: the shared log then says what grew) */
      static Uint32 memAt; if (SDL_GetTicks() - memAt >= 30000 || !memAt) { memAt = SDL_GetTicks(); int rss, swp; plat_mem_self(&rss, &swp); long tb, pb; int tn; gfx_mem(&tb, &tn, &pb); crashrep_perf_mem(rss, plat_mem_free_mb(), plat_mem_total_mb());
        static const char *SN[] = { "sign-in", "home", "discover", "library", "title", "similar", "search", "settings", "calendar", "folders", "folder" };
        fprintf(stderr, "[mem] app %d MB (swap %d) · TV free %d MB · pictures %d of %d MB · textures %ld MB in %d (kept for reuse %ld MB) · %s%s%s\n", rss, swp, plat_mem_free_mb(), img_used_mb(), img_budget_mb(),
          tb >> 20, tn, pb >> 20, (unsigned)SCR < sizeof SN / sizeof *SN ? SN[SCR] : "?", player_open() ? " · player" : "", asssubs_on() ? " · styled subtitles" : ""); img_log_stats(); } }
    if (shot && frame == shotAt) { screenshot(shot, dw, dh); if (getenv("SB_SHOT_EXIT")) app_quit(); }
    if (frame % 60 == 0) { struct stat sst; if (!stat("/tmp/sb_shot_now", &sst) && !remove("/tmp/sb_shot_now")) { screenshot("/tmp/sb_shot.png", dw, dh); } }
    if (frame % 60 == 45) { struct stat sst; char vp[1200]; snprintf(vp, sizeof vp, "%s/sb_saver_now", plat_data_dir()); if (!stat(vp, &sst) && !remove(vp)) { extern void saver_preview(void); saver_preview(); } } /* development: the screensaver now, on a running TV app */
    if (frame % 60 == 15) { struct stat sst; char sp2[1200], so[1200]; snprintf(sp2, sizeof sp2, "%s/sb_shot_now", plat_data_dir()); if (!stat(sp2, &sst) && !remove(sp2)) { snprintf(so, sizeof so, "%s/sb_shot.png", plat_data_dir()); screenshot(so, dw, dh); } } /* development: a screenshot of a running TV app, into its data folder (its /tmp is its own) */
    if (frame % 60 == 30) { struct stat sst; char hp[1200]; snprintf(hp, sizeof hp, "%s/sb_hang_now", plat_data_dir()); if (!stat(hp, &sst) && !remove(hp)) { fprintf(stderr, "[dev] a 20 s freeze, to test its report (sb_hang_now)\n"); SDL_Delay(20000); } } /* development: a freeze on a running TV app (the file made over ssh in its data folder: the app is given no env there, and its /tmp is its own) */ /* development: a screenshot when that file appears (the TV has no capture of its own here) */
  }
  applog_heartbeat(0); /* (the watchdog stops watching: a long exit is no freeze) */
  fprintf(stderr, "[exit] after %d frames\n", frame);
#ifdef SB_WIN
  win_smtc_shutdown(); discord_end();
#endif
  p2p_shutdown(); /* the engine's threads end and its buffer files go */
  store_flush();
  SDL_GL_DeleteContext(ctx); SDL_DestroyWindow(win); SDL_Quit();
  return 0;
}
