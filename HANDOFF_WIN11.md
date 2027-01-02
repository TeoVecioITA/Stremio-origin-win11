# Stremio Origin — Windows 11 Port Handoff (`HANDOFF_WIN11.md`)

This document summarizes everything done to port `stremio-origin/webos` (C / SDL2 / GLES2) to **Windows 11**, all issues diagnosed and fixed, how to build and test, and where every modification lives so another AI agent can pick up immediately.

---

## 1. Directories & Upstream Reference

- **Active Windows Port Workspace**: `<repo-root>` (`stremio-origin-win11`, current version `v2.3.0`)
- **Upstream Reference**: `stremio-origin/webos` (`v1.2.1`, commit `e1e99aa`)
- **Ported Community Features**: `slvjtr1/webos2` (Clean/Super Clean sources, `I use debrid`, `submarks` + Arabic diacritics/cue normalization, drop shadow, outline off, buffering & input reset fixes)
- **Reference Windows 11 Port** (same `win32/` + MSYS2 UCRT64 + ANGLE + `libmpv` pattern + circular pointer): `nuvio-native-win11` (`ponteiro.c`)
- **Gold Format Badges**: `djgenesis/badges` (`djgenesis/stream/badges` — 20 bundled PNGs under `assets/badges/`)
- **Base Upstream**: `stremio-origin/webos` (chosen because it already separates OS/video behind `src/platform/plat.h` and `src/core/video.h`, and has a desktop `mac` target).

---

## 2. Toolchain & Build Commands

### Prerequisites
- **MSYS2 UCRT64** at `C:\msys64\ucrt64` with:
  - `gcc` / `g++` (GCC 16.2.0), `windres`, `objdump`, `cmake`, `ninja`
  - `SDL2` (`sdl2-compat` + `SDL3.dll`), `angleproject` (`libEGL.dll`, `libGLESv2.dll`), `mpv` (`libmpv-2.dll`), `curl`, `ffmpeg` (`libavformat`, `libavcodec`, `libswresample`, `libavutil`), `openssl` (4.1.1), `zlib`
- **Python 3.10+** (native Windows Python)

### Build App (`stremioorigin.exe`)
```powershell
cd <repo-root>
python win32\build.py
```
- Outputs `build\win\stremioorigin.exe` (**168 translation units**) and stages **144 runtime DLLs** (including `libhdrpipe.dll`, `libwinux.dll`, `libsbsmtc.dll`, `libprismdl.dll`, `libplacebo-387.dll`, `libdovi.dll`), `curl-ca-bundle.crt`, and `assets/` junction (including `assets/badges/`) into `build\win\`.
- *(Note: After PR `#43`, `win32/build.py` no longer stages `libd3d11_overlay.dll`; `EGL_ANGLE_direct_composition` renders the full GLES UI over `gpu-next`. `tools/d3d11_overlay/` remains in the repo unused.)*
- Static third-party archives (`freetype`, `harfbuzz`, `fribidi`, `cjson`, `qrcodegen`, `webp` with SSE2, `libass`) are cached in `build\win\tp\libtp.a` and `build\win\tp\libass.a`. Delete `build\win\tp\` to force a third-party rebuild.

### Build Standalone Installer (`release\installer.exe`)
```powershell
cd <repo-root>
python win32\make_installer.py release\installer.exe
```
- Generates `build\win\changelog_inc.h` from `CHANGELOG.md`, compiles `win32\installer_stub.c` (with `win32\app.rc` / `stremio.ico`), and LZMS-packs `build\win\` (excluding `obj/`, `tp/`, `changelog_inc.h`) plus `CHANGELOG.md` into `release\installer.exe` (~79.8 MB, 2,457 files).

### Build Optional Native Plugin DLLs
1. **Seek Previews (`build\win\libsbprev.dll`)**:
   ```powershell
   $env:PATH = "C:\msys64\ucrt64\bin;" + $env:PATH
   gcc.exe -O2 -shared -std=gnu11 -DSBD_PREVIEW=1 -Isrc -IC:\msys64\ucrt64\include tools\dts\sbdts.c win32\dovi_stub.c -LC:\msys64\ucrt64\lib -lavformat -lavcodec -lswresample -lavutil -o build\win\libsbprev.dll
   ```
   *(Note: `-DSBD_PREVIEW=1` is required to compile `sbd_prev_get`.)*

3. **Prism Unified Download Engine (`build\win\libprismdl.dll`)**:
   - C-ABI wrapper lives in `tools\prismdl\` (`Cargo.toml`, `lib.rs`, `prismdl.h`), wrapping `FortoGraphy/prism-download-manager`'s `crates/prism-engine` + `crates/prism-torrent` (`librqbit 9.1.0`, MIT License, © 2026 Jan Sechovec & Prism contributors).
   - Handles **HTTP(S)/Debrid** (up to 32 parallel connections), **BitTorrent/magnet/`p2p://`/`.torrent`** (with DHT-port-conflict fallback + public trackers), and **HLS/DASH** (`engine.start_media`).
   - Built with Rust `stable-x86_64-pc-windows-gnu` + MSYS2 UCRT64:
     ```powershell
     $env:PATH = "C:\msys64\ucrt64\bin;" + $env:PATH
     cargo +stable-x86_64-pc-windows-gnu build --release -p prism-dl-ffi
     Copy-Item target\release\prismdl.dll <repo-root>\build\win\libprismdl.dll
     ```
   - Dynamically loaded by `src\core\downloads.c` via `dlopen("libprismdl.dll", RTLD_NOW)` with automatic fallback to the built-in single-connection `libcurl` HTTP worker if absent.
   - Automated verification: `python -m pytest tests/test_battleworld_downloads.py -v` (**18/18 passing**, including 11 HLS tests).

4. **HDR / Dolby Vision Pipeline Controller (`build\win\libhdrpipe.dll`, Rust)**:
   - Zero-external-dependency Rust `cdylib` in `tools\hdrpipe\` (`Cargo.toml`, `hdrpipe.h`, `src\display.rs`, `src\metadata.rs`, `src\fsm.rs`, `src\lib.rs`).
   - Queries Windows `DisplayConfig` (`QDC_ONLY_ACTIVE_PATHS`, `GET_ADVANCED_COLOR_INFO`, `GET_SDR_WHITE_LEVEL`, `GET_TARGET_NAME` with GDI `\\.\DISPLAYx` fallback) for the active monitor `HWND`.
   - Classifies `SDR`, `HDR10`, `HDR10+`, `HLG`, `DV Profile 5`, `DV Profile 7 MEL/FEL`, `DV Profile 8.1`, `DV Profile 8.4`, and unknown `Dolby Vision` (`DvOther`), and runs a deterministic 3-tier fallback state machine (`Tier 1 HW -> Tier 2 SW -> Tier 3 HDR10 Base Layer`, explicitly protecting `DvP5`, `DvP84`, and `DvOther` from `vf=format=dolbyvision=no`).
   - Verified `mpv 0.42.0-2` + `libplacebo 7.387.0-1` (`PL_HAVE_D3D11=1`, `PL_HAVE_VULKAN=1`, `PL_HAVE_DOVI=1`, `PL_HAVE_LIBDOVI=1`) + `libdovi 3.4.0-1` + `FFmpeg 9.1-2` (note: minor drift vs mpv compile-time 9.0.2, ABI compatible).
   - `v2.2.2` fixes (Issue #1): switched `d3d11-output-mode` from `composition` to `window` (so `mpv` takes swapchain size from `wid`), added automatic VO fallback (`gpu-next/d3d11 -> gpu-next/vulkan -> libmpv`), read `dolby-vision-profile` from selected `track-list` video track (merged with `video-params`), auto-upgraded DV Profile 5 / unknown DV to `gpu-next` even with HDR off, added `DvP84` (HLG) classification, and bumped `tools/installer_rs/Cargo.toml` to `2.2.2`.
   - Rebuild & test:
     ```powershell
     $env:PATH = "C:\msys64\ucrt64\bin;" + $env:PATH
     cargo +stable-x86_64-pc-windows-gnu test --manifest-path tools\hdrpipe\Cargo.toml
     cargo +stable-x86_64-pc-windows-gnu build --release --manifest-path tools\hdrpipe\Cargo.toml
     Copy-Item -Force tools\hdrpipe\target\release\hdrpipe.dll build\win\libhdrpipe.dll
     ```

5. **D3D11 / DXGI / DirectComposition scRGB HDR Overlay (`build\win\libd3d11_overlay.dll`, Blood)**:
   - Built with **Blood `0.0.28`**, **`clang 23.1.7`**, **`lld-link 23.1.7`**, and **Windows SDK `10.0.28000.0`** in `tools\d3d11_overlay\` (`package.blood`, `color_hdr.blood`, `batch.blood`, `lib.blood`, `native\d3d11_bridge.cpp`, generated `d3d11_overlay.h`).
   - Reuses Blood's official `color` package (`0.1.0`) for sRGB EOTF, alpha premultiplication, and ST 2084 PQ encoding; scales UI elements to `sdr_white_nits / 80.0` linear scRGB HDR (`DXGI_FORMAT_R16G16B16A16_FLOAT` + `DXGI_COLOR_SPACE_RGB_FULL_G10_NONE_P709` + `DXGI_ALPHA_MODE_PREMULTIPLIED`, falling back to `B8G8R8A8_UNORM`).
   - `native\d3d11_bridge.cpp` is C++ (required because Windows SDK `dcomp.h` uses overloaded `STDMETHOD`s) and compiles `vs_5_0`/`ps_5_0` HLSL SDF shaders for rounded rects, rings, shadows, glare bands, RGBA textures, and alpha glyph textures.
   - Rebuild, test & lint:
     ```powershell
     cd tools\d3d11_overlay
     $env:PATH = "C:\Users\nanda\AppData\Local\Programs\Blood\bin;C:\Program Files\LLVM\bin;" + $env:PATH
     blood check
     blood test
     blood lint
     blood build d3d11_overlay --emit cdylib --emit-header d3d11_overlay.h -o libd3d11_overlay.dll
     Copy-Item -Force libd3d11_overlay.dll ..\..\build\win\libd3d11_overlay.dll
     ```

6. **TV-Style Metallic Gold Format HUD (`src\ui\format_hud.{h,c}` + `assets\badges\`)**:
   - 20 bundled PNGs from `djgenesis/badges` (`djgenesis/stream/badges/`): `uhd`, `fhd`, `720p`, `dv`, `hdr10plus`, `hdr10`, `hdr`, `sdr`, `10bit`, `da`, `dthd`, `ddp`, `dd`, `dtsx`, `dtshdma`, `dtshd`, `dts`, `71`, `61`, `51`.
   - Debounced `250ms` after `MPV_EVENT_FILE_LOADED` / `track-list` / `video-params` / `video-out-params` / `audio-params` / `audio-out-params`; animates `250ms` cubic ease-out slide-in -> **`6500ms` hold** (`v2.3.0`, +3s over `3500ms`) -> `400ms` ease-in fade-out -> collapsed (`7150ms` total, 0 draws after collapse); deduplicated by format signature.
   - Unit tests: `tests\test_format_hud.c` (**10/10 passing**, compiled with `-Wall -Wextra -DSB_FORMAT_HUD_TEST_ONLY`).

7. **Window UX / DPI / SMTC Engines (`build\win\libwinux.dll`, Rust + `build\win\libsbsmtc.dll`, WinRT C++)**:
   - **`tools\winux\` (Rust `cdylib`, zero deps, 5/5 tests):** Traffic-light chrome hit-testing (`WINUX_BTN_MIN/MAX/CLS/DRAG`), 4K TV connect→disconnect monitor-rect & DPI rescale math (`compute_rescale`), centered restore rect (`compute_restore_rect`), `text_scale`, and SMTC update deduplication (`smtc_should_push`).
   - **`tools\smtc\` (`sbsmtc.cpp` + `sbsmtc.h`):** Raw WinRT `ISystemMediaTransportControlsInterop::GetForWindow` DLL compiled with `clang++ -std=c++20 -O2 -shared -lruntimeobject -lole32 -luser32 -ladvapi32`. Publishes video title/info/status/timeline to Windows 11 Control Center & handles Play/Pause/Stop/FF/Rew media keys via `player_cast()` / `video_seek()`.
   - **`src\main.c` borderless-resizable chrome fixes (`v2.2.1`):**
     - Replaced `SDL_SetWindowBordered(TRUE)` (which caused `sdl2-compat` to add a second OS title bar and trigger `WS_MINIMIZE`) with direct Win32 `WS_POPUP | WS_THICKFRAME | WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_SYSMENU` + `DwmSetWindowAttribute(DWMWA_WINDOW_CORNER_PREFERENCE=DWMWCP_ROUND)`.
     - Added `win_borderless_proc` (`WM_NCCALCSIZE` returning `0` when `!winIsFull`) and set `winIsFull` **before** `SetWindowPos`, plus synced `SDL_SetWindowSize`/`SDL_SetWindowPosition` so `GetWindowRect == GetClientRect`.
     - Switched yellow minimize button to direct Win32 `ShowWindow(hwnd, SW_MINIMIZE)`.
   - Rebuild commands:
     ```powershell
     $env:PATH = "C:\msys64\ucrt64\bin;" + $env:PATH
     cargo +stable-x86_64-pc-windows-gnu test --manifest-path tools\winux\Cargo.toml
     cargo +stable-x86_64-pc-windows-gnu build --release --manifest-path tools\winux\Cargo.toml
     Copy-Item -Force tools\winux\target\release\winux.dll build\win\libwinux.dll
     $env:PATH = "C:\Program Files\LLVM\bin;" + $env:PATH
     clang++.exe -std=c++20 -O2 -shared tools\smtc\sbsmtc.cpp -o tools\smtc\libsbsmtc.dll -lruntimeobject -lole32 -luser32 -ladvapi32
     Copy-Item -Force tools\smtc\libsbsmtc.dll build\win\libsbsmtc.dll
     ```

8. **P2P Torrent Engine (`build\win\libsbengine.dll`)**:
   - Sources are in `build\engine\src` (`nuvio-engine` commit `99a1860` + `tools\engine\engine.patch`), `build\engine\deps\nuvio_boost-src` (Boost 1.86.0), and `build\engine\deps\nuvio_libtorrent-src` (`libtorrent 2.0.12` at `740a0b9aeabe00e762cc0efe4a0f27593db2550b`).
   - Rebuild after editing `build\engine\src\...`:
     ```powershell
     $env:PATH = "C:\msys64\ucrt64\bin;" + $env:PATH
     $R = (Get-Location).Path
     $W = "$R\build\engine"
     ninja -j 8 -C "$W\build-win" nuvio_engine
     g++.exe -std=c++20 -O2 -shared -I"$W\src\include" -I"$R\src" "$R\tools\engine\sbengine.cpp" "-Wl,--start-group" "$W\build-win\nuvio_engine.a" "$W\build-win\_deps\nuvio_libtorrent-build\libtorrent-rasterbar.a" "-Wl,--end-group" "-Wl,--defsym=_ZNSt7__cxx1112basic_stringIcSt11char_traitsIcESaIcEEC4EOS4_=_ZNSt7__cxx1112basic_stringIcSt11char_traitsIcESaIcEEC1EOS4_" -lssl -lcrypto -lws2_32 -liphlpapi -lcrypt32 -lbcrypt -lmswsock -lpthread -o "$R\build\win\libsbengine.dll"
     ```

---

## 3. Architecture & Windows-Specific Changes

### New Files Added
- `win32\build.py` — Parallel UCRT64 build, `sbkeys.h`/`sbxk.h` generation, `windres` icon embedding, `objdump` DLL staging.
- `win32\win_compat.h` — Force-included (`-include win32/win_compat.h`) POSIX macros (`localtime_r`, `gmtime_r`, `timegm`, `rand_r`, `strcasestr`, `memmem`, `setenv`/`unsetenv`, `mkdir`, `rename`, `realpath`, `fsync`, `SHUT_WR`). **Do not `#define usleep` or `#define sleep`** (clashes with MinGW `<unistd.h>`), and **keep `<io.h>` + `<direct.h>` included before `#define mkdir`**.
- `win32\win_sys.c` — `WSAStartup` constructor, `NvOptimusEnablement`/`AmdPowerXpressRequestHighPerformance` hybrid-GPU exports, `dlopen`/`dlsym` (`LoadLibraryA`/`GetProcAddress`, auto-mapping `.so`/`.dylib` to `.dll`), `statvfs` (`GetDiskFreeSpaceExA`), `getifaddrs`/`freeifaddrs` (`GetAdaptersAddresses`), `sb_win_rename`/`fsync`/`mkdir`/`realpath`.
- `win32\compat_inc\` — Header shims for `dlfcn.h`, `ifaddrs.h`, `poll.h` (`WSAPoll`), `sys/socket.h`, `sys/statvfs.h`, `sys/resource.h`, `arpa/inet.h`, `netinet/in.h`, `netinet/tcp.h`, `net/if.h`.
- `win32\stremio.ico` & `win32\app.rc` — 256×256 icon converted from `assets\icon.png`.
- `win32\dovi_stub.c` — Stub for `sbdovi_to81` so `libsbprev.dll` links without Rust `libdovi`.
- `tools\installer_rs\` (`Cargo.toml`, `build.rs`, `src\main.rs`, `src\nvpk.rs`, `src\win_ops.rs`, `src\glass_ui.rs`) — Modern Rust **Liquid-Glass** standalone GUI installer & uninstaller (`eframe`/`egui` `glow`, Windows 11 DWM Acrylic/Mica + rounded corners, embedded `InterVariable.ttf` & `assets\icon.png`, Per-Monitor DPI v2, 4:3 `840×658` layout, `Cabinet.dll` LZMS `NVPK` extraction, Unicode `IShellLinkW` shortcuts, `rfd` native folder picker, pure Win32 DLL imports). `win32\make_installer.py` builds it by default (`SB_LEGACY_INSTALLER=1` falls back to `win32\installer_stub.c`).
- `src\platform\win\plat_win.c` — Window sizing (borderless `SDL_WINDOW_FULLSCREEN_DESKTOP` unless `SB_WINDOW=WxH`), `SDL_HINT_OPENGL_ES_DRIVER="1"` for ANGLE, `%LOCALAPPDATA%\StremioOrigin` data dir, key mapping, and `SDL_ShowCursor(SDL_DISABLE)` in `plat_post_window()` so only the custom circular pointer renders.
- `src\core\downloads.c` & `src\core\downloads.h` — Windows 11 Offline Downloads manager (ported from `stremio-origin/android-phone`): HTTP(S) ranged resume (`_chsize_s` fallback), disk space verification (`GetDiskFreeSpaceExA`), first-download folder prompt (`IFileOpenDialog` / installed dir), sanitized Explorer filenames, `explorer.exe /select`, magnet/`p2p://`/`.torrent` clipboard copy, HLS/DASH blocking, `<100 MB` sanity retry prompt, completion chime, and `SetThreadExecutionState` sleep prevention.
- `src\screens\downloads_scr.c` & `src\screens\downloads_scr.h` — Top-bar **Downloads** screen (`SCR_DL`, `NAV_DL`) with live speed/ETA/size/progress, folder actions, and Cancel/Delete/Play/Explorer buttons.
- `assets\download.svg` & `assets\icons.json` (`"download"`) — Arrow download SVG icon rendered by `src\ui\icon.c`.
- `src\core\srcfilter.c` & `src\core\srcfilter.h` — Clean/Super Clean source filtering (`slvjtr1/webos2`): harmful file rejection (`.exe`, scripts, archives, shortcuts), season/episode & absolute episode matching, title/year/TMDB verification, CAM filtering.
- `src\core\submarks.c` & `src\core\submarks.h` — Subtitle mark cleaning (`(...)`, quotation marks), Arabic diacritics (`tashkeel`) removal, and embedded Arabic cue normalization.
- `src\platform\win\mem_win.c` — `GlobalMemoryStatusEx` + `GetProcessMemoryInfo`.
- `src\platform\win\video_win.c` — Internal `libmpv` player (`vo=libmpv`, `hwdec=d3d11va-copy,dxva2-copy,auto-copy` with `winHwdec` setting / `SB_HWDEC`, `hwdec-codecs=h264,hevc,vp9,av1`, `opengl-pbo=no`, `vd-lavc-dr=no`, `target-prim=bt.709`, `target-trc=srgb`, `tone-mapping=bt.2446a`, `target-peak=auto`, dynamic GL FBO `640x360..3840x2160`, `video_win_sub_style()`, `GL_RGBA8` FBO on ES 3.0, `video-sync=audio`, `scale/cscale/dscale=bilinear`, `demuxer-readahead-secs=20`, ES3 `GL_PIXEL_UNPACK_BUFFER`/`GL_UNPACK_ROW_LENGTH` resets, FBO completeness & `mpv_render_context_render()` error checks, codec/hwdec load logging).

### Modified Upstream Files
- `src\main.c` — `SB_WIN` guards for signals/profiler, `video_win_underlay()`, `Ctrl+V`/`Shift+Insert` clipboard paste, `F11` fullscreen toggle, `winControlsEvent()`/`winControlsDraw()` (yellow minimize + red close dots in top-right that auto-hide during active playback after 2.5s idle), and `app_pointer_draw()` before `gfx_end()`.
- `src\ui\gl.h` — `#elif defined(SB_WIN)` includes `<GLES2/gl2.h>` (ANGLE) with `precision mediump float;`.
- `src\ui\gfx.c` — `gfx_invalidate_state()` unbinds `libmpv`'s VAO (`glBindVertexArray(0)`), rebinds `vbos[vboCur]`, resets `GL_TEXTURE0`, `GL_BLEND`, `glBlendFuncSeparate`, and `glViewport`; `gfx_hole()` calls `video_win_hole()`.
- `src\ui\text.c` — Replaces `<sys/mman.h>` `mmap` with `malloc`/`read` and points fallback fonts to `%WINDIR%\Fonts`.
- `src\core\app.c` & `src\core\app.h` — Routes `app_pointer_move`/`app_pointer_button` during `player_open()` to `player_ptr()` on `SB_WIN`; draws Nuvio-style circular pointer (`app_pointer_draw()`); skips `ptr_hush()` in `ptr_frame()` on `SB_WIN` so pointer auto-hides cleanly on `hide_osd()` / 5s idle; adds `app_player_input_reset()` and updates `sub_marks_on`/`sub_tashkeel_on` in `app_tick()`.
- `src\screens\player.c` — `player_ptr()` hit-tests the expanded focused pill (`P.focX.v .. P.focX.v + P.focW.v`), `SZ` rects for `P.mode == 5 && P.styK` subtitle style cards (Size, Colour, Background, Brightness, Font, Arabic Font, Done), and `player_ptr_hover()`; adds `sub_style()->olOn`/`sh` (Outline Off + Drop Shadow), Arabic `ass_sync` exclusion, `b0 >= t0` seek-preview guard, and `app_player_input_reset()` on close.
- `src\core\best.c`, `src\core\best.h`, `src\core\stremio.c`, `src\core\stremio.h`, `src\screens\streams.c`, `src\screens\detail.c` — Clean/Super Clean source filtering (`sb_clean_level()`, `streams_clean()`, `"Show them"` `R_HIDDEN` row), `best_debrid()`, and 4.1s/7.1s faster best-stream selection.
- `src\core\mkvsubs.c`, `src\core\subs.c`, `src\core\seekprev.c`, `src\screens\settings.c`, `src\screens\pstudio.c` — `submarks` + Arabic cue normalization, `subsShadow` / `subsOutlineColor: "none"` / `cleanSources` / `debrid` / `subsCleanMarks` / `subsArabicTashkeel` settings, and `seekprev.c` buffering/paused-focus guards.
- `src\screens\search.c` — `enter()` calls `kbd_start()` automatically on `SB_WIN` when `S.zone == 0`.
- `src\screens\livepeek.c` — Calls `video_win_real()` on `SB_WIN`.
- `src\screens\cwmenu.c` — Renamed `static void close(void)` to `cw_close(void)` (clashed with `<io.h>` `close(int)`).
- `src\core\cast.c` — Added `sock_wouldblock()` (`WSAGetLastError()` for `WSAEWOULDBLOCK`/`WSAEINTR`) and `sock_close()` (`closesocket()`).
- `src\core\net.c` — Static `libcurl` linking on `_WIN32` (`#if defined(SB_MAC) || defined(_WIN32)`).
- `src\core\crashrep.c` & `src\core\applog.c` — **All remote crash reports, daily stats, and share-log uploads are disabled on `_WIN32`** (`crashrep_available()` returns `0`, `applog_share_start()` returns `0`, `SB_CRASH_URL` is `""`). Local logs go to `%LOCALAPPDATA%\StremioOrigin\applog.log`.
- `src\core\usb.c` — Stubbed out on Windows (not required).
- `src\core\p2p.c`, `src\core\seekprev.c`, `src\core\prevspike.c` — Windows `libsbengine.dll` / `libsbprev.dll` paths, `SDL_GetCPUCount()`, and `#ifndef _WIN32` guards for Linux-only syscalls.
- `src\core\httpd.c`, `src\core\hproxy.c`, `src\core\store.c` — `#ifndef _WIN32` guards for `fcntl(FD_CLOEXEC)`, `/proc/self/statm`, `utimensat`.
- `tools\dts\sbdts.c` & `tools\engine\sbengine.cpp` — Added `__declspec(dllexport)` for Windows DLL exports (`sbd_prev_get`, `sbe_get`).

---

## 4. Issues Diagnosed & Fixed (Quick Reference)

1. **`failed loading sdl3 library` on launch**: MSYS2's `SDL2.dll` is `sdl2-compat` and dynamically loads `SDL3.dll` at runtime (`objdump` doesn't see it). Fixed by explicitly adding `SDL3.dll` to `seeds` in `win32\build.py`.
2. **Shader compile/link failure (`[gfx] link: ...`)**: Without `SDL_SetHint(SDL_HINT_OPENGL_ES_DRIVER, "1")` before `SDL_Init`, SDL used desktop `opengl32.dll` instead of ANGLE (`libEGL.dll` + `libGLESv2.dll`), rejecting GLES2 shaders. Fixed in `plat_win.c`.
3. **White rectangles instead of text/icons during playback**: `mpv_render_context_render()` left `libmpv`'s VAO, VBO, and blend state active. Fixed in `gfx.c`'s `gfx_invalidate_state()` (using `glBindVertexArray(0)` + `glBindBuffer(GL_ARRAY_BUFFER, vbos[vboCur])` + blend/viewport reset).
4. **Video black (`No render context set` / error `-16`)**: `mpv_render_context_create()` was initially deferred until the first draw frame, after `loadfile` had already started. Fixed by calling `ensure_render_ctx()` in `video_init()` and `video_load()`.
5. **Player UI buttons only hovered, clicking paused video**:
   - First, `app.c` suppressed pointer events during `player_open()` (webOS Magic Remote behavior) — fixed by routing to `player_ptr()`.
   - Second, hovering a right-side button in `player.c` slides `P.btns[i].x` left by `-lw` while expanding the accent pill `P.focX.v .. P.focX.v + P.focW.v`, so clicking the button's icon/label missed `P.btns[i].x .. + P.btns[i].w` and fell through to `toggle()`. Fixed in `player.c` by hit-testing `P.focX.v .. P.focX.v + P.focW.v` first.
6. **Cast 4-digit pairing code never appeared on screen**: UDP discovery (`8766`) worked, so the device appeared on the phone, but `cast.c`'s non-blocking TCP `recv()` (`8765`) checked `errno` instead of `WSAGetLastError() == WSAEWOULDBLOCK`, dropping the socket before receiving `{"t":"pair","code":""}`. Fixed with `sock_wouldblock()` and `closesocket()`.
7. **P2P torrents failed with `disk cache policy error: touch disk cache entry: Permission denied`**: MinGW `libstdc++`'s `std::filesystem::last_write_time()` fails with `ERROR_ACCESS_DENIED` on directories. Fixed in `build\engine\src\src\cache\disk_cache_manager.cpp` (guarded throw under `#ifndef _WIN32`) and rebuilt `libsbengine.dll`.
8. **GCC 16 `MinSizeRel` C++20 link error in `libsbengine.dll`**: `nuvio_engine.a` emitted an undefined reference to `std::__cxx11::basic_string<...>::C4EOS4_`, resolved via `-Wl,--defsym=_ZNSt7__cxx1112basic_stringIcSt11char_traitsIcESaIcEEC4EOS4_=_ZNSt7__cxx1112basic_stringIcSt11char_traitsIcESaIcEEC1EOS4_`.
9. **Mouse cursor stayed visible during video playback**: `plat_pointer_visible()` was a no-op so the Windows cursor never hid. Fixed by disabling the OS cursor (`SDL_ShowCursor(SDL_DISABLE)`), drawing Nuvio Win 11's circular pointer (`app_pointer_draw()`), and updating `ptr_frame()` under `#ifdef SB_WIN` so it hides cleanly when `hide_osd()` calls `app_pointer_rest()` or after 5s idle.
10. **Subtitle style cards (`P.mode == 5 && P.styK`) ignored mouse clicks**: `player_ptr()` had an early `return;` for `P.styK`. Fixed by recording `SZ` rects in `style_draw()` and `font_card_draw()` and handling clicks on options, font arrows, and **Done**.
11. **Stuck key/click state after exiting playback**: Fixed by calling `app_player_input_reset()` in `finish_close()` / `close_player()` and ignoring `K_OK`/`K_BACK` while `player_closing()` (`slvjtr1/webos2`).
12. **Horizontal scanlines / magenta-purple video corruption on some GPUs (including hybrid-GPU laptops)**: `hwdec=d3d11va` zero-copy D3D11-to-ANGLE texture sharing and GLES 2.0 `GL_LUMINANCE`/`GL_LUMINANCE_ALPHA` texture uploads corrupted chroma/stride on certain Intel/AMD/NVIDIA drivers and 10-bit streams while the ANGLE UI remained crisp. Fixed by exporting `NvOptimusEnablement`/`AmdPowerXpressRequestHighPerformance` in `win_sys.c`, upgrading ANGLE to **OpenGL ES 3.0** (with ES 2.0 fallback) in `main.c`, keeping constant VSync (`SwapInterval=1`) on `SB_WIN`, hardening `video_win.c` (`d3d11va-copy,dxva2-copy,auto-copy`, `opengl-pbo=no`, `vd-lavc-dr=no`, `target-prim=bt.709`, `target-trc=srgb`, `tone-mapping=auto`, `GL_RGBA8` on ES 3.0 without forcing `fbo-format=rgba8`, ES3 unpack resets), completing `gfx_invalidate_state()`, and adding **Settings → Playback → Hardware decoding** (`Auto (Copy)` / `CUDA Copy` / `Software (CPU)`).

---

## 5. Useful Test Environment Variables

`stremio-origin` has built-in dev/test env vars in `src/main.c` and `src/core/`:
- `SB_SKIP_LOGIN=1` — Skip sign-in and open Home.
- `SB_WINDOW=1280x720` — Launch windowed instead of fullscreen (`F11` also toggles fullscreen).
- `SB_SHOT=path.png` + `SB_SHOT_FRAME=200` + `SB_SHOT_EXIT=1` — Capture a screenshot at frame N and exit.
- `SB_PLAY=<url_or_path>` + `SB_PLAY_TITLE=...` — Immediately open the player on that stream.
- `SB_P2PTEST="p2p://<40-hex-hash>/<idx>"` — Test `libsbengine.dll` torrent resolution.
- `SB_CAST_DEBUG=1` — Print the 4-digit cast pairing code to `stderr`.

---

## 6. Known Caveats for Future Work

- **Always stop `stremioorigin.exe` before rebuilding** (`Stop-Process -Name "stremioorigin" -Force -ErrorAction SilentlyContinue`), otherwise `ld.exe` or `build.py` DLL staging will fail with `Permission denied` / `WinError 32`.
- **`build\engine\` patches**: The `libtorrent` OpenSSL 4 fixes (`ASN1_STRING_get0_data` / `ASN1_STRING_length` in `build\engine\deps\nuvio_libtorrent-src\src\torrent.cpp`) and `disk_cache_manager.cpp` fix live inside `build\engine\`. Do not `git reset --hard` those two repos without re-applying them.
- **Keep `SB_CRASH_URL` empty and `crashrep.c` / `applog.c` upload paths disabled** so Windows port logs never go to the upstream `stremio-origin` developer's relay.
- **v2.2.0 Env Vars & Settings**:
  - Settings keys (`Settings → Playback`): `winHwdec` (`copy`/`cuda`/`sw`), `winDvMode` (`auto`/`hdr10`/`sw`), `winRenderMode` (`auto`/`gpu-next`/`libmpv`), `winGpuApi` (`d3d11`/`vulkan`), `winDvElMit` (`true`/`false` — bounds `demuxer-max-bytes=64MiB`, `demuxer-max-back-bytes=32MiB`, `demuxer-readahead-secs=10` and issues `seek 0 relative+exact` after `aid` switch on DV P7), `showFormatHudOnStart` (`true`), `showFormatHudSdr` (`false`).
  - Env overrides: `SB_DV_MODE`, `SB_RENDER_MODE`, `SB_GPU_API`, `SB_DV7_EL_MIT`.
  - Reference conditional `mpv` profiles: `docs/mpv-uhd-dv-profiles.conf`.
- **Blood `d3d11_overlay` next step**: `libd3d11_overlay.dll` currently renders the HDR status pill, seek bar, chrome dots, and gold PNG format badge toast over `vo=gpu-next`. To render full Stremio Origin text/glyphs and trays over `vo=gpu-next`, forward `text.c`'s glyph atlas and `gfx.c`'s draw calls through `d3d11_ov_tex_create` / `d3d11_ov_alpha_tex_uv` / `d3d11_ov_image`.
- **Testing note**: On SDR-only panels (`hdr_enabled=0`), `winRenderMode=auto` stays on `vo=libmpv`; select `gpu-next (Native HDR)` to test the `vo=gpu-next` + `EGL_ANGLE_direct_composition` path. Full visual HDR10 PQ / DV P7 FEL verification requires an HDR10-enabled display and real UHD remux samples.

---

## 7. v2.3.0 Release Handoff (42 Merged PRs + Mouse Seekbar + Badge Timing)

### What Landed in `v2.3.0`
- **All 42 `@TeoVecioITA` PRs merged via `--no-ff`** on top of `263fe55` (byte-identical revert of deleted `v2.2.3` back to `v2.2.2`), in 4 waves:
  - **Wave 1 (Windows Core & HDR):** `#2`, `#3`, `#4`, `#5`, `#31`, `#32` (native dark Win32 title bar + EGL surface reset), `#43` (`EGL_ANGLE_direct_composition` full UI over `gpu-next`, DV 8.4 MKV compat, VO fallback w/ audio, badge debounce).
  - **Wave 2 (Subtitles & Playback):** `#6`, `#7`, `#10`, `#11`, `#12`, `#13`, `#15`, `#16`, `#20`, `#22`, `#23`, `#24`, `#39`, `#25`.
  - **Wave 3 (Home, Search, Library & Settings):** `#8`, `#9`, `#14`, `#17`, `#18`, `#19`, `#21`, `#26`, `#27`, `#28`, `#29`, `#30`, `#36`.
  - **Wave 4 (Stacked Profiles, Calendar & Discover):** `#33`, `#37` (on `#33`), `#34`, `#38` (on `#34`), `#35`, `#40` (on `#35`), `#41` (on `#40`), `#42` (on `#40`).
- **Post-merge semantic fix (`ad03502`):** Renamed PR `#37`'s Kids daily-limit tracker in `src/screens/player.c` from `WT`/`time_keep`/`time_tick` to `KT`/`kt_keep`/`kt_tick` (and called `kt_tick()` from `player_tick()`) to eliminate collision with PR `#27`'s `yearlog_watch` tracker.
- **Mouse seekbar fix (`src/screens/player.c`):**
  - Expanded vertical hit band on `onBar` / `player_ptr_hover()` from `barTop .. barTop + L25` to `barTop - 20 .. barTop + L25 + 20` (still 10px above `onBtns`).
  - Kept drag tracking active (`if (P.barDown && !down)`) even if the cursor drifts vertically outside the bar, kept controls awake via `arm_hide()`, and cleared `P.barDown` safely on `type == 2` even when `!P.live`.
  - Changed mouse-up seek condition from `if (P.barDown && onBar)` to `if (P.barDown)` and set `P.seekScrub = 0` so releasing commits the exact clicked position without snapping back to a stale preview keyframe.
- **Badge hold time (`src/ui/format_hud.c`, `tests/test_format_hud.c`):** Bumped `HUD_HOLD_MS` from `3500u` to `6500u` (`+3s`; `7150ms` total cycle) and updated test #7–#10 timestamps.
- **Installer version (`tools/installer_rs/Cargo.toml`):** Bumped to `2.3.0`.

### Key Cross-PR Integration Mappings (Do Not Re-Collide!)
- **`src/screens/settings.c`:**
  - `playBase[34]`, `playS[31]`: `25`=`stillAsk` (`#15`), `26`=`recapAfter` (`#16`), `27`=`resumeBack` (`#16`), `28`=`slowSource` (`#22`), `29`=`srcRes` (`#23`), `30`=`srcGb` (`#23`), `31`=`srcLang` (`#23`), `32`=`hideWatched` (`#14`), `33`=`skipFiller` (`#21`).
  - `audBase[9]`, `audS[9]`: `8`=`sub2Lang` (`#20`).
  - `lookB[7]`, `lookS[14]`: `5`=`topBar` (`#19`), `6`=`platTiles` (`#41`).
  - `profS[PROF_MAX + 4]`: includes `__backup` (`#26`) and `__year` (`#27`).
  - `trLang[3]`, `trS[6]`: trailer languages (`#36`).
  - `LOOK[]` keeps `bgTrailerVol` at `SVOL, 11`.
- **`src/core/homeslots.{h,c}` & `src/screens/board.c`:**
  - Row kinds: `0`=`cw`, `1`=`up`, `2`=`live`, `3`=catalog, `4`=`fy`, `5`=`new` (`#38`), `6`=`l:*` (`#29`), `7`=`can` (`#28`), `8`=`night` (`#30`). `HSLOTS = MAXROWS + 10 + LISTS_MAX`.
  - Studio enum (`NCATS = 10`): includes both `C_TOPBAR` (`#19`) and `C_PLATS` (`#41`).
- **`src/screens/player.c` `P.mode` values (all unique):** `8`=`still` (`#15`), `9`=`recap` (`#16`), `10`=`slowcard` (`#22`), `11`=`castrow` (`#25`), `12`=`findcard` (`#24`), `13`=`linecard` (`#39`).
- **`src/ui/navtab.{h,c}` & `assets/icons.topbar.json`:** `NAVTAB_N = 5` (`tab_disc`, `tab_home`, `tab_lib`, `tab_cal`, `tab_dl`); `src/core/app.h` defines `SCR_CAL`, `SCR_FOLD`, `SCR_FOLDER` before `SCR_DL`.
- **`src/core/profiles.c` (`PREFS[]`: 53 keys) & `src/core/store.c` (`PERSON[]`: 91 keys):** Full union with 0 duplicates.
- **`src/screens/detail.c`:** `MAXBTN = 11`, keeping both `B_RANDOM` (`#17`) and `B_AGAIN` (`#18`).

### External Network Endpoints Added by Merged PRs
- **PR `#21` (`src/core/filler.c`):** Fetches anime filler list from `TeoVecioITA/tizen/filler/v1.json`.
- **PR `#36` (`src/core/trailer.c`):** Uses `TeoVecioITA/tizen/trailer-pages/v1/`, Wikidata SPARQL, Apple TV HLS, and Cinemeta for localized/HD trailers.
- **No telemetry/crash uploads:** `SB_CRASH_URL` remains `""` in `win32/build.py`.

### Open Notes for Next Maintainer
- **GitHub Issue #1:** Intentionally left open without replying — HDR visual testing on PR `#43` cannot be done on the dev SDR laptop (`hdr_sup=0 hdr_on=0`).
- **Linux-only C test suites:** `tests/homeslots/test_homeslots.c` and other `tests/*/run.sh` scripts compile `src/core/store.c` directly, which includes POSIX `<sys/statvfs.h>` without a Windows stub in test mode. Run them on Linux/WSL (`bash tests/homeslots/run.sh`) when modifying shared core modules.
- **Blood overlay cleanup:** `tools/d3d11_overlay/` is no longer staged by `win32/build.py` after PR `#43`; keep or archive separately if desired.
- **Untracked local folders (do not commit):** `presentation/`, `tools/smtc/libsbsmtc.lib`.
