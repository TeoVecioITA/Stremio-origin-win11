#![windows_subsystem = "windows"]

mod glass_ui;
mod nvpk;
mod win_ops;

use eframe::egui;
use std::path::PathBuf;

fn load_window_icon() -> Option<egui::IconData> {
    let png = include_bytes!("../../../assets/icon.png");
    let img = image::load_from_memory(png).ok()?.to_rgba8();
    let (width, height) = (img.width(), img.height());
    Some(egui::IconData {
        rgba: img.into_raw(),
        width,
        height,
    })
}

fn main() -> eframe::Result<()> {
    win_ops::enable_dpi_aware();
    let args: Vec<String> = std::env::args().collect();
    let mut silent = false;
    let mut install_dir = win_ops::default_install_dir();
    let mut uninstall_dir: Option<PathBuf> = None;

    let mut i = 1;
    while i < args.len() {
        let a = &args[i];
        if a == "--silent" {
            silent = true;
        } else if let Some(d) = a.strip_prefix("--dir=") {
            install_dir = PathBuf::from(d);
        } else if a == "--uninstall" && i + 1 < args.len() {
            uninstall_dir = Some(PathBuf::from(&args[i + 1]));
            i += 1;
        }
        i += 1;
    }

    if silent {
        let ok = nvpk::extract_payload(&install_dir, |_, _, _, _| {}).is_ok();
        std::process::exit(if ok { 0 } else { 1 });
    }

    // 4:3 wide modern Liquid-Glass layout
    let size = if uninstall_dir.is_some() {
        [560.0, 360.0]
    } else {
        [840.0, 658.0]
    };

    let mut viewport = egui::ViewportBuilder::default()
        .with_title("Stremio Origin Setup")
        .with_inner_size(size)
        .with_decorations(false)
        .with_transparent(true)
        .with_resizable(false)
        .with_maximize_button(false);
    if let Some(icon) = load_window_icon() {
        viewport = viewport.with_icon(icon);
    }

    let opts = eframe::NativeOptions {
        viewport,
        centered: true,
        renderer: eframe::Renderer::Glow,
        ..Default::default()
    };

    eframe::run_native(
        "Stremio Origin Setup",
        opts,
        Box::new(move |cc| Ok(Box::new(glass_ui::InstallerApp::new(cc, uninstall_dir, install_dir)))),
    )
}
