# Changelog

## v2.3.0 — Massive Community Update (42 PRs), Mouse Seekbar Fix & Longer Format Badges

*Combines 42 community pull requests by [@TeoVecioITA](https://github.com/TeoVecioITA) (`#2`–`#43`) with a smoother mouse seekbar and 3 extra seconds on the gold format badges.*

### What's New (Easy Summary)

#### Mouse Seekbar & Format Badges
- **Mouse Seekbar Fixed & Easier to Grab:**
  - Click anywhere on the progress bar (with extra vertical padding above and below the thin line) to jump straight to that moment.
  - Dragging smoothly keeps tracking your mouse and preview time bubble even if your cursor drifts slightly above or below the bar, and releasing commits the seek instead of canceling it.
  - Seeking with the mouse lands right on the timestamp you clicked instead of snapping back to an older preview keyframe.
- **Gold Format Badges Stay Up 3 Seconds Longer:**
  - Increased the hold time from `3.5s` to **`6.5s`** (`7.15s` total including the `250ms` slide-in and `400ms` fade-out) so you have plenty of time to read your **Dolby Vision**, **HDR10+**, **HDR10**, **Dolby Atmos**, **DTS:X**, and resolution badges.

#### Windows Fixes, Native Window & HDR Overlays (`#2`, `#3`, `#4`, `#5`, `#31`, `#32`, `#43`)
- **Native Dark Windows Title Bar & Resizing (`#32`):** Uses Windows' own dark title bar and minimize/maximize/close buttons while keeping the UI scaled properly during resizes and moves.
- **Full UI Over HDR Video (`#43`):** Uses `EGL_ANGLE_direct_composition` so the real Stremio Origin menus, subtitles, and controls float directly over native `gpu-next` HDR/Dolby Vision video, plus smoother DV Profile 8.4 MKV detection and renderer fallback that keeps audio playing.
- **Playback, Accents, Fonts, Downloads & PC Hints (`#2`–`#5`, `#31`):** Notices the end of a film reliably and keeps audio when going from a trailer to a film; starts properly even if your Windows username contains accented letters; saves downloads in your `Videos\Stremio Origin` folder (keeping short episodes and preventing duplicate downloads of the same file); renders Japanese, Korean, Thai, Arabic, and symbols with Windows system fonts; and updates hints/guides for keyboard, mouse, and PC.

#### Smarter Playback & Subtitles (`#6`, `#7`, `#10`–`#13`, `#15`, `#16`, `#20`–`#25`, `#39`)
- **Subtitle Upgrades:** Styled and picture subtitles lift cleanly above the player controls (`#6`), every embedded subtitle track in a file is listed and shows immediately after seeking (`#7`), **two subtitle languages at once** (`#20`), **Find a line** to jump straight to a quote (`#24`), and **Line by line** replay/stepping (`#39`).
- **"What Did They Say?" (`#12`):** Jump back 10 seconds with subtitles temporarily turned on for just that moment.
- **Audio Delay (`#13`):** Nudge sound earlier or later than the picture right from the player.
- **Who's In It (`#25`):** View the cast and crew right from the player (people who spoke recently shown first) and jump to their other titles.
- **Better Binge-Watching & Sources:** Pre-picks the next episode's source while the current one finishes (`#10`), alerts you when a movie has a post-credits scene (`#11`), asks **"Are you still watching?"** (`#15`), offers a **"Where were we?"** recap after weeks away (`#16`), offers another source when buffering stalls (`#22`), filters sources by audio language/quality/size (`#23`), and optionally skips **anime filler episodes** (`#21`, list from AniFillerPedia).

#### Home, Search, Library, Discover & Trailers (`#8`, `#9`, `#14`, `#17`–`#19`, `#28`–`#30`, `#34`–`#36`, `#38`, `#40`–`#42`)
- **New Discover Experience (`#35`, `#40`–`#42`):** Opens on clean folders (streaming services with animated logos, anime, genres, and addons), adds a full page to pick catalogs/types/genres, and includes **Pick for me** to suggest something for tonight.
- **New Calendar Tab (`#34`):** Added to the top bar (with a new calendar icon when icons mode is enabled) showing upcoming episodes with countdowns.
- **Top Bar Styles (`#19`):** Switch the top bar between **Words only**, **Icons only**, or **Icons and words**.
- **Personal Home Rows:** **Own lists** (`#29`), **Tonight** playlist for watching films/episodes back-to-back (`#30`), **Tell me when** a movie can be watched (`#28`), and **New while you were away** (`#38`).
- **Library, Search & Trailers:** Choose translated titles/posters (`#8`), reuse recent searches (`#9`), hide watched titles on Home/Discover (`#14`), pick a **Random episode** (`#17`), **Watch again** from episode 1 without losing watched history (`#18`), and muted/localized/fullscreen **Trailers** with up to 3 preferred languages (`#36`).

#### Profiles, Kids Controls & Year in Review (`#26`, `#27`, `#33`, `#37`)
- **Kids Profiles (`#33`, `#37`):** Children-only filtering with a PIN code to exit, plus daily watch-time limits with countdown warnings.
- **Profile Backup & Restore (`#26`):** Keep a copy of your profile on your phone and restore it after reinstalling.
- **Your Year (`#27`):** Summary card of hours watched, films, series, genres, and favorite faces for each profile.

### Credits & Thanks
- **All 42 Community PRs (`#2`–`#43`):** [@TeoVecioITA](https://github.com/TeoVecioITA) — huge thanks for the massive Windows, HDR, playback, subtitle, discovery, profile, and UX improvements!
- **Gold Format Badges:** [`djgenesis/badges`](https://github.com/djgenesis/badges) & [`djgenesis/stream`](https://github.com/djgenesis/stream).
- **Anime Filler & Trailer Metadata Sources:** AniFillerPedia (via PR `#21` filler index), Wikidata SPARQL, Apple TV HLS trailers, and Cinemeta (PR `#36`).
- **Rust (`libhdrpipe.dll`, `libwinux.dll` & Liquid-Glass Installer):** HDR/Dolby Vision fallback state machine, DPI/scaling engine, and `eframe`/`egui` installer.
- **Windows WinRT SMTC (`libsbsmtc.dll`):** Native Windows 10/11 Control Center & media-key integration.
- **Video & Download Engines:** [`mpv`](https://mpv.io/), [`libplacebo`](https://libplacebo.org/), [`libdovi`](https://github.com/quietvoid/dovi_tool), [`FFmpeg`](https://ffmpeg.org/), [`FortoGraphy/prism-download-manager`](https://github.com/FortoGraphy/prism-download-manager) (MIT, © 2026 Jan Sechovec & Prism contributors).
- **Core App & Ports:** [`stremio-origin/webos`](https://github.com/stremio-origin/webos), [`stremio-origin/android-phone`](https://github.com/stremio-origin/android-phone), [`slvjtr1/webos2`](https://github.com/slvjtr1/webos2), `nuvio-native-win11`, `nuvio-engine`, `libtorrent`, **SDL2/SDL3**, **Google ANGLE**, **FreeType**, **HarfBuzz**, **FriBidi**, **libass**, **libwebp**, **cJSON**, **stb**, **qrcodegen**, and **Inter**.
- *(Note: `libd3d11_overlay.dll` written in **Blood** remains in `tools/d3d11_overlay/` for reference; as of PR `#43`, `win32/build.py` renders the full UI over `gpu-next` using `EGL_ANGLE_direct_composition` instead.)*

## v2.2.2 — Direct3D 11 HDR Fix, Dolby Vision Profile 5 Fix & Safe Fallback

*Fixes the three bugs reported in [Issue #1](https://github.com/nandanch19101-byte/Stremio-origin-win11/issues/1) by [@TeoVecioITA](https://github.com/TeoVecioITA).*

### What's Fixed (Easy Summary)
- **Fixed HDR Playback Failing on Default Settings (Direct3D 11):**
  - Previously, playing HDR or Dolby Vision videos with **Direct3D 11** + **`gpu-next`** failed right away with `"Playback error"` (`Failed to get height and width!`) because `d3d11-output-mode=composition` could not read the video window size from `wid`.
  - Switched Direct3D 11 output to **`d3d11-output-mode=window`** so `gpu-next` draws directly into the video window with the right dimensions and keeps the transparent **Blood** DirectComposition overlay floating on top.
- **Automatic Renderer Fallback (Never Gets Stuck on Playback Error):**
  - If **`gpu-next` + Direct3D 11** ever fails to open a video output on a GPU/driver, the player now automatically retries **`gpu-next` + Vulkan**, and if that also fails, falls back safely to **`libmpv`**.
- **Fixed Dolby Vision Profile 5 Wrong Colours (Green/Blue) & Profile Labels:**
  - Read `dolby-vision-profile` directly from the active video track in `track-list` (in addition to `video-params`), without letting `video-params` updates wipe it out.
  - Stopped guessing **Profile 8.1** when the profile number is unknown (`dolbyvision` + `pq`), and never strip Dolby Vision (`dolbyvision=no`) for **Profile 5**, **Profile 8.4**, or **unknown DV profiles**.
  - Properly classified **DV Profile 8.4** (HLG base layer) as **`DV Profile 8.4`** instead of `8.1` in both playback telemetry and the gold badge HUD.
  - When Windows HDR is off and **Video renderer = Auto**, **Dolby Vision Profile 5** (and unknown DV without an enhancement layer) now automatically upgrades to **`gpu-next`** so `libplacebo` tone-maps IPTPQc2 colours accurately to SDR instead of relying on ANGLE OpenGL ES.
- **Fixed Version Number in Windows Installed Apps:**
  - Bumped `tools/installer_rs/Cargo.toml` from `2.1.0` to **`2.2.2`** so Windows Apps & Features displays the real installed version.

### Credits & Thanks
- **Bug Report & Test Matrix:** [@TeoVecioITA](https://github.com/TeoVecioITA) (detailed 4K HEVC HDR10 / DV P5 / P8.1 / P8.4 test report on RX 9070 XT in [Issue #1](https://github.com/nandanch19101-byte/Stremio-origin-win11/issues/1), using [Jellyfin test videos](https://repo.jellyfin.org/test-videos/)).
- **Rust (`libhdrpipe.dll` & `libwinux.dll`):** HDR/Dolby Vision fallback state machine, window chrome/DPI engine, and Liquid-Glass installer (`eframe`/`egui`).
- **Blood (`libd3d11_overlay.dll`):** D3D11 / DXGI / DirectComposition scRGB HDR overlay (`color` package).
- **Windows WinRT SMTC (`libsbsmtc.dll`):** Native Windows 10/11 Control Center & media-key integration.
- **Gold Format Badges:** [`djgenesis/badges`](https://github.com/djgenesis/badges) & [`djgenesis/stream`](https://github.com/djgenesis/stream).
- **Video & Download Engines:** [`mpv`](https://mpv.io/), [`libplacebo`](https://libplacebo.org/), [`libdovi`](https://github.com/quietvoid/dovi_tool), [`FFmpeg`](https://ffmpeg.org/), [`FortoGraphy/prism-download-manager`](https://github.com/FortoGraphy/prism-download-manager) (MIT, © 2026 Jan Sechovec & Prism contributors).
- **Core App & Ports:** [`stremio-origin/webos`](https://github.com/stremio-origin/webos), [`stremio-origin/android-phone`](https://github.com/stremio-origin/android-phone), [`slvjtr1/webos2`](https://github.com/slvjtr1/webos2), `nuvio-native-win11`, `nuvio-engine`, `libtorrent`.

## v2.2.1 — Window Resize Button, Control Center & 4K TV Scaling

*Smoother window controls, Windows media controls support, and automatic screen scaling when switching between a 4K TV and a laptop screen.*

### What's New (Easy Summary)
- **Window Resize Button & Smooth Dragging:**
  - Added the missing **green maximize / restore button** right between the **yellow minimize** and **red close** dots in the top-right corner.
  - Exits fullscreen into a clean, rounded, borderless **resizable window** (no extra Windows title bar stacked on top, no invisible top gap, and no accidental minimize).
  - Drag smoothly from the empty top strip when windowed, resize from any edge or corner with native Windows smoothness, and use `F11` or the green dot to switch back to fullscreen anytime.
- **Windows 11 Control Center & Media Keys Support:**
  - Windows now detects Stremio Origin playback automatically in **Control Center (Quick Settings)**, the **volume flyout**, and the **lock screen** — showing the title, format info, and a live progress bar.
  - Works with **Play / Pause / Stop / Seek Forward (+10s) / Seek Back (−10s)** buttons and keyboard media keys.
- **Fixed 4K TV Connect → Disconnect UI Scaling:**
  - When you unplug a 4K TV (or move the app between screens with different scaling), the UI now automatically snaps and rescales back to your laptop screen's exact resolution and DPI so nothing stays oversized or cut off.
- **Powered by Rust & Blood:**
  - Window hit-testing, 4K TV disconnect scaling math, and media-control update gating run in a lightweight **Rust** helper (`libwinux.dll`, 5/5 unit tests passing).
  - Matching traffic-light overlay dots updated in the **Blood** HDR overlay (`libd3d11_overlay.dll`).

### Credits & Thanks
- **Rust (`libwinux.dll` & `libhdrpipe.dll`):** Window chrome/DPI engine and HDR/Dolby Vision fallback controller.
- **Windows WinRT SMTC (`libsbsmtc.dll`):** Native Windows 10/11 `SystemMediaTransportControls` Control Center & media-key integration.
- **Blood (`libd3d11_overlay.dll`):** D3D11 / DXGI / DirectComposition scRGB HDR overlay (`color` package).
- **Gold Format Badges:** [`djgenesis/badges`](https://github.com/djgenesis/badges) & [`djgenesis/stream`](https://github.com/djgenesis/stream).
- **Video & Download Engines:** [`mpv`](https://mpv.io/), [`libplacebo`](https://libplacebo.org/), [`libdovi`](https://github.com/quietvoid/dovi_tool), [`FFmpeg`](https://ffmpeg.org/), [`FortoGraphy/prism-download-manager`](https://github.com/FortoGraphy/prism-download-manager) (MIT, © 2026 Jan Sechovec & Prism contributors).
- **Core App & Ports:** [`stremio-origin/webos`](https://github.com/stremio-origin/webos), [`stremio-origin/android-phone`](https://github.com/stremio-origin/android-phone), [`slvjtr1/webos2`](https://github.com/slvjtr1/webos2), `nuvio-native-win11`, `nuvio-engine`, `libtorrent`.

## v2.2.0 — UHD HDR, Dolby Vision & Gold Badges

*Better 4K HDR movies, smarter automatic fallbacks, and TV-style metallic gold badges when your video starts playing.*

### What's New (Easy Summary)
- **Better 4K HDR & Dolby Vision Playback:**
  - Plays **Dolby Vision** (Profiles **5**, **7 MEL/FEL**, and **8.1**), **HDR10+**, **HDR10**, **HLG**, and **SDR** smoothly on Windows 11 using the latest `mpv 0.42.0`, `libplacebo 7.387.0`, and `libdovi 3.4.0`.
  - When Windows HDR is turned on, the app automatically switches to the native **`gpu-next`** HDR video renderer (Direct3D 11 or Vulkan) so bright highlights stay vivid and colors never look washed out.
  - On standard SDR screens (or if Windows HDR is off), it keeps the full in-window Stremio Origin menus and cleanly tone-maps HDR down to SDR.
- **Smart Automatic Fallback (Never Black-Screens):**
  - **Step 1:** Uses hardware video decoding (`d3d11va` / `nvdec`) for smooth, low-power playback.
  - **Step 2:** If hardware decoding fails or drops frames on heavy 4K Blu-ray remuxes, it automatically switches to multi-threaded CPU decoding while keeping HDR/Dolby Vision colors active.
  - **Step 3:** If a display or driver cannot show Dolby Vision, it safely falls back to the **HDR10 base layer** (except Profile 5, which stays properly tone-mapped so colors never turn green or purple).
- **Faster Audio Switching on 4K Blu-ray Remuxes:**
  - Added a built-in workaround (**Settings → Playback → DV7 audio-switch mitigation**) so switching audio tracks on large Dolby Vision Profile 7 MKV files responds quickly instead of waiting for the cache to drain.
- **Gold TV-Style Format Badges (`assets/badges/`):**
  - When playback starts or you switch audio tracks, a sleek dark translucent card briefly slides into the top-right corner for 4 seconds showing metallic gold badges: **4K / 1080p / 720p**, **Dolby Vision** (with `P7 FEL`, `P7 MEL`, `PROFILE 5`, `PROFILE 8.1`, or `SDR TM`), **HDR10+**, **HDR10**, **HDR/HLG**, **Dolby Atmos** (including `PASSTHROUGH`, `TRUEHD`, `DD+`), **DTS:X**, **DTS-HD MA**, **Dolby TrueHD**, **Dolby Digital+**, **Dolby Digital**, and **7.1 / 6.1 / 5.1**.
  - Turns off automatically after fading out so it uses zero GPU power during your movie.
  - Turn it on/off anytime under **Settings → Playback → Format HUD badges** (plus an optional **Show badge for SDR** toggle).
- **Native HDR Overlay Written in Blood (`libd3d11_overlay.dll`):**
  - Built a lightweight **138 KB** D3D11 / DXGI / DirectComposition overlay in the **Blood** language so the gold badges, status pill, and seek bar float transparently over live HDR10/Dolby Vision video without clipping highlights.
- **Clearer Playback Info & New Settings:**
  - **Settings → Playback** now includes:
    - **HDR / Dolby Vision mode**: `Auto DV + HDR`, `Force HDR10 Base`, or `Force Software`
    - **Video renderer**: `Auto (HDR Swapchain)`, `gpu-next (Native HDR)`, or `libmpv (UI Overlay)`
    - **gpu-next GPU API**: `Direct3D 11` or `Vulkan`
    - **DV7 audio-switch mitigation**: `On` / `Off`
    - **Format HUD badges**: `On` / `Off` (plus **Show badge for SDR**)
  - **Stats for nerds** now displays the active HDR/DV format, decoder mode (`HW`/`SW`), renderer, and fallback tier live on screen.

### Credits & Thanks
- **Gold Format Badges:** [`djgenesis/badges`](https://github.com/djgenesis/badges) & [`djgenesis/stream`](https://github.com/djgenesis/stream) — metallic gold PNG badge artwork (`4K`, `1080p`, `720p`, `Dolby Vision`, `HDR10+`, `HDR10`, `HDR`, `SDR`, `10-bit`, `Dolby Atmos`, `Dolby TrueHD`, `DD+`, `DD`, `DTS:X`, `DTS-HD MA`, `DTS-HD`, `DTS`, `7.1`, `6.1`, `5.1`).
- **HDR Video & Color Pipeline:** [`mpv`](https://mpv.io/) (`v0.42.0`), [`libplacebo`](https://libplacebo.org/) (`v7.387.0`), [`quietvoid/dovi_tool` / `libdovi`](https://github.com/quietvoid/dovi_tool) (`v3.4.0`), and [`FFmpeg`](https://ffmpeg.org/) (`9.1`).
- **HDR Overlay & Color Math:** [`Blood` language](https://github.com/anomalyco/blood) (`v0.0.28`) & official Blood `color` package (DirectComposition / scRGB linear HDR overlay).
- **HDR Pipeline Controller:** Written in **Rust** (`tools/hdrpipe/` → `libhdrpipe.dll`) using native Windows `DisplayConfig` APIs.
- **Download Engine:** [`FortoGraphy/prism-download-manager`](https://github.com/FortoGraphy/prism-download-manager) (MIT License, © 2026 Jan Sechovec & Prism contributors) — `prism-engine` & `librqbit`.
- **Core App & Community Ports:** [`stremio-origin/webos`](https://github.com/stremio-origin/webos), [`stremio-origin/android-phone`](https://github.com/stremio-origin/android-phone), [`slvjtr1/webos2`](https://github.com/slvjtr1/webos2), `nuvio-native-win11`, `nuvio-engine`, `libtorrent 2.0.12`, **SDL2/SDL3**, **Google ANGLE**, **FreeType**, **HarfBuzz**, **FriBidi**, **libass**, **libwebp**, **cJSON**, **stb**, **qrcodegen**, and the **Inter** font (Liquid-Glass Rust installer via `eframe`/`egui`).

## v2.1.0
- **High-Quality Posters, Backdrops, Thumbnails & `Image quality` Setting:**
  - Added **Settings → Appearance → Image quality** (`Standard`, **`High`** [default], `Original`), keeping the **Appearance** page visible on Windows alongside **Home Studio**.
  - **`High` (default):** Upgrades TMDB posters to `w780`, IMDb suggestions to `._V1_QL90_UX600_`, wide-card/Continue Watching backdrops to Metahub `/background/medium/` & TMDB `w780`, episode stills (Detail & Player tray) to `w780`, and cast photos to `w342`, with `1920×1080` full-screen backdrops.
  - **`Original`:** Fetches Metahub `/poster/large/` and `/background/large/` (with automatic fallback to `/medium/` on 404/failure), TMDB `original` posters/backdrops/stills, IMDb `._V1_.`, and `h632` cast photos.
  - Added automatic `episodes.metahub.space` `w780.jpg` → `w300.jpg` fallback, shaped-card supersampling (`1.5×` on `High`, `2.0×` on `Original`), expanded Windows budgets (`192 / 384 / 512 MB` texture RAM, `1000 MB` disk cache, `2 MB/frame` GPU upload budget), and `Q95 / Q98` thumbnail caching.
- **High-Res DPI Scaling, Icons & Text:**
  - Enabled **Per-Monitor DPI Awareness v2** (`SetProcessDpiAwarenessContext` + `SDL_WINDOWS_DPI_AWARENESS="permonitorv2"`) so Windows 11 125%/150%/200% scaling renders at native physical resolution instead of stretching a low-res framebuffer.
  - Rasterizes SVG icons at `2×` supersampling on Windows, switches FreeType to `FT_LOAD_TARGET_LIGHT` hinting with live `text_set_scale()` re-rasterization on resize/`F11` toggles, raises inline flag resolution cap to `128 px`, and enlarges shared glyph/icon atlas pages to `2048×2048`.
- **Playback Smoothness, Dynamic FBO, HDR Tone Mapping & Subtitle Styling** *(ported from `nuvio-native-win11`)*:
  - Kept constant `SDL_GL_SetSwapInterval(1)` (VSync) on Windows during playback and enabled **`timeBeginPeriod(1)`** (`-lwinmm`) for 1 ms timer precision.
  - Sized `libmpv`'s GL FBO dynamically to the smaller of video dimensions and drawable window size (clamped to `640×360..3840×2160`) instead of always allocating drawable resolution.
  - Enabled **`tone-mapping=bt.2446a`** and **`target-peak=auto`** for cleaner HDR-to-SDR highlights.
  - Wired `video_win_sub_style()` to `libmpv` subtitle properties (`sub-font-size`, `sub-color`, `sub-back-color`, `sub-border-size`, `sub-shadow-offset`, `sub-border-color`, `sub-pos`, `sub-delay`, `sub-bold`).
- **Modern Rust Liquid-Glass Installer (`tools/installer_rs`):**
  - Replaced the legacy Win32 dialog installer with a standalone Rust **`eframe`/`egui` (`glow`)** Liquid-Glass installer & uninstaller (`840×658` 4:3 two-column layout, Windows 11 DWM Acrylic/Mica blur & rounded corners, Per-Monitor DPI v2, embedded **Inter** font & app icon, animated Gaussian aurora glow, high-contrast dark glass Destination folder box, native folder picker, glowing toggle switches, shimmering progress bar, and zero external DLL dependencies).
- **Offline Downloads Unicode & Path Fixes (`src/core/downloads.c`):**
  - Added Unicode-safe `GetFileAttributesW()` file/folder checks and path resolution (checking the saved path first, then the current download folder by basename).
  - Fixed **Show in Explorer** to use `ShellExecuteW` (`explorer.exe /select`) with fallback to the download's own saved parent directory.
  - Passed raw UTF-8 Windows paths directly to `libmpv` and stopped silently streaming online when clicking Play on a completed download whose local file is missing.

## v2.0.0 — Battleworld
*Like Marvel's Battleworld, this release brings together the strongest pieces from across multiple open-source universes into one native Windows 11 app.*

### What Came From Each Universe & How It Was Integrated
- **Download Engine Universe (`libprismdl.dll`)** — *from [`FortoGraphy/prism-download-manager`](https://github.com/FortoGraphy/prism-download-manager) (MIT License, © 2026 Jan Sechovec & Prism contributors)*:
  - Wrapped **`prism-engine v1.4.4` + `prism-torrent v1.4.4` (`librqbit 9.1.0`)** in a single unified Rust C-ABI plugin (`tools/prismdl/` → **`libprismdl.dll`**, 13.1 MB) loaded dynamically via `dlopen`/`dlsym`, matching the exact `libsbengine.dll` / `libsbprev.dll` plugin architecture.
  - **Multi-Connection Dynamic Segmentation:** Splits every HTTP(S)/Debrid download across up to **32 parallel connections** (default `8`, configurable in **Settings → Downloads → Connections per download (Prism)**). Idle workers steal the largest remaining segment at its midpoint so every connection stays busy to the final byte — tuned specifically with 64 MiB adaptive ranges for debrid hosts.
  - **Internal BitTorrent / Magnet / `p2p://` / `.torrent` Downloads:** Runs natively inside Prism (`librqbit 9.1.0`, independent of the player) with automatic DHT-port-conflict fallback (when `libsbengine.dll` holds the DHT UDP port) and default public tracker injection when `p2p://` links carry no trackers.
  - **HLS (`.m3u8`) & DASH (`.mpd`) Downloads:** Parallel segment fetching via `prism-engine::start_media(...)` supporting master playlists (Best variant), nested/absolute paths, query-string auth tokens, custom headers, and fMP4 `EXT-X-MAP`.
  - **`Copy Link` Option in Streams:** Long-pressing any stream in the Streams sheet now includes a **`Copy Link`** pill button beside **`Download`**.
  - **Single Sparse `.prismpart` File:** Writes directly to disk at final offsets (Windows NTFS sparse allocation, zero merge/copy step at 100%) and atomically renames on completion.
  - **Crash-Safe Resume & Adaptive Limits:** Persists segment state to `<data_dir>\prismdl\<id>.resume.json` with `If-Range` / `ETag` / `Last-Modified` validation, auto-throttles connection count on `429`/`503`/`403` refusals, and retries transient drops with exponential backoff.
  - **Graceful Fallback:** Automatically falls back to the built-in single-connection `libcurl` HTTP worker if `libprismdl.dll` is not present.
  - **Testing:** Verified with manual testing and **`pytest`** (`tests/test_battleworld_downloads.py`, **18/18 passing**, including **11 HLS test cases**).
- **Download UI & UX Universe** — *ported from [`stremio-origin/android-phone`](https://github.com/stremio-origin/android-phone)*:
  - Dedicated top-bar **Downloads** tab (`Discover · Home · Library · Downloads`) showing live progress, **speed**, **active connection count (`N conn`)**, **ETA**, **file size**, used/free disk space, Explorer-friendly sanitized filenames, **Open Folder / Change Folder / Clear Finished**, and **Play / Pause / Resume / Retry / Folder / Cancel / Delete**.
  - First-download location prompt (installed folder `<exe_dir>\downloads` or custom folder via native Windows `IFileOpenDialog`), `GetDiskFreeSpaceExA` disk-space guard (100 MB safety margin), `< 100 MB` sanity retry prompt, completion chime, and `SetThreadExecutionState` sleep prevention while downloading.
  - Source-picking flow for movies, episode long-press menu for series, long-press **Stream details → Download**, **Video Player** Download button for the currently playing source, **magnet / `p2p://` / `.torrent`** clipboard copy, and HLS/DASH protection.
  - Custom downward-arrow SVG icon (`assets/download.svg` & `assets/icons.json`).
- **Clean Sources, Debrid & Subtitles Universe** — *from [`slvjtr1/webos2`](https://github.com/slvjtr1/webos2)*:
  - Clean/Super Clean source filtering (junk/harmful file rejection, season/episode/absolute numbering verification, title/year/TMDB matching, CAM filtering, `"Show them"` override).
  - **"I use debrid"** mode with faster 4 s / 7 s best-stream selection.
  - Subtitle mark cleaning (`(...)` & quotes), Arabic diacritics (`tashkeel`) removal & cue normalization, Outline Off, Drop Shadow, and seek-preview buffering/input-reset fixes.
- **Playback & Windows 11 Desktop Universe** — *from [`stremio-origin/webos`](https://github.com/stremio-origin/webos) & `nuvio-native-win11`*:
  - Native C / SDL2 / ANGLE **OpenGL ES 3.0** renderer with hybrid-GPU discrete adapter exports (`NvOptimusEnablement` / `AmdPowerXpressRequestHighPerformance`) and constant VSync pacing.
  - Internal **`libmpv`** player with safe copy-back hardware decoding (`Auto (Copy)` / `CUDA Copy` / `Software (CPU)`), full mouse & keyboard controls, circular pointer auto-hide, and `libsbprev.dll` seek previews.
- **Torrents Universe (`libsbengine.dll`)** — *from `nuvio-engine` + `libtorrent 2.0.12`*:
  - Built-in P2P torrent streaming inside the player (with LAN Cast discovery/pairing and privacy-first disabled remote telemetry/crash reporting).

### Credits & Licenses
- **[FortoGraphy/prism-download-manager](https://github.com/FortoGraphy/prism-download-manager)** — Copyright © 2026 Jan Sechovec and Prism contributors (**MIT License**).
- **[stremio-origin/webos](https://github.com/stremio-origin/webos)** & **[stremio-origin/android-phone](https://github.com/stremio-origin/android-phone)** — Original Stremio Origin architecture and mobile Downloads UX.
- **[slvjtr1/webos2](https://github.com/slvjtr1/webos2)** — Clean sources, debrid mode, subtitle enhancements, and buffering fixes.
- **nuvio-native-win11 / nuvio-engine / libtorrent** — Windows 11 ANGLE/libmpv porting pattern, circular pointer, and P2P engine.

## v1.0.5
- **Offline Downloads (Windows 11)** *(ported from `stremio-origin/android-phone`)*:
  - **Top-Bar Downloads Tab:** Added a dedicated **Downloads** tab (`Discover · Home · Library · Downloads`) showing live progress bars, download speed, ETA, file size (`downloaded / total`), used/free disk space, active folder path, **Open Folder**, **Change Folder**, **Clear Finished**, and per-item **Play**, **Pause/Resume/Retry**, **Folder**, and **Cancel/Delete** controls.
  - **Download Location Prompt & Explorer-Friendly Files:** Defaults to `<installed_dir>\downloads` and prompts on the first download to either use the installed folder or choose a custom folder via the native Windows folder picker (`IFileOpenDialog`). Saves videos with clean, human-readable filenames (e.g. `Movie Name.mkv` / `Show - S01E02.mkv`) and provides one-click **Show in Explorer** (`explorer.exe /select`).
  - **Disk Space Verification:** Checks available free disk space (`GetDiskFreeSpaceExA`) before starting/resuming and re-checks when HTTP `Content-Length` / `Content-Range` arrives (100 MB safety margin, 512 MB if size is unknown).
  - **Source-Picking Flow:** Movies show a **Download** button (new downward-arrow SVG icon) that opens the source picker; series episodes offer **Download** in the episode long-press menu (global series download button removed); long-pressing any stream row in the Streams sheet shows **Stream details** with **Download**; and the **Video Player** includes a **Download** button for the currently playing source.
  - **Magnet & `.torrent` Handling:** Detects magnet links, `p2p://` URLs, `.torrent` URLs/filenames, and `application/x-bittorrent` responses, copying the magnet/`.torrent` link to the Windows clipboard with a clear prompt to use an external torrent downloader.
  - **HLS Protection & `< 100 MB` Sanity Check:** Blocks HLS/DASH streams (`.m3u8`, `.m3u`, `.mpd`, `/hls/`, `mpegurl`) with a clear message. If an HTTP download finishes under 100 MB, removes the incomplete/invalid file and prompts the user to choose another source.
  - **Completion Sound & Sleep Prevention:** Plays a subtle notification chime on completion and uses `SetThreadExecutionState(ES_CONTINUOUS | ES_SYSTEM_REQUIRED)` while downloads are active so the PC stays awake for transfers while allowing the display to turn off.
  - **Settings → Downloads:** Added a dedicated category for **Open Downloads**, **Download folder**, **Open folder in Explorer**, **Use installed folder**, and **Simultaneous downloads** (`1`–`4`).

## v1.0.4
- **Hybrid-GPU Adapter Fix (`win32/win_sys.c`):** Exported `NvOptimusEnablement` and `AmdPowerXpressRequestHighPerformance` so hybrid-GPU laptops (e.g. Ryzen + RTX 3060) bind ANGLE and `libmpv` to the discrete GPU instead of bouncing frames across adapters.
- **ANGLE OpenGL ES 3.0 Upgrade (`src/main.c`):** Requests an ANGLE **OpenGL ES 3.0** context first (with automatic fallback to ES 2.0), logs `GL_VENDOR` / `GL_RENDERER` / `GL_VERSION`, and supports `SB_ANGLE_PLATFORM` / `NUVIO_ANGLE_PLATFORM` (`d3d11`, `d3d9`, `gl`, `vulkan`) overrides.
- **Hardened `libmpv` & FBO/GL State (`src/platform/win/video_win.c`, `src/ui/gfx.c`):**
  - Restricted `hwdec-codecs` to `h264,hevc,vp9,av1`, disabled `opengl-pbo` and `vd-lavc-dr`, preserved high-precision internal FBOs with `target-prim=bt.709`, `target-trc=srgb`, `tone-mapping=auto`, `GL_RGBA8` FBO texture on ES 3.0, `video-sync=audio`, `interpolation=no`, `scale`/`cscale`/`dscale=bilinear`, `demuxer-readahead-secs=20`.
  - Reset `GL_PIXEL_UNPACK_BUFFER` / `GL_UNPACK_ROW_LENGTH` / `GL_UNPACK_SKIP_*` (ES 3.0), `GL_UNPACK_ALIGNMENT=4`, `glColorMask`, `GL_ELEMENT_ARRAY_BUFFER`, and `glBindTexture(GL_TEXTURE_2D, 0)`, plus FBO completeness & `mpv_render_context_render()` error logging and codec/hwdec diagnostics on file load.
  - Added **Settings → Playback → Hardware decoding** (`Auto (Copy)`, `CUDA Copy`, `Software (CPU)`) plus `SB_HWDEC` / `NUVIO_HWDEC` env var support.
- **Constant VSync Pacing (`src/main.c`):** Keeps `SDL_GL_SetSwapInterval(1)` constant on Windows (override via `SB_VSYNC=0`) without mid-run toggling.

## v1.0.3
- **Fixed Horizontal Lines & Purple/Pink Video Corruption (`video_win.c`):** Changed `libmpv` `hwdec` priority from `"d3d11va,d3d11va-copy,auto-safe"` to `"d3d11va-copy,dxva2-copy,auto-copy"` to avoid broken zero-copy D3D11-to-ANGLE texture sharing on affected Intel/AMD GPU drivers and 10-bit streams.
- **Dependency Note:** DirectX 11 and all 142 runtime DLLs are already built into Windows 10/11 or bundled in the installer; only up-to-date GPU drivers (and `d3dcompiler_47.dll` via DirectX End-User Runtime on stripped Windows builds) may be needed externally.

## v1.0.2
- **Clean Sources & Super Clean Filtering** *(from [`slvjtr1/webos2`](https://github.com/slvjtr1/webos2))*: Configurable in **Settings → Playback → Clean sources** (`Off`, `Clean`, `Super clean` [default]):
  - **Junk & Non-Video Removal:** Drops executables, scripts, archives, shortcuts, and tiny/sample files that are not real playable video files.
  - **Episode & Season Matching:** Checks stream titles, filenames, and URLs against the requested season and episode (including absolute episode numbering such as `S01E45` for anime/long-running series) so wrong-episode packs are filtered out.
  - **Title & Year Verification (`Super clean`):** Compares stream names against the title's name, aliases, and release year(s) (and related TMDB titles when a key is set) to leave out sequels, spin-offs, remakes, and unrelated titles sharing similar words.
  - **Cinema Recording (`CAM`) Filtering (`Super clean`):** Hides CAM/TS recordings whenever an addon already provides at least 2 real copies.
  - **Known-Wrong Memory & One-Click Override:** Remembers sources previously detected as another video, while adding a **"N source(s) left out by Clean sources. Show them"** row at the bottom of the streams list to reveal everything anytime.
- **"I Use Debrid" Mode** *(from [`slvjtr1/webos2`](https://github.com/slvjtr1/webos2))*: Allows remuxes and high-bitrate direct files to be picked freely when auto-selecting the best stream, plus faster 4 s / 7 s best-stream startup.
- **Subtitle Enhancements** *(from [`slvjtr1/webos2`](https://github.com/slvjtr1/webos2))*: Added **Clean subtitle marks** (`(...)` & quotes removal), **Remove Arabic diacritics** (`tashkeel`) & embedded Arabic cue normalization, **Outline Off**, and **Drop Shadow** (`Off` / `Light` / `Medium` / `Strong`) in Player Studio.
- **Playback Buffering & Input Fixes** *(from [`slvjtr1/webos2`](https://github.com/slvjtr1/webos2))*: Improved seek-preview buffering/paused-focus guards and clean input state reset (`app_player_input_reset`) after closing playback.
- **Credits:** Thanks to [`slvjtr1`](https://github.com/slvjtr1/webos2) for the `webos2` fork improvements ported in this release.

## v1.0.1
- **Nuvio Win 11 Mouse Pointer:** Imported the custom circular pointer with hover feedback and disabled the duplicate OS cursor.
- **Auto-Hide Pointer During Video Playback:** Mouse cursor now hides cleanly when player controls fade out or after 5 seconds of inactivity.
- **Subtitle Settings Mouse Clicks:** Fixed mouse click selection for Subtitle Size, Colour, Background, Brightness, Font, Arabic Font, and Done in the player.
- **In-Installer Changelog:** Added a scrollable Release Notes & Changelog view inside `installer.exe` and bundled `CHANGELOG.md`.

## v1.0.0 — Initial Windows 11 Release

### Features
- **Native Windows 11 Desktop Port:** Built with C, SDL2, and ANGLE (Direct3D 11 GLES) from `stremio-origin/webos`.
- **Internal `libmpv` Video Player:** Hardware-accelerated (`d3d11va`) playback rendered directly inside the app with audio/subtitle track selection, playback speed, aspect ratio, and seek controls.
- **P2P Torrent Streaming (`libsbengine.dll`):** Built-in `nuvio-engine` + `libtorrent 2.0.12` support for magnet/torrent streams.
- **Seek Previews (`libsbprev.dll`):** Keyframe preview thumbnails when scrubbing supported streams.
- **Borderless Fullscreen & Window Controls:** Launches in borderless fullscreen (`F11` toggles windowed/fullscreen) with auto-hiding top-right minimize and exit buttons during playback.
- **Desktop Input:** Full mouse support across UI and player controls, physical keyboard typing (auto-activated in Search), and `Ctrl+V` / `Shift+Insert` paste.
- **LAN Cast Receiver:** Local network discovery and 4-digit pairing code support.
- **Privacy:** Upstream crash reporting and remote log uploads are disabled; logs stay local at `%LOCALAPPDATA%\StremioOrigin\applog.log`.
- **Standalone Installer (`release/installer.exe`):** Installs to `%LOCALAPPDATA%\Programs\Stremio Origin` with Start Menu/Desktop shortcuts and uninstaller (no admin required).

### Important Notes for Users
- **Windows Firewall Prompt:** On first launch, Windows Defender Firewall may prompt to allow network access. **Allow access on Private/Local networks** so LAN Casting (phone discovery & pairing) and P2P torrent streaming work properly.
- **Windows SmartScreen:** Because this is an unsigned community build, SmartScreen may warn on first run—choose **More info → Run anyway** if prompted.
- **Account & Addons:** Sign in with your Stremio account to load your addons and library.
