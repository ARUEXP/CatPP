// ---------------------------------------------------------------------------
// Built-in Flowchart Canvas Renderers (.flc1 process, .flc2 mind-map, .flc3 decision)
// ---------------------------------------------------------------------------
static std::wstring trimW(std::wstring s)
{
    while (!s.empty() && iswspace(s.front())) s.erase(s.begin());
    while (!s.empty() && iswspace(s.back())) s.pop_back();
    return s;
}
static int parseFlcNodeShape(std::wstring &lbl, int ft)
{
    lbl = trimW(lbl);
    if (lbl.size() >= 2 && lbl.front() == L'(' && lbl.back() == L')') { lbl = trimW(lbl.substr(1, lbl.size() - 2)); return 1; }
    if (lbl.size() >= 2 && lbl.front() == L'[' && lbl.back() == L']') { lbl = trimW(lbl.substr(1, lbl.size() - 2)); return 2; }
    if (ft == 3 && lbl.size() >= 2 && lbl.front() == L'<' && lbl.back() == L'>') { lbl = trimW(lbl.substr(1, lbl.size() - 2)); return 3; }
    return 0;
}
static void drawArrowTip(Graphics &g, Pen &pen, Brush *fillBr, float x, float y, float dx, float dy, float sz)
{
    float len = hypotf(dx, dy); if (len < 0.01f) return;
    dx /= len; dy /= len;
    float nx = -dy, ny = dx;
    PointF pts[3] = {{x, y}, {x - dx * sz + nx * sz * 0.55f, y - dy * sz + ny * sz * 0.55f}, {x - dx * sz - nx * sz * 0.55f, y - dy * sz - ny * sz * 0.55f}};
    if (fillBr) g.FillPolygon(fillBr, pts, 3);
    g.DrawPolygon(&pen, pts, 3);
}
// ---------------------------------------------------------------------------
// Superfast Cached Markdown & SVG Previewers + Auto-Reload
// ---------------------------------------------------------------------------
enum MdKind : uint8_t { MD_H, MD_P, MD_QUOTE, MD_CODE, MD_LIST, MD_HR, MD_TABLE };
struct MdBlock
{
    MdKind kind = MD_P;
    int level = 0; // heading 1..6, list indent depth
    int taskState = -1; // -1=none, 0=[ ], 1=[x]
    std::wstring marker; // bullet/number prefix, code lang
    std::vector<std::wstring> lines; // text/code lines
    std::vector<std::vector<std::wstring>> rows; // table cells
};
static uint64_t gMdParsedVer = 0;
static std::wstring gMdParsedPath;
static std::vector<MdBlock> gMdBlocks;
static int gMdTotalH = 0;
static int gMdFontPtBuilt = 0, gMdDpiBuilt = 0;
static HFONT gMdHFonts[6]{}, gMdItalicFont = NULL, gMdBoldFont = NULL, gMdBodyFont = NULL, gMdStrikeFont = NULL;

static void ensureMdFonts()
{
    if (gMdFontPtBuilt == gFontPt && gMdDpiBuilt == gDpi && gMdBodyFont) return;
    for (int i = 0; i < 6; i++) { if (gMdHFonts[i]) { DeleteObject(gMdHFonts[i]); gMdHFonts[i] = NULL; } }
    if (gMdItalicFont) { DeleteObject(gMdItalicFont); gMdItalicFont = NULL; }
    if (gMdBoldFont) { DeleteObject(gMdBoldFont); gMdBoldFont = NULL; }
    if (gMdBodyFont) { DeleteObject(gMdBodyFont); gMdBodyFont = NULL; }
    if (gMdStrikeFont) { DeleteObject(gMdStrikeFont); gMdStrikeFont = NULL; }
    auto mk = [&](int pt, int wt, bool it, bool st) {
        return CreateFontW(-MulDiv(pt, gDpi, 72), 0, 0, 0, wt, it ? TRUE : FALSE, FALSE, st ? TRUE : FALSE,
                           DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                           DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
    };
    static const int hScale[6] = {10, 7, 4, 2, 1, 0};
    for (int i = 0; i < 6; i++) gMdHFonts[i] = mk(gFontPt + hScale[i], FW_BOLD, false, false);
    gMdBodyFont   = mk(gFontPt, FW_NORMAL, false, false);
    gMdBoldFont   = mk(gFontPt, FW_BOLD, false, false);
    gMdItalicFont = mk(gFontPt, FW_NORMAL, true, false);
    gMdStrikeFont = mk(gFontPt, FW_NORMAL, false, true);
    gMdFontPtBuilt = gFontPt;
    gMdDpiBuilt = gDpi;
}
static std::vector<std::wstring> splitMdTableRow(const std::wstring &ln)
{
    std::wstring s = trimW(ln);
    if (!s.empty() && s.front() == L'|') s.erase(s.begin());
    if (!s.empty() && s.back() == L'|') s.pop_back();
    std::vector<std::wstring> cells;
    size_t st = 0;
    for (size_t i = 0; i <= s.size(); i++)
    {
        if (i == s.size() || s[i] == L'|')
        {
            cells.push_back(trimW(s.substr(st, i - st)));
            st = i + 1;
        }
    }
    return cells;
}
static bool isMdTableSep(const std::wstring &ln)
{
    if (ln.find(L'|') == std::wstring::npos) return false;
    bool hasDash = false;
    for (wchar_t c : ln)
    {
        if (c == L'-') hasDash = true;
        else if (!wcschr(L"|: \t", c)) return false;
    }
    return hasDash;
}
static void parseMdIfNeeded()
{
    if (gMdParsedVer == gEdVer && gMdParsedPath == ed.path) return;
    gMdParsedVer = gEdVer;
    gMdParsedPath = ed.path;
    gMdBlocks.clear();
    const size_t n = ed.lines.size();
    size_t i = 0;
    while (i < n)
    {
        const std::wstring &ln = ed.lines[i];
        std::wstring tr = trimW(ln);
        if (tr.empty()) { i++; continue; }
        // Fenced code block
        if (tr.size() >= 3 && tr.compare(0, 3, L"```") == 0)
        {
            MdBlock b; b.kind = MD_CODE;
            b.marker = toLowerW(trimW(tr.substr(3)));
            i++;
            while (i < n)
            {
                std::wstring ct = trimW(ed.lines[i]);
                if (ct.size() >= 3 && ct.compare(0, 3, L"```") == 0) { i++; break; }
                b.lines.push_back(ed.lines[i]);
                i++;
            }
            gMdBlocks.push_back(std::move(b));
            continue;
        }
        // Horizontal rule
        if (tr.size() >= 3 && (tr.find_first_not_of(L"- ") == std::wstring::npos ||
                               tr.find_first_not_of(L"* ") == std::wstring::npos ||
                               tr.find_first_not_of(L"_ ") == std::wstring::npos))
        {
            int cnt = 0; for (wchar_t c : tr) if (c == tr[0]) cnt++;
            if (cnt >= 3) { MdBlock b; b.kind = MD_HR; gMdBlocks.push_back(std::move(b)); i++; continue; }
        }
        // Heading
        if (tr[0] == L'#')
        {
            int lv = 0; while (lv < 6 && lv < (int)tr.size() && tr[lv] == L'#') lv++;
            if (lv > 0 && (lv == (int)tr.size() || tr[lv] == L' '))
            {
                MdBlock b; b.kind = MD_H; b.level = lv;
                std::wstring ht = trimW(tr.substr(lv));
                b.lines.push_back(std::move(ht));
                gMdBlocks.push_back(std::move(b));
                i++; continue;
            }
        }
        // GFM Table
        if (tr.find(L'|') != std::wstring::npos && i + 1 < n && isMdTableSep(ed.lines[i + 1]))
        {
            MdBlock b; b.kind = MD_TABLE;
            b.rows.push_back(splitMdTableRow(ln));
            i += 2;
            while (i < n && !trimW(ed.lines[i]).empty() && ed.lines[i].find(L'|') != std::wstring::npos)
            {
                b.rows.push_back(splitMdTableRow(ed.lines[i]));
                i++;
            }
            gMdBlocks.push_back(std::move(b));
            continue;
        }
        // Blockquote
        if (tr[0] == L'>')
        {
            MdBlock b; b.kind = MD_QUOTE;
            while (i < n)
            {
                std::wstring qt = trimW(ed.lines[i]);
                if (qt.empty() || qt[0] != L'>') break;
                qt.erase(qt.begin());
                if (!qt.empty() && qt[0] == L' ') qt.erase(qt.begin());
                b.lines.push_back(std::move(qt));
                i++;
            }
            gMdBlocks.push_back(std::move(b));
            continue;
        }
        // Bullet / task list item
        int lead = 0; while (lead < (int)ln.size() && (ln[lead] == L' ' || ln[lead] == L'\t')) lead += (ln[lead] == L'\t' ? 2 : 1);
        if ((tr[0] == L'-' || tr[0] == L'*' || tr[0] == L'+') && tr.size() >= 2 && tr[1] == L' ')
        {
            MdBlock b; b.kind = MD_LIST; b.level = std::min(6, lead / 2);
            std::wstring body = tr.substr(2);
            if (body.size() >= 3 && (body.compare(0, 3, L"[ ]") == 0 || body.compare(0, 3, L"[x]") == 0 || body.compare(0, 3, L"[X]") == 0))
            {
                b.taskState = (body[1] == L' ') ? 0 : 1;
                body = trimW(body.substr(3));
            }
            else b.marker = L"\u2022";
            b.lines.push_back(std::move(body));
            gMdBlocks.push_back(std::move(b));
            i++; continue;
        }
        // Ordered list item
        if (iswdigit(tr[0]))
        {
            size_t k = 0; while (k < tr.size() && iswdigit(tr[k])) k++;
            if (k + 1 < tr.size() && tr[k] == L'.' && tr[k + 1] == L' ')
            {
                MdBlock b; b.kind = MD_LIST; b.level = std::min(6, lead / 2);
                b.marker = tr.substr(0, k + 1);
                b.lines.push_back(trimW(tr.substr(k + 2)));
                gMdBlocks.push_back(std::move(b));
                i++; continue;
            }
        }
        // Paragraph (coalesce contiguous plain lines)
        MdBlock b; b.kind = MD_P;
        std::wstring para = tr;
        i++;
        while (i < n)
        {
            std::wstring nt = trimW(ed.lines[i]);
            if (nt.empty() || nt[0] == L'#' || nt[0] == L'>' ||
                (nt.size() >= 3 && nt.compare(0, 3, L"```") == 0) ||
                ((nt[0] == L'-' || nt[0] == L'*' || nt[0] == L'+') && nt.size() >= 2 && nt[1] == L' ') ||
                (nt.find(L'|') != std::wstring::npos && i + 1 < n && isMdTableSep(ed.lines[i + 1])))
                break;
            para += L" " + nt;
            i++;
        }
        b.lines.push_back(std::move(para));
        gMdBlocks.push_back(std::move(b));
    }
}
struct MdRun { std::wstring text; uint8_t style = 0; }; // bit 0=bold, 1=italic, 2=code, 3=link, 4=strike
static std::vector<MdRun> parseMdInline(const std::wstring &s)
{
    std::vector<MdRun> out;
    std::wstring cur;
    auto flush = [&]() { if (!cur.empty()) { out.push_back({std::move(cur), 0}); cur.clear(); } };
    size_t i = 0, n = s.size();
    while (i < n)
    {
        wchar_t c = s[i];
        if (c == L'`')
        {
            size_t e = s.find(L'`', i + 1);
            if (e != std::wstring::npos) { flush(); out.push_back({s.substr(i + 1, e - i - 1), 4}); i = e + 1; continue; }
        }
        if (c == L'*' && i + 1 < n && s[i + 1] == L'*')
        {
            size_t e = s.find(L"**", i + 2);
            if (e != std::wstring::npos) { flush(); out.push_back({s.substr(i + 2, e - i - 2), 1}); i = e + 2; continue; }
        }
        if (c == L'~' && i + 1 < n && s[i + 1] == L'~')
        {
            size_t e = s.find(L"~~", i + 2);
            if (e != std::wstring::npos) { flush(); out.push_back({s.substr(i + 2, e - i - 2), 16}); i = e + 2; continue; }
        }
        if (c == L'*' && i + 1 < n && !iswspace(s[i + 1]))
        {
            size_t e = s.find(L'*', i + 1);
            if (e != std::wstring::npos) { flush(); out.push_back({s.substr(i + 1, e - i - 1), 2}); i = e + 1; continue; }
        }
        if (c == L'!' && i + 1 < n && s[i + 1] == L'[')
        {
            size_t rb = s.find(L']', i + 2);
            if (rb != std::wstring::npos && rb + 1 < n && s[rb + 1] == L'(')
            {
                size_t rp = s.find(L')', rb + 2);
                if (rp != std::wstring::npos)
                {
                    flush();
                    std::wstring alt = s.substr(i + 2, rb - i - 2);
                    out.push_back({alt.empty() ? L"[image]" : (L"[img: " + alt + L"]"), 8});
                    i = rp + 1; continue;
                }
            }
        }
        if (c == L'[')
        {
            size_t rb = s.find(L']', i + 1);
            if (rb != std::wstring::npos && rb + 1 < n && s[rb + 1] == L'(')
            {
                size_t rp = s.find(L')', rb + 2);
                if (rp != std::wstring::npos)
                {
                    flush();
                    out.push_back({s.substr(i + 1, rb - i - 1), 8});
                    i = rp + 1; continue;
                }
            }
        }
        cur.push_back(c);
        i++;
    }
    flush();
    return out;
}
static int drawMdRuns(HDC dc, const std::wstring &src, int x0, int y, int maxW, const ThemeColors &t, bool draw, HFONT baseFont = NULL)
{
    auto runs = parseMdInline(src);
    int x = x0, curY = y, lineH = std::max(dpx(20), gLineH);
    bool customBase = (baseFont != NULL);
    HFONT defF = customBase ? baseFont : gMdBodyFont;
    TEXTMETRICW tm{}; SelectObject(dc, defF); GetTextMetricsW(dc, &tm);
    lineH = std::max(lineH, (int)(tm.tmHeight * 1.45f));
    COLORREF codeBg = isLightEditor() ? RGB(230, 232, 238) : RGB(44, 45, 50);
    for (const auto &rn : runs)
    {
        HFONT f = defF;
        COLORREF col = t.text;
        if (rn.style & 1) f = customBase ? defF : gMdBoldFont;
        else if (rn.style & 2) f = customBase ? defF : gMdItalicFont;
        else if (rn.style & 4) { f = gFontCode; col = t.string; }
        else if (rn.style & 8) col = t.keyword;
        else if (rn.style & 16) { f = gMdStrikeFont; col = t.muted; }
        SelectObject(dc, f);
        size_t pos = 0, len = rn.text.size();
        while (pos < len)
        {
            size_t sp = rn.text.find(L' ', pos);
            size_t end = (sp == std::wstring::npos) ? len : sp + 1;
            std::wstring_view tok(rn.text.data() + pos, end - pos);
            SIZE sz{}; GetTextExtentPoint32W(dc, tok.data(), (int)tok.size(), &sz);
            if (x > x0 && x + sz.cx > x0 + maxW) { x = x0; curY += lineH; }
            if (draw)
            {
                int ty = curY + (lineH - tm.tmHeight) / 2;
                if (rn.style & 4)
                {
                    RECT pr{x - dpx(2), ty - 1, x + sz.cx + dpx(2), ty + tm.tmHeight + 1};
                    roundFill(dc, pr, dpx(3), codeBg);
                }
                SetTextColor(dc, col);
                TextOutW(dc, x, ty, tok.data(), (int)tok.size());
                if (rn.style & 8)
                {
                    SetDCPenColor(dc, t.keyword);
                    HGDIOBJ op = SelectObject(dc, GetStockObject(DC_PEN));
                    MoveToEx(dc, x, ty + tm.tmHeight - 1, NULL);
                    LineTo(dc, x + sz.cx, ty + tm.tmHeight - 1);
                    SelectObject(dc, op);
                }
            }
            x += sz.cx;
            pos = end;
        }
    }
    return (curY - y) + lineH;
}
static Lang langFromFence(const std::wstring &tag)
{
    if (tag == L"cpp" || tag == L"c++" || tag == L"cc" || tag == L"cxx" || tag == L"c" || tag == L"h" || tag == L"hpp") return LANG_CPP;
    if (tag == L"objc" || tag == L"objective-c" || tag == L"m") return LANG_OBJC;
    if (tag == L"glsl" || tag == L"vert" || tag == L"frag") return LANG_GLSL;
    if (tag == L"hlsl") return LANG_HLSL;
    if (tag == L"js" || tag == L"javascript" || tag == L"ts" || tag == L"json") return (tag == L"json") ? LANG_JSON : LANG_JS;
    if (tag == L"py" || tag == L"python") return LANG_PY;
    if (tag == L"cmake") return LANG_CMAKE;
    if (tag == L"html" || tag == L"xml" || tag == L"svg") return LANG_HTML;
    if (tag == L"css") return LANG_CSS;
    if (tag == L"bat" || tag == L"cmd") return LANG_BAT;
    if (tag == L"ps1" || tag == L"powershell") return LANG_PS1;
    if (tag == L"rc") return LANG_RC;
    return LANG_PLAIN;
}
static void drawMdPreview(HDC dc, const RECT &er, const ThemeColors &t)
{
    ensureMdFonts();
    parseMdIfNeeded();
    int top = er.top - edPad(), bot = er.bottom;
    int viewH = std::max(1, bot - top);
    int contentW = std::min(dpx(820), std::max(dpx(180), (int)(er.right - er.left - dpx(64))));
    int x0 = er.left + ((er.right - er.left) - contentW) / 2;
    SetTextAlign(dc, TA_LEFT | TA_TOP);
    SetBkMode(dc, TRANSPARENT);
    HRGN clipR = CreateRectRgn(er.left, top, er.right, bot);
    SelectClipRgn(dc, clipR);
    COLORREF cardBg = isLightEditor() ? RGB(238, 240, 244) : RGB(22, 22, 26);
    COLORREF hdrBg  = isLightEditor() ? RGB(228, 232, 238) : RGB(36, 36, 42);
    auto renderPass = [&](bool draw) -> int {
        int y = top + dpx(24) - (draw ? (int)lround(gMdScrollAnim) : 0);
        int baseTop = y;
        for (const auto &b : gMdBlocks)
        {
            if (b.kind == MD_H)
            {
                int li = std::clamp(b.level - 1, 0, 5);
                if (li <= 1) y += dpx(8);
                int hh = drawMdRuns(dc, b.lines[0], x0, y, contentW, t, draw, gMdHFonts[li]);
                y += hh;
                if (draw && li <= 1)
                {
                    SetDCPenColor(dc, t.border);
                    HGDIOBJ op = SelectObject(dc, GetStockObject(DC_PEN));
                    MoveToEx(dc, x0, y + dpx(2), NULL); LineTo(dc, x0 + contentW, y + dpx(2));
                    SelectObject(dc, op);
                    y += dpx(8);
                }
                else if (li <= 1) y += dpx(8);
                y += dpx(6);
            }
            else if (b.kind == MD_HR)
            {
                y += dpx(10);
                if (draw)
                {
                    SetDCPenColor(dc, t.border);
                    HGDIOBJ op = SelectObject(dc, GetStockObject(DC_PEN));
                    MoveToEx(dc, x0, y, NULL); LineTo(dc, x0 + contentW, y);
                    SelectObject(dc, op);
                }
                y += dpx(14);
            }
            else if (b.kind == MD_QUOTE)
            {
                int qy0 = y, qh = 0;
                for (const auto &ql : b.lines) qh += drawMdRuns(dc, ql, x0 + dpx(18), y + qh, contentW - dpx(24), t, false);
                if (draw && qy0 + qh >= top - dpx(40) && qy0 <= bot + dpx(40))
                {
                    fillRectFast(dc, {x0, qy0, x0 + contentW, qy0 + qh + dpx(8)}, cardBg);
                    fillRectFast(dc, {x0, qy0, x0 + dpx(3), qy0 + qh + dpx(8)}, t.accent);
                    int yy = qy0 + dpx(4);
                    for (const auto &ql : b.lines) yy += drawMdRuns(dc, ql, x0 + dpx(18), yy, contentW - dpx(24), t, true);
                }
                y += qh + dpx(16);
            }
            else if (b.kind == MD_CODE)
            {
                int ch = (int)std::max<size_t>(1, b.lines.size()) * gLineH + dpx(20);
                if (!b.marker.empty()) ch += dpx(16);
                if (draw && y + ch >= top - dpx(40) && y <= bot + dpx(40))
                {
                    RECT cr{x0, y, x0 + contentW, y + ch};
                    roundFill(dc, cr, dpx(6), cardBg, t.border);
                    int cy = y + dpx(10);
                    if (!b.marker.empty())
                    {
                        SelectObject(dc, gFontTiny); SetTextColor(dc, t.muted);
                        TextOutW(dc, x0 + dpx(12), y + dpx(6), b.marker.c_str(), (int)b.marker.size());
                        cy += dpx(16);
                    }
                    SelectObject(dc, gFontCode);
                    Lang fl = langFromFence(b.marker);
                    bool inBlk = false;
                    int fenceBrace = (fl == LANG_JSON) ? 0 : -1;
                    for (const auto &cl : b.lines)
                    {
                        if (cy + gLineH >= top && cy <= bot)
                        {
                            if (fl == LANG_PLAIN) { SetTextColor(dc, t.text); TextOutW(dc, x0 + dpx(14), cy + gTextPadY, cl.c_str(), (int)cl.size()); }
                            else if (usesCBlockComments(fl))
                            {
                                LineLexState inner{};
                                if (fenceBrace >= 0) inner.braceDepth = (uint16_t)std::clamp(fenceBrace, 0, 65535);
                                drawHighlightedLine(dc, cl, x0 + dpx(14), cy + gTextPadY, t, inBlk, x0 + dpx(10), x0 + contentW - dpx(10), fl, &inner);
                            }
                            else drawScriptLine(dc, cl, x0 + dpx(14), cy + gTextPadY, t, x0 + dpx(10), x0 + contentW - dpx(10), fl, fenceBrace);
                        }
                        if (fl == LANG_JSON)
                        {
                            bool inS = false;
                            for (size_t qi = 0; qi < cl.size(); qi++)
                            {
                                if (inS) { if (cl[qi] == L'\\' && qi + 1 < cl.size()) qi++; else if (cl[qi] == L'"') inS = false; }
                                else if (cl[qi] == L'"') inS = true;
                                else if (cl[qi] == L'{') fenceBrace++;
                                else if (cl[qi] == L'}' && fenceBrace > 0) fenceBrace--;
                            }
                        }
                        cy += gLineH;
                    }
                }
                y += ch + dpx(10);
            }
            else if (b.kind == MD_LIST)
            {
                int indent = dpx(16) + b.level * dpx(18);
                int lx = x0 + indent;
                int lh = drawMdRuns(dc, b.lines[0], lx + dpx(18), y, std::max(dpx(60), contentW - indent - dpx(18)), t, draw);
                if (draw && y + lh >= top - dpx(20) && y <= bot + dpx(20))
                {
                    if (b.taskState >= 0)
                    {
                        int bs = dpx(12), bx = lx, by = y + dpx(5);
                        roundFill(dc, {bx, by, bx + bs, by + bs}, dpx(2), b.taskState ? t.accent : t.bgEditor, t.border);
                        if (b.taskState)
                        {
                            SetDCPenColor(dc, t.bgEditor);
                            HGDIOBJ op = SelectObject(dc, GetStockObject(DC_PEN));
                            MoveToEx(dc, bx + dpx(2), by + dpx(6), NULL);
                            LineTo(dc, bx + dpx(5), by + dpx(9));
                            LineTo(dc, bx + dpx(10), by + dpx(3));
                            SelectObject(dc, op);
                        }
                    }
                    else
                    {
                        SelectObject(dc, gMdBoldFont); SetTextColor(dc, t.muted);
                        TextOutW(dc, lx, y + dpx(2), b.marker.c_str(), (int)b.marker.size());
                    }
                }
                y += lh + dpx(4);
            }
            else if (b.kind == MD_TABLE && !b.rows.empty())
            {
                size_t cols = 0; for (const auto &rw : b.rows) cols = std::max(cols, rw.size());
                if (cols == 0) continue;
                int colW = std::max(dpx(60), contentW / (int)cols);
                int rowH = dpx(28);
                int ty0 = y;
                if (draw)
                {
                    for (size_t ri = 0; ri < b.rows.size(); ri++)
                    {
                        int ry = ty0 + (int)ri * rowH;
                        if (ry + rowH >= top && ry <= bot)
                        {
                            RECT rr{x0, ry, x0 + (int)cols * colW, ry + rowH};
                            fillRectFast(dc, rr, ri == 0 ? hdrBg : ((ri & 1) ? cardBg : t.bgEditor));
                            SetDCPenColor(dc, t.border);
                            HGDIOBJ op = SelectObject(dc, GetStockObject(DC_PEN));
                            MoveToEx(dc, rr.left, rr.bottom - 1, NULL); LineTo(dc, rr.right, rr.bottom - 1);
                            SelectObject(dc, op);
                            for (size_t ci = 0; ci < b.rows[ri].size(); ci++)
                            {
                                SelectObject(dc, ri == 0 ? gMdBoldFont : gMdBodyFont);
                                SetTextColor(dc, t.text);
                                RECT cr{x0 + (int)ci * colW + dpx(8), ry, x0 + (int)(ci + 1) * colW - dpx(6), ry + rowH};
                                DrawTextW(dc, b.rows[ri][ci].c_str(), -1, &cr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
                            }
                        }
                    }
                }
                y += (int)b.rows.size() * rowH + dpx(12);
            }
            else
            {
                y += drawMdRuns(dc, b.lines[0], x0, y, contentW, t, draw) + dpx(8);
            }
        }
        return (y - baseTop) + dpx(36);
    };
    static uint64_t sMdTotVer = 0; static int sMdTotW = -1, sMdTotPt = -1, sMdTotDpi = -1; static std::wstring sMdTotPath;
    if (sMdTotVer != gEdVer || sMdTotW != contentW || sMdTotPt != gFontPt || sMdTotDpi != gDpi || sMdTotPath != gMdParsedPath)
    {
        gMdTotalH = renderPass(false);
        sMdTotVer = gEdVer; sMdTotW = contentW; sMdTotPt = gFontPt; sMdTotDpi = gDpi; sMdTotPath = gMdParsedPath;
    }
    int maxScroll = std::max(0, gMdTotalH - viewH);
    gMdScroll = std::clamp(gMdScroll, 0, maxScroll);
    gMdScrollAnim = std::clamp(gMdScrollAnim, 0.0, (double)maxScroll);
    renderPass(true);
    SelectClipRgn(dc, NULL);
    DeleteObject(clipR);
    // Scrollbar
    if (gMdTotalH > viewH)
    {
        int sbW = dpx(6), sbX = er.right - sbW - dpx(4);
        gMdSbTrack = {sbX - dpx(3), top, er.right, bot};
        int thH = std::min(viewH, std::max(dpx(28), viewH * viewH / gMdTotalH));
        int thY = top + (int)((viewH - thH) * std::clamp(gMdScrollAnim / std::max(1, maxScroll), 0.0, 1.0));
        gMdSbThumb = {sbX, thY, sbX + sbW, thY + thH};
        if (gMdSbAlpha > 0.01f)
        {
            Graphics sg(dc); sg.SetSmoothingMode(SmoothingModeAntiAlias);
            GraphicsPath gp; addRoundRectPath(gp, (float)sbX, (float)thY, (float)sbW, (float)thH, (float)(sbW / 2.0f));
            SolidBrush sb(sbThumbColor(gSbHover == 3 || gMdSbDrag, isLightEditor(), gMdSbAlpha));
            sg.FillPath(&sb, &gp);
        }
    }
}

// Fast pure-C++ SVG vector previewer (GDI+ cached bitmap, supports shapes, paths, arcs, gradients, transforms, text)
static uint64_t gSvgCacheVer = 0;
static std::wstring gSvgCachePath;
static int gSvgCacheTheme = -1, gSvgCacheW = 0, gSvgCacheH = 0;
static float gSvgDocW = 256.0f, gSvgDocH = 256.0f;
static std::unique_ptr<Bitmap> gSvgCacheBmp;

static void renderSvgToCache(const ThemeColors &t, int targetMaxPx)
{
    std::wstring src;
    size_t totalLen = 0;
    for (const auto &l : ed.lines) totalLen += l.size() + 1;
    src.reserve(totalLen);
    for (const auto &l : ed.lines) { src += l; src.push_back(L'\n'); }

    auto parseF = [](const std::wstring &s, size_t &p, float &out) -> bool {
        while (p < s.size() && (iswspace(s[p]) || s[p] == L',')) p++;
        if (p >= s.size()) return false;
        wchar_t *end = nullptr;
        out = wcstof(s.c_str() + p, &end);
        if (end == s.c_str() + p || !std::isfinite(out)) return false;
        p = (size_t)(end - s.c_str());
        if (p < s.size() && s[p] == L'%') p++;
        else if (p + 1 < s.size() && s[p] == L'p' && s[p + 1] == L'x') p += 2;
        return true;
    };
    auto attrF = [&](const std::vector<std::pair<std::wstring, std::wstring>> &at, const wchar_t *k, float def) -> float {
        for (const auto &kv : at) if (kv.first == k) { size_t p = 0; float v = def; if (parseF(kv.second, p, v)) return v; }
        return def;
    };
    auto attrS = [&](const std::vector<std::pair<std::wstring, std::wstring>> &at, const wchar_t *k) -> std::wstring {
        for (const auto &kv : at) if (kv.first == k) return kv.second;
        return L"";
    };
    auto parseColor = [&](std::wstring v, float alphaMul, bool &isNone, std::wstring &gradId) -> Color {
        isNone = false; gradId.clear();
        v = toLowerW(trimW(v));
        if (v.empty() || v == L"none" || v == L"transparent") { isNone = true; return Color(0, 0, 0, 0); }
        if (v.compare(0, 5, L"url(#") == 0)
        {
            size_t e = v.find(L')', 5);
            if (e != std::wstring::npos) { gradId = v.substr(5, e - 5); return Color(255, 0, 0, 0); }
        }
        BYTE a = (BYTE)std::clamp((int)lroundf(alphaMul * 255.0f), 0, 255);
        if (v == L"currentcolor") return Color(a, GetRValue(t.text), GetGValue(t.text), GetBValue(t.text));
        if (v[0] == L'#')
        {
            auto hv = [](wchar_t ch) -> int {
                if (ch >= L'0' && ch <= L'9') return ch - L'0';
                if (ch >= L'a' && ch <= L'f') return 10 + ch - L'a';
                return 0;
            };
            if (v.size() == 4 || v.size() == 5)
            {
                int r = hv(v[1]) * 17, g = hv(v[2]) * 17, b = hv(v[3]) * 17;
                int ca = (v.size() == 5) ? hv(v[4]) * 17 : 255;
                return Color((BYTE)(ca * alphaMul), (BYTE)r, (BYTE)g, (BYTE)b);
            }
            if (v.size() >= 7)
            {
                int r = hv(v[1]) * 16 + hv(v[2]), g = hv(v[3]) * 16 + hv(v[4]), b = hv(v[5]) * 16 + hv(v[6]);
                int ca = (v.size() >= 9) ? hv(v[7]) * 16 + hv(v[8]) : 255;
                return Color((BYTE)(ca * alphaMul), (BYTE)r, (BYTE)g, (BYTE)b);
            }
        }
        if (v.compare(0, 4, L"rgb(") == 0 || v.compare(0, 5, L"rgba(") == 0)
        {
            size_t p = v.find(L'(') + 1;
            float r = 0, g = 0, b = 0, al = 1;
            parseF(v, p, r); parseF(v, p, g); parseF(v, p, b);
            if (!parseF(v, p, al)) al = 1.0f;
            return Color((BYTE)std::clamp((int)lroundf(al * alphaMul * 255.0f), 0, 255),
                         (BYTE)std::clamp((int)r, 0, 255), (BYTE)std::clamp((int)g, 0, 255), (BYTE)std::clamp((int)b, 0, 255));
        }
        struct NamedCol { const wchar_t *n; BYTE r, g, b; };
        static const NamedCol kNames[] = {
            {L"black",0,0,0},{L"white",255,255,255},{L"red",255,0,0},{L"green",0,128,0},{L"blue",0,0,255},
            {L"yellow",255,255,0},{L"cyan",0,255,255},{L"magenta",255,0,255},{L"orange",255,165,0},
            {L"purple",128,0,128},{L"pink",255,192,203},{L"gray",128,128,128},{L"grey",128,128,128},
            {L"silver",192,192,192},{L"lime",0,255,0},{L"navy",0,0,128},{L"teal",0,128,128},{L"aqua",0,255,255}
        };
        for (const auto &nc : kNames) if (v == nc.n) return Color(a, nc.r, nc.g, nc.b);
        return Color(a, GetRValue(t.text), GetGValue(t.text), GetBValue(t.text));
    };
    auto readAttrs = [&](const std::wstring &tagBody) {
        std::vector<std::pair<std::wstring, std::wstring>> at;
        size_t p = 0, n = tagBody.size();
        while (p < n)
        {
            while (p < n && iswspace(tagBody[p])) p++;
            size_t ks = p;
            while (p < n && tagBody[p] != L'=' && !iswspace(tagBody[p]) && tagBody[p] != L'/') p++;
            std::wstring key = toLowerW(tagBody.substr(ks, p - ks));
            while (p < n && iswspace(tagBody[p])) p++;
            if (p >= n || tagBody[p] != L'=') { if (p < n) p++; continue; }
            p++;
            while (p < n && iswspace(tagBody[p])) p++;
            if (p >= n) break;
            wchar_t q = tagBody[p];
            std::wstring val;
            if (q == L'"' || q == L'\'')
            {
                p++;
                size_t vs = p;
                while (p < n && tagBody[p] != q) p++;
                val = tagBody.substr(vs, p - vs);
                if (p < n) p++;
            }
            if (key == L"style")
            {
                size_t sp = 0;
                while (sp < val.size())
                {
                    size_t sc = val.find(L';', sp);
                    std::wstring decl = val.substr(sp, sc == std::wstring::npos ? val.size() - sp : sc - sp);
                    size_t co = decl.find(L':');
                    if (co != std::wstring::npos) at.push_back({toLowerW(trimW(decl.substr(0, co))), trimW(decl.substr(co + 1))});
                    if (sc == std::wstring::npos) break;
                    sp = sc + 1;
                }
            }
            else if (!key.empty()) at.push_back({std::move(key), std::move(val)});
        }
        return at;
    };
    struct SvgStop { float off = 0; Color col; };
    struct SvgGrad { bool radial = false; float x1 = 0, y1 = 0, x2 = 1, y2 = 0, cx = 0.5f, cy = 0.5f, r = 0.5f; std::vector<SvgStop> stops; };
    std::unordered_map<std::wstring, SvgGrad> grads;
    struct SvgElem { std::wstring tag, text; std::vector<std::pair<std::wstring, std::wstring>> attrs; bool close = false, selfClose = false; };
    std::vector<SvgElem> elems;
    size_t pos = 0;
    while (pos < src.size() && elems.size() < 4096)
    {
        size_t lt = src.find(L'<', pos);
        if (lt == std::wstring::npos) break;
        if (src.compare(lt, 4, L"<!--") == 0) { size_t ce = src.find(L"-->", lt + 4); pos = (ce == std::wstring::npos) ? src.size() : ce + 3; continue; }
        if (src[lt + 1] == L'?' || src[lt + 1] == L'!') { size_t gt = src.find(L'>', lt + 1); pos = (gt == std::wstring::npos) ? src.size() : gt + 1; continue; }
        size_t gt = src.find(L'>', lt + 1);
        if (gt == std::wstring::npos) break;
        std::wstring raw = trimW(src.substr(lt + 1, gt - lt - 1));
        SvgElem el;
        if (!raw.empty() && raw[0] == L'/') { el.close = true; el.tag = toLowerW(trimW(raw.substr(1))); }
        else
        {
            if (!raw.empty() && raw.back() == L'/') { el.selfClose = true; raw.pop_back(); }
            size_t sp = 0; while (sp < raw.size() && !iswspace(raw[sp])) sp++;
            el.tag = toLowerW(raw.substr(0, sp));
            if (sp < raw.size()) el.attrs = readAttrs(raw.substr(sp));
            if (!el.selfClose && el.tag == L"text")
            {
                size_t nx = src.find(L'<', gt + 1);
                if (nx != std::wstring::npos) el.text = trimW(src.substr(gt + 1, nx - gt - 1));
            }
        }
        elems.push_back(std::move(el));
        pos = gt + 1;
    }
    // Extract viewport + gradients first
    float vx = 0, vy = 0, vw = 256, vh = 256;
    bool gotVb = false;
    std::wstring curGradId;
    for (const auto &el : elems)
    {
        if (el.tag == L"svg" && !el.close)
        {
            std::wstring vb = attrS(el.attrs, L"viewbox");
            if (!vb.empty())
            {
                size_t p = 0;
                float a = 0, b = 0, c = 0, d = 0;
                if (parseF(vb, p, a) && parseF(vb, p, b) && parseF(vb, p, c) && parseF(vb, p, d) && c > 0 && d > 0)
                { vx = a; vy = b; vw = c; vh = d; gotVb = true; }
            }
            if (!gotVb)
            {
                vw = std::max(1.0f, attrF(el.attrs, L"width", 256.0f));
                vh = std::max(1.0f, attrF(el.attrs, L"height", 256.0f));
            }
        }
        else if ((el.tag == L"lineargradient" || el.tag == L"radialgradient") && !el.close)
        {
            std::wstring id = toLowerW(attrS(el.attrs, L"id"));
            if (!id.empty())
            {
                SvgGrad g; g.radial = (el.tag == L"radialgradient");
                auto normPct = [&](const wchar_t *k, float def) -> float {
                    std::wstring s = attrS(el.attrs, k);
                    if (s.empty()) return def;
                    size_t p = 0; float val = def;
                    if (!parseF(s, p, val)) return def;
                    return (s.find(L'%') != std::wstring::npos) ? (val * 0.01f) : val;
                };
                g.x1 = normPct(L"x1", 0.0f); g.y1 = normPct(L"y1", 0.0f);
                g.x2 = normPct(L"x2", 1.0f); g.y2 = normPct(L"y2", 0.0f);
                g.cx = normPct(L"cx", 0.5f); g.cy = normPct(L"cy", 0.5f); g.r = normPct(L"r", 0.5f);
                grads[id] = std::move(g);
                curGradId = id;
            }
        }
        else if (el.tag == L"stop" && !el.close && !curGradId.empty())
        {
            std::wstring os = attrS(el.attrs, L"offset");
            float off = 0.0f; size_t p = 0;
            if (parseF(os, p, off) && os.find(L'%') != std::wstring::npos) off *= 0.01f;
            float sa = std::clamp(attrF(el.attrs, L"stop-opacity", 1.0f), 0.0f, 1.0f);
            bool nn = false; std::wstring gi;
            Color sc = parseColor(attrS(el.attrs, L"stop-color"), sa, nn, gi);
            grads[curGradId].stops.push_back({std::clamp(off, 0.0f, 1.0f), sc});
        }
        else if ((el.tag == L"lineargradient" || el.tag == L"radialgradient") && el.close) curGradId.clear();
    }
    gSvgDocW = vw; gSvgDocH = vh;
    float sc = std::min((float)targetMaxPx / std::max(1.0f, vw), (float)targetMaxPx / std::max(1.0f, vh));
    int bw = std::clamp((int)lroundf(vw * sc), 16, 1600);
    int bh = std::clamp((int)lroundf(vh * sc), 16, 1600);
    auto bmp = std::make_unique<Bitmap>(bw, bh, PixelFormat32bppPARGB);
    if (!bmp || bmp->GetLastStatus() != Ok) return;
    Graphics g(bmp.get());
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintAntiAlias);
    g.Clear(Color(0, 0, 0, 0));
    g.ScaleTransform((float)bw / vw, (float)bh / vh);
    g.TranslateTransform(-vx, -vy);

    struct SvgState { std::wstring fill = L"#000000", stroke = L"none"; float sw = 1.0f, op = 1.0f, fop = 1.0f, sop = 1.0f; bool roundCap = false, roundJoin = false; GraphicsState gs = 0; };
    std::vector<SvgState> stStack;
    SvgState cur;
    auto applyTransform = [&](const std::wstring &tr) {
        size_t p = 0;
        while (p < tr.size())
        {
            while (p < tr.size() && (iswspace(tr[p]) || tr[p] == L',')) p++;
            size_t ns = p; while (p < tr.size() && iswalpha(tr[p])) p++;
            std::wstring fn = toLowerW(tr.substr(ns, p - ns));
            size_t lp = tr.find(L'(', p); if (lp == std::wstring::npos) break;
            size_t rp = tr.find(L')', lp + 1); if (rp == std::wstring::npos) break;
            std::wstring args = tr.substr(lp + 1, rp - lp - 1);
            size_t ap = 0; float a[6]{}; int ac = 0;
            while (ac < 6 && parseF(args, ap, a[ac])) ac++;
            if (fn == L"translate" && ac >= 1) g.TranslateTransform(a[0], ac >= 2 ? a[1] : 0.0f);
            else if (fn == L"scale" && ac >= 1) g.ScaleTransform(a[0], ac >= 2 ? a[1] : a[0]);
            else if (fn == L"rotate" && ac >= 1)
            {
                if (ac >= 3) { g.TranslateTransform(a[1], a[2]); g.RotateTransform(a[0]); g.TranslateTransform(-a[1], -a[2]); }
                else g.RotateTransform(a[0]);
            }
            else if (fn == L"matrix" && ac >= 6) { Matrix m(a[0], a[1], a[2], a[3], a[4], a[5]); g.MultiplyTransform(&m); }
            p = rp + 1;
        }
    };
    auto makeBrush = [&](const std::wstring &val, float aMul, const RectF &bounds) -> std::unique_ptr<Brush> {
        bool nn = false; std::wstring gi;
        Color col = parseColor(val, aMul, nn, gi);
        if (nn) return nullptr;
        if (!gi.empty() && grads.count(gi) && !grads[gi].stops.empty())
        {
            const auto &gr = grads[gi];
            const auto &c0 = gr.stops.front().col;
            const auto &c1 = gr.stops.back().col;
            if (!gr.radial)
            {
                PointF p0(bounds.X + gr.x1 * bounds.Width, bounds.Y + gr.y1 * bounds.Height);
                PointF p1(bounds.X + gr.x2 * bounds.Width, bounds.Y + gr.y2 * bounds.Height);
                if (fabsf(p0.X - p1.X) < 0.01f && fabsf(p0.Y - p1.Y) < 0.01f) p1.X += 1.0f;
                return std::make_unique<LinearGradientBrush>(p0, p1, c0, c1);
            }
            else
            {
                GraphicsPath gp;
                float rx = std::max(1.0f, gr.r * bounds.Width);
                float ry = std::max(1.0f, gr.r * bounds.Height);
                gp.AddEllipse(bounds.X + gr.cx * bounds.Width - rx, bounds.Y + gr.cy * bounds.Height - ry, rx * 2, ry * 2);
                auto pb = std::make_unique<PathGradientBrush>(&gp);
                pb->SetCenterColor(c0);
                int cnt = 1; Color surCol[1] = {c1}; pb->SetSurroundColors(surCol, &cnt);
                return pb;
            }
        }
        return std::make_unique<SolidBrush>(col);
    };
    auto addArcSeg = [&](GraphicsPath &gp, float x1, float y1, float rx, float ry, float phiDeg, int fA, int fS, float x2, float y2) {
        if (fabsf(x1 - x2) < 1e-4f && fabsf(y1 - y2) < 1e-4f) return;
        rx = fabsf(rx); ry = fabsf(ry);
        if (rx < 1e-4f || ry < 1e-4f) { gp.AddLine(x1, y1, x2, y2); return; }
        double phi = phiDeg * 3.14159265358979323846 / 180.0;
        double cp = cos(phi), sp = sin(phi);
        double dx = (x1 - x2) * 0.5, dy = (y1 - y2) * 0.5;
        double x1p = cp * dx + sp * dy, y1p = -sp * dx + cp * dy;
        double rx2 = rx * rx, ry2 = ry * ry, x1p2 = x1p * x1p, y1p2 = y1p * y1p;
        double lam = x1p2 / rx2 + y1p2 / ry2;
        if (lam > 1.0) { double sl = sqrt(lam); rx *= (float)sl; ry *= (float)sl; rx2 = rx * rx; ry2 = ry * ry; }
        double num = std::max(0.0, rx2 * ry2 - rx2 * y1p2 - ry2 * x1p2);
        double den = std::max(1e-9, rx2 * y1p2 + ry2 * x1p2);
        double cf = ((fA == fS) ? -1.0 : 1.0) * sqrt(num / den);
        double cxp = cf * rx * y1p / ry, cyp = -cf * ry * x1p / rx;
        double cx = cp * cxp - sp * cyp + (x1 + x2) * 0.5;
        double cy = sp * cxp + cp * cyp + (y1 + y2) * 0.5;
        auto ang = [](double ux, double uy, double vx_, double vy_) {
            double d = ux * vx_ + uy * vy_;
            double m = sqrt((ux * ux + uy * uy) * (vx_ * vx_ + vy_ * vy_));
            double c = (m > 1e-9) ? std::clamp(d / m, -1.0, 1.0) : 1.0;
            return ((ux * vy_ - uy * vx_) < 0 ? -1.0 : 1.0) * acos(c);
        };
        double t1 = ang(1, 0, (x1p - cxp) / rx, (y1p - cyp) / ry);
        double dt = ang((x1p - cxp) / rx, (y1p - cyp) / ry, (-x1p - cxp) / rx, (-y1p - cyp) / ry);
        if (!fS && dt > 0) dt -= 6.283185307179586;
        else if (fS && dt < 0) dt += 6.283185307179586;
        int segs = std::max(1, std::min(16, (int)ceil(fabs(dt) / 1.57079632679)));
        double seg = dt / segs;
        double k = (4.0 / 3.0) * tan(seg * 0.25);
        for (int s = 0; s < segs; s++)
        {
            double a0 = t1 + seg * s, a1 = a0 + seg;
            double ca0 = cos(a0), sa0 = sin(a0), ca1 = cos(a1), sa1 = sin(a1);
            auto pt = [&](double ex, double ey) { return PointF((float)(cp * ex * rx - sp * ey * ry + cx), (float)(sp * ex * rx + cp * ey * ry + cy)); };
            gp.AddBezier(pt(ca0, sa0), pt(ca0 - k * sa0, sa0 + k * ca0), pt(ca1 + k * sa1, sa1 - k * ca1), pt(ca1, sa1));
        }
    };
    auto buildSvgPath = [&](const std::wstring &d, GraphicsPath &gp) {
        size_t p = 0; wchar_t cmd = 0;
        float cx = 0, cy = 0, sx = 0, sy = 0, lcpx = 0, lcpy = 0;
        wchar_t prevCmd = 0;
        int guard = 0;
        while (p < d.size() && guard++ < 4096)
        {
            while (p < d.size() && (iswspace(d[p]) || d[p] == L',')) p++;
            if (p >= d.size()) break;
            if (iswalpha(d[p])) { cmd = d[p++]; }
            else if (!cmd) break;
            bool rel = iswlower(cmd) != 0;
            wchar_t U = towupper(cmd);
            if (U == L'Z') { gp.CloseFigure(); cx = sx; cy = sy; prevCmd = U; continue; }
            float v[7]{};
            if (U == L'M' && parseF(d, p, v[0]) && parseF(d, p, v[1]))
            {
                gp.StartFigure();
                cx = rel ? cx + v[0] : v[0]; cy = rel ? cy + v[1] : v[1];
                sx = cx; sy = cy; cmd = rel ? L'l' : L'L'; prevCmd = U;
            }
            else if (U == L'L' && parseF(d, p, v[0]) && parseF(d, p, v[1]))
            {
                float nx = rel ? cx + v[0] : v[0], ny = rel ? cy + v[1] : v[1];
                gp.AddLine(cx, cy, nx, ny); cx = nx; cy = ny; prevCmd = U;
            }
            else if (U == L'H' && parseF(d, p, v[0]))
            {
                float nx = rel ? cx + v[0] : v[0];
                gp.AddLine(cx, cy, nx, cy); cx = nx; prevCmd = U;
            }
            else if (U == L'V' && parseF(d, p, v[0]))
            {
                float ny = rel ? cy + v[0] : v[0];
                gp.AddLine(cx, cy, cx, ny); cy = ny; prevCmd = U;
            }
            else if (U == L'C' && parseF(d, p, v[0]) && parseF(d, p, v[1]) && parseF(d, p, v[2]) && parseF(d, p, v[3]) && parseF(d, p, v[4]) && parseF(d, p, v[5]))
            {
                float x1 = rel ? cx + v[0] : v[0], y1 = rel ? cy + v[1] : v[1];
                float x2 = rel ? cx + v[2] : v[2], y2 = rel ? cy + v[3] : v[3];
                float nx = rel ? cx + v[4] : v[4], ny = rel ? cy + v[5] : v[5];
                gp.AddBezier(cx, cy, x1, y1, x2, y2, nx, ny);
                lcpx = x2; lcpy = y2; cx = nx; cy = ny; prevCmd = U;
            }
            else if (U == L'S' && parseF(d, p, v[0]) && parseF(d, p, v[1]) && parseF(d, p, v[2]) && parseF(d, p, v[3]))
            {
                float x1 = (prevCmd == L'C' || prevCmd == L'S') ? (2 * cx - lcpx) : cx;
                float y1 = (prevCmd == L'C' || prevCmd == L'S') ? (2 * cy - lcpy) : cy;
                float x2 = rel ? cx + v[0] : v[0], y2 = rel ? cy + v[1] : v[1];
                float nx = rel ? cx + v[2] : v[2], ny = rel ? cy + v[3] : v[3];
                gp.AddBezier(cx, cy, x1, y1, x2, y2, nx, ny);
                lcpx = x2; lcpy = y2; cx = nx; cy = ny; prevCmd = U;
            }
            else if (U == L'Q' && parseF(d, p, v[0]) && parseF(d, p, v[1]) && parseF(d, p, v[2]) && parseF(d, p, v[3]))
            {
                float qx = rel ? cx + v[0] : v[0], qy = rel ? cy + v[1] : v[1];
                float nx = rel ? cx + v[2] : v[2], ny = rel ? cy + v[3] : v[3];
                gp.AddBezier(cx, cy, cx + 2.0f / 3.0f * (qx - cx), cy + 2.0f / 3.0f * (qy - cy),
                             nx + 2.0f / 3.0f * (qx - nx), ny + 2.0f / 3.0f * (qy - ny), nx, ny);
                lcpx = qx; lcpy = qy; cx = nx; cy = ny; prevCmd = U;
            }
            else if (U == L'T' && parseF(d, p, v[0]) && parseF(d, p, v[1]))
            {
                float qx = (prevCmd == L'Q' || prevCmd == L'T') ? (2 * cx - lcpx) : cx;
                float qy = (prevCmd == L'Q' || prevCmd == L'T') ? (2 * cy - lcpy) : cy;
                float nx = rel ? cx + v[0] : v[0], ny = rel ? cy + v[1] : v[1];
                gp.AddBezier(cx, cy, cx + 2.0f / 3.0f * (qx - cx), cy + 2.0f / 3.0f * (qy - cy),
                             nx + 2.0f / 3.0f * (qx - nx), ny + 2.0f / 3.0f * (qy - ny), nx, ny);
                lcpx = qx; lcpy = qy; cx = nx; cy = ny; prevCmd = U;
            }
            else if (U == L'A' && parseF(d, p, v[0]) && parseF(d, p, v[1]) && parseF(d, p, v[2]) && parseF(d, p, v[3]) && parseF(d, p, v[4]) && parseF(d, p, v[5]) && parseF(d, p, v[6]))
            {
                float nx = rel ? cx + v[5] : v[5], ny = rel ? cy + v[6] : v[6];
                addArcSeg(gp, cx, cy, v[0], v[1], v[2], v[3] != 0.0f ? 1 : 0, v[4] != 0.0f ? 1 : 0, nx, ny);
                cx = nx; cy = ny; prevCmd = U;
            }
            else break;
        }
    };
    auto paintPath = [&](GraphicsPath &gp, const SvgState &st) {
        RectF bounds; gp.GetBounds(&bounds);
        if (auto fb = makeBrush(st.fill, st.op * st.fop, bounds)) g.FillPath(fb.get(), &gp);
        bool sn = false; std::wstring gi;
        Color scol = parseColor(st.stroke, st.op * st.sop, sn, gi);
        if (!sn && st.sw > 0.0f)
        {
            Pen sp(scol, st.sw);
            if (st.roundCap) { sp.SetStartCap(LineCapRound); sp.SetEndCap(LineCapRound); }
            if (st.roundJoin) sp.SetLineJoin(LineJoinRound);
            g.DrawPath(&sp, &gp);
        }
    };
    int skipDefs = 0;
    for (const auto &el : elems)
    {
        if (el.tag == L"defs" || el.tag == L"clippath" || el.tag == L"mask" || el.tag == L"lineargradient" || el.tag == L"radialgradient")
        {
            if (el.close && skipDefs > 0) skipDefs--;
            else if (!el.close && !el.selfClose) skipDefs++;
            continue;
        }
        if (skipDefs > 0) continue;
        if (el.close)
        {
            if (!stStack.empty() && (el.tag == L"g" || el.tag == L"svg"))
            {
                g.Restore(cur.gs);
                cur = std::move(stStack.back()); stStack.pop_back();
            }
            continue;
        }
        SvgState st = cur;
        bool isContainer = (el.tag == L"g" || el.tag == L"svg");
        if (isContainer) st.gs = g.Save();
        std::wstring fv = attrS(el.attrs, L"fill"); if (!fv.empty()) st.fill = fv;
        std::wstring sv = attrS(el.attrs, L"stroke"); if (!sv.empty()) st.stroke = sv;
        st.sw = attrF(el.attrs, L"stroke-width", st.sw);
        st.op *= std::clamp(attrF(el.attrs, L"opacity", 1.0f), 0.0f, 1.0f);
        st.fop *= std::clamp(attrF(el.attrs, L"fill-opacity", 1.0f), 0.0f, 1.0f);
        st.sop *= std::clamp(attrF(el.attrs, L"stroke-opacity", 1.0f), 0.0f, 1.0f);
        if (toLowerW(attrS(el.attrs, L"stroke-linecap")) == L"round") st.roundCap = true;
        if (toLowerW(attrS(el.attrs, L"stroke-linejoin")) == L"round") st.roundJoin = true;
        std::wstring tr = attrS(el.attrs, L"transform");
        GraphicsState elemGs = 0;
        if (!isContainer && !tr.empty()) { elemGs = g.Save(); applyTransform(tr); }
        else if (isContainer && !tr.empty()) applyTransform(tr);

        if (isContainer && !el.selfClose) { stStack.push_back(std::move(cur)); cur = std::move(st); continue; }
        if (el.tag == L"rect")
        {
            float rx = attrF(el.attrs, L"x", 0), ry = attrF(el.attrs, L"y", 0);
            float rw = attrF(el.attrs, L"width", 0), rh = attrF(el.attrs, L"height", 0);
            float rad = std::max(attrF(el.attrs, L"rx", 0), attrF(el.attrs, L"ry", 0));
            if (rw > 0 && rh > 0) { GraphicsPath gp; if (rad > 0.1f) addRoundRectPath(gp, rx, ry, rw, rh, std::min(rad, std::min(rw, rh) * 0.5f)); else gp.AddRectangle(RectF(rx, ry, rw, rh)); paintPath(gp, st); }
        }
        else if (el.tag == L"circle")
        {
            float cx = attrF(el.attrs, L"cx", 0), cy = attrF(el.attrs, L"cy", 0), r = attrF(el.attrs, L"r", 0);
            if (r > 0) { GraphicsPath gp; gp.AddEllipse(cx - r, cy - r, r * 2, r * 2); paintPath(gp, st); }
        }
        else if (el.tag == L"ellipse")
        {
            float cx = attrF(el.attrs, L"cx", 0), cy = attrF(el.attrs, L"cy", 0), rx = attrF(el.attrs, L"rx", 0), ry = attrF(el.attrs, L"ry", 0);
            if (rx > 0 && ry > 0) { GraphicsPath gp; gp.AddEllipse(cx - rx, cy - ry, rx * 2, ry * 2); paintPath(gp, st); }
        }
        else if (el.tag == L"line")
        {
            GraphicsPath gp;
            gp.AddLine(attrF(el.attrs, L"x1", 0), attrF(el.attrs, L"y1", 0), attrF(el.attrs, L"x2", 0), attrF(el.attrs, L"y2", 0));
            st.fill = L"none"; paintPath(gp, st);
        }
        else if (el.tag == L"polyline" || el.tag == L"polygon")
        {
            std::wstring pts = attrS(el.attrs, L"points");
            std::vector<PointF> pv; size_t pp = 0; float px = 0, py = 0;
            while (parseF(pts, pp, px) && parseF(pts, pp, py)) pv.push_back(PointF(px, py));
            if (pv.size() >= 2)
            {
                GraphicsPath gp;
                if (el.tag == L"polygon") gp.AddPolygon(pv.data(), (INT)pv.size());
                else gp.AddLines(pv.data(), (INT)pv.size());
                paintPath(gp, st);
            }
        }
        else if (el.tag == L"path")
        {
            std::wstring d = attrS(el.attrs, L"d");
            if (!d.empty()) { GraphicsPath gp; buildSvgPath(d, gp); paintPath(gp, st); }
        }
        else if (el.tag == L"text" && !el.text.empty())
        {
            float tx = attrF(el.attrs, L"x", 0), ty = attrF(el.attrs, L"y", 0), fsz = std::max(4.0f, attrF(el.attrs, L"font-size", 16.0f));
            bool nn = false; std::wstring gi;
            Color fc = parseColor(st.fill, st.op * st.fop, nn, gi);
            if (!nn)
            {
                Font f(L"Segoe UI", fsz, FontStyleRegular, UnitPixel);
                SolidBrush tb(fc);
                StringFormat sf;
                std::wstring anc = toLowerW(attrS(el.attrs, L"text-anchor"));
                if (anc == L"middle") sf.SetAlignment(StringAlignmentCenter);
                else if (anc == L"end") sf.SetAlignment(StringAlignmentFar);
                g.DrawString(el.text.c_str(), -1, &f, PointF(tx, ty - fsz * 0.85f), &sf, &tb);
            }
        }
        if (!isContainer && !tr.empty()) g.Restore(elemGs);
        if (isContainer) g.Restore(st.gs);
    }
    gSvgCacheBmp = std::move(bmp);
    gSvgCacheVer = gEdVer;
    gSvgCachePath = ed.path;
    gSvgCacheTheme = gThemeIdx;
    gSvgCacheW = bw; gSvgCacheH = bh;
}
static void drawSvgPreview(HDC dc, const RECT &er, const ThemeColors &t)
{
    int top = er.top - edPad(), bot = er.bottom;
    int maxFit = std::clamp(std::min((int)(er.right - er.left - dpx(96)), (int)(bot - top - dpx(120))), dpx(160), 960);
    if (!gSvgCacheBmp || gSvgCacheVer != gEdVer || gSvgCachePath != ed.path || gSvgCacheTheme != gThemeIdx)
        renderSvgToCache(t, maxFit);
    int cx = (er.left + er.right) / 2, cy = (top + bot) / 2;
    float fit = std::min((float)maxFit / std::max(1.0f, gSvgDocW), (float)maxFit / std::max(1.0f, gSvgDocH));
    int dw = std::max(16, (int)lroundf(gSvgDocW * fit * gSvgZoom));
    int dh = std::max(16, (int)lroundf(gSvgDocH * fit * gSvgZoom));
    int ox = cx - dw / 2 + (int)lroundf(gSvgPanX);
    int oy = cy - dh / 2 - dpx(14) + (int)lroundf(gSvgPanY);
    HRGN clipR = CreateRectRgn(er.left, top, er.right, bot);
    SelectClipRgn(dc, clipR);
    RECT ir{ox, oy, ox + dw, oy + dh};
    RECT frame{ir.left - dpx(8), ir.top - dpx(8), ir.right + dpx(8), ir.bottom + dpx(8)};
    drawShadow(dc, frame, dpx(8));
    roundFill(dc, frame, dpx(8), t.bgPanel, t.border);
    int cell = dpx(10);
    COLORREF cA = isLightEditor() ? RGB(236, 236, 240) : RGB(44, 44, 46);
    COLORREF cB = isLightEditor() ? RGB(222, 224, 228) : RGB(30, 30, 32);
    for (int yy = std::max((int)ir.top, top); yy < std::min((int)ir.bottom, bot); yy += cell)
        for (int xx = std::max((int)ir.left, (int)er.left); xx < std::min((int)ir.right, (int)er.right); xx += cell)
        {
            RECT tile{xx, yy, std::min((int)ir.right, xx + cell), std::min((int)ir.bottom, yy + cell)};
            fillRectFast(dc, tile, (((xx - ir.left) / cell + (yy - ir.top) / cell) & 1) ? cA : cB);
        }
    if (gSvgCacheBmp)
    {
        Graphics sg(dc); sg.SetInterpolationMode(InterpolationModeHighQualityBicubic);
        sg.DrawImage(gSvgCacheBmp.get(), (int)ir.left, (int)ir.top, dw, dh);
    }
    SelectClipRgn(dc, NULL);
    DeleteObject(clipR);
    SelectObject(dc, gFontUI); SetTextColor(dc, t.muted);
    std::wstring cap = docName() + L"  (" + std::to_wstring((int)lroundf(gSvgDocW)) + L"\u00D7" + std::to_wstring((int)lroundf(gSvgDocH)) + L" \u00B7 " + std::to_wstring((int)lroundf(gSvgZoom * 100.0f)) + L"%)";
    RECT tr{er.left + dpx(20), bot - dpx(32), er.right - dpx(20), bot - dpx(8)};
    DrawTextW(dc, cap.c_str(), -1, &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
}

static void drawFlcCanvas(HDC dc, const RECT &er, const ThemeColors &t)
{
    int top = er.top - edPad(), bot = er.bottom, left = er.left, right = er.right;
    int cw = right - left, ch = bot - top;
    if (cw < 40 || ch < 40) return;

    bool haloTheme = (gThemeIdx == 3);
    COLORREF cBg = t.bgEditor;
    COLORREF cLine = haloTheme ? t.op : t.text;
    COLORREF cDash = t.muted;
    COLORREF cBox = haloTheme ? t.type : t.text;
    COLORREF cPill = haloTheme ? t.op : t.text;
    COLORREF cDec = haloTheme ? t.keyword : t.text;
    COLORREF cBan = haloTheme ? t.func : t.text;
    COLORREF cTxt = t.text;
    auto mkCol = [](COLORREF c, BYTE a = 255) { return Color(a, GetRValue(c), GetGValue(c), GetBValue(c)); };

    Graphics g(dc);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
    g.SetClip(Rect(left, top, cw, ch));

    float z = std::clamp(gFlcZoom, 0.4f, 2.5f);
    int fpx = std::max(8, (int)lround(dpx(11) * z));
    FontFamily famPref(L"Google Sans Code");
    const FontFamily *famPtr = famPref.IsAvailable() ? &famPref : FontFamily::GenericMonospace();
    Font fnt(famPtr, (REAL)fpx, FontStyleRegular, UnitPixel);
    Font fntSm(famPtr, (REAL)std::max(7, (int)lround(dpx(9) * z)), FontStyleRegular, UnitPixel);
    Font fntRoot(famPtr, (REAL)std::max(9, (int)lround(dpx(13) * z)), FontStyleBold, UnitPixel);
    StringFormat sfC; sfC.SetAlignment(StringAlignmentCenter); sfC.SetLineAlignment(StringAlignmentCenter);
    StringFormat sfL; sfL.SetAlignment(StringAlignmentNear); sfL.SetLineAlignment(StringAlignmentCenter);
    SolidBrush bTxt(mkCol(cTxt)), bMut(mkCol(t.muted)), bBg(mkCol(cBg)), bPan(mkCol(t.bgPanel));
    Pen pLine(mkCol(cLine), std::max(1.0f, 1.3f * z));
    Pen pDash(mkCol(cDash), std::max(1.0f, 1.15f * z));
    REAL dashPat[2] = {4.0f, 3.5f}; pDash.SetDashPattern(dashPat, 2);
    Pen pBox(mkCol(cBox), std::max(1.0f, 1.3f * z));
    Pen pPill(mkCol(cPill), std::max(1.0f, 1.35f * z));
    Pen pDec(mkCol(cDec), std::max(1.0f, 1.35f * z));
    Pen pBan(mkCol(cBan), std::max(1.0f, 1.35f * z));

    if (ed.flcType == 2)
    {
        // .flc2: Left-to-right Functional / Mind Map with cubic Bezier curves
        struct MNode { std::wstring name; int depth = 0, parent = -1; std::vector<int> kids; float x = 0, y = 0, w = 0, h = 0, subH = 0; };
        std::vector<MNode> ns;
        std::vector<int> stack;
        for (const auto &raw : ed.lines)
        {
            if (raw.empty()) continue;
            size_t fn = raw.find_first_not_of(L" \t");
            if (fn == std::wstring::npos || raw[fn] == L'#') continue;
            int sp = 0; for (size_t i = 0; i < fn; i++) sp += (raw[i] == L'\t' ? 2 : 1);
            int d = sp / 2;
            std::wstring nm = trimW(raw.substr(fn));
            if (nm.empty()) continue;
            int id = (int)ns.size();
            MNode nd; nd.name = nm; nd.depth = d;
            while ((int)stack.size() > d) stack.pop_back();
            if (!stack.empty()) { nd.parent = stack.back(); ns[nd.parent].kids.push_back(id); }
            ns.push_back(nd);
            stack.push_back(id);
        }
        if (ns.empty()) return;
        for (size_t i = 0; i < ns.size(); i++)
        {
            RectF bb; g.MeasureString(ns[i].name.c_str(), -1, i == 0 ? &fntRoot : &fnt, PointF(0, 0), &bb);
            ns[i].w = bb.Width + (ns[i].depth == 0 ? dpx(28) * z : dpx(14) * z);
            ns[i].h = (ns[i].depth == 0 ? dpx(36) * z : dpx(22) * z);
        }
        float rowGap = dpx(7) * z, colGap = dpx(66) * z;
        auto calcH = [&](auto &&self, int u) -> float {
            if (ns[u].kids.empty()) return ns[u].subH = ns[u].h;
            float sum = 0;
            for (size_t k = 0; k < ns[u].kids.size(); k++) { sum += self(self, ns[u].kids[k]); if (k + 1 < ns[u].kids.size()) sum += rowGap; }
            return ns[u].subH = std::max(ns[u].h, sum);
        };
        int maxD = 0;
        for (auto &n : ns) maxD = std::max(maxD, n.depth);
        std::vector<float> maxWAtDepth((size_t)maxD + 1, 0.0f);
        for (auto &n : ns) maxWAtDepth[n.depth] = std::max(maxWAtDepth[n.depth], n.w);
        std::vector<float> colX((size_t)maxD + 1, 0.0f);
        for (int d = 1; d <= maxD; d++) colX[d] = colX[d - 1] + maxWAtDepth[d - 1] + colGap;
        auto place = [&](auto &&self, int u, float topY) -> void {
            ns[u].x = colX[ns[u].depth];
            ns[u].y = topY + (ns[u].subH - ns[u].h) * 0.5f;
            float cy = topY;
            for (int v : ns[u].kids) { self(self, v, cy); cy += ns[v].subH + rowGap; }
        };
        float totalH = 0.0f;
        for (int i = 0; i < (int)ns.size(); i++)
        {
            if (ns[i].parent >= 0) continue;
            float hSub = calcH(calcH, i);
            place(place, i, totalH);
            totalH += hSub + rowGap * 2.0f;
        }
        if (totalH > 0.0f) totalH -= rowGap * 2.0f;
        float maxX = 0; for (auto &n : ns) maxX = std::max(maxX, n.x + n.w);
        float ox = left + (cw - maxX) * 0.5f + gFlcPanX;
        float oy = top + (ch - totalH) * 0.5f + gFlcPanY;
        // Curves
        Pen pCurve(mkCol(haloTheme ? t.op : t.muted, 210), std::max(1.0f, 1.15f * z));
        for (size_t i = 1; i < ns.size(); i++)
        {
            if (ns[i].parent < 0) continue;
            const auto &pa = ns[ns[i].parent], &chd = ns[i];
            float x0 = ox + pa.x + pa.w + dpx(2) * z, y0 = oy + pa.y + pa.h * 0.5f;
            float x3 = ox + chd.x - dpx(2) * z, y3 = oy + chd.y + chd.h * 0.5f;
            float mx = (x3 - x0) * 0.52f;
            g.DrawBezier(&pCurve, x0, y0, x0 + mx, y0, x3 - mx, y3, x3, y3);
        }
        // Nodes
        for (size_t i = 0; i < ns.size(); i++)
        {
            const auto &n = ns[i];
            RectF rc(ox + n.x, oy + n.y, n.w, n.h);
            if (n.depth == 0)
            {
                GraphicsPath gp; addRoundRectPath(gp, rc.X, rc.Y, rc.Width, rc.Height, rc.Height * 0.5f);
                LinearGradientBrush lg(PointF(rc.X, rc.Y), PointF(rc.X + rc.Width, rc.Y + rc.Height),
                                       mkCol(haloTheme ? t.keyword : t.accent), mkCol(haloTheme ? t.type : t.muted));
                Pen rp(&lg, std::max(1.5f, 2.0f * z));
                g.FillPath(&bPan, &gp);
                g.DrawPath(&rp, &gp);
                g.DrawString(n.name.c_str(), -1, &fntRoot, rc, &sfC, &bTxt);
            }
            else
            {
                g.DrawString(n.name.c_str(), -1, &fnt, rc, &sfL, n.kids.empty() ? &bMut : &bTxt);
            }
        }
        return;
    }

    // .flc1 (process flow) & .flc3 (decision flowchart) shared graph parser
    struct GNode { std::wstring label; int shape = 0, layer = 0; float x = 0, y = 0, w = 0, h = 0; };
    struct GEdge { int a = 0, b = 0; bool dashed = false; std::wstring label; };
    std::vector<GNode> ns;
    std::vector<GEdge> es;
    auto findOrAdd = [&](std::wstring raw) {
        std::wstring lbl = raw;
        int sh = parseFlcNodeShape(lbl, ed.flcType);
        for (size_t i = 0; i < ns.size(); i++) if (ns[i].label == lbl) { if (sh) ns[i].shape = sh; return (int)i; }
        ns.push_back({lbl, sh, 0, 0, 0, 0, 0});
        return (int)ns.size() - 1;
    };
    for (const auto &raw : ed.lines)
    {
        std::wstring s = trimW(raw);
        if (s.empty() || s[0] == L'#' || (s.size() >= 2 && s[0] == L'/' && s[1] == L'/')) continue;
        std::wstring elbl;
        size_t col = s.find(L':');
        if (col != std::wstring::npos) { elbl = trimW(s.substr(col + 1)); s = trimW(s.substr(0, col)); }
        std::vector<std::wstring> parts;
        std::vector<bool> ops;
        size_t cur = 0;
        while (cur <= s.size())
        {
            size_t pD = s.find(L"..>", cur), pS = s.find(L"->", cur);
            bool hasD = (pD != std::wstring::npos), hasS = (pS != std::wstring::npos);
            if (!hasD && !hasS) { parts.push_back(trimW(s.substr(cur))); break; }
            bool dashed = hasD && (!hasS || pD < pS);
            size_t pos = dashed ? pD : pS;
            parts.push_back(trimW(s.substr(cur, pos - cur)));
            ops.push_back(dashed);
            cur = pos + (dashed ? 3 : 2);
        }
        if (parts.size() == 1) { if (!parts[0].empty()) findOrAdd(parts[0]); continue; }
        for (size_t k = 0; k + 1 < parts.size(); k++)
        {
            if (parts[k].empty() || parts[k + 1].empty()) continue;
            es.push_back({findOrAdd(parts[k]), findOrAdd(parts[k + 1]), ops[k], (k + 2 == parts.size()) ? elbl : L""});
        }
    }
    if (ns.empty()) return;

    // Layer assignment ignoring DFS cycle back-edges so loops keep top-down layout
    int N = (int)ns.size();
    std::vector<std::vector<int>> adj(N);
    for (int i = 0; i < (int)es.size(); i++) adj[es[i].a].push_back(i);
    std::vector<int> vis(N, 0);
    std::vector<bool> isBack(es.size(), false);
    auto markBack = [&](auto &&self, int u) -> void {
        vis[u] = 1;
        for (int ei : adj[u])
        {
            int v = es[ei].b;
            if (vis[v] == 1) isBack[ei] = true;
            else if (vis[v] == 0) self(self, v);
        }
        vis[u] = 2;
    };
    for (int i = 0; i < N; i++) if (vis[i] == 0) markBack(markBack, i);
    for (int it = 0; it < N; it++)
        for (size_t i = 0; i < es.size(); i++)
        {
            if (isBack[i]) continue;
            const auto &e = es[i];
            if (e.a != e.b && ns[e.b].layer < ns[e.a].layer + 1)
                ns[e.b].layer = ns[e.a].layer + 1;
        }

    int maxLayer = 0;
    for (auto &n : ns)
    {
        maxLayer = std::max(maxLayer, n.layer);
        RectF bb; g.MeasureString(n.label.c_str(), -1, &fnt, PointF(0, 0), &bb);
        if (ed.flcType == 3 && n.shape == 3) { n.w = std::max(dpx(150) * z, bb.Width + dpx(74) * z); n.h = dpx(56) * z; }
        else if (ed.flcType == 3 && n.shape == 2) { n.w = std::max(dpx(150) * z, bb.Width + dpx(44) * z); n.h = dpx(44) * z; }
        else if (ed.flcType == 1 && n.shape == 2) { n.w = std::max(dpx(72) * z, bb.Width + dpx(24) * z); n.h = dpx(26) * z; }
        else { n.w = std::max(dpx(110) * z, bb.Width + dpx(32) * z); n.h = dpx(34) * z; }
    }
    std::vector<std::vector<int>> rows(maxLayer + 1);
    for (int i = 0; i < N; i++) rows[ns[i].layer].push_back(i);
    float xGap = dpx(38) * z, yGap = dpx(44) * z;
    float curY = 0.0f, totalW = 0.0f;
    for (int L = 0; L <= maxLayer; L++)
    {
        float rw = 0, rh = 0;
        for (size_t k = 0; k < rows[L].size(); k++) { rw += ns[rows[L][k]].w; rh = std::max(rh, ns[rows[L][k]].h); if (k + 1 < rows[L].size()) rw += xGap; }
        totalW = std::max(totalW, rw);
        float rx = -rw * 0.5f;
        for (int id : rows[L]) { ns[id].x = rx; ns[id].y = curY + (rh - ns[id].h) * 0.5f; rx += ns[id].w + xGap; }
        curY += rh + yGap;
    }
    float totalH = curY - yGap;
    float ox = left + cw * 0.5f + gFlcPanX;
    float oy = top + (ch - totalH) * 0.5f + gFlcPanY;
    // Auto-fit large diagrams cleanly inside viewport when at default zoom
    if (fabsf(gFlcZoom - 1.0f) < 0.01f && (totalH > ch - dpx(64) || totalW > cw - dpx(64)))
    {
        float fit = std::max(0.50f, std::min((cw - dpx(64)) / std::max(1.0f, totalW), (ch - dpx(64)) / std::max(1.0f, totalH)));
        float oy0 = top + (ch - totalH * fit) * 0.5f + gFlcPanY;
        g.TranslateTransform(ox, oy0);
        g.ScaleTransform(fit, fit);
        g.TranslateTransform(-ox, -oy0);
        oy = oy0;
    }

    // Edges
    for (const auto &e : es)
    {
        const auto &a = ns[e.a], &b = ns[e.b];
        float ax = ox + a.x + a.w * 0.5f, ay = oy + a.y + a.h;
        float bx = ox + b.x + b.w * 0.5f, by = oy + b.y;
        Pen &ep = e.dashed ? pDash : pLine;
        float lx = (ax + bx) * 0.5f, ly = (ay + by) * 0.5f;
        bool skipLayer = (b.layer > a.layer + 1 || b.layer <= a.layer);
        if (ed.flcType == 1)
        {
            if (skipLayer)
            {
                float sideX = ox + std::max(a.x + a.w, b.x + b.w) + dpx(32) * z;
                g.DrawBezier(&ep, ox + a.x + a.w, oy + a.y + a.h * 0.5f, sideX, oy + a.y + a.h * 0.5f,
                             sideX, oy + b.y + b.h * 0.5f, ox + b.x + b.w, oy + b.y + b.h * 0.5f);
                drawArrowTip(g, ep, e.dashed ? NULL : &bTxt, ox + b.x + b.w, oy + b.y + b.h * 0.5f, -1, 0, dpx(6) * z);
                lx = sideX - dpx(4); ly = (oy + a.y + oy + b.y + b.h) * 0.5f;
            }
            else if (fabsf(ax - bx) > dpx(4))
            {
                float cmy = (ay + by) * 0.5f;
                g.DrawBezier(&ep, ax, ay, ax, cmy, bx, cmy, bx, by - dpx(3) * z);
                drawArrowTip(g, ep, e.dashed ? NULL : &bTxt, bx, by, 0, 1, dpx(6) * z);
            }
            else
            {
                g.DrawLine(&ep, ax, ay, bx, by - dpx(3) * z);
                drawArrowTip(g, ep, e.dashed ? NULL : &bTxt, bx, by, 0, 1, dpx(6) * z);
            }
        }
        else // .flc3 orthogonal rounded elbow + hollow triangle arrowhead
        {
            if (skipLayer)
            {
                float rx = ox + std::max(a.x + a.w, b.x + b.w) + dpx(38) * z;
                PointF pts[4] = {{ox + a.x + a.w, oy + a.y + a.h * 0.5f}, {rx, oy + a.y + a.h * 0.5f},
                                 {rx, oy + b.y + b.h * 0.5f}, {ox + b.x + b.w + dpx(5) * z, oy + b.y + b.h * 0.5f}};
                g.DrawLines(&ep, pts, 4);
                drawArrowTip(g, ep, &bBg, ox + b.x + b.w, oy + b.y + b.h * 0.5f, -1, 0, dpx(7) * z);
                lx = rx; ly = (oy + a.y + oy + b.y + b.h) * 0.5f;
            }
            else
            {
                float midY = (ay + by) * 0.5f;
                PointF pts[4] = {{ax, ay}, {ax, midY}, {bx, midY}, {bx, by - dpx(5) * z}};
                if (fabsf(ax - bx) < 2.0f) g.DrawLine(&ep, ax, ay, bx, by - dpx(5) * z);
                else g.DrawLines(&ep, pts, 4);
                drawArrowTip(g, ep, &bBg, bx, by, 0, 1, dpx(7) * z);
                ly = midY;
            }
        }
        if (!e.label.empty())
        {
            RectF lbb; g.MeasureString(e.label.c_str(), -1, &fntSm, PointF(0, 0), &lbb);
            RectF lrc(lx - lbb.Width * 0.5f - dpx(4), ly - lbb.Height * 0.5f - dpx(1), lbb.Width + dpx(8), lbb.Height + dpx(2));
            g.FillRectangle(&bBg, lrc);
            g.DrawString(e.label.c_str(), -1, &fntSm, lrc, &sfC, &bMut);
        }
    }
    // Nodes
    for (const auto &n : ns)
    {
        RectF rc(ox + n.x, oy + n.y, n.w, n.h);
        if (ed.flcType == 3 && n.shape == 3) // wide diamond decision
        {
            PointF dm[4] = {{rc.X + rc.Width * 0.5f, rc.Y}, {rc.X + rc.Width, rc.Y + rc.Height * 0.5f},
                            {rc.X + rc.Width * 0.5f, rc.Y + rc.Height}, {rc.X, rc.Y + rc.Height * 0.5f}};
            g.FillPolygon(&bPan, dm, 4);
            g.DrawPolygon(&pDec, dm, 4);
        }
        else if (ed.flcType == 3 && n.shape == 2) // pointed banner/output shape (View Favorite Music)
        {
            float pt = dpx(14) * z;
            PointF bn[5] = {{rc.X + pt, rc.Y}, {rc.X + rc.Width, rc.Y}, {rc.X + rc.Width, rc.Y + rc.Height},
                            {rc.X + pt, rc.Y + rc.Height}, {rc.X, rc.Y + rc.Height * 0.5f}};
            g.FillPolygon(&bPan, bn, 5);
            g.DrawPolygon(&pBan, bn, 5);
        }
        else if (n.shape == 1) // rounded pill
        {
            GraphicsPath gp; addRoundRectPath(gp, rc.X, rc.Y, rc.Width, rc.Height, rc.Height * 0.48f);
            g.FillPath(&bPan, &gp);
            g.DrawPath(&pPill, &gp);
        }
        else if (ed.flcType == 1 && n.shape == 2) // dashed waste/output tag
        {
            GraphicsPath gp; addRoundRectPath(gp, rc.X, rc.Y, rc.Width, rc.Height, dpx(2) * z);
            g.FillPath(&bPan, &gp);
            g.DrawPath(&pDash, &gp);
        }
        else // crisp rectangle / rounded process box
        {
            float r = (ed.flcType == 3) ? dpx(6) * z : dpx(2) * z;
            GraphicsPath gp; addRoundRectPath(gp, rc.X, rc.Y, rc.Width, rc.Height, r);
            g.FillPath(&bPan, &gp);
            g.DrawPath(&pBox, &gp);
        }
        g.DrawString(n.label.c_str(), -1, &fnt, rc, &sfC, &bTxt);
    }
}

