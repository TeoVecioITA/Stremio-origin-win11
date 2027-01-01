#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
#include "platform/plat.h"
#include "core/keys.h"
#include "core/applog.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char assetDir[1024], dataDir[1024];

static void ensure_dir_recursive(const char *path) {
  char tmp[1024];
  snprintf(tmp, sizeof tmp, "%s", path);
  for (char *p = tmp + 1; *p; p++) {
    if (*p == '/' || *p == '\\') {
      if (p > tmp + 1 && *(p - 1) == ':') continue;
      char c = *p;
      *p = 0;
      CreateDirectoryA(tmp, NULL);
      *p = c;
    }
  }
  CreateDirectoryA(tmp, NULL);
}

static int g_timer_hi;
static void win_timer_end(void) {
  if (g_timer_hi) { timeEndPeriod(1); g_timer_hi = 0; }
}

void plat_pre_init(const char *appId) {
  (void)appId;
  /* 1 ms Windows timer resolution for smooth 60 FPS UI pacing during 24 FPS playback */
  if (!g_timer_hi && timeBeginPeriod(1) == TIMERR_NOERROR) {
    g_timer_hi = 1;
    atexit(win_timer_end);
  }
  /* Enable true Per-Monitor DPI Awareness v2 so Windows 11 125%/150%/200% scaling
     never stretches a blurry low-res framebuffer over text, icons, or posters. */
  HMODULE u32 = GetModuleHandleA("user32.dll");
  if (u32) {
    typedef BOOL (WINAPI *SetDpiCtxFn)(HANDLE);
    SetDpiCtxFn setCtx = (SetDpiCtxFn)GetProcAddress(u32, "SetProcessDpiAwarenessContext");
    if (setCtx) setCtx((HANDLE)(INT_PTR)-4); /* DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2 */
    else {
      typedef BOOL (WINAPI *SetDpiAwareFn)(void);
      SetDpiAwareFn setAware = (SetDpiAwareFn)GetProcAddress(u32, "SetProcessDPIAware");
      if (setAware) setAware();
    }
  }
  SDL_SetHint("SDL_WINDOWS_DPI_AWARENESS", "permonitorv2");
  SDL_SetHint(SDL_HINT_OPENGL_ES_DRIVER, "1");
  const char *a = getenv("SB_ASSETS");
  if (a && *a) {
    snprintf(assetDir, sizeof assetDir, "%s", a);
  } else {
    char *base = SDL_GetBasePath();
    if (base) {
      snprintf(assetDir, sizeof assetDir, "%sassets", base);
      SDL_free(base);
    } else {
      snprintf(assetDir, sizeof assetDir, "assets");
    }
  }
  const char *lad = getenv("LOCALAPPDATA");
  if (lad && *lad) {
    snprintf(dataDir, sizeof dataDir, "%s\\StremioOrigin", lad);
  } else {
    const char *h = getenv("USERPROFILE");
    snprintf(dataDir, sizeof dataDir, "%s\\StremioOrigin", h ? h : ".");
  }
  ensure_dir_recursive(dataDir);
  applog_start(dataDir);
}

void plat_post_window(SDL_Window *w) {
  (void)w;
  SDL_ShowCursor(SDL_ENABLE);
}

const char *plat_asset_dir(void) { return assetDir; }
const char *plat_data_dir(void) { return dataDir; }

void plat_window_size(int *w, int *h, Uint32 *flags) {
  const char *s = getenv("SB_WINDOW");
  int ww = 1280, hh = 720;
  if (s && sscanf(s, "%dx%d", &ww, &hh) == 2 && ww > 100 && hh > 100) {
    *w = ww;
    *h = hh;
    *flags = SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI;
    return;
  }
  if (getenv("SB_FULLSCREEN") && atoi(getenv("SB_FULLSCREEN")) != 0) {
    SDL_DisplayMode dm;
    if (SDL_GetDesktopDisplayMode(0, &dm) == 0 && dm.w > 0 && dm.h > 0) {
      ww = dm.w;
      hh = dm.h;
    }
    *w = ww;
    *h = hh;
    *flags = SDL_WINDOW_OPENGL | SDL_WINDOW_FULLSCREEN_DESKTOP | SDL_WINDOW_ALLOW_HIGHDPI;
    return;
  }
  /* Start as a real borderless-rounded resizable desktop window (82% of work area, 16:9). */
  RECT wrk;
  if (SystemParametersInfoA(SPI_GETWORKAREA, 0, &wrk, 0)) {
    int aw = wrk.right - wrk.left;
    int ah = wrk.bottom - wrk.top;
    ww = (aw * 82) / 100;
    hh = (ww * 9) / 16;
    if (hh > (ah * 84) / 100) {
      hh = (ah * 84) / 100;
      ww = (hh * 16) / 9;
    }
    if (ww < 960) ww = 960;
    if (hh < 540) hh = 540;
  }
  *w = ww;
  *h = hh;
  *flags = SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI;
}

int plat_map_key(const SDL_KeyboardEvent *e) {
  /* Do not map Backspace to K_BACK while text input is active (handled as backspace char) */
  if (SDL_IsTextInputActive()) {
    if (e->keysym.sym == SDLK_ESCAPE) return K_BACK;
    if (e->keysym.sym == SDLK_RETURN || e->keysym.sym == SDLK_KP_ENTER) return K_OK;
    if (e->keysym.sym == SDLK_UP) return K_UP;
    if (e->keysym.sym == SDLK_DOWN) return K_DOWN;
    if (e->keysym.sym == SDLK_LEFT) return K_LEFT;
    if (e->keysym.sym == SDLK_RIGHT) return K_RIGHT;
    return K_NONE;
  }
  switch (e->keysym.sym) {
    case SDLK_LEFT: return K_LEFT;
    case SDLK_RIGHT: return K_RIGHT;
    case SDLK_UP: return K_UP;
    case SDLK_DOWN: return K_DOWN;
    case SDLK_RETURN:
    case SDLK_KP_ENTER: return K_OK;
    case SDLK_ESCAPE:
    case SDLK_BACKSPACE: return K_BACK;
    case SDLK_SPACE: return K_PLAYPAUSE;
    case SDLK_F1: return K_RED;
    case SDLK_F2: return K_GREEN;
    case SDLK_F3: return K_YELLOW;
    case SDLK_F4: return K_BLUE;
    case SDLK_COMMA: return K_REW;
    case SDLK_PERIOD: return K_FF;
    case SDLK_PAGEUP: return K_CH_UP;
    case SDLK_PAGEDOWN: return K_CH_DOWN;
    default: return K_NONE;
  }
}

const char *plat_device_name(void) { return "Windows PC"; }
const char *plat_log_header(void) { return ""; }

int plat_text_input(void) {
  return getenv("SB_NO_TEXTINPUT") ? 0 : 1;
}

void plat_thread_background(int nice) {
  if (nice > 0) SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
}

int plat_mem_total_mb(void) {
  const char *e = getenv("SB_MEMMB");
  if (e) return atoi(e);
  MEMORYSTATUSEX ms;
  ms.dwLength = sizeof ms;
  if (!GlobalMemoryStatusEx(&ms)) return 0;
  unsigned long long mb = ms.ullTotalPhys >> 20;
  return mb > 16384 ? 16384 : (int)mb;
}

int plat_lifecycle(const SDL_Event *e) {
  if (e->type == SDL_APP_DIDENTERFOREGROUND) return 1;
  if (e->type == SDL_APP_DIDENTERBACKGROUND) return -1;
  if (e->type == SDL_WINDOWEVENT) {
    if (e->window.event == SDL_WINDOWEVENT_RESTORED) return 1;
    if (e->window.event == SDL_WINDOWEVENT_MINIMIZED) return -1;
  }
  return 0;
}

const char *plat_ui_locale(void) {
  static char loc[32];
  if (!loc[0]) {
    WCHAR wloc[LOCALE_NAME_MAX_LENGTH];
    if (GetUserDefaultLocaleName(wloc, LOCALE_NAME_MAX_LENGTH) > 0) {
      WideCharToMultiByte(CP_UTF8, 0, wloc, -1, loc, sizeof loc, NULL, NULL);
    }
  }
  return loc[0] ? loc : NULL;
}

char *plat_luna_call(const char *uri, const char *payload, int timeoutMs) { (void)uri; (void)payload; (void)timeoutMs; return NULL; }
unsigned long plat_luna_subscribe(const char *uri, const char *payload, PlatLunaCb cb, void *ud) { (void)uri; (void)payload; (void)cb; (void)ud; return 0; }
unsigned long plat_luna_subscribe_app(const char *uri, const char *payload, PlatLunaCb cb, void *ud) { (void)uri; (void)payload; (void)cb; (void)ud; return 0; }
int plat_luna_send_app(const char *uri, const char *payload) { (void)uri; (void)payload; return 0; }
void plat_luna_cancel(unsigned long handle) { (void)handle; }
void plat_luna_pump(void) {}
int plat_luna_send(const char *uri, const char *payload) { (void)uri; (void)payload; return 0; }
int plat_panel_lines(void) { return 0; }
void plat_pointer_visible(int on) {
  SDL_ShowCursor(on ? SDL_ENABLE : SDL_DISABLE);
}
int plat_pointer_can_hide(void) { return 1; }
int plat_has_color_keys(void) { return 1; }
