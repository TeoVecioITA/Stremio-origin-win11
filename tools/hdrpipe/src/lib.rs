//! C ABI DLL entrypoint for `libhdrpipe.dll`.
//! Exposes `hdrpipe_get()` matching Stremio Origin's `libprismdl.dll` / `libsbengine.dll` pattern.

mod display;
mod fsm;
mod metadata;

use display::DisplayInfo;
use fsm::{Input, Plan, StateMachine};
use std::ffi::{c_char, c_void, CStr};

const API_VERSION: i32 = 1;
static VERSION_CSTR: &[u8] = b"0.1.0-rs\0";

#[repr(C)]
pub struct HdrpipeApi {
    api: extern "C" fn() -> i32,
    version: extern "C" fn() -> *const c_char,
    query_display: extern "C" fn(hwnd: *mut c_void, out: *mut DisplayInfo) -> i32,
    create: extern "C" fn() -> *mut c_void,
    destroy: extern "C" fn(ctx: *mut c_void),
    reset: extern "C" fn(ctx: *mut c_void),
    evaluate: extern "C" fn(
        ctx: *mut c_void,
        disp: *const DisplayInfo,
        inp: *const Input,
        out: *mut Plan,
    ) -> i32,
    notify_dv_error: extern "C" fn(ctx: *mut c_void, log_line: *const c_char),
}

extern "C" fn api_ver() -> i32 {
    API_VERSION
}

extern "C" fn api_version() -> *const c_char {
    VERSION_CSTR.as_ptr() as *const c_char
}

extern "C" fn api_query_display(hwnd: *mut c_void, out: *mut DisplayInfo) -> i32 {
    if out.is_null() {
        return -1;
    }
    let info = display::query_display(hwnd);
    unsafe {
        *out = info;
    }
    0
}

extern "C" fn api_create() -> *mut c_void {
    Box::into_raw(Box::new(StateMachine::new())) as *mut c_void
}

extern "C" fn api_destroy(ctx: *mut c_void) {
    if !ctx.is_null() {
        unsafe {
            drop(Box::from_raw(ctx as *mut StateMachine));
        }
    }
}

extern "C" fn api_reset(ctx: *mut c_void) {
    if !ctx.is_null() {
        unsafe {
            (*(ctx as *mut StateMachine)).reset();
        }
    }
}

extern "C" fn api_evaluate(
    ctx: *mut c_void,
    disp: *const DisplayInfo,
    inp: *const Input,
    out: *mut Plan,
) -> i32 {
    if ctx.is_null() || disp.is_null() || inp.is_null() || out.is_null() {
        return -1;
    }
    unsafe {
        let sm = &mut *(ctx as *mut StateMachine);
        let plan = sm.evaluate(&*disp, &*inp);
        *out = plan;
    }
    0
}

extern "C" fn api_notify_dv_error(ctx: *mut c_void, log_line: *const c_char) {
    if ctx.is_null() || log_line.is_null() {
        return;
    }
    unsafe {
        if let Ok(s) = CStr::from_ptr(log_line).to_str() {
            if metadata::is_dv_init_error(s) {
                (*(ctx as *mut StateMachine)).latch_dv_error();
            }
        }
    }
}

static API_TABLE: HdrpipeApi = HdrpipeApi {
    api: api_ver,
    version: api_version,
    query_display: api_query_display,
    create: api_create,
    destroy: api_destroy,
    reset: api_reset,
    evaluate: api_evaluate,
    notify_dv_error: api_notify_dv_error,
};

#[no_mangle]
pub extern "C" fn hdrpipe_get() -> *const HdrpipeApi {
    &API_TABLE
}
