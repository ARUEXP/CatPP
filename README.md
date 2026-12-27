# 🐾 CatPP `v1.2`

<p align="center">
  <strong>A blazing-fast, lightweight, pixel-perfect C++ Runner and Code Editor for Windows.</strong><br>
  Built from scratch in pure C++ using the native Win32 API and GDI+ — zero Electron bloat, zero web runtime overhead.
</p>

<p align="center">
  <img src="https://img.shields.io/badge/Version-1.2-blue?style=for-the-badge" alt="Version 1.2" />
  <a href="https://github.com/ARUEXP/CatPP/releases/latest"><img src="https://img.shields.io/github/v/release/ARUEXP/CatPP?style=for-the-badge&color=blue" alt="Release" /></a>
  <img src="https://img.shields.io/badge/Language-C%2B%2B17-00599C?style=for-the-badge&logo=c%2B%2B&logoColor=white" alt="C++17" />
  <img src="https://img.shields.io/badge/Platform-Windows%20x64-0078D6?style=for-the-badge&logo=windows&logoColor=white" alt="Windows" />
  <img src="https://img.shields.io/badge/Framework-Win32%20%7C%20GDI%2B-5C2D91?style=for-the-badge" alt="Win32 & GDI+" />
  <img src="https://img.shields.io/badge/License-MIT-success?style=for-the-badge" alt="License" />
</p>

<p align="center">
  <a href="https://github.com/ARUEXP/CatPP/releases/latest/download/CatPP-Setup.exe">
    <img src="https://img.shields.io/badge/%E2%AC%87%EF%B8%8F_Download-CatPP--Setup.exe_(All--in--One)-brightgreen?style=for-the-badge" alt="Download CatPP-Setup.exe" />
  </a>
</p>

---

## ✨ Overview

**CatPP** is a standalone, high-performance C++ code editor and instant runner designed for Windows developers who value raw speed, minimalist aesthetics, and distraction-free programming.

Unlike modern editors that run on gigabytes of RAM and heavy JavaScript runtimes, CatPP is engineered in over **8,000+ lines of hand-crafted Win32 and GDI+ C++**. It launches in milliseconds, maintains an ultra-low memory footprint, and provides an end-to-end environment to write, compile, debug, and run C++ code immediately.

---

## 🚀 Key Features

### ⚡ Pure Native Windows Speed
- **Sub-second startup**: Zero Electron, zero WebView2, zero Chromium baggage.
- **Tiny footprint**: Operates on a fraction of the RAM consumed by typical modern IDEs.
- **Responsive rendering**: High-refresh paced animation loop driven by `QueryPerformanceCounter` (QPC).

### 🎨 Modern Frameless Aesthetic
- **Windows-style frameless chrome**: Custom vector square window controls (Close, Maximize/Restore, Minimize) with hover highlights and no border when maximized.
- **Multi-Theme Engine**: Seamlessly cycle between themes (`Ctrl+T`):
  - 🌌 **Amoled**: Pure OLED pitch black for ultra-focus.
  - 🌘 **One Dark Pro**: Subtle, balanced dark mode with rich syntax contrast.
- **Hand-crafted Custom Scrollbars**: Custom-rendered track and thumb with hover glow, drag hysteresis, and smooth easing — eliminating clunky default OS scrollbars.
- **Embedded Typography**: Bundled high-legibility fonts embedded as binary Windows resources (*Google Sans Code* Regular & Italic, *Space Grotesk*).

### 📝 Smart C++ Code Editor
- **RichEdit + TOM Core**: Powered by Win32 RichEdit and the Text Object Model (`ITextDocument`) for flicker-free, undo-safe text manipulation.
- **Real-Time Syntax Highlighting**: Colorizes keywords, types, control flow, strings, comments, preprocessor directives, and numbers.
- **Smooth Caret**: Custom gliding caret with smooth fade, classic blink, or solid styles.
- **IntelliSense & Snippets**: Autocomplete overlay with C++ snippets (`class`, `struct`, `template`, `for`, `switch`, etc.) and buffer symbol completion.
- **Smart Structural Indentation & Auto-Format**: Context-aware C++ indentation for snippets, `switch`/`case`, `class` access specifiers, and braces, plus automatic formatting on **Run** and **Paste** (`Ctrl+Shift+F` anytime).
- **Quick Commenting**: One-touch line and block commenting (`Ctrl+/`).
- **Line Gutter**: Dedicated line numbering gutter synced with smooth editor scrolling and optional active-line highlight.

### ⚙️ Integrated Compiler, Settings & Process Runner
- **One-Click Run (`Ctrl+R`)**: Auto-formats and invokes MinGW GCC/G++ to compile and execute your C++ source in a single keystroke.
- **On-Demand Syntax Check (`Ctrl+B`)**: Fast manual `g++ -fsyntax-only` check with zero background lag while typing.
- **Settings Menu (`Ctrl+,`)**: Clean 3-tab settings dialog (**Appearance**, **Editor**, **Compiler**) persisted to `%LOCALAPPDATA%\CatPP\settings.ini`.
- **Interactive Console Output**: Live dual-pane view with a draggable splitter, toggleable output pane (`Ctrl+J`), real-time streamed stdout/stderr pipes, and interactive `stdin` support.
- **Diagnostic Jump-to-Error**: **Double-click any compiler error** in the output console to jump the editor cursor directly to the exact line and column!
- **Asynchronous Execution**: Compilation and target process execution run in dedicated child threads/pipes, keeping the UI silky smooth at all times.

### 📂 Built-in File Explorer & Tooling
- **Project Tree Navigator (`Ctrl+E`)**: Collapsible sidebar with directory tree browsing and custom-vector SVG file/folder icons.
- **Inline Find & Replace (`Ctrl+F`, `Ctrl+H`, `F3` / `Shift+F3`)**: Floating compact bar for finding and replacing occurrences with wrap-around navigation.
- **Go to Line (`Ctrl+G`)**: Jump directly to any line number.
- **Drag & Drop**: Drag any `.cpp` file or project folder straight into the window to open.
- **Native-Look Modals**: No dated Windows 95 message boxes — custom styled dialogs matching the active editor theme.

---

## ⌨️ Keyboard Shortcuts

| Shortcut | Description |
| :--- | :--- |
| `Ctrl + R` | **Compile & Run** active file (auto-formats C++ first) |
| `Ctrl + B` | Toggle **File Explorer** (same as `Ctrl + E`) |
| `Ctrl + Shift + R` | **Manual Syntax Check** (`g++ -fsyntax-only`) |
| `Ctrl + ,` | Open **Settings** dialog |
| `Ctrl + S` | **Save** file |
| `Ctrl + Shift + S` | **Save As** |
| `Ctrl + O` | **Open** C++ file |
| `Ctrl + N` | **New** file buffer |
| `Alt + N` | **New session** — fresh window, current one untouched |
| `Ctrl + E` | Toggle **File Explorer** sidebar |
| `Ctrl + J` | Toggle **Output** pane |
| `Ctrl + L` | **Clear** output console |
| `Ctrl + T` | Cycle **Theme** (Amoled → One Dark) |
| `Ctrl + F` | **Find** in file |
| `Ctrl + Shift + F` | **Find & Replace** |
| `F3` / `Shift + F3` | Find **Next / Previous** |
| `Ctrl + Shift + M` | Toggle **Markdown preview** (`.md`) |
| `Ctrl + G` | **Go to Line** |
| `Alt + Shift + F` | **Format** C++ code |
| `Ctrl + /` | Toggle **Comment** on line or selection |
| `Ctrl + D` | **Duplicate** line or selection |
| `Del` | **Delete** current line |
| `Alt + Up / Down` | **Move** line(s) up or down |
| `Ctrl + Enter` | Insert **blank line** below (or above with `Shift`) |
| `Ctrl + Z` | **Undo** |
| `Ctrl + Y` / `Ctrl + Shift + Z` | **Redo** |
| `Tab` / `Shift + Tab` | **Indent / Outdent** selection |
| `Ctrl + +` / `Ctrl + -` | **Zoom In / Out** (or `Ctrl + MouseWheel`) |
| `Ctrl + 0` | Reset **Zoom** to default |
| `Ctrl + K` | Open **Shortcuts Reference** dialog |
| `Ctrl + Left / Right` | Jump to **start / end** of line |
| `Ctrl + Home / End` | Jump to **top / bottom** of document |

---

## 🛠️ Architecture & Under the Hood

CatPP is architected around Windows system APIs for maximum control over layout and rendering:

```
┌────────────────────────────────────────────────────────┐
│                   CatPP Main Window                    │
├────────────────────────────────────────────────────────┤
│  Top Bar (Windows Caption Buttons + Title + Run)       │
├───────────────┬────────────────────┬───────────────────┤
│ File Explorer │    Code Editor     │   Console Output  │
│  (Vector Tree │ (RichEdit 4.1 TOM  │  (Live Pipe Async │
│   & SVG Icons)│ + Custom Gutter)   │  Stdin / Stdout)  │
└───────────────┴────────────────────┴───────────────────┘
```

- **Win32 API (`user32`, `gdi32`, `dwmapi`)**: Custom frameless windowing with DWM desktop composition and multi-DPI awareness (`WM_DPICHANGED`).
- **GDI+ (`gdiplus`)**: High-quality vector antialiasing, custom SVG icon rendering, and color blending.
- **RichEdit & TOM (`ITextDocument`)**: Bypasses the standard edit control limits, utilizing COM Text Object Model interfaces to perform non-destructive lexical coloring and formatting.
- **Inter-Process Pipes (`CreatePipe`, `CreateProcessW`)**: Bidirectional streaming of process pipes enables real-time terminal I/O without blocking the message loop.

---

## 📦 Building from Source

### Prerequisites
- **OS**: Windows 10 or 11 (64-bit)
- **Compiler**: MinGW-w64 (GCC/G++ with C++17 support)
  - Recommended via [MSYS2](https://www.msys2.org/) (`pacman -S mingw-w64-x86_64-gcc`)
  - Or any standard MinGW distribution (e.g., WinLibs)

### Quick Build
1. Clone this repository:
   ```bash
   git clone https://github.com/ARUEXP/CatPP.git
   cd CatPP
   ```

2. Compile using the included automated build script:
   ```cmd
   build.bat
   ```
   > **Note:** If your `g++.exe` is not installed at the default `C:\msys64\mingw64\bin\g++.exe`, create a `gpp_path.txt` file containing the full path to your `g++.exe` (e.g., `D:\MinGW\bin\g++.exe`).

3. Run the executable:
   ```cmd
   CatPP.exe
   ```

---

## 📁 Repository Structure

```
CatPP/
├── compiler/
│   └── mingw.zip        # Bundled MinGW toolchain - a separate dependency file,
│                        # extracted in the background on first run
├── icons/               # Hand-crafted vector SVG interface icons
│   ├── folder.svg
│   ├── run.svg
│   ├── search.svg
│   ├── file-saved.svg
│   └── ...
├── app.rc               # Windows resource script (fonts, icons, SVGs, busybox)
├── build.bat            # Automated build and resource compiler script
├── GoogleSansCode-*.ttf # Embedded editor typography
├── logo.ico             # Application window icon
├── main.cpp             # Complete application implementation (Win32/GDI+)
├── svg_res_table.inc    # SVG resource mapping definitions
├── .gitignore           # Git ignore rules for build artifacts
├── LICENSE              # MIT License
└── README.md            # Project documentation
```

---

## 📄 License

This project is licensed under the [MIT License](LICENSE) &copy; 2026 Ardhendu (ARUEXP).
Feel free to use, modify, and distribute as you see fit.

---

<p align="center">
  Crafted with ❤️ and pure C++
</p>

## What's new in this build (Round 6)

- **Bundled MinGW compiler, kept out of the exe** — the full C++ toolchain
  (g++ 16.2.0, ~300 MB unpacked) ships as the separate file
  `CatPP\\compiler\\mingw.zip`, so `CatPP.exe` stays tiny (~2.7 MB) and the
  window opens instantly. On first run with no compiler configured the bundle
  extracts to `%LOCALAPPDATA%\\CatPP\\mingw64` on a background thread — the
  UI is up immediately, and Run waits for the compiler (a few seconds on real
  Windows) before compiling. No MSYS2/MinGW install, no paths to configure.
- **Output pane toggler** — new button immediately left of Run shows/hides the
  output pane (also `J` / `Ctrl+J`).
- **Auto-hide output** — the pane hides after 3 s of inactivity; the timeout is
  editable in *Settings → General → Hide Timeout* and persists to `settings.ini`.
  Hovering the pane pauses the clock.
- **Output panel first line** now aligns with the first line of code (no gap).
- **Window shadow** re-enabled for the frameless window and all popups.

### Rebuilding from source

`build.bat` compiles everything. `windres` reads `busybox64.exe` from this
folder (still embedded in shipped builds as resource **111** — extract it from
a built `CatPP.exe` with any resource editor, e.g. Resource Hacker, if you are
starting from the download zip). The compiler bundle `mingw.zip` is a plain
file under `compiler/` and is only needed at first run of the app, not to
build. Then run `build.bat`.


## Round 11 -- rounded logo, complete border, crisp icons, file-type icons

- **Rounded logo** -- the corners of `logo.ico` are clipped with a transparent radius,
  so the cat tile reads as a rounded app icon everywhere (taskbar, Alt-Tab, Explorer).
- **Complete window border** -- Windows 11's DWM border omits the top edge of
  borderless popups; the main window now paints its own 1px themed frame in
  `WM_NCPAINT`, dialog borders sit crisply on the window edge, and every DWM
  border colour follows the theme border colour.
- **Crisp DPI icons** -- SVG icons are rasterised at 4x with a minimum device stroke
  and bicubic-downscaled (cached), so the Run/toggle/file glyphs stay bold and
  smooth at any display scaling.
- **File-type icons** -- the Open / Open Folder / Save dialogs and the Explorer tree
  now show a filled folder icon (up-arrow for `..`) and coloured document icons for
  `.cpp`, `.h`, `.hlsl`, `.glsl`, `.txt` and `.md`, with a generic document fallback.
- **DPI fallback** -- processes on pre-Windows-10 systems now call `SetProcessDPIAware`
  when `SetProcessDpiAwarenessContext` is unavailable.

## Round 12 -- flowcharts (.floc) and mac-style window buttons
- **Flowchart editor** -- open any `.floc` file (or press `Ctrl+Alt+N`) to edit a
  visual flowchart on a canvas: Terminator, Input/Output, Process and Decision
  shapes from the top palette, drag to move, drag from side ports to link,
  double-click a shape to edit its label. Charts save as a small text format
  (`floc1`) and reopen exactly as left.
- **Flowchart runner** -- the Run button (or `Ctrl+R`) executes the chart step by
  step with a glowing current shape: INPUT shapes prompt in the output pane
  (type the answer, press Enter; Esc stops), PROCESS shapes evaluate expressions
  (`Total = Score1 + Score2`, `+=`, `++`, comparisons, string concatenation),
  DECISION shapes branch on Yes/No edges, OUTPUT shapes print text. `Ctrl+Shift+R`
  runs the chart checker, which reports missing START/END or dead ends.
- **mac-style traffic lights** -- the close / minimize / maximize buttons are now
  round red/yellow/green discs with hover glyphs, matching the frameless window.
- **Polish** -- shape labels auto-fit their shape, the output pane stays open
  while a flowchart waits for input, and the palette never overlaps its
  Delete/Fit buttons in a narrowed window.

## Round 13 -- native file dialogs and Explorer integration
- **Native Open/Save/Folder dialogs** -- the built-in custom file picker is gone.
  Open File, Open Folder and Save As now use the standard Windows Explorer
  dialogs (IFileDialog with a classic-dialog fallback), which removes a whole
  class of picking bugs. Open and Open Folder always start in your Documents
  folder; Save As starts in the current file's folder.
- **'Open with CatPP'** -- CatPP registers itself in the Explorer right-click
  menu for files, folders, folder backgrounds and drives (standard shell
  verbs, so it also appears in other explorers such as RustyFiles), plus a
  `.floc` file association so double-clicking a flowchart opens CatPP. It
  re-registers on every launch, so moving CatPP.exe keeps it working. Turn it
  off in Settings -> General -> Explorer Menu. On Windows 11 the entry sits
  under 'Show more options', same as VS Code's.
- **Command line** -- `CatPP.exe file.cpp folder` (any mix, any count): folders
  open in the Explorer panel, files open as documents.

Round 14 (2026-12-26) - smoothness + plain errors:
- Output slide: fixed 180 ms ease-out; the editor/output controls stay parked
  at their fully-open layout and are window-region clipped to the morphing
  card rects, so a slide costs one RichEdit reflow at each end instead of a
  full rewrap + full repaint every frame. Slide repaints are also clipped to
  the cards' union rect.
- Output toggler (top bar, left of Run; also Ctrl+J) now switches BEHAVIOUR:
  hidden -> opens PINNED (stays open, never auto slide-outs; a dot appears
  under the icon). Open + pinned -> closes and returns to normal. Open +
  unpinned -> pins it open in place. Runs still reveal the pane unpinned, so
  the normal auto-hide slide applies after them. New persisted outPinned
  setting in settings.ini.
- Compiler errors in plain English: a "What's wrong:" summary now heads the
  error output - one straight sentence per diagnostic with its line/column,
  e.g. "Line 4 (column 5): missing ';' before 'cout'", "'missingThing' is not
  declared yet", "a value is missing here". Covers missing punctuation
  (; & * ) } ] ...), undeclared names (with an <iostream> hint for
  cout/cin/endl), type mismatches, bad calls/operators, unterminated
  strings/comments, linker undefined references, and common warnings.
  The raw g++ output follows under "Full details:" (unchanged, still
  click-to-jump), and the plain summary lines are click-to-jump too.
  Successful compiles with warnings print a plain "Compiled with warnings"
  block (unless Clear Output on Run is on), and the Ctrl+Shift+R syntax
  check uses the same explanations.
- Typing smoothness: the debounced re-lex no longer fires mid-burst. The
  viewport recolor used to force a full synchronous re-lex whenever the view
  scrolled during typing (the caret hitch); it now defers to the idle pass
  (~350 ms after the last keystroke), and the re-lex timer re-arms while
  keystrokes are still fresh. Colors catch up on the next pause; typed text
  itself is never delayed or altered.

Round 15 - single-file installer (CatPP-Setup.exe)
---------------------------------------------------
Distribution is now one shareable file instead of the portable zip:
CatPP-Setup.exe (contains CatPP, the MinGW compiler zip and busybox).
Running it (per-user, no admin needed) installs to
%LOCALAPPDATA%\Programs\CatPP and sets everything up:
- files: CatPP.exe + compiler\mingw.zip, with the compiler pre-extracted
  to %LOCALAPPDATA%\CatPP\mingw64 (the same place the app unpacks it on
  first run), so compiling works immediately;
- shortcuts in the Start Menu (CatPP, Uninstall CatPP) and a taskbar pin
  (the RustyFiles Dock mirrors taskbar pins; when RustyFiles has its own
  seeded dock-pins.json the pin is added there directly instead);
- Explorer "Open with CatPP" context-menu entries (file, folder,
  folder background, drive) - the same registrations the app makes;
- CatPP as the default opener for .cpp, .h, .hpp, .glsl and .hlsl
  (previous defaults are backed up and restored by the uninstaller).
Re-running the installer to update skips whatever is already in place
(existing install detected by version; payloads compared by size;
compiler extraction, shortcuts, registry defaults and the dock pin are
each checked before writing, so nothing is ever duplicated).
Options: /silent (no window, log written to %TEMP%\CatPP-Setup.log),
/uninstall (removes everything and restores the previous default apps;
your CatPP settings are kept). Also registered in Windows "Apps" settings
so it can be removed from there too.
Note: on Windows 11 24H2 and newer, the system may ask once to confirm
CatPP on the first double-click of a source file - that prompt is the
operating system's new default-app protection; click CatPP and it sticks.
