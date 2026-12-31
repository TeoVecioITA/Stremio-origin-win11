/* TV-style hardware/format detection HUD toast overlay (metallic gold PNG badges).
   Pure classification + debounce/animation controller + ANGLE GLES2/3 & Blood D3D11 renderer. */
#ifndef SB_FORMAT_HUD_H
#define SB_FORMAT_HUD_H

#include <stdint.h>

typedef enum {
  VB_NONE = 0,
  VB_DOLBY_VISION,
  VB_HDR10_PLUS,
  VB_HDR10,
  VB_HLG,
  VB_SDR_4K,
  VB_SDR
} VideoBadgeType;

typedef enum {
  AB_NONE = 0,
  AB_DOLBY_ATMOS,
  AB_DTS_X,
  AB_DTS_HD_MA,
  AB_TRUEHD,
  AB_DDP,
  AB_AC3
} AudioBadgeType;

/* Raw snapshot gathered from libmpv properties & track-list */
typedef struct {
  int dv_profile;           /* 0 = none, 5, 7, 8, ... */
  char el_type[16];         /* "FEL", "MEL", "" */
  char colormatrix[32];     /* "dolbyvision", "bt.2020-ncl", ... */
  char primaries[32];       /* "bt.2020", "bt.709", ... */
  char gamma[32];           /* "pq", "hlg", "bt.1886", ... */
  char out_gamma[32];       /* video-out-params/gamma */
  int has_hdr10_plus;       /* 1 if SMPTE ST 2094-40 metadata detected */
  int vf_strip_dv;          /* 1 if format=dolbyvision=no fallback active */
  int hdr_display;          /* 1 if Windows HDR output active */
  int width, height;        /* video-params/w, h */
  char audio_codec[32];     /* audio-codec-name or track codec */
  char audio_profile[48];   /* track codec-desc / profile */
  char audio_title[96];     /* selected audio track title */
  char audio_format[32];    /* audio-params/format */
  char audio_out_fmt[32];   /* audio-out-params/format (spdif-* = passthrough) */
  int audio_channels;       /* audio-params/channel-count */
  char ao_current[32];      /* current-ao */
} FormatRawInput;

/* Normalized badge state (pure output of classifier) */
typedef struct {
  VideoBadgeType video;
  AudioBadgeType audio;
  char video_label[24];     /* e.g. "DOLBY VISION", "HDR10+", "HDR10", "HLG", "4K UHD" */
  char video_sub[24];       /* e.g. "P7 FEL", "HDR10", "SDR TM", "" */
  char audio_label[24];     /* e.g. "DOLBY ATMOS", "DTS:X", "DTS-HD MA", "TRUEHD", "DD+" */
  char audio_sub[24];       /* e.g. "PASSTHROUGH", "TRUEHD", "DD+", "7.1", "" */
  char res_png[24];         /* e.g. "uhd.png", "fhd.png", "720p.png", "" */
  char video_png[24];       /* e.g. "dv.png", "hdr10plus.png", "hdr10.png", "hdr.png", "sdr.png" */
  char audio_png[24];       /* e.g. "da.png", "dtsx.png", "dtshdma.png", "dthd.png", "ddp.png", "dd.png" */
  char ch_png[24];          /* e.g. "71.png", "61.png", "51.png", "" */
  int is_passthrough;
  int is_tone_mapped;
  int is_sdr_only;
  char signature[96];       /* deduplication key */
} MediaBadgeState;

/* Pure classifier (unit-testable, zero GL/SDL/mpv dependencies) */
void format_hud_classify(const FormatRawInput *in, MediaBadgeState *out);

/* Debounced runtime state feed (called by video_win.c) */
void format_hud_reset(void);
void format_hud_notify_change(const FormatRawInput *in, uint32_t now_ms);
void format_hud_tick(uint32_t now_ms, int enabled, int show_sdr);

/* Query current animated toast state for Blood D3D11/DXGI overlay mirror */
int format_hud_anim_state(uint32_t now_ms, float *out_alpha, float *out_slide_x,
                          MediaBadgeState *out_state);

/* Load raw RGBA pixels of a bundled badge PNG from assets/badges/<name> (caller frees with free_fn/stbi_image_free) */
unsigned char *format_hud_load_png(const char *filename, int *out_w, int *out_h);
void format_hud_free_png(unsigned char *px);

/* Draw ANGLE GLES2/3 top-right metallic gold badge card (no-op when collapsed) */
void format_hud_draw(void);

#endif
