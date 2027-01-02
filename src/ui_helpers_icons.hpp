
static void loadDirChildren(std::vector<ExpEntry> &out, const std::wstring &dir, int depth)
{
    WIN32_FIND_DATAW fd{};
    HANDLE hf = FindFirstFileW(joinPath(dir, L"*").c_str(), &fd);
    if (hf == INVALID_HANDLE_VALUE) return;
    std::vector<ExpEntry> dirs, files;
    do
    {
        std::wstring nm = fd.cFileName;
        if (nm == L"." || nm == L"..") continue;
        bool isDir = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        ExpEntry e{nm, joinPath(dir, nm), isDir, false, depth};
        if (isDir) dirs.push_back(std::move(e));
        else files.push_back(std::move(e));
    } while (FindNextFileW(hf, &fd));
    FindClose(hf);
    auto cmp = [](const ExpEntry &a, const ExpEntry &b) { return _wcsicmp(a.name.c_str(), b.name.c_str()) < 0; };
    std::sort(dirs.begin(), dirs.end(), cmp);
    std::sort(files.begin(), files.end(), cmp);
    for (auto &d : dirs) out.push_back(std::move(d));
    for (auto &f : files) out.push_back(std::move(f));
}
static std::wstring expDisplayName(const std::wstring &dir)
{
    if (dir.size() <= 3 && dir.size() >= 2 && dir[1] == L':') return dir;
    size_t sl = dir.find_last_of(L"\\/");
    return (sl == std::wstring::npos || sl + 1 >= dir.size()) ? dir : dir.substr(sl + 1);
}
static void saveSettings();
static std::wstring expKey(const std::wstring &p) { return toLowerW(normDir(p)); }
static bool isExpSelected(const std::wstring &p) { return gExpSelSet.count(expKey(p)) != 0; }
static void clearExpSel() { gExpSelSet.clear(); gExpSelIdx = -1; gExpAnchorPath.clear(); gExpLastClickPath.clear(); gExpLastClickTick = 0; }
static int expFindIdxByKey(const std::vector<ExpEntry> &list, const std::wstring &key)
{
    if (key.empty()) return -1;
    for (size_t i = 0; i < list.size(); i++)
        if (expKey(list[i].path) == key) return (int)i;
    return -1;
}
static void applyTheme(HWND h, int idx, bool disableHaloOnLight = true)
{
    gThemeIdx = std::clamp(idx, 0, kNumThemes - 1);
    if (disableHaloOnLight && (gThemeIdx == kThemeLight || gThemeIdx == kThemeLatte))
    { gSet.haloMode = false; gSet.haloNoise = false; }
    if (h)
    {
        BOOL dark = !isLightTheme();
        DwmSetWindowAttribute(h, 20, &dark, sizeof(dark));
        COLORREF brd = TH().border, cap = TH().bgWindow;
        DwmSetWindowAttribute(h, 34, &brd, sizeof(brd));
        DwmSetWindowAttribute(h, 35, &cap, sizeof(cap));
    }
}
static void openFolderRoot(const std::wstring &dir, bool saveLast = true)
{
    if (dir.empty()) return;
    std::wstring d = normDir(dir);
    if (gSln.active && !isPathInsideDir(gSln.dir, d))
    { gSln = {}; gSlnPillRc = {}; gSlnPillHover = false; }
    gExpRoot = d;
    loadProjectSettingsFor(d);
    gExpOpen = true;
    gExpScroll = 0; gExpScrollAnim = 0.0;
    clearExpSel();
    gExpHover = -1;
    gExpFocus = false;
    gExpSlide = {};
    gExpPromptMode = 0;
    gExpSearchRes.clear();
    gExpFlat.clear();
    gExpFlat.push_back({expDisplayName(d), d, true, true, 0});
    loadDirChildren(gExpFlat, d, 1);
    if (saveLast && _wcsicmp(gSet.lastFolder.c_str(), d.c_str()) != 0)
    {
        gSet.lastFolder = d;
        saveSettings();
    }
}
static void refreshExpKeepOpen(const std::wstring &extraOpenDir = L"")
{
    if (gExpRoot.empty()) return;
    std::unordered_set<std::wstring> opened;
    for (const auto &e : gExpFlat) if (e.dir && e.open) opened.insert(expKey(e.path));
    if (!extraOpenDir.empty()) opened.insert(expKey(normDir(extraOpenDir)));
    gExpFlat.clear();
    gExpFlat.push_back({expDisplayName(gExpRoot), gExpRoot, true, true, 0});
    auto fill = [&](auto &&self, const std::wstring &dir, int depth) -> void {
        std::vector<ExpEntry> kids;
        loadDirChildren(kids, dir, depth);
        for (auto &k : kids)
        {
            bool op = k.dir && opened.count(expKey(k.path)) != 0;
            k.open = op;
            gExpFlat.push_back(k);
            if (op) self(self, k.path, depth + 1);
        }
    };
    fill(fill, gExpRoot, 1);
}
static std::wstring expTargetDir()
{
    if (gExpSelIdx >= 0 && gExpSelIdx < (int)gExpFlat.size())
    {
        const auto &en = gExpFlat[gExpSelIdx];
        if (en.dir) return en.path;
        size_t sl = en.path.find_last_of(L"\\/");
        if (sl != std::wstring::npos) return en.path.substr(0, sl);
    }
    return gExpRoot;
}
static int expListTop();
static void startExpCreatePrompt(int mode)
{
    gExpPromptMode = mode;
    gExpPromptParent = expTargetDir();
    gExpPromptBuf.clear();
    int pIdx = -1;
    if (!gExpPromptParent.empty())
    {
        bool needOpen = false;
        for (size_t i = 0; i < gExpFlat.size(); i++)
        {
            const auto &en = gExpFlat[i];
            if (en.dir && _wcsicmp(en.path.c_str(), gExpPromptParent.c_str()) == 0)
            { pIdx = (int)i; if (!en.open) needOpen = true; break; }
        }
        if (needOpen)
        {
            refreshExpKeepOpen(gExpPromptParent);
            pIdx = expFindIdxByKey(gExpFlat, expKey(gExpPromptParent));
        }
    }
    if (pIdx >= 0 && hMain)
    {
        int ghostRow = pIdx + 1;
        int vis = std::max(1, (int)((gExpRect.bottom - expListTop()) / std::max(1, dpx(24))));
        if (ghostRow < gExpScroll || ghostRow >= gExpScroll + vis)
        {
            gExpScroll = std::max(0, ghostRow - vis / 2);
            gExpScrollAnim = (double)gExpScroll;
        }
    }
    syncInCursor(3, gExpPromptBuf, true);
}
static const std::vector<ExpEntry> &expActiveList()
{
    return (gExpPromptMode == 4 && !gExpPromptBuf.empty()) ? gExpSearchRes : gExpFlat;
}
static int expListTop()
{
    return gExpHeadRect.bottom + dpx(4) + (gExpPromptMode != 0 ? dpx(44) : 0);
}
static void runExpSearch()
{
    gExpSearchRes.clear();
    if (gExpRoot.empty() || gExpPromptBuf.empty()) return;
    std::wstring q = toLowerW(gExpPromptBuf);
    auto scan = [&](auto &&self, const std::wstring &dir, int depth) -> void {
        if (depth > 8 || gExpSearchRes.size() >= 300) return;
        WIN32_FIND_DATAW fd{};
        HANDLE hf = FindFirstFileW(joinPath(dir, L"*").c_str(), &fd);
        if (hf == INVALID_HANDLE_VALUE) return;
        do
        {
            std::wstring nm = fd.cFileName;
            if (nm == L"." || nm == L".." || nm == L".git") continue;
            bool isDir = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
            std::wstring full = joinPath(dir, nm);
            std::wstring lo = toLowerW(nm);
            if (lo.find(q) != std::wstring::npos && !isDir)
                gExpSearchRes.push_back({nm, full, false, false, 0});
            if (isDir && !(fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) self(self, full, depth + 1);
        } while (FindNextFileW(hf, &fd) && gExpSearchRes.size() < 300);
        FindClose(hf);
    };
    scan(scan, gExpRoot, 0);
}
static void revealInExplorer(const std::wstring &path)
{
    if (path.empty()) return;
    DWORD attr = GetFileAttributesW(path.c_str());
    std::wstring cmd = (attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY))
        ? (L"explorer.exe \"" + path + L"\"")
        : (L"explorer.exe /select,\"" + path + L"\"");
    STARTUPINFOW si{sizeof(si)}; PROCESS_INFORMATION pi{};
    std::vector<wchar_t> buf(cmd.begin(), cmd.end()); buf.push_back(0);
    if (CreateProcessW(NULL, buf.data(), NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi))
    { CloseHandle(pi.hThread); CloseHandle(pi.hProcess); }
}
static void toggleExpFolder(int idx)
{
    if (idx < 0 || idx >= (int)gExpFlat.size() || !gExpFlat[idx].dir) return;
    if (gExpFlat[idx].open)
    {
        gExpFlat[idx].open = false;
        int d = gExpFlat[idx].depth, k = idx + 1;
        while (k < (int)gExpFlat.size() && gExpFlat[k].depth > d) k++;
        gExpFlat.erase(gExpFlat.begin() + idx + 1, gExpFlat.begin() + k);
    }
    else
    {
        gExpFlat[idx].open = true;
        std::vector<ExpEntry> kids;
        loadDirChildren(kids, gExpFlat[idx].path, gExpFlat[idx].depth + 1);
        gExpFlat.insert(gExpFlat.begin() + idx + 1, kids.begin(), kids.end());
    }
}
static void openPicker(bool folder, bool save = false, bool fromStart = false);
static void openFolderDialog()
{
    openPicker(true);
}

static std::wstring appDataDir()
{
    wchar_t la[MAX_PATH] = {};
    if (GetEnvironmentVariableW(L"LOCALAPPDATA", la, MAX_PATH) == 0) return L"";
    std::wstring d = std::wstring(la) + L"\\CatPP";
    CreateDirectoryW(d.c_str(), NULL);
    return d;
}
static std::wstring settingsPath()
{
    std::wstring d = appDataDir();
    return d.empty() ? L"" : (d + L"\\v2_settings.ini");
}
static std::wstring recoveryDir()
{
    std::wstring d = appDataDir();
    if (d.empty()) return L"";
    d += L"\\recovery";
    CreateDirectoryW(d.c_str(), NULL);
    return d;
}
static std::wstring resolveCompilerPath(const std::wstring &raw)
{
    if (raw.empty()) return findCompiler();
    std::wstring p = raw;
    // Strip surrounding quotes if pasted
    if (p.size() >= 2 && p.front() == L'"' && p.back() == L'"')
        p = p.substr(1, p.size() - 2);
    for (auto &c : p) if (c == L'/') c = L'\\';
    bool isRel = (p.size() >= 2 && p[0] == L'.' && p[1] == L'\\') ||
                 (p.find(L':') == std::wstring::npos && p.find(L'\\') != std::wstring::npos && p[0] != L'\\');
    std::wstring cand = isRel ? (exeDir() + L"\\" + (p.rfind(L".\\", 0) == 0 ? p.substr(2) : p)) : p;
    if (fileExists(cand)) return cand;
    if (fileExists(cand + L".exe")) return cand + L".exe";
    wchar_t found[MAX_PATH] = {};
    if (SearchPathW(NULL, p.c_str(), L".exe", MAX_PATH, found, NULL)) return found;
    return cand; // show what user entered
}

static std::vector<std::wstring> defaultPinnedDirs()
{
    std::vector<std::wstring> out;
    auto pushIfDir = [&](const std::wstring &d) {
        DWORD a = GetFileAttributesW(d.c_str());
        if (a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY)) out.push_back(normDir(d));
    };
    pushIfDir(L"C:\\");
    wchar_t prof[MAX_PATH] = {};
    if (GetEnvironmentVariableW(L"USERPROFILE", prof, MAX_PATH) > 0)
    {
        std::wstring hp = prof;
        pushIfDir(hp);
        pushIfDir(hp + L"\\Documents");
        pushIfDir(hp + L"\\Downloads");
        pushIfDir(hp + L"\\Desktop");
    }
    return out;
}
static std::wstring quickPinLabel(const std::wstring &target)
{
    wchar_t prof[MAX_PATH] = {};
    if (GetEnvironmentVariableW(L"USERPROFILE", prof, MAX_PATH) > 0)
    {
        std::wstring hp = normDir(prof);
        if (_wcsicmp(target.c_str(), hp.c_str()) == 0) return L"Home";
        for (const wchar_t *sub : {L"Documents", L"Downloads", L"Desktop"})
            if (_wcsicmp(target.c_str(), (hp + L"\\" + sub).c_str()) == 0) return sub;
    }
    return expDisplayName(target);
}
static void saveSettings()
{
    std::wstring p = settingsPath();
    if (p.empty()) return;
    gSet.theme = gThemeIdx;
    gSet.fontPt = gFontPt;
    std::ofstream out(p.c_str(), std::ios::binary);
    if (!out) return;
    std::string pinsUtf8;
    for (size_t i = 0; i < gSet.pinnedDirs.size(); i++)
    {
        if (i > 0) pinsUtf8.push_back('|');
        pinsUtf8 += toUtf8(gSet.pinnedDirs[i]);
    }
    out << "theme=" << gSet.theme << "\n"
        << "fontPt=" << gSet.fontPt << "\n"
        << "tabSize=" << gSet.tabSize << "\n"
        << "lineHeightPct=" << gSet.lineHeightPct << "\n"
        << "caretStyle=" << gSet.caretStyle << "\n"
        << "autoClose=" << (gSet.autoClose ? 1 : 0) << "\n"
        << "lineHl=" << (gSet.lineHl ? 1 : 0) << "\n"
        << "indentGuides=" << (gSet.indentGuides ? 1 : 0) << "\n"
        << "bracketMatch=" << (gSet.bracketMatch ? 1 : 0) << "\n"
        << "wordWrap=" << (gSet.wordWrap ? 1 : 0) << "\n"
        << "haloMode=" << (gSet.haloMode ? 1 : 0) << "\n"
        << "haloNoise=" << (gSet.haloNoise ? 1 : 0) << "\n"
        << "themeLayout=" << (gSet.themeLayout ? 1 : 0) << "\n"
        << "haloUiPct=" << gSet.haloUiPct << "\n"
        << "haloCodePct=" << gSet.haloCodePct << "\n"
        << "keymap=" << gSet.keymap << "\n"
        << "expSide=" << gSet.expSide << "\n"
        << "expW=" << gSet.expW << "\n"
        << "secDock=" << gSet.secDock << "\n"
        << "secH=" << gSet.secH << "\n"
        << "secW=" << gSet.secW << "\n"
        << "compiler=" << toUtf8(gSet.compiler) << "\n"
        << "compFlags=" << toUtf8(gSet.compFlags) << "\n"
        << "shell=" << toUtf8(gSet.termShell) << "\n"
        << "uiFont=" << toUtf8(gSet.uiFont) << "\n"
        << "codeFont=" << toUtf8(gSet.codeFont) << "\n"
        << "termFont=" << toUtf8(gSet.termFont) << "\n"
        << "lastFolder=" << toUtf8(gSet.lastFolder) << "\n";
    if (gSet.pinnedSet)
        out << "pinnedSet=1\n" << "pinnedDirs=" << pinsUtf8 << "\n";
}
static void loadSettings()
{
    std::wstring p = settingsPath();
    if (p.empty()) return;
    std::ifstream in(p.c_str());
    std::string line;
    gSet.pinnedSet = false;
    gSet.pinnedDirs.clear();
    while (std::getline(in, line))
    {
        if (line.size() >= 3 && (unsigned char)line[0] == 0xEF && (unsigned char)line[1] == 0xBB && (unsigned char)line[2] == 0xBF)
            line.erase(0, 3);
        while (!line.empty() && (line.back() == '\r' || line.back() == '\n')) line.pop_back();
        auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string k = line.substr(0, eq), v = line.substr(eq + 1);
        char *ep = NULL;
        long lv = strtol(v.c_str(), &ep, 10);
        bool validInt = (!v.empty() && ep && *ep == '\0');
        int iv = validInt ? (int)lv : 0;
        if (validInt && k == "theme" && iv >= 0 && iv < kNumThemes) gSet.theme = iv;
        else if (validInt && k == "keymap" && iv >= 0 && iv < kNumKeymaps) gSet.keymap = iv;
        else if (validInt && k == "fontPt" && iv >= 8 && iv <= 32) gSet.fontPt = iv;
        else if (validInt && k == "tabSize" && (iv == 2 || iv == 4)) gSet.tabSize = iv;
        else if (validInt && k == "lineHeightPct" && iv >= 150 && iv <= 200) gSet.lineHeightPct = iv;
        else if (validInt && k == "caretStyle" && iv >= 0 && iv <= 2) gSet.caretStyle = iv;
        else if (validInt && k == "autoClose") gSet.autoClose = (iv != 0);
        else if (validInt && k == "lineHl") gSet.lineHl = (iv != 0);
        else if (validInt && k == "indentGuides") gSet.indentGuides = (iv != 0);
        else if (validInt && k == "bracketMatch") gSet.bracketMatch = (iv != 0);
        else if (validInt && k == "wordWrap") gSet.wordWrap = (iv != 0);
        else if (validInt && k == "haloMode") gSet.haloMode = (iv != 0);
        else if (validInt && k == "haloNoise") gSet.haloNoise = (iv != 0);
        else if (validInt && k == "themeLayout") gSet.themeLayout = (iv != 0);
        else if (validInt && k == "haloUiPct" && iv >= 0 && iv <= 200) gSet.haloUiPct = iv;
        else if (validInt && k == "haloCodePct" && iv >= 0 && iv <= 200) gSet.haloCodePct = iv;
        else if (validInt && k == "expSide" && (iv == 0 || iv == 1)) gSet.expSide = iv;
        else if (validInt && k == "expW" && iv >= 140 && iv <= 480) gSet.expW = iv;
        else if (validInt && k == "secDock" && iv >= 0 && iv <= 3) gSet.secDock = iv;
        else if (validInt && k == "secH" && iv >= 90 && iv <= 520) gSet.secH = iv;
        else if (validInt && k == "secW" && iv >= 180 && iv <= 720) gSet.secW = iv;
        else if (k == "uiFont" && !v.empty()) gSet.uiFont = fromUtf8(v);
        else if (k == "codeFont" && !v.empty()) gSet.codeFont = fromUtf8(v);
        else if (k == "termFont" && !v.empty()) gSet.termFont = fromUtf8(v);
        else if (validInt && k == "pinnedSet") gSet.pinnedSet = (iv != 0);
        else if (k == "pinnedDirs")
        {
            gSet.pinnedDirs.clear();
            for (size_t i = 0; i < v.size();)
            {
                size_t sep = v.find('|', i);
                std::string part = (sep == std::string::npos) ? v.substr(i) : v.substr(i, sep - i);
                if (!part.empty()) gSet.pinnedDirs.push_back(normDir(fromUtf8(part)));
                if (sep == std::string::npos) break;
                i = sep + 1;
            }
        }
        else if (k == "compiler" || k == "compFlags" || k == "shell" || k == "lastFolder")
        {
            std::wstring &dst = (k == "compiler") ? gSet.compiler : (k == "compFlags" ? gSet.compFlags : (k == "shell" ? gSet.termShell : gSet.lastFolder));
            dst = fromUtf8(v);
        }
    }
    if (!gSet.pinnedSet) gSet.pinnedDirs = defaultPinnedDirs();
    gThemeIdx = gSet.theme;
    gFontPt = gSet.fontPt;
}

static inline void fillRectFast(HDC dc, const RECT &r, COLORREF fill)
{
    SetDCBrushColor(dc, fill);
    FillRect(dc, &r, (HBRUSH)GetStockObject(DC_BRUSH));
}
static void roundFill(HDC dc, const RECT &r, int rad, COLORREF fill, COLORREF border = CLR_INVALID)
{
    if (gSet.themeLayout)
    {
        if (isWin98Theme()) rad = 0;
        else if (isWinXpTheme()) rad = std::min(rad, 2);
        else if (isWin7Theme()) rad = std::min(rad, 5);
        else if (isSublimeTheme()) rad = std::min(rad, 3);
    }
    SetDCBrushColor(dc, fill);
    SetDCPenColor(dc, border == CLR_INVALID ? fill : border);
    HGDIOBJ ob = SelectObject(dc, GetStockObject(DC_BRUSH));
    HGDIOBJ op = SelectObject(dc, GetStockObject(DC_PEN));
    if (rad <= 0)
        Rectangle(dc, r.left, r.top, r.right, r.bottom);
    else
        RoundRect(dc, r.left, r.top, r.right, r.bottom, rad * 2, rad * 2);
    SelectObject(dc, ob); SelectObject(dc, op);
}
static void addRoundRectPath(GraphicsPath &gp, float x, float y, float w, float h, float rad)
{
    float d = rad * 2.0f;
    gp.AddArc(x, y, d, d, 180, 90);
    gp.AddArc(x + w - d, y, d, d, 270, 90);
    gp.AddArc(x + w - d, y + h - d, d, d, 0, 90);
    gp.AddArc(x, y + h - d, d, d, 90, 90);
    gp.CloseFigure();
}
static void drawShadow(HDC dc, const RECT &r, int rad)
{
    Graphics sg(dc);
    sg.SetSmoothingMode(SmoothingModeAntiAlias);
    SolidBrush sb(Color(16, 0, 0, 0));
    GraphicsPath gp;
    float rw = (float)(r.right - r.left), rh = (float)(r.bottom - r.top);
    for (int i = 5; i >= 1; i--)
    {
        float pad = (float)dpx(i * 2);
        float oy = (float)dpx(i);
        gp.Reset();
        addRoundRectPath(gp, r.left - pad * 0.55f, r.top - pad * 0.3f + oy,
                         rw + pad * 1.1f, rh + pad * 0.9f, (float)(rad + dpx(i)));
        sb.SetColor(Color((BYTE)((isLightTheme() ? 12 : 18) - i * 2), 0, 0, 0));
        sg.FillPath(&sb, &gp);
    }
}
static void applyInkHalo(const RECT &seedRc, COLORREF bg, int pad = -1, float gain = 1.0f);
static HFONT gFontCode = NULL, gFontBold = NULL, gFontTerm = NULL, gFontUI = NULL, gFontTiny = NULL;
struct InputCaret
{
    int owner = 0;
    float leadX = -1, leadY = -1, trailX = -1, trailY = -1;
    float tx = -1, ty = -1, w = 2, h = 16;
    double lastMove = 0, lastUsed = -1, lastBreathe = 0;
    bool blinkOn = true;
};
static InputCaret gInCaret;
struct InputCaretBg
{
    RECT rc{0, 0, 0, 0}, clip{0, 0, 0, 0};
    int bw = 0, bh = 0;
    std::vector<uint32_t> px;
    COLORREF col = 0;
    bool valid = false;
};
static InputCaretBg gInBg;
static bool gInCaretFastPending = false;
static int gCharW = 9, gLineH = 24, gTextPadY = 4;
static int gCaretW = 2, gCaretH = 16, gCaretPadY = 4;
static void drawInputCaret(HDC dc, int owner, float tx, float ty, float cw, float ch,
                           COLORREF col, const RECT &clip);
static int gInCursor = 0, gInCursorOwner = -1;
static bool gInSelAll = false;
static void syncInCursor(int owner, const std::wstring &buf, bool toEnd = false)
{
    if (gInCursorOwner != owner || toEnd)
    {
        gInCursorOwner = owner;
        gInCursor = (int)buf.size();
        gInSelAll = false;
    }
    else
        gInCursor = std::clamp(gInCursor, 0, (int)buf.size());
}
static bool readClipboardLine(HWND h, std::wstring &out)
{
    out.clear();
    if (!OpenClipboard(h)) return false;
    HANDLE data = GetClipboardData(CF_UNICODETEXT);
    if (data)
    {
        const wchar_t *p = (const wchar_t *)GlobalLock(data);
        if (p)
        {
            for (; *p; p++) if (*p != L'\r' && *p != L'\n') out.push_back(*p);
            GlobalUnlock(data);
        }
    }
    CloseClipboard();
    return !out.empty();
}
static bool copyTextToClipboard(HWND h, const std::wstring &s);
static int prevCodePoint(const std::wstring &s, int col);
static int nextCodePoint(const std::wstring &s, int col);
static int eraseBeforeCodePoint(std::wstring &s, int col);
static int eraseAtCodePoint(std::wstring &s, int col);
static bool editInputChar(int owner, std::wstring &buf, wchar_t ch)
{
    if (ch < 32 || ch == 127) return false;
    syncInCursor(owner, buf);
    if (gInSelAll) { buf.clear(); gInCursor = 0; gInSelAll = false; }
    buf.insert((size_t)gInCursor, 1, ch);
    gInCursor++;
    return true;
}
static bool editInputKey(HWND h, int owner, std::wstring &buf, WPARAM w, bool ctrl, bool &outChanged)
{
    outChanged = false;
    syncInCursor(owner, buf);
    if (ctrl && w == 'A') { gInSelAll = !buf.empty(); gInCursor = (int)buf.size(); return true; }
    if (ctrl && w == 'C') { if (!buf.empty()) copyTextToClipboard(h, buf); return true; }
    if (ctrl && w == 'X') { if (!buf.empty()) { copyTextToClipboard(h, buf); buf.clear(); gInCursor = 0; gInSelAll = false; outChanged = true; } return true; }
    if (ctrl && w == 'V')
    {
        std::wstring clip;
        if (readClipboardLine(h, clip))
        {
            if (owner == 12)
                clip.erase(std::remove_if(clip.begin(), clip.end(), [](wchar_t c) { return c < 32 || wcschr(L"\\/:*?\"<>|", c) != nullptr; }), clip.end());
            if (gInSelAll) { buf.clear(); gInCursor = 0; gInSelAll = false; }
            buf.insert((size_t)gInCursor, clip);
            gInCursor += (int)clip.size();
            outChanged = !clip.empty();
        }
        return true;
    }
    if (w == VK_LEFT) { gInCursor = gInSelAll ? 0 : prevCodePoint(buf, gInCursor); gInSelAll = false; return true; }
    if (w == VK_RIGHT) { gInCursor = gInSelAll ? (int)buf.size() : nextCodePoint(buf, gInCursor); gInSelAll = false; return true; }
    if (w == VK_HOME) { gInCursor = 0; gInSelAll = false; return true; }
    if (w == VK_END) { gInCursor = (int)buf.size(); gInSelAll = false; return true; }
    if (w == VK_BACK)
    {
        if (gInSelAll) { buf.clear(); gInCursor = 0; gInSelAll = false; outChanged = true; }
        else if (gInCursor > 0) { gInCursor = eraseBeforeCodePoint(buf, gInCursor); outChanged = true; }
        return true;
    }
    if (w == VK_DELETE)
    {
        if (gInSelAll) { buf.clear(); gInCursor = 0; gInSelAll = false; outChanged = true; }
        else if (gInCursor < (int)buf.size()) { gInCursor = eraseAtCodePoint(buf, gInCursor); outChanged = true; }
        return true;
    }
    return false;
}
static void drawNotchedInput(HDC dc, const RECT &box, const wchar_t *label,
                             const std::wstring &val, bool focused, COLORREF bgFill, const ThemeColors &t,
                             int caretOwner = 0)
{
    roundFill(dc, box, dpx(7), bgFill, focused ? t.accent : t.border);
    SelectObject(dc, gFontUI);
    SIZE sz{};
    int lblLen = (int)wcslen(label);
    GetTextExtentPoint32W(dc, label, lblLen, &sz);
    int maxLblW = std::max(0, (int)(box.right - box.left - dpx(28)));
    int drawLblW = std::min((int)sz.cx, maxLblW);
    RECT notch{box.left + dpx(10), box.top - dpx(3), box.left + dpx(10) + drawLblW + dpx(8), box.top + dpx(4)};
    fillRectFast(dc, notch, bgFill);
    SetTextAlign(dc, TA_LEFT | TA_TOP);
    SetTextColor(dc, focused ? t.text : t.muted);
    RECT lblRc{box.left + dpx(14), box.top - sz.cy / 2 - 1, box.left + dpx(14) + drawLblW + 1, box.top + sz.cy / 2 + 2};
    DrawTextW(dc, label, lblLen, &lblRc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    if (focused && gInCursorOwner == caretOwner && gInSelAll && !val.empty())
    {
        SIZE vsz{}; GetTextExtentPoint32W(dc, val.c_str(), (int)val.size(), &vsz);
        int maxW = std::max(0, (int)(box.right - dpx(12) - (box.left + dpx(14))));
        int boxH = (int)(box.bottom - box.top);
        int sh = std::max(dpx(14), (int)lroundf(boxH * 0.62f));
        int sy = box.top + (boxH - sh) / 2;
        RECT sr{box.left + dpx(13), sy, box.left + dpx(15) + std::min((int)vsz.cx, maxW), sy + sh};
        fillRectFast(dc, sr, t.selBg);
    }
    SetTextColor(dc, t.text);
    RECT tr{box.left + dpx(14), box.top + dpx(2), box.right - dpx(12), box.bottom};
    DrawTextW(dc, val.c_str(), -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_PATH_ELLIPSIS | DT_NOPREFIX);
    if (focused)
    {
        RECT lr{box.left + dpx(13), box.top - sz.cy / 2, box.left + dpx(15) + sz.cx, box.top + sz.cy / 2};
        RECT vr{box.left + dpx(12), box.top + dpx(4), box.right - dpx(10), box.bottom - dpx(3)};
        applyInkHalo(lr, bgFill, dpx(9), 0.85f);
        applyInkHalo(vr, bgFill, dpx(9), 0.95f);
        SelectObject(dc, gFontUI);
        int cpos = (gInCursorOwner == caretOwner) ? std::clamp(gInCursor, 0, (int)val.size()) : (int)val.size();
        SIZE tsz{};
        GetTextExtentPoint32W(dc, val.c_str(), cpos, &tsz);
        int textW = std::max(0, (int)(box.right - dpx(12) - (box.left + dpx(14))));
        float tx = (float)(box.left + dpx(14) + std::min((int)tsz.cx, textW));
        int boxH = (int)(box.bottom - box.top);
        int ch = std::max(dpx(12), (int)lroundf(boxH * 0.54f));
        float ty = (float)(box.top + (boxH - ch) / 2);
        RECT clip{box.left + dpx(6), box.top + dpx(2), box.right - dpx(6), box.bottom - dpx(2)};
        drawInputCaret(dc, caretOwner, tx, ty, (float)gCaretW, (float)ch, t.text, clip);
    }
}
static float gCaretLeadX = -1, gCaretLeadY = -1;
static float gCaretTrailX = -1, gCaretTrailY = -1;
static float gCaretTX = -1, gCaretTY = -1;
static double gLastTickSec = 0.0, gLastMoveSec = 0.0;
static int gPrevCurRow = -1, gPrevCurCol = -1;
static LARGE_INTEGER gQpcFreq{};
static double nowSec()
{
    if (!gQpcFreq.QuadPart) QueryPerformanceFrequency(&gQpcFreq);
    LARGE_INTEGER c{}; QueryPerformanceCounter(&c);
    return (double)c.QuadPart / (double)gQpcFreq.QuadPart;
}
static float caretAlphaFor(double idle)
{
    if (idle <= 0.45) return 1.0f;
    if (gSet.caretStyle == 0)
    {
        float ph = (float)fmod(idle - 0.45, 1.05) / 1.05f;
        return 0.16f + 0.84f * (0.5f + 0.5f * cosf(ph * 6.2831853f));
    }
    if (gSet.caretStyle == 1) return (fmod(idle - 0.45, 1.0) < 0.55) ? 1.0f : 0.0f;
    return 1.0f;
}
static void drawSmoothCaretBeam(HDC dc, float lx, float ly, float rx, float ry,
                                float cw, float ch, float alpha, COLORREF col, const RECT &clip)
{
    if (alpha <= 0.0f) return;
    Graphics g(dc);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetClip(Rect(clip.left, clip.top, clip.right - clip.left, clip.bottom - clip.top));
    BYTE cr = GetRValue(col), cg = GetGValue(col), cb = GetBValue(col);
    float dx = lx - rx, dy = ly - ry;
    float dist = hypotf(dx, dy);
    if (dist > 0.8f)
    {
        BYTE ta = (BYTE)std::clamp((int)lroundf(alpha * 0.68f * 255.0f), 0, 255);
        LinearGradientBrush lgb(PointF(rx + cw * 0.5f, ry + ch * 0.5f),
                                PointF(lx + cw * 0.5f, ly + ch * 0.5f),
                                Color(0, cr, cg, cb), Color(ta, cr, cg, cb));
        lgb.SetWrapMode(WrapModeTileFlipX);
        if (fabsf(dy) < 0.75f)
            g.FillRectangle(&lgb, std::min(rx, lx), ly, fabsf(dx) + cw, ch);
        else if (fabsf(dx) < 0.75f)
            g.FillRectangle(&lgb, lx, std::min(ry, ly), cw, fabsf(dy) + ch);
        else
        {
            PointF quad[4];
            if (dx * dy >= 0.0f) { quad[0] = {rx + cw, ry}; quad[1] = {lx + cw, ly}; quad[2] = {lx, ly + ch}; quad[3] = {rx, ry + ch}; }
            else                 { quad[0] = {rx, ry}; quad[1] = {lx, ly}; quad[2] = {lx + cw, ly + ch}; quad[3] = {rx + cw, ry + ch}; }
            g.FillPolygon(&lgb, quad, 4);
        }
    }
    BYTE a = (BYTE)std::clamp((int)lroundf(alpha * 255.0f), 0, 255);
    if (a == 0) return;
    SolidBrush hb(Color(a, cr, cg, cb));
    float rad = std::min(cw * 0.5f, 1.5f);
    GraphicsPath hp;
    hp.AddArc(lx, ly, rad * 2, rad * 2, 180, 90);
    hp.AddArc(lx + cw - rad * 2, ly, rad * 2, rad * 2, 270, 90);
    hp.AddArc(lx + cw - rad * 2, ly + ch - rad * 2, rad * 2, rad * 2, 0, 90);
    hp.AddArc(lx, ly + ch - rad * 2, rad * 2, rad * 2, 90, 90);
    hp.CloseFigure();
    g.FillPath(&hb, &hp);
}
static void drawInputCaret(HDC dc, int owner, float tx, float ty, float cw, float ch,
                           COLORREF col, const RECT &clip)
{
    double now = nowSec();
    bool stale = (now - gInCaret.lastUsed) > 0.15;
    if (gInCaret.owner != owner || gInCaret.leadX < 0.0f)
    {
        gInCaret.owner = owner;
        gInCaret.leadX = gInCaret.trailX = gInCaret.tx = tx;
        gInCaret.leadY = gInCaret.trailY = gInCaret.ty = ty;
        gInCaret.lastMove = now;
        gInCaret.blinkOn = true;
    }
    else if (stale)
    {
        if (fabsf(tx - gInCaret.tx) > 0.01f || fabsf(ty - gInCaret.ty) > 0.01f) gInCaret.lastMove = now;
        gInCaret.leadX = gInCaret.trailX = gInCaret.tx = tx;
        gInCaret.leadY = gInCaret.trailY = gInCaret.ty = ty;
    }
    else
    {
        if (fabsf(tx - gInCaret.tx) > 0.01f || fabsf(ty - gInCaret.ty) > 0.01f) gInCaret.lastMove = now;
        gInCaret.tx = tx;
        gInCaret.ty = ty;
    }
    gInCaret.w = cw;
    gInCaret.h = ch;
    gInCaret.lastUsed = now;
    // Snapshot the pixels under the caret so idle breathing only repaints this tiny rect instead of
    // rebuilding the window (and re-running Halo passes) 30 times a second.
    if (dc == gBackDC && gBackBits && gBackW > 0 && gBackH > 0)
    {
        auto barRect = [&](float x, float y) {
            return RECT{(int)floorf(x) - 5, (int)floorf(y) - 5, (int)ceilf(x + cw) + 5, (int)ceilf(y + ch) + 5};
        };
        RECT u = barRect(gInCaret.tx, gInCaret.ty);
        RECT l = barRect(gInCaret.leadX, gInCaret.leadY);
        RECT r = barRect(gInCaret.trailX, gInCaret.trailY);
        u.left = std::min(u.left, std::min(l.left, r.left));
        u.top = std::min(u.top, std::min(l.top, r.top));
        u.right = std::max(u.right, std::max(l.right, r.right));
        u.bottom = std::max(u.bottom, std::max(l.bottom, r.bottom));
        u.left = (LONG)std::max((int)u.left, std::max((int)clip.left, 0));
        u.top = (LONG)std::max((int)u.top, std::max((int)clip.top, 0));
        u.right = (LONG)std::min((int)u.right, std::min((int)clip.right, gBackW));
        u.bottom = (LONG)std::min((int)u.bottom, std::min((int)clip.bottom, gBackH));
        gInBg.valid = false;
        int bw = u.right - u.left, bh = u.bottom - u.top;
        if (bw > 0 && bh > 0 && bw <= dpx(240) && bh <= dpx(96))
        {
            GdiFlush();
            gInBg.px.resize((size_t)bw * bh);
            for (int y = 0; y < bh; y++)
                memcpy(&gInBg.px[(size_t)y * bw], gBackBits + (size_t)(u.top + y) * gBackW + u.left, (size_t)bw * sizeof(uint32_t));
            gInBg.rc = u;
            gInBg.clip = clip;
            gInBg.bw = gBackW;
            gInBg.bh = gBackH;
            gInBg.col = col;
            gInBg.valid = true;
        }
    }
    float alpha = caretAlphaFor(now - gInCaret.lastMove);
    drawSmoothCaretBeam(dc, gInCaret.leadX, gInCaret.leadY, gInCaret.trailX, gInCaret.trailY,
                        cw, ch, alpha, col, clip);
}
static bool inputCaretVisible()
{
    switch (gInCaret.owner)
    {
    case 1: return gFindOpen && !gFocusReplace;
    case 2: return gGotoOpen;
    case 3: return gExpOpen && gExpPromptMode != 0;
    case 4: return gSettingsOpen && gCompEditing;
    case 5: return gPickOpen && gPickPathEdit;
    case 6: return GetFocus() == hMain && gSecOpen && gSecTab == 0 && gRunning && gSecFocus == 1;
    case 7: return GetFocus() == hMain && gSecOpen && gSecTab == 1 && gSecFocus == 2;
    case 8: return gPickOpen && gPickSave && gPickFileEdit;
    case 9: return gSettingsOpen && gFlagsEditing;
    case 10: return gFindOpen && gReplaceOpen && gFocusReplace;
    case 11: return gQuickOpen;
    case 12: return gStartOpen && gStartPage == 0 && gStartEditField == 12;
    case 13: return gStartOpen && gStartPage == 0 && gStartEditField == 13;
    }
    return false;
}
static bool anyTextInputActive()
{
    return gFindOpen || gGotoOpen || gQuickOpen || gStartOpen || gExpPromptMode != 0 ||
           (gSettingsOpen && (gCompEditing || gFlagsEditing)) ||
           (gPickOpen && (gPickPathEdit || gPickFileEdit));
}
static ULONG_PTR gGdiToken = 0;

struct Pos { int row = 0, col = 0; };
static inline bool operator==(const Pos &a, const Pos &b) { return a.row == b.row && a.col == b.col; }
static inline bool operator<(const Pos &a, const Pos &b) { return a.row < b.row || (a.row == b.row && a.col < b.col); }

struct Snapshot { std::vector<std::wstring> lines; Pos cur, anc; bool dirty = false; };

enum Lang
{
    LANG_PLAIN, LANG_CPP, LANG_PY, LANG_BAT, LANG_PS1, LANG_MD, LANG_FLC, LANG_CMAKE,
    LANG_HTML, LANG_CSS, LANG_JS, LANG_JSON, LANG_RC, LANG_OBJC, LANG_GLSL, LANG_HLSL, LANG_IN
};
static inline bool usesCBlockComments(Lang l)
{
    return l == LANG_CPP || l == LANG_OBJC || l == LANG_GLSL || l == LANG_HLSL ||
           l == LANG_JS || l == LANG_RC || l == LANG_CSS;
}
struct LineLexState
{
    uint8_t inBlock = 0;
    uint8_t inTemplate = 0;
    uint8_t rawLang = 0;
    uint8_t rawSvg = 0;
    uint8_t rawInBlock = 0;
    int16_t rawDelimId = -1; // -1=none, >=0 index into Editor::rawDelims (0 = "")
    uint16_t braceDepth = 0; // curly-brace nesting at start of line
    uint16_t rawBraceDepth = 0; // embedded-language brace nesting at start of raw line
};
struct Editor
{
    std::vector<std::wstring> lines = {L""};
    Pos cur{0, 0}, anc{0, 0};
    double scrollY = 0.0, targetScrollY = 0.0;
    double scrollX = 0.0;
    bool dirty = false;
    bool dragging = false;
    bool isBinary = false;
    bool isImage = false;
    bool isCpp = true;
    int flcType = 0; // 0=none, 1=.flc1, 2=.flc2, 3=.flc3
    Lang lang = LANG_CPP;
    long long fileSizeBytes = 0;
    ULONGLONG diskMtime = 0;
    std::wstring binReason;
    std::vector<LineLexState> lexAt;
    std::vector<std::wstring> rawDelims;
    std::vector<uint8_t> rawOpenLang; // 255=uncached, else Lang for raw string opening on that row
    bool blockCacheValid = false;
    std::wstring path;
    std::vector<Snapshot> undo, redo;
    // Autocomplete state
    bool acOpen = false;
    int acSel = 0;
    std::vector<const Snippet *> acList;
};
static Editor ed;
static void clearEditorAc() { ed.acOpen = false; }
static std::wstring fileExtLower(const std::wstring &p)
{
    size_t sl = p.find_last_of(L"\\/");
    std::wstring nm = (sl == std::wstring::npos) ? p : p.substr(sl + 1);
    size_t dot = nm.find_last_of(L'.');
    return (dot == std::wstring::npos || dot == 0) ? L"" : toLowerW(nm.substr(dot + 1));
}
static Lang langFromExt(const std::wstring &e)
{
    if (e.empty() || e == L"cpp" || e == L"cc" || e == L"cxx" || e == L"c" ||
        e == L"h" || e == L"hpp" || e == L"hxx" || e == L"hh" || e == L"inl") return LANG_CPP;
    if (e == L"m" || e == L"mm") return LANG_OBJC;
    if (e == L"glsl" || e == L"vert" || e == L"frag" || e == L"geom" || e == L"comp" || e == L"tesc" || e == L"tese") return LANG_GLSL;
    if (e == L"hlsl" || e == L"hlsli" || e == L"fx") return LANG_HLSL;
    if (e == L"py") return LANG_PY;
    if (e == L"bat" || e == L"cmd") return LANG_BAT;
    if (e == L"ps1" || e == L"psm1") return LANG_PS1;
    if (e == L"md" || e == L"markdown") return LANG_MD;
    if (e == L"flc1" || e == L"flc2" || e == L"flc3") return LANG_FLC;
    if (e == L"cmake") return LANG_CMAKE;
    if (e == L"html" || e == L"htm" || e == L"xhtml" || e == L"xml" || e == L"svg" || e == L"plist") return LANG_HTML;
    if (e == L"css" || e == L"scss") return LANG_CSS;
    if (e == L"js" || e == L"mjs" || e == L"cjs" || e == L"jsx" || e == L"ts" || e == L"tsx") return LANG_JS;
    if (e == L"json" || e == L"jsonc") return LANG_JSON;
    if (e == L"rc" || e == L"rc2") return LANG_RC;
    if (e == L"sln") return LANG_IN;
    if (e == L"slnx" || e == L"vcxproj" || e == L"filters" || e == L"props" || e == L"targets") return LANG_HTML;
    return LANG_PLAIN;
}
static Lang langFromPath(const std::wstring &p)
{
    size_t sl = p.find_last_of(L"\\/");
    std::wstring nm = toLowerW((sl == std::wstring::npos) ? p : p.substr(sl + 1));
    if (nm == L"cmakelists.txt") return LANG_CMAKE;
    std::wstring e = fileExtLower(p);
    if (e == L"in" && nm.size() > 3)
    {
        std::wstring base = nm.substr(0, nm.size() - 3);
        size_t dot = base.find_last_of(L'.');
        if (dot != std::wstring::npos && dot > 0)
        {
            Lang bl = langFromExt(base.substr(dot + 1));
            if (bl != LANG_PLAIN) return bl;
        }
        return LANG_IN; // .pc.in, Doxyfile.in, generic .in template
    }
    return langFromExt(e);
}
static inline bool isMdDoc() { return !ed.isBinary && ed.lang == LANG_MD; }
static inline bool isSvgDoc() { return !ed.isBinary && fileExtLower(ed.path) == L"svg"; }
static inline bool hasDocPreview() { return isMdDoc() || isSvgDoc(); }
static int flcTypeFromExt(const std::wstring &e)
{
    if (e == L"flc1") return 1;
    if (e == L"flc2") return 2;
    if (e == L"flc3") return 3;
    return 0;
}
static const wchar_t *flcSeedText(int ft)
{
    if (ft == 1) return
        L"WOOD BOARDS -> (WORKSHOP)\n"
        L"WOOD DOWELS -> (WORKSHOP)\n"
        L"WOOD PIECES -> (WORKSHOP)\n"
        L"(WORKSHOP) -> FURNITURE\n"
        L"(WORKSHOP) ..> SAWDUST\n"
        L"SAWDUST ..> INSULATION\n"
        L"SAWDUST ..> [WASTE] : waste\n"
        L"FURNITURE -> (GALLERY)\n"
        L"INSULATION ..> (GALLERY)\n";
    if (ft == 2) return
        L"My Friend\n"
        L"  Home\n"
        L"    Search\n"
        L"    Notifications\n"
        L"    Tags\n"
        L"  Doctors\n"
        L"    Doctor online\n"
        L"    Filters\n"
        L"  Pets\n"
        L"    Add new\n"
        L"      Pet\n"
        L"        Age\n"
        L"        Breed\n"
        L"    Edit\n"
        L"  Chat\n"
        L"    Search\n"
        L"    Users\n"
        L"  Profile\n"
        L"    User\n"
        L"    Settings\n";
    if (ft == 3) return
        L"Register -> Login\n"
        L"Login -> Retrieve all Music\n"
        L"Retrieve all Music -> <Add to Favorites?>\n"
        L"<Add to Favorites?> -> Add Music to Favorites : Yes\n"
        L"<Add to Favorites?> -> [View Favorite Music] : No\n"
        L"Add Music to Favorites -> [View Favorite Music]\n"
        L"[View Favorite Music] -> <Unfavorite Music?>\n"
        L"<Unfavorite Music?> -> Unfavorite Music : Yes\n"
        L"<Unfavorite Music?> -> [Done] : No\n";
    return L"";
}
static bool isImageExt(const std::wstring &e)
{
    return e == L"ico" || e == L"icns" || e == L"png" || e == L"jpg" || e == L"jpeg" || e == L"bmp" || e == L"gif";
}
static bool isBinaryExt(const std::wstring &e)
{
    static constexpr std::wstring_view kBinExts[] = {
        L"7z", L"a", L"avi", L"bin", L"bmp", L"dat", L"db", L"dll",
        L"exe", L"gif", L"gz", L"icns", L"ico", L"ilk", L"jpeg", L"jpg",
        L"lib", L"mkv", L"mp3", L"mp4", L"o", L"obj", L"old", L"otf",
        L"pdb", L"pdf", L"png", L"rar", L"sys", L"tar", L"tiff", L"ttf",
        L"wav", L"webp", L"woff", L"woff2", L"zip"
    };
    return !e.empty() && inSortedList(e, kBinExts);
}
static std::wstring fmtBytes(long long b)
{
    wchar_t buf[64];
    if (b >= 1024LL * 1024 * 1024) swprintf(buf, 64, L"%.1f GB", b / (1024.0 * 1024 * 1024));
    else if (b >= 1024LL * 1024)   swprintf(buf, 64, L"%.1f MB", b / (1024.0 * 1024));
    else if (b >= 1024LL)          swprintf(buf, 64, L"%.1f KB", b / 1024.0);
    else                           swprintf(buf, 64, L"%lld B", b);
    return buf;
}
static void drawFileIcon(HDC dc, const std::wstring &name, bool isDir, bool isOpen, int x, int y, int sz, const ThemeColors &t, bool bright, Graphics *optG = NULL)
{
    COLORREF cMain = bright ? selTextCol() : (isDir ? t.accent : t.text);
    COLORREF cDim  = bright ? selMutedCol() : t.muted;
    std::unique_ptr<Graphics> ownedG;
    Graphics *gp = optG;
    if (!gp) { ownedG.reset(new Graphics(dc)); gp = ownedG.get(); }
    Graphics &g = *gp;
    SmoothingMode prevSm = g.GetSmoothingMode();
    int lw = std::max(1, (int)lroundf(dpxf(1.0f)));
    Color colMain(255, GetRValue(cMain), GetGValue(cMain), GetBValue(cMain));
    Color colDim(255, GetRValue(cDim), GetGValue(cDim), GetBValue(cDim));
    Pen pMain(colMain, (float)lw);
    Pen pDim(colDim, (float)lw);
    pMain.SetLineJoin(LineJoinMiter); pDim.SetLineJoin(LineJoinMiter);
    auto snap = [&](float f) { return x + (int)lroundf(sz * f); };
    auto snapy = [&](float f) { return y + (int)lroundf(sz * f); };
    auto setCrisp = [&]() { g.SetSmoothingMode(SmoothingModeNone); };
    auto setAA = [&]() { g.SetSmoothingMode(SmoothingModeAntiAlias); };
    if (isDir)
    {
        int x0 = snap(0.06f), x1 = snap(0.94f), xt0 = snap(0.40f), xt1 = snap(0.52f);
        int y0 = snapy(0.20f), y1 = snapy(0.32f), y2 = snapy(0.84f);
        Point tab[6] = {{x0, y0}, {xt0, y0}, {xt1, y1}, {x1, y1}, {x1, y2}, {x0, y2}};
        SolidBrush bSoft(Color(isOpen ? 46 : 22, GetRValue(cMain), GetGValue(cMain), GetBValue(cMain)));
        setCrisp();
        g.FillPolygon(&bSoft, tab, 6);
        setAA();
        g.DrawLine(&pMain, xt0, y0, xt1, y1);
        setCrisp();
        g.DrawLine(&pMain, x0, y0, xt0, y0);
        g.DrawLine(&pMain, xt1, y1, x1, y1);
        g.DrawLine(&pMain, x1, y1, x1, y2);
        g.DrawLine(&pMain, x1, y2, x0, y2);
        g.DrawLine(&pMain, x0, y2, x0, y0);
        if (isOpen) g.DrawLine(&pMain, x0, snapy(0.50f), x1, snapy(0.50f));
        g.SetSmoothingMode(prevSm);
        return;
    }
    std::wstring nm = toLowerW(name), ext;
    size_t dot = nm.find_last_of(L'.');
    if (dot == std::wstring::npos || dot == 0) ext.clear();
    else ext.assign(nm, dot + 1);
    bool isTplIn = (ext == L"in");
    if (isTplIn && nm.size() > 3)
    {
        std::wstring base = nm.substr(0, nm.size() - 3);
        size_t bdot = base.find_last_of(L'.');
        if (bdot != std::wstring::npos && bdot > 0) ext = base.substr(bdot + 1);
    }
    auto drawDoc = [&](Pen &pen) {
        int x0 = snap(0.18f), x1 = snap(0.62f), x2 = snap(0.84f);
        int y0 = snapy(0.08f), y1 = snapy(0.30f), y2 = snapy(0.92f);
        setCrisp();
        g.DrawLine(&pen, x0, y0, x1, y0);
        g.DrawLine(&pen, x2, y1, x2, y2);
        g.DrawLine(&pen, x2, y2, x0, y2);
        g.DrawLine(&pen, x0, y2, x0, y0);
        g.DrawLine(&pen, x1, y0, x1, y1);
        g.DrawLine(&pen, x1, y1, x2, y1);
        setAA();
        g.DrawLine(&pen, x1, y0, x2, y1);
    };
    auto drawTag = [&](const wchar_t *txt, COLORREF col) {
        SelectObject(dc, gFontTiny);
        SetTextColor(dc, col);
        RECT tr{x, y, x + sz, y + sz};
        DrawTextW(dc, txt, -1, &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        SelectObject(dc, gFontUI);
    };
    // CMake files: iconic 3-facet CMake triangle (checked before .json/.txt/.in fallbacks)
    bool isCmakeFile = (ext == L"cmake" || nm == L"cmakelists.txt" || nm == L"cmakecache.txt" ||
                        nm == L"cmakepresets.json" || nm == L"cmakeuserpresets.json" ||
                        (nm.size() > 9 && nm.compare(nm.size() - 9, 9, L".cmake.in") == 0));
    if (isCmakeFile)
    {
        float tx = x + sz * 0.50f, ty = y + sz * 0.12f;
        float lx = x + sz * 0.10f, rx = x + sz * 0.90f, by = y + sz * 0.88f;
        float mx = x + sz * 0.52f, my = y + sz * 0.62f;
        float blx = x + sz * 0.34f, bly = y + sz * 0.72f;
        PointF leftF[3] = {{tx, ty}, {lx, by}, {mx, my}};
        PointF rightF[3] = {{tx, ty}, {mx, my}, {rx, by}};
        SolidBrush b1(Color(52, GetRValue(cMain), GetGValue(cMain), GetBValue(cMain)));
        SolidBrush b2(Color(24, GetRValue(cDim), GetGValue(cDim), GetBValue(cDim)));
        setAA();
        g.FillPolygon(&b1, leftF, 3);
        g.FillPolygon(&b2, rightF, 3);
        PointF tri[3] = {{tx, ty}, {rx, by}, {lx, by}};
        g.DrawPolygon(&pMain, tri, 3);
        g.DrawLine(&pMain, tx, ty, mx, my);
        g.DrawLine(&pMain, mx, my, rx, by);
        g.DrawLine(&pMain, blx, bly, lx, by);
        g.DrawLine(&pMain, blx, bly, mx, my);
        g.SetSmoothingMode(prevSm);
        return;
    }
    // GLFW files: crisp window frame with titlebar + viewport corner cross
    if (nm.find(L"glfw") != std::wstring::npos)
    {
        int x0 = snap(0.08f), x1 = snap(0.92f), y0 = snapy(0.16f), y1 = snapy(0.84f), yt = snapy(0.36f);
        SolidBrush tb(Color(55, GetRValue(cMain), GetGValue(cMain), GetBValue(cMain)));
        setCrisp();
        g.FillRectangle(&tb, x0, y0, x1 - x0, yt - y0);
        g.DrawRectangle(&pMain, x0, y0, x1 - x0, y1 - y0);
        g.DrawLine(&pMain, x0, yt, x1, yt);
        // Inner 2x2 viewport frame marking GLFW graphics context
        int vx = snap(0.50f), vy = snapy(0.60f), vr = std::max(2, (int)lroundf(sz * 0.14f));
        g.DrawLine(&pDim, vx - vr, vy, vx + vr, vy);
        g.DrawLine(&pDim, vx, vy - vr, vx, vy + vr);
        g.SetSmoothingMode(prevSm);
        return;
    }
    // GLAD / KHR loader files: crisp diamond node with cardinal spokes
    if (nm.find(L"glad") != std::wstring::npos || nm.find(L"khrplatform") != std::wstring::npos)
    {
        float cx = x + sz * 0.50f, cy = y + sz * 0.50f, r = sz * 0.36f;
        PointF dm[4] = {{cx, cy - r}, {cx + r, cy}, {cx, cy + r}, {cx - r, cy}};
        SolidBrush bSoft(Color(34, GetRValue(cMain), GetGValue(cMain), GetBValue(cMain)));
        SolidBrush bDot(colMain);
        setAA();
        g.FillPolygon(&bSoft, dm, 4);
        g.DrawPolygon(&pMain, dm, 4);
        float dr = std::max(1.5f, sz * 0.11f);
        g.FillEllipse(&bDot, cx - dr, cy - dr, dr * 2.0f, dr * 2.0f);
        g.SetSmoothingMode(prevSm);
        return;
    }
    // OpenGL & Shader files: crisp isometric 3D cube
    bool isGlFile = (nm.find(L"opengl") != std::wstring::npos || nm == L"gl.h" || nm == L"glext.h" ||
                     nm == L"glu.h" || nm.find(L"glew") != std::wstring::npos ||
                     ext == L"glsl" || ext == L"hlsl" || ext == L"vert" || ext == L"frag" ||
                     ext == L"geom" || ext == L"comp" || ext == L"tesc" || ext == L"tese" || ext == L"spv");
    if (isGlFile)
    {
        float cx = x + sz * 0.50f, cy = y + sz * 0.50f, r = sz * 0.40f;
        float dx = r * 0.866f, dy = r * 0.50f;
        PointF hex[6] = {{cx, cy - r}, {cx + dx, cy - dy}, {cx + dx, cy + dy},
                         {cx, cy + r}, {cx - dx, cy + dy}, {cx - dx, cy - dy}};
        PointF topF[4] = {{cx, cy - r}, {cx + dx, cy - dy}, {cx, cy}, {cx - dx, cy - dy}};
        SolidBrush bTop(Color(44, GetRValue(cMain), GetGValue(cMain), GetBValue(cMain)));
        setAA();
        g.FillPolygon(&bTop, topF, 4);
        g.DrawPolygon(&pMain, hex, 6);
        g.DrawLine(&pMain, cx - dx, cy - dy, cx, cy);
        g.DrawLine(&pMain, cx + dx, cy - dy, cx, cy);
        setCrisp();
        g.DrawLine(&pMain, (int)lroundf(cx), (int)lroundf(cy), (int)lroundf(cx), (int)lroundf(cy + r));
        g.SetSmoothingMode(prevSm);
        return;
    }
    if (ext == L"flc1" || ext == L"flc2" || ext == L"flc3")
    {
        setCrisp();
        g.DrawRectangle(&pMain, snap(0.10f), snapy(0.14f), snap(0.46f) - snap(0.10f), snapy(0.40f) - snapy(0.14f));
        g.DrawLine(&pDim, snap(0.28f), snapy(0.40f), snap(0.28f), snapy(0.74f));
        g.DrawLine(&pDim, snap(0.28f), snapy(0.74f), snap(0.56f), snapy(0.74f));
        setAA();
        g.DrawEllipse(&pMain, x + sz * 0.56f, y + sz * 0.62f, sz * 0.30f, sz * 0.24f);
        g.SetSmoothingMode(prevSm);
        return;
    }
    if (ext == L"cpp" || ext == L"cc" || ext == L"cxx" || ext == L"inl") { drawTag(L"C+", cMain); return; }
    if (ext == L"c") { drawTag(L"C", cMain); return; }
    if (ext == L"hpp" || ext == L"hxx" || ext == L"hh") { drawTag(L"H+", cMain); return; }
    if (ext == L"h") { drawTag(L"H", cMain); return; }
    if (ext == L"m" || ext == L"mm") { drawTag(L"M", cMain); return; }
    if (ext == L"js" || ext == L"mjs" || ext == L"cjs" || ext == L"jsx" || ext == L"ts" || ext == L"tsx") { drawTag(L"JS", cMain); return; }
    if (ext == L"py") { drawTag(L"PY", cMain); return; }
    if (ext == L"ttf" || ext == L"otf" || ext == L"woff" || ext == L"woff2") { drawTag(L"Aa", cDim); return; }
    if (ext == L"svg")
    {
        setAA();
        g.DrawBezier(&pMain, x + sz * 0.14f, y + sz * 0.78f, x + sz * 0.24f, y + sz * 0.18f,
                     x + sz * 0.76f, y + sz * 0.82f, x + sz * 0.86f, y + sz * 0.22f);
        g.DrawLine(&pDim, x + sz * 0.24f, y + sz * 0.18f, x + sz * 0.56f, y + sz * 0.18f);
        setCrisp();
        SolidBrush bNode(colMain);
        int ns = std::max(2, (int)lroundf(sz * 0.16f));
        g.FillRectangle(&bNode, snap(0.14f) - ns / 2, snapy(0.78f) - ns / 2, ns, ns);
        g.FillRectangle(&bNode, snap(0.86f) - ns / 2, snapy(0.22f) - ns / 2, ns, ns);
        g.SetSmoothingMode(prevSm);
        return;
    }
    if (ext == L"html" || ext == L"htm" || ext == L"xhtml" || ext == L"xml")
    {
        Pen &bp = (ext == L"xml") ? pDim : pMain;
        setAA();
        g.DrawLine(&bp, snap(0.32f), snapy(0.30f), snap(0.12f), snapy(0.50f));
        g.DrawLine(&bp, snap(0.12f), snapy(0.50f), snap(0.32f), snapy(0.70f));
        g.DrawLine(&bp, snap(0.68f), snapy(0.30f), snap(0.88f), snapy(0.50f));
        g.DrawLine(&bp, snap(0.88f), snapy(0.50f), snap(0.68f), snapy(0.70f));
        g.DrawLine(&pDim, snap(0.56f), snapy(0.22f), snap(0.44f), snapy(0.78f));
        g.SetSmoothingMode(prevSm);
        return;
    }
    if (ext == L"css" || ext == L"scss")
    {
        setCrisp();
        g.DrawLine(&pMain, snap(0.18f), snapy(0.38f), snap(0.84f), snapy(0.38f));
        g.DrawLine(&pMain, snap(0.16f), snapy(0.62f), snap(0.82f), snapy(0.62f));
        setAA();
        g.DrawLine(&pMain, snap(0.40f), snapy(0.18f), snap(0.32f), snapy(0.82f));
        g.DrawLine(&pMain, snap(0.68f), snapy(0.18f), snap(0.60f), snapy(0.82f));
        g.SetSmoothingMode(prevSm);
        return;
    }
    if (ext == L"rc" || ext == L"rc2")
    {
        int x0 = snap(0.14f), x1 = snap(0.86f), y0 = snapy(0.14f), y1 = snapy(0.86f);
        int xm = snap(0.50f), ym = snapy(0.50f);
        SolidBrush bTile(Color(44, GetRValue(cMain), GetGValue(cMain), GetBValue(cMain)));
        setCrisp();
        g.FillRectangle(&bTile, x0, y0, xm - x0, ym - y0);
        g.FillRectangle(&bTile, xm, ym, x1 - xm, y1 - ym);
        g.DrawRectangle(&pMain, x0, y0, x1 - x0, y1 - y0);
        g.DrawLine(&pMain, xm, y0, xm, y1);
        g.DrawLine(&pMain, x0, ym, x1, ym);
        g.SetSmoothingMode(prevSm);
        return;
    }
    bool isPlistFile = (ext == L"plist" || (nm.size() > 9 && nm.compare(nm.size() - 9, 9, L".plist.in") == 0));
    if (isPlistFile)
    {
        drawDoc(pMain);
        setCrisp();
        SolidBrush bDot(colMain);
        int d = std::max(2, (int)lroundf(sz * 0.12f));
        g.FillRectangle(&bDot, snap(0.28f), snapy(0.43f), d, d);
        g.FillRectangle(&bDot, snap(0.28f), snapy(0.60f), d, d);
        g.FillRectangle(&bDot, snap(0.28f), snapy(0.77f), d, d);
        g.DrawLine(&pDim, snap(0.46f), snapy(0.46f), snap(0.74f), snapy(0.46f));
        g.DrawLine(&pDim, snap(0.46f), snapy(0.63f), snap(0.74f), snapy(0.63f));
        g.DrawLine(&pDim, snap(0.46f), snapy(0.80f), snap(0.66f), snapy(0.80f));
        g.SetSmoothingMode(prevSm);
        return;
    }
    if (ext == L"exe" || ext == L"dll" || ext == L"sys")
    {
        int x0 = snap(0.10f), x1 = snap(0.90f), y0 = snapy(0.16f), y1 = snapy(0.84f), yt = snapy(0.36f);
        setCrisp();
        g.DrawRectangle(&pMain, x0, y0, x1 - x0, y1 - y0);
        g.DrawLine(&pMain, x0, yt, x1, yt);
        g.DrawLine(&pDim, snap(0.24f), snapy(0.26f), snap(0.44f), snapy(0.26f));
        g.SetSmoothingMode(prevSm);
        return;
    }
    if (ext == L"sln" || ext == L"slnx")
    {
        // Visual Studio-style solution ribbon badge
        setAA();
        PointF l1[4] = {{x + sz * 0.14f, y + sz * 0.30f}, {x + sz * 0.34f, y + sz * 0.48f},
                        {x + sz * 0.34f, y + sz * 0.56f}, {x + sz * 0.14f, y + sz * 0.72f}};
        PointF r1[4] = {{x + sz * 0.34f, y + sz * 0.48f}, {x + sz * 0.78f, y + sz * 0.12f},
                        {x + sz * 0.88f, y + sz * 0.22f}, {x + sz * 0.88f, y + sz * 0.78f}};
        SolidBrush bf(Color(46, GetRValue(cMain), GetGValue(cMain), GetBValue(cMain)));
        g.FillPolygon(&bf, r1, 4);
        g.DrawLine(&pMain, x + sz * 0.14f, y + sz * 0.32f, x + sz * 0.76f, y + sz * 0.84f);
        g.DrawLine(&pMain, x + sz * 0.14f, y + sz * 0.68f, x + sz * 0.76f, y + sz * 0.16f);
        g.DrawLine(&pMain, x + sz * 0.76f, y + sz * 0.16f, x + sz * 0.88f, y + sz * 0.24f);
        g.DrawLine(&pMain, x + sz * 0.76f, y + sz * 0.84f, x + sz * 0.88f, y + sz * 0.76f);
        g.DrawLine(&pMain, x + sz * 0.88f, y + sz * 0.24f, x + sz * 0.88f, y + sz * 0.76f);
        g.DrawLine(&pDim, l1[0].X, l1[0].Y, l1[3].X, l1[3].Y);
        g.SetSmoothingMode(prevSm);
        return;
    }
    if (ext == L"vcxproj" || ext == L"filters" || ext == L"props" || ext == L"targets")
    {
        int x0 = snap(0.14f), x1 = snap(0.86f), y0 = snapy(0.14f), y1 = snapy(0.86f);
        int m0 = snap(0.32f), m1 = snap(0.68f), my0 = snapy(0.32f), my1 = snapy(0.68f);
        setCrisp();
        g.DrawRectangle(&pDim, x0, y0, x1 - x0, y1 - y0);
        SolidBrush bm(Color(52, GetRValue(cMain), GetGValue(cMain), GetBValue(cMain)));
        g.FillRectangle(&bm, m0, my0, m1 - m0, my1 - my0);
        g.DrawRectangle(&pMain, m0, my0, m1 - m0, my1 - my0);
        g.SetSmoothingMode(prevSm);
        return;
    }
    if (ext == L"lib" || ext == L"a")
    {
        int x0 = snap(0.16f), x1 = snap(0.84f), y0 = snapy(0.12f), y1 = snapy(0.88f);
        SolidBrush bb(Color(42, GetRValue(cMain), GetGValue(cMain), GetBValue(cMain)));
        setCrisp();
        g.FillRectangle(&bb, x0, y0, snap(0.34f) - x0, y1 - y0);
        g.DrawRectangle(&pMain, x0, y0, x1 - x0, y1 - y0);
        g.DrawLine(&pMain, snap(0.34f), y0, snap(0.34f), y1);
        g.DrawLine(&pDim, snap(0.46f), snapy(0.36f), snap(0.72f), snapy(0.36f));
        g.DrawLine(&pDim, snap(0.46f), snapy(0.54f), snap(0.72f), snapy(0.54f));
        g.SetSmoothingMode(prevSm);
        return;
    }
    if (ext == L"bat" || ext == L"cmd" || ext == L"ps1" || ext == L"sh")
    {
        int x0 = snap(0.08f), x1 = snap(0.92f), y0 = snapy(0.16f), y1 = snapy(0.84f);
        setCrisp();
        g.DrawRectangle(&pMain, x0, y0, x1 - x0, y1 - y0);
        g.DrawLine(&pMain, snap(0.52f), snapy(0.64f), snap(0.76f), snapy(0.64f));
        setAA();
        g.DrawLine(&pMain, snap(0.24f), snapy(0.38f), snap(0.44f), snapy(0.51f));
        g.DrawLine(&pMain, snap(0.44f), snapy(0.51f), snap(0.24f), snapy(0.64f));
        g.SetSmoothingMode(prevSm);
        return;
    }
    if (ext == L"png" || ext == L"jpg" || ext == L"jpeg" || ext == L"gif" || ext == L"bmp" || ext == L"webp" || ext == L"ico" || ext == L"icns")
    {
        int x0 = snap(0.10f), x1 = snap(0.90f), y0 = snapy(0.16f), y1 = snapy(0.84f);
        setCrisp();
        g.DrawRectangle(&pDim, x0, y0, x1 - x0, y1 - y0);
        setAA();
        PointF mt[3] = {{(float)snap(0.16f), (float)snapy(0.78f)}, {(float)snap(0.44f), (float)snapy(0.48f)}, {(float)snap(0.72f), (float)snapy(0.78f)}};
        g.DrawLines(&pMain, mt, 3);
        g.DrawEllipse(&pMain, x + sz * 0.60f, y + sz * 0.28f, sz * 0.16f, sz * 0.16f);
        g.SetSmoothingMode(prevSm);
        return;
    }
    if (nm == L".gitignore" || nm == L".gitattributes" || nm == L".gitmodules")
    {
        SolidBrush bm(colDim);
        setCrisp();
        g.DrawLine(&pDim, snap(0.30f), snapy(0.24f), snap(0.30f), snapy(0.76f));
        setAA();
        g.DrawLine(&pDim, snap(0.30f), snapy(0.56f), snap(0.70f), snapy(0.30f));
        float nr = std::max(1.5f, sz * 0.10f);
        g.FillEllipse(&bm, snap(0.30f) - nr, snapy(0.22f) - nr, nr * 2.0f, nr * 2.0f);
        g.FillEllipse(&bm, snap(0.30f) - nr, snapy(0.78f) - nr, nr * 2.0f, nr * 2.0f);
        g.FillEllipse(&bm, snap(0.70f) - nr, snapy(0.28f) - nr, nr * 2.0f, nr * 2.0f);
        g.SetSmoothingMode(prevSm);
        return;
    }
    if (ext == L"json" || ext == L"jsonc") { drawTag(L"{}", cMain); return; }
    if (ext == L"ini" || ext == L"cfg" || ext == L"toml" || ext == L"yaml" || ext == L"yml")
    {
        drawTag(L"{}", cDim);
        return;
    }
    if (ext == L"o" || ext == L"obj" || ext == L"lib" || ext == L"a" || ext == L"old" || ext == L"zip" || ext == L"7z" || ext == L"tar" || ext == L"gz" || ext == L"rar" || ext == L"bin")
    {
        int x0 = snap(0.16f), x1 = snap(0.84f), y0 = snapy(0.16f), y1 = snapy(0.84f);
        setCrisp();
        g.DrawRectangle(&pDim, x0, y0, x1 - x0, y1 - y0);
        g.DrawLine(&pDim, snap(0.50f), y0, snap(0.50f), y1);
        g.DrawLine(&pDim, x0, snapy(0.44f), x1, snapy(0.44f));
        g.SetSmoothingMode(prevSm);
        return;
    }
    if (ext == L"md" || ext == L"markdown")
    {
        int x0 = snap(0.10f), x1 = snap(0.90f), y0 = snapy(0.22f), y1 = snapy(0.78f);
        setCrisp();
        g.DrawRectangle(&pMain, x0, y0, x1 - x0, y1 - y0);
        g.DrawLine(&pMain, snap(0.24f), snapy(0.64f), snap(0.24f), snapy(0.36f));
        g.DrawLine(&pMain, snap(0.50f), snapy(0.64f), snap(0.50f), snapy(0.36f));
        g.DrawLine(&pMain, snap(0.70f), snapy(0.36f), snap(0.70f), snapy(0.64f));
        setAA();
        g.DrawLine(&pMain, snap(0.24f), snapy(0.36f), snap(0.37f), snapy(0.54f));
        g.DrawLine(&pMain, snap(0.37f), snapy(0.54f), snap(0.50f), snapy(0.36f));
        g.DrawLine(&pDim, snap(0.62f), snapy(0.54f), snap(0.70f), snapy(0.64f));
        g.DrawLine(&pDim, snap(0.70f), snapy(0.64f), snap(0.78f), snapy(0.54f));
        g.SetSmoothingMode(prevSm);
        return;
    }
    if (ext == L"txt" || nm == L"license" || nm == L"readme")
    {
        drawDoc(pMain);
        setCrisp();
        g.DrawLine(&pDim, snap(0.30f), snapy(0.46f), snap(0.72f), snapy(0.46f));
        g.DrawLine(&pDim, snap(0.30f), snapy(0.62f), snap(0.72f), snapy(0.62f));
        g.DrawLine(&pDim, snap(0.30f), snapy(0.78f), snap(0.56f), snapy(0.78f));
        g.SetSmoothingMode(prevSm);
        return;
    }
    if (isTplIn) { drawTag(L"IN", cMain); return; }
    drawDoc(pDim);
    g.SetSmoothingMode(prevSm);
}
static bool confirmDiscardChanges();
static CRITICAL_SECTION gRecCS;
static bool gRecCSInit = false;
static HANDLE gRecThread = NULL;
static volatile LONG gRecBusy = 0;
static std::atomic<uint64_t> gLastRecoveryVer{0};
static std::atomic<double> gLastRecoveryWrite{0.0};

static void setLinesFromWide(const std::wstring &w)
{
    size_t nlCount = 0;
    for (wchar_t c : w) if (c == L'\n') nlCount++;
    ed.lines.clear();
    ed.lines.reserve(nlCount + 1);
    size_t start = 0;
    for (size_t i = 0; i < w.size(); i++)
    {
        if (w[i] == L'\n')
        {
            size_t end = (i > start && w[i - 1] == L'\r') ? i - 1 : i;
            ed.lines.emplace_back(w.data() + start, end - start);
            start = i + 1;
        }
    }
    size_t tailEnd = (!w.empty() && w.back() == L'\r') ? w.size() - 1 : w.size();
    if (tailEnd >= start) ed.lines.emplace_back(w.data() + start, tailEnd - start);
    if (ed.lines.empty()) ed.lines.push_back(L"");
}

static std::wstring recoveryFile(const wchar_t *name)
{
    std::wstring d = recoveryDir();
    return d.empty() ? L"" : (d + L"\\" + name);
}
static bool gRecoveredNotice = false;
static bool writeUtf8Atomic(const std::wstring &path, const std::string &u)
{
    if (path.empty()) return false;
    std::wstring tmp = path + L"." + std::to_wstring(GetCurrentProcessId()) + L".tmp";
    {
        std::ofstream out(tmp.c_str(), std::ios::binary | std::ios::trunc);
        if (!out) return false;
        out.write(u.data(), (std::streamsize)u.size());
        out.flush();
        if (!out) { out.close(); DeleteFileW(tmp.c_str()); return false; }
    }
    if (!MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
    {
        DeleteFileW(tmp.c_str());
        return false;
    }
    return true;
}
static bool readFileUtf8Wide(const std::wstring &path, std::wstring &out)
{
    std::ifstream in(path.c_str(), std::ios::binary | std::ios::ate);
    if (!in) return false;
    long long fsz = (long long)in.tellg();
    if (fsz < 0 || fsz > (long long)INT_MAX) return false;
    in.seekg(0, std::ios::beg);
    std::string raw((size_t)fsz, '\0');
    if (fsz > 0 && !in.read(&raw[0], (std::streamsize)fsz)) return false;
    out = fromUtf8(raw, true);
    return true;
}
static bool writeWideUtf8(std::ofstream &out, const std::wstring &s)
{
    const size_t kChunk = 1u << 20;
    for (size_t i = 0; i < s.size();)
    {
        size_t n = std::min(kChunk, s.size() - i);
        if (i + n < s.size())
        {
            wchar_t tail = s[i + n - 1];
            if (tail >= 0xD800 && tail <= 0xDBFF && n > 1) n--;
        }
        int bl = WideCharToMultiByte(CP_UTF8, 0, s.data() + i, (int)n, NULL, 0, NULL, NULL);
        if (bl <= 0) return false;
        std::string u((size_t)bl, '\0');
        WideCharToMultiByte(CP_UTF8, 0, s.data() + i, (int)n, &u[0], bl, NULL, NULL);
        out.write(u.data(), (std::streamsize)u.size());
        if (!out) return false;
        i += n;
    }
    return true;
}
static void waitRecoveryThread();
static ULONGLONG fileMtime(const std::wstring &p)
{
    WIN32_FILE_ATTRIBUTE_DATA fad{};
    if (p.empty() || !GetFileAttributesExW(p.c_str(), GetFileExInfoStandard, &fad)) return 0;
    return ((ULONGLONG)fad.ftLastWriteTime.dwHighDateTime << 32) | fad.ftLastWriteTime.dwLowDateTime;
}
static bool writeLinesAtomic(const std::wstring &p, const std::vector<std::wstring> &lines, long long *outBytes = NULL)
{
    if (p.empty()) return false;
    std::wstring all;
    size_t est = 0;
    for (const auto &ln : lines) est += ln.size() + 1;
    all.reserve(est);
    for (size_t i = 0; i < lines.size(); i++)
    {
        all += lines[i];
        if (i + 1 < lines.size()) all += L"\n";
    }
    std::string u = toUtf8(all);
    std::wstring tmp = p + L".catpp." + std::to_wstring(GetCurrentProcessId()) + L".tmp";
    {
        std::ofstream out(tmp.c_str(), std::ios::binary | std::ios::trunc);
        if (!out) return false;
        out.write(u.data(), (std::streamsize)u.size());
        out.flush();
        if (!out) { out.close(); DeleteFileW(tmp.c_str()); return false; }
    }
    if (!MoveFileExW(tmp.c_str(), p.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
    { DeleteFileW(tmp.c_str()); return false; }
    if (outBytes) *outBytes = (long long)u.size();
    return true;
}
static void clearRecoveryFiles()
{
    waitRecoveryThread();
    std::wstring rd = recoveryDir();
    if (!rd.empty())
    {
        WIN32_FIND_DATAW fd{};
        HANDLE hf = FindFirstFileW(joinPath(rd, L"*").c_str(), &fd);
        if (hf != INVALID_HANDLE_VALUE)
        {
            do
            {
                if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
                    DeleteFileW(joinPath(rd, fd.cFileName).c_str());
            } while (FindNextFileW(hf, &fd));
            FindClose(hf);
        }
    }
    gLastRecoveryVer = gEdVer;
    gRecoveredNotice = false;
}
static bool hasRecoveryFiles()
{
    std::wstring b = recoveryFile(L"buffer.txt");
    if (!b.empty() && GetFileAttributesW(b.c_str()) != INVALID_FILE_ATTRIBUTES) return true;
    std::wstring s0 = recoveryFile(L"slot_0.txt");
    return !s0.empty() && GetFileAttributesW(s0.c_str()) != INVALID_FILE_ATTRIBUTES;
}
struct RecEntry { std::vector<std::wstring> lines; std::wstring path; };
struct RecoveryJob { bool hasActive = false; RecEntry active; std::vector<RecEntry> slots; uint64_t ver = 0; };
static bool streamLinesAtomic(const std::wstring &target, const std::vector<std::wstring> &lines)
{
    std::wstring tmp = target + L"." + std::to_wstring(GetCurrentProcessId()) + L".tmp";
    bool ok = true;
    {
        std::ofstream out(tmp.c_str(), std::ios::binary | std::ios::trunc);
        if (!out) ok = false;
        for (size_t i = 0; ok && i < lines.size(); i++)
        {
            if (!writeWideUtf8(out, lines[i])) { ok = false; break; }
            if (i + 1 < lines.size()) { out.put('\n'); if (!out) { ok = false; break; } }
        }
        if (ok) { out.flush(); if (!out) ok = false; }
    }
    if (ok && MoveFileExW(tmp.c_str(), target.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) return true;
    DeleteFileW(tmp.c_str());
    return false;
}
static void writeRecoveryPath(const std::wstring &pf, const std::wstring &path)
{
    if (path.empty())
    { DeleteFileW(pf.c_str()); DeleteFileW((pf + L".tmp").c_str()); return; }
    writeUtf8Atomic(pf, toUtf8(path));
}
static void writeRecoveryJob(const RecoveryJob &job)
{
    std::wstring rd = recoveryDir();
    if (rd.empty()) return;
    if (gRecCSInit) EnterCriticalSection(&gRecCS);
    // Clean stale slot files above job.slots.size()
    for (int i = (int)job.slots.size(); i < 16; i++)
    {
        std::wstring sb = recoveryFile((L"slot_" + std::to_wstring(i) + L".txt").c_str());
        std::wstring sp = recoveryFile((L"slot_" + std::to_wstring(i) + L".path").c_str());
        DeleteFileW(sb.c_str()); DeleteFileW(sp.c_str());
    }
    bool ok = true;
    if (job.hasActive)
    {
        ok = streamLinesAtomic(recoveryFile(L"buffer.txt"), job.active.lines);
        if (ok) writeRecoveryPath(recoveryFile(L"path.txt"), job.active.path);
    }
    else
    {
        DeleteFileW(recoveryFile(L"buffer.txt").c_str());
        DeleteFileW(recoveryFile(L"path.txt").c_str());
    }
    for (size_t i = 0; ok && i < job.slots.size(); i++)
    {
        std::wstring idx = std::to_wstring(i);
        if (streamLinesAtomic(recoveryFile((L"slot_" + idx + L".txt").c_str()), job.slots[i].lines))
            writeRecoveryPath(recoveryFile((L"slot_" + idx + L".path").c_str()), job.slots[i].path);
        else ok = false;
    }
    if (ok) { gLastRecoveryVer = job.ver; gLastRecoveryWrite = nowSec(); }
    if (gRecCSInit) LeaveCriticalSection(&gRecCS);
}
static DWORD WINAPI recoveryWorkerProc(LPVOID param)
{
    RecoveryJob *job = (RecoveryJob *)param;
    writeRecoveryJob(*job);
    delete job;
    InterlockedExchange(&gRecBusy, 0);
    return 0;
}
static void waitRecoveryThread()
{
    if (gRecThread) { WaitForSingleObject(gRecThread, 5000); CloseHandle(gRecThread); gRecThread = NULL; }
}
static RecoveryJob *captureRecoveryJob();
static bool hasAnyDirtyBuffer();
static void writeRecoverySnapshot(bool async = true)
{
    if (!async)
    {
        waitRecoveryThread();
        RecoveryJob *job = captureRecoveryJob();
        if (job) { writeRecoveryJob(*job); delete job; }
        return;
    }
    if (InterlockedCompareExchange(&gRecBusy, 1, 0) != 0) return;
    if (gRecThread) { CloseHandle(gRecThread); gRecThread = NULL; }
    RecoveryJob *job = captureRecoveryJob();
    if (!job) { InterlockedExchange(&gRecBusy, 0); return; }
    gRecThread = CreateThread(NULL, 0, recoveryWorkerProc, job, 0, NULL);
    if (!gRecThread)
    {
        InterlockedExchange(&gRecBusy, 0);
        writeRecoveryJob(*job);
        delete job;
    }
}
static std::unordered_set<int> gFoldedLines;
static uint64_t gFoldVer = 1;
static void clearFolds();
static void touchFileTab(const std::wstring &p);
static bool loadRecoveredBuffer()
{
    std::wstring b = recoveryFile(L"buffer.txt");
    std::wstring w;
    bool gotActive = (!b.empty() && readFileUtf8Wide(b, w));
    if (gotActive)
    {
        gPreviewImg.reset();
        gPreviewW = gPreviewH = 0;
        ed.undo.clear(); ed.redo.clear();
        ed.cur = ed.anc = {0, 0};
        ed.scrollY = ed.targetScrollY = ed.scrollX = 0;
        ed.isBinary = false; ed.isImage = false; ed.binReason.clear();
        ed.blockCacheValid = false; ed.lexAt.clear(); ed.rawDelims.clear(); ed.rawOpenLang.clear();
        ed.fileSizeBytes = (long long)w.size();
        ed.dirty = true;
        setLinesFromWide(w);
        std::wstring p;
        std::wstring pf = recoveryFile(L"path.txt");
        if (!pf.empty()) readFileUtf8Wide(pf, p);
        ed.path = p;
        std::wstring ext = fileExtLower(p);
        ed.lang = p.empty() ? LANG_CPP : langFromPath(p);
        ed.flcType = p.empty() ? 0 : flcTypeFromExt(ext);
        ed.isCpp = (ed.lang == LANG_CPP);
        gFlcSource = (ed.flcType != 0);
        gFlcPanX = gFlcPanY = 0.0f; gFlcZoom = 1.0f;
        gCaretLeadX = gCaretTrailX = gCaretLeadY = gCaretTrailY = -1.0f;
        clearFolds();
        gVisValid = false;
        gEdVer++;
        gLastRecoveryVer = gEdVer;
        gRecoveredNotice = true;
        touchFileTab(p);
    }
    return gotActive;
}

struct BufSlot
{
    std::wstring path;
    std::vector<std::wstring> lines;
    Pos cur, anc;
    double scrollY = 0, targetScrollY = 0, scrollX = 0;
    std::vector<Snapshot> undo, redo;
    std::unordered_set<int> foldedLines;
    bool dirty = false, isBinary = false, isImage = false, isCpp = false, flcSource = false, docPreview = false;
    Lang lang = LANG_PLAIN;
    int flcType = 0;
    long long fileSizeBytes = 0;
    ULONGLONG diskMtime = 0;
};
static std::vector<BufSlot> gBufCache;
static std::vector<std::wstring> gFileTabOrder;
static RECT gTabBarRc{};
static std::vector<std::pair<RECT, std::wstring>> gFileTabHits, gFileTabCloseHits;
static int gFileTabHover = -1, gFileTabCloseHover = -1, gFileTabScrollX = 0;
static int tabBarH() { return dpx(32); }
static void touchFileTab(const std::wstring &p)
{
    if (p.empty()) return;
    for (const auto &t : gFileTabOrder) if (_wcsicmp(t.c_str(), p.c_str()) == 0) return;
    gFileTabOrder.push_back(p);
}
static void removeFileTab(const std::wstring &p)
{
    if (p.empty()) return;
    gFileTabOrder.erase(std::remove_if(gFileTabOrder.begin(), gFileTabOrder.end(),
        [&](const std::wstring &t) { return _wcsicmp(t.c_str(), p.c_str()) == 0; }), gFileTabOrder.end());
}
static void remapFileTab(const std::wstring &oldP, const std::wstring &newP)
{
    for (auto &t : gFileTabOrder)
    {
        if (_wcsicmp(t.c_str(), oldP.c_str()) == 0) { t = newP; continue; }
        if (t.size() > oldP.size() && _wcsnicmp(t.c_str(), oldP.c_str(), oldP.size()) == 0 &&
            (t[oldP.size()] == L'\\' || t[oldP.size()] == L'/'))
            t = newP + t.substr(oldP.size());
    }
}
static bool hasAnyDirtyBuffer()
{
    if (ed.dirty && !ed.isBinary) return true;
    for (const auto &s : gBufCache) if (s.dirty && !s.isBinary) return true;
    return false;
}
static RecoveryJob *captureRecoveryJob()
{
    if (!hasAnyDirtyBuffer()) return NULL;
    RecoveryJob *job = new RecoveryJob();
    job->ver = gEdVer;
    if (ed.dirty && !ed.isBinary) { job->hasActive = true; job->active = {ed.lines, ed.path}; }
    for (const auto &s : gBufCache)
        if (s.dirty && !s.isBinary && job->slots.size() < 16)
            job->slots.push_back({s.lines, s.path});
    return job;
}
static std::wstring docName();
static void touchMru(const std::wstring &p);
static bool restoreFromCache(const std::wstring &p);
static void loadRecoveredSlots()
{
    for (int i = 0; i < 16; i++)
    {
        std::wstring idx = std::to_wstring(i);
        std::wstring sb = recoveryFile((L"slot_" + idx + L".txt").c_str());
        std::wstring sp = recoveryFile((L"slot_" + idx + L".path").c_str());
        std::wstring w, p;
        if (sb.empty() || !readFileUtf8Wide(sb, w)) break;
        if (!sp.empty()) readFileUtf8Wide(sp, p);
        if (p.empty()) continue;
        BufSlot s;
        s.path = p; s.dirty = true; s.fileSizeBytes = (long long)w.size();
        std::wstring ext = fileExtLower(p);
        s.lang = langFromPath(p); s.flcType = flcTypeFromExt(ext); s.isCpp = (s.lang == LANG_CPP);
        size_t start = 0;
        for (size_t k = 0; k < w.size(); k++)
            if (w[k] == L'\n') { size_t e = (k > start && w[k - 1] == L'\r') ? k - 1 : k; s.lines.emplace_back(w.data() + start, e - start); start = k + 1; }
        size_t te = (!w.empty() && w.back() == L'\r') ? w.size() - 1 : w.size();
        if (te >= start) s.lines.emplace_back(w.data() + start, te - start);
        if (s.lines.empty()) s.lines.push_back(L"");
        if (!ed.dirty && ed.lines.size() == 1 && ed.lines[0].empty() && ed.path.empty())
        {
            gBufCache.push_back(std::move(s));
            restoreFromCache(p);
            gRecoveredNotice = true;
        }
        else
        {
            gBufCache.push_back(std::move(s));
            touchFileTab(p);
            touchMru(p);
        }
    }
}
static bool saveAllDirtyBuffers()
{
    bool savedAny = false;
    if (!ed.path.empty() && ed.dirty && !ed.isBinary)
    {
        long long nBytes = 0;
        if (!writeLinesAtomic(ed.path, ed.lines, &nBytes))
        { showAppModal(L"Could not save " + docName() + L".", L"CatPP", MB_OK | MB_ICONERROR); return false; }
        ed.fileSizeBytes = nBytes;
        ed.diskMtime = fileMtime(ed.path);
        ed.dirty = false; ed.acOpen = false; ed.acList.clear();
        savedAny = true;
    }
    for (auto &s : gBufCache)
    {
        if (!s.dirty || s.path.empty() || s.isBinary) continue;
        long long nBytes = 0;
        if (!writeLinesAtomic(s.path, s.lines, &nBytes))
        { showAppModal(L"Could not save " + s.path + L".", L"CatPP", MB_OK | MB_ICONERROR); return false; }
        s.fileSizeBytes = nBytes;
        s.diskMtime = fileMtime(s.path);
        s.dirty = false;
        savedAny = true;
    }
    if (savedAny && !hasAnyDirtyBuffer())
    {
        gLastRecoveryVer = gEdVer;
        clearRecoveryFiles();
    }
    return true;
}
static void touchMru(const std::wstring &p)
{
    if (p.empty()) return;
    gMruPaths.erase(std::remove_if(gMruPaths.begin(), gMruPaths.end(), [&](const std::wstring &s) { return _wcsicmp(s.c_str(), p.c_str()) == 0; }), gMruPaths.end());
    gMruPaths.insert(gMruPaths.begin(), p);
    if (gMruPaths.size() > 32) gMruPaths.resize(32);
}
static int findBufSlot(const std::wstring &p)
{
    for (size_t i = 0; i < gBufCache.size(); i++)
        if (_wcsicmp(gBufCache[i].path.c_str(), p.c_str()) == 0) return (int)i;
    return -1;
}
static bool isCachedDirty(const std::wstring &p)
{
    int i = findBufSlot(p);
    return i >= 0 && gBufCache[i].dirty;
}
static void saveActiveToCache()
{
    if (ed.path.empty() || ed.isBinary || ed.isImage) return;
    BufSlot s;
    s.path = ed.path; s.lines = ed.lines; s.cur = ed.cur; s.anc = ed.anc;
    s.scrollY = ed.scrollY; s.targetScrollY = ed.targetScrollY; s.scrollX = ed.scrollX;
    s.undo = ed.undo; s.redo = ed.redo; s.foldedLines = gFoldedLines; s.dirty = ed.dirty;
    s.isBinary = ed.isBinary; s.isImage = ed.isImage; s.isCpp = ed.isCpp; s.flcSource = gFlcSource; s.docPreview = gDocPreview;
    s.lang = ed.lang; s.flcType = ed.flcType; s.fileSizeBytes = ed.fileSizeBytes; s.diskMtime = ed.diskMtime;
    int idx = findBufSlot(ed.path);
    if (idx >= 0) gBufCache.erase(gBufCache.begin() + idx);
    gBufCache.insert(gBufCache.begin(), std::move(s));
    while (gBufCache.size() > 8)
    {
        int evict = -1;
        for (int i = (int)gBufCache.size() - 1; i >= 0; i--)
            if (!gBufCache[i].dirty) { evict = i; break; }
        if (evict < 0) break; // keep all dirty buffers safe in memory
        gBufCache.erase(gBufCache.begin() + evict);
    }
    touchFileTab(ed.path);
    touchMru(ed.path);
}
static bool restoreFromCache(const std::wstring &p)
{
    int idx = findBufSlot(p);
    if (idx < 0) return false;
    // Reload clean cached buffers if modified externally (e.g. git checkout / codegen).
    if (!gBufCache[idx].dirty && gBufCache[idx].diskMtime != 0 && fileMtime(p) != gBufCache[idx].diskMtime)
    {
        gBufCache.erase(gBufCache.begin() + idx);
        return false;
    }
    BufSlot s = std::move(gBufCache[idx]);
    gBufCache.erase(gBufCache.begin() + idx);
    gPreviewImg.reset();
    gPreviewW = gPreviewH = 0;
    ed.path = std::move(s.path); ed.lines = std::move(s.lines); ed.cur = s.cur; ed.anc = s.anc;
    ed.scrollY = s.scrollY; ed.targetScrollY = s.targetScrollY; ed.scrollX = s.scrollX;
    ed.undo = std::move(s.undo); ed.redo = std::move(s.redo); gFoldedLines = std::move(s.foldedLines); gFoldVer++; ed.dirty = s.dirty;
    ed.isBinary = s.isBinary; ed.isImage = s.isImage; ed.isCpp = s.isCpp; ed.binReason.clear();
    ed.lang = s.lang; ed.flcType = s.flcType; ed.fileSizeBytes = s.fileSizeBytes; ed.diskMtime = s.diskMtime;
    ed.blockCacheValid = false; ed.lexAt.clear(); ed.rawDelims.clear(); ed.rawOpenLang.clear();
    gFlcSource = s.flcSource; gFlcPanX = gFlcPanY = 0.0f; gFlcZoom = 1.0f;
    gDocPreview = s.docPreview; gMdScroll = 0; gMdScrollAnim = 0.0; gMdWheelAcc = 0; gPrevToggleAlpha = 0.0f; gPrevHoverZone = false;
    gSvgPanX = gSvgPanY = 0.0f; gSvgZoom = 1.0f;
    gCaretLeadX = gCaretTrailX = gCaretLeadY = gCaretTrailY = -1.0f;
    gVisValid = false; gEdVer++; gRecoveredNotice = false;
    gSecFocus = 0;
    gExpFocus = false;
    touchMru(ed.path);
    return true;
}
static bool readRegDword(HKEY root, const wchar_t *subKey, const wchar_t *valName, DWORD &out)
{
    DWORD type = 0, sz = sizeof(DWORD);
    return RegGetValueW(root, subKey, valName, RRF_RT_REG_DWORD, &type, &out, &sz) == ERROR_SUCCESS;
}
static bool rustyFilesDisablesBin()
{
    wchar_t appData[MAX_PATH] = {};
    DWORD n = GetEnvironmentVariableW(L"APPDATA", appData, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) return false;
    std::wstring cfg = std::wstring(appData) + L"\\rustyfiles\\settings.toml";
    std::ifstream in(cfg.c_str(), std::ios::binary);
    if (!in) return false;
    bool catchExp = false, delToBin = true;
    std::string line;
    while (std::getline(in, line))
    {
        size_t a = line.find_first_not_of(" \t\r");
        if (a == std::string::npos || line[a] == '#') continue;
        if (line[a] == '[') break; // both settings are top-level keys
        size_t eq = line.find('=', a);
        if (eq == std::string::npos) continue;
        std::string k = line.substr(a, eq - a);
        while (!k.empty() && (k.back() == ' ' || k.back() == '\t')) k.pop_back();
        size_t va = line.find_first_not_of(" \t\r", eq + 1);
        if (va == std::string::npos) continue;
        std::string v = line.substr(va);
        while (!v.empty() && (v.back() == ' ' || v.back() == '\t' || v.back() == '\r')) v.pop_back();
        if (k == "catch_explorer_windows") catchExp = (v == "true");
        else if (k == "delete_to_bin") delToBin = (v == "true");
    }
    return catchExp && !delToBin;
}
static bool usesRecycleBin(const std::wstring &path)
{
    DWORD noRec = 0;
    if (readRegDword(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Policies\\Explorer", L"NoRecycleFiles", noRec) && noRec != 0)
        return false;
    wchar_t volRoot[MAX_PATH] = {};
    if (GetVolumePathNameW(path.c_str(), volRoot, MAX_PATH))
    {
        if (GetDriveTypeW(volRoot) != DRIVE_FIXED) return false;
        wchar_t volGuid[64] = {};
        if (GetVolumeNameForVolumeMountPointW(volRoot, volGuid, 64))
        {
            std::wstring g(volGuid);
            size_t b0 = g.find(L'{'), b1 = g.find(L'}');
            if (b0 != std::wstring::npos && b1 != std::wstring::npos && b1 > b0)
            {
                std::wstring key = L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\BitBucket\\Volume\\" + g.substr(b0, b1 - b0 + 1);
                DWORD nuke = 0;
                if (readRegDword(HKEY_CURRENT_USER, key.c_str(), L"NukeOnDelete", nuke) && nuke != 0)
                    return false;
            }
        }
    }
    if (rustyFilesDisablesBin()) return false;
    return true;
}
static void deleteExplorerItems(const std::vector<ExpEntry> &targets, bool forcePermanent)
{
    if (targets.empty()) return;
    // Dedupe descendants whose ancestor folder is already included, skipping workspace root.
    std::vector<ExpEntry> norm;
    for (const auto &e : targets)
    {
        std::wstring p = e.path;
        for (auto &ch : p) if (ch == L'/') ch = L'\\';
        while (p.size() > 3 && p.back() == L'\\') p.pop_back();
        if (!gExpRoot.empty() && _wcsicmp(p.c_str(), gExpRoot.c_str()) == 0) continue;
        norm.push_back({e.name, p, e.dir, false, 0});
    }
    if (norm.empty()) return;
    std::sort(norm.begin(), norm.end(), [](const ExpEntry &a, const ExpEntry &b) { return a.path.size() < b.path.size(); });
    std::vector<ExpEntry> roots;
    for (const auto &e : norm)
    {
        bool covered = false;
        for (const auto &r : roots)
            if (r.dir && e.path.size() > r.path.size() && _wcsnicmp(e.path.c_str(), r.path.c_str(), r.path.size()) == 0 && e.path[r.path.size()] == L'\\')
            { covered = true; break; }
        if (!covered) roots.push_back(e);
    }
    if (roots.empty()) return;
    bool toRecycle = !forcePermanent;
    if (toRecycle)
        for (const auto &r : roots) if (!usesRecycleBin(r.path)) { toRecycle = false; break; }
    std::wstring msg;
    if (roots.size() == 1)
        msg = toRecycle ? (L"Move \"" + roots[0].name + L"\" to the Recycle Bin?")
                        : (L"Permanently delete \"" + roots[0].name + L"\"?");
    else
        msg = toRecycle ? (L"Move " + std::to_wstring(roots.size()) + L" selected items to the Recycle Bin?")
                        : (L"Permanently delete " + std::to_wstring(roots.size()) + L" selected items?");
    if (showAppModal(msg, L"CatPP", MB_YESNO | MB_ICONWARNING) != IDYES) return;
    std::wstring from;
    for (const auto &r : roots) { from += r.path; from.push_back(L'\0'); }
    from.push_back(L'\0');
    SHFILEOPSTRUCTW fo{};
    fo.hwnd = hMain;
    fo.wFunc = FO_DELETE;
    fo.pFrom = from.c_str();
    fo.fFlags = FOF_NOCONFIRMATION | FOF_NOERRORUI | FOF_SILENT | (toRecycle ? FOF_ALLOWUNDO : 0);
    int res = SHFileOperationW(&fo);
    if (res != 0 || fo.fAnyOperationsAborted)
    {
        std::wstring em = (roots.size() == 1) ? (L"Could not delete \"" + roots[0].name + L"\" (it may be in use or access was denied).")
                                              : L"Could not delete one or more selected items (they may be in use or access was denied).";
        showAppModal(em, L"CatPP", MB_OK | MB_ICONERROR);
    }
    else
    {
        auto matchesAny = [&](const std::wstring &s) -> bool {
            for (const auto &r : roots)
            {
                if (_wcsicmp(s.c_str(), r.path.c_str()) == 0) return true;
                if (r.dir && s.size() > r.path.size() &&
                    _wcsnicmp(s.c_str(), r.path.c_str(), r.path.size()) == 0 &&
                    (s[r.path.size()] == L'\\' || s[r.path.size()] == L'/')) return true;
            }
            return false;
        };
        for (size_t i = 0; i < gBufCache.size();)
        {
            if (!gBufCache[i].dirty && matchesAny(gBufCache[i].path))
                gBufCache.erase(gBufCache.begin() + i);
            else i++;
        }
        gMruPaths.erase(std::remove_if(gMruPaths.begin(), gMruPaths.end(), matchesAny), gMruPaths.end());
        gFileTabOrder.erase(std::remove_if(gFileTabOrder.begin(), gFileTabOrder.end(), matchesAny), gFileTabOrder.end());
    }
    clearExpSel();
    if (gExpPromptMode == 4) runExpSearch();
    refreshExpKeepOpen();
    gExpScroll = std::max(0, std::min(gExpScroll, std::max(0, (int)expActiveList().size() - 1)));
    gExpScrollAnim = std::min(gExpScrollAnim, (double)gExpScroll);
}
static void deleteExplorerSelection(int fallbackIdx, bool forcePermanent)
{
    const auto &list = expActiveList();
    std::vector<ExpEntry> picked;
    for (size_t i = 0; i < list.size(); i++)
    {
        if (gExpPromptMode != 4 && i == 0) continue;
        if (isExpSelected(list[i].path)) picked.push_back(list[i]);
    }
    if (picked.empty() && fallbackIdx >= (gExpPromptMode == 4 ? 0 : 1) && fallbackIdx < (int)list.size())
        picked.push_back(list[fallbackIdx]);
    deleteExplorerItems(picked, forcePermanent);
}
static void loadFileByPath(const std::wstring &p, bool cacheCurrent = true)
{
    gSecFocus = 0;
    gExpFocus = false;
    if (!ed.path.empty() && _wcsicmp(ed.path.c_str(), p.c_str()) == 0) return;
    if (cacheCurrent)
    {
        if (!ed.path.empty() && !ed.isBinary && !ed.isImage) saveActiveToCache();
        else if (ed.path.empty() && ed.dirty && !ed.isBinary && !confirmDiscardChanges()) return;
        if (restoreFromCache(p))
        {
            if (isSlnPath(p)) activateSolution(p, true);
            return;
        }
    }
    std::ifstream in(p.c_str(), std::ios::binary | std::ios::ate);
    if (!in) return;
    long long fsz = (long long)in.tellg();
    if (fsz < 0) return;
    if (!cacheCurrent && !confirmDiscardChanges()) return;
    in.seekg(0, std::ios::beg);
    ed.path = p;
    touchFileTab(p);
    touchMru(p);
    ed.dirty = false; ed.acOpen = false; ed.acList.clear();
    ed.undo.clear(); ed.redo.clear();
    ed.cur = ed.anc = {0, 0};
    ed.scrollY = ed.targetScrollY = ed.scrollX = 0;
    gPreviewImg.reset();
    gPreviewW = gPreviewH = 0;
    ed.isImage = false;
    ed.fileSizeBytes = fsz;
    ed.diskMtime = fileMtime(p);
    ed.blockCacheValid = false;
    ed.lexAt.clear(); ed.rawDelims.clear(); ed.rawOpenLang.clear();
    clearFolds();
    gVisValid = false;
    gEdVer++;
    if (!hasAnyDirtyBuffer()) clearRecoveryFiles();
    std::wstring ext = fileExtLower(p);
    ed.lang = langFromPath(p);
    ed.flcType = flcTypeFromExt(ext);
    ed.isCpp = (ed.lang == LANG_CPP);
    gFlcSource = false; gFlcPanX = gFlcPanY = 0.0f; gFlcZoom = 1.0f;
    gDocPreview = false; gMdScroll = 0; gMdScrollAnim = 0.0; gMdWheelAcc = 0; gPrevToggleAlpha = 0.0f; gPrevHoverZone = false;
    gSvgPanX = gSvgPanY = 0.0f; gSvgZoom = 1.0f;
    gCaretLeadX = gCaretTrailX = gCaretLeadY = gCaretTrailY = -1.0f;

    if (ext == L"icns")
    {
        in.close();
        auto be32 = [](const uint8_t *q) -> uint32_t {
            return ((uint32_t)q[0] << 24) | ((uint32_t)q[1] << 16) | ((uint32_t)q[2] << 8) | q[3];
        };
        auto decodePackBits = [](const uint8_t *src, size_t len, size_t want) -> std::vector<uint8_t> {
            std::vector<uint8_t> out;
            out.reserve(want);
            size_t i = 0;
            while (i < len && out.size() < want)
            {
                uint8_t ctrl = src[i++];
                if (ctrl < 128)
                {
                    size_t cnt = (size_t)ctrl + 1;
                    if (i + cnt > len) break;
                    size_t take = std::min(cnt, want - out.size());
                    out.insert(out.end(), src + i, src + i + take);
                    i += cnt;
                }
                else
                {
                    size_t cnt = (size_t)ctrl - 125;
                    if (i >= len) break;
                    uint8_t val = src[i++];
                    size_t take = std::min(cnt, want - out.size());
                    out.insert(out.end(), take, val);
                }
            }
            return out;
        };
        std::vector<uint8_t> buf;
        if (fsz >= 8 && fsz <= 64LL * 1024 * 1024)
        {
            std::ifstream fi(p.c_str(), std::ios::binary);
            if (fi)
            {
                buf.resize((size_t)fsz);
                if (!fi.read((char *)buf.data(), (std::streamsize)fsz)) buf.clear();
            }
        }
        std::unique_ptr<Bitmap> bestBmp;
        int bestW = 0, bestH = 0;
        if (buf.size() >= 8 && memcmp(buf.data(), "icns", 4) == 0)
        {
            uint32_t total = std::min<uint32_t>(be32(buf.data() + 4), (uint32_t)buf.size());
            static HMODULE sOle = LoadLibraryW(L"ole32.dll");
            using CreateStreamFn = HRESULT(WINAPI *)(HGLOBAL, BOOL, IStream **);
            CreateStreamFn createStream = nullptr;
            if (sOle)
            {
                FARPROC fp = GetProcAddress(sOle, "CreateStreamOnHGlobal");
                if (fp) memcpy(&createStream, &fp, sizeof(createStream));
            }
            struct RawIcon { int dim = 0; const uint8_t *rgb = nullptr; size_t rgbLen = 0; const uint8_t *mask = nullptr; size_t maskLen = 0; };
            RawIcon raws[4] = {{128}, {48}, {32}, {16}};
            static const char *rgbTags[4]  = {"it32", "ih32", "il32", "is32"};
            static const char *maskTags[4] = {"t8mk", "h8mk", "l8mk", "s8mk"};
            size_t off = 8;
            while (off + 8 <= total)
            {
                const uint8_t *tag = buf.data() + off;
                uint32_t csz = be32(buf.data() + off + 4);
                if (csz < 8 || off + csz > total) break;
                const uint8_t *pay = buf.data() + off + 8;
                size_t plen = (size_t)csz - 8;
                static const uint8_t pngSig[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
                if (plen >= 24 && memcmp(pay, pngSig, 8) == 0 && createStream)
                {
                    HGLOBAL hg = GlobalAlloc(GMEM_MOVEABLE, plen);
                    if (hg)
                    {
                        void *dst = GlobalLock(hg);
                        if (dst)
                        {
                            memcpy(dst, pay, plen);
                            GlobalUnlock(hg);
                            IStream *stm = nullptr;
                            if (SUCCEEDED(createStream(hg, TRUE, &stm)) && stm)
                            {
                                std::unique_ptr<Bitmap> bm(Bitmap::FromStream(stm));
                                stm->Release();
                                if (bm && bm->GetLastStatus() == Ok)
                                {
                                    int bw = (int)bm->GetWidth(), bh = (int)bm->GetHeight();
                                    if (bw * bh > bestW * bestH)
                                    {
                                        auto copy = std::make_unique<Bitmap>(bw, bh, PixelFormat32bppPARGB);
                                        if (copy && copy->GetLastStatus() == Ok)
                                        {
                                            Graphics cg(copy.get());
                                            cg.DrawImage(bm.get(), 0, 0, bw, bh);
                                            bestBmp = std::move(copy); bestW = bw; bestH = bh;
                                        }
                                    }
                                }
                            }
                            else GlobalFree(hg);
                        }
                        else GlobalFree(hg);
                    }
                }
                else
                {
                    for (int k = 0; k < 4; k++)
                    {
                        if (memcmp(tag, rgbTags[k], 4) == 0) { raws[k].rgb = pay; raws[k].rgbLen = plen; }
                        else if (memcmp(tag, maskTags[k], 4) == 0) { raws[k].mask = pay; raws[k].maskLen = plen; }
                    }
                }
                off += csz;
            }
            if (!bestBmp)
            {
                for (int k = 0; k < 4; k++)
                {
                    if (!raws[k].rgb || raws[k].rgbLen == 0) continue;
                    int dim = raws[k].dim;
                    size_t npx = (size_t)dim * (size_t)dim;
                    const uint8_t *rp = raws[k].rgb;
                    size_t rl = raws[k].rgbLen;
                    if (k == 0 && rl > 4 && be32(rp) == 0) { rp += 4; rl -= 4; }
                    std::vector<uint8_t> rgb = (rl == npx * 3) ? std::vector<uint8_t>(rp, rp + rl) : decodePackBits(rp, rl, npx * 3);
                    if (rgb.size() < npx * 3) continue;
                    auto bm = std::make_unique<Bitmap>(dim, dim, PixelFormat32bppPARGB);
                    BitmapData bd{};
                    Rect lockRc(0, 0, dim, dim);
                    if (bm && bm->LockBits(&lockRc, ImageLockModeWrite, PixelFormat32bppPARGB, &bd) == Ok)
                    {
                        for (int py = 0; py < dim; py++)
                        {
                            uint8_t *row = (uint8_t *)bd.Scan0 + py * bd.Stride;
                            for (int px = 0; px < dim; px++)
                            {
                                size_t idx = (size_t)py * dim + px;
                                uint8_t r8 = rgb[idx], g8 = rgb[npx + idx], b8 = rgb[npx * 2 + idx];
                                uint8_t a8 = (raws[k].mask && idx < raws[k].maskLen) ? raws[k].mask[idx] : 255;
                                row[px * 4 + 0] = (uint8_t)((b8 * a8 + 127) / 255);
                                row[px * 4 + 1] = (uint8_t)((g8 * a8 + 127) / 255);
                                row[px * 4 + 2] = (uint8_t)((r8 * a8 + 127) / 255);
                                row[px * 4 + 3] = a8;
                            }
                        }
                        bm->UnlockBits(&bd);
                        bestBmp = std::move(bm); bestW = dim; bestH = dim;
                        break;
                    }
                }
            }
        }
        if (bestBmp)
        {
            gPreviewW = bestW; gPreviewH = bestH;
            gPreviewImg = std::move(bestBmp);
            ed.isImage = true;
            ed.isBinary = true;
            ed.binReason.clear();
            ed.lines = {L""};
            return;
        }
        ed.isBinary = true;
        ed.binReason = L"ICNS preview unavailable";
        ed.lines = {L""};
        return;
    }
    if (isImageExt(ext))
    {
        in.close();
        std::unique_ptr<Image> im(Image::FromFile(p.c_str()));
        if (im && im->GetLastStatus() == Ok)
        {
            int iw = (int)im->GetWidth(), ih = (int)im->GetHeight();
            // Copy to an in-memory Bitmap so GDI+ releases the file lock on disk immediately.
            auto copy = std::make_unique<Bitmap>(iw, ih, PixelFormat32bppPARGB);
            if (copy && copy->GetLastStatus() == Ok)
            {
                Graphics cg(copy.get());
                cg.DrawImage(im.get(), 0, 0, iw, ih);
                im.reset();
                gPreviewW = iw; gPreviewH = ih;
                gPreviewImg = std::move(copy);
            }
            else
            {
                gPreviewW = iw; gPreviewH = ih;
                gPreviewImg = std::move(im);
            }
            ed.isImage = true;
            ed.isBinary = true;
            ed.binReason.clear();
            ed.lines = {L""};
            return;
        }
    }
    constexpr long long kMaxTextBytes = 8LL * 1024 * 1024;
    if (isBinaryExt(ext))
    {
        ed.isBinary = true;
        ed.binReason = L"Binary file";
        ed.lines = {L""};
        return;
    }
    if (fsz > kMaxTextBytes)
    {
        ed.isBinary = true;
        ed.binReason = L"Large file (> 8 MB)";
        ed.lines = {L""};
        return;
    }
    std::string raw((size_t)std::max(0LL, fsz), '\0');
    if (fsz > 0 && !in.read(&raw[0], (std::streamsize)fsz))
    {
        ed.isBinary = true;
        ed.binReason = L"Could not read file";
        ed.lines = {L""};
        return;
    }
    size_t sniff = std::min(raw.size(), (size_t)8192);
    size_t ctrlCnt = 0;
    for (size_t i = 0; i < sniff; i++)
    {
        unsigned char c = (unsigned char)raw[i];
        if (c == 0) { ed.isBinary = true; ed.binReason = L"Binary file"; ed.lines = {L""}; return; }
        if (c < 32 && c != '\t' && c != '\r' && c != '\n') ctrlCnt++;
    }
    if (sniff > 32 && ctrlCnt * 100 > sniff * 15)
    {
        ed.isBinary = true;
        ed.binReason = L"Binary file";
        ed.lines = {L""};
        return;
    }
    ed.isBinary = false;
    ed.binReason.clear();
    setLinesFromWide(fromUtf8(raw, true));
    if (isSlnPath(p)) activateSolution(p, true);
}


static int topBarH() { return dpx(36); }
static int edPad() { return dpx(14); }
static int expWpx() { return (gExpOpen && !gExpRoot.empty()) ? dpx(gSet.expW) : 0; }
static RECT edRect(int w, int h)
{
    int b = IsZoomed(hMain) ? 0 : 1;
    int sw = std::min(std::max(0, w - 2 * b), expWpx());
    RECT work{b, topBarH(), w - b, h - b};
    if (gSet.expSide == 1)
    {
        gExpRect = {w - b - sw, topBarH(), w - b, h - b};
        gExpHeadRect = {gExpRect.left, topBarH(), gExpRect.right, topBarH() + dpx(32)};
        work.right -= sw;
    }
    else
    {
        gExpRect = {b, topBarH(), b + sw, h - b};
        gExpHeadRect = {gExpRect.left, topBarH(), gExpRect.right, topBarH() + dpx(32)};
        work.left += sw;
    }
    gSecRect = gSecHeadRect = {0, 0, 0, 0};
    if (gSecOpen)
    {
        int hd = dpx(32);
        if (gSet.secDock == 0) // bottom
        {
            int sh = std::max(0, std::min((int)(work.bottom - work.top) - dpx(80), std::max(dpx(90), dpx(gSet.secH))));
            gSecRect = {work.left, work.bottom - sh, work.right, work.bottom};
            work.bottom -= sh;
        }
        else if (gSet.secDock == 1) // top
        {
            int sh = std::max(0, std::min((int)(work.bottom - work.top) - dpx(80), std::max(dpx(90), dpx(gSet.secH))));
            gSecRect = {work.left, work.top, work.right, work.top + sh};
            work.top += sh;
        }
        else if (gSet.secDock == 2) // left
        {
            int pw = std::max(0, std::min((int)(work.right - work.left) - dpx(160), std::max(dpx(180), dpx(gSet.secW))));
            gSecRect = {work.left, work.top, work.left + pw, work.bottom};
            work.left += pw;
        }
        else // right
        {
            int pw = std::max(0, std::min((int)(work.right - work.left) - dpx(160), std::max(dpx(180), dpx(gSet.secW))));
            gSecRect = {work.right - pw, work.top, work.right, work.bottom};
            work.right -= pw;
        }
        gSecHeadRect = {gSecRect.left, gSecRect.top, gSecRect.right, gSecRect.top + hd};
    }
    gTabBarRc = {work.left, work.top, work.right, work.top + tabBarH()};
    return {work.left, work.top + tabBarH() + edPad(), work.right, work.bottom};
}
static std::wstring docName()
{
    if (ed.path.empty()) return L"Untitled-1";
    size_t sl = ed.path.find_last_of(L"\\/");
    return (sl == std::wstring::npos) ? ed.path : ed.path.substr(sl + 1);
}
static void layoutTopBar(int w)
{
    int th = topBarH();
    int bw = dpx(44), bh = th;
    gTopBtns[2] = {w - bw, 0, w, bh};                 // close
    gTopBtns[1] = {w - bw * 2, 0, w - bw, bh};        // max/restore
    gTopBtns[0] = {w - bw * 3, 0, w - bw * 2, bh};    // min
    int iw = dpx(32), pad = dpx(4);
    gTopBtns[3] = {w - bw * 3 - dpx(10) - iw, pad, w - bw * 3 - dpx(10), th - pad};           // settings
    gTopBtns[4] = {gTopBtns[3].left - dpx(4) - iw, pad, gTopBtns[3].left - dpx(4), th - pad}; // run
    int mx = dpx(8);
    gTopBtns[5] = {mx, pad, mx + dpx(42), th - pad};
    gTopBtns[6] = {mx + dpx(44), pad, mx + dpx(86), th - pad};
    gTopBtns[7] = {mx + dpx(88), pad, mx + dpx(134), th - pad};
}
static int gutterWidth(HDC dc)
{
    static size_t sLines = 0; static int sFont = -1, sDpi = -1, sW = 0;
    size_t lc = ed.lines.size();
    if (sLines == lc && sFont == gFontPt && sDpi == gDpi && sW > 0) return sW;
    int digits = 1;
    for (size_t v = lc; v >= 10; v /= 10) digits++;
    digits = std::max(2, digits);
    wchar_t sample[24];
    for (int i = 0; i < digits + 1 && i < 23; i++) sample[i] = L'8';
    SIZE sz{};
    HGDIOBJ old = SelectObject(dc, gFontBold);
    GetTextExtentPoint32W(dc, sample, std::min(digits + 1, 23), &sz);
    SelectObject(dc, old);
    sLines = lc; sFont = gFontPt; sDpi = gDpi;
    return sW = sz.cx + dpx(36);
}

