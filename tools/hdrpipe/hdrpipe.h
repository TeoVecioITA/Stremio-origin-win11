/* C ABI header for libhdrpipe.dll (Rust HDR/Dolby Vision pipeline controller for Stremio Origin Windows 11).
   Loaded dynamically via dlopen("libhdrpipe.dll", RTLD_NOW) by src/platform/win/video_win.c. */
#ifndef SB_HDRPIPE_H
#define SB_HDRPIPE_H

#include <stdint.h>

#define HDRPIPE_API_VERSION 1

/* User-selectable Dolby Vision / HDR mode (Settings > Playback > HDR / Dolby Vision) */
enum {
  HDRPIPE_DV_AUTO      = 0, /* Auto DV + HDR (preferred) */
  HDRPIPE_DV_FORCE_HDR10 = 1, /* Force HDR10 Base Layer (vf=format=dolbyvision=no for P7/P8.1) */
  HDRPIPE_DV_FORCE_SW  = 2  /* Force Software Decoding (hwdec=no, keep gpu-next HDR/DV shading) */
};

/* User-selectable renderer backend */
enum {
  HDRPIPE_RENDER_AUTO     = 0, /* gpu-next when Windows HDR enabled + HDR/DV content, else libmpv */
  HDRPIPE_RENDER_GPU_NEXT = 1, /* Always vo=gpu-next native D3D11/Vulkan HDR swapchain (child HWND) */
  HDRPIPE_RENDER_LIBMPV   = 2  /* Always vo=libmpv ANGLE OpenGL ES FBO (full in-window UI overlays) */
};

/* User-selectable GPU API for vo=gpu-next */
enum {
  HDRPIPE_GPU_D3D11  = 0,
  HDRPIPE_GPU_VULKAN = 1
};

/* Active fallback tier */
enum {
  HDRPIPE_TIER_1_HW_DV      = 1, /* Hardware decode + DV/HDR dynamic shading */
  HDRPIPE_TIER_2_SW_DV      = 2, /* Multi-threaded software decode + DV/HDR dynamic shading */
  HDRPIPE_TIER_3_HDR10_BASE = 3  /* HDR10 base layer (dolbyvision=no) or SDR libplacebo tone-map */
};

/* Classified input HDR format */
enum {
  HDRPIPE_FMT_SDR        = 0,
  HDRPIPE_FMT_HDR10      = 1,
  HDRPIPE_FMT_HDR10_PLUS = 2,
  HDRPIPE_FMT_HLG        = 3,
  HDRPIPE_FMT_DV_P5      = 4,
  HDRPIPE_FMT_DV_P7_MEL  = 5,
  HDRPIPE_FMT_DV_P7_FEL  = 6,
  HDRPIPE_FMT_DV_P81     = 7,
  HDRPIPE_FMT_DV_OTHER   = 8,
  HDRPIPE_FMT_DV_P84     = 9
};

/* Snapshot of Windows monitor HDR / Advanced Color capabilities */
typedef struct {
  int32_t hdr_supported;
  int32_t hdr_enabled;
  int32_t wcg_enabled;
  int32_t bits_per_channel;
  int32_t sdr_white_nits;
  char    monitor_name[64];
} hdrpipe_display_info;

/* Per-frame / per-event telemetry input from libmpv properties */
typedef struct {
  /* Stream metadata from video-params / track-list */
  char    video_codec[32];
  char    primaries[32];
  char    gamma[32];
  char    colormatrix[32];
  char    pixelformat[32];
  char    hw_pixelformat[32];
  char    hwdec_current[32];
  char    out_primaries[32];
  char    out_gamma[32];
  char    el_type[16];          /* "FEL", "MEL", or "" */
  int32_t dv_profile;           /* 0 = none, 5, 7, 8, ... */
  int32_t has_hdr10_plus;       /* 1 if dynamic HDR10+ / st2094-40 metadata detected */
  int32_t has_dv_el_track;      /* 1 if secondary enhancement layer track present in track-list */
  int32_t width;
  int32_t height;
  double  sig_peak;             /* video-params/sig-peak (0 = unknown) */
  double  max_luma;             /* video-params/max-luma (0 = unknown) */
  /* Playback / decoder health */
  int64_t decoder_drops;        /* decoder-frame-drop-count */
  int64_t frame_drops;          /* frame-drop-count */
  int64_t now_ms;               /* monotonic timestamp (SDL_GetTicks) */
  int32_t is_playing;           /* 1 when playing (not paused/buffering/loading) */
  int32_t is_seeking;           /* 1 while seeking */
  int32_t dv_render_error;      /* 1 once log error signals DV RPU/EL/NLQ init failure */
  int32_t hw_copy_mode;         /* 1 when currently using a -copy hwdec backend */
  int32_t active_vo_gpu_next;   /* 1 when active handle uses vo=gpu-next, 0 for vo=libmpv */
  int32_t file_loaded_ms_ago;   /* ms since MPV_EVENT_FILE_LOADED */
  /* User configuration */
  int32_t user_dv_mode;         /* HDRPIPE_DV_* */
  int32_t user_render_mode;     /* HDRPIPE_RENDER_* */
  int32_t user_gpu_api;         /* HDRPIPE_GPU_* */
  int32_t user_hwdec_pref;      /* 0=auto-safe/copy, 1=cuda-copy, 2=sw */
  int32_t dv7_el_mitigation;    /* 1 to bound demuxer cache & refresh-seek on aid switch */
  int32_t cpu_threads;          /* Logical CPU count for vd-lavc-threads */
} hdrpipe_input;

/* Deterministic mpv option plan computed by the state machine */
typedef struct {
  int32_t tier;                 /* HDRPIPE_TIER_* */
  int32_t format;               /* HDRPIPE_FMT_* */
  int32_t want_gpu_next;        /* 1 = prefer vo=gpu-next child HWND, 0 = vo=libmpv */
  int32_t vf_strip_dv;          /* 1 = apply vf=format=dolbyvision=no (never set for DV P5) */
  int32_t vd_lavc_threads;      /* 0 = auto, >0 explicit thread count */
  int32_t target_colorspace_hint; /* 1 = yes, 0 = no */
  int32_t demuxer_max_mib;      /* 0 = leave default, >0 cap MiB for DV7 EL switch mitigation */
  int32_t demuxer_back_mib;     /* 0 = leave default, >0 cap back MiB */
  int32_t demuxer_readahead_secs; /* seconds */
  int32_t refresh_seek_on_audio;  /* 1 = issue seek +0 after aid change on DV7 */
  int32_t dirty;                /* 1 = option set changed since previous step */
  int32_t transition_reason;    /* 0 = none, 1 = init, 2 = hw-fail, 3 = drops, 4 = p7-copy, 5 = sdr-display, 6 = dv-error, 7 = user-override */
  char    hwdec[48];            /* e.g. "auto-safe", "d3d11va-copy", "cuda-copy", "no" */
  char    gpu_api[16];          /* "d3d11" or "vulkan" */
  char    gpu_context[16];      /* "d3d11" or "winvk" */
  char    hdr_compute_peak[8];  /* "no" or "auto" */
  char    tone_mapping[16];     /* "auto", "spline", "bt.2446a" */
  char    target_prim[16];      /* "auto" or "bt.709" */
  char    target_trc[16];       /* "auto" or "srgb" */
  char    target_hint_mode[24]; /* "source-dynamic", "source", "target" */
  char    badge[128];           /* UI telemetry string, e.g. "DV Profile 7 FEL -> HDR10 Output (HW)" */
  char    short_hdr[32];        /* Compact badge for video_hdr(), e.g. "DV P7 FEL", "HDR10+", "HDR10" */
  char    detail[160];          /* Diagnostic line for Stats for nerds / logs */
} hdrpipe_plan;

typedef struct {
  int32_t (*api)(void);
  const char *(*version)(void);
  int32_t (*query_display)(void *hwnd, hdrpipe_display_info *out);
  void *(*create)(void);
  void (*destroy)(void *ctx);
  void (*reset)(void *ctx);
  int32_t (*evaluate)(void *ctx, const hdrpipe_display_info *disp, const hdrpipe_input *in, hdrpipe_plan *out);
  void (*notify_dv_error)(void *ctx, const char *log_line);
} hdrpipe_api;

typedef const hdrpipe_api *(*hdrpipe_get_fn)(void);

#endif
