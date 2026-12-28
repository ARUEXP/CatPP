# CatPP `v2.0`

A fast, lightweight, single-canvas C++ code editor and runner for Windows. Built from scratch in C++17 using pure Win32 and GDI/GDI+ — zero Electron, zero RichEdit, zero child window chrome overhead.

<p align="center">
  <a href="https://github.com/ARUEXP/CatPP/releases/latest"><img src="https://img.shields.io/github/v/release/ARUEXP/CatPP?style=for-the-badge&color=18181b" alt="Release" /></a>
  <img src="https://img.shields.io/badge/Language-C%2B%2B17-18181b?style=for-the-badge" alt="C++17" />
  <img src="https://img.shields.io/badge/Platform-Windows%20x64-18181b?style=for-the-badge" alt="Windows x64" />
  <img src="https://img.shields.io/badge/License-MIT-18181b?style=for-the-badge" alt="MIT License" />
</p>

## Download & Install

Grab the latest portable release from [Releases](https://github.com/ARUEXP/CatPP/releases/latest):

- **Portable:** Extract `CatPP-v2.0-portable.zip` and run `CatPP.exe`.
- **Install / Update:** Run `install.bat` from the extracted folder (requests admin) to copy only new/changed files (SHA-256) into `C:\Program Files\CatPP`, create Start Menu and taskbar-pin shortcuts, and update RustyFiles `dock-pins.json` when seeded.

## Features

- **Single-Canvas Editor:** Line numbers, code, selection, matching brackets, indent guides, and scrollbars render on one unified Win32 DIB surface with DWM drop shadow and a flush 1px border (borderless when maximized).
- **Smooth Motion:** Hyprland/Neovide-style elastic smear caret, smooth scrolling, font-proportional metrics (`lineHeightPct` `150%`–`200%`, default `165%`), and word wrap enabled by default.
- **Monochrome UI + 4 Themes:** Monochrome chrome with a 4-segment pill switcher for **AMOLED**, **One Dark**, **Dark Modern** (default), and **Halo**.
- **Halo Glow (Optional):** Toggleable in `Settings` (off by default). Adds soft quarter-res bilinear halation glow around syntax-highlighted code (fixed at `50%`, spilling across line numbers, keeping comments matte), an adjustable `UI Glow` slider (`0%`–`200%`) for subtle ink-only glow on hovered/active UI icons and text (no box glow), and an independent `Film Noise` toggle.
- **Syntax Highlighting & Previews:**
  - C / C++ / GLSL / HLSL, Python (`.py`), Batch (`.bat`, `.cmd`), PowerShell (`.ps1`), and Markdown (`.md`).
  - Inline image preview for `.ico`, `.png`, `.jpg`/`.jpeg`, `.bmp`, and `.gif`.
  - Fast guard for binary files and large files (`> 8 MB`).
- **Flowcharts (`.flc1`, `.flc2`, `.flc3`):** Built-in themed `Canvas | Source` viewer with auto-fit zoom, drag-to-pan, and wheel zoom — `.flc1` (process flow), `.flc2` (mind map), and `.flc3` (decision flowchart). Works with Halo Glow.
- **Instant File/Folder Picker & Explorer:**
  - Built-in monochrome **Open File** (`Ctrl+O`) / **Open Folder** (`Ctrl+Shift+O`) modal with full quick-jump folder names (`Home`, `Documents`, `Downloads`, `Desktop`, drives), clickable Explorer-style breadcrumb `Path` bar (pointer cursor on hover, immediate blinking caret on edit), and an **Open System Explorer** fallback to COM `IFileOpenDialog` / `IFileSaveDialog` (RustyFiles-compatible).
  - Single-clicking a subfolder selects and opens it on **Open Folder**; entering a folder leaves no row pre-selected so **Open Folder** falls back to the current directory (clicking empty list space clears the selection).
  - Monochrome file-type icons, smooth sliding hover pills, drag-to-dock left/right, right-click context menus (editor & Explorer), drive-root (`C:\`) support, and crisp round-cap header icons for **New File**, **New Folder**, and **Find Files**.
  - Clicking outside the inline **New file** / **New folder** / **Rename** input cancels it.
- **Fast, Lean & Hardened:**
  - Editor surface caching, caret-only dirty-rect idle repaints (`0.00%–3.13%` CPU with Halo Glow + smooth breathing caret), stock `DC_BRUSH`/`DC_PEN` rendering, fixed-point integer halo upsampling, and `-O3` dead-section stripping (`~2.3 MB` standalone binary after removing unused embedded fonts).
  - Zero-warning build under `-Wall -Wextra -Wshadow -Wformat=2 -Werror`, race-free compile/run thread tracking, save write verification + Save As language refresh, UTF-8 with ANSI (`CP_ACP`) fallback, global hotkeys active even when `OUTPUT`/`TERMINAL` has focus, and `WM_DPICHANGED` / `WM_CAPTURECHANGED` / focus-caret handling.
- **Compiler & Secondary Panel (`OUTPUT` + `TERMINAL`):**
  - `Ctrl+R` or `▶` compiles and runs with bundled `ftlc.exe` (or MinGW `g++.exe` fallback configured in `Settings -> Compiler`, relative paths supported).
  - Live `TERMINAL` tab (`pwsh.exe` → `powershell.exe` → `%ComSpec%`), interactive stdin, resizable, and drag-to-dock to Bottom, Top, Left, or Right.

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
| `Ctrl + G` | Go to line |
| `Ctrl + /` | Toggle comment (`//`, `#`, or `::`) |
| `Ctrl + D` | Duplicate line |
| `Alt + Up / Down` | Move line up / down |
| `Ctrl + Z` / `Ctrl + Y` | Undo / Redo |
| `Ctrl + +` / `-` / `0` | Zoom in / out / reset |

Settings are persisted to `%LOCALAPPDATA%\CatPP\v2_settings.ini`.

## Building from Source

Requires Windows 10/11 (x64) and MinGW-w64 `g++` + `windres` (default `C:\msys64\mingw64\bin\g++.exe`, or override via `gpp_path.txt`).

```cmd
git clone https://github.com/ARUEXP/CatPP.git
cd CatPP
build.bat release
```

`build.bat` builds directly to `release\CatPP.exe` (no duplicate exe at repo root). `build.bat release` also copies `ftlc.exe` and `LICENSE` into `release\`, and `build.bat res` rebuilds `app.o` from `app.rc`. Both `busybox64.exe` and `ftlc.exe` are tracked in the repo root so fresh clones build and stage cleanly with only MinGW-w64 installed.

> **Note:** `ftlc.exe` is only used by CatPP at runtime to compile your C/C++ programs (MinGW `g++.exe` also works as a fallback in **Settings -> Compiler**). `build.bat` itself uses MinGW-w64.

## Portable Folder Layout

```text
release/
├── CatPP.exe     # Standalone single-canvas editor (embedded fonts)
├── ftlc.exe      # Bundled C/C++ compiler (included in release zip)
├── install.bat   # Optional Program Files installer / updater + Start Menu / dock pin
└── LICENSE       # MIT License
```

## License

MIT © 2026 Ardhendu (ARUEXP). See [LICENSE](LICENSE).
