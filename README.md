# Stremio Origin — Unofficial Windows 11 Port

This is an **unofficial Windows 11 desktop port** of [`stremio-origin/webos`](https://github.com/stremio-origin/webos), built with native C, SDL2, ANGLE (Direct3D 11 GLES), and internal `libmpv` playback.

> **Disclaimer:** Stremio™ is a trademark of its owner. Stremio Origin is independent and unofficial, and is not affiliated with, endorsed by, or sponsored by Stremio.

---

## What this fork adds: the TV functions, on Windows

This branch brings the functions made in [`TeoVecioITA/tizen`](https://github.com/TeoVecioITA/tizen) (Stremio Origin for Samsung TVs) to the Windows port. Downloads, clean sources and the rest of the port stay as they were.

The names and logos of the streaming services in Discover's folders are trademarks of their owners. They only show which service a folder is about: this app is not affiliated with, endorsed by or sponsored by any of them, and what it plays comes from your own addons.

- **Top bar:** Discover, Home, Library, Calendar and Downloads, as words, icons or both
- **Calendar** of the next episodes, with a countdown; "new while you were away"
- **Discover as folders** (platforms and genres) and your own choice of catalogs
- **Trailers** in your language, from a list renewed every week, growing smoothly to the whole screen
- **Kids profiles** with a daily limit; a drawn animal or object, or a picture of your own, as the profile's face
- **Player:** audio delay, a second subtitle language, "What did they say?" (`Page Down`), line by line (`Page Up`), find a line, who's in it, "Where were we?", "Are you still watching?", another source when one is slow
- **Sources:** filters above the list (your language, quality, largest size, clean sources) that stay for the next title
- **A night in a row:** films and episodes one after the other, with the hour each starts and the one it all ends; a word before you switch off a film with a scene after its credits (needs your TMDB key)
- **Watch it again:** a series from its first episode, what you had watched still marked; the next episode's source chosen before this one ends
- **Your own lists**, one for every profile, Pick for me, Skip filler episodes, Your year

Keys: `Page Up` / `Page Down` are the remote's CH keys (Discover's catalogs, the calendar's months, "What did they say?" and "Line by line" while a film plays), `F1`-`F4` its colours, `Esc` Back.

**Credits:** kids profiles by itsjustdeepred; calendar by jespinolao; player fixes by Raul8900 and Rahul Singh; the filler list is [AniFillerPedia](https://github.com/TeoVecioITA/tizen/tree/filler)'s, CC BY-NC-SA 4.0 (not for commercial use). Everything else as credited below, GPL-3.0.

---

## What's New: `v2.0.0 — Battleworld`

*Like Marvel's Battleworld, this release unites the strongest components from across multiple open-source universes into one native Windows 11 app.*

| Screenshot | View |
|---|---|
| ![Home with Downloads Tab](docs/screenshots/battleworld-home.png) | **Home & Top Bar** — `Discover · Home · Library · Downloads` |
| ![Settings Downloads](docs/screenshots/battleworld-settings.png) | **Settings → Downloads** — Prism multi-connection engine (up to 32 parallel connections) |

### What Came From Each Universe
- **Download Engine Universe (`libprismdl.dll`)** — *from [`FortoGraphy/prism-download-manager`](https://github.com/FortoGraphy/prism-download-manager) (MIT License, © 2026 Jan Sechovec & Prism contributors)*:
  - Unified Rust C-ABI plugin wrapping **`prism-engine v1.4.4`** + **`prism-torrent v1.4.4`** (`librqbit 9.1.0`):
    - **HTTP(S) / Debrid:** Up to **32 parallel connections** (default `8`), dynamic midpoint work-stealing, sparse NTFS `.prismpart` writes, `If-Range`/`ETag` crash-safe resume, adaptive `429`/`503`/`403` throttling.
    - **BitTorrent / Magnet / `p2p://` / `.torrent`:** Internal background downloads (independent of the player) with automatic DHT-port-conflict fallback and public tracker injection when a `p2p://` URI lacks trackers.
    - **HLS (`.m3u8`) / DASH (`.mpd`):** Parallel segment downloading via `engine.start_media(...)` (supports master playlists, nested/absolute paths, query-string auth tokens, custom headers, and fMP4 `EXT-X-MAP`).
    - **Graceful Fallback:** Falls back to built-in `libcurl` HTTP worker if `libprismdl.dll` is absent.
- **Download UI & UX Universe** — *ported from [`stremio-origin/android-phone`](https://github.com/stremio-origin/android-phone)*:
  - Top-bar **Downloads** tab showing live progress, **speed**, **active connections (`N conn`)**, **ETA**, **file size**, used/free disk space, Explorer-friendly filenames, **Open Folder / Change Folder / Clear Finished**, and **Play / Pause / Resume / Retry / Folder / Cancel / Delete**.
  - First-download location prompt (`<installed_dir>\downloads` or custom folder via `IFileOpenDialog`), `GetDiskFreeSpaceExA` disk-space check, `< 100 MB` sanity retry prompt, completion chime, and `SetThreadExecutionState` sleep prevention while downloading.
  - **Movie Download** opens source picker; **Series** downloads per episode via long-press; **Streams long-press** includes **Download** + **`Copy Link`**; **Video Player** includes a **Download** button for the currently playing source; custom downward-arrow SVG icon (`assets/download.svg`).
- **Clean Sources, Debrid & Subtitles Universe** — *from [`slvjtr1/webos2`](https://github.com/slvjtr1/webos2)*:
  - Clean / Super Clean source filtering, `"I use debrid"` mode, subtitle mark & Arabic diacritics cleaning, Outline Off, Drop Shadow, and buffering/input-reset fixes.
- **Playback & Windows 11 Desktop Universe** — *from [`stremio-origin/webos`](https://github.com/stremio-origin/webos) & `nuvio-native-win11`*:
  - Native C / SDL2 / ANGLE **OpenGL ES 3.0** renderer with hybrid-GPU adapter exports, constant VSync pacing, internal `libmpv` player (`Auto (Copy)` / `CUDA Copy` / `Software`), custom circular pointer, and `libsbprev.dll` seek previews.
- **Torrents Streaming Universe (`libsbengine.dll`)** — *from `nuvio-engine` + `libtorrent 2.0.12`*:
  - Instant P2P streaming inside the player + LAN Cast receiver with 4-digit pairing code.

### Verification
- Verified manually on Windows 11 and with **`pytest`** (`tests/test_battleworld_downloads.py` — **18/18 passing**, including **11 HLS/DASH tests**, HTTP multi-range SHA-256 integrity, non-blocking `p2p://` + `magnet:` handling, staged binaries, SVG icon, and credits checks).

---

## Features (Windows 11 Edition)

- **Native C / SDL2 / ANGLE (Direct3D 11) UI:** 60 FPS GPU-accelerated UI with fullscreen launch (`F11` to go to a window and back), and in a window Windows' own title bar and buttons: nothing drawn over the pages.
- **Internal `libmpv` Video Player:** Hardware-accelerated (`d3d11va`) playback rendered directly inside the app with full audio/subtitle track selection, playback speed, aspect ratio, and seek controls.
- **P2P Torrent Streaming (`libsbengine.dll`):** Built-in `nuvio-engine` + `libtorrent 2.0.12` support for playing torrent/magnet streams directly.
- **Seek Previews (`libsbprev.dll`):** Keyframe preview thumbnails when scrubbing supported streams.
- **LAN Cast Receiver:** Discoverable on your local network with 4-digit pairing code support.
- **Desktop Keyboard, Mouse & Clipboard:** Physical keyboard typing (auto-activated in Search), full mouse support across UI and player controls, and `Ctrl+V` / `Shift+Insert` paste.
- **Privacy:** Crash reporting and remote log sharing to upstream developer relays are disabled in this Windows build.

---

## Quick Install (End Users)

1. Download `release/installer.exe`.
2. Run `installer.exe` (no admin rights required; defaults to `%LOCALAPPDATA%\Programs\Stremio Origin`).
3. Launch **Stremio Origin** from the Start Menu or Desktop shortcut.

---

## Building from Source (Windows 11)

### Prerequisites
- **MSYS2 UCRT64** (`C:\msys64\ucrt64`) with `gcc`, `g++`, `SDL2`, `angleproject`, `mpv`, `curl`, `ffmpeg`, `openssl`, `zlib`, `cmake`, `ninja`.
- **Python 3.10+** (native Windows Python).

### Build & Package
```powershell
# 1. Compile stremioorigin.exe and stage all runtime DLLs + assets into build\win\
python win32\build.py

# 2. (Optional) Build standalone compressed installer.exe
python win32\make_installer.py release\installer.exe
```

**Discord** (optional): the build takes `DISCORD_APP_ID`, the Application ID of an application of yours on discord.com/developers (on GitHub: a repository *variable* of that name). Its name is what friends read after "Watching"; upload to its Rich Presence art assets `docs/logo.png` as `logo` and the three pictures of `win32/discord/` under their own names (`playing`, `paused`, `live`). Without it the function is off and Settings has no page for it.

See [HANDOFF_WIN11.md](HANDOFF_WIN11.md) for full technical details, plugin DLL build steps (`libsbprev.dll`, `libsbengine.dll`), and porting notes.

---

## Credits

- **Original Stremio Origin Project & Developer:** [`stremio-origin`](https://github.com/stremio-origin) ([`stremio-origin/webos`](https://github.com/stremio-origin/webos), [`androidtv`](https://github.com/stremio-origin/androidtv), [`tizen`](https://github.com/stremio-origin/tizen), [`android-phone`](https://github.com/stremio-origin/android-phone), [`ios`](https://github.com/stremio-origin/ios)) by [`simussu`](https://ko-fi.com/simussu).
- **Community Fork Features (`webos2`):** [`slvjtr1/webos2`](https://github.com/slvjtr1/webos2) by `slvjtr1` (Clean / Super Clean source filtering, "I use debrid" best-stream mode, subtitle mark & Arabic diacritics cleaning, subtitle drop shadow & outline-off options, faster best-stream start, buffering/seek fixes, and post-playback input reset).
- **Stremio:** [`Stremio`](https://github.com/Stremio) and the Stremio addon ecosystem ([stremio.com](https://www.stremio.com/)).
- **Prism Download Engine (`libprismdl.dll`):** [`FortoGraphy/prism-download-manager`](https://github.com/FortoGraphy/prism-download-manager) — Copyright © 2026 Jan Sechovec and Prism contributors (**MIT License**).
- **Torrents:** [`NuvioMedia/nuvio-engine`](https://github.com/NuvioMedia/nuvio-engine) (GPL-3.0), `libtorrent`, and `librqbit` (Apache-2.0).
- **Media & Rendering:** `libmpv`, `FFmpeg`, `ANGLE`, `SDL2`, `FreeType`, `HarfBuzz`, `FriBidi`, `libass`, `libcurl`, `libwebp`.
- **Assets:** [Interface Sounds](https://kenney.nl/assets/interface-sounds) by Kenney (CC0), [`liquid-glass-react`](https://github.com/rdev/liquid-glass-react) by rdev, and [Twemoji](https://github.com/jdecked/twemoji) flags (CC-BY 4.0).
- **Development Note:** Built with AI-assisted development and verified with both manual testing and automated `pytest` verification.

