//! Win32 DisplayConfig probe for Windows 10/11 HDR (Advanced Color) and SDR white level.
//! Uses zero external crates — binds directly to user32.dll via extern "system".

#[repr(C)]
#[derive(Clone, Copy)]
pub struct DisplayInfo {
    pub hdr_supported: i32,
    pub hdr_enabled: i32,
    pub wcg_enabled: i32,
    pub bits_per_channel: i32,
    pub sdr_white_nits: i32,
    pub monitor_name: [u8; 64],
}

impl Default for DisplayInfo {
    fn default() -> Self {
        Self {
            hdr_supported: 0,
            hdr_enabled: 0,
            wcg_enabled: 0,
            bits_per_channel: 8,
            sdr_white_nits: 80,
            monitor_name: [0; 64],
        }
    }
}

pub fn write_cstr(dst: &mut [u8], s: &str) {
    let bytes = s.as_bytes();
    let n = bytes.len().min(dst.len().saturating_sub(1));
    dst[..n].copy_from_slice(&bytes[..n]);
    dst[n] = 0;
}

#[cfg(windows)]
mod win {
    use super::{write_cstr, DisplayInfo};
    use std::ffi::c_void;
    use std::mem::size_of;

    #[repr(C)]
    #[derive(Clone, Copy, Default)]
    struct Luid {
        low_part: u32,
        high_part: i32,
    }

    #[repr(C)]
    #[derive(Clone, Copy, Default)]
    struct Rect {
        left: i32,
        top: i32,
        right: i32,
        bottom: i32,
    }

    #[repr(C)]
    #[derive(Clone, Copy)]
    struct MonitorInfoExW {
        cb_size: u32,
        rc_monitor: Rect,
        rc_work: Rect,
        dw_flags: u32,
        sz_device: [u16; 32],
    }

    #[repr(C)]
    #[derive(Clone, Copy, Default)]
    struct DisplayConfigRational {
        numerator: u32,
        denominator: u32,
    }

    #[repr(C)]
    #[derive(Clone, Copy, Default)]
    struct DisplayConfigPathSourceInfo {
        adapter_id: Luid,
        id: u32,
        mode_info_idx: u32,
        status_flags: u32,
    }

    #[repr(C)]
    #[derive(Clone, Copy, Default)]
    struct DisplayConfigPathTargetInfo {
        adapter_id: Luid,
        id: u32,
        mode_info_idx: u32,
        output_technology: u32,
        rotation: u32,
        scaling: u32,
        refresh_rate: DisplayConfigRational,
        scan_line_ordering: u32,
        target_available: i32,
        status_flags: u32,
    }

    #[repr(C)]
    #[derive(Clone, Copy, Default)]
    struct DisplayConfigPathInfo {
        source_info: DisplayConfigPathSourceInfo,
        target_info: DisplayConfigPathTargetInfo,
        flags: u32,
    }

    #[repr(C)]
    #[derive(Clone, Copy)]
    struct DisplayConfigModeInfo {
        info_type: u32,
        id: u32,
        adapter_id: Luid,
        _union_pad: [u8; 48],
    }

    impl Default for DisplayConfigModeInfo {
        fn default() -> Self {
            Self {
                info_type: 0,
                id: 0,
                adapter_id: Luid::default(),
                _union_pad: [0; 48],
            }
        }
    }

    #[repr(C)]
    #[derive(Clone, Copy, Default)]
    struct DisplayConfigDeviceInfoHeader {
        info_type: i32,
        size: u32,
        adapter_id: Luid,
        id: u32,
    }

    #[repr(C)]
    #[derive(Clone, Copy)]
    struct DisplayConfigSourceDeviceName {
        header: DisplayConfigDeviceInfoHeader,
        view_gdi_device_name: [u16; 32],
    }

    #[repr(C)]
    #[derive(Clone, Copy)]
    struct DisplayConfigTargetDeviceName {
        header: DisplayConfigDeviceInfoHeader,
        flags: u32,
        output_technology: u32,
        edid_manufacture_id: u16,
        edid_product_code_id: u16,
        connector_instance: u32,
        monitor_friendly_device_name: [u16; 64],
        monitor_device_path: [u16; 128],
    }

    #[repr(C)]
    #[derive(Clone, Copy)]
    struct DisplayConfigGetAdvancedColorInfo {
        header: DisplayConfigDeviceInfoHeader,
        value: u32,
        color_encoding: u32,
        bits_per_color_channel: u32,
    }

    #[repr(C)]
    #[derive(Clone, Copy)]
    struct DisplayConfigSdrWhiteLevel {
        header: DisplayConfigDeviceInfoHeader,
        sdr_white_level: u32,
    }

    const QDC_ONLY_ACTIVE_PATHS: u32 = 0x0000_0002;
    const MONITOR_DEFAULTTOPRIMARY: u32 = 0x0000_0001;
    const DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME: i32 = 1;
    const DISPLAYCONFIG_DEVICE_INFO_GET_TARGET_NAME: i32 = 2;
    const DISPLAYCONFIG_DEVICE_INFO_GET_ADVANCED_COLOR_INFO: i32 = 9;
    const DISPLAYCONFIG_DEVICE_INFO_GET_SDR_WHITE_LEVEL: i32 = 11;

    #[link(name = "user32")]
    extern "system" {
        fn MonitorFromWindow(hwnd: *mut c_void, dw_flags: u32) -> *mut c_void;
        fn GetMonitorInfoW(hmonitor: *mut c_void, lpmi: *mut MonitorInfoExW) -> i32;
        fn GetDisplayConfigBufferSizes(
            flags: u32,
            num_path_array_elements: *mut u32,
            num_mode_info_array_elements: *mut u32,
        ) -> i32;
        fn QueryDisplayConfig(
            flags: u32,
            num_path_array_elements: *mut u32,
            path_array: *mut DisplayConfigPathInfo,
            num_mode_info_array_elements: *mut u32,
            mode_info_array: *mut DisplayConfigModeInfo,
            current_topology_id: *mut u32,
        ) -> i32;
        fn DisplayConfigGetDeviceInfo(request_packet: *mut DisplayConfigDeviceInfoHeader) -> i32;
    }

    fn utf16_to_string(buf: &[u16]) -> String {
        let len = buf.iter().position(|&c| c == 0).unwrap_or(buf.len());
        String::from_utf16_lossy(&buf[..len])
    }

    pub fn query_display_win(hwnd: *mut c_void) -> DisplayInfo {
        let mut out = DisplayInfo::default();
        write_cstr(&mut out.monitor_name, "Unknown");

        // Resolve target GDI monitor device name (e.g. \\.\DISPLAY1) from HWND.
        let mut target_gdi = [0u16; 32];
        unsafe {
            let hmon = MonitorFromWindow(hwnd, MONITOR_DEFAULTTOPRIMARY);
            if !hmon.is_null() {
                let mut mi = MonitorInfoExW {
                    cb_size: size_of::<MonitorInfoExW>() as u32,
                    rc_monitor: Rect::default(),
                    rc_work: Rect::default(),
                    dw_flags: 0,
                    sz_device: [0; 32],
                };
                if GetMonitorInfoW(hmon, &mut mi) != 0 {
                    target_gdi = mi.sz_device;
                }
            }

            let mut num_paths = 0u32;
            let mut num_modes = 0u32;
            if GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS, &mut num_paths, &mut num_modes) != 0
                || num_paths == 0
            {
                return out;
            }
            let mut paths = vec![DisplayConfigPathInfo::default(); num_paths as usize];
            let mut modes = vec![DisplayConfigModeInfo::default(); num_modes.max(1) as usize];
            if QueryDisplayConfig(
                QDC_ONLY_ACTIVE_PATHS,
                &mut num_paths,
                paths.as_mut_ptr(),
                &mut num_modes,
                modes.as_mut_ptr(),
                std::ptr::null_mut(),
            ) != 0
            {
                return out;
            }

            let want_gdi = utf16_to_string(&target_gdi);
            let mut chosen: Option<&DisplayConfigPathInfo> = None;

            for path in paths.iter().take(num_paths as usize) {
                let mut sname = DisplayConfigSourceDeviceName {
                    header: DisplayConfigDeviceInfoHeader {
                        info_type: DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME,
                        size: size_of::<DisplayConfigSourceDeviceName>() as u32,
                        adapter_id: path.source_info.adapter_id,
                        id: path.source_info.id,
                    },
                    view_gdi_device_name: [0; 32],
                };
                if DisplayConfigGetDeviceInfo(&mut sname.header) == 0 {
                    let gdi = utf16_to_string(&sname.view_gdi_device_name);
                    if !want_gdi.is_empty() && gdi.eq_ignore_ascii_case(&want_gdi) {
                        chosen = Some(path);
                        break;
                    }
                    if chosen.is_none() {
                        chosen = Some(path);
                    }
                }
            }

            let Some(path) = chosen else { return out };

            // Friendly monitor name
            let mut tname = DisplayConfigTargetDeviceName {
                header: DisplayConfigDeviceInfoHeader {
                    info_type: DISPLAYCONFIG_DEVICE_INFO_GET_TARGET_NAME,
                    size: size_of::<DisplayConfigTargetDeviceName>() as u32,
                    adapter_id: path.target_info.adapter_id,
                    id: path.target_info.id,
                },
                flags: 0,
                output_technology: 0,
                edid_manufacture_id: 0,
                edid_product_code_id: 0,
                connector_instance: 0,
                monitor_friendly_device_name: [0; 64],
                monitor_device_path: [0; 128],
            };
            if DisplayConfigGetDeviceInfo(&mut tname.header) == 0 {
                let friendly = utf16_to_string(&tname.monitor_friendly_device_name);
                if !friendly.is_empty() {
                    write_cstr(&mut out.monitor_name, &friendly);
                } else if !want_gdi.is_empty() {
                    write_cstr(&mut out.monitor_name, &want_gdi);
                }
            } else if !want_gdi.is_empty() {
                write_cstr(&mut out.monitor_name, &want_gdi);
            }

            // Advanced Color (HDR) flags
            let mut aci = DisplayConfigGetAdvancedColorInfo {
                header: DisplayConfigDeviceInfoHeader {
                    info_type: DISPLAYCONFIG_DEVICE_INFO_GET_ADVANCED_COLOR_INFO,
                    size: size_of::<DisplayConfigGetAdvancedColorInfo>() as u32,
                    adapter_id: path.target_info.adapter_id,
                    id: path.target_info.id,
                },
                value: 0,
                color_encoding: 0,
                bits_per_color_channel: 0,
            };
            if DisplayConfigGetDeviceInfo(&mut aci.header) == 0 {
                let supported = (aci.value & 0x1) != 0;
                let enabled = (aci.value & 0x2) != 0;
                let wcg = (aci.value & 0x4) != 0;
                out.hdr_supported = if supported { 1 } else { 0 };
                out.hdr_enabled = if enabled { 1 } else { 0 };
                out.wcg_enabled = if wcg { 1 } else { 0 };
                if aci.bits_per_color_channel > 0 {
                    out.bits_per_channel = aci.bits_per_color_channel as i32;
                }
            }

            // SDR white level (reported in units of 1000 = 80 nits)
            let mut swl = DisplayConfigSdrWhiteLevel {
                header: DisplayConfigDeviceInfoHeader {
                    info_type: DISPLAYCONFIG_DEVICE_INFO_GET_SDR_WHITE_LEVEL,
                    size: size_of::<DisplayConfigSdrWhiteLevel>() as u32,
                    adapter_id: path.target_info.adapter_id,
                    id: path.target_info.id,
                },
                sdr_white_level: 1000,
            };
            if DisplayConfigGetDeviceInfo(&mut swl.header) == 0 && swl.sdr_white_level > 0 {
                out.sdr_white_nits = ((swl.sdr_white_level as f64 / 1000.0) * 80.0).round() as i32;
            }
        }
        out
    }
}

pub fn query_display(hwnd: *mut std::ffi::c_void) -> DisplayInfo {
    #[cfg(windows)]
    {
        win::query_display_win(hwnd)
    }
    #[cfg(not(windows))]
    {
        let _ = hwnd;
        DisplayInfo::default()
    }
}
