/* C ABI header for libwinux.dll (Rust Windows 11 UX engine: traffic-light chrome,
   4K TV connect/disconnect DPI & monitor rect rescaling, and SMTC update gating). */
#ifndef SB_WINUX_H
#define SB_WINUX_H

#include <stdint.h>

#define WINUX_API_VERSION 1

/* Traffic-light button IDs */
enum {
  WINUX_BTN_NONE = 0,
  WINUX_BTN_MIN  = 1, /* Yellow minimize */
  WINUX_BTN_MAX  = 2, /* Green maximize / restore */
  WINUX_BTN_CLS  = 3, /* Red close */
  WINUX_BTN_DRAG = 4  /* Empty top strip drag handle (windowed mode) */
};

typedef struct {
  int32_t x, y, w, h;
} winux_rect;

typedef struct {
  int32_t move_resize; /* 1 = apply x,y,w,h */
  int32_t x, y, w, h;
  int32_t mon_changed;
} winux_layout_action;

typedef struct {
  int32_t (*api)(void);
  int32_t (*hit_test)(int32_t px, int32_t py, int32_t win_w, int32_t win_h, int32_t is_full, int32_t player_open);
  int32_t (*compute_restore_rect)(const winux_rect *work, winux_rect *out);
  int32_t (*compute_rescale)(
      int32_t is_full, int32_t is_min,
      const winux_rect *mon_rect, const winux_rect *work_rect,
      const winux_rect *cur_win, int32_t win_w, int32_t win_h,
      uint64_t mon_handle, uint32_t dpi, int32_t force,
      winux_layout_action *out);
  float   (*text_scale)(int32_t drawable_w, float layout_w);
  int32_t (*smtc_should_push)(int32_t state, const char *title, double pos_sec, double dur_sec);
} winux_api;

typedef const winux_api *(*winux_get_fn)(void);

#endif
