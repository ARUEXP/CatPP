// ---------------------------------------------------------------------------
// Compiler discovery: MinGW g++.exe
// ---------------------------------------------------------------------------
static std::wstring exeDir()
{
    wchar_t buf[MAX_PATH] = {};
    GetModuleFileNameW(NULL, buf, MAX_PATH);
    std::wstring s(buf);
    size_t sl = s.find_last_of(L"\\/");
    return (sl == std::wstring::npos) ? L"." : s.substr(0, sl);
}
static bool fileExists(const std::wstring &p)
{
    DWORD a = GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}
static std::wstring safeGetEnvVar(const wchar_t *name)
{
    DWORD need = GetEnvironmentVariableW(name, NULL, 0);
    if (need == 0) return L"";
    std::wstring buf(need, L'\0');
    DWORD got = GetEnvironmentVariableW(name, &buf[0], need);
    if (got == 0 || got >= need) return L"";
    buf.resize(got);
    return buf;
}
static std::wstring winQuoteArg(std::wstring_view arg)
{
    std::wstring out;
    out.reserve(arg.size() + 4);
    out.push_back(L'"');
    size_t bs = 0;
    for (wchar_t c : arg)
    {
        if (c == L'\\') { bs++; continue; }
        if (c == L'"') { out.append(bs * 2 + 1, L'\\'); out.push_back(L'"'); bs = 0; continue; }
        if (bs) { out.append(bs, L'\\'); bs = 0; }
        out.push_back(c);
    }
    if (bs) out.append(bs * 2, L'\\');
    out.push_back(L'"');
    return out;
}
static std::wstring stripTrailSlash(std::wstring d)
{
    while (d.size() > 3 && (d.back() == L'\\' || d.back() == L'/')) d.pop_back();
    return d;
}
static bool isPathInsideDir(std::wstring_view child, std::wstring_view parent)
{
    if (child.empty() || parent.empty()) return false;
    std::wstring c(child), p(parent);
    for (auto &ch : c) if (ch == L'/') ch = L'\\';
    for (auto &ch : p) if (ch == L'/') ch = L'\\';
    c = stripTrailSlash(std::move(c));
    p = stripTrailSlash(std::move(p));
    if (c.size() < p.size()) return false;
    if (_wcsnicmp(c.c_str(), p.c_str(), p.size()) != 0) return false;
    return c.size() == p.size() || p.back() == L'\\' || c[p.size()] == L'\\';
}
static bool isSafeToken(std::wstring_view s)
{
    if (s.empty() || s[0] == L'-' || s[0] == L'@') return false;
    if (s.find(L"$(") != std::wstring_view::npos || s.find(L"%(") != std::wstring_view::npos) return false;
    for (wchar_t c : s)
        if (c <= 32 || c == L'"' || c == L'\'' || c == L';' || c == L'&' || c == L'|' || c == L'`') return false;
    return true;
}
static bool isSafeUrl(std::wstring_view url, std::wstring_view requiredPrefix)
{
    if (url.size() < requiredPrefix.size() || _wcsnicmp(url.substr(0, requiredPrefix.size()).data(), requiredPrefix.data(), requiredPrefix.size()) != 0)
    {
        if (url.size() < requiredPrefix.size()) return false;
        for (size_t i = 0; i < requiredPrefix.size(); i++)
            if (towlower(url[i]) != towlower(requiredPrefix[i])) return false;
    }
    for (wchar_t c : url)
        if (c <= 32 || c >= 127 || c == L'"' || c == L'\'' || c == L'`' || c == L'<' || c == L'>' || c == L'\\') return false;
    return true;
}
static bool isSafeGlfwTag(std::wstring_view tag)
{
    if (tag.empty() || tag.size() > 64 || tag.find(L"..") != std::wstring_view::npos) return false;
    if (!((tag[0] >= L'0' && tag[0] <= L'9') || (tag[0] >= L'A' && tag[0] <= L'Z') || (tag[0] >= L'a' && tag[0] <= L'z'))) return false;
    for (wchar_t c : tag)
        if (!((c >= L'0' && c <= L'9') || (c >= L'A' && c <= L'Z') || (c >= L'a' && c <= L'z') || c == L'.' || c == L'_' || c == L'-'))
            return false;
    return true;
}
static bool isValidWinName(const std::wstring &nm);
static std::wstring sanitizeProjName(const std::wstring &raw)
{
    std::wstring s;
    for (wchar_t c : raw)
    {
        bool ok = (c >= L'0' && c <= L'9') || (c >= L'A' && c <= L'Z') || (c >= L'a' && c <= L'z') || c == L'_' || c == L'-';
        s.push_back(ok ? c : L'_');
    }
    while (!s.empty() && (s.back() == L'.' || s.back() == L' ')) s.pop_back();
    if (s.empty() || !((s[0] >= L'A' && s[0] <= L'Z') || (s[0] >= L'a' && s[0] <= L'z') || s[0] == L'_'))
        s = L"my_project";
    if (!isValidWinName(s)) s += L"_app";
    return s;
}
static std::wstring systemToolPath(const wchar_t *exeName)
{
    wchar_t sys[MAX_PATH] = {};
    UINT n = GetSystemDirectoryW(sys, MAX_PATH);
    if (n > 0 && n < MAX_PATH)
    {
        std::wstring p = std::wstring(sys) + L"\\" + exeName;
        if (fileExists(p)) return p;
    }
    return exeName;
}
static std::wstring catppDataDir();
static std::wstring localToolsDir();
static std::wstring findCompiler()
{
    std::wstring dir = exeDir(), td = localToolsDir();
    std::vector<std::wstring> cands = {
        dir + L"\\mingw64\\bin\\g++.exe",
        dir + L"\\compiler\\mingw64\\bin\\g++.exe",
        dir + L"\\compiler\\bin\\g++.exe",
        dir + L"\\g++.exe",
        td + L"\\w64devkit\\bin\\g++.exe",
        td + L"\\mingw64\\bin\\g++.exe",
    };
    for (const auto &c : cands)
        if (fileExists(c)) return c;
    wchar_t found[MAX_PATH] = {};
    if (SearchPathW(NULL, L"g++.exe", NULL, MAX_PATH, found, NULL)) return found;
    static const wchar_t *sysCands[] = {
        L"C:\\msys64\\mingw64\\bin\\g++.exe",
        L"C:\\msys64\\ucrt64\\bin\\g++.exe",
        L"C:\\mingw64\\bin\\g++.exe",
        L"C:\\MinGW\\bin\\g++.exe",
    };
    for (const wchar_t *c : sysCands)
        if (fileExists(c)) return c;
    return L"";
}

// ---------------------------------------------------------------------------
// App & Editor state
// ---------------------------------------------------------------------------
static HWND hMain = NULL;
static int gDpi = 96;
static inline int dpx(int px) { return MulDiv(px, gDpi, 96); }
static inline float dpxf(float px) { return px * (gDpi / 96.0f); }
static int gFontPt = 11;
struct Settings
{
    int theme = 2;          // 0=AMOLED, 1=One Dark, 2=Dark Modern
    int fontPt = 11;        // 8..32
    int tabSize = 4;        // 2 or 4
    int lineHeightPct = 165;// 150..200 (default 165)
    int caretStyle = 0;     // 0=Smooth, 1=Classic, 2=Solid
    bool autoClose = true;
    bool lineHl = true;
    bool indentGuides = true;
    bool bracketMatch = true;
    bool wordWrap = true;
    bool haloMode = false;
    bool haloNoise = false;
    bool themeLayout = true;
    int haloUiPct = 100;    // 0..200
    int haloCodePct = 100;  // 0..200
    int keymap = 0;         // 0=CatPP .. 7=Brackets
    int expSide = 0;        // 0=left, 1=right
    int expW = 240;         // logical px
    int secDock = 0;        // 0=bottom, 1=top, 2=left, 3=right
    int secH = 210;         // logical px (top/bottom)
    int secW = 340;         // logical px (left/right)
    std::wstring compiler;  // empty = auto (MinGW g++.exe), supports relative like ./mingw64/bin/g++.exe
    std::wstring compFlags; // empty = default (-O2, compiler default C++ standard)
    std::wstring termShell; // empty = auto (pwsh -> powershell -> cmd -> gitbash -> msys2)
    std::wstring uiFont = L"Google Sans Code";
    std::wstring codeFont = L"Google Sans Code";
    std::wstring termFont = L"Google Sans Code";
    std::wstring lastFolder;
    bool pinnedSet = false;
    std::vector<std::wstring> pinnedDirs;
};
static Settings gSet;
static std::wstring gCompilerPath;
static bool gSettingsOpen = false;
static bool gShortcutsOpen = false;
static RECT gShortcutsRc{};
static bool gCompEditing = false;
static std::wstring gCompEditBuf;
static bool gFlagsEditing = false;
static std::wstring gFlagsEditBuf;
static int gSetHover = -1;
static int gSetSliderDrag = 0; // 0=none, 31=ui glow, 33=code glow
static RECT gSliderRc[2]{};
static int gSetDrop = 0;            // 0=none, 1=theme dropdown, 2=keymap dropdown
static int gSetDropHover = -1;
static int gThemeSubGroup = -1;     // THEME_GROUPS index whose variant submenu is open
static int gThemeSubHover = -1;
static int gThemePreviewBackup = -1;
static std::wstring gFontPreviewBackup;
static RECT gSetDropBtnRc[5]{};     // 0=Theme, 1=Keymap, 2=UI Font, 3=Code Font, 4=Terminal Font
static std::vector<std::wstring> gUiFonts, gCodeFonts;
static RECT gSetDropRc{}, gThemeSubRc{};
static std::vector<std::pair<RECT, int>> gSetDropHits;  // group index or keymap id
static std::vector<std::pair<RECT, int>> gThemeSubHits; // actual theme index
static inline const KeymapDef &KM() { return KEYMAPS[std::clamp(gSet.keymap, 0, kNumKeymaps - 1)]; }
struct SlideBox { float x = 0, y = 0, w = 0, h = 0, r = 0, a = 0; bool init = false; };
static SlideBox gTopLSlide, gExpSlide;
static float gTopRAlpha[5]{}; // stationary hover fade for min, max, close, settings, run
static bool gMouseTrack = false;
// Instant built-in Open / Save / Open Folder modal (all in-app)
struct PickEntry { std::wstring name, path; bool dir = false; };
static bool gPickOpen = false, gPickFolder = false, gPickPathEdit = false, gPickSave = false, gPickFileEdit = false;
static std::wstring gPickDir, gPickPathBuf, gPickFileBuf, gPickSaveResult;
static bool gPickSaveDone = false;
static std::vector<PickEntry> gPickList;
static int gPickScroll = 0, gPickSel = 0, gPickHover = -1, gPickBtnHover = -1;
static double gPickScrollAnim = 0.0;
static int gPickWheelAcc = 0;
static DWORD gPickLastClickTick = 0;
static int gPickLastClickIdx = -1;
static bool gCaretBlinkOn = true;
static double gLastBreathePaint = 0.0;
static uint64_t gEdVer = 1;
static HDC gEdCacheDC = NULL;
static HBITMAP gEdCacheBmp = NULL;
static int gEdCacheW = 0, gEdCacheH = 0;
static HRGN gRowClipRgn = NULL;
struct EdCacheKey
{
    int w = 0, h = 0, el = 0, et = 0, er = 0, eb = 0, dpi = 0, theme = 0, fontPt = 0, lhPct = 0, tabSz = 0;
    int scrollY = 0, scrollX = 0, curR = 0, curC = 0, ancR = 0, ancC = 0, flcType = 0;
    long long fsz = 0;
    uint64_t ver = 0, foldVer = 0;
    bool wordWrap = false, lineHl = false, indentGuides = false, bracketMatch = false;
    bool haloMode = false, haloNoise = false, isBin = false, isImg = false, flcSrc = false, docPrev = false, findOpen = false;
    void *prevImg = NULL;
    int panX = 0, panY = 0, zoomI = 0, mdScroll = 0, haloCodePct = 100;
    std::wstring path, findQ;
    bool operator==(const EdCacheKey &o) const
    {
        return scrollY == o.scrollY && sameExceptScrollY(o);
    }
    bool sameExceptScrollY(const EdCacheKey &o) const
    {
        return w == o.w && h == o.h && el == o.el && et == o.et && er == o.er && eb == o.eb &&
               dpi == o.dpi && theme == o.theme && fontPt == o.fontPt && lhPct == o.lhPct && tabSz == o.tabSz &&
               scrollX == o.scrollX && curR == o.curR && curC == o.curC &&
               ancR == o.ancR && ancC == o.ancC && flcType == o.flcType && fsz == o.fsz && ver == o.ver && foldVer == o.foldVer &&
               wordWrap == o.wordWrap && lineHl == o.lineHl && indentGuides == o.indentGuides &&
               bracketMatch == o.bracketMatch && haloMode == o.haloMode && haloNoise == o.haloNoise &&
               isBin == o.isBin && isImg == o.isImg && flcSrc == o.flcSrc && docPrev == o.docPrev && findOpen == o.findOpen &&
               prevImg == o.prevImg && panX == o.panX && panY == o.panY && zoomI == o.zoomI && mdScroll == o.mdScroll &&
               haloCodePct == o.haloCodePct && path == o.path && findQ == o.findQ;
    }
};
static EdCacheKey gEdCacheKey;
static bool gEdCacheValid = false;
static RECT gPickRc{}, gPickListRc{}, gPickPathRc{}, gPickFileRc{};
static std::vector<std::pair<RECT, int>> gPickHits; // 1=Open/Save, 2=Cancel, 100+i=quick, 200+i=breadcrumb
static std::vector<std::wstring> gPickQuickPaths, gPickCrumbPaths;
static int gPickPinDragIdx = -1, gPickPinDropIdx = -1, gPickPinDragStartX = 0;
static bool gPickPinDragging = false;
// In-app modal message / confirm popup (replaces MessageBoxW)
struct AppModalState
{
    bool active = false;
    std::wstring title, text;
    UINT buttons = MB_OK;
    int result = 0, hover = 0;
    wchar_t swallow = 0; // skip WM_CHAR that TranslateMessage queued from the closing hotkey
};
static AppModalState gModal;
static RECT gModalRc{};
static std::vector<std::pair<RECT, int>> gModalHits;

static int modalType() { return (int)(gModal.buttons & 0xF); }
static bool modalHasButton(int id)
{
    int ty = modalType();
    if (id == IDOK) return ty == MB_OK || ty == MB_OKCANCEL;
    if (id == IDYES) return ty == MB_YESNO || ty == MB_YESNOCANCEL;
    if (id == IDNO) return ty == MB_YESNO || ty == MB_YESNOCANCEL;
    if (id == IDCANCEL) return ty == MB_YESNOCANCEL || ty == MB_OKCANCEL;
    return false;
}
static int modalCancelResult()
{
    int ty = modalType();
    if (ty == MB_YESNO) return IDNO;
    if (ty == MB_YESNOCANCEL || ty == MB_OKCANCEL) return IDCANCEL;
    return IDOK;
}
static int showAppModal(const std::wstring &text, const std::wstring &title, UINT buttons)
{
    AppModalState prevModal = std::move(gModal);
    std::vector<std::pair<RECT, int>> prevHits = std::move(gModalHits);
    gModal = {};
    gModal.active = true;
    gModal.title = title;
    gModal.text = text;
    gModal.buttons = buttons;
    gModal.result = modalCancelResult();
    gModal.hover = modalHasButton(IDYES) ? IDYES : IDOK;
    gModal.swallow = 0;
    gModalHits.clear();
    if (hMain) InvalidateRect(hMain, NULL, FALSE);
    MSG msg{};
    while (gModal.active && IsWindow(hMain))
    {
        BOOL r = GetMessageW(&msg, NULL, 0, 0);
        if (r <= 0) { if (r == 0) PostQuitMessage((int)msg.wParam); break; }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    int res = gModal.result;
    wchar_t sw = gModal.swallow;
    gModal = std::move(prevModal);
    gModalHits = std::move(prevHits);
    if (!gModal.active) gModal.swallow = sw;
    if (hMain) InvalidateRect(hMain, NULL, FALSE);
    return res;
}
static int gMenuHover = -1;
static int gTopHover = -1; // 0=min, 1=max, 2=close, 3=settings, 4=run, 5..7=menus
static int gMenuOpen = -1; // -1=none, 0=File, 1=Edit, 2=View
static RECT gTopBtns[8]{}; // screen-independent client rects
static std::vector<std::pair<RECT, int>> gMenuHits;
static bool gFindOpen = false;
static std::wstring gFindQuery;
static bool gReplaceOpen = false, gFocusReplace = false;
static std::wstring gReplaceText;
static RECT gFindInputRc{}, gReplaceInputRc{}, gReplaceBtnRc{}, gReplaceAllBtnRc{};
static bool gGotoOpen = false;
static std::wstring gGotoText;
static bool gQuickOpen = false;
static std::wstring gQuickQuery;
static std::vector<std::wstring> gQuickAllFiles, gQuickFiltered, gMruPaths;
static int gQuickSel = 0, gQuickScroll = 0;
static double gQuickScrollAnim = 0.0;
static int gQuickWheelAcc = 0;
static RECT gQuickRc{}, gQuickInputRc{}, gQuickListRc{};
static std::wstring gLastRunCwd;
struct ConsolePos { int row = 0, col = 0; };
static inline bool operator==(ConsolePos a, ConsolePos b) { return a.row == b.row && a.col == b.col; }
static inline bool operator<(ConsolePos a, ConsolePos b) { return a.row < b.row || (a.row == b.row && a.col < b.col); }
struct ConsoleSel { bool active = false, dragging = false; ConsolePos anc{}, cur{}; };
struct ConsoleRowMap { int srcIdx = -1, col0 = 0, len = 0; };
static std::vector<ConsoleRowMap> gSecRowMap;
static int gSecBodyTop = 0, gSecBodyBot = 0, gSecBodyLeft = 0, gSecBodyRight = 0, gSecLineH = 20, gSecScrollDrawn = 0, gSecOffY = 0;
static double gSecAdv = 8.0;
static int gSecDownX = 0, gSecDownY = 0;
static std::wstring gSecInpCopy;
static int gSecPromptLen = 0, gSecInpSrcIdx = -1;
static int gExpWheelAcc = 0;
static uint64_t gSecVer = 1;
static RECT gSetPanelRc{};
static std::vector<std::pair<RECT, int>> gSetHits; // rect -> action id

// Single-canvas Explorer state (zero child HWNDs)
struct ExpEntry { std::wstring name, path; bool dir = false, open = false; int depth = 0; };
static std::wstring gExpRoot;
static bool gExpOpen = false;
static bool gExpFocus = false;
static std::vector<ExpEntry> gExpFlat;
static int gExpScroll = 0, gExpHover = -1, gExpSelIdx = -1;
static std::wstring gExpAnchorPath;
static double gExpScrollAnim = 0.0;
static std::unordered_set<std::wstring> gExpSelSet;
static bool gExpResizing = false;
static bool gExpDockDrag = false, gExpDockActive = false;
static int gExpDockStartX = 0, gExpDockPreview = 0;
static RECT gExpRect{}, gExpHeadRect{}, gExpBtns[3]{}, gExpPromptRc{};
static int gExpBtnHover = -1;
static int gExpPromptMode = 0; // 0=none, 1=new file, 2=new folder, 3=rename, 4=find files
static std::wstring gExpPromptBuf, gExpPromptParent, gExpRenamePath;
static std::vector<ExpEntry> gExpSearchRes;

// Custom scrollbar & context menu & image preview state
struct VisualRow { int line = 0, col0 = 0, len = 0; };
static std::vector<VisualRow> gVisRows;
static int gLastWrapCols = -1;
static bool gVisValid = false, gLastWordWrap = true;
static bool gEdSbDrag = false, gExpSbDrag = false;
static int gSbGrabY = 0, gSbHover = 0; // 1=ed, 2=exp
static double gSbGrabScroll = 0.0;
static RECT gEdSbTrack{}, gEdSbThumb{}, gExpSbTrack{}, gExpSbThumb{};
static float gEdSbAlpha = 0.0f, gExpSbAlpha = 0.0f, gMdSbAlpha = 0.0f;
static bool gEdSbNear = false, gExpSbNear = false, gMdSbNear = false;
static std::wstring gExpLastClickPath;
static DWORD gExpLastClickTick = 0;
static int gCtxOpen = 0, gCtxX = 0, gCtxY = 0, gCtxHover = -1, gCtxExpIdx = -1; // 1=editor, 2=explorer, 3=shell picker
static std::vector<std::pair<RECT, int>> gCtxHits;
static std::unique_ptr<Image> gPreviewImg;
static int gPreviewW = 0, gPreviewH = 0;
static uint32_t *gBackBits = NULL;
static HDC gBackDC = NULL;
static HBITMAP gBackBmp = NULL;
static int gBackW = 0, gBackH = 0;

// Secondary panel (OUTPUT + multi-tab live TERMINAL, zero child HWNDs)
static constexpr int kMaxTermTabs = 5;
static bool gSecOpen = false;
static int gSecTab = 1;        // 0=OUTPUT, 1=TERMINAL (visual order: TERMINAL first, OUTPUT second)
static int gSecFocus = 0;      // 0=editor, 1=output, 2=terminal
static RECT gSecRect{}, gSecHeadRect{}, gSecTabRc[2]{}, gSecCloseRc{}, gSecShellRc{}, gTermRailRc{};
static RECT gTermTabRc[kMaxTermTabs]{}, gTermTabCloseRc[kMaxTermTabs]{}, gTermAddRc{};
static int gSecHover = -1;     // 0=OUTPUT, 1=TERMINAL, 2=close, 3=shell picker, 4=add term tab, 10..14=term tab, 20..24=tab close
static bool gSecResizing = false, gSecDockDrag = false, gSecDockActive = false;
static bool gFlcSource = false, gFlcPanning = false;
static float gFlcPanX = 0.0f, gFlcPanY = 0.0f, gFlcZoom = 1.0f;
static int gFlcGrabX = 0, gFlcGrabY = 0;
static float gFlcGrabPX = 0.0f, gFlcGrabPY = 0.0f;
static RECT gFlcToggleRc{};
// Markdown & SVG live preview state + hover-only top-right toggle
static bool gDocPreview = false, gPrevHoverZone = false;
static float gPrevToggleAlpha = 0.0f;
static RECT gPrevToggleRc{}, gPrevHotZoneRc{};
static int gMdScroll = 0, gMdWheelAcc = 0;
static double gMdScrollAnim = 0.0;
static RECT gMdSbTrack{}, gMdSbThumb{};
static bool gMdSbDrag = false;
static bool gSvgPanning = false;
static float gSvgPanX = 0.0f, gSvgPanY = 0.0f, gSvgZoom = 1.0f;
static int gSvgGrabX = 0, gSvgGrabY = 0;
static float gSvgGrabPX = 0.0f, gSvgGrabPY = 0.0f;
static double gLastAutoReloadSec = 0.0;
static int gSecDockStartX = 0, gSecDockStartY = 0, gSecDockPreview = 0;
static std::vector<std::wstring> gOutLines;
static std::wstring gOutInput, gOutPending;
static double gOutScroll = 0.0;
static double gOutScrollAnim = 0.0;
static bool gOutAutoScroll = true, gOutFollowBottom = true;
static ConsoleSel gOutSel;
static CRITICAL_SECTION gPipeCS;
static bool gPipeCSInit = false;
static std::atomic<bool> gClosing{false};
static uint64_t gRunGen = 0;
static HANDLE gRunProc = NULL, gRunStdinW = NULL, gRunJob = NULL;
static std::atomic<bool> gRunning{false};
static volatile LONG gOutMsgPending = 0, gTermMsgPending = 0;
struct ShellOpt { std::wstring id, label, cmd, extraEnv; };
static std::vector<ShellOpt> gTermShells;
struct TermTab
{
    std::wstring shellId, shellLabel = L"Shell", input, pending, escBuf;
    std::vector<std::wstring> lines, hist;
    int histIdx = -1, escState = 0;
    double scroll = 0.0, scrollAnim = 0.0;
    bool autoScroll = true, followBottom = true, started = false, trimLeadingBlank = true, truncNoted = false;
    HANDLE proc = NULL, stdinW = NULL, job = NULL;
    uint64_t gen = 0;
    ConsoleSel sel;
};
static bool gOutTruncNoted = false;
static std::vector<std::unique_ptr<TermTab>> gTermTabs;
static int gTermIdx = 0;
static uint64_t gNextTermGen = 1;
static std::wstring gLastRunBuildDir;
struct SlnProject { std::wstring name, path, guid, configType; };
struct SolutionState
{
    bool active = false;
    std::wstring path, name, dir;
    std::wstring config = L"Debug";   // Debug | Release
    std::wstring platform = L"x64";
    std::vector<SlnProject> projects;
};
static SolutionState gSln;
static RECT gSlnPillRc{};
static bool gSlnPillHover = false;
static std::wstring gPendingActivateSln, gPendingOpenFolder, gPendingOpenFile;
static bool gPendingRefreshExp = false;
struct RecentProject { std::wstring name, path, label; };
struct GlVerOpt { const wchar_t *label, *apiVer, *profile, *glslVer; int maj, min; };
static const GlVerOpt kGlVers[] = {
    {L"4.6 Core",          L"4.6", L"core",          L"460 core",          4, 6},
    {L"4.5 Core",          L"4.5", L"core",          L"450 core",          4, 5},
    {L"4.4 Core",          L"4.4", L"core",          L"440 core",          4, 4},
    {L"4.3 Core",          L"4.3", L"core",          L"430 core",          4, 3},
    {L"4.2 Core",          L"4.2", L"core",          L"420 core",          4, 2},
    {L"4.1 Core",          L"4.1", L"core",          L"410 core",          4, 1},
    {L"4.0 Core",          L"4.0", L"core",          L"400 core",          4, 0},
    {L"3.3 Core",          L"3.3", L"core",          L"330 core",          3, 3},
    {L"3.3 Compatibility", L"3.3", L"compatibility", L"330 compatibility", 3, 3},
    {L"3.2 Core",          L"3.2", L"core",          L"150 core",          3, 2},
};
static const int kNumGlVers = (int)(sizeof(kGlVers) / sizeof(kGlVers[0]));
static std::vector<RecentProject> gRecentProjects;
static bool gStartOpen = false;
static int gProjMode = 0;       // 0=C++ Normal, 1=C++ CMake, 2=GL Manual, 3=GL CMake, 4=GL VS Light, 5=GL MS VS
static int gProjCxxStd = 20;    // 17, 20, or 23
static bool gProjSetOpen = false;
static int gProjSetMode = 0, gProjSetStd = 20, gProjSetHover = -1;
static RECT gProjSetRc{};
static std::vector<std::pair<RECT, int>> gProjSetHits;
static int gStartPage = 0;      // 0=Create New Project, 1=Open a Project
static int gStartType = 2;      // 0=Python, 1=C++, 2=OpenGL
static int gStartCppMode = 0;   // 0=Normal (root main.cpp), 1=CMake
static int gStartGlMode = 1;    // 0=CMake C++, 1=VS C++, 2=manual
static int gStartGlVer = 7;     // index in kGlVers (7 = 3.3 Core)
static bool gStartGlVerDrop = false;
static int gStartGlVerHover = -1;
static bool gStartUseLightweight = true; // default lightweight (no VS IDE required)
static std::wstring gStartCmakeInfo;
static int gStartEditField = 0; // 0=none, 12=name, 13=dir
static int gStartSelProj = 0, gStartScroll = 0, gStartWheelAcc = 0, gStartHover = -1;
static int gStartFormScroll = 0, gStartFormWheelAcc = 0, gStartFormMaxScroll = 0;
static double gStartScrollAnim = 0.0;
static bool gStartPickForDir = false, gStartPickForOpen = false;
static std::wstring gStartName = L"my_project", gStartDir;
static RECT gStartRc{}, gStartNameRc{}, gStartDirRc{}, gStartListRc{}, gStartGlVerRc{}, gStartDropRc{};
static std::vector<std::pair<RECT, int>> gStartHits, gStartDropHits;

struct InstallItem
{
    int kind = 0; // 0=cmake, 1=ninja, 2=mingw(w64devkit), 3=glfw, 4=glad, 5=msbuild(info)
    std::wstring name, version, url, destDir, zipPath, note, stage;
    int status = 0; // 0=installed, 1=ready, 2=checking, 3=downloading, 4=extracting, 5=done, 6=failed, 7=cancelled
    long long dlBytes = 0, dlDone = 0, estDiskBytes = 0, actualDiskBytes = 0;
};
struct PendingProjSpec
{
    bool valid = false;
    int projType = 0, glMode = 0, glVer = 0;
    bool useLightweight = true;
    std::wstring name, dir, glfwTag;
};
struct InstallState
{
    bool open = false, probing = false, asking = false, running = false, done = false, failed = false, cancelled = false;
    bool autoProceed = false;
    int hover = -1;
    double speedBps = 0.0;
    std::wstring title, subtitle, errorMsg;
    std::vector<InstallItem> items;
    PendingProjSpec pending;
    RECT rc{};
    std::vector<std::pair<RECT, int>> hits;
};
static InstallState gInst;
static CRITICAL_SECTION gInstCS{};
static bool gInstCSInit = false;
static std::atomic<bool> gInstCancel{false};
static std::atomic<uint64_t> gInstGen{0};
static HANDLE gInstChildProc = NULL;
static HANDLE gInstThread = NULL;
static HANDLE gRunThread = NULL;
static std::atomic<bool> gToolInfoProbing{false};
static std::atomic<bool> gMsBuildReady{false};
static std::wstring gPendingRecentName, gPendingRecentPath, gPendingRecentLabel;
static void clearPendingRunActions()
{
    gPendingActivateSln.clear();
    gPendingOpenFolder.clear();
    gPendingOpenFile.clear();
    gPendingRecentName.clear();
    gPendingRecentPath.clear();
    gPendingRecentLabel.clear();
    gPendingRefreshExp = false;
}
static void clearFolds();
static void openToolsCheck(bool fromCreate, const PendingProjSpec &spec);
static void startInstDownload();
static void cancelInstDownload();
static void launchCreateProjectJob(const PendingProjSpec &spec);
static void zoomApp(HWND h, int delta, bool reset, bool forceFont = false);
static void refreshStartCmakeInfo();
static void loadRecentProjects();
static void recordRecentProject(const std::wstring &dir, const std::wstring &name, const std::wstring &label);
static std::wstring detectProjectLabel(const std::wstring &dir);
static void openStartMenu(int page = 0);
static bool generateNativeSolution(const std::wstring &root, std::wstring &outSlnxPath, std::wstring &outMsg);
static bool isSlnPath(const std::wstring &p);
static bool activateSolution(const std::wstring &slnPath, bool loadFolder = true);
static void startSolutionBuild(bool runAfter);
static void generateSolutionForRoot(const std::wstring &root);
static std::vector<std::wstring> discoverLibs(const std::wstring &root, const std::wstring &config);
static bool spawnPiped(const std::wstring &cmdLine, const std::wstring &cwd, HANDLE &outProc, HANDLE &outStdinW, HANDLE &outStdoutR, const std::wstring &prependPath, HANDLE jobObj, bool guiVisible, const std::wstring &extraEnv);
static std::string decodeUtf8Carry(std::string &carry, const char *data, DWORD len);
static bool readFileUtf8Wide(const std::wstring &path, std::wstring &out);
static std::wstring dirOfPath(const std::wstring &p);
static std::wstring fileExtLower(const std::wstring &p);
static void openFolderRoot(const std::wstring &dir, bool saveLast);
static std::wstring fmtBytes(long long b);
static bool dirExistsW(const std::wstring &p);
static std::wstring findSubdirWithFile(const std::wstring &baseDir, const std::wstring &relFile, int maxDepth);
static bool writeUtf8Atomic(const std::wstring &path, const std::string &u);
static void syncInCursor(int owner, const std::wstring &buf, bool toEnd);
static HANDLE createKillOnCloseJob()
{
    HANDLE job = CreateJobObjectW(NULL, NULL);
    if (!job) return NULL;
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION jeli{};
    jeli.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    if (!SetInformationJobObject(job, JobObjectExtendedLimitInformation, &jeli, sizeof(jeli)))
    { CloseHandle(job); return NULL; }
    return job;
}
static const UINT WM_APP_OUT = WM_APP + 1;
static const UINT WM_APP_TERM = WM_APP + 2;
static const UINT WM_APP_RUNDONE = WM_APP + 3;
static const UINT WM_APP_INST    = WM_APP + 4;
static const UINT WM_APP_TOOLINF = WM_APP + 5;

static std::wstring normDir(std::wstring d)
{
    while (d.size() > 3 && (d.back() == L'\\' || d.back() == L'/')) d.pop_back();
    return d;
}
static std::wstring joinPath(const std::wstring &dir, const std::wstring &name)
{
    if (dir.empty()) return name;
    return (dir.back() == L'\\' || dir.back() == L'/') ? (dir + name) : (dir + L"\\" + name);
}
static std::wstring toLowerW(std::wstring_view s);
static bool isValidWinName(const std::wstring &nm)
{
    if (nm.empty() || nm == L"." || nm == L"..") return false;
    if (nm.back() == L'.' || nm.back() == L' ') return false;
    bool anyNonSpace = false;
    for (wchar_t c : nm)
    {
        if (c < 32 || wcschr(L"\\/:*?\"<>|", c)) return false;
        if (!iswspace(c)) anyNonSpace = true;
    }
    if (!anyNonSpace) return false;
    size_t dot = nm.find(L'.');
    std::wstring stem = toLowerW(dot == std::wstring::npos ? std::wstring_view(nm) : std::wstring_view(nm.data(), dot));
    if (stem == L"con" || stem == L"prn" || stem == L"aux" || stem == L"nul") return false;
    if (stem.size() == 4 && (stem.rfind(L"com", 0) == 0 || stem.rfind(L"lpt", 0) == 0) && stem[3] >= L'1' && stem[3] <= L'9') return false;
    return true;
}
static std::string toUtf8(std::wstring_view w)
{
    if (w.empty()) return {};
    int bl = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), NULL, 0, NULL, NULL);
    if (bl <= 0) return {};
    std::string u((size_t)bl, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), &u[0], bl, NULL, NULL);
    return u;
}
static std::wstring fromUtf8(std::string_view s, bool fallbackAcp = false)
{
    if (s.empty()) return {};
    UINT cp = CP_UTF8;
    DWORD flags = fallbackAcp ? MB_ERR_INVALID_CHARS : 0;
    int wl = MultiByteToWideChar(cp, flags, s.data(), (int)s.size(), NULL, 0);
    if (wl == 0 && fallbackAcp)
    {
        cp = CP_ACP; flags = 0;
        wl = MultiByteToWideChar(cp, flags, s.data(), (int)s.size(), NULL, 0);
    }
    if (wl <= 0) return {};
    std::wstring w((size_t)wl, L'\0');
    MultiByteToWideChar(cp, flags, s.data(), (int)s.size(), &w[0], wl);
    return w;
}
static std::wstring toLowerW(std::wstring_view s)
{
    std::wstring out(s);
    for (auto &c : out) c = (wchar_t)towlower(c);
    return out;
}
template <size_t N>
static bool inSortedList(std::wstring_view w, const std::wstring_view (&list)[N])
{
    return std::binary_search(list, list + N, w);
}
static void popCodePoint(std::wstring &s);
static TermTab *findTermByGenLocked(uint64_t gen)
{
    for (auto &tp : gTermTabs) if (tp && tp->gen == gen) return tp.get();
    return NULL;
}
static void ensureTermTab()
{
    if (!gTermTabs.empty())
    {
        gTermIdx = std::clamp(gTermIdx, 0, (int)gTermTabs.size() - 1);
        return;
    }
    auto tb = std::make_unique<TermTab>();
    tb->shellId = gSet.termShell;
    if (gPipeCSInit) EnterCriticalSection(&gPipeCS);
    gTermTabs.push_back(std::move(tb));
    gTermIdx = 0;
    if (gPipeCSInit) LeaveCriticalSection(&gPipeCS);
}
static TermTab &curTerm() { ensureTermTab(); return *gTermTabs[gTermIdx]; }
static std::string decodeUtf8Carry(std::string &carry, const char *data, DWORD len)
{
    carry.append(data, len);
    size_t n = carry.size(), keep = 0;
    if (n > 0)
    {
        size_t back = 0;
        while (back < n && back < 4 && ((unsigned char)carry[n - 1 - back] & 0xC0) == 0x80) back++;
        if (back < n)
        {
            unsigned char lead = (unsigned char)carry[n - 1 - back];
            size_t need = (lead >= 0xF0) ? 4 : ((lead >= 0xE0) ? 3 : ((lead >= 0xC0) ? 2 : 1));
            if (back + 1 < need) keep = back + 1;
        }
        else keep = back;
    }
    std::string ready = carry.substr(0, n - keep);
    carry.erase(0, n - keep);
    return ready;
}
static void appendPipeUtf8(bool isTerm, const std::string &chunk, uint64_t termGen = 0)
{
    if (chunk.empty() || !hMain || gClosing || !gPipeCSInit) return;
    std::wstring w = fromUtf8(chunk);
    if (w.empty()) { w.reserve(chunk.size()); for (unsigned char c : chunk) w.push_back((wchar_t)c); }
    bool queued = false;
    EnterCriticalSection(&gPipeCS);
    if (isTerm)
    {
        if (TermTab *tb = (termGen ? findTermByGenLocked(termGen) : (gTermTabs.empty() ? NULL : gTermTabs[gTermIdx].get())))
        {
            if (tb->pending.size() < 2u * 1024u * 1024u) { tb->pending += w; queued = true; }
            else if (!tb->truncNoted) { tb->pending += L"\n[output truncated \x2014 buffer limit reached]\n"; tb->truncNoted = true; queued = true; }
        }
    }
    else
    {
        if (gOutPending.size() < 2u * 1024u * 1024u) { gOutPending += w; queued = true; }
        else if (!gOutTruncNoted) { gOutPending += L"\n[output truncated \x2014 buffer limit reached]\n"; gOutTruncNoted = true; queued = true; }
    }
    LeaveCriticalSection(&gPipeCS);
    if (!queued) return;
    // Coalesce wakeups so high-volume CMake/template logs never flood the UI message queue.
    volatile LONG &flag = isTerm ? gTermMsgPending : gOutMsgPending;
    if (!gClosing && hMain && InterlockedCompareExchange(&flag, 1, 0) == 0)
    {
        if (!PostMessageW(hMain, isTerm ? WM_APP_TERM : WM_APP_OUT, 0, 0))
            InterlockedExchange(&flag, 0);
    }
}
static void appendChunkToConsole(std::vector<std::wstring> &lines, ConsoleSel &sel, bool &autoScroll, bool followBottom,
                                 const std::wstring &chunk, bool stripAnsi, int &escState,
                                 std::wstring *escBuf = NULL, bool *trimLeadingBlank = NULL,
                                 double *scroll = NULL, double *scrollAnim = NULL)
{
    if (chunk.empty()) return;
    if (lines.empty()) lines.push_back(L"");
    std::wstring localCsi;
    std::wstring &csi = escBuf ? *escBuf : localCsi;
    auto clearConsole = [&]() {
        lines.assign(1, L"");
        sel = {};
        autoScroll = true;
        if (scroll) *scroll = 0.0;
        if (scrollAnim) *scrollAnim = 0.0;
        if (trimLeadingBlank) *trimLeadingBlank = true;
    };
    for (wchar_t c : chunk)
    {
        if (stripAnsi)
        {
            if (escState == 1) { csi.clear(); escState = (c == L'[') ? 2 : ((c == L']') ? 3 : ((c == L'(' || c == L')' || c == L'#') ? 5 : 0)); continue; }
            if (escState == 2)
            {
                if (c == L'\x1B') { csi.clear(); escState = 1; continue; }
                if (csi.size() < 16) csi.push_back(c);
                if ((c >= 0x40 && c <= 0x7E) || c == L'\n')
                {
                    if (c == L'J' && (csi == L"2J" || csi == L"3J")) clearConsole();
                    csi.clear(); escState = 0;
                }
                continue;
            }
            if (escState == 3) { if (c == L'\x07' || c == L'\n') escState = 0; else if (c == L'\x1B') escState = 4; continue; }
            if (escState == 4) { escState = (c == L'\\') ? 0 : 3; continue; }
            if (escState == 5) { escState = 0; continue; }
            if (c == L'\x1B') { escState = 1; continue; }
        }
        if (c == L'\r' || c == L'\x07') continue;
        if (c == L'\x0C') { clearConsole(); continue; } // form-feed (cmd cls)
        if (c == L'\n')
        {
            if (trimLeadingBlank && *trimLeadingBlank && lines.size() == 1 && lines[0].empty()) continue;
            lines.push_back(L"");
        }
        else if (c == L'\b') { if (!lines.back().empty()) popCodePoint(lines.back()); }
        else if (c >= 32 || c == L'\t')
        {
            if (trimLeadingBlank && *trimLeadingBlank)
            {
                if (c == L' ' || c == L'\t') { if (lines.size() == 1 && lines[0].empty()) continue; }
                else *trimLeadingBlank = false;
            }
            lines.back().push_back(c);
        }
    }
    if (lines.size() > 4500)
    {
        int drop = (int)lines.size() - 4000;
        lines.erase(lines.begin(), lines.begin() + drop);
        if (!followBottom)
        {
            if (scroll) *scroll = std::max(0.0, *scroll - drop);
            if (scrollAnim) *scrollAnim = std::max(0.0, *scrollAnim - drop);
        }
        if (sel.active || sel.dragging)
        {
            sel.anc.row -= drop; sel.cur.row -= drop;
            if (sel.anc.row < 0) { sel.anc = {0, 0}; }
            if (sel.cur.row < 0) { sel.cur = {0, 0}; }
            if (sel.anc == sel.cur && !sel.dragging) sel.active = false;
        }
    }
    if (followBottom) autoScroll = true;
    gSecVer++;
}
static void flushPendingToLines(bool isTerm)
{
    InterlockedExchange(isTerm ? &gTermMsgPending : &gOutMsgPending, 0);
    if (!gPipeCSInit) return;
    if (!isTerm)
    {
        std::wstring chunk;
        EnterCriticalSection(&gPipeCS);
        chunk.swap(gOutPending);
        gOutTruncNoted = false;
        LeaveCriticalSection(&gPipeCS);
        int dummyEsc = 0;
        appendChunkToConsole(gOutLines, gOutSel, gOutAutoScroll, gOutFollowBottom, chunk, false, dummyEsc, NULL, NULL, &gOutScroll, &gOutScrollAnim);
        return;
    }
    std::vector<std::pair<uint64_t, std::wstring>> batches;
    EnterCriticalSection(&gPipeCS);
    for (auto &tp : gTermTabs)
        if (tp && !tp->pending.empty())
            batches.push_back({tp->gen, std::move(tp->pending)}), tp->pending.clear(), tp->truncNoted = false;
    LeaveCriticalSection(&gPipeCS);
    for (auto &b : batches)
    {
        for (auto &tp : gTermTabs)
            if (tp && tp->gen == b.first)
            { appendChunkToConsole(tp->lines, tp->sel, tp->autoScroll, tp->followBottom, b.second, true, tp->escState, &tp->escBuf, &tp->trimLeadingBlank, &tp->scroll, &tp->scrollAnim); break; }
    }
}
static void writePipeRaw(HANDLE hPipe, const std::string &u)
{
    if (!hPipe || hPipe == INVALID_HANDLE_VALUE || u.empty()) return;
    size_t off = 0;
    while (off < u.size())
    {
        DWORD wr = 0;
        if (!WriteFile(hPipe, u.data() + off, (DWORD)(u.size() - off), &wr, NULL) || wr == 0) break;
        off += wr;
    }
}
static void writePipeLine(HANDLE hPipe, const std::wstring &line, bool lfOnly = false)
{
    writePipeRaw(hPipe, toUtf8(line + (lfOnly ? L"\n" : L"\r\n")));
}
static std::vector<wchar_t> buildEnvWithPath(const std::wstring &prependDir, const std::wstring &extraEnv = L"")
{
    std::vector<wchar_t> env;
    if (prependDir.empty() && extraEnv.empty()) return env;
    std::vector<std::pair<std::wstring, std::wstring>> overrides;
    for (size_t i = 0; i < extraEnv.size();)
    {
        size_t nl = extraEnv.find(L'\n', i);
        std::wstring kv = (nl == std::wstring::npos) ? extraEnv.substr(i) : extraEnv.substr(i, nl - i);
        while (!kv.empty() && kv.back() == L'\r') kv.pop_back();
        size_t eq = kv.find(L'=');
        if (eq != std::wstring::npos && eq > 0) overrides.push_back({kv.substr(0, eq), kv});
        if (nl == std::wstring::npos) break;
        i = nl + 1;
    }
    std::vector<bool> used(overrides.size(), false);
    LPWCH raw = GetEnvironmentStringsW();
    if (!raw) return env;
    bool hasPath = false;
    for (const wchar_t *p = raw; *p; p += wcslen(p) + 1)
    {
        if (!prependDir.empty() && _wcsnicmp(p, L"PATH=", 5) == 0)
        {
            hasPath = true;
            const wchar_t *base = p + 5;
            for (size_t oi = 0; oi < overrides.size(); oi++)
            {
                if (_wcsicmp(overrides[oi].first.c_str(), L"PATH") == 0)
                { base = overrides[oi].second.c_str() + 5; used[oi] = true; break; }
            }
            std::wstring np = L"PATH=" + prependDir + L";" + base;
            env.insert(env.end(), np.begin(), np.end());
            env.push_back(0);
            continue;
        }
        bool replaced = false;
        for (size_t oi = 0; oi < overrides.size(); oi++)
        {
            const auto &k = overrides[oi].first;
            if (_wcsnicmp(p, k.c_str(), k.size()) == 0 && p[k.size()] == L'=')
            {
                const auto &kv = overrides[oi].second;
                env.insert(env.end(), kv.begin(), kv.end());
                env.push_back(0);
                used[oi] = true; replaced = true; break;
            }
        }
        if (!replaced)
        {
            size_t len = wcslen(p) + 1;
            env.insert(env.end(), p, p + len);
        }
    }
    FreeEnvironmentStringsW(raw);
    if (!prependDir.empty() && !hasPath)
    {
        std::wstring base;
        for (size_t oi = 0; oi < overrides.size(); oi++)
            if (_wcsicmp(overrides[oi].first.c_str(), L"PATH") == 0)
            { base = L";" + overrides[oi].second.substr(5); used[oi] = true; break; }
        std::wstring np = L"PATH=" + prependDir + base;
        env.insert(env.end(), np.begin(), np.end());
        env.push_back(0);
    }
    for (size_t oi = 0; oi < overrides.size(); oi++)
        if (!used[oi]) { const auto &kv = overrides[oi].second; env.insert(env.end(), kv.begin(), kv.end()); env.push_back(0); }
    env.push_back(0);
    return env;
}
static bool spawnPiped(const std::wstring &cmdLine, const std::wstring &cwd, HANDLE &outProc, HANDLE &outStdinW, HANDLE &outStdoutR, const std::wstring &prependPath = L"", HANDLE jobObj = NULL, bool guiVisible = false, const std::wstring &extraEnv = L"")
{
    static SRWLOCK sSpawnLock{};
    AcquireSRWLockExclusive(&sSpawnLock);
    SECURITY_ATTRIBUTES sa{sizeof(sa), NULL, TRUE};
    HANDLE inR = NULL, inW = NULL, outR = NULL, outW = NULL;
    if (!CreatePipe(&inR, &inW, &sa, 0)) { ReleaseSRWLockExclusive(&sSpawnLock); return false; }
    SetHandleInformation(inW, HANDLE_FLAG_INHERIT, 0);
    if (!CreatePipe(&outR, &outW, &sa, 0)) { CloseHandle(inR); CloseHandle(inW); ReleaseSRWLockExclusive(&sSpawnLock); return false; }
    SetHandleInformation(outR, HANDLE_FLAG_INHERIT, 0);
    STARTUPINFOEXW siex{};
    siex.StartupInfo.cb = sizeof(STARTUPINFOW);
    siex.StartupInfo.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    siex.StartupInfo.wShowWindow = guiVisible ? SW_SHOWNORMAL : SW_HIDE;
    siex.StartupInfo.hStdInput = inR;
    siex.StartupInfo.hStdOutput = outW;
    siex.StartupInfo.hStdError = outW;
    // Isolate inheritance to just {inR, outW} so unrelated inheritable handles cannot leak or pin pipes open.
    HANDLE inheritable[2] = {inR, outW};
    std::vector<BYTE> attrBuf;
    LPPROC_THREAD_ATTRIBUTE_LIST attrList = NULL;
    SIZE_T attrSize = 0;
    InitializeProcThreadAttributeList(NULL, 1, 0, &attrSize);
    if (attrSize > 0)
    {
        attrBuf.resize(attrSize);
        attrList = (LPPROC_THREAD_ATTRIBUTE_LIST)attrBuf.data();
        if (InitializeProcThreadAttributeList(attrList, 1, 0, &attrSize))
        {
            if (UpdateProcThreadAttribute(attrList, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, inheritable, sizeof(inheritable), NULL, NULL))
            {
                siex.StartupInfo.cb = sizeof(STARTUPINFOEXW);
                siex.lpAttributeList = attrList;
            }
            else { DeleteProcThreadAttributeList(attrList); attrList = NULL; }
        }
        else attrList = NULL;
    }
    PROCESS_INFORMATION pi{};
    std::vector<wchar_t> buf(cmdLine.begin(), cmdLine.end()); buf.push_back(0);
    std::vector<wchar_t> env = buildEnvWithPath(prependPath, extraEnv);
    DWORD flags = CREATE_NO_WINDOW | (jobObj ? CREATE_SUSPENDED : 0) | (env.empty() ? 0 : CREATE_UNICODE_ENVIRONMENT) |
                  (attrList ? EXTENDED_STARTUPINFO_PRESENT : 0);
    BOOL ok = CreateProcessW(NULL, buf.data(), NULL, NULL, TRUE, flags, env.empty() ? NULL : env.data(), cwd.empty() ? NULL : cwd.c_str(), &siex.StartupInfo, &pi);
    if (attrList) DeleteProcThreadAttributeList(attrList);
    CloseHandle(inR); CloseHandle(outW);
    ReleaseSRWLockExclusive(&sSpawnLock);
    if (!ok) { CloseHandle(inW); CloseHandle(outR); return false; }
    if (jobObj)
    {
        if (!AssignProcessToJobObject(jobObj, pi.hProcess))
        {
            TerminateProcess(pi.hProcess, 1);
            CloseHandle(pi.hThread); CloseHandle(pi.hProcess); CloseHandle(inW); CloseHandle(outR);
            return false;
        }
        ResumeThread(pi.hThread);
    }
    CloseHandle(pi.hThread);
    outProc = pi.hProcess; outStdinW = inW; outStdoutR = outR;
    return true;
}
struct TermReadCtx { HANDLE hR; uint64_t gen; };
static DWORD WINAPI termReaderProc(LPVOID param)
{
    std::unique_ptr<TermReadCtx> ctx((TermReadCtx *)param);
    char buf[4096]; DWORD got = 0;
    std::string carry;
    bool alive = true;
    while (ReadFile(ctx->hR, buf, sizeof(buf), &got, NULL) && got > 0)
    {
        alive = false;
        if (gPipeCSInit) { EnterCriticalSection(&gPipeCS); alive = (findTermByGenLocked(ctx->gen) != NULL); LeaveCriticalSection(&gPipeCS); }
        if (!alive) break;
        std::string ready = decodeUtf8Carry(carry, buf, got);
        if (!ready.empty()) appendPipeUtf8(true, ready, ctx->gen);
    }
    if (alive && !carry.empty()) appendPipeUtf8(true, carry, ctx->gen);
    bool stillCur = false;
    if (gPipeCSInit)
    {
        EnterCriticalSection(&gPipeCS);
        if (TermTab *tb = findTermByGenLocked(ctx->gen))
        { tb->started = false; stillCur = true; }
        LeaveCriticalSection(&gPipeCS);
    }
    if (stillCur) appendPipeUtf8(true, "\n[shell exited \xE2\x80\x94 press Enter to restart]\n", ctx->gen);
    CloseHandle(ctx->hR);
    return 0;
}
static void startTerminal(TermTab &tb);
static void startRun();
static void stopTerminal(TermTab &tb)
{
    HANDLE tp = NULL, ti = NULL, tj = NULL;
    if (gPipeCSInit) EnterCriticalSection(&gPipeCS);
    tb.gen = ++gNextTermGen;
    tp = tb.proc; tb.proc = NULL;
    ti = tb.stdinW; tb.stdinW = NULL;
    tj = tb.job; tb.job = NULL;
    tb.started = false;
    tb.truncNoted = false;
    if (tb.pending.capacity() > 65536) std::wstring().swap(tb.pending);
    else tb.pending.clear();
    if (gPipeCSInit) LeaveCriticalSection(&gPipeCS);
    tb.escState = 0;
    tb.escBuf.clear();
    if (ti) CloseHandle(ti);
    if (tj) { TerminateJobObject(tj, 0); CloseHandle(tj); }
    if (tp) { TerminateProcess(tp, 0); CloseHandle(tp); }
}
static void stopAllTerminals()
{
    for (auto &tp : gTermTabs) if (tp) stopTerminal(*tp);
}
static void stopRun()
{
    HANDLE ri = NULL, rj = NULL;
    if (gPipeCSInit) EnterCriticalSection(&gPipeCS);
    gRunGen++;
    HANDLE rp = gRunProc; gRunProc = NULL;
    ri = gRunStdinW; gRunStdinW = NULL;
    rj = gRunJob; gRunJob = NULL;
    gRunning = false;
    // Terminate while holding gPipeCS so runWorkerProc cannot close rp concurrently.
    if (rp) TerminateProcess(rp, 1);
    if (gPipeCSInit) LeaveCriticalSection(&gPipeCS);
    if (ri) CloseHandle(ri);
    if (rj) { TerminateJobObject(rj, 1); CloseHandle(rj); }
}
static HANDLE dupActiveStdin(bool isTerm, bool &outLfOnly)
{
    outLfOnly = false;
    if (!gPipeCSInit) return NULL;
    HANDLE src = NULL;
    if (isTerm)
    {
        if (gTermTabs.empty()) return NULL;
        TermTab &tb = curTerm();
        outLfOnly = (tb.shellLabel == L"Git Bash" || tb.shellLabel == L"WSL" ||
                     tb.shellLabel.rfind(L"MSYS2", 0) == 0);
        EnterCriticalSection(&gPipeCS);
        src = tb.stdinW;
    }
    else
    {
        EnterCriticalSection(&gPipeCS);
        src = gRunStdinW;
    }
    HANDLE dup = NULL;
    if (src && src != INVALID_HANDLE_VALUE)
        DuplicateHandle(GetCurrentProcess(), src, GetCurrentProcess(), &dup, 0, FALSE, DUPLICATE_SAME_ACCESS);
    LeaveCriticalSection(&gPipeCS);
    return dup;
}
static void writeStdinBytes(bool isTerm, const std::string &bytes)
{
    bool lfOnly = false;
    HANDLE hDup = dupActiveStdin(isTerm, lfOnly);
    if (!hDup) return;
    writePipeRaw(hDup, bytes);
    CloseHandle(hDup);
}
static void writeStdinLine(bool isTerm, const std::wstring &line)
{
    bool lfOnly = false;
    HANDLE hDup = dupActiveStdin(isTerm, lfOnly);
    if (!hDup) return;
    writePipeLine(hDup, line, lfOnly);
    CloseHandle(hDup);
}
static std::wstring findFirstExisting(const std::vector<std::wstring> &cands, const wchar_t *exeName)
{
    for (const auto &c : cands)
        if (fileExists(c)) return c;
    wchar_t found[MAX_PATH] = {};
    if (SearchPathW(NULL, exeName, NULL, MAX_PATH, found, NULL)) return found;
    return L"";
}
static std::wstring catppDataDir()
{
    std::wstring la = safeGetEnvVar(L"LOCALAPPDATA");
    return la.empty() ? exeDir() : (la + L"\\CatPP");
}
static std::wstring localToolsDir()
{
    return catppDataDir() + L"\\tools";
}
static std::wstring findSlnInDir(const std::wstring &dir)
{
    for (const wchar_t *pat : {L"*.sln", L"*.slnx"})
    {
        WIN32_FIND_DATAW fd{};
        HANDLE hf = FindFirstFileW(joinPath(dir, pat).c_str(), &fd);
        if (hf != INVALID_HANDLE_VALUE)
        {
            std::wstring found = joinPath(dir, fd.cFileName);
            FindClose(hf);
            return found;
        }
    }
    return L"";
}
static std::wstring findCMake()
{
    std::wstring dir = exeDir(), td = localToolsDir();
    std::vector<std::wstring> cands = {
        dir + L"\\cmake.exe",
        td + L"\\cmake\\bin\\cmake.exe",
    };
    std::vector<std::wstring> verDirs;
    WIN32_FIND_DATAW fd{};
    HANDLE hf = FindFirstFileW((td + L"\\cmake-*").c_str(), &fd);
    if (hf != INVALID_HANDLE_VALUE)
    {
        do
        {
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
                verDirs.push_back(td + L"\\" + fd.cFileName + L"\\bin\\cmake.exe");
        } while (FindNextFileW(hf, &fd));
        FindClose(hf);
    }
    std::sort(verDirs.rbegin(), verDirs.rend());
    for (auto &vd : verDirs) cands.push_back(std::move(vd));
    cands.push_back(L"C:\\msys64\\mingw64\\bin\\cmake.exe");
    cands.push_back(L"C:\\msys64\\ucrt64\\bin\\cmake.exe");
    cands.push_back(L"C:\\Program Files\\CMake\\bin\\cmake.exe");
    cands.push_back(L"C:\\mingw64\\bin\\cmake.exe");
    return findFirstExisting(cands, L"cmake.exe");
}
static std::wstring findNinja(const std::wstring &cmakeDir)
{
    std::wstring td = localToolsDir();
    std::vector<std::wstring> cands;
    if (!cmakeDir.empty()) cands.push_back(cmakeDir + L"\\ninja.exe");
    cands.push_back(td + L"\\ninja\\ninja.exe");
    cands.push_back(L"C:\\msys64\\mingw64\\bin\\ninja.exe");
    cands.push_back(L"C:\\msys64\\ucrt64\\bin\\ninja.exe");
    return findFirstExisting(cands, L"ninja.exe");
}
static std::wstring defaultProjectsDir()
{
    if (!gSet.lastFolder.empty())
    {
        std::wstring par = dirOfPath(gSet.lastFolder);
        if (!par.empty() && dirExistsW(par)) return par;
    }
    std::wstring prof = safeGetEnvVar(L"USERPROFILE");
    if (!prof.empty())
    {
        std::wstring docs = prof + L"\\Documents";
        if (dirExistsW(docs)) return docs;
        return prof;
    }
    return L"C:\\";
}
static std::wstring projectLabelFor(int pType, int glMode)
{
    if (pType == 0) return L"Python";
    if (pType == 1) return (glMode == 0) ? L"C++ (Normal)" : L"C++ (CMake)";
    if (glMode == 0) return L"OpenGL (CMake C++)";
    if (glMode == 1) return L"OpenGL (VS C++)";
    return L"OpenGL (manual)";
}
static std::wstring detectProjectLabel(const std::wstring &dir)
{
    bool hasSln = false, hasCmake = fileExists(joinPath(dir, L"CMakeLists.txt"));
    bool hasPy = fileExists(joinPath(dir, L"main.py")), hasGl = false, hasCpp = false;
    WIN32_FIND_DATAW fd{};
    HANDLE hf = FindFirstFileW(joinPath(dir, L"*").c_str(), &fd);
    if (hf != INVALID_HANDLE_VALUE)
    {
        do
        {
            if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0) continue;
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
            std::wstring e = fileExtLower(fd.cFileName);
            if (e == L"sln" || e == L"slnx") hasSln = true;
            else if (e == L"py") hasPy = true;
            else if (e == L"cpp" || e == L"cc" || e == L"cxx") hasCpp = true;
        } while (FindNextFileW(hf, &fd));
        FindClose(hf);
    }
    if (dirExistsW(joinPath(dir, L"include\\GLFW")) || dirExistsW(joinPath(dir, L"include\\glad")) ||
        !findSubdirWithFile(joinPath(dir, L"third_party"), L"glfw3.h", 4).empty()) hasGl = true;
    std::wstring mainCpp = joinPath(dir, L"src\\main.cpp");
    if (!hasGl && fileExists(mainCpp))
    {
        std::ifstream in(mainCpp.c_str(), std::ios::binary);
        if (in)
        {
            std::string buf(65536, '\0');
            in.read(&buf[0], (std::streamsize)buf.size());
            buf.resize((size_t)in.gcount());
            if (buf.find("GLFW/glfw3.h") != std::string::npos || buf.find("glad/glad.h") != std::string::npos || buf.find("GL/gl.h") != std::string::npos)
                hasGl = true;
        }
        hasCpp = true;
    }
    if (hasGl && hasSln) return L"OpenGL (VS C++)";
    if (hasGl && hasCmake) return L"OpenGL (CMake C++)";
    if (hasGl) return L"OpenGL (manual)";
    if (hasPy && !hasCpp && !hasCmake && !hasSln) return L"Python";
    if (hasCpp || hasCmake || hasSln) return L"C++";
    return L"Project";
}
static std::wstring projModeLabel(int mode)
{
    switch (mode)
    {
        case 0: return L"C++ (Normal)";
        case 1: return L"C++ (CMake)";
        case 2: return L"OpenGL (manual)";
        case 3: return L"OpenGL (CMake C++)";
        case 4: return L"OpenGL (VS Light)";
        case 5: return L"OpenGL (MS VS)";
        default: return L"C++ (Normal)";
    }
}
static std::wstring projectSettingsPath() { return catppDataDir() + L"\\project_settings.ini"; }
static int detectProjModeFromDir(const std::wstring &dir)
{
    if (dir.empty() || !dirExistsW(dir)) return 0;
    bool hasCmake = fileExists(joinPath(dir, L"CMakeLists.txt"));
    bool hasGlfwSrc = dirExistsW(joinPath(dir, L"third_party\\glfw")) || !findSubdirWithFile(joinPath(dir, L"third_party"), L"glfw3.h", 4).empty();
    bool hasGlLib = fileExists(joinPath(dir, L"libs\\glfw3.lib")) || fileExists(joinPath(dir, L"libs\\libglfw3.a"));
    bool hasSln = false;
    WIN32_FIND_DATAW fd{};
    HANDLE hf = FindFirstFileW((dir + L"\\*.sln*").c_str(), &fd);
    if (hf != INVALID_HANDLE_VALUE) { hasSln = true; FindClose(hf); }
    if (hasSln && (hasGlLib || hasGlfwSrc)) return 4;
    if (hasCmake && (hasGlfwSrc || hasGlLib)) return 3;
    if (hasCmake) return 1;
    if (hasGlLib || dirExistsW(joinPath(dir, L"include\\GLFW"))) return 2;
    return 0;
}
static void loadProjectSettingsFor(const std::wstring &dir)
{
    gProjMode = detectProjModeFromDir(dir);
    gProjCxxStd = 20;
    if (dir.empty()) return;
    std::wstring cmTxt;
    if (readFileUtf8Wide(joinPath(dir, L"CMakeLists.txt"), cmTxt))
    {
        if (cmTxt.find(L"CMAKE_CXX_STANDARD 23") != std::wstring::npos) gProjCxxStd = 23;
        else if (cmTxt.find(L"CMAKE_CXX_STANDARD 17") != std::wstring::npos) gProjCxxStd = 17;
        else if (cmTxt.find(L"CMAKE_CXX_STANDARD 20") != std::wstring::npos) gProjCxxStd = 20;
    }
    std::wstring txt;
    if (!readFileUtf8Wide(projectSettingsPath(), txt)) return;
    std::wstring cleanDir = dir;
    while (cleanDir.size() > 3 && (cleanDir.back() == L'\\' || cleanDir.back() == L'/')) cleanDir.pop_back();
    size_t i = 0;
    while (i < txt.size())
    {
        size_t e = txt.find(L'\n', i);
        if (e == std::wstring::npos) e = txt.size();
        std::wstring ln = txt.substr(i, e - i);
        if (!ln.empty() && ln.back() == L'\r') ln.pop_back();
        i = (e < txt.size()) ? e + 1 : txt.size();
        size_t t1 = ln.find(L'\t');
        if (t1 == std::wstring::npos) continue;
        size_t t2 = ln.find(L'\t', t1 + 1);
        if (t2 == std::wstring::npos) continue;
        std::wstring p = ln.substr(t2 + 1);
        if (_wcsicmp(p.c_str(), cleanDir.c_str()) == 0)
        {
            int m = _wtoi(ln.substr(0, t1).c_str());
            int s = _wtoi(ln.substr(t1 + 1, t2 - t1 - 1).c_str());
            if (m >= 0 && m <= 5) gProjMode = m;
            if (s == 17 || s == 20 || s == 23) gProjCxxStd = s;
            break;
        }
    }
}
static void saveProjectSettingsFor(const std::wstring &dir, int mode, int cxxStd)
{
    if (dir.empty()) return;
    CreateDirectoryW(catppDataDir().c_str(), NULL);
    std::wstring cleanDir = dir;
    while (cleanDir.size() > 3 && (cleanDir.back() == L'\\' || cleanDir.back() == L'/')) cleanDir.pop_back();
    std::wstring txt;
    readFileUtf8Wide(projectSettingsPath(), txt);
    std::string out;
    size_t i = 0;
    while (i < txt.size())
    {
        size_t e = txt.find(L'\n', i);
        if (e == std::wstring::npos) e = txt.size();
        std::wstring ln = txt.substr(i, e - i);
        if (!ln.empty() && ln.back() == L'\r') ln.pop_back();
        i = (e < txt.size()) ? e + 1 : txt.size();
        size_t t1 = ln.find(L'\t');
        size_t t2 = (t1 == std::wstring::npos) ? std::wstring::npos : ln.find(L'\t', t1 + 1);
        if (t2 == std::wstring::npos) continue;
        if (_wcsicmp(ln.substr(t2 + 1).c_str(), cleanDir.c_str()) != 0)
            out += toUtf8(ln) + "\n";
    }
    out += std::to_string(mode) + "\t" + std::to_string(cxxStd) + "\t" + toUtf8(cleanDir) + "\n";
    writeUtf8Atomic(projectSettingsPath(), out);
    gProjMode = mode;
    gProjCxxStd = cxxStd;
}
static std::wstring recentProjectsPath() { return catppDataDir() + L"\\recent_projects.ini"; }
static void saveRecentProjects()
{
    CreateDirectoryW(catppDataDir().c_str(), NULL);
    auto cleanField = [](std::wstring s) {
        for (auto &c : s) if (c == L'\t' || c == L'\r' || c == L'\n') c = L' ';
        return s;
    };
    std::string out;
    for (const auto &rp : gRecentProjects)
        out += toUtf8(cleanField(rp.name)) + "\t" + toUtf8(cleanField(rp.label)) + "\t" + toUtf8(cleanField(rp.path)) + "\n";
    writeUtf8Atomic(recentProjectsPath(), out);
}
static void loadRecentProjects()
{
    gRecentProjects.clear();
    std::wstring txt;
    if (!readFileUtf8Wide(recentProjectsPath(), txt)) return;
    size_t i = 0;
    while (i < txt.size() && gRecentProjects.size() < 25)
    {
        size_t e = txt.find(L'\n', i);
        if (e == std::wstring::npos) e = txt.size();
        std::wstring ln = txt.substr(i, e - i);
        if (!ln.empty() && ln.back() == L'\r') ln.pop_back();
        i = (e < txt.size()) ? e + 1 : txt.size();
        size_t t1 = ln.find(L'\t');
        if (t1 == std::wstring::npos) continue;
        size_t t2 = ln.find(L'\t', t1 + 1);
        if (t2 == std::wstring::npos) continue;
        RecentProject rp{ln.substr(0, t1), ln.substr(t2 + 1), ln.substr(t1 + 1, t2 - t1 - 1)};
        // Skip only local fixed-drive missing dirs; keep network/offline paths so they aren't wiped.
        if (!rp.path.empty())
        {
            bool isUnc = (rp.path.size() >= 2 && rp.path[0] == L'\\' && rp.path[1] == L'\\');
            bool keep = isUnc || (rp.path.size() >= 3 && rp.path[1] == L':' && GetDriveTypeW(rp.path.substr(0, 3).c_str()) != DRIVE_FIXED) || dirExistsW(rp.path);
            if (keep) gRecentProjects.push_back(std::move(rp));
        }
    }
}
static void recordRecentProject(const std::wstring &dir, const std::wstring &name, const std::wstring &label)
{
    if (dir.empty()) return;
    std::wstring cleanDir = dir;
    while (cleanDir.size() > 3 && (cleanDir.back() == L'\\' || cleanDir.back() == L'/')) cleanDir.pop_back();
    std::wstring nm = name;
    if (nm.empty())
    {
        size_t sl = cleanDir.find_last_of(L"\\/");
        nm = (sl == std::wstring::npos) ? cleanDir : cleanDir.substr(sl + 1);
    }
    std::wstring lbl = label.empty() ? detectProjectLabel(cleanDir) : label;
    gRecentProjects.erase(std::remove_if(gRecentProjects.begin(), gRecentProjects.end(), [&](const RecentProject &r) {
        return _wcsicmp(r.path.c_str(), cleanDir.c_str()) == 0;
    }), gRecentProjects.end());
    gRecentProjects.insert(gRecentProjects.begin(), {nm, cleanDir, lbl});
    if (gRecentProjects.size() > 25) gRecentProjects.resize(25);
    saveRecentProjects();
}
struct MsBuildInfo;
static const MsBuildInfo &probeMsBuild();
static std::wstring captureCmdOut(const std::wstring &cmdLine, int maxBytes = 262144, int waitMs = 15000, std::atomic<bool> *cancelFlag = NULL, HANDLE *procSlot = NULL, CRITICAL_SECTION *slotCS = NULL);
static DWORD WINAPI toolInfoProbeProc(LPVOID)
{
    std::wstring cm = findCMake();
    std::wstring msg;
    if (cm.empty()) msg = L"CMake not found \u2014 CatPP will prompt to install portable CMake";
    else
    {
        std::wstring ver = captureCmdOut(winQuoteArg(cm) + L" --version", 512, 3000);
        size_t nl = ver.find_first_of(L"\r\n");
        if (nl != std::wstring::npos) ver.resize(nl);
        if (ver.rfind(L"cmake version ", 0) == 0) ver = L"CMake " + ver.substr(14);
        if (ver.empty()) ver = L"CMake";
        msg = ver + L" detected";
    }
    probeMsBuild();
    gMsBuildReady = true;
    if (gInstCSInit) { EnterCriticalSection(&gInstCS); gStartCmakeInfo = msg; LeaveCriticalSection(&gInstCS); }
    else gStartCmakeInfo = msg;
    gToolInfoProbing = false;
    if (!gClosing && hMain) PostMessageW(hMain, WM_APP_TOOLINF, 0, 0);
    return 0;
}
static void refreshStartCmakeInfo()
{
    if (gToolInfoProbing.exchange(true)) return;
    HANDLE ht = CreateThread(NULL, 0, toolInfoProbeProc, NULL, 0, NULL);
    if (ht) CloseHandle(ht); else gToolInfoProbing = false;
}
static std::wstring iconFileForLabel(const std::wstring &lbl)
{
    if (lbl == L"Python") return L"main.py";
    if (lbl.find(L"VS C++") != std::wstring::npos) return L"app.slnx";
    if (lbl.find(L"CMake") != std::wstring::npos) return L"CMakeLists.txt";
    return L"main.cpp";
}
static void clearEditorAc();
static void openStartMenu(int page)
{
    loadRecentProjects();
    gStartOpen = true;
    gStartPage = page;
    gStartGlVerDrop = false; gStartGlVerHover = -1;
    if (gStartDir.empty()) gStartDir = defaultProjectsDir();
    gStartEditField = (page == 0) ? 12 : 0;
    gStartSelProj = std::clamp(gStartSelProj, 0, std::max(0, (int)gRecentProjects.size() - 1));
    gStartScroll = 0; gStartScrollAnim = 0.0; gStartWheelAcc = 0; gStartHover = -1;
    gStartFormScroll = 0; gStartFormWheelAcc = 0; gStartFormMaxScroll = 0;
    gSettingsOpen = false; gShortcutsOpen = false; gQuickOpen = false; gPickOpen = false; gMenuOpen = -1; gCtxOpen = 0;
    gExpPromptMode = 0; gFindOpen = gReplaceOpen = gGotoOpen = false; clearEditorAc();
    if (page == 0) syncInCursor(12, gStartName, true);
    refreshStartCmakeInfo();
}
static std::wstring findPython()
{
    std::vector<std::wstring> cands = {
        exeDir() + L"\\python.exe",
        L"C:\\msys64\\mingw64\\bin\\python.exe",
        L"C:\\msys64\\ucrt64\\bin\\python.exe",
    };
    std::wstring p = findFirstExisting(cands, L"python.exe");
    if (!p.empty()) return p;
    return findFirstExisting({}, L"py.exe");
}
static void copyDirTreeW(const std::wstring &src, const std::wstring &dst)
{
    if (!dirExistsW(src)) return;
    CreateDirectoryW(dst.c_str(), NULL);
    WIN32_FIND_DATAW fd{};
    HANDLE hf = FindFirstFileW(joinPath(src, L"*").c_str(), &fd);
    if (hf == INVALID_HANDLE_VALUE) return;
    do
    {
        std::wstring nm = fd.cFileName;
        if (nm == L"." || nm == L".." || _wcsicmp(nm.c_str(), L".git") == 0) continue;
        std::wstring sf = joinPath(src, nm), df = joinPath(dst, nm);
        if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && !(fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT))
            copyDirTreeW(sf, df);
        else
            CopyFileW(sf.c_str(), df.c_str(), FALSE);
    } while (FindNextFileW(hf, &fd));
    FindClose(hf);
}
static void ensureDirTreeW(const std::wstring &dir)
{
    std::wstring cur;
    for (size_t i = 0; i < dir.size(); i++)
    {
        wchar_t c = dir[i];
        if ((c == L'\\' || c == L'/') && cur.size() > 3) CreateDirectoryW(cur.c_str(), NULL);
        cur.push_back(c);
    }
    if (!cur.empty()) CreateDirectoryW(cur.c_str(), NULL);
}
static long long dirSizeBytes(const std::wstring &dir)
{
    long long total = 0;
    std::vector<std::wstring> stack = {dir};
    while (!stack.empty())
    {
        std::wstring d = std::move(stack.back()); stack.pop_back();
        WIN32_FIND_DATAW fd{};
        HANDLE hf = FindFirstFileW(joinPath(d, L"*").c_str(), &fd);
        if (hf == INVALID_HANDLE_VALUE) continue;
        do
        {
            if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0) continue;
            if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && !(fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT))
                stack.push_back(joinPath(d, fd.cFileName));
            else
                total += ((long long)fd.nFileSizeHigh << 32) | fd.nFileSizeLow;
        } while (FindNextFileW(hf, &fd));
        FindClose(hf);
    }
    return total;
}
static std::wstring captureCmdOut(const std::wstring &cmdLine, int maxBytes, int waitMs, std::atomic<bool> *cancelFlag, HANDLE *procSlot, CRITICAL_SECTION *slotCS)
{
    HANDLE hp = NULL, hi = NULL, ho = NULL;
    if (!spawnPiped(cmdLine, L"", hp, hi, ho, L"", NULL, false)) return L"";
    CloseHandle(hi);
    if (procSlot && slotCS) { EnterCriticalSection(slotCS); *procSlot = hp; LeaveCriticalSection(slotCS); }
    std::string raw, carry;
    char buf[4096];
    DWORD startTick = GetTickCount();
    while ((int)raw.size() < maxBytes)
    {
        if (gClosing || (cancelFlag && cancelFlag->load())) { TerminateProcess(hp, 1); break; }
        if (GetTickCount() - startTick >= (DWORD)waitMs) { TerminateProcess(hp, 1); break; }
        DWORD avail = 0;
        if (!PeekNamedPipe(ho, NULL, 0, NULL, &avail, NULL)) break;
        if (avail == 0)
        {
            if (WaitForSingleObject(hp, 25) == WAIT_OBJECT_0)
            {
                if (!PeekNamedPipe(ho, NULL, 0, NULL, &avail, NULL) || avail == 0) break;
            }
            else continue;
        }
        DWORD toRead = (DWORD)std::min<size_t>({sizeof(buf), (size_t)avail, (size_t)(maxBytes - (int)raw.size())});
        DWORD got = 0;
        if (!ReadFile(ho, buf, toRead, &got, NULL) || got == 0) break;
        raw += decodeUtf8Carry(carry, buf, got);
    }
    if (!carry.empty() && (int)raw.size() < maxBytes) raw += carry;
    CloseHandle(ho);
    WaitForSingleObject(hp, 1500);
    if (procSlot && slotCS) { EnterCriticalSection(slotCS); if (*procSlot == hp) *procSlot = NULL; LeaveCriticalSection(slotCS); }
    CloseHandle(hp);
    return fromUtf8(raw);
}
static std::wstring captureCmdFirstLine(const std::wstring &cmdLine, std::atomic<bool> *cancelFlag = NULL, HANDLE *procSlot = NULL, CRITICAL_SECTION *slotCS = NULL)
{
    std::wstring w = captureCmdOut(cmdLine, 8192, 10000, cancelFlag, procSlot, slotCS);
    size_t nl = w.find_first_of(L"\r\n");
    if (nl != std::wstring::npos) w.resize(nl);
    while (!w.empty() && iswspace(w.back())) w.pop_back();
    while (!w.empty() && iswspace(w.front())) w.erase(w.begin());
    return w;
}
static std::string jsonFindStr(const std::string &j, const char *key, size_t startPos = 0, size_t endPos = std::string::npos)
{
    size_t lim = std::min(j.size(), endPos);
    std::string pat = std::string("\"") + key + "\"";
    size_t p = startPos;
    while (p < lim && (p = j.find(pat, p)) != std::string::npos && p < lim)
    {
        size_t q = p + pat.size();
        while (q < lim && (j[q] == ' ' || j[q] == '\t' || j[q] == '\r' || j[q] == '\n')) q++;
        if (q >= lim || j[q] != ':') { p += pat.size(); continue; }
        q++;
        while (q < lim && (j[q] == ' ' || j[q] == '\t' || j[q] == '\r' || j[q] == '\n')) q++;
        if (q >= lim || j[q] != '"') return "";
        q++;
        std::string out;
        while (q < lim)
        {
            char c = j[q++];
            if (c == '\\' && q < lim) { char esc = j[q++]; out.push_back(esc); continue; }
            if (c == '"') return out;
            out.push_back(c);
        }
        return "";
    }
    return "";
}
static long long jsonFindInt(const std::string &j, const char *key, size_t startPos = 0, size_t endPos = std::string::npos)
{
    size_t lim = std::min(j.size(), endPos);
    std::string pat = std::string("\"") + key + "\"";
    size_t p = startPos;
    while (p < lim && (p = j.find(pat, p)) != std::string::npos && p < lim)
    {
        size_t q = p + pat.size();
        while (q < lim && (j[q] == ' ' || j[q] == '\t' || j[q] == '\r' || j[q] == '\n')) q++;
        if (q >= lim || j[q] != ':') { p += pat.size(); continue; }
        q++;
        while (q < lim && (j[q] == ' ' || j[q] == '\t' || j[q] == '\r' || j[q] == '\n')) q++;
        long long val = 0;
        while (q < lim && j[q] >= '0' && j[q] <= '9')
        {
            int d = j[q++] - '0';
            if (val > (LLONG_MAX - d) / 10) return LLONG_MAX;
            val = val * 10 + d;
        }
        return val;
    }
    return 0;
}
static bool jsonFindReleaseAsset(const std::string &j, const char *substr, const char *suffix, bool skipLlvm, std::string &outTag, std::string &outUrl, long long &outSize)
{
    outTag = jsonFindStr(j, "tag_name");
    size_t arr = j.find("\"assets\"");
    if (arr == std::string::npos) return false;
    size_t pos = j.find('[', arr);
    if (pos == std::string::npos) return false;
    std::string subLo = substr ? substr : "", sfxLo = suffix ? suffix : "";
    for (auto &c : subLo) c = (char)tolower((unsigned char)c);
    for (auto &c : sfxLo) c = (char)tolower((unsigned char)c);
    while (pos < j.size())
    {
        size_t ob = j.find('{', pos);
        if (ob == std::string::npos) break;
        int depth = 0; bool inS = false; size_t oe = ob;
        for (; oe < j.size(); oe++)
        {
            char c = j[oe];
            if (inS) { if (c == '\\' && oe + 1 < j.size()) oe++; else if (c == '"') inS = false; continue; }
            if (c == '"') { inS = true; continue; }
            if (c == '{') depth++;
            else if (c == '}' && --depth == 0) break;
        }
        if (oe >= j.size()) break;
        std::string nm = jsonFindStr(j, "name", ob, oe + 1);
        std::string lo = nm;
        for (auto &c : lo) c = (char)tolower((unsigned char)c);
        bool matchSub = subLo.empty() || lo.find(subLo) != std::string::npos;
        bool matchSfx = sfxLo.empty() || (lo.size() >= sfxLo.size() && lo.compare(lo.size() - sfxLo.size(), sfxLo.size(), sfxLo) == 0);
        if (matchSub && matchSfx && (!skipLlvm || lo.find("llvm") == std::string::npos))
        {
            std::string url = jsonFindStr(j, "browser_download_url", ob, oe + 1);
            long long sz = jsonFindInt(j, "size", ob, oe + 1);
            std::wstring wu = fromUtf8(url);
            if (isSafeUrl(wu, L"https://github.com/")) { outUrl = url; outSize = sz; return true; }
        }
        pos = oe + 1;
    }
    return false;
}
static long long fetchHeadContentLen(const std::wstring &url, std::atomic<bool> *cancelFlag = NULL, HANDLE *procSlot = NULL, CRITICAL_SECTION *slotCS = NULL)
{
    if (!isSafeUrl(url, L"https://")) return 0;
    std::wstring curl = systemToolPath(L"curl.exe");
    std::wstring hdr = captureCmdOut(winQuoteArg(curl) + L" -sIL -m 12 " + winQuoteArg(url), 16384, 15000, cancelFlag, procSlot, slotCS);
    long long best = 0;
    size_t i = 0;
    while (i < hdr.size())
    {
        size_t e = hdr.find(L'\n', i);
        if (e == std::wstring::npos) e = hdr.size();
        std::wstring ln = toLowerW(hdr.substr(i, e - i));
        if (ln.rfind(L"content-length:", 0) == 0)
        {
            long long v = 0;
            for (size_t k = 15; k < ln.size(); k++)
                if (ln[k] >= L'0' && ln[k] <= L'9') { int d = ln[k] - L'0'; if (v <= (LLONG_MAX - d) / 10) v = v * 10 + d; }
            if (v > 0) best = v;
        }
        i = (e < hdr.size()) ? e + 1 : hdr.size();
    }
    return best;
}
static std::wstring resolveLatestGlfwTag(std::atomic<bool> *cancelFlag = NULL, HANDLE *procSlot = NULL, CRITICAL_SECTION *slotCS = NULL)
{
    std::wstring curl = systemToolPath(L"curl.exe");
    std::wstring hdr = captureCmdOut(winQuoteArg(curl) + L" -sI -m 12 \"https://github.com/glfw/glfw/releases/latest\"", 8192, 15000, cancelFlag, procSlot, slotCS);
    size_t i = 0;
    while (i < hdr.size())
    {
        size_t e = hdr.find(L'\n', i);
        if (e == std::wstring::npos) e = hdr.size();
        std::wstring ln = hdr.substr(i, e - i);
        while (!ln.empty() && iswspace(ln.back())) ln.pop_back();
        std::wstring lo = toLowerW(ln);
        if (lo.rfind(L"location:", 0) == 0)
        {
            std::wstring loc = ln.substr(9);
            while (!loc.empty() && iswspace(loc.front())) loc.erase(loc.begin());
            if (isSafeUrl(loc, L"https://github.com/glfw/glfw/releases/tag/"))
            {
                std::wstring tag = loc.substr(wcslen(L"https://github.com/glfw/glfw/releases/tag/"));
                if (!tag.empty() && (tag[0] == L'v' || tag[0] == L'V')) tag.erase(tag.begin());
                if (isSafeGlfwTag(tag)) return tag;
            }
        }
        i = (e < hdr.size()) ? e + 1 : hdr.size();
    }
    return L"";
}
static bool verNewer(const std::wstring &a, const std::wstring &b)
{
    size_t ia = 0, ib = 0;
    while (ia < a.size() || ib < b.size())
    {
        long va = 0, vb = 0;
        while (ia < a.size() && iswdigit(a[ia])) va = va * 10 + (a[ia++] - L'0');
        while (ib < b.size() && iswdigit(b[ib])) vb = vb * 10 + (b[ib++] - L'0');
        if (va != vb) return va > vb;
        while (ia < a.size() && !iswdigit(a[ia])) ia++;
        while (ib < b.size() && !iswdigit(b[ib])) ib++;
    }
    return a > b;
}
static std::wstring cachedGlfwDirFor(const std::wstring &tag)
{
    return joinPath(joinPath(catppDataDir(), L"deps"), L"glfw-" + tag);
}
static std::wstring cachedGladDirFor(int glVerIdx)
{
    const auto &v = kGlVers[std::clamp(glVerIdx, 0, kNumGlVers - 1)];
    return joinPath(joinPath(catppDataDir(), L"deps"), std::wstring(L"glad-") + v.apiVer + L"-" + v.profile);
}
static std::wstring findNewestCachedGlfwTag()
{
    std::wstring deps = joinPath(catppDataDir(), L"deps");
    std::wstring best;
    WIN32_FIND_DATAW fd{};
    HANDLE hf = FindFirstFileW(joinPath(deps, L"glfw-*").c_str(), &fd);
    if (hf != INVALID_HANDLE_VALUE)
    {
        do
        {
            if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) continue;
            std::wstring nm = fd.cFileName;
            std::wstring tag = nm.substr(5);
            if (isSafeGlfwTag(tag) && fileExists(joinPath(joinPath(deps, nm), L"CMakeLists.txt")))
                if (best.empty() || verNewer(tag, best)) best = tag;
        } while (FindNextFileW(hf, &fd));
        FindClose(hf);
    }
    return best;
}
struct MsBuildInfo { bool probed = false; std::wstring exe, vsPath, toolset, cmakeGen; };
static MsBuildInfo gMsBuildInfo;
static std::once_flag gMsBuildOnce;
static const MsBuildInfo &probeMsBuild()
{
    std::call_once(gMsBuildOnce, []() {
        MsBuildInfo &info = gMsBuildInfo;
        info.probed = true;
        std::wstring pf86 = safeGetEnvVar(L"ProgramFiles(x86)");
        if (pf86.empty()) pf86 = L"C:\\Program Files (x86)";
        std::wstring vsw = pf86 + L"\\Microsoft Visual Studio\\Installer\\vswhere.exe";
        if (!fileExists(vsw)) return;
        std::wstring vsPath = captureCmdFirstLine(winQuoteArg(vsw) + L" -latest -products * -requires Microsoft.Component.MSBuild -property installationPath");
        if (vsPath.empty()) return;
        std::wstring msb = vsPath + L"\\MSBuild\\Current\\Bin\\MSBuild.exe";
        if (!fileExists(msb)) return;
        info.vsPath = vsPath;
        info.exe = msb;
        struct GenMap { const wchar_t *vc, *ts, *gen; };
        static const GenMap kMaps[] = {
            {L"v180", L"v145", L"Visual Studio 18 2026"},
            {L"v170", L"v143", L"Visual Studio 17 2022"},
            {L"v160", L"v142", L"Visual Studio 16 2019"},
            {L"v150", L"v141", L"Visual Studio 15 2017"},
        };
        for (const auto &m : kMaps)
        {
            std::wstring tsDir = vsPath + L"\\MSBuild\\Microsoft\\VC\\" + m.vc + L"\\Platforms\\x64\\PlatformToolsets\\" + m.ts;
            if (dirExistsW(tsDir)) { info.toolset = m.ts; info.cmakeGen = m.gen; break; }
        }
        if (info.toolset.empty())
        {
            if (vsPath.find(L"\\18\\") != std::wstring::npos) { info.toolset = L"v145"; info.cmakeGen = L"Visual Studio 18 2026"; }
            else if (vsPath.find(L"\\2022\\") != std::wstring::npos || vsPath.find(L"\\17\\") != std::wstring::npos) { info.toolset = L"v143"; info.cmakeGen = L"Visual Studio 17 2022"; }
            else if (vsPath.find(L"\\2019\\") != std::wstring::npos) { info.toolset = L"v142"; info.cmakeGen = L"Visual Studio 16 2019"; }
            else { info.toolset = L"v143"; info.cmakeGen = L"Visual Studio 17 2022"; }
        }
    });
    return gMsBuildInfo;
}
static std::wstring xmlUnescape(std::wstring s)
{
    auto rep = [&](const wchar_t *a, const wchar_t *b) {
        size_t p = 0, al = wcslen(a), bl = wcslen(b);
        while ((p = s.find(a, p)) != std::wstring::npos) { s.replace(p, al, b); p += bl; }
    };
    rep(L"&lt;", L"<"); rep(L"&gt;", L">"); rep(L"&quot;", L"\""); rep(L"&apos;", L"'"); rep(L"&amp;", L"&");
    return s;
}
static std::wstring xmlEscape(const std::wstring &s)
{
    std::wstring o; o.reserve(s.size() + 8);
    for (wchar_t c : s)
    {
        if (c < 0x20 && c != L'\t' && c != L'\r' && c != L'\n') continue;
        if (c == L'&') o += L"&amp;";
        else if (c == L'<') o += L"&lt;";
        else if (c == L'>') o += L"&gt;";
        else if (c == L'"') o += L"&quot;";
        else if (c == L'\'') o += L"&apos;";
        else o.push_back(c);
    }
    return o;
}
static std::wstring stripXmlComments(const std::wstring &xml)
{
    std::wstring out; out.reserve(xml.size());
    size_t i = 0;
    while (i < xml.size())
    {
        size_t p = xml.find(L"<!--", i);
        if (p == std::wstring::npos) { out.append(xml, i, std::wstring::npos); break; }
        out.append(xml, i, p - i);
        size_t e = xml.find(L"-->", p + 4);
        if (e == std::wstring::npos) break;
        i = e + 3;
    }
    return out;
}
static std::wstring makeDetGuid(const std::wstring &seed)
{
    uint64_t h1 = 1469598103934665603ULL, h2 = 0x9E3779B97F4A7C15ULL;
    for (wchar_t c : seed) { h1 ^= (uint64_t)c; h1 *= 1099511628211ULL; h2 ^= (uint64_t)c + 0x9E3779B9ULL + (h2 << 6) + (h2 >> 2); }
    wchar_t g[48];
    swprintf(g, 48, L"%08X-%04X-%04X-%04X-%012llX",
             (unsigned)(h1 >> 32), (unsigned)((h1 >> 16) & 0xFFFF),
             (unsigned)((h1 & 0x0FFF) | 0x4000), (unsigned)(((h2 >> 48) & 0x3FFF) | 0x8000),
             (unsigned long long)(h2 & 0xFFFFFFFFFFFFULL));
    return g;
}
static std::wstring resolveRelPath(const std::wstring &baseDir, std::wstring rel)
{
    for (auto &c : rel) if (c == L'/') c = L'\\';
    if (rel.empty()) return L"";
    if ((rel.size() >= 2 && iswalpha(rel[0]) && rel[1] == L':') ||
        (rel.size() >= 2 && rel[0] == L'\\' && rel[1] == L'\\')) return rel;
    std::wstring joined = joinPath(baseDir, rel);
    DWORD need = GetFullPathNameW(joined.c_str(), 0, NULL, NULL);
    if (need > 0)
    {
        std::wstring full(need, L'\0');
        DWORD got = GetFullPathNameW(joined.c_str(), need, &full[0], NULL);
        if (got > 0 && got < need) { full.resize(got); return full; }
    }
    return joined;
}
static std::wstring xmlAttrValue(std::wstring_view tag, std::wstring_view attr)
{
    size_t p = 0;
    while ((p = tag.find(attr, p)) != std::wstring_view::npos)
    {
        bool leftOk = (p > 0 && iswspace(tag[p - 1]));
        size_t q = p + attr.size();
        while (q < tag.size() && iswspace(tag[q])) q++;
        if (leftOk && q < tag.size() && tag[q] == L'=')
        {
            q++;
            while (q < tag.size() && iswspace(tag[q])) q++;
            if (q >= tag.size() || (tag[q] != L'"' && tag[q] != L'\'')) return L"";
            wchar_t qc = tag[q++];
            size_t e = tag.find(qc, q);
            if (e == std::wstring_view::npos) return L"";
            return xmlUnescape(std::wstring(tag.substr(q, e - q)));
        }
        p += attr.size();
    }
    return L"";
}
static std::wstring xmlFirstTagText(const std::wstring &xml, const wchar_t *tag)
{
    std::wstring open = L"<" + std::wstring(tag);
    std::wstring close = L"</" + std::wstring(tag) + L">";
    size_t p = 0;
    while ((p = xml.find(open, p)) != std::wstring::npos)
    {
        size_t after = p + open.size();
        if (after < xml.size() && (xml[after] == L'>' || iswspace(xml[after])))
        {
            size_t gt = xml.find(L'>', after);
            if (gt == std::wstring::npos) break;
            if (gt > p && xml[gt - 1] == L'/') { p = gt + 1; continue; }
            size_t e = xml.find(close, gt + 1);
            if (e != std::wstring::npos) return xmlUnescape(xml.substr(gt + 1, e - gt - 1));
        }
        p = after;
    }
    return L"";
}
struct VcxInfo
{
    std::wstring configType = L"Application", targetName, cxxStd;
    std::vector<std::wstring> sources, incDirs, libDirs, libs, defs;
};
static bool isUtilityProjName(const std::wstring &nm)
{
    std::wstring lo = toLowerW(nm);
    return lo == L"zero_check" || lo == L"all_build" || lo == L"install" || lo == L"package" ||
           lo == L"run_tests" || lo == L"continuous" || lo == L"experimental" || lo == L"nightly" ||
           lo == L"nightlymemorycheck";
}
static bool parseVcxproj(const std::wstring &vcxPath, VcxInfo &out, const std::wstring &slnDir)
{
    std::wstring xmlRaw;
    if (!readFileUtf8Wide(vcxPath, xmlRaw) || xmlRaw.empty()) return false;
    std::wstring xml = stripXmlComments(xmlRaw);
    std::wstring projDir = dirOfPath(vcxPath);
    auto expandMacros = [&](std::wstring s) {
        auto rep = [&](const wchar_t *m, const std::wstring &v) {
            size_t p = 0, ml = wcslen(m);
            while ((p = s.find(m, p)) != std::wstring::npos) { s.replace(p, ml, v); p += v.size(); }
        };
        std::wstring sd = slnDir.empty() ? projDir : slnDir;
        if (!sd.empty() && sd.back() != L'\\' && sd.back() != L'/') sd.push_back(L'\\');
        std::wstring pd = projDir;
        if (!pd.empty() && pd.back() != L'\\' && pd.back() != L'/') pd.push_back(L'\\');
        rep(L"$(SolutionDir)", sd);
        rep(L"$(ProjectDir)", pd);
        return s;
    };
    std::wstring ct = xmlFirstTagText(xml, L"ConfigurationType");
    if (!ct.empty()) out.configType = ct;
    out.targetName = xmlFirstTagText(xml, L"TargetName");
    out.cxxStd = xmlFirstTagText(xml, L"LanguageStandard");
    auto splitSemi = [&](std::wstring s, std::vector<std::wstring> &dst, bool skipMacro) {
        size_t i = 0;
        while (i < s.size())
        {
            size_t j = s.find(L';', i);
            if (j == std::wstring::npos) j = s.size();
            std::wstring tok = expandMacros(s.substr(i, j - i));
            while (!tok.empty() && iswspace(tok.front())) tok.erase(tok.begin());
            while (!tok.empty() && iswspace(tok.back())) tok.pop_back();
            if (!tok.empty() && (!skipMacro || tok.find(L"%(") == std::wstring::npos))
            {
                bool dup = false;
                for (const auto &x : dst) if (_wcsicmp(x.c_str(), tok.c_str()) == 0) { dup = true; break; }
                if (!dup) dst.push_back(tok);
            }
            i = j + 1;
        }
    };
    splitSemi(xmlFirstTagText(xml, L"AdditionalIncludeDirectories"), out.incDirs, true);
    splitSemi(xmlFirstTagText(xml, L"AdditionalLibraryDirectories"), out.libDirs, true);
    splitSemi(xmlFirstTagText(xml, L"AdditionalDependencies"), out.libs, true);
    splitSemi(xmlFirstTagText(xml, L"PreprocessorDefinitions"), out.defs, true);
    size_t p = 0;
    while ((p = xml.find(L"<ClCompile", p)) != std::wstring::npos)
    {
        size_t after = p + 10;
        if (after >= xml.size() || (!iswspace(xml[after]) && xml[after] != L'>' && xml[after] != L'/')) { p = after; continue; }
        size_t gt = xml.find(L'>', p);
        if (gt == std::wstring::npos) break;
        std::wstring_view tag(xml.data() + p, gt - p + 1);
        std::wstring inc = xmlAttrValue(tag, L"Include");
        if (!inc.empty() && inc.find(L"$(") == std::wstring::npos) out.sources.push_back(resolveRelPath(projDir, expandMacros(inc)));
        p = gt + 1;
    }
    return true;
}
static bool isSlnPath(const std::wstring &p)
{
    std::wstring e = fileExtLower(p);
    return e == L"sln" || e == L"slnx";
}
static bool parseSolution(const std::wstring &slnPath, SolutionState &out)
{
    std::wstring txt;
    if (!readFileUtf8Wide(slnPath, txt) || txt.empty()) return false;
    out = SolutionState{};
    out.active = true;
    out.path = slnPath;
    out.dir = dirOfPath(slnPath);
    size_t sl = slnPath.find_last_of(L"\\/");
    std::wstring leaf = (sl == std::wstring::npos) ? slnPath : slnPath.substr(sl + 1);
    size_t dt = leaf.rfind(L'.');
    out.name = (dt == std::wstring::npos) ? leaf : leaf.substr(0, dt);
    if (fileExtLower(slnPath) == L"slnx")
    {
        std::wstring sxml = stripXmlComments(txt);
        size_t p = 0;
        while ((p = sxml.find(L"<Project", p)) != std::wstring::npos)
        {
            size_t after = p + 8;
            if (after >= sxml.size() || (!iswspace(sxml[after]) && sxml[after] != L'>' && sxml[after] != L'/')) { p = after; continue; }
            size_t gt = sxml.find(L'>', p);
            if (gt == std::wstring::npos) break;
            std::wstring_view tag(sxml.data() + p, gt - p + 1);
            std::wstring rel = xmlAttrValue(tag, L"Path");
            if (!rel.empty())
            {
                std::wstring full = resolveRelPath(out.dir, rel);
                size_t ps = full.find_last_of(L"\\/");
                std::wstring fn = (ps == std::wstring::npos) ? full : full.substr(ps + 1);
                size_t pd = fn.rfind(L'.');
                std::wstring pname = (pd == std::wstring::npos) ? fn : fn.substr(0, pd);
                VcxInfo vi{};
                parseVcxproj(full, vi, out.dir);
                out.projects.push_back({pname, full, L"", vi.configType});
            }
            p = gt + 1;
        }
    }
    else
    {
        size_t i = 0;
        while (i < txt.size())
        {
            size_t le = txt.find(L'\n', i);
            if (le == std::wstring::npos) le = txt.size();
            std::wstring ln = txt.substr(i, le - i);
            if (!ln.empty() && ln.back() == L'\r') ln.pop_back();
            i = (le < txt.size()) ? le + 1 : txt.size();
            if (ln.rfind(L"Project(\"{", 0) != 0) continue;
            size_t eq = ln.find(L'=');
            if (eq == std::wstring::npos) continue;
            std::vector<std::wstring> qs;
            size_t qp = eq + 1;
            while (qs.size() < 3)
            {
                size_t q0 = ln.find(L'"', qp);
                if (q0 == std::wstring::npos) break;
                size_t q1 = ln.find(L'"', q0 + 1);
                if (q1 == std::wstring::npos) break;
                qs.push_back(ln.substr(q0 + 1, q1 - q0 - 1));
                qp = q1 + 1;
            }
            if (qs.size() >= 2 && fileExtLower(qs[1]) == L"vcxproj")
            {
                std::wstring full = resolveRelPath(out.dir, qs[1]);
                VcxInfo vi{};
                parseVcxproj(full, vi, out.dir);
                out.projects.push_back({qs[0], full, qs.size() >= 3 ? qs[2] : L"", vi.configType});
            }
        }
    }
    return true;
}
static bool activateSolution(const std::wstring &slnPath, bool loadFolder)
{
    SolutionState st;
    if (!parseSolution(slnPath, st)) return false;
    if (loadFolder && !st.dir.empty() && !isPathInsideDir(st.dir, gExpRoot))
        openFolderRoot(st.dir, true);
    gSln = std::move(st);
    return true;
}
static std::wstring dirOfPath(const std::wstring &p)
{
    size_t sl = p.find_last_of(L"\\/");
    if (sl == std::wstring::npos) return L"";
    if (sl <= 2 && p.size() >= 2 && p[1] == L':') return p.substr(0, 3);
    return p.substr(0, sl);
}
static bool isValidCmakeFile(const std::wstring &cmakeListsPath)
{
    if (!fileExists(cmakeListsPath)) return false;
    std::ifstream in(cmakeListsPath.c_str(), std::ios::binary);
    if (!in) return false;
    std::string txt((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    return txt.find("add_executable") != std::string::npos || txt.find("project(") != std::string::npos;
}
static std::wstring findCMakeRoot(const std::wstring &activePath)
{
    // Prefer gExpRoot when the active file lives inside it and gExpRoot itself is a valid CMake project.
    if (!gExpRoot.empty() && isValidCmakeFile(joinPath(gExpRoot, L"CMakeLists.txt")))
    {
        if (activePath.empty() ||
            (_wcsnicmp(activePath.c_str(), gExpRoot.c_str(), gExpRoot.size()) == 0 &&
             (activePath.size() == gExpRoot.size() || gExpRoot.back() == L'\\' ||
              activePath[gExpRoot.size()] == L'\\' || activePath[gExpRoot.size()] == L'/')))
            return gExpRoot;
    }
    if (!activePath.empty())
    {
        std::wstring d = dirOfPath(activePath);
        for (int depth = 0; depth < 10 && !d.empty(); depth++)
        {
            if (isValidCmakeFile(joinPath(d, L"CMakeLists.txt"))) return d;
            std::wstring up = dirOfPath(d);
            if (up.empty() || _wcsicmp(up.c_str(), d.c_str()) == 0) break;
            d = up;
        }
    }
    return L"";
}
static std::wstring parseCmakeTarget(const std::wstring &cmakeRoot)
{
    std::ifstream in(joinPath(cmakeRoot, L"CMakeLists.txt").c_str(), std::ios::binary);
    if (!in) return L"";
    std::string txt((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    auto grabArg = [&](const char *kw) -> std::wstring {
        size_t pos = 0, kwl = strlen(kw);
        while ((pos = txt.find(kw, pos)) != std::string::npos)
        {
            if (pos > 0 && (isalnum((unsigned char)txt[pos - 1]) || txt[pos - 1] == '_')) { pos += kwl; continue; }
            size_t ls = txt.rfind('\n', pos);
            ls = (ls == std::string::npos) ? 0 : ls + 1;
            bool inQ = false, commented = false;
            for (size_t q = ls; q < pos; q++)
            {
                if (txt[q] == '"' && (q == ls || txt[q - 1] != '\\')) inQ = !inQ;
                else if (txt[q] == '#' && !inQ) { commented = true; break; }
            }
            if (commented) { pos += kwl; continue; }
            size_t p = pos + kwl;
            while (p < txt.size() && (txt[p] == ' ' || txt[p] == '\t' || txt[p] == '\r' || txt[p] == '\n')) p++;
            if (p < txt.size() && txt[p] == '(')
            {
                p++;
                while (p < txt.size() && (txt[p] == ' ' || txt[p] == '\t' || txt[p] == '\r' || txt[p] == '\n')) p++;
                if (p < txt.size() && txt[p] == '"') p++;
                size_t e = p;
                while (e < txt.size() && (isalnum((unsigned char)txt[e]) || txt[e] == '_' || txt[e] == '-' || txt[e] == '.')) e++;
                if (e > p)
                    return fromUtf8(txt.substr(p, e - p));
            }
            pos += kwl;
        }
        return L"";
    };
    std::wstring t = grabArg("add_executable");
    if (!t.empty() && t[0] == L'$') t.clear();
    return !t.empty() ? t : grabArg("project");
}
static std::wstring findNewestExe(const std::wstring &root, const std::wstring &preferStem)
{
    std::wstring bestRootPath, bestAnyPath, matchPath;
    ULONGLONG bestRootTime = 0, bestAnyTime = 0, matchTime = 0;
    std::vector<std::pair<std::wstring, int>> stack = {{root, 0}};
    while (!stack.empty())
    {
        auto [dir, depth] = std::move(stack.back());
        stack.pop_back();
        WIN32_FIND_DATAW fd{};
        HANDLE hf = FindFirstFileW(joinPath(dir, L"*").c_str(), &fd);
        if (hf == INVALID_HANDLE_VALUE) continue;
        do
        {
            std::wstring nm = fd.cFileName;
            if (nm == L"." || nm == L"..") continue;
            std::wstring full = joinPath(dir, nm);
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
            {
                if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) &&
                    _wcsicmp(nm.c_str(), L"CMakeFiles") != 0 && _wcsicmp(nm.c_str(), L".git") != 0 &&
                    _wcsicmp(nm.c_str(), L"_deps") != 0 && _wcsicmp(nm.c_str(), L"Testing") != 0)
                    stack.push_back({full, depth + 1});
            }
            else
            {
                std::wstring lo = toLowerW(nm);
                if (lo.size() > 4 && lo.compare(lo.size() - 4, 4, L".exe") == 0)
                {
                    ULONGLONG ft = ((ULONGLONG)fd.ftLastWriteTime.dwHighDateTime << 32) | fd.ftLastWriteTime.dwLowDateTime;
                    std::wstring stem = lo.substr(0, lo.size() - 4);
                    std::wstring relDir = toLowerW(dir.size() > root.size() ? dir.substr(root.size()) : L"");
                    bool isSubSample = (relDir.find(L"\\examples") != std::wstring::npos || relDir.find(L"\\tests") != std::wstring::npos);
                    if (!preferStem.empty() && _wcsicmp(stem.c_str(), preferStem.c_str()) == 0 && ft >= matchTime)
                    { matchTime = ft; matchPath = full; }
                    if (!isSubSample && depth <= 1 && ft >= bestRootTime)
                    { bestRootTime = ft; bestRootPath = full; }
                    if (!isSubSample && ft >= bestAnyTime)
                    { bestAnyTime = ft; bestAnyPath = full; }
                }
            }
        } while (FindNextFileW(hf, &fd));
        FindClose(hf);
    }
    if (!matchPath.empty()) return matchPath;
    if (!bestRootPath.empty()) return bestRootPath;
    return bestAnyPath;
}
static bool cacheHomeMatches(const std::wstring &cacheFile, const std::wstring &cmakeRoot)
{
    std::ifstream in(cacheFile.c_str(), std::ios::binary);
    if (!in) return false;
    std::string line;
    auto normSlash = [](std::wstring s) {
        for (auto &c : s) if (c == L'/') c = L'\\';
        while (s.size() > 3 && s.back() == L'\\') s.pop_back();
        return toLowerW(s);
    };
    std::wstring want = normSlash(cmakeRoot);
    while (std::getline(in, line))
    {
        if (line.rfind("CMAKE_HOME_DIRECTORY:INTERNAL=", 0) == 0)
        {
            std::wstring got = fromUtf8(line.substr(30));
            while (!got.empty() && (got.back() == L'\r' || got.back() == L'\n')) got.pop_back();
            return normSlash(got) == want;
        }
    }
    return false;
}
static void deleteDirTreeFast(const std::wstring &dir)
{
    std::vector<std::wstring> dirs = {dir}, order;
    while (!dirs.empty())
    {
        std::wstring d = std::move(dirs.back()); dirs.pop_back();
        order.push_back(d);
        WIN32_FIND_DATAW fd{};
        HANDLE hf = FindFirstFileW(joinPath(d, L"*").c_str(), &fd);
        if (hf == INVALID_HANDLE_VALUE) continue;
        do
        {
            std::wstring nm = fd.cFileName;
            if (nm == L"." || nm == L"..") continue;
            std::wstring full = joinPath(d, nm);
            if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && !(fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT))
                dirs.push_back(full);
            else { SetFileAttributesW(full.c_str(), FILE_ATTRIBUTE_NORMAL); DeleteFileW(full.c_str()); }
        } while (FindNextFileW(hf, &fd));
        FindClose(hf);
    }
    for (auto it = order.rbegin(); it != order.rend(); ++it) RemoveDirectoryW(it->c_str());
}
static bool dirExistsW(const std::wstring &p)
{
    DWORD a = GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}
static std::wstring resolveCompilerPath(const std::wstring &configured);
static std::wstring findSubdirWithFile(const std::wstring &baseDir, const std::wstring &relFile, int maxDepth = 4)
{
    if (baseDir.empty() || !dirExistsW(baseDir)) return L"";
    std::deque<std::pair<std::wstring, int>> q;
    q.push_back({baseDir, 0});
    while (!q.empty())
    {
        auto [d, dep] = std::move(q.front()); q.pop_front();
        if (fileExists(joinPath(d, relFile))) return d;
        if (dep >= maxDepth) continue;
        WIN32_FIND_DATAW fd{};
        HANDLE hf = FindFirstFileW(joinPath(d, L"*").c_str(), &fd);
        if (hf == INVALID_HANDLE_VALUE) continue;
        do
        {
            std::wstring nm = fd.cFileName;
            if (nm == L"." || nm == L"..") continue;
            if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && !(fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT))
            {
                if (_wcsicmp(nm.c_str(), L".git") == 0 || _wcsicmp(nm.c_str(), L"build") == 0 ||
                    _wcsicmp(nm.c_str(), L"docs") == 0 || _wcsicmp(nm.c_str(), L"examples") == 0 || _wcsicmp(nm.c_str(), L"tests") == 0)
                    continue;
                q.push_back({joinPath(d, nm), dep + 1});
            }
        } while (FindNextFileW(hf, &fd));
        FindClose(hf);
    }
    return L"";
}
static std::wstring fwdSlash(std::wstring p)
{
    for (auto &c : p) if (c == L'\\') c = L'/';
    return p;
}
static std::wstring relPathFrom(const std::wstring &root, const std::wstring &full)
{
    if (!root.empty() && full.size() > root.size() && _wcsnicmp(full.c_str(), root.c_str(), root.size()) == 0)
    {
        bool sepOk = (root.back() == L'\\' || root.back() == L'/' || full[root.size()] == L'\\' || full[root.size()] == L'/');
        if (sepOk)
        {
            size_t s = root.size();
            while (s < full.size() && (full[s] == L'\\' || full[s] == L'/')) s++;
            return fwdSlash(full.substr(s));
        }
    }
    return fwdSlash(full);
}
struct DepFlags
{
    bool gl = false, glu = false, glew = false, glfw = false, glad1 = false, glad2 = false;
    bool glm = false, stb = false, imgui = false, sdl2 = false, threads = false, winsock = false;
};
static void scanIncludeDeps(const std::string &src, DepFlags &d)
{
    auto lowEq = [](std::string_view s, const char *lit) {
        size_t n = strlen(lit);
        if (s.size() != n) return false;
        for (size_t i = 0; i < n; i++) if ((char)tolower((unsigned char)s[i]) != lit[i]) return false;
        return true;
    };
    auto lowStarts = [](std::string_view s, const char *lit) {
        size_t n = strlen(lit);
        if (s.size() < n) return false;
        for (size_t i = 0; i < n; i++) if ((char)tolower((unsigned char)s[i]) != lit[i]) return false;
        return true;
    };
    bool inBlk = false;
    size_t i = 0, n = src.size();
    while (i < n)
    {
        size_t ls = i, le = src.find('\n', i);
        if (le == std::string::npos) le = n;
        i = (le < n) ? le + 1 : n;
        std::string clean;
        for (size_t p = ls; p < le; p++)
        {
            if (inBlk) { if (p + 1 < le && src[p] == '*' && src[p + 1] == '/') { inBlk = false; p++; } continue; }
            if (p + 1 < le && src[p] == '/' && src[p + 1] == '/') break;
            if (p + 1 < le && src[p] == '/' && src[p + 1] == '*') { inBlk = true; p++; continue; }
            clean.push_back(src[p]);
        }
        size_t p = clean.find_first_not_of(" \t\r");
        if (p == std::string::npos || clean[p] != '#') continue;
        p = clean.find_first_not_of(" \t", p + 1);
        if (p == std::string::npos || !lowStarts(std::string_view(clean).substr(p), "include")) continue;
        p += 7;
        if (p >= clean.size() || (clean[p] != ' ' && clean[p] != '\t' && clean[p] != '<' && clean[p] != '"')) continue;
        while (p < clean.size() && (clean[p] == ' ' || clean[p] == '\t')) p++;
        if (p >= clean.size() || (clean[p] != '<' && clean[p] != '"')) continue;
        char closeCh = (clean[p] == '<') ? '>' : '"';
        size_t e = clean.find(closeCh, p + 1);
        if (e == std::string::npos) continue;
        std::string_view hdr(clean.data() + p + 1, e - p - 1);
        std::string norm;
        norm.reserve(hdr.size());
        for (char c : hdr) norm.push_back(c == '\\' ? '/' : c);
        if (lowEq(norm, "gl/gl.h") || lowEq(norm, "gl/glext.h")) d.gl = true;
        else if (lowEq(norm, "gl/glu.h")) { d.gl = true; d.glu = true; }
        else if (lowEq(norm, "gl/glew.h")) { d.gl = true; d.glew = true; }
        else if (lowEq(norm, "glfw/glfw3.h")) d.glfw = true;
        else if (lowEq(norm, "glad/glad.h")) d.glad1 = true;
        else if (lowEq(norm, "glad/gl.h")) d.glad2 = true;
        else if (lowStarts(norm, "glm/")) d.glm = true;
        else if (lowEq(norm, "stb_image.h") || (norm.size() > 12 && lowEq(std::string_view(norm).substr(norm.size() - 12), "/stb_image.h"))) d.stb = true;
        else if (lowEq(norm, "imgui.h") || (norm.size() > 8 && lowEq(std::string_view(norm).substr(norm.size() - 8), "/imgui.h"))) d.imgui = true;
        else if (lowEq(norm, "sdl2/sdl.h")) d.sdl2 = true;
        else if (lowEq(norm, "thread") || lowEq(norm, "pthread.h")) d.threads = true;
        else if (lowEq(norm, "winsock2.h")) d.winsock = true;
    }
}
static std::vector<std::wstring> discoverLibs(const std::wstring &root, const std::wstring &config)
{
    std::vector<std::wstring> out, fallback;
    if (root.empty() || !dirExistsW(root)) return out;
    std::wstring cfgLo = toLowerW(config.empty() ? L"Debug" : config);
    std::wstring otherLo = (cfgLo == L"debug") ? L"release" : L"debug";
    const wchar_t *subs[] = {L"libs", L"lib", L"Debug", L"Release", L"build\\Debug", L"build\\Release",
                             L"build\\src\\Debug", L"build\\src\\Release", L"third_party", L"deps", L"vendor"};
    std::unordered_set<std::wstring> seen;
    for (const wchar_t *sub : subs)
    {
        std::wstring base = joinPath(root, sub);
        if (!dirExistsW(base)) continue;
        std::deque<std::pair<std::wstring, int>> q;
        q.push_back({base, 0});
        while (!q.empty())
        {
            auto [d, dep] = std::move(q.front()); q.pop_front();
            WIN32_FIND_DATAW fd{};
            HANDLE hf = FindFirstFileW(joinPath(d, L"*").c_str(), &fd);
            if (hf == INVALID_HANDLE_VALUE) continue;
            do
            {
                std::wstring nm = fd.cFileName;
                if (nm == L"." || nm == L"..") continue;
                std::wstring full = joinPath(d, nm);
                if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && !(fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT))
                {
                    if (dep >= 3) continue;
                    std::wstring lo = toLowerW(nm);
                    if (lo == L".git" || lo == L"examples" || lo == L"tests" || lo == L"cmakefiles" || lo == L"_deps") continue;
                    q.push_back({full, dep + 1});
                }
                else
                {
                    std::wstring e = fileExtLower(nm);
                    if (e != L"lib" && e != L"a") continue;
                    std::wstring key = toLowerW(full);
                    if (!seen.insert(key).second) continue;
                    std::wstring loDir = toLowerW(d);
                    auto hasSeg = [&](const std::wstring &seg) {
                        std::wstring needle = L"\\" + seg;
                        size_t pos = loDir.find(needle);
                        while (pos != std::wstring::npos)
                        {
                            size_t end = pos + needle.size();
                            if (end == loDir.size() || loDir[end] == L'\\') return true;
                            pos = loDir.find(needle, end);
                        }
                        return false;
                    };
                    if (hasSeg(otherLo) && !hasSeg(cfgLo))
                        fallback.push_back(full);
                    else
                        out.push_back(full);
                }
            } while (FindNextFileW(hf, &fd));
            FindClose(hf);
        }
    }
    out.insert(out.end(), fallback.begin(), fallback.end());
    return out;
}
static std::wstring findMatchingDiscoveredLib(const std::vector<std::wstring> &libs, const wchar_t *stemNoExt)
{
    std::wstring want = toLowerW(stemNoExt);
    std::wstring wantLibA = L"lib" + want;
    for (const auto &p : libs)
    {
        size_t sl = p.find_last_of(L"\\/");
        std::wstring nm = toLowerW((sl == std::wstring::npos) ? p : p.substr(sl + 1));
        size_t dt = nm.rfind(L'.');
        std::wstring st = (dt == std::wstring::npos) ? nm : nm.substr(0, dt);
        if (st == want || st == wantLibA) return p;
    }
    return L"";
}
static bool isCatppManagedCmake(const std::wstring &cmakePath)
{
    std::ifstream in(cmakePath.c_str(), std::ios::binary);
    if (!in) return false;
    std::string head(256, '\0');
    in.read(&head[0], (std::streamsize)head.size());
    head.resize((size_t)in.gcount());
    return head.find("# catpp-managed") != std::string::npos;
}
