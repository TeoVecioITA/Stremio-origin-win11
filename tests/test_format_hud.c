#include "ui/format_hud.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void) {
  FormatRawInput in;
  MediaBadgeState out;

  /* 1. DV Profile 7 FEL + Dolby Atmos TrueHD Passthrough */
  memset(&in, 0, sizeof in);
  in.dv_profile = 7;
  strcpy(in.el_type, "FEL");
  strcpy(in.gamma, "pq");
  strcpy(in.out_gamma, "pq");
  in.hdr_display = 1;
  strcpy(in.audio_codec, "truehd");
  strcpy(in.audio_title, "English TrueHD Atmos 7.1");
  strcpy(in.audio_out_fmt, "spdif-truehd");
  format_hud_classify(&in, &out);
  assert(out.video == VB_DOLBY_VISION);
  assert(!strcmp(out.video_label, "DOLBY VISION"));
  assert(!strcmp(out.video_sub, "P7 FEL"));
  assert(!out.is_tone_mapped);
  assert(out.audio == AB_DOLBY_ATMOS);
  assert(!strcmp(out.audio_sub, "PASSTHROUGH"));
  assert(out.is_passthrough);

  /* 2. DV Profile 5 tone-mapped to SDR + DD+ Atmos */
  memset(&in, 0, sizeof in);
  in.dv_profile = 5;
  strcpy(in.colormatrix, "dolbyvision");
  strcpy(in.out_gamma, "srgb");
  in.hdr_display = 0;
  strcpy(in.audio_codec, "eac3");
  strcpy(in.audio_profile, "Dolby Digital Plus + Dolby Atmos");
  format_hud_classify(&in, &out);
  assert(out.video == VB_DOLBY_VISION);
  assert(!strcmp(out.video_sub, "SDR TM"));
  assert(out.is_tone_mapped);
  assert(out.audio == AB_DOLBY_ATMOS);
  assert(!strcmp(out.audio_sub, "DD+"));

  /* 3. DV Profile 7 fallback to HDR10 (vf_strip_dv=1) */
  memset(&in, 0, sizeof in);
  in.dv_profile = 7;
  in.vf_strip_dv = 1;
  in.hdr_display = 1;
  strcpy(in.gamma, "pq");
  strcpy(in.out_gamma, "pq");
  format_hud_classify(&in, &out);
  assert(out.video == VB_HDR10);
  assert(!strcmp(out.video_sub, "DV FALLBACK"));

  /* 4. HDR10+ + DTS:X */
  memset(&in, 0, sizeof in);
  in.has_hdr10_plus = 1;
  in.hdr_display = 1;
  strcpy(in.gamma, "pq");
  strcpy(in.out_gamma, "pq");
  strcpy(in.audio_codec, "dts");
  strcpy(in.audio_title, "DTS:X 7.1");
  in.audio_channels = 8;
  format_hud_classify(&in, &out);
  assert(out.video == VB_HDR10_PLUS);
  assert(out.audio == AB_DTS_X);
  assert(!strcmp(out.audio_sub, "7.1"));

  /* 5. HLG + DTS-HD MA */
  memset(&in, 0, sizeof in);
  in.hdr_display = 1;
  strcpy(in.gamma, "hlg");
  strcpy(in.out_gamma, "hlg");
  strcpy(in.audio_codec, "dts");
  strcpy(in.audio_profile, "DTS-HD MA");
  in.audio_channels = 6;
  format_hud_classify(&in, &out);
  assert(out.video == VB_HLG);
  assert(out.audio == AB_DTS_HD_MA);
  assert(!strcmp(out.audio_sub, "5.1"));

  /* 6. SDR 4K hidden by default, shown when enabled */
  memset(&in, 0, sizeof in);
  in.width = 3840;
  in.height = 2160;
  strcpy(in.gamma, "bt.1886");
  format_hud_reset();
  format_hud_notify_change(&in, 1000);
  format_hud_tick(1100, 1, 0); /* before 250ms debounce */
  assert(!format_hud_anim_state(1100, NULL, NULL, NULL));
  format_hud_tick(1300, 1, 0); /* after debounce, SDR hidden */
  assert(!format_hud_anim_state(1300, NULL, NULL, NULL));
  format_hud_notify_change(&in, 2000);
  format_hud_tick(2300, 1, 1); /* SDR enabled */
  float a = 0, sx = 0;
  assert(format_hud_anim_state(2300, &a, &sx, &out));
  assert(out.video == VB_SDR_4K);
  assert(a == 0.0f && sx > 27.0f);

  /* 7. Timing curve: slide-in -> hold -> fade-out -> collapsed */
  assert(format_hud_anim_state(2550, &a, &sx, NULL)); /* end of 250ms in */
  assert(a > 0.99f && sx < 0.01f);
  assert(format_hud_anim_state(9050, &a, &sx, NULL)); /* end of 6500ms hold */
  assert(a > 0.99f);
  assert(format_hud_anim_state(9250, &a, &sx, NULL)); /* mid 400ms fade-out */
  assert(a > 0.6f && a < 0.9f);
  assert(!format_hud_anim_state(9450, &a, &sx, NULL)); /* collapsed */

  /* 8. Deduplication: same signature does not re-trigger */
  format_hud_notify_change(&in, 10000);
  format_hud_tick(10300, 1, 1);
  assert(!format_hud_anim_state(10300, NULL, NULL, NULL));

  /* 9. Format change re-triggers immediately after debounce */
  strcpy(in.audio_codec, "truehd");
  format_hud_notify_change(&in, 11000);
  format_hud_tick(11300, 1, 1);
  assert(format_hud_anim_state(11300, NULL, NULL, &out));
  assert(out.audio == AB_TRUEHD);

  /* 10. The same thing told at each frame does not put it off (gpu-next, HDR10 shown in SDR) */
  format_hud_reset();
  for (uint32_t t = 12000; t <= 12300; t += 16) { format_hud_notify_change(&in, t); format_hud_tick(t, 1, 1); }
  assert(format_hud_anim_state(12300, NULL, NULL, NULL));

  printf("format_hud tests: ALL PASSED (10/10)\n");
  return 0;
}
