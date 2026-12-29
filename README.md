# CatPP `v2.2`

A fast, lightweight, single-canvas C++ code editor and runner for Windows. Built from scratch in C++17 using pure Win32 and GDI/GDI+ — zero Electron, zero RichEdit, zero child window chrome overhead.

<p align="center">
  <a href="https://github.com/ARUEXP/CatPP/releases/latest"><img src="https://img.shields.io/github/v/release/ARUEXP/CatPP?style=for-the-badge&color=18181b" alt="Release" /></a>
  <img src="https://img.shields.io/badge/Language-C%2B%2B17-18181b?style=for-the-badge" alt="C++17" />
  <img src="https://img.shields.io/badge/Platform-Windows%20x64-18181b?style=for-the-badge" alt="Windows x64" />
  <img src="https://img.shields.io/badge/License-MIT-18181b?style=for-the-badge" alt="MIT License" />
</p>

## Download & Install

Grab the latest portable release from [Releases](https://github.com/ARUEXP/CatPP/releases/latest):

- **Portable:** Extract `CatPP-v2.2-portable.zip` and run `CatPP.exe`.
- **Install / Update:** Run `install.bat` from the extracted folder (requests admin) to copy only new/changed files (byte-exact `fc /b`) into `C:\Program Files\CatPP`, remove obsolete `ftlc.exe` if present, create Start Menu and taskbar-pin shortcuts, update RustyFiles `dock-pins.json` when seeded, and verify **MinGW-w64** & **CMake** (installing or repairing them via MSYS2 `pacman` / `winget` if missing, missing files, or corrupted). Falls back to User `PATH` when run without admin rights.

## Features

- **Single-Canvas Editor:** Line numbers, code, selection, matching brackets, indent guides, and scrollbars render on one unified Win32 DIB surface with DWM drop shadow and a flush 1px border (borderless when maximized).
- **Smooth Motion:** Hyprland/Neovide-style elastic smear caret, smooth scrolling, font-proportional metrics (`lineHeightPct` `150%`–`200%`, default `165%`), and word wrap enabled by default.
- **Monochrome UI + 4 Themes:** Monochrome chrome with a 4-segment pill switcher for **AMOLED**, **One Dark**, **Dark Modern** (default), and **Halo**.
- **Halo Glow (Optional):** Toggleable in `Settings` (off by default). Adds soft quarter-res bilinear halation glow around syntax-highlighted code (fixed at `50%`, spilling across line numbers, keeping comments matte), an adjustable `UI Glow` slider (`0%`–`200%`) for subtle ink-only glow on hovered/active UI icons and text (no box glow), and an independent `Film Noise` toggle.
- **Syntax Highlighting & Previews:**
  - C / C++ / GLSL / HLSL, Python (`.py`), Batch (`.bat`, `.cmd`), PowerShell (`.ps1`), and Markdown (`.md`).
  - Inline image preview for `.ico`, `.png`, `.jpg`/`.jpeg`, `.bmp`, and `.gif`.
  - Fast guard for binary files and large files (`> 8 MB`).
- **Flowcharts (`.flc1`, `.flc2`, `.flc3`):** Built-in themed `Canvas | Source` viewer with auto-fit zoom, drag-to-pan, and wheel zoom — `.flc1` (process flow, chained `A -> B -> C` edges, DFS cycle-safe back-edge routing), `.flc2` (mind map), and `.flc3` (decision flowchart). Works with Halo Glow.
- **Instant File/Folder Picker & Explorer:**
  - Built-in monochrome **Open File** (`Ctrl+O`) / **Open Folder** (`Ctrl+Shift+O`) / **Save File** (`Ctrl+Shift+S`) modal with full quick-jump folder names (`Home`, `Documents`, `Downloads`, `Desktop`, drives), clickable Explorer-style breadcrumb `Path` bar (pointer cursor on hover, immediate blinking caret on edit), and an in-app Save File name field with overwrite confirmation.
  - Single-click selects a file or subfolder (Save File fills the file name); double-click or **Open** opens a file / enters a folder, and **Open Folder** opens the current or selected directory; entering a folder leaves no row pre-selected (clicking empty list space clears the selection).
  - Monochrome file-type icons, smooth sliding hover pills, drag-to-dock left/right, right-click context menus (editor & Explorer), drive-root (`C:\`) support, and crisp round-cap header icons for **New File**, **New Folder**, and **Find Files**.
  - Clicking outside the inline **New file** / **New folder** / **Rename** input cancels it.
  - Recursive deletion for files and non-empty folders via `SHFileOperationW`, respecting Windows policy (`NoRecycleFiles`), fixed-drive checks, per-volume `BitBucket\Volume\{GUID}\NukeOnDelete`, and RustyFiles `delete_to_bin` (`Del` obeys the current setting; `Shift+Del` forces permanent delete). Rename handles case-only renames, remaps cached/MRU buffers and file language, and shows an error modal on failure.
- **Fast, Lean & Hardened:**
  - Editor surface caching, caret-only dirty-rect idle repaints (`0.00%–3.13%` CPU with Halo Glow + smooth breathing caret), stock `DC_BRUSH`/`DC_PEN` rendering, fixed-point integer halo upsampling, linear `O(N)` batched paste/insert, and `-O3` dead-section stripping (`~1.75 MB` standalone binary).
  - Zero-warning build under `-Wall -Wextra -Wunused -Wshadow -Wformat=2 -Werror`, Job Object process-tree cleanup on Stop, `SW_SHOWNORMAL` for compiled GUI executables (OpenGL/GLFW/SDL), coalesced pipe wakeups, multi-file async crash recovery under `%LOCALAPPDATA%\CatPP\recovery` (keeps remaining dirty slots when saving/discarding one file, restores silently with `Recovered` title indicator), in-app confirm/alert modals (full `WM_NCHITTEST` / `MA_ACTIVATE` support), unified input editing (`Ctrl+A/C/X/V`, selection, caret) across all text inputs, surrogate-pair-safe Unicode editing, UTF-8 with ANSI (`CP_ACP`) fallback, global hotkeys active even when `OUTPUT`/`TERMINAL` has focus, and `WM_DPICHANGED` / `WM_CAPTURECHANGED` / `WM_SYSKEYDOWN` (`Alt+Up/Down`) handling.
- **Compiler, CMake & Secondary Panel (`OUTPUT` + `TERMINAL`):**
  - `Ctrl+R` or `▶` auto-saves all dirty buffers and builds/runs **CMake** projects (discovers `CMakeLists.txt` up to 10 parent directories, requires `add_executable` or `project(`, prefers `Ninja`, reuses existing `build\CMakeCache.txt` generator) or compiles single files with MinGW `g++.exe` (auto-detected next to `CatPP.exe`, on `PATH`, or in MSYS2/MinGW64 locations; override compiler path and `Compiler flags` in **Settings**, default `-std=c++17 -O2`, relative paths supported). Clickable GCC/MinGW diagnostic lines in `OUTPUT` jump straight to the failing file and line (resolving Ninja `../` paths against `build\`).
  - Live `TERMINAL` tab (`pwsh.exe` → `powershell.exe` → `%ComSpec%`), interactive stdin (separated cleanly from stdout), resizable, and drag-to-dock to Bottom, Top, Left, or Right.

## Keyboard Shortcuts

Press `Ctrl+K` inside CatPP to view the built-in shortcuts modal.

| Shortcut | Action |
| :--- | :--- |
| `Ctrl + R` | Compile & Run (or Stop) |
| `Ctrl + J` | Toggle Secondary Panel (`OUTPUT` / `TERMINAL`) |
| `Ctrl + E` / `Ctrl + B` | Toggle File Explorer |
| `Ctrl + N` | New file |
| `Ctrl + O` | Open file |
| `Ctrl + Shift + O` | Open folder |
| `Ctrl + S` / `Ctrl + Shift + S` | Save / Save As |
| `Ctrl + ,` | Open Settings |
| `Ctrl + K` | Open Shortcuts modal |
| `Ctrl + T` | Cycle theme (`AMOLED` → `One Dark` → `Dark Modern` → `Halo`) |
| `Ctrl + F` / `F3` | Find / Next match |
| `Ctrl + H` | Find & Replace (`Tab` switches fields, 1-step Undo) |
| `Ctrl + P` | Quick Switch (MRU & project files) |
| `Ctrl + G` | Go to line |
| `Ctrl + /` | Toggle comment (single or multi-line; `//`, `#`, or `::`) |
| `Ctrl + D` | Duplicate line |
| `Alt + Up / Down` | Move line up / down |
| `Tab` / `Shift + Tab` | Indent / unindent (single or multi-line) |
| `Ctrl + Z` / `Ctrl + Shift + Z` / `Ctrl + Y` | Undo / Redo |
| `Del` / `Shift + Del` (Explorer) | Delete (respects Recycle Bin setting) / Permanent delete |
| `Ctrl + +` / `-` / `0` (or `Ctrl + Wheel`) | Zoom in / out / reset |

Settings are persisted to `%LOCALAPPDATA%\CatPP\v2_settings.ini`.

## Building from Source

Requires Windows 10/11 (x64) and MinGW-w64 `g++` + `windres` (default `C:\msys64\mingw64\bin\g++.exe`, or override via `gpp_path.txt`).

```cmd
git clone https://github.com/ARUEXP/CatPP.git
cd CatPP
build.bat release
```

`build.bat` builds directly to `release\CatPP.exe` (no duplicate exe at repo root). `build.bat release` also copies `LICENSE` into `release\`, and `build.bat res` rebuilds `app.o` from `app.rc`.

> **Note:** Runtime compiling uses MinGW-w64 `g++.exe` (not bundled in the repo). Install MSYS2 MinGW64 (`C:\msys64\mingw64\bin\g++.exe`), place `g++.exe` on `PATH`, or point **Settings -> Compiler** to your toolchain.

## Portable Folder Layout

```text
release/
├── CatPP.exe     # Standalone single-canvas editor (embedded Google Sans Code font)
├── install.bat   # Optional Program Files installer / updater + MinGW/CMake setup + dock pin
└── LICENSE       # MIT License
```

## License

MIT © 2026 Ardhendu (ARUEXP). See [LICENSE](LICENSE).
