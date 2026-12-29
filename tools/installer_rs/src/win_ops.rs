use std::ffi::{c_void, OsStr};
use std::fs;
use std::os::windows::ffi::OsStrExt;
use std::os::windows::process::CommandExt;
use std::path::{Path, PathBuf};
use std::process::Command;

const HKEY_CURRENT_USER: isize = 0x80000001u32 as isize;
const KEY_WRITE: u32 = 0x20006;
const REG_SZ: u32 = 1;
const REG_DWORD: u32 = 4;
const COINIT_APARTMENTTHREADED: u32 = 0x2;
const CLSCTX_INPROC_SERVER: u32 = 1;
const CSIDL_PROGRAMS: i32 = 0x0002;
const CSIDL_DESKTOPDIRECTORY: i32 = 0x0010;
const CSIDL_LOCAL_APPDATA: i32 = 0x001c;
const SW_SHOWNORMAL: i32 = 1;
const CREATE_NO_WINDOW: u32 = 0x08000000;

const DWMWA_USE_IMMERSIVE_DARK_MODE: u32 = 20;
const DWMWA_WINDOW_CORNER_PREFERENCE: u32 = 33;
const DWMWA_BORDER_COLOR: u32 = 34;
const DWMWA_SYSTEMBACKDROP_TYPE: u32 = 38;
const DWMWCP_ROUND: i32 = 2;
const DWMSBT_MAINWINDOW: i32 = 2; // Mica
const DWMSBT_TRANSIENTWINDOW: i32 = 3; // Acrylic

#[repr(C)]
struct Guid {
    data1: u32,
    data2: u16,
    data3: u16,
    data4: [u8; 8],
}

#[repr(C)]
struct Margins {
    cx_left: i32,
    cx_right: i32,
    cy_top: i32,
    cy_bottom: i32,
}

const CLSID_SHELL_LINK: Guid = Guid {
    data1: 0x00021401,
    data2: 0x0000,
    data3: 0x0000,
    data4: [0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46],
};
const IID_ISHELL_LINK_W: Guid = Guid {
    data1: 0x000214F9,
    data2: 0x0000,
    data3: 0x0000,
    data4: [0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46],
};
const IID_IPERSIST_FILE: Guid = Guid {
    data1: 0x0000010B,
    data2: 0x0000,
    data3: 0x0000,
    data4: [0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46],
};

#[repr(C)]
struct IShellLinkWVtbl {
    query_interface: unsafe extern "system" fn(*mut c_void, *const Guid, *mut *mut c_void) -> i32,
    add_ref: unsafe extern "system" fn(*mut c_void) -> u32,
    release: unsafe extern "system" fn(*mut c_void) -> u32,
    _pad1: [*const c_void; 4], // GetPath, GetIDList, SetIDList, GetDescription
    set_description: unsafe extern "system" fn(*mut c_void, *const u16) -> i32,
    _pad2: [*const c_void; 1], // GetWorkingDirectory
    set_working_directory: unsafe extern "system" fn(*mut c_void, *const u16) -> i32,
    _pad3: [*const c_void; 1], // GetArguments
    set_arguments: unsafe extern "system" fn(*mut c_void, *const u16) -> i32,
    _pad4: [*const c_void; 8], // Hotkey, ShowCmd, IconLocation, SetIconLocation, SetRelativePath, Resolve
    set_path: unsafe extern "system" fn(*mut c_void, *const u16) -> i32,
}

#[repr(C)]
struct IPersistFileVtbl {
    query_interface: unsafe extern "system" fn(*mut c_void, *const Guid, *mut *mut c_void) -> i32,
    add_ref: unsafe extern "system" fn(*mut c_void) -> u32,
    release: unsafe extern "system" fn(*mut c_void) -> u32,
    _pad1: [*const c_void; 2], // GetClassID, IsDirty
    _pad2: [*const c_void; 1], // Load
    save: unsafe extern "system" fn(*mut c_void, *const u16, i32) -> i32,
}

#[repr(C)]
struct ComObj<T> {
    vtbl: *const T,
}

extern "system" {
    fn CoInitializeEx(pv_reserved: *mut c_void, dw_co_init: u32) -> i32;
    fn CoUninitialize();
    fn CoCreateInstance(
        rclsid: *const Guid,
        p_unk_outer: *mut c_void,
        dw_cls_context: u32,
        riid: *const Guid,
        ppv: *mut *mut c_void,
    ) -> i32;
    fn SHGetFolderPathW(
        hwnd: *mut c_void,
        csidl: i32,
        h_token: *mut c_void,
        dw_flags: u32,
        psz_path: *mut u16,
    ) -> i32;
    fn ShellExecuteW(
        hwnd: *mut c_void,
        lp_operation: *const u16,
        lp_file: *const u16,
        lp_parameters: *const u16,
        lp_directory: *const u16,
        n_show_cmd: i32,
    ) -> isize;
    fn RegCreateKeyExW(
        hkey: isize,
        lp_sub_key: *const u16,
        reserved: u32,
        lp_class: *const u16,
        dw_options: u32,
        sam_desired: u32,
        lp_security_attributes: *const c_void,
        phk_result: *mut isize,
        lpdw_disposition: *mut u32,
    ) -> i32;
    fn RegSetValueExW(
        hkey: isize,
        lp_value_name: *const u16,
        reserved: u32,
        dw_type: u32,
        lp_data: *const u8,
        cb_data: u32,
    ) -> i32;
    fn RegDeleteKeyW(hkey: isize, lp_sub_key: *const u16) -> i32;
    fn RegCloseKey(hkey: isize) -> i32;
    fn GetModuleHandleA(lp_module_name: *const i8) -> *mut c_void;
    fn GetProcAddress(h_module: *mut c_void, lp_proc_name: *const i8) -> *const c_void;
    fn DwmSetWindowAttribute(
        hwnd: *mut c_void,
        dw_attribute: u32,
        pv_attribute: *const c_void,
        cb_attribute: u32,
    ) -> i32;
    fn DwmExtendFrameIntoClientArea(hwnd: *mut c_void, p_mar_inset: *const Margins) -> i32;
}

fn to_wide(s: &str) -> Vec<u16> {
    OsStr::new(s).encode_wide().chain(Some(0)).collect()
}

fn folder_path(csidl: i32) -> Option<PathBuf> {
    let mut buf = [0u16; 260];
    let hr = unsafe { SHGetFolderPathW(std::ptr::null_mut(), csidl, std::ptr::null_mut(), 0, buf.as_mut_ptr()) };
    if hr != 0 {
        return None;
    }
    let len = buf.iter().position(|&c| c == 0).unwrap_or(buf.len());
    Some(PathBuf::from(String::from_utf16_lossy(&buf[..len])))
}

pub fn default_install_dir() -> PathBuf {
    if let Some(local) = folder_path(CSIDL_LOCAL_APPDATA) {
        return local.join("Programs").join("Stremio Origin");
    }
    if let Ok(local) = std::env::var("LOCALAPPDATA") {
        if !local.is_empty() {
            return PathBuf::from(local).join("Programs").join("Stremio Origin");
        }
    }
    PathBuf::from(r"C:\Stremio Origin")
}

pub fn enable_dpi_aware() {
    unsafe {
        let u32_name = b"user32.dll\0";
        let h = GetModuleHandleA(u32_name.as_ptr() as *const i8);
        if !h.is_null() {
            let sym = b"SetProcessDpiAwarenessContext\0";
            let p = GetProcAddress(h, sym.as_ptr() as *const i8);
            if !p.is_null() {
                let f: unsafe extern "system" fn(isize) -> i32 = std::mem::transmute(p);
                let _ = f(-4); // DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2
                return;
            }
            let sym2 = b"SetProcessDPIAware\0";
            let p2 = GetProcAddress(h, sym2.as_ptr() as *const i8);
            if !p2.is_null() {
                let f2: unsafe extern "system" fn() -> i32 = std::mem::transmute(p2);
                let _ = f2();
            }
        }
    }
}

pub fn apply_liquid_glass(hwnd: isize) {
    let h = hwnd as *mut c_void;
    if h.is_null() {
        return;
    }
    unsafe {
        let dark: i32 = 1;
        let _ = DwmSetWindowAttribute(
            h,
            DWMWA_USE_IMMERSIVE_DARK_MODE,
            &dark as *const _ as *const c_void,
            std::mem::size_of::<i32>() as u32,
        );

        let round: i32 = DWMWCP_ROUND;
        let _ = DwmSetWindowAttribute(
            h,
            DWMWA_WINDOW_CORNER_PREFERENCE,
            &round as *const _ as *const c_void,
            std::mem::size_of::<i32>() as u32,
        );

        // Subtle violet-tinted glass rim (COLORREF: 0x00BBGGRR)
        let border_col: u32 = 0x00583248;
        let _ = DwmSetWindowAttribute(
            h,
            DWMWA_BORDER_COLOR,
            &border_col as *const _ as *const c_void,
            std::mem::size_of::<u32>() as u32,
        );

        // Extend glass across entire frameless window
        let margins = Margins {
            cx_left: -1,
            cx_right: -1,
            cy_top: -1,
            cy_bottom: -1,
        };
        let _ = DwmExtendFrameIntoClientArea(h, &margins);

        // Windows 11 22H2+ Acrylic transient blur (fallback to Mica)
        let acrylic: i32 = DWMSBT_TRANSIENTWINDOW;
        if DwmSetWindowAttribute(
            h,
            DWMWA_SYSTEMBACKDROP_TYPE,
            &acrylic as *const _ as *const c_void,
            std::mem::size_of::<i32>() as u32,
        ) != 0
        {
            let mica: i32 = DWMSBT_MAINWINDOW;
            let _ = DwmSetWindowAttribute(
                h,
                DWMWA_SYSTEMBACKDROP_TYPE,
                &mica as *const _ as *const c_void,
                std::mem::size_of::<i32>() as u32,
            );
        }
    }
}

fn create_shortcut(lnk: &Path, target: &Path, args: Option<&str>, work_dir: &Path, desc: &str) -> bool {
    if let Some(parent) = lnk.parent() {
        let _ = fs::create_dir_all(parent);
    }
    unsafe {
        let mut sl_ptr: *mut c_void = std::ptr::null_mut();
        let hr = CoCreateInstance(
            &CLSID_SHELL_LINK,
            std::ptr::null_mut(),
            CLSCTX_INPROC_SERVER,
            &IID_ISHELL_LINK_W,
            &mut sl_ptr,
        );
        if hr < 0 || sl_ptr.is_null() {
            return false;
        }
        let sl = sl_ptr as *mut ComObj<IShellLinkWVtbl>;
        let vt = &*(*sl).vtbl;

        let target_w = to_wide(&target.to_string_lossy());
        let wd_w = to_wide(&work_dir.to_string_lossy());
        let desc_w = to_wide(desc);
        let _ = (vt.set_path)(sl_ptr, target_w.as_ptr());
        let _ = (vt.set_working_directory)(sl_ptr, wd_w.as_ptr());
        let _ = (vt.set_description)(sl_ptr, desc_w.as_ptr());
        if let Some(a) = args {
            let args_w = to_wide(a);
            let _ = (vt.set_arguments)(sl_ptr, args_w.as_ptr());
        }

        let mut pf_ptr: *mut c_void = std::ptr::null_mut();
        let ok = if (vt.query_interface)(sl_ptr, &IID_IPERSIST_FILE, &mut pf_ptr) >= 0 && !pf_ptr.is_null() {
            let pf = pf_ptr as *mut ComObj<IPersistFileVtbl>;
            let pvt = &*(*pf).vtbl;
            let lnk_w = to_wide(&lnk.to_string_lossy());
            let saved = (pvt.save)(pf_ptr, lnk_w.as_ptr(), 1) >= 0;
            let _ = (pvt.release)(pf_ptr);
            saved
        } else {
            false
        };
        let _ = (vt.release)(sl_ptr);
        ok
    }
}

pub fn create_shortcuts_and_register(
    install_dir: &Path,
    uninst_exe: &Path,
    mk_start: bool,
    mk_desk: bool,
) {
    let target_exe = install_dir.join("stremioorigin.exe");
    let uargs = format!("\"{}\"", install_dir.to_string_lossy());
    let uargs_full = format!("--uninstall {uargs}");

    unsafe {
        let _ = CoInitializeEx(std::ptr::null_mut(), COINIT_APARTMENTTHREADED);
    }
    if mk_start {
        if let Some(sm) = folder_path(CSIDL_PROGRAMS) {
            let dir = sm.join("Stremio Origin");
            create_shortcut(
                &dir.join("Stremio Origin.lnk"),
                &target_exe,
                None,
                install_dir,
                "Stremio Origin",
            );
            create_shortcut(
                &dir.join("Uninstall Stremio Origin.lnk"),
                uninst_exe,
                Some(&uargs_full),
                install_dir,
                "Uninstall Stremio Origin",
            );
        }
    }
    if mk_desk {
        if let Some(desk) = folder_path(CSIDL_DESKTOPDIRECTORY) {
            create_shortcut(
                &desk.join("Stremio Origin.lnk"),
                &target_exe,
                None,
                install_dir,
                "Stremio Origin",
            );
        }
    }
    unsafe {
        CoUninitialize();
    }

    register_uninstall(install_dir, uninst_exe);
}

fn reg_set_sz(hk: isize, name: &str, val: &str) {
    let nw = to_wide(name);
    let vw = to_wide(val);
    unsafe {
        RegSetValueExW(
            hk,
            nw.as_ptr(),
            0,
            REG_SZ,
            vw.as_ptr() as *const u8,
            (vw.len() * 2) as u32,
        );
    }
}

fn reg_set_dword(hk: isize, name: &str, val: u32) {
    let nw = to_wide(name);
    unsafe {
        RegSetValueExW(
            hk,
            nw.as_ptr(),
            0,
            REG_DWORD,
            &val as *const u32 as *const u8,
            4,
        );
    }
}

fn register_uninstall(install_dir: &Path, uninst_exe: &Path) {
    let sub = to_wide(r"Software\Microsoft\Windows\CurrentVersion\Uninstall\StremioOriginWin11");
    let mut hk: isize = 0;
    let res = unsafe {
        RegCreateKeyExW(
            HKEY_CURRENT_USER,
            sub.as_ptr(),
            0,
            std::ptr::null(),
            0,
            KEY_WRITE,
            std::ptr::null(),
            &mut hk,
            std::ptr::null_mut(),
        )
    };
    if res != 0 || hk == 0 {
        return;
    }
    let dir_s = install_dir.to_string_lossy();
    let un_s = uninst_exe.to_string_lossy();
    reg_set_sz(hk, "DisplayName", "Stremio Origin (Windows 11 Port)");
    reg_set_sz(hk, "Publisher", "Stremio Origin Win11 Community");
    reg_set_sz(hk, "DisplayVersion", env!("CARGO_PKG_VERSION"));
    reg_set_sz(hk, "InstallLocation", &dir_s);
    reg_set_sz(hk, "DisplayIcon", &format!("{dir_s}\\stremioorigin.exe"));
    reg_set_sz(hk, "UninstallString", &format!("\"{un_s}\" --uninstall \"{dir_s}\""));
    reg_set_dword(hk, "NoModify", 1);
    reg_set_dword(hk, "NoRepair", 1);
    unsafe {
        RegCloseKey(hk);
    }
}

pub fn launch_app(install_dir: &Path) {
    let exe = install_dir.join("stremioorigin.exe");
    let op = to_wide("open");
    let f = to_wide(&exe.to_string_lossy());
    let wd = to_wide(&install_dir.to_string_lossy());
    unsafe {
        ShellExecuteW(
            std::ptr::null_mut(),
            op.as_ptr(),
            f.as_ptr(),
            std::ptr::null(),
            wd.as_ptr(),
            SW_SHOWNORMAL,
        );
    }
}

pub fn run_uninstall(install_dir: &Path) {
    if let Some(sm) = folder_path(CSIDL_PROGRAMS) {
        let dir = sm.join("Stremio Origin");
        let _ = fs::remove_file(dir.join("Stremio Origin.lnk"));
        let _ = fs::remove_file(dir.join("Uninstall Stremio Origin.lnk"));
        let _ = fs::remove_dir(&dir);
    }
    if let Some(desk) = folder_path(CSIDL_DESKTOPDIRECTORY) {
        let _ = fs::remove_file(desk.join("Stremio Origin.lnk"));
    }
    let sub = to_wide(r"Software\Microsoft\Windows\CurrentVersion\Uninstall\StremioOriginWin11");
    unsafe {
        RegDeleteKeyW(HKEY_CURRENT_USER, sub.as_ptr());
    }

    // Detached cleanup removes the directory right after this exe exits
    let dir_s = install_dir.to_string_lossy().replace('"', "");
    let script = format!("ping 127.0.0.1 -n 2 >nul & rmdir /s /q \"{dir_s}\"");
    let _ = Command::new("cmd.exe")
        .arg("/c")
        .arg(script)
        .creation_flags(CREATE_NO_WINDOW)
        .spawn();
}
