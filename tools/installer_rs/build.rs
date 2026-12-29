use std::env;
use std::path::PathBuf;
use std::process::Command;

fn main() {
    let manifest_dir = PathBuf::from(env::var("CARGO_MANIFEST_DIR").unwrap());
    let repo_root = manifest_dir.join("../..");
    let rc_path = repo_root.join("win32/app.rc");
    let ico_path = repo_root.join("win32/stremio.ico");
    let changelog_path = repo_root.join("CHANGELOG.md");
    let out_dir = PathBuf::from(env::var("OUT_DIR").unwrap());

    println!("cargo:rerun-if-changed={}", rc_path.display());
    println!("cargo:rerun-if-changed={}", ico_path.display());
    println!("cargo:rerun-if-changed={}", changelog_path.display());

    // Prefer windres from MSYS2 UCRT64 or PATH to embed stremio.ico
    let res_obj = out_dir.join("app_res.o");
    let windres_candidates = [
        r"C:\msys64\ucrt64\bin\windres.exe".to_string(),
        "windres.exe".to_string(),
    ];
    for wr in &windres_candidates {
        if let Ok(status) = Command::new(wr)
            .arg(&rc_path)
            .arg("-O")
            .arg("coff")
            .arg("-o")
            .arg(&res_obj)
            .status()
        {
            if status.success() && res_obj.exists() {
                println!("cargo:rustc-link-arg-bins={}", res_obj.display());
                break;
            }
        }
    }

    // Link static libgcc/libstdc++ on windows-gnu so installer.exe has zero MSYS2 DLL deps
    let target = env::var("TARGET").unwrap_or_default();
    if target.contains("windows-gnu") {
        println!("cargo:rustc-link-arg-bins=-static-libgcc");
        println!("cargo:rustc-link-arg-bins=-static-libstdc++");
    }

    // Required Win32 system libraries (all built into Windows 10/11)
    for lib in [
        "dwmapi", "shell32", "ole32", "advapi32", "uuid", "user32", "gdi32", "opengl32",
    ] {
        println!("cargo:rustc-link-lib={lib}");
    }
}
