// ---------------------------------------------------------------------------
// Fonts & resources
// ---------------------------------------------------------------------------
static void loadEmbeddedFont(int resId)
{
    HRSRC rs = FindResourceW(GetModuleHandleW(NULL), MAKEINTRESOURCEW(resId), RT_RCDATA);
    if (!rs) return;
    HGLOBAL hg = LoadResource(GetModuleHandleW(NULL), rs);
    DWORD sz = SizeofResource(GetModuleHandleW(NULL), rs);
    void *ptr = hg ? LockResource(hg) : NULL;
    if (ptr && sz > 0) { DWORD cnt = 0; AddFontMemResourceEx(ptr, sz, NULL, &cnt); }
}

static void loadFontFolder(const std::wstring &dir, std::vector<std::wstring> &outNames)
{
    WIN32_FIND_DATAW fd{};
    HANDLE hf = FindFirstFileW((dir + L"\\*").c_str(), &fd);
    if (hf == INVALID_HANDLE_VALUE) return;
    do {
        std::wstring nm = fd.cFileName;
        if (nm == L"." || nm == L".." || nm == L"Bricolage_Grotesque" || nm == L"Google_Sans") continue;
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) continue;
        std::wstring sub = dir + L"\\" + nm;
        bool loadedAny = false;
        WIN32_FIND_DATAW ff{};
        HANDLE h2 = FindFirstFileW((sub + L"\\*.ttf").c_str(), &ff);
        if (h2 != INVALID_HANDLE_VALUE)
        {
            do {
                if (!(ff.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
                {
                    if (AddFontResourceExW((sub + L"\\" + ff.cFileName).c_str(), FR_PRIVATE, 0) > 0)
                        loadedAny = true;
                }
            } while (FindNextFileW(h2, &ff));
            FindClose(h2);
        }
        HANDLE h3 = FindFirstFileW((sub + L"\\*.otf").c_str(), &ff);
        if (h3 != INVALID_HANDLE_VALUE)
        {
            do {
                if (!(ff.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
                {
                    if (AddFontResourceExW((sub + L"\\" + ff.cFileName).c_str(), FR_PRIVATE, 0) > 0)
                        loadedAny = true;
                }
            } while (FindNextFileW(h3, &ff));
            FindClose(h3);
        }
        if (loadedAny)
        {
            std::wstring fam = nm;
            for (auto &c : fam) if (c == L'_') c = L' ';
            outNames.push_back(std::move(fam));
        }
    } while (FindNextFileW(hf, &fd));
    FindClose(hf);
    std::sort(outNames.begin(), outNames.end());
}
static void loadDiskFonts()
{
    gUiFonts.clear();
    gCodeFonts.clear();
    std::wstring base1 = exeDir() + L"\\fonts";
    std::wstring base2 = dirOfPath(exeDir()) + L"\\fonts";
    std::wstring root = dirExistsW(base1) ? base1 : (dirExistsW(base2) ? base2 : L"");
    if (!root.empty())
    {
        loadFontFolder(root + L"\\ui", gUiFonts);
        loadFontFolder(root + L"\\code", gCodeFonts);
    }
    // Ensure Google Sans Code is always available in UI, Code, and Terminal font lists
    auto ensureGsc = [](std::vector<std::wstring> &list) {
        for (const auto &f : list) if (_wcsicmp(f.c_str(), L"Google Sans Code") == 0) return;
        list.push_back(L"Google Sans Code");
        std::sort(list.begin(), list.end());
    };
    ensureGsc(gUiFonts);
    ensureGsc(gCodeFonts);
}
static void rebuildFonts()
{
    if (gFontCode) DeleteObject(gFontCode);
    if (gFontBold) DeleteObject(gFontBold);
    if (gFontTerm) DeleteObject(gFontTerm);
    if (gFontUI) DeleteObject(gFontUI);
    if (gFontTiny) DeleteObject(gFontTiny);
    const wchar_t *uiFam = gSet.uiFont.empty() ? L"Google Sans Code" : gSet.uiFont.c_str();
    const wchar_t *codeFam = gSet.codeFont.empty() ? L"Google Sans Code" : gSet.codeFont.c_str();
    const wchar_t *termFam = gSet.termFont.empty() ? L"Google Sans Code" : gSet.termFont.c_str();
    int h = -MulDiv(gFontPt, gDpi, 72);
    gFontCode = CreateFontW(h, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                            OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                            FIXED_PITCH, codeFam);
    gFontBold = CreateFontW(h, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                            OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                            FIXED_PITCH, codeFam);
    gFontTerm = CreateFontW(h, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                            OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                            FIXED_PITCH, termFam);
    gFontUI = CreateFontW(-MulDiv(10, gDpi, 72), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                          OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                          DEFAULT_PITCH, uiFam);
    gFontTiny = CreateFontW(-MulDiv(8, gDpi, 72), 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                            OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                            DEFAULT_PITCH, uiFam);
    HDC dc = GetDC(NULL);
    HGDIOBJ old = SelectObject(dc, gFontCode);
    TEXTMETRICW tm{};
    GetTextMetricsW(dc, &tm);
    SIZE sz{};
    GetTextExtentPoint32W(dc, L"M", 1, &sz);
    SelectObject(dc, old);
    ReleaseDC(NULL, dc);
    int emPx = MulDiv(gFontPt, gDpi, 72);
    gCharW = std::max(4, (int)sz.cx);
    // Use real emPx instead of Google Sans Code's inflated variable-font tmHeight
    gLineH = std::max(emPx + 4, (int)lround(emPx * (gSet.lineHeightPct / 100.0)));
    gTextPadY = (gLineH - tm.tmHeight) / 2;
    gCaretW = std::max(2, (int)lround(emPx * 0.13));
    gCaretH = std::max(emPx + dpx(2), (int)lround(emPx * 1.32));
    gCaretPadY = (gLineH - gCaretH) / 2;
    // Force caret to re-anchor on the new font/line-height grid
    gCaretLeadX = gCaretTrailX = gCaretLeadY = gCaretTrailY = -1.0f;
    gInCaret.leadX = gInCaret.trailX = gInCaret.tx = -1.0f;
}

// ---------------------------------------------------------------------------
// Text buffer helpers
// ---------------------------------------------------------------------------
static bool isHighSurrogate(wchar_t c) { return c >= 0xD800 && c <= 0xDBFF; }
static bool isLowSurrogate(wchar_t c) { return c >= 0xDC00 && c <= 0xDFFF; }
static int prevCodePoint(const std::wstring &s, int col)
{
    if (col <= 0) return 0;
    if (col > (int)s.size()) col = (int)s.size();
    if (isLowSurrogate(s[col - 1]) && col >= 2 && isHighSurrogate(s[col - 2])) return col - 2;
    if (col < (int)s.size() && isLowSurrogate(s[col]) && isHighSurrogate(s[col - 1])) return col - 1;
    return col - 1;
}
static int nextCodePoint(const std::wstring &s, int col)
{
    int n = (int)s.size();
    if (col < 0) col = 0;
    if (col >= n) return n;
    if (isHighSurrogate(s[col]) && col + 1 < n && isLowSurrogate(s[col + 1])) return col + 2;
    return col + 1;
}
static void popCodePoint(std::wstring &s)
{
    if (s.empty()) return;
    size_t n = s.size();
    if (n >= 2 && isLowSurrogate(s[n - 1]) && isHighSurrogate(s[n - 2])) s.erase(n - 2);
    else s.pop_back();
}
static int eraseBeforeCodePoint(std::wstring &s, int col)
{
    if (col <= 0) return 0;
    int from = prevCodePoint(s, col);
    int to = col;
    if (from < (int)s.size() && isHighSurrogate(s[from]) && to == from + 1 && to < (int)s.size() && isLowSurrogate(s[to]))
        to++;
    s.erase(from, to - from);
    return from;
}
static int eraseAtCodePoint(std::wstring &s, int col)
{
    if (col < 0 || col >= (int)s.size()) return col;
    int from = col, to = nextCodePoint(s, col);
    if (isLowSurrogate(s[col]) && col > 0 && isHighSurrogate(s[col - 1])) { from = col - 1; to = col + 1; }
    s.erase(from, to - from);
    return from;
}
static void clampPos(Pos &p)
{
    p.row = std::clamp(p.row, 0, (int)ed.lines.size() - 1);
    p.col = std::clamp(p.col, 0, (int)ed.lines[p.row].size());
    const std::wstring &ln = ed.lines[p.row];
    if (p.col > 0 && p.col < (int)ln.size() && isLowSurrogate(ln[p.col]) && isHighSurrogate(ln[p.col - 1]))
        p.col--;
}
static int charClass(wchar_t c)
{
    if (isHighSurrogate(c) || isLowSurrogate(c)) return 1;
    if (iswspace(c)) return 0;
    if (iswalnum(c) || c == L'_') return 1;
    return 2; // punctuation / operator
}
static Pos wordStepLeft(Pos p)
{
    if (p.col <= 0)
        return (p.row > 0) ? Pos{p.row - 1, (int)ed.lines[p.row - 1].size()} : Pos{0, 0};
    const std::wstring &ln = ed.lines[p.row];
    int c = std::min(p.col, (int)ln.size());
    if (c > 0 && c < (int)ln.size() && isLowSurrogate(ln[c]) && isHighSurrogate(ln[c - 1])) c--;
    while (c > 0)
    {
        int q = prevCodePoint(ln, c);
        if (charClass(ln[q]) == 0) c = q; else break;
    }
    if (c > 0)
    {
        int q = prevCodePoint(ln, c);
        int cls = charClass(ln[q]);
        while (c > 0)
        {
            int r = prevCodePoint(ln, c);
            if (charClass(ln[r]) != cls) break;
            c = r;
        }
    }
    return {p.row, c};
}
static Pos wordStepRight(Pos p)
{
    const std::wstring &ln = ed.lines[p.row];
    int n = (int)ln.size();
    if (p.col >= n)
        return (p.row + 1 < (int)ed.lines.size()) ? Pos{p.row + 1, 0} : Pos{p.row, n};
    int c = std::max(0, p.col);
    if (isLowSurrogate(ln[c]) && c > 0 && isHighSurrogate(ln[c - 1])) c = nextCodePoint(ln, c);
    if (c >= n)
        return (p.row + 1 < (int)ed.lines.size()) ? Pos{p.row + 1, 0} : Pos{p.row, n};
    int cls = charClass(ln[c]);
    if (cls == 0)
    {
        while (c < n && charClass(ln[c]) == 0) c = nextCodePoint(ln, c);
    }
    else
    {
        while (c < n && charClass(ln[c]) == cls) c = nextCodePoint(ln, c);
        while (c < n && charClass(ln[c]) == 0) c = nextCodePoint(ln, c);
    }
    return {p.row, c};
}
static bool hasSel() { return !(ed.cur == ed.anc); }
static void selRange(Pos &a, Pos &b) { a = ed.cur; b = ed.anc; if (b < a) std::swap(a, b); }

static size_t editorSnapshotBytes()
{
    size_t n = 0;
    for (const auto &ln : ed.lines) n += sizeof(std::wstring) + ln.size() * sizeof(wchar_t);
    return n;
}
static void pushUndo()
{
    ed.undo.push_back({ed.lines, ed.cur, ed.anc, ed.dirty});
    // Cap total undo memory (~32 MB) as well as snapshot count so huge buffers cannot balloon RAM.
    constexpr size_t kUndoBudget = 32ull * 1024 * 1024;
    size_t one = std::max<size_t>(1, editorSnapshotBytes());
    size_t maxU = std::max<size_t>(1, std::min<size_t>(100, kUndoBudget / one));
    if (ed.lines.size() > 20000) maxU = std::min<size_t>(maxU, 15);
    while (ed.undo.size() > maxU) ed.undo.erase(ed.undo.begin());
    ed.redo.clear();
    ed.blockCacheValid = false;
    gVisValid = false;
    gEdVer++;
}

static void shiftFolds(int atRow, int delta);
static void deleteSelection()
{
    if (!hasSel()) return;
    Pos a, b;
    selRange(a, b);
    if (a.row == b.row)
    {
        ed.lines[a.row].erase(a.col, b.col - a.col);
    }
    else
    {
        std::wstring tail = ed.lines[b.row].substr(b.col);
        ed.lines[a.row] = ed.lines[a.row].substr(0, a.col) + tail;
        ed.lines.erase(ed.lines.begin() + a.row + 1, ed.lines.begin() + b.row + 1);
        shiftFolds(a.row + 1, -(b.row - a.row));
    }
    ed.cur = ed.anc = a;
    ed.dirty = true;
    gVisValid = false; ed.blockCacheValid = false; gEdVer++;
}

static void insertText(const std::wstring &txt)
{
    bool hadSel = hasSel();
    if (hadSel) deleteSelection();
    if (txt.empty()) return;
    if (txt.size() == 1 && txt[0] != L'\r' && txt[0] != L'\n')
    {
        ed.lines[ed.cur.row].insert(ed.cur.col, 1, txt[0]);
        ed.cur.col++;
    }
    else
    {
        // Split once and insert in a single vector splice (O(N) instead of O(N^2) on large pastes)
        std::vector<std::wstring> parts(1);
        for (wchar_t ch : txt)
        {
            if (ch == L'\r') continue;
            if (ch == L'\n') parts.emplace_back();
            else parts.back().push_back(ch);
        }
        if (parts.size() == 1)
        {
            if (parts[0].empty() && !hadSel) return;
            ed.lines[ed.cur.row].insert(ed.cur.col, parts[0]);
            ed.cur.col += (int)parts[0].size();
        }
        else
        {
            int splitRow = ed.cur.row;
            std::wstring &first = ed.lines[ed.cur.row];
            std::wstring tail = first.substr(ed.cur.col);
            size_t addedLines = parts.size() - 1;
            shiftFolds(splitRow + 1, (int)addedLines);
            first.resize(ed.cur.col);
            first += parts[0];
            int lastRow = ed.cur.row + (int)parts.size() - 1;
            int lastCol = (int)parts.back().size();
            parts.back() += tail;
            ed.lines.insert(ed.lines.begin() + ed.cur.row + 1,
                            std::make_move_iterator(parts.begin() + 1),
                            std::make_move_iterator(parts.end()));
            ed.cur = {lastRow, lastCol};
        }
    }
    ed.anc = ed.cur;
    ed.dirty = true;
    gVisValid = false; ed.blockCacheValid = false; gEdVer++;
}

static void ensureCursorVisible();
static wchar_t closePair(wchar_t c)
{
    if (c == L'(') return L')';
    if (c == L'[') return L']';
    if (c == L'{') return L'}';
    if (c == L'"') return L'"';
    if (c == L'\'') return L'\'';
    return 0;
}
static bool isCloseDelim(wchar_t c) { return c == L')' || c == L']' || c == L'}' || c == L'"' || c == L'\''; }

static bool isRawStringStart(std::wstring_view ln, size_t i, std::wstring &outDelim, size_t &outBodyStart);
static size_t findRawStringEnd(std::wstring_view ln, size_t from, std::wstring_view delim);
static bool findMatchingBracket(Pos from, Pos &outA, Pos &outB)
{
    bool hasLex = (ed.blockCacheValid && ed.lexAt.size() == ed.lines.size());
    auto isCodeChar = [&](int row, int col) -> bool {
        if (row < 0 || row >= (int)ed.lines.size()) return false;
        const std::wstring &ln = ed.lines[row];
        if (col < 0 || col >= (int)ln.size()) return false;
        if (ln.size() > 8000) return true;
        if (hasLex && ed.lexAt[row].rawDelimId >= 0) return false;
        bool blk = (hasLex && ed.lexAt[row].inBlock != 0);
        wchar_t qs = (hasLex && ed.lexAt[row].inTemplate) ? L'`' : 0;
        for (int i = 0; i <= col; i++)
        {
            wchar_t c = ln[i];
            if (blk)
            {
                if (i == col) return false;
                if (c == L'*' && i + 1 < (int)ln.size() && ln[i + 1] == L'/') { blk = false; i++; }
                continue;
            }
            if (qs)
            {
                if (i == col) return false;
                if (c == L'\\' && i + 1 < (int)ln.size()) i++;
                else if (c == qs) qs = 0;
                continue;
            }
            if (ed.lang != LANG_JSON && ed.lang != LANG_CSS && c == L'/' && i + 1 < (int)ln.size() && ln[i + 1] == L'/')
                return false;
            if (ed.lang != LANG_JSON && c == L'/' && i + 1 < (int)ln.size() && ln[i + 1] == L'*')
            {
                if (i == col) return false;
                blk = true; i++; continue;
            }
            if ((ed.lang == LANG_CPP || ed.lang == LANG_OBJC) && c == L'R')
            {
                std::wstring dm; size_t bs = 0;
                if (isRawStringStart(ln, (size_t)i, dm, bs))
                {
                    size_t endR = findRawStringEnd(ln, bs, dm);
                    if (endR == std::wstring::npos || col < (int)(endR + 1 + dm.size() + 1))
                        return false;
                    i = (int)(endR + 1 + dm.size());
                    continue;
                }
            }
            if (ed.lang != LANG_JSON && c == L'\'' && i > 0 && i + 1 < (int)ln.size() && iswalnum(ln[i - 1]) && iswalnum(ln[i + 1]))
                continue;
            if (c == L'"' || (ed.lang != LANG_JSON && c == L'\'') || (ed.lang == LANG_JS && c == L'`'))
            {
                if (i == col) return false;
                qs = c; continue;
            }
        }
        return !blk && !qs;
    };
    auto tryAt = [&](Pos p) -> bool {
        if (p.row < 0 || p.row >= (int)ed.lines.size()) return false;
        const std::wstring &ln = ed.lines[p.row];
        if (p.col < 0 || p.col >= (int)ln.size()) return false;
        wchar_t ch = ln[p.col], match = 0;
        int dir = 0;
        if (ch == L'(') { match = L')'; dir = 1; }
        else if (ch == L'[') { match = L']'; dir = 1; }
        else if (ch == L'{') { match = L'}'; dir = 1; }
        else if (ch == L')') { match = L'('; dir = -1; }
        else if (ch == L']') { match = L'['; dir = -1; }
        else if (ch == L'}') { match = L'{'; dir = -1; }
        else return false;
        if (!isCodeChar(p.row, p.col)) return false;
        int depth = 0;
        Pos q = p;
        for (int steps = 0; steps < 20000; steps++)
        {
            wchar_t c = ed.lines[q.row][q.col];
            if ((c == ch || c == match) && isCodeChar(q.row, q.col))
            {
                if (c == ch) depth++;
                else if (--depth == 0) { outA = p; outB = q; return true; }
            }
            if (dir > 0)
            {
                if (++q.col >= (int)ed.lines[q.row].size()) { if (++q.row >= (int)ed.lines.size()) break; q.col = 0; }
            }
            else
            {
                if (--q.col < 0)
                {
                    do { if (--q.row < 0) { q.row = -1; break; } q.col = (int)ed.lines[q.row].size() - 1; } while (q.col < 0);
                    if (q.row < 0) break;
                }
            }
        }
        return false;
    };
    return tryAt(from) || tryAt({from.row, from.col - 1});
}

static bool jumpFind(bool back)
{
    if (gFindQuery.empty()) return false;
    int n = (int)ed.lines.size();
    int r = ed.cur.row, c = ed.cur.col;
    if (back)
    {
        Pos a, b;
        if (hasSel()) { selRange(a, b); if (a.row == b.row && a.row == r) c = a.col - 1; else c = ed.cur.col - 1; }
        else c = ed.cur.col - 1;
    }
    for (int i = 0; i <= n; i++)
    {
        const std::wstring &ln = ed.lines[r];
        size_t pos = std::wstring::npos;
        if (back)
        {
            if (c >= 0) pos = ln.rfind(gFindQuery, (size_t)c);
        }
        else pos = ln.find(gFindQuery, c < 0 ? 0 : (size_t)c);
        if (pos != std::wstring::npos)
        {
            ed.anc = {r, (int)pos};
            ed.cur = {r, (int)(pos + gFindQuery.size())};
            ensureCursorVisible();
            return true;
        }
        r = (r + (back ? n - 1 : 1)) % n;
        c = back ? (int)ed.lines[r].size() : 0;
    }
    return false;
}

static std::wstring selectedText()
{
    if (!hasSel()) return L"";
    Pos a, b;
    selRange(a, b);
    if (a.row == b.row) return ed.lines[a.row].substr(a.col, b.col - a.col);
    std::wstring out = ed.lines[a.row].substr(a.col) + L"\r\n";
    for (int r = a.row + 1; r < b.row; r++) out += ed.lines[r] + L"\r\n";
    out += ed.lines[b.row].substr(0, b.col);
    return out;
}

static std::wstring wordBeforeCursor()
{
    const std::wstring &ln = ed.lines[ed.cur.row];
    int i = ed.cur.col;
    while (i > 0 && (iswalnum(ln[i - 1]) || ln[i - 1] == L'_')) i--;
    return ln.substr(i, ed.cur.col - i);
}

static int wheelLines()
{
    UINT wl = 3;
    if (!SystemParametersInfoW(SPI_GETWHEELSCROLLLINES, 0, &wl, 0)) wl = 3;
    if (wl == 0) wl = 3;
    return (wl == WHEEL_PAGESCROLL) ? -1 : (int)std::min<UINT>(wl, 20);
}
static inline bool isIdentChW(wchar_t c) { return iswalnum(c) || c == L'_'; }
static const std::wstring &rawDelimStr(int id)
{
    static const std::wstring kEmpty;
    if (id >= 0 && id < (int)ed.rawDelims.size()) return ed.rawDelims[id];
    return kEmpty;
}
static int rawDelimIndex(const std::wstring &delim)
{
    if (ed.rawDelims.empty()) ed.rawDelims.push_back(L"");
    for (size_t i = 0; i < ed.rawDelims.size(); i++)
        if (ed.rawDelims[i] == delim) return (int)i;
    if (ed.rawDelims.size() >= 256) return -1;
    ed.rawDelims.push_back(delim);
    return (int)ed.rawDelims.size() - 1;
}
static bool isRawStringStart(std::wstring_view ln, size_t i, std::wstring &outDelim, size_t &outBodyStart)
{
    size_t n = ln.size();
    if (i + 2 >= n || ln[i] != L'R' || ln[i + 1] != L'"') return false;
    if (i > 0)
    {
        wchar_t p = ln[i - 1];
        bool okPrefix = !isIdentChW(p);
        if (!okPrefix && (p == L'L' || p == L'u' || p == L'U'))
            okPrefix = (i == 1 || !isIdentChW(ln[i - 2]));
        else if (!okPrefix && p == L'8' && i >= 2 && ln[i - 2] == L'u')
            okPrefix = (i == 2 || !isIdentChW(ln[i - 3]));
        if (!okPrefix) return false;
    }
    size_t open = ln.find(L'(', i + 2);
    if (open == std::wstring_view::npos || open - (i + 2) > 16) return false;
    for (size_t k = i + 2; k < open; k++)
    {
        wchar_t ch = ln[k];
        if (ch == L')' || ch == L'\\' || iswspace(ch)) return false;
    }
    outDelim.assign(ln.data() + i + 2, open - (i + 2));
    outBodyStart = open + 1;
    return true;
}
static size_t findRawStringEnd(std::wstring_view ln, size_t from, std::wstring_view delim)
{
    size_t p = from, n = ln.size(), dl = delim.size();
    while ((p = ln.find(L')', p)) != std::wstring_view::npos)
    {
        if (p + 1 + dl < n && (dl == 0 || ln.compare(p + 1, dl, delim) == 0) && ln[p + 1 + dl] == L'"')
            return p;
        p++;
    }
    return std::wstring_view::npos;
}
static Lang detectRawLangSeg(std::wstring_view delim, const std::wstring_view *single, const std::vector<std::wstring> *lines, size_t startRow, size_t bodyStart, bool &outSvg)
{
    outSvg = false;
    bool maybeSvg = false;
    std::wstring dl = toLowerW(delim);
    if (!dl.empty())
    {
        if (dl == L"glsl" || dl == L"vert" || dl == L"frag" || dl == L"geom" || dl == L"comp" ||
            dl == L"shader" || dl == L"vs" || dl == L"fs" || dl.find(L"glsl") != std::wstring::npos) return LANG_GLSL;
        if (dl == L"hlsl" || dl == L"fx" || dl.find(L"hlsl") != std::wstring::npos) return LANG_HLSL;
        if (dl == L"svg" || dl.find(L"svg") != std::wstring::npos) { outSvg = true; return LANG_HTML; }
        if (dl == L"html" || dl == L"xml" || dl.find(L"html") != std::wstring::npos || dl.find(L"xml") != std::wstring::npos) return LANG_HTML;
        if (dl == L"css" || dl.find(L"css") != std::wstring::npos) return LANG_CSS;
        if (dl == L"json" || dl.find(L"json") != std::wstring::npos) return LANG_JSON;
        if (dl == L"js" || dl == L"javascript" || dl == L"mjs") return LANG_JS;
    }
    int glScore = 0, hlScore = 0, htmlScore = 0, jsonScore = 0;
    size_t total = single ? 1 : (lines ? lines->size() : 0);
    size_t maxRow = std::min(total, startRow + 64);
    for (size_t r = startRow; r < maxRow; r++)
    {
        std::wstring_view ln = single ? *single : std::wstring_view((*lines)[r]);
        size_t s0 = (r == startRow) ? std::min(bodyStart, ln.size()) : 0;
        size_t s1 = findRawStringEnd(ln, s0, delim);
        std::wstring_view seg = ln.substr(s0, ((s1 == std::wstring_view::npos) ? ln.size() : s1) - s0);
        if (seg.find(L"#version") != std::wstring_view::npos || seg.find(L"gl_Position") != std::wstring_view::npos ||
            seg.find(L"gl_FragCoord") != std::wstring_view::npos || seg.find(L"gl_FragColor") != std::wstring_view::npos ||
            seg.find(L"gl_GlobalInvocationID") != std::wstring_view::npos || seg.find(L"gl_VertexID") != std::wstring_view::npos ||
            seg.find(L"gl_InstanceID") != std::wstring_view::npos || seg.find(L"FragColor") != std::wstring_view::npos ||
            seg.find(L"sampler2D") != std::wstring_view::npos || seg.find(L"samplerCube") != std::wstring_view::npos ||
            seg.find(L"layout (") != std::wstring_view::npos || seg.find(L"texture(") != std::wstring_view::npos ||
            seg.find(L"discard;") != std::wstring_view::npos) glScore += 3;
        if (seg.find(L"vec2") != std::wstring_view::npos || seg.find(L"vec3") != std::wstring_view::npos ||
            seg.find(L"vec4") != std::wstring_view::npos || seg.find(L"mat4") != std::wstring_view::npos ||
            seg.find(L"in vec") != std::wstring_view::npos || seg.find(L"out vec") != std::wstring_view::npos ||
            seg.find(L"uniform ") != std::wstring_view::npos) glScore++;
        if (seg.find(L"cbuffer") != std::wstring_view::npos || seg.find(L"SV_Position") != std::wstring_view::npos ||
            seg.find(L"SV_Target") != std::wstring_view::npos || seg.find(L"Texture2D") != std::wstring_view::npos ||
            seg.find(L"float4x4") != std::wstring_view::npos) hlScore += 3;
        if (seg.find(L"float4") != std::wstring_view::npos || seg.find(L"SamplerState") != std::wstring_view::npos) hlScore++;
        if (seg.find(L"<svg") != std::wstring_view::npos) { maybeSvg = true; htmlScore += 4; }
        if (seg.find(L"<html") != std::wstring_view::npos || seg.find(L"<!DOCTYPE") != std::wstring_view::npos ||
            seg.find(L"<?xml") != std::wstring_view::npos || seg.find(L"</div") != std::wstring_view::npos) htmlScore += 3;
        if (seg.find(L"{\"") != std::wstring_view::npos && seg.find(L"\":") != std::wstring_view::npos) jsonScore += 2;
        if (s1 != std::wstring::npos) break;
    }
    if (glScore >= 2 && glScore >= hlScore) return LANG_GLSL;
    if (hlScore >= 2) return LANG_HLSL;
    if (htmlScore >= 2) { outSvg = maybeSvg; return LANG_HTML; }
    if (jsonScore >= 2 && glScore == 0 && hlScore == 0) return LANG_JSON;
    return LANG_PLAIN;
}
static Lang detectRawLang(const std::wstring &delim, const std::vector<std::wstring> &lines, size_t startRow, size_t bodyStart, bool &outSvg)
{
    return detectRawLangSeg(delim, NULL, &lines, startRow, bodyStart, outSvg);
}
static COLORREF blendRgb(COLORREF a, COLORREF b, float f)
{
    return RGB((int)(GetRValue(a) + (GetRValue(b) - GetRValue(a)) * f),
               (int)(GetGValue(a) + (GetGValue(b) - GetGValue(a)) * f),
               (int)(GetBValue(a) + (GetBValue(b) - GetBValue(a)) * f));
}
static COLORREF braceRainbowColor(int depth, const ThemeColors &t)
{
    static const COLORREF dark[8] = {
        RGB(255, 196, 107), RGB(112, 190, 255), RGB(110, 230, 160), RGB(255, 128, 160),
        RGB(200, 160, 255), RGB(90, 215, 220), RGB(255, 160, 110), RGB(190, 220, 110)
    };
    static const COLORREF light[8] = {
        RGB(180, 83, 9), RGB(29, 78, 216), RGB(4, 120, 87), RGB(190, 18, 60),
        RGB(109, 40, 217), RGB(14, 116, 144), RGB(194, 65, 12), RGB(77, 124, 15)
    };
    int d = ((depth % 8) + 8) % 8;
    return (colorIsLight(t.bgEditor) ? light : dark)[d];
}
static ThemeColors makeRawCodeTheme(const ThemeColors &t)
{
    ThemeColors rt = t;
    rt.text    = blendRgb(t.text,    t.string, 0.36f);
    rt.keyword = blendRgb(t.keyword, t.string, 0.38f);
    rt.type    = blendRgb(t.type,    t.string, 0.38f);
    rt.func    = blendRgb(t.func,    t.string, 0.38f);
    rt.number  = blendRgb(t.number,  t.string, 0.32f);
    rt.preproc = blendRgb(t.preproc, t.string, 0.35f);
    rt.op      = blendRgb(t.op,      t.string, 0.42f);
    rt.comment = blendRgb(t.comment, t.string, 0.25f);
    return rt;
}
static void ensureLexCache()
{
    if (ed.lang != LANG_JSON && !usesCBlockComments(ed.lang)) return;
    if (ed.blockCacheValid && ed.lexAt.size() == ed.lines.size()) return;
    ed.lexAt.assign(ed.lines.size(), LineLexState{});
    ed.rawDelims.clear();
    ed.rawDelims.push_back(L"");
    ed.rawOpenLang.assign(ed.lines.size(), 255);
    LineLexState st{};
    int braceDepth = 0;
    bool allowRaw = (ed.lang == LANG_CPP || ed.lang == LANG_OBJC);
    for (size_t r = 0; r < ed.lines.size(); r++)
    {
        st.braceDepth = (uint16_t)std::clamp(braceDepth, 0, 65535);
        ed.lexAt[r] = st;
        const std::wstring &ln = ed.lines[r];
        size_t i = 0;
        auto scanRawComments = [&](size_t a, size_t b) {
            int depth = st.rawBraceDepth;
            if (st.rawLang == LANG_HTML)
            {
                bool inTag = false;
                for (size_t q = a; q < b; q++)
                {
                    wchar_t c = ln[q];
                    if (!inTag && c == L'<' && q + 3 < b && ln.compare(q, 4, L"<!--") == 0)
                    {
                        size_t e = ln.find(L"-->", q + 4);
                        if (e == std::wstring::npos || e >= b) break;
                        q = e + 2; continue;
                    }
                    if (inTag)
                    {
                        if (c == L'"' || c == L'\'')
                        {
                            size_t e = q + 1;
                            while (e < b && ln[e] != c) e++;
                            q = (e < b) ? e : b - 1; continue;
                        }
                        if (c == L'>') { inTag = false; continue; }
                    }
                    else if (c == L'<') { inTag = true; continue; }
                    if (c == L'{') { if (depth < 65000) depth++; }
                    else if (c == L'}' && depth > 0) depth--;
                }
                st.rawBraceDepth = (uint16_t)std::clamp(depth, 0, 65535);
                return;
            }
            if (!usesCBlockComments((Lang)st.rawLang) && st.rawLang != LANG_JSON) return;
            wchar_t rs = 0;
            for (size_t q = a; q < b; q++)
            {
                if (rs) { if (ln[q] == L'\\' && q + 1 < b) q++; else if (ln[q] == rs) rs = 0; continue; }
                if (!st.rawInBlock && st.rawLang != LANG_JSON && ln[q] == L'\'' && q > a && q + 1 < b && iswalnum(ln[q - 1]) && iswalnum(ln[q + 1])) continue;
                if (!st.rawInBlock && (ln[q] == L'"' || (st.rawLang != LANG_JSON && ln[q] == L'\'') || (st.rawLang == LANG_JS && ln[q] == L'`'))) { rs = ln[q]; continue; }
                if (!st.rawInBlock && st.rawLang != LANG_CSS && ln[q] == L'/' && q + 1 < b && ln[q + 1] == L'/') break;
                if (st.rawLang != LANG_JSON && !st.rawInBlock && ln[q] == L'/' && q + 1 < b && ln[q + 1] == L'*') { st.rawInBlock = 1; q++; continue; }
                if (st.rawLang != LANG_JSON && st.rawInBlock && ln[q] == L'*' && q + 1 < b && ln[q + 1] == L'/') { st.rawInBlock = 0; q++; continue; }
                if (!st.rawInBlock)
                {
                    if (ln[q] == L'{') { if (depth < 65000) depth++; }
                    else if (ln[q] == L'}' && depth > 0) depth--;
                }
            }
            st.rawBraceDepth = (uint16_t)std::clamp(depth, 0, 65535);
        };
        if (st.rawDelimId >= 0)
        {
            const std::wstring &dm = rawDelimStr(st.rawDelimId);
            size_t endR = findRawStringEnd(ln, 0, dm);
            if (endR == std::wstring::npos) { scanRawComments(0, ln.size()); continue; }
            i = endR + 1 + dm.size() + 1;
            st.rawDelimId = -1; st.rawLang = 0; st.rawSvg = 0; st.rawInBlock = 0; st.rawBraceDepth = 0;
        }
        wchar_t inStr = st.inTemplate ? L'`' : 0;
        for (; i < ln.size(); i++)
        {
            if (inStr)
            {
                if (ln[i] == L'\\' && i + 1 < ln.size()) { i++; continue; }
                if (ln[i] == inStr) { inStr = 0; st.inTemplate = 0; }
                continue;
            }
            if (!st.inBlock && allowRaw && ln[i] == L'R')
            {
                std::wstring dm; size_t bs = 0;
                if (isRawStringStart(ln, i, dm, bs))
                {
                    size_t endR = findRawStringEnd(ln, bs, dm);
                    if (endR == std::wstring::npos)
                    {
                        int rid = rawDelimIndex(dm);
                        if (rid >= 0)
                        {
                            bool isSvg = false;
                            Lang rl = detectRawLang(dm, ed.lines, r, bs, isSvg);
                            ed.rawOpenLang[r] = (uint8_t)rl;
                            st.rawDelimId = (int16_t)rid;
                            st.rawLang = (uint8_t)rl;
                            st.rawSvg = (rl == LANG_HTML && isSvg) ? 1 : 0;
                            st.rawInBlock = 0;
                            st.rawBraceDepth = 0;
                            scanRawComments(bs, ln.size());
                        }
                        break;
                    }
                    i = endR + 1 + dm.size();
                    continue;
                }
            }
            if (ed.lang != LANG_JSON && !st.inBlock && ln[i] == L'\'' && i > 0 && i + 1 < ln.size() && iswalnum(ln[i - 1]) && iswalnum(ln[i + 1])) continue;
            if (!st.inBlock && (ln[i] == L'"' || (ed.lang != LANG_JSON && ln[i] == L'\'') || (ed.lang == LANG_JS && ln[i] == L'`')))
            {
                inStr = ln[i];
                if (ed.lang == LANG_JS && ln[i] == L'`') st.inTemplate = 1;
                continue;
            }
            if (!st.inBlock)
            {
                if (ln[i] == L'{') { if (braceDepth < 65000) braceDepth++; }
                else if (ln[i] == L'}' && braceDepth > 0) braceDepth--;
            }
            if (i + 1 >= ln.size()) break;
            if (ed.lang != LANG_CSS && !st.inBlock && ln[i] == L'/' && ln[i + 1] == L'/') break;
            if (ed.lang != LANG_JSON && !st.inBlock && ln[i] == L'/' && ln[i + 1] == L'*') { st.inBlock = 1; i++; }
            else if (ed.lang != LANG_JSON && st.inBlock && ln[i] == L'*' && ln[i + 1] == L'/') { st.inBlock = 0; i++; }
        }
    }
    ed.blockCacheValid = true;
}
static int rawStringSnipGroupAt(Pos pos)
{
    if (ed.lang != LANG_CPP && ed.lang != LANG_OBJC) return -1;
    if (pos.row < 0 || pos.row >= (int)ed.lines.size()) return -1;
    ensureLexCache();
    LineLexState st = (pos.row < (int)ed.lexAt.size()) ? ed.lexAt[pos.row] : LineLexState{};
    const std::wstring &ln = ed.lines[pos.row];
    size_t lim = (size_t)std::clamp(pos.col, 0, (int)ln.size());
    size_t i = 0;
    if (st.rawDelimId >= 0)
    {
        const std::wstring &dm = rawDelimStr(st.rawDelimId);
        size_t endR = findRawStringEnd(ln, 0, dm);
        if (endR == std::wstring::npos || lim <= endR)
        {
            if (st.rawLang == LANG_HTML && st.rawSvg) return SNIP_SVG;
            if (st.rawLang == LANG_GLSL) return SNIP_GLSL;
            if (st.rawLang == LANG_HLSL) return SNIP_HLSL;
            return -2;
        }
        i = endR + 1 + dm.size() + 1;
        st.rawDelimId = -1; st.rawLang = 0; st.rawSvg = 0;
    }
    bool inBlk = (st.inBlock != 0);
    wchar_t inStr = 0;
    for (; i < lim; i++)
    {
        if (inStr)
        {
            if (ln[i] == L'\\' && i + 1 < ln.size()) { i++; continue; }
            if (ln[i] == inStr) inStr = 0;
            continue;
        }
        if (inBlk)
        {
            if (i + 1 < ln.size() && ln[i] == L'*' && ln[i + 1] == L'/') { inBlk = false; i++; }
            continue;
        }
        if (ln[i] == L'/' && i + 1 < ln.size() && ln[i + 1] == L'/') return -1;
        if (ln[i] == L'/' && i + 1 < ln.size() && ln[i + 1] == L'*') { inBlk = true; i++; continue; }
        if (ln[i] == L'R')
        {
            std::wstring dm; size_t bs = 0;
            if (isRawStringStart(ln, i, dm, bs))
            {
                size_t endR = findRawStringEnd(ln, bs, dm);
                if (lim >= bs && (endR == std::wstring::npos || lim <= endR))
                {
                    bool isSvg = false;
                    Lang rl = detectRawLang(dm, ed.lines, (size_t)pos.row, bs, isSvg);
                    if (rl == LANG_HTML && isSvg) return SNIP_SVG;
                    if (rl == LANG_GLSL) return SNIP_GLSL;
                    if (rl == LANG_HLSL) return SNIP_HLSL;
                    return -2;
                }
                if (endR == std::wstring::npos) return -1;
                i = endR + 1 + dm.size();
                continue;
            }
        }
        if (ln[i] == L'\'' && i > 0 && i + 1 < ln.size() && iswalnum(ln[i - 1]) && iswalnum(ln[i + 1])) continue;
        if (ln[i] == L'"' || ln[i] == L'\'') { inStr = ln[i]; continue; }
    }
    return -1;
}
static int activeSnipGroup()
{
    int rawGrp = rawStringSnipGroupAt(ed.cur);
    if (rawGrp == -2) return -1;
    if (rawGrp >= 0) return rawGrp;
    if (ed.lang == LANG_CPP) return SNIP_CPP;
    if (ed.lang == LANG_OBJC) return SNIP_OBJC;
    if (ed.lang == LANG_GLSL) return SNIP_GLSL;
    if (ed.lang == LANG_HLSL) return SNIP_HLSL;
    if (ed.lang == LANG_MD) return SNIP_MD;
    if (ed.lang == LANG_CMAKE) return SNIP_CMAKE;
    if (isSvgDoc()) return SNIP_SVG;
    return -1;
}
static bool isOpenGLContext()
{
    if (gProjMode >= 2) return true;
    static std::wstring sGlRoot;
    static int sGlMode = -1;
    static bool sGlFolder = false;
    if (sGlRoot != gExpRoot || sGlMode != gProjMode)
    {
        sGlRoot = gExpRoot; sGlMode = gProjMode; sGlFolder = false;
        if (!gExpRoot.empty())
        {
            sGlFolder = dirExistsW(joinPath(gExpRoot, L"third_party\\glfw")) ||
                        dirExistsW(joinPath(gExpRoot, L"third_party\\glad")) ||
                        dirExistsW(joinPath(gExpRoot, L"include\\GLFW")) ||
                        fileExists(joinPath(gExpRoot, L"libs\\glfw3.lib"));
        }
    }
    if (sGlFolder) return true;
    size_t lim = std::min<size_t>(120, ed.lines.size());
    for (size_t i = 0; i < lim; i++)
    {
        const std::wstring &ln = ed.lines[i];
        if (ln.find(L"GLFW/") != std::wstring::npos || ln.find(L"glad/") != std::wstring::npos ||
            ln.find(L"<GL/") != std::wstring::npos || ln.find(L"glfwInit") != std::wstring::npos ||
            ln.find(L"glClear") != std::wstring::npos || ln.find(L"GLuint") != std::wstring::npos ||
            ln.find(L"glm/") != std::wstring::npos)
            return true;
    }
    return false;
}
static void updateAutocomplete()
{
    int grp = activeSnipGroup();
    if (grp < 0) { ed.acOpen = false; ed.acList.clear(); return; }
    std::wstring w = wordBeforeCursor();
    ed.acList.clear();
    if (w.empty()) { ed.acOpen = false; return; }
    std::wstring lo = toLowerW(w);
    bool allowGl = (grp == SNIP_CPP || grp == SNIP_OBJC) && isOpenGLContext();
    for (const auto &s : builtinSnippets())
    {
        bool matchGrp = (s.group == grp) || (grp == SNIP_OBJC && s.group == SNIP_CPP) || (allowGl && s.group == SNIP_GL);
        if (!matchGrp) continue;
        std::wstring_view tr(s.trigger);
        if (tr.size() >= lo.size() && _wcsnicmp(tr.data(), lo.data(), lo.size()) == 0)
            ed.acList.push_back(&s);
    }
    // Whole single-line syntax snippets come before multi-line group/block snippets;
    // then prefer exact case-sensitive prefix match, then shorter triggers.
    std::stable_sort(ed.acList.begin(), ed.acList.end(), [&](const Snippet *a, const Snippet *b) {
        bool aExact = (wcsncmp(a->trigger, w.c_str(), w.size()) == 0);
        bool bExact = (wcsncmp(b->trigger, w.c_str(), w.size()) == 0);
        if (aExact != bExact) return aExact;
        bool aGrp = (wcschr(a->tpl, L'\n') != nullptr);
        bool bGrp = (wcschr(b->tpl, L'\n') != nullptr);
        if (aGrp != bGrp) return !aGrp;
        return wcslen(a->trigger) < wcslen(b->trigger);
    });
    ed.acOpen = !ed.acList.empty();
    if (ed.acSel >= (int)ed.acList.size()) ed.acSel = 0;
}

static bool acceptSnippet()
{
    if (!ed.acOpen || ed.acList.empty()) return false;
    const Snippet *s = ed.acList[std::max(0, std::min(ed.acSel, (int)ed.acList.size() - 1))];
    std::wstring w = wordBeforeCursor();
    pushUndo();
    ed.lines[ed.cur.row].erase(ed.cur.col - w.size(), w.size());
    ed.cur.col -= (int)w.size();
    ed.anc = ed.cur;
    // Match current line indentation for multi-line snippets
    std::wstring indent;
    for (wchar_t c : ed.lines[ed.cur.row]) { if (c == L' ' || c == L'\t') indent.push_back(c); else break; }
    std::wstring tpl = s->tpl;
    std::wstring expanded;
    int caretOffset = -1;
    for (size_t i = 0; i < tpl.size(); i++)
    {
        if (tpl[i] == L'|' && caretOffset < 0) { caretOffset = (int)expanded.size(); continue; }
        expanded.push_back(tpl[i]);
        if (tpl[i] == L'\n') expanded += indent;
    }
    Pos start = ed.cur;
    insertText(expanded);
    if (caretOffset >= 0)
    {
        Pos p = start;
        for (int i = 0; i < caretOffset; i++)
        {
            if (expanded[i] == L'\n') { p.row++; p.col = 0; }
            else p.col++;
        }
        ed.cur = ed.anc = p;
    }
    ed.acOpen = false;
    ensureCursorVisible();
    return true;
}

static int wrapColsFor(const RECT &er, int gutW)
{
    return std::max(8, (int)((er.right - (er.left + gutW) - dpx(24)) / std::max(1, gCharW)));
}
static bool foldSupportedLang()
{
    return !ed.isBinary && !ed.isImage && ed.flcType == 0 &&
           (ed.lang == LANG_CPP || ed.lang == LANG_OBJC || ed.lang == LANG_GLSL ||
            ed.lang == LANG_HLSL || ed.lang == LANG_JS || ed.lang == LANG_CSS || ed.lang == LANG_JSON);
}
static void clearFolds()
{
    if (!gFoldedLines.empty()) { gFoldedLines.clear(); gFoldVer++; gVisValid = false; }
}
static void shiftFolds(int atRow, int delta)
{
    if (gFoldedLines.empty() || delta == 0) return;
    std::unordered_set<int> next;
    bool changed = false;
    int delEnd = (delta < 0) ? (atRow - delta) : atRow;
    for (int r : gFoldedLines)
    {
        if (r < atRow) next.insert(r);
        else if (delta < 0 && r < delEnd) changed = true;
        else { next.insert(r + delta); changed = true; }
    }
    if (changed) { gFoldedLines.swap(next); gFoldVer++; gVisValid = false; }
}
static int foldEndLine(int startRow)
{
    if (!foldSupportedLang() || startRow < 0 || startRow >= (int)ed.lines.size()) return -1;
    const std::wstring &s0 = ed.lines[startRow];
    if (s0.size() > 8000) return -1;
    ensureLexCache();
    bool hasLex = (ed.lexAt.size() == ed.lines.size());
    if (hasLex && (ed.lexAt[startRow].inBlock || ed.lexAt[startRow].rawDelimId >= 0 || ed.lexAt[startRow].inTemplate)) return -1;
    int depth = 0; bool sawOpen = false;
    bool allowRaw = (ed.lang == LANG_CPP || ed.lang == LANG_OBJC);
    int lim = std::min((int)ed.lines.size(), startRow + 4000);
    for (int r = startRow; r < lim; r++)
    {
        const std::wstring &ln = ed.lines[r];
        if (ln.size() > 8000) return -1;
        size_t i = 0;
        if (hasLex && ed.lexAt[r].rawDelimId >= 0)
        {
            const std::wstring &dm = rawDelimStr(ed.lexAt[r].rawDelimId);
            size_t endR = findRawStringEnd(ln, 0, dm);
            if (endR == std::wstring::npos) continue;
            i = endR + 1 + dm.size() + 1;
        }
        wchar_t qs = (hasLex && ed.lexAt[r].inTemplate) ? L'`' : 0;
        bool blk = (hasLex && ed.lexAt[r].inBlock && i == 0);
        for (; i < ln.size(); i++)
        {
            wchar_t c = ln[i];
            if (blk) { if (c == L'*' && i + 1 < ln.size() && ln[i + 1] == L'/') { blk = false; i++; } continue; }
            if (qs) { if (c == L'\\' && i + 1 < ln.size()) i++; else if (c == qs) qs = 0; continue; }
            if (ed.lang != LANG_JSON && ed.lang != LANG_CSS && c == L'/' && i + 1 < ln.size() && ln[i + 1] == L'/') break;
            if (ed.lang != LANG_JSON && c == L'/' && i + 1 < ln.size() && ln[i + 1] == L'*') { blk = true; i++; continue; }
            if (allowRaw && c == L'R')
            {
                std::wstring dm; size_t bs = 0;
                if (isRawStringStart(ln, i, dm, bs))
                {
                    size_t endR = findRawStringEnd(ln, bs, dm);
                    if (endR == std::wstring::npos) break;
                    i = endR + 1 + dm.size();
                    continue;
                }
            }
            if (ed.lang != LANG_JSON && c == L'\'' && i > 0 && i + 1 < ln.size() && iswalnum(ln[i - 1]) && iswalnum(ln[i + 1])) continue;
            if (c == L'"' || (ed.lang != LANG_JSON && c == L'\'') || (ed.lang == LANG_JS && c == L'`')) { qs = c; continue; }
            if (c == L'{') { depth++; sawOpen = true; }
            else if (c == L'}' && sawOpen && --depth == 0) return (r > startRow) ? r : -1;
        }
        if (r == startRow && !sawOpen) return -1;
    }
    return -1;
}
static void unfoldContaining(int row)
{
    if (gFoldedLines.empty()) return;
    bool changed = false;
    for (auto it = gFoldedLines.begin(); it != gFoldedLines.end();)
    {
        int fe = foldEndLine(*it);
        if (fe <= *it || (row > *it && row <= fe)) { it = gFoldedLines.erase(it); changed = true; }
        else ++it;
    }
    if (changed) { gFoldVer++; gVisValid = false; }
}
static void ensureVisRows(int wrapCols)
{
    if (gVisValid && gLastWrapCols == wrapCols && gLastWordWrap == gSet.wordWrap) return;
    gVisValid = true;
    gLastWrapCols = wrapCols;
    gLastWordWrap = gSet.wordWrap;
    gVisRows.clear();
    gVisRows.reserve(ed.lines.size());
    for (int r = 0; r < (int)ed.lines.size(); r++)
    {
        const std::wstring &ln = ed.lines[r];
        int n = (int)ln.size();
        if (!gFoldedLines.empty() && gFoldedLines.count(r))
        {
            int fe = foldEndLine(r);
            if (fe > r)
            {
                gVisRows.push_back({r, 0, n});
                r = fe;
                continue;
            }
        }
        if (!gSet.wordWrap || n <= wrapCols || n > 20000)
        {
            gVisRows.push_back({r, 0, n});
            continue;
        }
        int c0 = 0;
        while (c0 < n)
        {
            int rem = n - c0;
            if (rem <= wrapCols) { gVisRows.push_back({r, c0, rem}); break; }
            int cut = c0 + wrapCols;
            int sp = cut;
            while (sp > c0 + wrapCols / 2 && ln[sp] != L' ' && ln[sp] != L'\t') sp--;
            if (ln[sp] == L' ' || ln[sp] == L'\t') cut = sp + 1;
            if (cut < n && cut > c0 + 1 && isLowSurrogate(ln[cut]) && isHighSurrogate(ln[cut - 1])) cut--;
            gVisRows.push_back({r, c0, cut - c0});
            c0 = cut;
        }
    }
    if (gVisRows.empty()) gVisRows.push_back({0, 0, 0});
}
static int findVisRow(Pos p)
{
    int lo = 0, hi = (int)gVisRows.size() - 1;
    while (lo <= hi)
    {
        int mid = (lo + hi) / 2;
        const auto &vr = gVisRows[mid];
        if (vr.line < p.row) lo = mid + 1;
        else if (vr.line > p.row) hi = mid - 1;
        else
        {
            bool lastOfLine = (mid + 1 >= (int)gVisRows.size() || gVisRows[mid + 1].line != p.row);
            if (p.col < vr.col0) hi = mid - 1;
            else if (p.col >= vr.col0 + vr.len && !lastOfLine) lo = mid + 1;
            else return mid;
        }
    }
    return std::max(0, std::min((int)gVisRows.size() - 1, lo));
}
static double editorMaxScrollY(int vh)
{
    int pad = std::min(std::max(0, vh - gLineH), gLineH * 4);
    return std::max(0.0, (double)gVisRows.size() * gLineH - vh + pad);
}
static void ensureCursorVisible()
{
    if (!hMain) return;
    unfoldContaining(ed.cur.row);
    RECT cr{}; GetClientRect(hMain, &cr);
    RECT er = edRect(cr.right, cr.bottom);
    HDC dc = GetDC(hMain);
    if (!dc) return;
    int gw = gutterWidth(dc);
    ReleaseDC(hMain, dc);
    ensureVisRows(wrapColsFor(er, gw));
    int vr = findVisRow(ed.cur);
    int vh = std::max(1, (int)(er.bottom - er.top));
    int botMargin = (vh >= 2 * gLineH) ? gLineH : 0;
    double topY = vr * gLineH;
    double botY = topY + gLineH;
    if (topY < ed.targetScrollY) ed.targetScrollY = topY;
    if (botY > ed.targetScrollY + vh - botMargin) ed.targetScrollY = botY - vh + botMargin;
    double maxY = editorMaxScrollY(vh);
    ed.targetScrollY = std::max(0.0, std::min(maxY, ed.targetScrollY));
    if (!gSet.wordWrap)
    {
        int codeW = std::max(gCharW * 2, (int)(er.right - (er.left + gw) - dpx(18)));
        double cx = (double)ed.cur.col * gCharW;
        if (cx < ed.scrollX) ed.scrollX = std::max(0.0, cx - gCharW * 2.0);
        else if (cx > ed.scrollX + codeW) ed.scrollX = cx - codeW + gCharW * 2.0;
    }
}

