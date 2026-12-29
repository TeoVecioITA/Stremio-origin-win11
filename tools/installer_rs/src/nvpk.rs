use std::ffi::{c_void, CString};
use std::fs::{self, File};
use std::io::{Read, Seek, SeekFrom, Write};
use std::path::{Path, PathBuf};

const MAGIC: &[u8; 4] = b"NVPK";
const COMPRESS_ALGORITHM_LZMS: u32 = 5;

type Handle = *mut c_void;
type FnCreateDecompressor = unsafe extern "system" fn(u32, *const c_void, *mut Handle) -> i32;
type FnDecompress =
    unsafe extern "system" fn(Handle, *const u8, usize, *mut u8, usize, *mut usize) -> i32;
type FnCloseDecompressor = unsafe extern "system" fn(Handle) -> i32;

extern "system" {
    fn LoadLibraryA(lp_lib_file_name: *const i8) -> Handle;
    fn GetProcAddress(h_module: Handle, lp_proc_name: *const i8) -> *const c_void;
    fn FreeLibrary(h_module: Handle) -> i32;
}

struct Cabinet {
    module: Handle,
    decomp: Handle,
    fn_decompress: FnDecompress,
    fn_close: FnCloseDecompressor,
}

impl Cabinet {
    fn open() -> Result<Self, String> {
        unsafe {
            let lib_name = CString::new("Cabinet.dll").unwrap();
            let module = LoadLibraryA(lib_name.as_ptr());
            if module.is_null() {
                return Err("Failed to load Cabinet.dll".to_string());
            }
            let p_create = GetProcAddress(module, CString::new("CreateDecompressor").unwrap().as_ptr());
            let p_decomp = GetProcAddress(module, CString::new("Decompress").unwrap().as_ptr());
            let p_close = GetProcAddress(module, CString::new("CloseDecompressor").unwrap().as_ptr());
            if p_create.is_null() || p_decomp.is_null() || p_close.is_null() {
                FreeLibrary(module);
                return Err("Cabinet.dll is missing LZMS exports".to_string());
            }
            let fn_create: FnCreateDecompressor = std::mem::transmute(p_create);
            let fn_decompress: FnDecompress = std::mem::transmute(p_decomp);
            let fn_close: FnCloseDecompressor = std::mem::transmute(p_close);

            let mut decomp: Handle = std::ptr::null_mut();
            if fn_create(COMPRESS_ALGORITHM_LZMS, std::ptr::null(), &mut decomp) == 0 {
                FreeLibrary(module);
                return Err("CreateDecompressor(LZMS) failed".to_string());
            }
            Ok(Self {
                module,
                decomp,
                fn_decompress,
                fn_close,
            })
        }
    }

    fn decompress(&self, compressed: &[u8], raw_len: usize) -> Result<Vec<u8>, String> {
        if raw_len == 0 {
            return Ok(Vec::new());
        }
        let mut out = vec![0u8; raw_len];
        let mut actual_len: usize = 0;
        let ok = unsafe {
            (self.fn_decompress)(
                self.decomp,
                compressed.as_ptr(),
                compressed.len(),
                out.as_mut_ptr(),
                raw_len,
                &mut actual_len,
            )
        };
        if ok == 0 || actual_len != raw_len {
            return Err(format!(
                "LZMS decompress failed (expected {raw_len} bytes, got {actual_len})"
            ));
        }
        Ok(out)
    }
}

impl Drop for Cabinet {
    fn drop(&mut self) {
        unsafe {
            if !self.decomp.is_null() {
                (self.fn_close)(self.decomp);
            }
            if !self.module.is_null() {
                FreeLibrary(self.module);
            }
        }
    }
}

fn read_u16(f: &mut File) -> Result<u16, String> {
    let mut b = [0u8; 2];
    f.read_exact(&mut b).map_err(|e| format!("Read error: {e}"))?;
    Ok(u16::from_le_bytes(b))
}

fn read_u32(f: &mut File) -> Result<u32, String> {
    let mut b = [0u8; 4];
    f.read_exact(&mut b).map_err(|e| format!("Read error: {e}"))?;
    Ok(u32::from_le_bytes(b))
}

fn read_u64(f: &mut File) -> Result<u64, String> {
    let mut b = [0u8; 8];
    f.read_exact(&mut b).map_err(|e| format!("Read error: {e}"))?;
    Ok(u64::from_le_bytes(b))
}

pub fn peek_file_count() -> Option<u32> {
    let exe = std::env::current_exe().ok()?;
    let mut f = File::open(exe).ok()?;
    f.seek(SeekFrom::End(-16)).ok()?;
    let mut buf = [0u8; 16];
    f.read_exact(&mut buf).ok()?;
    if &buf[12..16] != MAGIC {
        return None;
    }
    Some(u32::from_le_bytes([buf[8], buf[9], buf[10], buf[11]]))
}

pub fn extract_payload<F>(install_dir: &Path, mut on_progress: F) -> Result<(PathBuf, u32), String>
where
    F: FnMut(u32, u32, u32, &str),
{
    let self_exe = std::env::current_exe().map_err(|e| format!("Cannot find installer path: {e}"))?;
    let mut f = File::open(&self_exe).map_err(|e| format!("Cannot open installer: {e}"))?;

    f.seek(SeekFrom::End(-16))
        .map_err(|_| "Installer package is missing or truncated".to_string())?;
    let payload_offset = read_u64(&mut f)?;
    let file_count = read_u32(&mut f)?;
    let mut magic = [0u8; 4];
    f.read_exact(&mut magic)
        .map_err(|e| format!("Cannot read footer magic: {e}"))?;
    if &magic != MAGIC {
        return Err("No embedded NVPK payload found in this executable.".to_string());
    }

    f.seek(SeekFrom::Start(payload_offset))
        .map_err(|e| format!("Failed seeking to payload: {e}"))?;

    let cab = Cabinet::open()?;
    fs::create_dir_all(install_dir)
        .map_err(|e| format!("Cannot create install folder {}: {e}", install_dir.display()))?;

    for i in 0..file_count {
        let plen = read_u16(&mut f)? as usize;
        if plen == 0 || plen > 1024 {
            return Err(format!("Invalid entry path length ({plen}) at index {i}"));
        }
        let mut rel_buf = vec![0u8; plen];
        f.read_exact(&mut rel_buf)
            .map_err(|e| format!("Failed reading path for entry {i}: {e}"))?;
        let rel = String::from_utf8(rel_buf)
            .map_err(|_| format!("Invalid UTF-8 path at entry {i}"))?;

        let raw_sz = read_u32(&mut f)? as usize;
        let comp_sz = read_u32(&mut f)? as usize;

        let mut comp_buf = vec![0u8; comp_sz];
        if comp_sz > 0 {
            f.read_exact(&mut comp_buf)
                .map_err(|e| format!("Failed reading data for {rel}: {e}"))?;
        }

        let out_path = install_dir.join(rel.replace('/', "\\"));
        if let Some(parent) = out_path.parent() {
            fs::create_dir_all(parent)
                .map_err(|e| format!("Cannot create folder {}: {e}", parent.display()))?;
        }

        let raw = cab
            .decompress(&comp_buf, raw_sz)
            .map_err(|e| format!("{rel}: {e}"))?;
        let mut out_file = File::create(&out_path)
            .map_err(|e| format!("Cannot write {}: {e}", out_path.display()))?;
        if !raw.is_empty() {
            out_file
                .write_all(&raw)
                .map_err(|e| format!("Write error for {}: {e}", out_path.display()))?;
        }

        if (i & 7) == 0 || i + 1 == file_count {
            let pct = (((i as u64 + 1) * 100) / file_count.max(1) as u64) as u32;
            let short = rel.rsplit('/').next().unwrap_or(&rel);
            on_progress(pct, i + 1, file_count, short);
        }
    }

    // Copy installer itself as uninstall.exe
    let uninst_exe = install_dir.join("uninstall.exe");
    let _ = fs::copy(&self_exe, &uninst_exe);

    Ok((uninst_exe, file_count))
}
