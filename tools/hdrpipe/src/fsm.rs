//! Deterministic 3-tier fallback state machine for UHD Blu-ray / Dolby Vision playback on Windows.

use crate::display::{write_cstr, DisplayInfo};
use crate::metadata::{classify_format, HdrFormat};
use std::ffi::CStr;

#[allow(dead_code)]
pub const DV_AUTO: i32 = 0;
pub const DV_FORCE_HDR10: i32 = 1;
pub const DV_FORCE_SW: i32 = 2;

#[allow(dead_code)]
pub const RENDER_AUTO: i32 = 0;
pub const RENDER_GPU_NEXT: i32 = 1;
pub const RENDER_LIBMPV: i32 = 2;

#[allow(dead_code)]
pub const GPU_D3D11: i32 = 0;
pub const GPU_VULKAN: i32 = 1;

pub const TIER_1_HW_DV: i32 = 1;
pub const TIER_2_SW_DV: i32 = 2;
pub const TIER_3_HDR10_BASE: i32 = 3;

#[allow(dead_code)]
pub const REASON_NONE: i32 = 0;
pub const REASON_INIT: i32 = 1;
pub const REASON_HW_FAIL: i32 = 2;
pub const REASON_DROPS: i32 = 3;
pub const REASON_P7_COPY: i32 = 4;
pub const REASON_SDR_DISPLAY: i32 = 5;
pub const REASON_DV_ERROR: i32 = 6;
pub const REASON_USER_OVERRIDE: i32 = 7;

#[repr(C)]
#[derive(Clone, Copy)]
pub struct Input {
    pub video_codec: [u8; 32],
    pub primaries: [u8; 32],
    pub gamma: [u8; 32],
    pub colormatrix: [u8; 32],
    pub pixelformat: [u8; 32],
    pub hw_pixelformat: [u8; 32],
    pub hwdec_current: [u8; 32],
    pub out_primaries: [u8; 32],
    pub out_gamma: [u8; 32],
    pub el_type: [u8; 16],
    pub dv_profile: i32,
    pub has_hdr10_plus: i32,
    pub has_dv_el_track: i32,
    pub width: i32,
    pub height: i32,
    pub sig_peak: f64,
    pub max_luma: f64,
    pub decoder_drops: i64,
    pub frame_drops: i64,
    pub now_ms: i64,
    pub is_playing: i32,
    pub is_seeking: i32,
    pub dv_render_error: i32,
    pub hw_copy_mode: i32,
    pub active_vo_gpu_next: i32,
    pub file_loaded_ms_ago: i32,
    pub user_dv_mode: i32,
    pub user_render_mode: i32,
    pub user_gpu_api: i32,
    pub user_hwdec_pref: i32,
    pub dv7_el_mitigation: i32,
    pub cpu_threads: i32,
}

#[repr(C)]
#[derive(Clone, Copy)]
pub struct Plan {
    pub tier: i32,
    pub format: i32,
    pub want_gpu_next: i32,
    pub vf_strip_dv: i32,
    pub vd_lavc_threads: i32,
    pub target_colorspace_hint: i32,
    pub demuxer_max_mib: i32,
    pub demuxer_back_mib: i32,
    pub demuxer_readahead_secs: i32,
    pub refresh_seek_on_audio: i32,
    pub dirty: i32,
    pub transition_reason: i32,
    pub hwdec: [u8; 48],
    pub gpu_api: [u8; 16],
    pub gpu_context: [u8; 16],
    pub hdr_compute_peak: [u8; 8],
    pub tone_mapping: [u8; 16],
    pub target_prim: [u8; 16],
    pub target_trc: [u8; 16],
    pub target_hint_mode: [u8; 24],
    pub badge: [u8; 128],
    pub short_hdr: [u8; 32],
    pub detail: [u8; 160],
}

impl Default for Plan {
    fn default() -> Self {
        Self {
            tier: TIER_1_HW_DV,
            format: HdrFormat::Sdr as i32,
            want_gpu_next: 0,
            vf_strip_dv: 0,
            vd_lavc_threads: 0,
            target_colorspace_hint: 0,
            demuxer_max_mib: 0,
            demuxer_back_mib: 0,
            demuxer_readahead_secs: 20,
            refresh_seek_on_audio: 0,
            dirty: 1,
            transition_reason: REASON_INIT,
            hwdec: [0; 48],
            gpu_api: [0; 16],
            gpu_context: [0; 16],
            hdr_compute_peak: [0; 8],
            tone_mapping: [0; 16],
            target_prim: [0; 16],
            target_trc: [0; 16],
            target_hint_mode: [0; 24],
            badge: [0; 128],
            short_hdr: [0; 32],
            detail: [0; 160],
        }
    }
}

pub fn cstr_to_str(buf: &[u8]) -> &str {
    let end = buf.iter().position(|&b| b == 0).unwrap_or(buf.len());
    CStr::from_bytes_with_nul(&buf[..=end.min(buf.len().saturating_sub(1))])
        .ok()
        .and_then(|c| c.to_str().ok())
        .unwrap_or_else(|| std::str::from_utf8(&buf[..end]).unwrap_or(""))
}

#[derive(Clone, Debug, PartialEq, Eq)]
struct AppliedKey {
    tier: i32,
    want_gpu_next: bool,
    vf_strip_dv: bool,
    hwdec: &'static str,
    gpu_api: &'static str,
    hdr_compute_peak: &'static str,
    tone_mapping: &'static str,
    target_prim: &'static str,
    target_trc: &'static str,
    target_hint: bool,
    target_hint_mode: &'static str,
    demuxer_max_mib: i32,
}

pub struct StateMachine {
    tier: i32,
    hw_force_copy: bool,
    hw_failed: bool,
    dv_error_latched: bool,
    last_reason: i32,
    last_user_dv_mode: i32,
    last_user_hwdec_pref: i32,
    last_user_render_mode: i32,
    last_user_gpu_api: i32,
    // Rolling frame-drop window
    win_start_ms: i64,
    win_start_dec_drops: i64,
    win_start_vo_drops: i64,
    was_playing_clean: bool,
    prev_applied: Option<AppliedKey>,
}

impl Default for StateMachine {
    fn default() -> Self {
        Self::new()
    }
}

impl StateMachine {
    pub fn new() -> Self {
        Self {
            tier: TIER_1_HW_DV,
            hw_force_copy: false,
            hw_failed: false,
            dv_error_latched: false,
            last_reason: REASON_INIT,
            last_user_dv_mode: -1,
            last_user_hwdec_pref: -1,
            last_user_render_mode: -1,
            last_user_gpu_api: -1,
            win_start_ms: 0,
            win_start_dec_drops: 0,
            win_start_vo_drops: 0,
            was_playing_clean: false,
            prev_applied: None,
        }
    }

    pub fn reset(&mut self) {
        self.tier = TIER_1_HW_DV;
        self.hw_force_copy = false;
        self.hw_failed = false;
        self.dv_error_latched = false;
        self.last_reason = REASON_INIT;
        self.win_start_ms = 0;
        self.win_start_dec_drops = 0;
        self.win_start_vo_drops = 0;
        self.was_playing_clean = false;
        self.prev_applied = None;
    }

    pub fn latch_dv_error(&mut self) {
        self.dv_error_latched = true;
    }

    fn sw_threads(cpu_threads: i32) -> i32 {
        let c = if cpu_threads <= 0 { 8 } else { cpu_threads };
        c.clamp(2, 16)
    }

    pub fn evaluate(&mut self, disp: &DisplayInfo, inp: &Input) -> Plan {
        let mut plan = Plan::default();
        let primaries = cstr_to_str(&inp.primaries);
        let gamma = cstr_to_str(&inp.gamma);
        let colormatrix = cstr_to_str(&inp.colormatrix);
        let el_type = cstr_to_str(&inp.el_type);
        let hwdec_cur = cstr_to_str(&inp.hwdec_current);
        let out_gamma = cstr_to_str(&inp.out_gamma);

        let fmt = classify_format(
            inp.dv_profile,
            el_type,
            inp.has_dv_el_track != 0,
            inp.has_hdr10_plus != 0,
            primaries,
            gamma,
            colormatrix,
        );
        plan.format = fmt as i32;

        // If user switched override settings, clear transient latches so new policy applies cleanly.
        if self.last_user_dv_mode != inp.user_dv_mode
            || self.last_user_hwdec_pref != inp.user_hwdec_pref
            || self.last_user_render_mode != inp.user_render_mode
            || self.last_user_gpu_api != inp.user_gpu_api
        {
            if self.last_user_dv_mode != -1 {
                self.hw_failed = false;
                self.hw_force_copy = false;
                self.dv_error_latched = false;
                self.tier = TIER_1_HW_DV;
                self.last_reason = REASON_USER_OVERRIDE;
                self.win_start_ms = 0;
            }
            self.last_user_dv_mode = inp.user_dv_mode;
            self.last_user_hwdec_pref = inp.user_hwdec_pref;
            self.last_user_render_mode = inp.user_render_mode;
            self.last_user_gpu_api = inp.user_gpu_api;
        }

        if inp.dv_render_error != 0 {
            self.dv_error_latched = true;
        }

        // Decide renderer backend: gpu-next native HDR swapchain vs libmpv ANGLE FBO.
        let hdr_display = disp.hdr_enabled != 0;
        let want_gpu_next = match inp.user_render_mode {
            RENDER_GPU_NEXT => true,
            RENDER_LIBMPV => false,
            _ => hdr_display && fmt.is_hdr(),
        };
        let gpu_next_active = inp.active_vo_gpu_next != 0;
        let use_gpu_next_policy = want_gpu_next || gpu_next_active;

        let (gpu_api, gpu_ctx) = if inp.user_gpu_api == GPU_VULKAN {
            ("vulkan", "winvk")
        } else {
            ("d3d11", "d3d11")
        };

        // Check HW decoder health (only after 2s grace post FILE_LOADED and not user-forced SW)
        let user_forces_sw = inp.user_dv_mode == DV_FORCE_SW || inp.user_hwdec_pref == 2;
        let user_forces_hdr10 = inp.user_dv_mode == DV_FORCE_HDR10;

        if !user_forces_sw && !self.hw_failed && inp.file_loaded_ms_ago >= 2000 && inp.width > 0 {
            let hw_none = hwdec_cur.is_empty()
                || hwdec_cur.eq_ignore_ascii_case("no")
                || hwdec_cur.eq_ignore_ascii_case("none");
            if hw_none && inp.is_playing != 0 {
                // Zero-copy d3d11va failed or HW decoder couldn't open profile -> Tier 2 SW.
                self.hw_failed = true;
                self.last_reason = REASON_HW_FAIL;
            }
        }

        // Rolling frame-drop monitor (2.5s window while actively playing, ignoring seeks)
        let playing_clean = inp.is_playing != 0 && inp.is_seeking == 0 && inp.file_loaded_ms_ago >= 2500;
        if !playing_clean {
            self.was_playing_clean = false;
            self.win_start_ms = inp.now_ms;
            self.win_start_dec_drops = inp.decoder_drops;
            self.win_start_vo_drops = inp.frame_drops;
        } else if !self.was_playing_clean {
            self.was_playing_clean = true;
            self.win_start_ms = inp.now_ms;
            self.win_start_dec_drops = inp.decoder_drops;
            self.win_start_vo_drops = inp.frame_drops;
        } else if inp.now_ms - self.win_start_ms >= 2500 {
            let dec_delta = (inp.decoder_drops - self.win_start_dec_drops).max(0);
            let vo_delta = (inp.frame_drops - self.win_start_vo_drops).max(0);
            let total_drops = dec_delta + vo_delta;

            if !user_forces_sw && !self.hw_failed && total_drops >= 12 {
                if fmt.is_dv_p7() && !self.hw_force_copy && inp.hw_copy_mode == 0 && use_gpu_next_policy {
                    // First try d3d11va-copy so DV EL/RPU stays accessible in CPU memory.
                    self.hw_force_copy = true;
                    self.last_reason = REASON_P7_COPY;
                } else {
                    // Escalate from Tier 1 HW -> Tier 2 multi-threaded SW.
                    self.hw_failed = true;
                    self.last_reason = REASON_DROPS;
                }
            }
            self.win_start_ms = inp.now_ms;
            self.win_start_dec_drops = inp.decoder_drops;
            self.win_start_vo_drops = inp.frame_drops;
        }

        // DV P7 zero-copy guard: zero-copy d3d11va can drop/hide enhancement layer or RPU on some drivers.
        if !user_forces_sw
            && !self.hw_failed
            && fmt.is_dv_p7()
            && !self.hw_force_copy
            && use_gpu_next_policy
            && inp.user_hwdec_pref == 0
        {
            self.hw_force_copy = true;
            if self.last_reason == REASON_INIT {
                self.last_reason = REASON_P7_COPY;
            }
        }

        // Determine active tier & DV stripping
        let mut vf_strip_dv = false;
        let using_sw = user_forces_sw || self.hw_failed;

        if user_forces_hdr10 && fmt.can_strip_dv_to_hdr10() {
            vf_strip_dv = true;
            self.tier = TIER_3_HDR10_BASE;
            if self.last_reason == REASON_INIT {
                self.last_reason = REASON_USER_OVERRIDE;
            }
        } else if self.dv_error_latched && fmt.can_strip_dv_to_hdr10() {
            vf_strip_dv = true;
            self.tier = TIER_3_HDR10_BASE;
            self.last_reason = REASON_DV_ERROR;
        } else if !hdr_display && fmt.is_dv() {
            // SDR display or Windows HDR disabled:
            // Strip DV to HDR10 base for P7/P8.1 so libplacebo tone-maps cleanly without EL errors.
            // Keep DV reshaping ON for Profile 5 (IPTPQc2 cannot strip to HDR10!).
            if fmt.can_strip_dv_to_hdr10() && !use_gpu_next_policy {
                vf_strip_dv = true;
            }
            self.tier = TIER_3_HDR10_BASE;
            if self.last_reason == REASON_INIT {
                self.last_reason = REASON_SDR_DISPLAY;
            }
        } else if using_sw {
            self.tier = TIER_2_SW_DV;
        } else {
            self.tier = TIER_1_HW_DV;
        }

        // Choose hwdec string
        let hwdec: &'static str = if using_sw {
            "no"
        } else if inp.user_hwdec_pref == 1 {
            "cuda-copy"
        } else if !use_gpu_next_policy {
            // ANGLE/libmpv path requires -copy to avoid D3D11/GLES interop scanline corruption.
            "d3d11va-copy,dxva2-copy,auto-copy"
        } else if self.hw_force_copy {
            "d3d11va-copy,nvdec-copy,auto-copy-safe"
        } else {
            "auto-safe"
        };

        // Configure renderer color/HDR options
        let effective_dynamic = fmt.has_dynamic_metadata() && !vf_strip_dv;
        let hdr_compute_peak = if effective_dynamic || !fmt.is_hdr() {
            "no"
        } else {
            "auto"
        };

        let (target_hint, target_hint_mode, target_prim, target_trc, tone_mapping) =
            if use_gpu_next_policy && hdr_display {
                // True Windows HDR10 PQ passthrough via D3D11/Vulkan swapchain.
                let mode = if effective_dynamic {
                    "source-dynamic"
                } else {
                    "source"
                };
                (true, mode, "auto", "auto", "auto")
            } else {
                // SDR display or libmpv ANGLE FBO -> high-quality libplacebo tone-mapping.
                let tm = if effective_dynamic {
                    "spline"
                } else {
                    "bt.2446a"
                };
                (false, "target", "bt.709", "srgb", tm)
            };

        // demuxer-lavf DV7 EL stream-splitting audio-switch delay mitigation
        let mitigate_dv7 = inp.dv7_el_mitigation != 0 && fmt.is_dv_p7();
        let (demuxer_max_mib, demuxer_back_mib, demuxer_readahead_secs, refresh_seek) =
            if mitigate_dv7 {
                (64, 32, 10, 1)
            } else {
                (0, 0, 20, 0)
            };

        let applied = AppliedKey {
            tier: self.tier,
            want_gpu_next,
            vf_strip_dv,
            hwdec,
            gpu_api,
            hdr_compute_peak,
            tone_mapping,
            target_prim,
            target_trc,
            target_hint,
            target_hint_mode,
            demuxer_max_mib,
        };
        let dirty = self.prev_applied.as_ref() != Some(&applied);
        self.prev_applied = Some(applied);

        // Populate Plan struct
        plan.tier = self.tier;
        plan.want_gpu_next = if want_gpu_next { 1 } else { 0 };
        plan.vf_strip_dv = if vf_strip_dv { 1 } else { 0 };
        plan.vd_lavc_threads = if using_sw {
            Self::sw_threads(inp.cpu_threads)
        } else {
            0
        };
        plan.target_colorspace_hint = if target_hint { 1 } else { 0 };
        plan.demuxer_max_mib = demuxer_max_mib;
        plan.demuxer_back_mib = demuxer_back_mib;
        plan.demuxer_readahead_secs = demuxer_readahead_secs;
        plan.refresh_seek_on_audio = refresh_seek;
        plan.dirty = if dirty { 1 } else { 0 };
        plan.transition_reason = self.last_reason;

        write_cstr(&mut plan.hwdec, hwdec);
        write_cstr(&mut plan.gpu_api, gpu_api);
        write_cstr(&mut plan.gpu_context, gpu_ctx);
        write_cstr(&mut plan.hdr_compute_peak, hdr_compute_peak);
        write_cstr(&mut plan.tone_mapping, tone_mapping);
        write_cstr(&mut plan.target_prim, target_prim);
        write_cstr(&mut plan.target_trc, target_trc);
        write_cstr(&mut plan.target_hint_mode, target_hint_mode);

        // Build clean telemetry badge
        let out_is_pq = use_gpu_next_policy
            && hdr_display
            && (out_gamma.eq_ignore_ascii_case("pq")
                || out_gamma.eq_ignore_ascii_case("smpte2084")
                || target_hint);
        let out_label = if out_is_pq && fmt.is_hdr() {
            "HDR10 Output"
        } else if fmt.is_hdr() {
            "SDR Tone-Map"
        } else {
            "SDR"
        };
        let dec_label = if using_sw { "SW" } else { "HW" };

        let badge = if vf_strip_dv {
            format!("HDR10 Base Layer -> {} ({})", out_label, dec_label)
        } else {
            format!("{} -> {} ({})", fmt.label(), out_label, dec_label)
        };
        let short_hdr = if vf_strip_dv {
            "HDR10"
        } else {
            fmt.short_label()
        };
        let vo_label = if use_gpu_next_policy {
            if inp.user_gpu_api == GPU_VULKAN {
                "gpu-next/vk"
            } else {
                "gpu-next/d3d11"
            }
        } else {
            "libmpv/angle"
        };
        let detail = format!(
            "T{} {} · hw={} · peak={} · tm={}{}",
            self.tier,
            vo_label,
            if using_sw {
                "sw".to_string()
            } else if !hwdec_cur.is_empty() && hwdec_cur != "no" {
                hwdec_cur.to_string()
            } else {
                hwdec.to_string()
            },
            hdr_compute_peak,
            tone_mapping,
            if mitigate_dv7 { " · dv7-el-mit" } else { "" }
        );

        write_cstr(&mut plan.badge, &badge);
        write_cstr(&mut plan.short_hdr, short_hdr);
        write_cstr(&mut plan.detail, &detail);

        plan
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn base_input() -> Input {
        Input {
            video_codec: [0; 32],
            primaries: [0; 32],
            gamma: [0; 32],
            colormatrix: [0; 32],
            pixelformat: [0; 32],
            hw_pixelformat: [0; 32],
            hwdec_current: [0; 32],
            out_primaries: [0; 32],
            out_gamma: [0; 32],
            el_type: [0; 16],
            dv_profile: 0,
            has_hdr10_plus: 0,
            has_dv_el_track: 0,
            width: 3840,
            height: 2160,
            sig_peak: 0.0,
            max_luma: 0.0,
            decoder_drops: 0,
            frame_drops: 0,
            now_ms: 5000,
            is_playing: 1,
            is_seeking: 0,
            dv_render_error: 0,
            hw_copy_mode: 0,
            active_vo_gpu_next: 1,
            file_loaded_ms_ago: 5000,
            user_dv_mode: DV_AUTO,
            user_render_mode: RENDER_AUTO,
            user_gpu_api: GPU_D3D11,
            user_hwdec_pref: 0,
            dv7_el_mitigation: 1,
            cpu_threads: 12,
        }
    }

    fn hdr_display() -> DisplayInfo {
        DisplayInfo {
            hdr_supported: 1,
            hdr_enabled: 1,
            wcg_enabled: 1,
            bits_per_channel: 10,
            sdr_white_nits: 160,
            monitor_name: [0; 64],
        }
    }

    fn sdr_display() -> DisplayInfo {
        DisplayInfo::default()
    }

    #[test]
    fn dv_p7_fel_on_hdr_display_uses_copy_and_dynamic_peak_no() {
        let mut sm = StateMachine::new();
        let mut inp = base_input();
        inp.dv_profile = 7;
        write_cstr(&mut inp.el_type, "FEL");
        write_cstr(&mut inp.primaries, "bt.2020");
        write_cstr(&mut inp.gamma, "pq");
        write_cstr(&mut inp.hwdec_current, "d3d11va-copy");
        write_cstr(&mut inp.out_gamma, "pq");
        inp.hw_copy_mode = 1;

        let p = sm.evaluate(&hdr_display(), &inp);
        assert_eq!(p.tier, TIER_1_HW_DV);
        assert_eq!(p.format, HdrFormat::DvP7Fel as i32);
        assert_eq!(p.vf_strip_dv, 0);
        assert_eq!(cstr_to_str(&p.hdr_compute_peak), "no");
        assert_eq!(cstr_to_str(&p.target_hint_mode), "source-dynamic");
        assert_eq!(p.target_colorspace_hint, 1);
        assert!(cstr_to_str(&p.hwdec).starts_with("d3d11va-copy"));
        assert_eq!(p.demuxer_max_mib, 64);
        assert_eq!(p.refresh_seek_on_audio, 1);
        assert_eq!(cstr_to_str(&p.badge), "DV Profile 7 FEL -> HDR10 Output (HW)");
    }

    #[test]
    fn dv_p7_mel_sw_fallback_on_drops() {
        let mut sm = StateMachine::new();
        let mut inp = base_input();
        inp.dv_profile = 7;
        write_cstr(&mut inp.el_type, "MEL");
        write_cstr(&mut inp.hwdec_current, "d3d11va-copy");
        write_cstr(&mut inp.out_gamma, "pq");
        inp.hw_copy_mode = 1;

        let _ = sm.evaluate(&hdr_display(), &inp);
        inp.now_ms = 8000;
        inp.decoder_drops = 15;
        let p = sm.evaluate(&hdr_display(), &inp);
        assert_eq!(p.tier, TIER_2_SW_DV);
        assert_eq!(cstr_to_str(&p.hwdec), "no");
        assert_eq!(p.vd_lavc_threads, 12);
        assert_eq!(p.transition_reason, REASON_DROPS);
        assert_eq!(cstr_to_str(&p.badge), "DV Profile 7 MEL -> HDR10 Output (SW)");
    }

    #[test]
    fn dv_p5_never_strips_dolbyvision_even_on_sdr_or_error() {
        let mut sm = StateMachine::new();
        let mut inp = base_input();
        inp.dv_profile = 5;
        inp.active_vo_gpu_next = 0;
        inp.dv_render_error = 1;
        inp.user_dv_mode = DV_FORCE_HDR10;
        write_cstr(&mut inp.hwdec_current, "d3d11va-copy");

        let p = sm.evaluate(&sdr_display(), &inp);
        assert_eq!(p.format, HdrFormat::DvP5 as i32);
        assert_eq!(p.vf_strip_dv, 0, "DV Profile 5 must never set dolbyvision=no");
        assert_eq!(p.target_colorspace_hint, 0);
        assert_eq!(cstr_to_str(&p.target_prim), "bt.709");
        assert_eq!(cstr_to_str(&p.target_trc), "srgb");
        assert!(cstr_to_str(&p.badge).contains("DV Profile 5 -> SDR Tone-Map"));
    }

    #[test]
    fn force_hdr10_strips_dv_for_p81_and_p7() {
        let mut sm = StateMachine::new();
        let mut inp = base_input();
        inp.dv_profile = 8;
        inp.user_dv_mode = DV_FORCE_HDR10;
        write_cstr(&mut inp.hwdec_current, "d3d11va");
        write_cstr(&mut inp.out_gamma, "pq");

        let p = sm.evaluate(&hdr_display(), &inp);
        assert_eq!(p.tier, TIER_3_HDR10_BASE);
        assert_eq!(p.vf_strip_dv, 1);
        assert_eq!(cstr_to_str(&p.hdr_compute_peak), "auto");
        assert_eq!(cstr_to_str(&p.short_hdr), "HDR10");
        assert_eq!(cstr_to_str(&p.badge), "HDR10 Base Layer -> HDR10 Output (HW)");
    }

    #[test]
    fn hdr10_plus_disables_compute_peak_static_hdr10_keeps_auto() {
        let mut sm = StateMachine::new();
        let mut inp = base_input();
        inp.has_hdr10_plus = 1;
        write_cstr(&mut inp.primaries, "bt.2020");
        write_cstr(&mut inp.gamma, "pq");
        write_cstr(&mut inp.hwdec_current, "d3d11va");
        let p_plus = sm.evaluate(&hdr_display(), &inp);
        assert_eq!(p_plus.format, HdrFormat::Hdr10Plus as i32);
        assert_eq!(cstr_to_str(&p_plus.hdr_compute_peak), "no");

        inp.has_hdr10_plus = 0;
        let p_static = sm.evaluate(&hdr_display(), &inp);
        assert_eq!(p_static.format, HdrFormat::Hdr10 as i32);
        assert_eq!(cstr_to_str(&p_static.hdr_compute_peak), "auto");
    }

    #[test]
    fn hw_failure_falls_back_to_sw() {
        let mut sm = StateMachine::new();
        let mut inp = base_input();
        inp.dv_profile = 8;
        write_cstr(&mut inp.hwdec_current, "no");
        let p = sm.evaluate(&hdr_display(), &inp);
        assert_eq!(p.tier, TIER_2_SW_DV);
        assert_eq!(p.transition_reason, REASON_HW_FAIL);
        assert_eq!(cstr_to_str(&p.hwdec), "no");
    }

    #[test]
    fn user_force_sw_with_vulkan() {
        let mut sm = StateMachine::new();
        let mut inp = base_input();
        inp.dv_profile = 7;
        write_cstr(&mut inp.el_type, "FEL");
        inp.user_dv_mode = DV_FORCE_SW;
        inp.user_gpu_api = GPU_VULKAN;
        inp.cpu_threads = 24;
        let p = sm.evaluate(&hdr_display(), &inp);
        assert_eq!(p.tier, TIER_2_SW_DV);
        assert_eq!(cstr_to_str(&p.gpu_api), "vulkan");
        assert_eq!(cstr_to_str(&p.gpu_context), "winvk");
        assert_eq!(p.vd_lavc_threads, 16);
    }

    #[test]
    fn dv_log_error_detector() {
        assert!(crate::metadata::is_dv_init_error("[vo/gpu-next] Failed to initialize Dolby Vision NLQ shader"));
        assert!(crate::metadata::is_dv_init_error("[ffmpeg/video] hevc: Invalid RPU data, discarding"));
        assert!(!crate::metadata::is_dv_init_error("[vo/gpu-next] Dolby Vision Profile 8.1 detected"));
    }

    #[test]
    fn unknown_dv_profile_never_strips_and_never_guesses_p81() {
        let mut sm = StateMachine::new();
        let mut inp = base_input();
        inp.dv_profile = 0;
        write_cstr(&mut inp.colormatrix, "dolbyvision");
        write_cstr(&mut inp.gamma, "pq");
        inp.active_vo_gpu_next = 0;
        inp.dv_render_error = 1;
        inp.user_dv_mode = DV_FORCE_HDR10;
        let p = sm.evaluate(&sdr_display(), &inp);
        assert_eq!(p.format, HdrFormat::DvOther as i32);
        assert_eq!(p.vf_strip_dv, 0, "Unknown DV profile must never strip dolbyvision=no");
    }

    #[test]
    fn dv_p84_hlg_is_classified_and_not_stripped() {
        let mut sm = StateMachine::new();
        let mut inp = base_input();
        inp.dv_profile = 8;
        write_cstr(&mut inp.gamma, "hlg");
        write_cstr(&mut inp.out_gamma, "hlg");
        let p = sm.evaluate(&sdr_display(), &inp);
        assert_eq!(p.format, HdrFormat::DvP84 as i32);
        assert_eq!(p.vf_strip_dv, 0, "DV Profile 8.4 (HLG) must not strip to HDR10");
        assert!(cstr_to_str(&p.badge).contains("DV Profile 8.4"));
    }
}
