use crate::nvpk;
use crate::win_ops;
use eframe::egui::{
    self, Align, Align2, Color32, ColorImage, CornerRadius, FontData, FontDefinitions, FontFamily,
    FontId, Layout, Margin, Painter, Pos2, Rect, RichText, Sense, Stroke, StrokeKind,
    TextureHandle, TextureOptions, Ui, Vec2, ViewportCommand,
};
use raw_window_handle::{HasWindowHandle, RawWindowHandle};
use std::path::PathBuf;
use std::sync::mpsc::{self, Receiver};
use std::thread;
use std::time::Instant;

const ICON_PNG: &[u8] = include_bytes!("../../../assets/icon.png");
const INTER_TTF: &[u8] = include_bytes!("../../../assets/fonts/InterVariable.ttf");
const CHANGELOG_MD: &str = include_str!("../../../CHANGELOG.md");

const ACCENT_1: Color32 = Color32::from_rgb(0x8b, 0x5c, 0xf6); // Electric Violet
const ACCENT_2: Color32 = Color32::from_rgb(0x63, 0x66, 0xf1); // Indigo
const ACCENT_3: Color32 = Color32::from_rgb(0x22, 0xd3, 0xee); // Cyan shimmer
const DANGER_1: Color32 = Color32::from_rgb(0xef, 0x44, 0x44);
const SUCCESS_1: Color32 = Color32::from_rgb(0x34, 0xd3, 0x99);
const TEXT_PRI: Color32 = Color32::from_rgb(0xf8, 0xf7, 0xff);
const TEXT_SEC: Color32 = Color32::from_rgb(0xd4, 0xcf, 0xe8);
const TEXT_MUTED: Color32 = Color32::from_rgb(0xa3, 0x9c, 0xbe);

enum WorkerMsg {
    Progress {
        pct: u32,
        done: u32,
        total: u32,
        file: String,
    },
    Done {
        ok: bool,
        msg: String,
    },
}

enum Mode {
    Install,
    Uninstall(PathBuf),
}

enum ClLine {
    Version(String),
    Section(String),
    Bullet(String),
    Text(String),
    Spacer,
}

fn parse_changelog(md: &str) -> Vec<ClLine> {
    let mut out = Vec::new();
    for raw in md.replace("\r\n", "\n").lines() {
        let clean = raw.replace("**", "").replace('`', "");
        let t = clean.trim();
        if t.is_empty() {
            out.push(ClLine::Spacer);
        } else if t.starts_with("# ") {
            continue;
        } else if let Some(rest) = t.strip_prefix("## ") {
            out.push(ClLine::Version(rest.to_string()));
        } else if let Some(rest) = t.strip_prefix("### ") {
            out.push(ClLine::Section(rest.to_string()));
        } else if let Some(rest) = t.strip_prefix("- ") {
            out.push(ClLine::Bullet(rest.to_string()));
        } else if let Some(rest) = t.strip_prefix("* ") {
            out.push(ClLine::Bullet(rest.to_string()));
        } else {
            out.push(ClLine::Text(t.to_string()));
        }
    }
    out
}

pub struct InstallerApp {
    mode: Mode,
    install_dir: String,
    mk_start: bool,
    mk_desk: bool,
    launch_after: bool,
    installing: bool,
    installed: bool,
    uninstalled: bool,
    failed: bool,
    progress: f32,
    progress_target: f32,
    status: String,
    file_count: u32,
    rx: Option<Receiver<WorkerMsg>>,
    icon_tex: Option<TextureHandle>,
    icon_sm_tex: Option<TextureHandle>,
    glow_tex: Option<TextureHandle>,
    changelog: Vec<ClLine>,
    start_time: Instant,
    glass_applied: bool,
}

impl InstallerApp {
    pub fn new(
        cc: &eframe::CreationContext<'_>,
        uninstall_dir: Option<PathBuf>,
        initial_dir: PathBuf,
    ) -> Self {
        Self::setup_fonts(&cc.egui_ctx);

        let mut style = (*cc.egui_ctx.style()).clone();
        let mut visuals = egui::Visuals::dark();
        visuals.panel_fill = Color32::TRANSPARENT;
        visuals.window_fill = Color32::TRANSPARENT;
        visuals.extreme_bg_color = Color32::from_rgba_unmultiplied(10, 8, 18, 235);
        visuals.faint_bg_color = Color32::from_rgba_unmultiplied(255, 255, 255, 10);
        visuals.override_text_color = Some(TEXT_PRI);
        visuals.selection.bg_fill = Color32::from_rgba_unmultiplied(139, 92, 246, 130);
        visuals.selection.stroke = Stroke::new(1.0_f32, ACCENT_1);
        visuals.widgets.inactive.bg_fill = Color32::from_rgba_unmultiplied(14, 12, 26, 225);
        visuals.widgets.inactive.weak_bg_fill = Color32::from_rgba_unmultiplied(14, 12, 26, 225);
        visuals.widgets.inactive.bg_stroke =
            Stroke::new(1.0_f32, Color32::from_rgba_unmultiplied(255, 255, 255, 36));
        visuals.widgets.inactive.fg_stroke = Stroke::new(1.0_f32, TEXT_PRI);
        visuals.widgets.hovered.bg_fill = Color32::from_rgba_unmultiplied(22, 18, 38, 235);
        visuals.widgets.hovered.bg_stroke =
            Stroke::new(1.0_f32, Color32::from_rgba_unmultiplied(167, 139, 250, 140));
        visuals.widgets.active.bg_fill = Color32::from_rgba_unmultiplied(26, 21, 46, 245);
        visuals.widgets.active.bg_stroke = Stroke::new(1.2_f32, ACCENT_1);
        style.visuals = visuals;
        style.spacing.scroll.bar_width = 5.0;
        style.spacing.scroll.floating = true;
        style.spacing.scroll.handle_min_length = 28.0;
        cc.egui_ctx.set_style(style);

        let icon_tex = load_icon_texture(&cc.egui_ctx, "app_icon_lg", 128);
        let icon_sm_tex = load_icon_texture(&cc.egui_ctx, "app_icon_sm", 40);
        let glow_tex = Some(create_glow_texture(&cc.egui_ctx));
        let file_count = nvpk::peek_file_count().unwrap_or(2459);
        let mode = match uninstall_dir {
            Some(d) => Mode::Uninstall(d),
            None => Mode::Install,
        };
        let status = match &mode {
            Mode::Install => format!("Ready to install  ·  {file_count} files (LZMS compressed)"),
            Mode::Uninstall(_) => {
                "Your personal settings in AppData will be preserved.".to_string()
            }
        };

        Self {
            mode,
            install_dir: initial_dir.to_string_lossy().into_owned(),
            mk_start: true,
            mk_desk: true,
            launch_after: true,
            installing: false,
            installed: false,
            uninstalled: false,
            failed: false,
            progress: 0.0,
            progress_target: 0.0,
            status,
            file_count,
            rx: None,
            icon_tex,
            icon_sm_tex,
            glow_tex,
            changelog: parse_changelog(CHANGELOG_MD),
            start_time: Instant::now(),
            glass_applied: false,
        }
    }

    fn setup_fonts(ctx: &egui::Context) {
        let mut fonts = FontDefinitions::default();
        fonts
            .font_data
            .insert("inter".to_owned(), FontData::from_static(INTER_TTF).into());
        fonts
            .families
            .entry(FontFamily::Proportional)
            .or_default()
            .insert(0, "inter".to_owned());
        fonts
            .families
            .entry(FontFamily::Monospace)
            .or_default()
            .push("inter".to_owned());
        ctx.set_fonts(fonts);
    }

    fn start_install(&mut self) {
        if self.installing || self.install_dir.trim().is_empty() {
            return;
        }
        let dir = PathBuf::from(self.install_dir.trim());
        let mk_start = self.mk_start;
        let mk_desk = self.mk_desk;
        let (tx, rx) = mpsc::channel();
        self.rx = Some(rx);
        self.installing = true;
        self.failed = false;
        self.progress = 0.0;
        self.progress_target = 0.02;
        self.status = "Preparing installation...".to_string();

        thread::spawn(move || {
            let res = nvpk::extract_payload(&dir, |pct, done, total, file| {
                let _ = tx.send(WorkerMsg::Progress {
                    pct,
                    done,
                    total,
                    file: file.to_string(),
                });
            });
            match res {
                Ok((uninst_exe, count)) => {
                    let _ = tx.send(WorkerMsg::Progress {
                        pct: 99,
                        done: count,
                        total: count,
                        file: "Creating shortcuts...".to_string(),
                    });
                    win_ops::create_shortcuts_and_register(&dir, &uninst_exe, mk_start, mk_desk);
                    let _ = tx.send(WorkerMsg::Done {
                        ok: true,
                        msg: format!("Installed {count} files successfully!"),
                    });
                }
                Err(err) => {
                    let _ = tx.send(WorkerMsg::Done { ok: false, msg: err });
                }
            }
        });
    }

    fn poll_worker(&mut self) {
        let Some(rx) = &self.rx else { return };
        let mut clear = false;
        while let Ok(msg) = rx.try_recv() {
            match msg {
                WorkerMsg::Progress {
                    pct,
                    done,
                    total,
                    file,
                } => {
                    self.progress_target = (pct as f32 / 100.0).clamp(0.0, 1.0);
                    self.file_count = total;
                    self.status = format!("Extracting {file}  ({done}/{total} · {pct}%)");
                }
                WorkerMsg::Done { ok, msg } => {
                    self.installing = false;
                    clear = true;
                    if ok {
                        self.progress_target = 1.0;
                        self.installed = true;
                        self.status = msg;
                    } else {
                        self.failed = true;
                        self.status = format!("Failed: {msg}");
                    }
                }
            }
        }
        if clear {
            self.rx = None;
        }
    }

    fn paint_liquid_background(&self, painter: &Painter, rect: Rect, t: f32) {
        let r = CornerRadius::same(16);
        // High-contrast deep obsidian frosted glass over Windows 11 Acrylic
        painter.rect_filled(rect, r, Color32::from_rgba_unmultiplied(12, 10, 20, 240));

        // Smooth Gaussian radial aurora orbs (zero banding, true Liquid Glass mesh)
        if let Some(glow) = &self.glow_tex {
            let uv = Rect::from_min_max(Pos2::ZERO, Pos2::new(1.0, 1.0));
            let orbs = [
                (
                    Pos2::new(
                        rect.left() + rect.width() * (0.14 + 0.05 * (t * 0.42).sin()),
                        rect.top() + rect.height() * (0.12 + 0.04 * (t * 0.35).cos()),
                    ),
                    680.0,
                    Color32::from_rgba_unmultiplied(139, 92, 246, 86),
                ),
                (
                    Pos2::new(
                        rect.left() + rect.width() * (0.88 + 0.04 * (t * 0.38).cos()),
                        rect.top() + rect.height() * (0.26 + 0.06 * (t * 0.44).sin()),
                    ),
                    620.0,
                    Color32::from_rgba_unmultiplied(99, 102, 241, 72),
                ),
                (
                    Pos2::new(
                        rect.left() + rect.width() * (0.56 + 0.07 * (t * 0.29).sin()),
                        rect.top() + rect.height() * (0.94 + 0.04 * (t * 0.51).cos()),
                    ),
                    660.0,
                    Color32::from_rgba_unmultiplied(34, 211, 238, 48),
                ),
            ];
            for (center, diameter, col) in orbs {
                let r_orb = Rect::from_center_size(center, Vec2::splat(diameter));
                painter.image(glow.id(), r_orb, uv, col);
            }
        }

        // Top specular liquid-glass sheen line
        let sheen = Rect::from_min_size(
            Pos2::new(rect.left() + 20.0, rect.top() + 1.0),
            Vec2::new(rect.width() - 40.0, 1.5),
        );
        painter.rect_filled(
            sheen,
            CornerRadius::same(1),
            Color32::from_rgba_unmultiplied(255, 255, 255, 42),
        );

        // Outer glass rim border
        painter.rect_stroke(
            rect.shrink(0.5),
            r,
            Stroke::new(1.0_f32, Color32::from_rgba_unmultiplied(255, 255, 255, 38)),
            StrokeKind::Inside,
        );
    }

    fn draw_glass_card(ui: &mut Ui, pad: i8, add: impl FnOnce(&mut Ui)) {
        let resp = egui::Frame::new()
            .fill(Color32::from_rgba_unmultiplied(255, 255, 255, 13))
            .stroke(Stroke::new(
                1.0_f32,
                Color32::from_rgba_unmultiplied(255, 255, 255, 28),
            ))
            .corner_radius(CornerRadius::same(14))
            .inner_margin(Margin::same(pad))
            .show(ui, |ui| {
                ui.vertical(|ui| add(ui));
            });
        let r = resp.response.rect;
        ui.painter().line_segment(
            [
                Pos2::new(r.left() + 16.0, r.top() + 1.0),
                Pos2::new(r.right() - 16.0, r.top() + 1.0),
            ],
            Stroke::new(1.0_f32, Color32::from_rgba_unmultiplied(255, 255, 255, 26)),
        );
    }

    fn draw_toggle(ui: &mut Ui, checked: &mut bool, label: &str, enabled: bool) {
        let h = 25.0;
        let sw = 40.0;
        let sh = 22.0;
        let w = ui.available_width();
        let (rect, resp) = ui.allocate_exact_size(Vec2::new(w, h), Sense::click());
        if enabled && resp.clicked() {
            *checked = !*checked;
        }
        let p = ui.painter();
        let track_rect = Rect::from_min_size(
            Pos2::new(rect.left(), rect.center().y - sh / 2.0),
            Vec2::new(sw, sh),
        );
        let anim = ui.ctx().animate_bool(resp.id, *checked);
        let off_fill = Color32::from_rgba_unmultiplied(255, 255, 255, 28);
        let on_fill = lerp_color(ACCENT_2, ACCENT_1, anim);
        let fill = lerp_color(off_fill, on_fill, anim);
        let alpha_mul = if enabled { 1.0 } else { 0.45 };
        p.rect_filled(track_rect, CornerRadius::same(11), mul_alpha(fill, alpha_mul));
        p.rect_stroke(
            track_rect,
            CornerRadius::same(11),
            Stroke::new(
                1.0_f32,
                Color32::from_rgba_unmultiplied(255, 255, 255, if *checked { 80 } else { 36 }),
            ),
            StrokeKind::Inside,
        );
        let thumb_x = track_rect.left() + 11.0 + anim * (sw - 22.0);
        p.circle_filled(
            Pos2::new(thumb_x, track_rect.center().y),
            7.5,
            mul_alpha(Color32::WHITE, alpha_mul),
        );

        let text_col = if enabled {
            if resp.hovered() {
                TEXT_PRI
            } else {
                TEXT_SEC
            }
        } else {
            TEXT_MUTED
        };
        p.text(
            Pos2::new(track_rect.right() + 12.0, rect.center().y),
            Align2::LEFT_CENTER,
            label,
            FontId::proportional(13.0),
            text_col,
        );
    }

    fn draw_pill_button(
        ui: &mut Ui,
        label: &str,
        size: Vec2,
        primary: bool,
        danger: bool,
        enabled: bool,
    ) -> bool {
        let (rect, resp) =
            ui.allocate_exact_size(size, if enabled { Sense::click() } else { Sense::hover() });
        let p = ui.painter();
        let hov = enabled && resp.hovered();
        let down = enabled && resp.is_pointer_button_down_on();
        let r = CornerRadius::same((size.y / 2.0) as u8);

        if primary || danger {
            let base = if danger { DANGER_1 } else { ACCENT_1 };
            let c2 = if danger {
                Color32::from_rgb(0xdc, 0x26, 0x26)
            } else {
                ACCENT_2
            };
            let fill = if !enabled {
                Color32::from_rgba_unmultiplied(255, 255, 255, 24)
            } else if down {
                c2
            } else if hov {
                lerp_color(base, Color32::WHITE, 0.14)
            } else {
                base
            };
            if enabled {
                p.rect_filled(
                    rect.expand(if hov { 2.5 } else { 1.0 }),
                    r,
                    mul_alpha(base, if hov { 0.34 } else { 0.20 }),
                );
            }
            p.rect_filled(rect, r, fill);
            p.rect_stroke(
                rect,
                r,
                Stroke::new(
                    1.0_f32,
                    Color32::from_rgba_unmultiplied(255, 255, 255, if enabled { 100 } else { 25 }),
                ),
                StrokeKind::Inside,
            );
            p.text(
                rect.center(),
                Align2::CENTER_CENTER,
                label,
                FontId::proportional(13.5),
                if enabled { Color32::WHITE } else { TEXT_MUTED },
            );
        } else {
            let fill = if !enabled {
                Color32::from_rgba_unmultiplied(255, 255, 255, 8)
            } else if down {
                Color32::from_rgba_unmultiplied(255, 255, 255, 40)
            } else if hov {
                Color32::from_rgba_unmultiplied(255, 255, 255, 30)
            } else {
                Color32::from_rgba_unmultiplied(255, 255, 255, 18)
            };
            p.rect_filled(rect, r, fill);
            p.rect_stroke(
                rect,
                r,
                Stroke::new(
                    1.0_f32,
                    Color32::from_rgba_unmultiplied(255, 255, 255, if hov { 68 } else { 36 }),
                ),
                StrokeKind::Inside,
            );
            p.text(
                rect.center(),
                Align2::CENTER_CENTER,
                label,
                FontId::proportional(13.0),
                if enabled { TEXT_PRI } else { TEXT_MUTED },
            );
        }

        enabled && resp.clicked()
    }

    fn draw_progress_bar(&self, ui: &mut Ui, t: f32) {
        let w = ui.available_width();
        let h = 8.0;
        let (rect, _) = ui.allocate_exact_size(Vec2::new(w, h), Sense::hover());
        let p = ui.painter();
        let r = CornerRadius::same(4);
        p.rect_filled(rect, r, Color32::from_rgba_unmultiplied(255, 255, 255, 22));
        if self.progress > 0.002 {
            let fw = (w * self.progress.clamp(0.0, 1.0)).max(8.0);
            let frect = Rect::from_min_size(rect.min, Vec2::new(fw, h));
            let base = if self.failed {
                DANGER_1
            } else if self.installed {
                SUCCESS_1
            } else {
                lerp_color(ACCENT_1, ACCENT_3, (self.progress * 0.7).clamp(0.0, 1.0))
            };
            p.rect_filled(frect, r, base);
            if self.installing {
                let sx = frect.left() + ((t * 1.35) % 1.0) * frect.width();
                let srect =
                    Rect::from_center_size(Pos2::new(sx, frect.center().y), Vec2::new(48.0, h))
                        .intersect(frect);
                p.rect_filled(srect, r, Color32::from_rgba_unmultiplied(255, 255, 255, 100));
            }
        }
    }

    fn draw_chip(ui: &mut Ui, text: &str) {
        egui::Frame::new()
            .fill(Color32::from_rgba_unmultiplied(255, 255, 255, 16))
            .stroke(Stroke::new(
                1.0_f32,
                Color32::from_rgba_unmultiplied(255, 255, 255, 30),
            ))
            .corner_radius(CornerRadius::same(12))
            .inner_margin(Margin::symmetric(11, 5))
            .show(ui, |ui| {
                ui.set_height(15.0);
                ui.label(RichText::new(text).size(11.2).color(TEXT_SEC));
            });
    }

    fn draw_titlebar(&mut self, ui: &mut Ui, ctx: &egui::Context) {
        let bar_h = 40.0;
        let (bar_rect, bar_resp) =
            ui.allocate_exact_size(Vec2::new(ui.available_width(), bar_h), Sense::click_and_drag());
        if bar_resp.drag_started() {
            ctx.send_viewport_cmd(ViewportCommand::StartDrag);
        }
        let p = ui.painter();

        let mut lx = bar_rect.left() + 18.0;
        if let Some(tex) = self.icon_sm_tex.as_ref().or(self.icon_tex.as_ref()) {
            let ir =
                Rect::from_center_size(Pos2::new(lx + 9.0, bar_rect.center().y), Vec2::splat(18.0));
            p.image(
                tex.id(),
                ir,
                Rect::from_min_max(Pos2::ZERO, Pos2::new(1.0, 1.0)),
                Color32::WHITE,
            );
            lx += 26.0;
        }
        p.text(
            Pos2::new(lx, bar_rect.center().y),
            Align2::LEFT_CENTER,
            "Stremio Origin Setup",
            FontId::proportional(12.5),
            TEXT_SEC,
        );
        let badge_rect = Rect::from_min_size(
            Pos2::new(lx + 138.0, bar_rect.center().y - 9.0),
            Vec2::new(48.0, 18.0),
        );
        p.rect_filled(
            badge_rect,
            CornerRadius::same(9),
            Color32::from_rgba_unmultiplied(139, 92, 246, 56),
        );
        p.rect_stroke(
            badge_rect,
            CornerRadius::same(9),
            Stroke::new(1.0_f32, Color32::from_rgba_unmultiplied(196, 181, 253, 90)),
            StrokeKind::Inside,
        );
        p.text(
            badge_rect.center(),
            Align2::CENTER_CENTER,
            concat!("v", env!("CARGO_PKG_VERSION")),
            FontId::proportional(10.5),
            Color32::from_rgb(0xe9, 0xd5, 0xff),
        );

        let close_rect = Rect::from_center_size(
            Pos2::new(bar_rect.right() - 22.0, bar_rect.center().y),
            Vec2::splat(18.0),
        );
        let min_rect = Rect::from_center_size(
            Pos2::new(bar_rect.right() - 48.0, bar_rect.center().y),
            Vec2::splat(18.0),
        );

        let min_resp = ui.interact(min_rect, ui.id().with("min_btn"), Sense::click());
        let close_resp = ui.interact(close_rect, ui.id().with("close_btn"), Sense::click());

        let min_col = if min_resp.hovered() {
            Color32::from_rgb(0xfb, 0xbf, 0x24)
        } else {
            Color32::from_rgba_unmultiplied(251, 191, 36, 190)
        };
        let close_col = if self.installing {
            Color32::from_rgba_unmultiplied(255, 255, 255, 45)
        } else if close_resp.hovered() {
            Color32::from_rgb(0xf8, 0x71, 0x71)
        } else {
            Color32::from_rgba_unmultiplied(248, 113, 113, 195)
        };
        p.circle_filled(
            min_rect.center(),
            if min_resp.hovered() { 6.6 } else { 5.8 },
            min_col,
        );
        p.circle_filled(
            close_rect.center(),
            if close_resp.hovered() && !self.installing {
                6.6
            } else {
                5.8
            },
            close_col,
        );

        if min_resp.clicked() {
            ctx.send_viewport_cmd(ViewportCommand::Minimized(true));
        }
        if close_resp.clicked() && !self.installing {
            ctx.send_viewport_cmd(ViewportCommand::Close);
        }
    }

    fn draw_hero(&self, ui: &mut Ui, title: &str, subtitle: &str, show_chips: bool) {
        ui.horizontal(|ui| {
            if let Some(tex) = &self.icon_tex {
                let (rect, _) = ui.allocate_exact_size(Vec2::splat(56.0), Sense::hover());
                ui.painter().circle_filled(
                    rect.center(),
                    32.0,
                    Color32::from_rgba_unmultiplied(139, 92, 246, 52),
                );
                ui.painter().image(
                    tex.id(),
                    rect,
                    Rect::from_min_max(Pos2::ZERO, Pos2::new(1.0, 1.0)),
                    Color32::WHITE,
                );
                ui.add_space(12.0);
            }
            ui.vertical(|ui| {
                ui.add_space(4.0);
                ui.label(RichText::new(title).size(24.0).strong().color(TEXT_PRI));
                ui.add_space(2.0);
                ui.label(RichText::new(subtitle).size(12.0).color(TEXT_MUTED));
            });
            if show_chips {
                ui.with_layout(Layout::right_to_left(Align::Center), |ui| {
                    Self::draw_chip(ui, &format!("{} files", self.file_count));
                    ui.add_space(6.0);
                    Self::draw_chip(ui, "Windows 11 x64");
                });
            }
        });
    }

    fn draw_install_body(&mut self, ui: &mut Ui, ctx: &egui::Context, t: f32) {
        self.draw_hero(
            ui,
            "Stremio Origin",
            "Unofficial Windows 11 Edition  ·  ANGLE GLES 3.0  ·  libmpv  ·  Prism",
            true,
        );
        ui.add_space(10.0);

        // Two-column 4:3 middle area
        let mid_h = 392.0;
        let total_w = ui.available_width();
        let gap = 14.0;
        let left_w = ((total_w - gap) * 0.50).floor();
        let right_w = total_w - gap - left_w;

        ui.horizontal(|ui| {
            ui.spacing_mut().item_spacing.x = 0.0;
            // LEFT: Release Notes & Changelog card
            ui.allocate_ui_with_layout(
                Vec2::new(left_w, mid_h),
                Layout::top_down(Align::LEFT),
                |ui| {
                    Self::draw_glass_card(ui, 14, |ui| {
                        let inner_w = left_w - 28.0;
                        ui.set_width(inner_w);
                        ui.set_height(mid_h - 28.0);
                        ui.horizontal(|ui| {
                            ui.label(
                                RichText::new("Release Notes & Changelog")
                                    .size(13.0)
                                    .strong()
                                    .color(TEXT_PRI),
                            );
                            ui.with_layout(Layout::right_to_left(Align::Center), |ui| {
                                ui.label(
                                    RichText::new("Scroll for more")
                                        .size(11.0)
                                        .color(TEXT_MUTED),
                                );
                            });
                        });
                        ui.add_space(6.0);
                        egui::ScrollArea::vertical()
                            .id_salt("changelog_scroll")
                            .max_height(mid_h - 60.0)
                            .auto_shrink([false, false])
                            .show(ui, |ui| {
                                ui.set_width(inner_w - 10.0);
                                for line in &self.changelog {
                                    match line {
                                        ClLine::Version(v) => {
                                            ui.add_space(5.0);
                                            ui.label(
                                                RichText::new(v)
                                                    .size(13.5)
                                                    .strong()
                                                    .color(Color32::from_rgb(0xc4, 0xb5, 0xfd)),
                                            );
                                        }
                                        ClLine::Section(s) => {
                                            ui.add_space(4.0);
                                            ui.label(
                                                RichText::new(s)
                                                    .size(12.0)
                                                    .strong()
                                                    .color(Color32::from_rgb(0x67, 0xe8, 0xf9)),
                                            );
                                        }
                                        ClLine::Bullet(b) => {
                                            let mut job = egui::text::LayoutJob::default();
                                            job.wrap.max_width = inner_w - 14.0;
                                            job.append(
                                                "•  ",
                                                0.0,
                                                egui::TextFormat::simple(
                                                    FontId::proportional(11.6),
                                                    ACCENT_1,
                                                ),
                                            );
                                            job.append(
                                                b,
                                                0.0,
                                                egui::TextFormat::simple(
                                                    FontId::proportional(11.6),
                                                    TEXT_SEC,
                                                ),
                                            );
                                            ui.label(job);
                                        }
                                        ClLine::Text(txt) => {
                                            ui.label(
                                                RichText::new(txt).size(11.4).color(TEXT_MUTED),
                                            );
                                        }
                                        ClLine::Spacer => {
                                            ui.add_space(3.0);
                                        }
                                    }
                                }
                            });
                    });
                },
            );

            ui.add_space(gap);

            // RIGHT: Destination + Options + Quick Notes
            ui.allocate_ui_with_layout(
                Vec2::new(right_w, mid_h),
                Layout::top_down(Align::LEFT),
                |ui| {
                    ui.vertical(|ui| {
                        // Destination folder card (high-contrast dark glass input!)
                        Self::draw_glass_card(ui, 14, |ui| {
                            ui.set_width(right_w - 28.0);
                            ui.label(
                                RichText::new("Destination folder")
                                    .size(13.0)
                                    .strong()
                                    .color(TEXT_PRI),
                            );
                            ui.add_space(8.0);
                            let en = !self.installing && !self.installed;
                            egui::Frame::new()
                                .fill(Color32::from_rgba_unmultiplied(9, 8, 17, 238))
                                .stroke(Stroke::new(
                                    1.0_f32,
                                    Color32::from_rgba_unmultiplied(167, 139, 250, 95),
                                ))
                                .corner_radius(CornerRadius::same(9))
                                .inner_margin(Margin::symmetric(10, 7))
                                .show(ui, |ui| {
                                    ui.set_width(ui.available_width());
                                    let edit = egui::TextEdit::singleline(&mut self.install_dir)
                                        .desired_width(ui.available_width())
                                        .font(FontId::proportional(12.2))
                                        .text_color(TEXT_PRI)
                                        .frame(false);
                                    ui.add_enabled(en, edit);
                                });
                            ui.add_space(8.0);
                            ui.horizontal(|ui| {
                                ui.label(
                                    RichText::new("Per-user install · No admin")
                                        .size(11.0)
                                        .color(TEXT_MUTED),
                                );
                                ui.with_layout(Layout::right_to_left(Align::Center), |ui| {
                                    if Self::draw_pill_button(
                                        ui,
                                        "Browse...",
                                        Vec2::new(92.0, 30.0),
                                        false,
                                        false,
                                        en,
                                    ) {
                                        if let Some(folder) = rfd::FileDialog::new()
                                            .set_title("Choose installation folder for Stremio Origin")
                                            .pick_folder()
                                        {
                                            self.install_dir = folder
                                                .join("Stremio Origin")
                                                .to_string_lossy()
                                                .into_owned();
                                        }
                                    }
                                });
                            });
                        });

                        ui.add_space(12.0);

                        // Options card
                        Self::draw_glass_card(ui, 14, |ui| {
                            ui.set_width(right_w - 28.0);
                            ui.label(
                                RichText::new("Options")
                                    .size(13.0)
                                    .strong()
                                    .color(TEXT_PRI),
                            );
                            ui.add_space(8.0);
                            let en = !self.installing && !self.installed;
                            Self::draw_toggle(ui, &mut self.mk_start, "Start Menu shortcut", en);
                            ui.add_space(4.0);
                            Self::draw_toggle(ui, &mut self.mk_desk, "Desktop shortcut", en);
                            ui.add_space(4.0);
                            Self::draw_toggle(
                                ui,
                                &mut self.launch_after,
                                "Launch after installation",
                                en,
                            );
                        });

                        ui.add_space(10.0);

                        // Quick notes card
                        Self::draw_glass_card(ui, 14, |ui| {
                            ui.set_width(right_w - 28.0);
                            ui.set_min_height(78.0);
                            ui.label(
                                RichText::new("Before first launch")
                                    .size(12.5)
                                    .strong()
                                    .color(Color32::from_rgb(0x67, 0xe8, 0xf9)),
                            );
                            ui.add_space(6.0);
                            ui.label(
                                RichText::new("• Allow Windows Firewall on Private networks for LAN Cast & P2P streaming.")
                                    .size(11.3)
                                    .color(TEXT_SEC),
                            );
                            ui.add_space(3.0);
                            ui.label(
                                RichText::new("• SmartScreen: click More info → Run anyway on unsigned community builds.")
                                    .size(11.3)
                                    .color(TEXT_SEC),
                            );
                        });
                    });
                },
            );
        });

        ui.add_space(10.0);

        // Bottom Progress & Action Bar (always visible!)
        ui.label(
            RichText::new(&self.status)
                .size(12.0)
                .color(if self.failed {
                    DANGER_1
                } else if self.installed {
                    SUCCESS_1
                } else {
                    TEXT_SEC
                }),
        );
        ui.add_space(6.0);
        self.draw_progress_bar(ui, t);
        ui.add_space(10.0);

        ui.horizontal(|ui| {
            ui.label(
                RichText::new("All runtime DLLs, shaders, ANGLE GLES 3.0 & Prism engine bundled")
                    .size(11.2)
                    .color(TEXT_MUTED),
            );
            ui.with_layout(Layout::right_to_left(Align::Center), |ui| {
                if self.installed {
                    if Self::draw_pill_button(
                        ui,
                        if self.launch_after {
                            "Launch & Close"
                        } else {
                            "Finish"
                        },
                        Vec2::new(140.0, 36.0),
                        true,
                        false,
                        true,
                    ) {
                        if self.launch_after {
                            win_ops::launch_app(&PathBuf::from(self.install_dir.trim()));
                        }
                        ctx.send_viewport_cmd(ViewportCommand::Close);
                    }
                } else {
                    if Self::draw_pill_button(
                        ui,
                        if self.installing {
                            "Installing..."
                        } else {
                            "Install"
                        },
                        Vec2::new(124.0, 36.0),
                        true,
                        false,
                        !self.installing,
                    ) {
                        self.start_install();
                    }
                    ui.add_space(10.0);
                    if Self::draw_pill_button(
                        ui,
                        "Cancel",
                        Vec2::new(96.0, 36.0),
                        false,
                        false,
                        !self.installing,
                    ) {
                        ctx.send_viewport_cmd(ViewportCommand::Close);
                    }
                }
            });
        });
    }

    fn draw_uninstall_body(&mut self, ui: &mut Ui, ctx: &egui::Context, dir: PathBuf) {
        self.draw_hero(
            ui,
            "Uninstall Stremio Origin",
            "Remove the Windows 11 desktop application and shortcuts",
            false,
        );
        ui.add_space(18.0);
        Self::draw_glass_card(ui, 18, |ui| {
            ui.set_width(ui.available_width());
            if self.uninstalled {
                ui.label(
                    RichText::new("Uninstalled cleanly.")
                        .size(15.0)
                        .strong()
                        .color(SUCCESS_1),
                );
                ui.add_space(6.0);
                ui.label(
                    RichText::new(
                        "Your personal settings and library cache in %LOCALAPPDATA%\\StremioOrigin were preserved.",
                    )
                    .size(12.5)
                    .color(TEXT_SEC),
                );
            } else {
                ui.label(
                    RichText::new("Remove application from:")
                        .size(13.0)
                        .strong()
                        .color(TEXT_PRI),
                );
                ui.add_space(6.0);
                ui.label(
                    RichText::new(dir.to_string_lossy().as_ref())
                        .size(12.5)
                        .color(Color32::from_rgb(0xc4, 0xb5, 0xfd)),
                );
                ui.add_space(10.0);
                ui.label(
                    RichText::new(
                        "Your personal settings and addons in %LOCALAPPDATA%\\StremioOrigin will be kept safe.",
                    )
                    .size(12.0)
                    .color(TEXT_MUTED),
                );
            }
        });
        ui.add_space(20.0);
        ui.with_layout(Layout::right_to_left(Align::Center), |ui| {
            if self.uninstalled {
                if Self::draw_pill_button(ui, "Close", Vec2::new(112.0, 36.0), true, false, true) {
                    ctx.send_viewport_cmd(ViewportCommand::Close);
                }
            } else {
                if Self::draw_pill_button(
                    ui,
                    "Uninstall",
                    Vec2::new(122.0, 36.0),
                    false,
                    true,
                    true,
                ) {
                    win_ops::run_uninstall(&dir);
                    self.uninstalled = true;
                }
                ui.add_space(10.0);
                if Self::draw_pill_button(ui, "Cancel", Vec2::new(98.0, 36.0), false, false, true)
                {
                    ctx.send_viewport_cmd(ViewportCommand::Close);
                }
            }
        });
    }
}

impl eframe::App for InstallerApp {
    fn clear_color(&self, _visuals: &egui::Visuals) -> [f32; 4] {
        [0.0, 0.0, 0.0, 0.0]
    }

    fn update(&mut self, ctx: &egui::Context, frame: &mut eframe::Frame) {
        if !self.glass_applied {
            self.glass_applied = true;
            if let Ok(wh) = frame.window_handle() {
                if let RawWindowHandle::Win32(w32) = wh.as_raw() {
                    win_ops::apply_liquid_glass(w32.hwnd.get());
                }
            }
        }

        self.poll_worker();
        self.progress += (self.progress_target - self.progress) * 0.18;
        if (self.progress_target - self.progress).abs() < 0.002 {
            self.progress = self.progress_target;
        }

        let t = self.start_time.elapsed().as_secs_f32();
        ctx.request_repaint_after(std::time::Duration::from_millis(if self.installing {
            16
        } else {
            33
        }));

        let full = ctx.screen_rect();
        let bg_painter = ctx.layer_painter(egui::LayerId::background());
        self.paint_liquid_background(&bg_painter, full, t);

        egui::CentralPanel::default()
            .frame(egui::Frame::new().fill(Color32::TRANSPARENT).inner_margin(Margin::ZERO))
            .show(ctx, |ui| {
                self.draw_titlebar(ui, ctx);
                egui::Frame::new()
                    .fill(Color32::TRANSPARENT)
                    .inner_margin(Margin::symmetric(24, 6))
                    .show(ui, |ui| match &self.mode {
                        Mode::Install => self.draw_install_body(ui, ctx, t),
                        Mode::Uninstall(dir) => {
                            let d = dir.clone();
                            self.draw_uninstall_body(ui, ctx, d);
                        }
                    });
            });
    }
}

fn load_icon_texture(ctx: &egui::Context, name: &str, px: u32) -> Option<TextureHandle> {
    let img = image::load_from_memory(ICON_PNG).ok()?.to_rgba8();
    let resized = image::imageops::resize(&img, px, px, image::imageops::FilterType::Lanczos3);
    let sz = [resized.width() as usize, resized.height() as usize];
    let ci = ColorImage::from_rgba_unmultiplied(sz, &resized);
    Some(ctx.load_texture(name, ci, TextureOptions::LINEAR))
}

fn create_glow_texture(ctx: &egui::Context) -> TextureHandle {
    let n: usize = 128;
    let mut px = vec![0u8; n * n * 4];
    let half = (n as f32 - 1.0) / 2.0;
    for y in 0..n {
        for x in 0..n {
            let dx = (x as f32 - half) / half;
            let dy = (y as f32 - half) / half;
            let d = (dx * dx + dy * dy).sqrt();
            // Smooth cubic falloff to exact 0 at circle edge — zero banding
            let k = if d >= 1.0 { 0.0 } else { (1.0 - d) * (1.0 - d) * (1.0 - d * 0.45) };
            let i = (y * n + x) * 4;
            px[i] = 255;
            px[i + 1] = 255;
            px[i + 2] = 255;
            px[i + 3] = (k.clamp(0.0, 1.0) * 255.0).round() as u8;
        }
    }
    let ci = ColorImage::from_rgba_unmultiplied([n, n], &px);
    ctx.load_texture("aurora_glow", ci, TextureOptions::LINEAR)
}

fn lerp_color(a: Color32, b: Color32, t: f32) -> Color32 {
    let t = t.clamp(0.0, 1.0);
    let mix = |x: u8, y: u8| -> u8 { (x as f32 + (y as f32 - x as f32) * t).round() as u8 };
    Color32::from_rgba_unmultiplied(
        mix(a.r(), b.r()),
        mix(a.g(), b.g()),
        mix(a.b(), b.b()),
        mix(a.a(), b.a()),
    )
}

fn mul_alpha(c: Color32, k: f32) -> Color32 {
    Color32::from_rgba_unmultiplied(
        c.r(),
        c.g(),
        c.b(),
        (c.a() as f32 * k.clamp(0.0, 1.0)).round() as u8,
    )
}
