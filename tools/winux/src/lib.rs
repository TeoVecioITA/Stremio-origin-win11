//! Windows 11 desktop UX logic in pure Rust (zero external crates).
//! - Traffic-light chrome hit-testing (Yellow Min / Green Max-Restore / Red Close / Drag strip)
//! - 4K TV connect -> disconnect DPI & monitor-rect rescaling math
//! - SMTC Control Center update deduplication/gating

use std::ffi::{c_char, CStr};
use std::sync::Mutex;

const API_VERSION: i32 = 1;
const LAYOUT_W: f32 = 1920.0;
const LAYOUT_H: f32 = 1080.0;

pub const BTN_NONE: i32 = 0;
pub const BTN_MIN: i32 = 1;
pub const BTN_MAX: i32 = 2;
pub const BTN_CLS: i32 = 3;
pub const BTN_DRAG: i32 = 4;

#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct WinuxRect {
    pub x: i32,
    pub y: i32,
    pub w: i32,
    pub h: i32,
}

#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct LayoutAction {
    pub move_resize: i32,
    pub x: i32,
    pub y: i32,
    pub w: i32,
    pub h: i32,
    pub mon_changed: i32,
}

#[repr(C)]
pub struct WinuxApi {
    api: extern "C" fn() -> i32,
    hit_test: extern "C" fn(i32, i32, i32, i32, i32, i32) -> i32,
    compute_restore_rect: extern "C" fn(*const WinuxRect, *mut WinuxRect) -> i32,
    compute_rescale: extern "C" fn(
        i32,
        i32,
        *const WinuxRect,
        *const WinuxRect,
        *const WinuxRect,
        i32,
        i32,
        u64,
        u32,
        i32,
        *mut LayoutAction,
    ) -> i32,
    text_scale: extern "C" fn(i32, f32) -> f32,
    smtc_should_push: extern "C" fn(i32, *const c_char, f64, f64) -> i32,
}

pub struct ScaleState {
    last_mon: u64,
    last_dpi: u32,
    smtc_state: i32,
    smtc_title: String,
    smtc_pos: f64,
    smtc_dur: f64,
}

static STATE: Mutex<ScaleState> = Mutex::new(ScaleState {
    last_mon: 0,
    last_dpi: 0,
    smtc_state: -1,
    smtc_title: String::new(),
    smtc_pos: -1.0,
    smtc_dur: -1.0,
});

pub fn hit_test_inner(px: i32, py: i32, win_w: i32, win_h: i32, is_full: bool, player_open: bool) -> i32 {
    if win_w <= 0 || win_h <= 0 {
        return BTN_NONE;
    }
    let lx = (px as f32) * (LAYOUT_W / win_w as f32);
    let ly = (py as f32) * (LAYOUT_H / win_h as f32);
    if (10.0..=44.0).contains(&ly) {
        if (1812.0..=1844.0).contains(&lx) {
            return BTN_MIN;
        }
        if (1844.0..=1874.0).contains(&lx) {
            return BTN_MAX;
        }
        if (1874.0..=1908.0).contains(&lx) {
            return BTN_CLS;
        }
    }
    if !is_full && !player_open && ly >= 0.0 && ly <= 34.0 && lx < 1800.0 {
        return BTN_DRAG;
    }
    BTN_NONE
}

pub fn restore_rect_inner(work: WinuxRect) -> WinuxRect {
    let mw = work.w.max(640);
    let mh = work.h.max(400);
    let mut rw = if mw > 1440 { 1280 } else { (mw as f32 * 0.85) as i32 };
    let mut rh = rw * 9 / 16;
    if rh > mh - 40 {
        rh = mh - 40;
        rw = rh * 16 / 9;
    }
    rw = rw.max(640).min(mw);
    rh = rh.max(360).min(mh);
    WinuxRect {
        x: work.x + (mw - rw) / 2,
        y: work.y + (mh - rh) / 2,
        w: rw,
        h: rh,
    }
}

pub fn compute_rescale_inner(
    st: &mut ScaleState,
    is_full: bool,
    is_min: bool,
    mon: WinuxRect,
    work: WinuxRect,
    cur: WinuxRect,
    win_w: i32,
    win_h: i32,
    mon_handle: u64,
    dpi: u32,
    force: bool,
) -> LayoutAction {
    let mon_changed = mon_handle != st.last_mon || dpi != st.last_dpi;
    if !force && !mon_changed {
        return LayoutAction::default();
    }
    st.last_mon = mon_handle;
    st.last_dpi = dpi;

    let mut act = LayoutAction {
        mon_changed: if mon_changed { 1 } else { 0 },
        ..LayoutAction::default()
    };

    if is_full && mon.w > 100 && mon.h > 100 {
        if cur.x != mon.x || cur.y != mon.y || cur.w != mon.w || cur.h != mon.h {
            act.move_resize = 1;
            act.x = mon.x;
            act.y = mon.y;
            act.w = mon.w;
            act.h = mon.h;
        }
    } else if !is_min && mon_changed && work.w > 200 && work.h > 200 && (win_w > work.w || win_h > work.h) {
        let nw = win_w.min(work.w - 24).max(400);
        let nh = win_h.min(work.h - 40).max(240);
        act.move_resize = 1;
        act.x = work.x + (work.w - nw) / 2;
        act.y = work.y + (work.h - nh) / 2;
        act.w = nw;
        act.h = nh;
    }

    act
}

pub fn text_scale_inner(drawable_w: i32, layout_w: f32) -> f32 {
    if drawable_w <= 0 || layout_w <= 0.0 {
        return 1.0;
    }
    let s = drawable_w as f32 / layout_w;
    if s < 1.0 { 1.0 } else { s }
}

extern "C" fn api_ver() -> i32 {
    API_VERSION
}

extern "C" fn api_hit_test(px: i32, py: i32, win_w: i32, win_h: i32, is_full: i32, player_open: i32) -> i32 {
    hit_test_inner(px, py, win_w, win_h, is_full != 0, player_open != 0)
}

extern "C" fn api_restore_rect(work: *const WinuxRect, out: *mut WinuxRect) -> i32 {
    if work.is_null() || out.is_null() {
        return -1;
    }
    unsafe {
        *out = restore_rect_inner(*work);
    }
    0
}

extern "C" fn api_compute_rescale(
    is_full: i32,
    is_min: i32,
    mon: *const WinuxRect,
    work: *const WinuxRect,
    cur: *const WinuxRect,
    win_w: i32,
    win_h: i32,
    mon_handle: u64,
    dpi: u32,
    force: i32,
    out: *mut LayoutAction,
) -> i32 {
    if mon.is_null() || work.is_null() || cur.is_null() || out.is_null() {
        return -1;
    }
    let Ok(mut st) = STATE.lock() else { return -2 };
    unsafe {
        *out = compute_rescale_inner(
            &mut st,
            is_full != 0,
            is_min != 0,
            *mon,
            *work,
            *cur,
            win_w,
            win_h,
            mon_handle,
            dpi,
            force != 0,
        );
    }
    0
}

extern "C" fn api_text_scale(drawable_w: i32, layout_w: f32) -> f32 {
    text_scale_inner(drawable_w, layout_w)
}

extern "C" fn api_smtc_should_push(state: i32, title: *const c_char, pos_sec: f64, dur_sec: f64) -> i32 {
    let t = if title.is_null() {
        ""
    } else {
        unsafe { CStr::from_ptr(title).to_str().unwrap_or("") }
    };
    let Ok(mut st) = STATE.lock() else { return 1 };
    let changed = state != st.smtc_state
        || t != st.smtc_title
        || (pos_sec - st.smtc_pos).abs() >= 0.75
        || (dur_sec - st.smtc_dur).abs() >= 1.0;
    if changed {
        st.smtc_state = state;
        st.smtc_title = t.to_string();
        st.smtc_pos = pos_sec;
        st.smtc_dur = dur_sec;
        1
    } else {
        0
    }
}

static API_TABLE: WinuxApi = WinuxApi {
    api: api_ver,
    hit_test: api_hit_test,
    compute_restore_rect: api_restore_rect,
    compute_rescale: api_compute_rescale,
    text_scale: api_text_scale,
    smtc_should_push: api_smtc_should_push,
};

#[no_mangle]
pub extern "C" fn winux_get() -> *const WinuxApi {
    &API_TABLE
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn traffic_light_hit_regions() {
        assert_eq!(hit_test_inner(1828, 26, 1920, 1080, true, false), BTN_MIN);
        assert_eq!(hit_test_inner(1858, 26, 1920, 1080, true, false), BTN_MAX);
        assert_eq!(hit_test_inner(1888, 26, 1920, 1080, true, false), BTN_CLS);
        assert_eq!(hit_test_inner(400, 18, 1920, 1080, false, false), BTN_DRAG);
        assert_eq!(hit_test_inner(400, 18, 1920, 1080, true, false), BTN_NONE);
        assert_eq!(hit_test_inner(400, 18, 1920, 1080, false, true), BTN_NONE);
    }

    #[test]
    fn tv_4k_disconnect_snaps_fullscreen_to_laptop() {
        let mut st = ScaleState {
            last_mon: 1,
            last_dpi: 192,
            smtc_state: -1,
            smtc_title: String::new(),
            smtc_pos: -1.0,
            smtc_dur: -1.0,
        };
        let tv_rect = WinuxRect { x: 0, y: 0, w: 3840, h: 2160 };
        let laptop = WinuxRect { x: 0, y: 0, w: 1920, h: 1080 };
        let work = WinuxRect { x: 0, y: 0, w: 1920, h: 1032 };
        let act = compute_rescale_inner(&mut st, true, false, laptop, work, tv_rect, 3840, 2160, 2, 120, false);
        assert_eq!(act.mon_changed, 1);
        assert_eq!(act.move_resize, 1);
        assert_eq!(act.w, 1920);
        assert_eq!(act.h, 1080);
    }

    #[test]
    fn windowed_4k_clamps_to_laptop_work_area() {
        let mut st = ScaleState {
            last_mon: 1,
            last_dpi: 192,
            smtc_state: -1,
            smtc_title: String::new(),
            smtc_pos: -1.0,
            smtc_dur: -1.0,
        };
        let laptop = WinuxRect { x: 0, y: 0, w: 1920, h: 1080 };
        let work = WinuxRect { x: 0, y: 0, w: 1920, h: 1032 };
        let cur = WinuxRect { x: 100, y: 100, w: 2560, h: 1440 };
        let act = compute_rescale_inner(&mut st, false, false, laptop, work, cur, 2560, 1440, 2, 120, false);
        assert_eq!(act.move_resize, 1);
        assert!(act.w <= work.w);
        assert!(act.h <= work.h);
    }

    #[test]
    fn restore_rect_fits_1080p_and_720p() {
        let r = restore_rect_inner(WinuxRect { x: 0, y: 0, w: 1920, h: 1032 });
        assert_eq!(r.w, 1280);
        assert_eq!(r.h, 720);
        let r2 = restore_rect_inner(WinuxRect { x: 0, y: 0, w: 1280, h: 680 });
        assert!(r2.w <= 1280 && r2.h <= 640);
    }

    #[test]
    fn text_scale_clamps_min_one() {
        assert_eq!(text_scale_inner(1280, 1920.0), 1.0);
        assert_eq!(text_scale_inner(3840, 1920.0), 2.0);
    }
}
