# CatPP `v2.5`

A fast, lightweight, single-canvas C++ code editor and runner for Windows. Built from scratch in C++17 using pure Win32 and GDI/GDI+ — zero Electron, zero RichEdit, zero child window chrome overhead.

<p align="center">
  <a href="https://github.com/ARUEXP/CatPP/releases/latest"><img src="https://img.shields.io/github/v/release/ARUEXP/CatPP?style=for-the-badge&color=18181b" alt="Release" /></a>
  <img src="https://img.shields.io/badge/Language-C%2B%2B17-18181b?style=for-the-badge" alt="C++17" />
  <img src="https://img.shields.io/badge/Platform-Windows%20x64-18181b?style=for-the-badge" alt="Windows x64" />
  <img src="https://img.shields.io/badge/License-MIT-18181b?style=for-the-badge" alt="MIT License" />
</p>

## Download & Install

Grab the latest portable release from [Releases](https://github.com/ARUEXP/CatPP/releases/latest):

- **Portable:** Extract `CatPP-v2.5-portable.zip` and run `CatPP.exe`.
- **Install / Update:** Run `install.bat` from the extracted folder (requests admin) to copy only new/changed files (byte-exact `fc /b`) into `C:\Program Files\CatPP`, remove obsolete `ftlc.exe` if present, create Start Menu and taskbar-pin shortcuts, update RustyFiles `dock-pins.json` when seeded, and verify **MinGW-w64** & **CMake** (installing or repairing them via MSYS2 `pacman` / `winget` if missing, missing files, or corrupted). Falls back to User `PATH` when run without admin rights.

## Screenshots

<p align="center">
  <img src="docs/screenshots/dark-modern.png" width="860" alt="CatPP Dark Modern theme editing an OpenGL / CMake C++ project" />
</p>

| Markdown Preview (hover toggle) | SVG Vector Preview (hover toggle) |
| :---: | :---: |
| ![CatPP Markdown Preview](docs/screenshots/markdown-preview.png) | ![CatPP SVG Preview](docs/screenshots/svg-preview.png) |

| SynthWave'84 (built-in glow) | Sublime (dark chrome, light editor) |
| :---: | :---: |
| ![CatPP SynthWave'84](docs/screenshots/synthwave84.png) | ![CatPP Sublime](docs/screenshots/sublime.png) |

| Halo Glow | Light Modern (`CMakeLists.txt`) |
| :---: | :---: |
| ![CatPP Halo Glow](docs/screenshots/halo-glow.png) | ![CatPP Light Modern](docs/screenshots/light-modern.png) |

| Decision Flowchart (`.flc3`) | Settings |
| :---: | :---: |
| ![CatPP Flowchart Canvas](docs/screenshots/flowchart.png) | ![CatPP Settings Panel](docs/screenshots/settings.png) |

## Features

- **Single-Canvas Editor:** Line numbers, code, selection, matching brackets, indent guides, and scrollbars render on one unified Win32 DIB surface with DWM drop shadow and a flush 1px border (borderless when maximized).
- **Smooth Motion:** Hyprland/Neovide-style elastic smear caret, fake smooth scroll easing across the editor, Explorer, Picker, Quick Switch, `OUTPUT`, and `TERMINAL` (glides smoothly even on 4-line wheel notches), font-proportional metrics (`lineHeightPct` `150%`–`200%`, default `165%`), and word wrap enabled by default.
- **Monochrome UI + 16 Themes (10 Groups):** Monochrome chrome with a **Theme dropdown** featuring **live hover preview** (reverts cleanly on `Esc` or outside click) and **side variant submenus** for multi-version groups:
  - **AMOLED**, **One Dark** (`One Dark`, `One Dark Pro`), **Dark Modern** (default), **Halo**, **Light** (VS Code Light Modern), **Monokai** (`Monokai`, `Monokai Pro`, `Monokai AMOLED`), **Sublime** (dark chrome everywhere, light code editor), **Catppuccin** (`Latte`, `Frappé`, `Macchiato`, `Mocha`), **SynthWave'84** (built-in neon glow; `Halo Glow` displays `Built-in`), and **Dracula**.
  - Committing a light theme (**Light** or **Catppuccin Latte**) disables Halo Glow and Film Noise by default.
- **Halo Glow (Optional):** Toggleable in `Settings` (off by default; always active on **SynthWave'84**). Adds soft quarter-res bilinear halation glow around syntax-highlighted code (fixed at `50%`, spilling across line numbers, keeping comments matte), an adjustable `UI Glow` slider (`0%`–`200%`) for subtle ink-only glow on hovered/active UI icons and text (no box glow), and an independent `Film Noise` toggle applied across panels, menus, context menus, and popups (excluding header strips: app topbar, Explorer header, and `OUTPUT`/`TERMINAL` header).
- **Syntax Highlighting, Snippets & Previews:**
  - **Syntax highlighting:** C / C++ (`.c`, `.h`, `.hpp`, `.hxx`, `.hh`, `.cxx`, `.cc`, `.cpp`), Objective-C (`.m`, `.mm`), GLSL / HLSL (`.glsl`, `.vert`, `.frag`, `.geom`, `.comp`, `.tesc`, `.tese`, `.hlsl`, `.hlsli`, `.fx`), CMake (`CMakeLists.txt`, `.cmake`, `.cmake.in` with `@VAR@`), HTML / XML / SVG / plist (`.html`, `.htm`, `.xhtml`, `.xml`, `.svg`, `.plist`, `.plist.in` with `@VAR@`), CSS (`.css`, `.scss`), JavaScript / TypeScript (`.js`, `.mjs`, `.cjs`, `.jsx`, `.ts`, `.tsx`), JSON / JSONC (`.json`, `.jsonc`), Windows Resources (`.rc`, `.rc2`), Python (`.py`), Batch (`.bat`, `.cmd`), PowerShell (`.ps1`), and Markdown (`.md`, `.markdown`).
  - **Language-aware snippets:** Full built-in snippet packs for **C / C++ / Headers** (`.c`, `.h`, `.hpp`, `.cxx`, `.cpp`), **Objective-C** (`.m`, `.mm`), **GLSL**, **HLSL**, **Markdown**, and **SVG** — autocomplete automatically filters to the active file type.
  - **Live Markdown & SVG previewers:** Fast cached GDI/GDI+ previewers with **auto-reload** (on live edits and on disk changes every `~0.5s` when clean) and a **hover-only top-right `Code | Preview` toggle** that stays hidden until you hover the top-right corner. Markdown supports headings, bold/italic/strike, inline code pills, links, fenced syntax-highlighted code blocks, blockquotes, lists, task checkboxes, horizontal rules, and tables; SVG renders shapes, Bezier paths & arcs, linear/radial gradients, transforms, `currentColor`, and text over a checkerboard frame with drag-to-pan and wheel zoom.
  - **Image & `.icns` preview:** Inline in-memory preview for `.ico`, **`.icns`** (PNG chunks + legacy `it32`/`ih32`/`il32`/`is32` PackBits RGB + alpha mask), `.png`, `.jpg`/`.jpeg`, `.bmp`, and `.gif`.
  - Fast guard for binary files and large files (`> 8 MB`).
- **Flowcharts (`.flc1`, `.flc2`, `.flc3`):** Built-in themed `Canvas | Source` viewer with auto-fit zoom, drag-to-pan, and wheel zoom — `.flc1` (process flow, chained `A -> B -> C` edges, DFS cycle-safe back-edge routing), `.flc2` (mind map), and `.flc3` (decision flowchart). Works with Halo Glow.
- **Instant File/Folder Picker & Explorer:**
  - Built-in monochrome **Open File** (`Ctrl+O`) / **Open Folder** (`Ctrl+Shift+O`) / **Save File** (`Ctrl+Shift+S`) modal with customizable pinned quick-jump folders (defaults to `Home`, `Documents`, `Downloads`, `Desktop`, `C:\`; click **Pin** / **Unpin** or right-click a pill to unpin), clickable Explorer-style breadcrumb `Path` bar (pointer cursor on hover, immediate blinking caret on edit), and an in-app Save File name field with overwrite confirmation.
  - Remembers the last opened folder across launches (`lastFolder=`), and **File -> New Session** (`--new-session`) opens a clean blank window with no folder or file restored.
  - Single-click selects a file or subfolder (Save File fills the file name); double-click or **Open** opens a file / enters a folder, and **Open Folder** opens the current or selected directory; entering a folder leaves no row pre-selected (clicking empty list space clears the selection).
  - Crisp pixel-snapped monochrome file-type icons — including dedicated icons for **CMake** (3-facet triangle: `CMakeLists.txt`, `*.cmake`, `CMakePresets.json`, `CMakeCache.txt`, `*.cmake.in`), **GLFW** (window + viewport cross), **GLAD** (diamond loader node), **OpenGL / Shaders** (isometric 3D cube), **Markdown** (`M↓`), **SVG** (Bezier vector curve), **HTML / XML** (`</>`), **CSS** (`#`), **JS** (`JS`), **JSON** (`{}`), **Windows RC** (2×2 grid), **plist / `.plist.in`** (key/value doc), **Objective-C** (`M`), **C / C++ Headers** (`H` / `H+`), **C / C++** (`C` / `C+`), and **`.icns`** (image icon) — clearly separated **selected rows** (full-width bar + crisp `2px` left edge accent bar that dims when Explorer loses focus) vs **moving cursor hover pill** (borderless inset rounded translucent capsule that fades cleanly on `WM_MOUSELEAVE`), smooth-scroll-accurate hit-testing, drag-to-dock left/right, right-click context menus (editor & Explorer), drive-root (`C:\`) support, and crisp pixel-snapped header icons for **New File**, **New Folder**, and **Find Files** (search).
  - Clicking outside the **New File** / **New Folder** / **Rename** input cancels it. While typing or pasting in **New File** / **New Folder**, a calm flickering live preview row (`1.35s` pulse) appears directly inside the target folder (auto-expanded) showing the live name and file-type icon — nothing is created on disk until you press **Enter**.
  - Multi-selection in Explorer (`Ctrl+A`, `Ctrl+Click`, `Shift+Click`, and smart `Ctrl+Shift+Click` to add or remove ranges), plus bulk deletion for files and non-empty folders via `SHFileOperationW` (ancestor-deduped, respecting Windows `NoRecycleFiles`, fixed-drive checks, per-volume `BitBucket\Volume\{GUID}\NukeOnDelete`, and RustyFiles `delete_to_bin`; `Del` obeys the current setting, `Shift+Del` forces permanent delete). Rename handles case-only renames, remaps cached/MRU buffers, selection state, and file language, and shows an error modal on failure.
- **Fast, Lean & Hardened:**
  - Editor surface caching, caret-only dirty-rect idle repaints (`0.00%–3.13%` CPU with Halo Glow + smooth breathing caret), stock `DC_BRUSH`/`DC_PEN` rendering, fixed-point integer halo upsampling (with DWM/PrintWindow `RGB(13,11,12)` colorkey guard), linear `O(N)` batched paste/insert, zero-allocation sorted `constexpr std::wstring_view` keyword/extension tables, RAII `std::unique_ptr<Image>` preview cleanup (copied in-memory so previewed images never stay locked on disk), shared `toUtf8`/`fromUtf8`/`toLowerW` helpers, and `-O3` dead-section stripping (`~2.05 MB` standalone binary).
  - Zero-warning build under `-Wall -Wextra -Wunused -Wshadow -Wformat=2 -Wstrict-aliasing=2 -Wzero-as-null-pointer-constant -Werror`, serialized handle-safe `spawnPiped` + Job Object process-tree cleanup on Stop, `SW_SHOWNORMAL` for compiled GUI executables (OpenGL/GLFW/SDL), UTF-8 carry-safe coalesced pipe wakeups, multi-file async atomic crash recovery under `%LOCALAPPDATA%\CatPP\recovery` (PID-unique temp files, atomic `std::atomic` state, restores silently with `Recovered` title indicator), re-entrancy-safe in-app confirm/alert modals (full `WM_NCHITTEST` / `MA_ACTIVATE` support), unified input editing (`Ctrl+A/C/X/V`, selection, caret) across all text inputs, surrogate-pair-safe Unicode editing, UTF-8 with ANSI (`CP_ACP`) fallback, global hotkeys active even when `OUTPUT`/`TERMINAL` has focus, and `WM_DPICHANGED` / `WM_CAPTURECHANGED` / `WM_SYSKEYDOWN` (`Alt+Up/Down`) handling.
- **Compiler, CMake & Secondary Panel (`OUTPUT` + `TERMINAL`):**
  - `Ctrl+R` or `▶` auto-saves all dirty buffers and builds/runs **CMake** projects (discovers `CMakeLists.txt` up to 10 parent directories, requires `add_executable` or `project(`, prefers `Ninja`, reuses existing `build\CMakeCache.txt` generator) or compiles single files with MinGW `g++.exe` (auto-detected next to `CatPP.exe`, on `PATH`, or in MSYS2/MinGW64 locations; override compiler path and `Compiler flags` in **Settings**, default `-O2` with no forced `-std=...` flag so your compiler's default or chosen standard — e.g. `-std=c++17`, `-std=c++20`, `-std=c++23` — is always respected; relative paths supported). Clickable GCC/MinGW diagnostic lines in `OUTPUT` jump straight to the failing file and line (resolving Ninja `../` paths against `build\`).
  - Live multi-tab `TERMINAL` panel (up to **5** tabs with `+` in the header right edge, and a VS Code-style right-side vertical session sidebar whenever 2+ tabs are open so sessions are never confused with `OUTPUT` / `TERMINAL`; close via `×` or middle-click) with a per-tab auto-detected shell picker pill (**PowerShell 7**, **PowerShell**, **CMD**, **Git Bash**, **MSYS2 MinGW64 / UCRT64 / MSYS2**, **WSL** — shows only installed shells, persisted as `shell=` in `v2_settings.ini`), clean non-TTY bash prompt loop (no `ioctl`/job-control clutter or duplicated command echoes), `cmd /Q`, ANSI CSI/OSC escape stripping, fake smooth scrolling + precision trackpad support, click-and-drag text selection, `Copy` / `Paste` / `Cut` / `Select All` / `Clear` shortcuts and right-click context menu in `TERMINAL` and `OUTPUT` (`Esc` clears selection first), `gen`-safe tab switching/closing, interactive stdin, resizable, and drag-to-dock to Bottom, Top, Left, or Right.

## Keyboard Shortcuts

Choose a preset from **Settings -> Keymap** (default: **CatPP**): **CatPP**, **VSCode**, **NeoVim** (non-trapping shortcut profile), **JetBrains**, **Code Blocks**, **Sublime Text**, **Atom**, or **Brackets**. Menu hints and the `Ctrl+K` shortcuts modal update automatically. The table below lists the default **CatPP** keymap.

| Shortcut | Action |
| :--- | :--- |
| `Ctrl + R` | Compile & Run (or Stop) |
| `Ctrl + J` | Toggle Secondary Panel (`OUTPUT` / `TERMINAL`) |
| `Ctrl + E` / `Ctrl + B` | Toggle File Explorer |
| `Ctrl + N` | New file (in focused Explorer: New File) |
| `Ctrl + Shift + N` | New folder (when a folder is open) |
| `Ctrl + Shift + E` | Reveal in Explorer |
| `F2` (Explorer) | Rename selected file/folder |
| `Ctrl + O` | Open file |
| `Ctrl + Shift + O` | Open folder |
| `Ctrl + S` / `Ctrl + Shift + S` | Save / Save As |
| `Ctrl + ,` | Open Settings |
| `Ctrl + K` | Open Shortcuts modal |
| `Ctrl + T` | Cycle theme (all 16 themes) |
| `Ctrl + F` / `F3` | Find / Next match |
| `Ctrl + H` | Find & Replace (`Tab` switches fields, 1-step Undo) |
| `Ctrl + P` | Quick Switch (MRU & project files) |
| `Ctrl + G` | Go to line |
| `Ctrl + /` | Toggle comment (single or multi-line; `//`, `#`, or `::`) |
| `Ctrl + D` | Duplicate line |
| `Alt + Up / Down` | Move line up / down |
| `Tab` / `Shift + Tab` | Indent / unindent (single or multi-line) |
| `Ctrl + Z` / `Ctrl + Shift + Z` / `Ctrl + Y` | Undo / Redo |
| `Del` / `Shift + Del` (Explorer) | Delete selected item(s) (respects Recycle Bin setting) / Permanent delete |
| `Ctrl + A` / `Ctrl+Click` / `Ctrl+Shift+Click` (Explorer) | Multi-select files/folders (smart range add/remove) |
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
