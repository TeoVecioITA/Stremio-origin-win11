/* TV-style hardware/format detection HUD toast overlay (metallic gold PNG badges). */
#include "ui/format_hud.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <math.h>

#ifndef SB_FORMAT_HUD_TEST_ONLY
#include "ui/gfx.h"
#include "ui/text.h"
#include "core/store.h"
#include "platform/plat.h"
#include "screens/player.h"
#include <SDL2/SDL.h>

extern unsigned char *stbi_load(char const *filename, int *x, int *y, int *comp, int req_comp);
extern void stbi_image_free(void *retval_from_stbi_load);
#endif

/* Animation timing (milliseconds) */
#define HUD_DEBOUNCE_MS  250u
#define HUD_IN_MS        250u
#define HUD_HOLD_MS      3500u
#define HUD_OUT_MS       400u
#define HUD_TOTAL_MS     (HUD_IN_MS + HUD_HOLD_MS + HUD_OUT_MS)

static int contains_ci(const char *hay, const char *needle) {
  if (!hay || !*hay || !needle || !*needle) return 0;
  size_t nl = strlen(needle);
  for (const char *p = hay; *p; p++) {
    if (!strncasecmp(p, needle, nl)) return 1;
  }
  return 0;
}

static void ch_label(int ch, char *out, size_t cap, char *png, size_t pcap) {
  if (ch >= 8) {
    snprintf(out, cap, "7.1");
    snprintf(png, pcap, "71.png");
  } else if (ch == 7) {
    snprintf(out, cap, "6.1");
    snprintf(png, pcap, "61.png");
  } else if (ch >= 6) {
    snprintf(out, cap, "5.1");
    snprintf(png, pcap, "51.png");
  } else if (ch == 2) {
    snprintf(out, cap, "2.0");
    png[0] = 0;
  } else if (ch == 1) {
    snprintf(out, cap, "1.0");
    png[0] = 0;
  } else {
    out[0] = 0;
    png[0] = 0;
  }
}

void format_hud_classify(const FormatRawInput *in, MediaBadgeState *out) {
  memset(out, 0, sizeof *out);
  if (!in) return;

  /* --- Resolution Badge PNG --- */
  if (in->width >= 3200 || in->height >= 1800) snprintf(out->res_png, sizeof out->res_png, "uhd.png");
  else if (in->width >= 1700 || in->height >= 950) snprintf(out->res_png, sizeof out->res_png, "fhd.png");
  else if (in->width >= 1150 || in->height >= 650) snprintf(out->res_png, sizeof out->res_png, "720p.png");

  /* --- Video Dynamic Range & Color Format --- */
  int is_pq = (!strcasecmp(in->gamma, "pq") || !strcasecmp(in->gamma, "smpte2084"));
  int is_hlg = (!strcasecmp(in->gamma, "hlg") || !strcasecmp(in->gamma, "arib-std-b67"));
  int is_dv = (in->dv_profile > 0 || !strcasecmp(in->colormatrix, "dolbyvision"));
  int out_is_pq = (!strcasecmp(in->out_gamma, "pq") || !strcasecmp(in->out_gamma, "smpte2084"));
  int out_is_hlg = (!strcasecmp(in->out_gamma, "hlg") || !strcasecmp(in->out_gamma, "arib-std-b67"));
  int is_hdr_src = (is_dv || in->has_hdr10_plus || is_pq || is_hlg);
  int tone_mapped = is_hdr_src && (!in->hdr_display || (!out_is_pq && !out_is_hlg && in->out_gamma[0]));
  out->is_tone_mapped = tone_mapped ? 1 : 0;

  if (is_dv && !in->vf_strip_dv) {
    out->video = VB_DOLBY_VISION;
    snprintf(out->video_label, sizeof out->video_label, "DOLBY VISION");
    snprintf(out->video_png, sizeof out->video_png, "dv.png");
    if (tone_mapped) {
      snprintf(out->video_sub, sizeof out->video_sub, "SDR TM");
    } else if (in->dv_profile == 7) {
      snprintf(out->video_sub, sizeof out->video_sub, "%s",
               !strcasecmp(in->el_type, "FEL") ? "P7 FEL" : "P7 MEL");
    } else if (in->dv_profile == 5) {
      snprintf(out->video_sub, sizeof out->video_sub, "PROFILE 5");
    } else if (in->dv_profile == 8) {
      snprintf(out->video_sub, sizeof out->video_sub, is_hlg ? "PROFILE 8.4" : "PROFILE 8.1");
    }
  } else if (is_dv && in->vf_strip_dv) {
    out->video = is_hlg ? VB_HLG : VB_HDR10; /* (the layer under Profile 8.4 is HLG) */
    snprintf(out->video_label, sizeof out->video_label, is_hlg ? "HLG" : "HDR10");
    snprintf(out->video_png, sizeof out->video_png, is_hlg ? "hdr.png" : "hdr10.png");
    snprintf(out->video_sub, sizeof out->video_sub, tone_mapped ? "SDR TM" : "DV FALLBACK");
  } else if (in->has_hdr10_plus) {
    out->video = VB_HDR10_PLUS;
    snprintf(out->video_label, sizeof out->video_label, "HDR10+");
    snprintf(out->video_png, sizeof out->video_png, "hdr10plus.png");
    if (tone_mapped) snprintf(out->video_sub, sizeof out->video_sub, "SDR TM");
  } else if (is_pq) {
    out->video = VB_HDR10;
    snprintf(out->video_label, sizeof out->video_label, "HDR10");
    snprintf(out->video_png, sizeof out->video_png, "hdr10.png");
    if (tone_mapped) snprintf(out->video_sub, sizeof out->video_sub, "SDR TM");
  } else if (is_hlg) {
    out->video = VB_HLG;
    snprintf(out->video_label, sizeof out->video_label, "HLG");
    snprintf(out->video_png, sizeof out->video_png, "hdr.png");
    if (tone_mapped) snprintf(out->video_sub, sizeof out->video_sub, "SDR TM");
  } else if (in->width >= 3200 || in->height >= 1800) {
    out->video = VB_SDR_4K;
    out->is_sdr_only = 1;
    snprintf(out->video_label, sizeof out->video_label, "4K UHD");
    snprintf(out->video_png, sizeof out->video_png, "sdr.png");
    snprintf(out->video_sub, sizeof out->video_sub, "SDR");
  } else if (in->width > 0 && in->height > 0) {
    out->video = VB_SDR;
    out->is_sdr_only = 1;
    snprintf(out->video_label, sizeof out->video_label, "SDR");
    snprintf(out->video_png, sizeof out->video_png, "sdr.png");
    snprintf(out->video_sub, sizeof out->video_sub, "%dp", in->height);
  }

  /* --- Audio Spatial / Bitstream Format --- */
  int passthrough = contains_ci(in->audio_out_fmt, "spdif") ||
                    contains_ci(in->audio_format, "spdif");
  out->is_passthrough = passthrough ? 1 : 0;

  char meta[200];
  snprintf(meta, sizeof meta, "%s %s %s", in->audio_codec, in->audio_profile, in->audio_title);

  int is_truehd = contains_ci(in->audio_codec, "truehd") || contains_ci(meta, "truehd") || contains_ci(meta, "mlp");
  int is_eac3 = contains_ci(in->audio_codec, "eac3") || contains_ci(in->audio_codec, "e-ac-3") ||
                contains_ci(meta, "ec-3") || contains_ci(meta, "dd+") || contains_ci(meta, "ddp") ||
                contains_ci(meta, "dolby digital plus");
  int is_ac3 = (!is_eac3) && (contains_ci(in->audio_codec, "ac3") || contains_ci(meta, "ac-3"));
  int is_dts = contains_ci(in->audio_codec, "dts") || contains_ci(meta, "dts");
  int is_atmos = contains_ci(meta, "atmos") || contains_ci(meta, "joc");
  int is_dtsx = contains_ci(meta, "dts:x") || contains_ci(meta, "dts-x") || contains_ci(meta, "dtsx");
  int is_dtshd_ma = contains_ci(meta, "dts-hd ma") || contains_ci(meta, "dts-hd-ma") ||
                    contains_ci(meta, "dtshd ma") || contains_ci(meta, "dts hd ma") ||
                    contains_ci(meta, "dts-ma") || contains_ci(meta, "dts/ma");

  char ch[12] = "";
  ch_label(in->audio_channels, ch, sizeof ch, out->ch_png, sizeof out->ch_png);

  if (is_atmos && (is_truehd || is_eac3 || passthrough || !in->audio_codec[0])) {
    out->audio = AB_DOLBY_ATMOS;
    snprintf(out->audio_label, sizeof out->audio_label, "DOLBY ATMOS");
    snprintf(out->audio_png, sizeof out->audio_png, "da.png");
    if (passthrough) snprintf(out->audio_sub, sizeof out->audio_sub, "PASSTHROUGH");
    else if (is_truehd) snprintf(out->audio_sub, sizeof out->audio_sub, "TRUEHD");
    else if (is_eac3) snprintf(out->audio_sub, sizeof out->audio_sub, "DD+");
  } else if (is_dtsx) {
    out->audio = AB_DTS_X;
    snprintf(out->audio_label, sizeof out->audio_label, "DTS:X");
    snprintf(out->audio_png, sizeof out->audio_png, "dtsx.png");
    snprintf(out->audio_sub, sizeof out->audio_sub, "%s", passthrough ? "PASSTHROUGH" : ch);
  } else if (is_dts && is_dtshd_ma) {
    out->audio = AB_DTS_HD_MA;
    snprintf(out->audio_label, sizeof out->audio_label, "DTS-HD MA");
    snprintf(out->audio_png, sizeof out->audio_png, "dtshdma.png");
    snprintf(out->audio_sub, sizeof out->audio_sub, "%s", passthrough ? "PASSTHROUGH" : ch);
  } else if (is_truehd) {
    out->audio = AB_TRUEHD;
    snprintf(out->audio_label, sizeof out->audio_label, "DOLBY TRUEHD");
    snprintf(out->audio_png, sizeof out->audio_png, "dthd.png");
    snprintf(out->audio_sub, sizeof out->audio_sub, "%s", passthrough ? "PASSTHROUGH" : ch);
  } else if (is_eac3) {
    out->audio = AB_DDP;
    snprintf(out->audio_label, sizeof out->audio_label, "DOLBY DIGITAL+");
    snprintf(out->audio_png, sizeof out->audio_png, "ddp.png");
    snprintf(out->audio_sub, sizeof out->audio_sub, "%s", passthrough ? "PASSTHROUGH" : ch);
  } else if (is_ac3) {
    out->audio = AB_AC3;
    snprintf(out->audio_label, sizeof out->audio_label, "DOLBY DIGITAL");
    snprintf(out->audio_png, sizeof out->audio_png, "dd.png");
    snprintf(out->audio_sub, sizeof out->audio_sub, "%s", ch);
  }

  snprintf(out->signature, sizeof out->signature, "%d|%s|%d|%s|%s|%d|%d",
           (int)out->video, out->video_sub,
           (int)out->audio, out->audio_sub, out->ch_png,
           out->is_passthrough, out->is_tone_mapped);
}

/* ---- Debounced state & animation controller ---- */
static struct {
  int pending;
  uint32_t pending_at;
  FormatRawInput pending_in;

  int active;
  uint32_t anim_start;
  MediaBadgeState cur;
  char last_sig[96];
} H;

void format_hud_reset(void) {
  memset(&H, 0, sizeof H);
}

void format_hud_notify_change(const FormatRawInput *in, uint32_t now_ms) {
  if (!in) return;
  if (H.pending && !memcmp(&H.pending_in, in, sizeof *in)) return; /* (gpu-next measures an HDR10 film's brightness at each frame and tells it each time: the wait for quiet goes on from the first) */
  H.pending = 1;
  H.pending_at = now_ms;
  H.pending_in = *in;
}

void format_hud_tick(uint32_t now_ms, int enabled, int show_sdr) {
  if (!enabled) {
    H.pending = 0;
    H.active = 0;
    return;
  }

  if (H.pending && (uint32_t)(now_ms - H.pending_at) >= HUD_DEBOUNCE_MS) {
    H.pending = 0;
    MediaBadgeState st;
    format_hud_classify(&H.pending_in, &st);

    int has_video = (st.video != VB_NONE) && (!st.is_sdr_only || show_sdr);
    int has_audio = (st.audio != AB_NONE);
    if (!has_video) {
      st.video = VB_NONE;
      st.video_label[0] = 0;
      st.video_sub[0] = 0;
      st.video_png[0] = 0;
      st.res_png[0] = 0;
      snprintf(st.signature, sizeof st.signature, "%d|%s|%d|%s|%s|%d|%d",
               (int)st.video, st.video_sub, (int)st.audio, st.audio_sub, st.ch_png,
               st.is_passthrough, st.is_tone_mapped);
    }

    if (!has_video && !has_audio) return;
    if (!strcmp(H.last_sig, st.signature)) return;

    snprintf(H.last_sig, sizeof H.last_sig, "%s", st.signature);
    H.cur = st;
    H.anim_start = now_ms;
    H.active = 1;
  }

  if (H.active && (uint32_t)(now_ms - H.anim_start) >= HUD_TOTAL_MS) {
    H.active = 0;
  }
}

int format_hud_anim_state(uint32_t now_ms, float *out_alpha, float *out_slide_x,
                          MediaBadgeState *out_state) {
  if (!H.active) return 0;
  uint32_t el = now_ms - H.anim_start;
  if (el >= HUD_TOTAL_MS) {
    H.active = 0;
    return 0;
  }

  float a = 1.0f;
  float sx = 0.0f;
  if (el < HUD_IN_MS) {
    float t = (float)el / (float)HUD_IN_MS;
    float inv = 1.0f - t;
    float e = 1.0f - inv * inv * inv; /* cubic ease-out */
    a = e;
    sx = 28.0f * (1.0f - e);
  } else if (el >= HUD_IN_MS + HUD_HOLD_MS) {
    float t = (float)(el - HUD_IN_MS - HUD_HOLD_MS) / (float)HUD_OUT_MS;
    float e = t * t; /* quadratic ease-in */
    a = 1.0f - e;
    sx = 0.0f;
  }

  if (a < 0.0f) a = 0.0f;
  if (a > 1.0f) a = 1.0f;
  if (out_alpha) *out_alpha = a;
  if (out_slide_x) *out_slide_x = sx;
  if (out_state) *out_state = H.cur;
  return 1;
}

#ifndef SB_FORMAT_HUD_TEST_ONLY
unsigned char *format_hud_load_png(const char *filename, int *out_w, int *out_h) {
  if (!filename || !*filename) return NULL;
  char path[1100];
  snprintf(path, sizeof path, "%s/badges/%s", plat_asset_dir(), filename);
  int w = 0, h = 0, ch = 0;
  unsigned char *px = stbi_load(path, &w, &h, &ch, 4);
  if (!px || w <= 0 || h <= 0) {
    if (px) stbi_image_free(px);
    return NULL;
  }
  if (out_w) *out_w = w;
  if (out_h) *out_h = h;
  return px;
}

void format_hud_free_png(unsigned char *px) {
  if (px) stbi_image_free(px);
}

/* Lazy GL texture cache for bundled gold badge PNGs */
#define MAX_BADGE_TEX 24
typedef struct {
  char name[24];
  GLuint tex;
  int w, h;
  int tried;
} BadgeTex;

static BadgeTex g_btex[MAX_BADGE_TEX];
static int g_nbtex;

static const BadgeTex *get_badge_tex(const char *name) {
  if (!name || !*name) return NULL;
  for (int i = 0; i < g_nbtex; i++) {
    if (!strcmp(g_btex[i].name, name)) return g_btex[i].tex ? &g_btex[i] : NULL;
  }
  if (g_nbtex >= MAX_BADGE_TEX) return NULL;
  BadgeTex *bt = &g_btex[g_nbtex++];
  memset(bt, 0, sizeof *bt);
  snprintf(bt->name, sizeof bt->name, "%s", name);
  bt->tried = 1;
  int w = 0, h = 0;
  unsigned char *px = format_hud_load_png(name, &w, &h);
  if (px) {
    bt->tex = gfx_tex_create(px, w, h, 4, 1);
    bt->w = w;
    bt->h = h;
    format_hud_free_png(px);
  }
  return bt->tex ? bt : NULL;
}

static float badge_draw_w(const BadgeTex *bt, float h) {
  if (!bt || bt->h <= 0) return 0.0f;
  return h * ((float)bt->w / (float)bt->h);
}

void format_hud_draw(void) {
  if (!player_open() || !player_live()) return; /* (under the loading art it waits: shown as the film is) */
  int enabled = strcmp(store_get("showFormatHudOnStart", "true"), "false") != 0;
  int show_sdr = !strcmp(store_get("showFormatHudSdr", "false"), "true");
  uint32_t now = SDL_GetTicks();
  format_hud_tick(now, enabled, show_sdr);

  float alpha = 0.0f, slide_x = 0.0f;
  MediaBadgeState st;
  if (!format_hud_anim_state(now, &alpha, &slide_x, &st)) return;

  int has_v = (st.video != VB_NONE && st.video_png[0]);
  int has_a = (st.audio != AB_NONE && st.audio_png[0]);
  if (!has_v && !has_a) return;

  const BadgeTex *tr = (has_v && st.res_png[0]) ? get_badge_tex(st.res_png) : NULL;
  const BadgeTex *tv = has_v ? get_badge_tex(st.video_png) : NULL;
  const BadgeTex *ta = has_a ? get_badge_tex(st.audio_png) : NULL;
  const BadgeTex *tc = (has_a && st.ch_png[0]) ? get_badge_tex(st.ch_png) : NULL;

  const float PAD_X = 20.0f, GAP = 14.0f, DIV_GAP = 16.0f;
  const float IMG_H = 26.0f, RES_H = 28.0f, CH_H = 24.0f;
  const float SUB_SZ = 11.5f;

  float rw = tr ? badge_draw_w(tr, RES_H) : 0.0f;
  float vw = tv ? badge_draw_w(tv, IMG_H) : (has_v ? text_width(st.video_label, 19.0f, 800, 1.0f) : 0.0f);
  float aw = ta ? badge_draw_w(ta, IMG_H) : (has_a ? text_width(st.audio_label, 19.0f, 800, 1.0f) : 0.0f);
  float cw = tc ? badge_draw_w(tc, CH_H) : 0.0f;

  float v_sub_w = (has_v && st.video_sub[0]) ? text_width(st.video_sub, SUB_SZ, 600, 0.8f) : 0.0f;
  float a_sub_w = (has_a && st.audio_sub[0]) ? text_width(st.audio_sub, SUB_SZ, 600, 0.8f) : 0.0f;
  if (v_sub_w > vw) vw = v_sub_w;
  if (a_sub_w > aw) aw = a_sub_w;

  float v_blk = (rw > 0.0f ? rw + GAP : 0.0f) + vw;
  float a_blk = aw + (cw > 0.0f ? GAP + cw : 0.0f);
  float card_w = PAD_X * 2.0f + (has_v ? v_blk : 0.0f) + (has_a ? a_blk : 0.0f) + (has_v && has_a ? DIV_GAP * 2.0f + 1.0f : 0.0f);
  int has_sub = (has_v && st.video_sub[0]) || (has_a && st.audio_sub[0]);
  float card_h = has_sub ? 64.0f : 50.0f;

  float x = SB_W - 24.0f - card_w + slide_x;
  float y = 44.0f;

  gfx_opacity_push(alpha);
  gfx_shadow(x, y + 4.0f, card_w, card_h, 8.0f, 18.0f, RGBA(0, 0, 0, 165));
  gfx_rrect(x, y, card_w, card_h, 8.0f, RGBA(17, 17, 17, 212));
  gfx_ring(x, y, card_w, card_h, 8.0f, 1.0f, RGBA(255, 204, 85, 68)); /* subtle warm gold rim */

  float cx = x + PAD_X;
  float img_y = y + (has_sub ? 11.0f : (card_h - IMG_H) * 0.5f);

  if (has_v) {
    if (tr) {
      float ry = y + (card_h - RES_H) * 0.5f;
      gfx_image(tr->tex, cx, ry, rw, RES_H, 0, 0xFFFFFFFFu, 0, 0, 1, 1);
      cx += rw + GAP;
    }
    if (tv) {
      float tw_ = badge_draw_w(tv, IMG_H);
      gfx_image(tv->tex, cx + (vw - tw_) * 0.5f, img_y, tw_, IMG_H, 0, 0xFFFFFFFFu, 0, 0, 1, 1);
    } else {
      text_draw(st.video_label, cx, img_y + 2.0f, 19.0f, 800, 0xFFFFD166u, 1.0f, 0, ALIGN_LEFT);
    }
    if (st.video_sub[0]) {
      text_draw(st.video_sub, cx + vw * 0.5f, img_y + IMG_H + 5.0f, SUB_SZ, 700, RGBA(255, 214, 102, 230), 0.8f, 0, ALIGN_CENTER);
    }
    cx += vw;
  }

  if (has_v && has_a) {
    cx += DIV_GAP;
    gfx_rect(cx, y + 12.0f, 1.0f, card_h - 24.0f, RGBA(255, 214, 102, 60));
    cx += 1.0f + DIV_GAP;
  }

  if (has_a) {
    if (ta) {
      float tw_ = badge_draw_w(ta, IMG_H);
      gfx_image(ta->tex, cx + (aw - tw_) * 0.5f, img_y, tw_, IMG_H, 0, 0xFFFFFFFFu, 0, 0, 1, 1);
    } else {
      text_draw(st.audio_label, cx, img_y + 2.0f, 19.0f, 800, 0xFFFFD166u, 1.0f, 0, ALIGN_LEFT);
    }
    if (st.audio_sub[0]) {
      text_draw(st.audio_sub, cx + aw * 0.5f, img_y + IMG_H + 5.0f, SUB_SZ, 700, RGBA(255, 214, 102, 220), 0.8f, 0, ALIGN_CENTER);
    }
    cx += aw;
    if (tc) {
      cx += GAP;
      float cy_ = y + (card_h - CH_H) * 0.5f;
      gfx_image(tc->tex, cx, cy_, cw, CH_H, 0, 0xFFFFFFFFu, 0, 0, 1, 1);
    }
  }
  gfx_opacity_pop();
}
#endif
