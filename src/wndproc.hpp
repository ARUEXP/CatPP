// ---------------------------------------------------------------------------
// Hit test (mouse click -> {row, col})
// ---------------------------------------------------------------------------
static Pos hitTest(int x, int y)
{
    RECT cr{}; GetClientRect(hMain, &cr);
    RECT er = edRect(cr.right, cr.bottom);
    HDC dc = GetDC(hMain);
    int gutW = gutterWidth(dc);
    ReleaseDC(hMain, dc);
    ensureVisRows(wrapColsFor(er, gutW));
    if (gVisRows.empty()) return {0, 0};
    int codeX = er.left + gutW;
    int vi = std::clamp((int)floor((y - er.top + ed.scrollY) / gLineH), 0, (int)gVisRows.size() - 1);
    const auto &vr = gVisRows[vi];
    int c = vr.col0 + (int)lround((x - codeX + ed.scrollX) / (double)gCharW);
    Pos p{vr.line, std::max(vr.col0, std::min(vr.col0 + vr.len, c))};
    clampPos(p);
    return p;
}

// ---------------------------------------------------------------------------
// Window procedure
// ---------------------------------------------------------------------------
static ConsolePos consoleHitTest(int mx, int my)
{
    if (gSecRowMap.empty()) return {0, 0};
    int lh = std::max(1, gSecLineH);
    int relRow = (my - gSecBodyTop + gSecOffY) / lh;
    int vis = std::max(1, (gSecBodyBot - gSecBodyTop) / lh + 1);
    relRow = std::clamp(relRow, 0, vis - 1);
    int vr = std::clamp(gSecScrollDrawn + relRow, 0, (int)gSecRowMap.size() - 1);
    const auto &rm = gSecRowMap[vr];
    if (rm.srcIdx < 0) return {0, 0};
    int col = std::clamp((int)lround((mx - gSecBodyLeft) / std::max(1.0, gSecAdv)), 0, rm.len);
    return {rm.srcIdx, rm.col0 + col};
}
static std::wstring consoleSelectedText(const std::vector<std::wstring> &lines, const ConsoleSel &sel)
{
    if (!sel.active || sel.anc == sel.cur) return L"";
    ConsolePos a = sel.anc, b = sel.cur;
    if (b < a) std::swap(a, b);
    auto lineAt = [&](int r) -> const std::wstring & {
        if (r == gSecInpSrcIdx) return gSecInpCopy;
        if (r >= 0 && r < (int)lines.size()) return lines[r];
        return gSecInpCopy;
    };
    int maxRow = (int)lines.size();
    a.row = std::clamp(a.row, 0, maxRow);
    b.row = std::clamp(b.row, 0, maxRow);
    if (a.row == b.row)
    {
        const auto &ln = lineAt(a.row);
        int c0 = std::clamp(a.col, 0, (int)ln.size()), c1 = std::clamp(b.col, 0, (int)ln.size());
        return (c1 > c0) ? ln.substr(c0, c1 - c0) : L"";
    }
    std::wstring out;
    for (int r = a.row; r <= b.row; r++)
    {
        const auto &ln = lineAt(r);
        if (r == a.row) out += ln.substr(std::clamp(a.col, 0, (int)ln.size()));
        else if (r == b.row) out += ln.substr(0, std::clamp(b.col, 0, (int)ln.size()));
        else out += ln;
        if (r < b.row) out += L"\r\n";
    }
    return out;
}
static bool tryJumpOutputDiag(int mx, int my)
{
    if (my < gSecBodyTop || my >= gSecBodyBot || mx < gSecBodyLeft || mx >= gSecBodyRight) return false;
    int row = gSecScrollDrawn + (my - gSecBodyTop + gSecOffY) / std::max(1, gSecLineH);
    if (row < 0 || row >= (int)gSecRowMap.size()) return false;
    int li = gSecRowMap[row].srcIdx;
    if (li < 0 || li >= (int)gOutLines.size()) return false;
    std::wstring df; int dl = 0, dc2 = 1;
    if (!parseCompilerDiag(gOutLines[li], df, dl, dc2)) return false;
    std::wstring full = df;
    bool isAbs = (full.size() >= 3 && iswalpha(full[0]) && full[1] == L':' && (full[2] == L'\\' || full[2] == L'/'));
    if (!isAbs)
    {
        // Try build dir first (Ninja emits ../src/file.cpp relative to build/), then cwd / Explorer root.
        std::wstring cands[3] = {gLastRunBuildDir, gLastRunCwd, !gExpRoot.empty() ? gExpRoot : dirOfPath(ed.path)};
        for (const auto &base : cands)
        {
            if (base.empty()) continue;
            std::wstring tryP = joinPath(base, df);
            for (auto &ch : tryP) if (ch == L'/') ch = L'\\';
            wchar_t absBuf[MAX_PATH] = {};
            if (GetFullPathNameW(tryP.c_str(), MAX_PATH, absBuf, NULL) > 0 && fileExists(absBuf))
            { full = absBuf; break; }
            if (fileExists(tryP)) { full = tryP; break; }
        }
    }
    for (auto &ch : full) if (ch == L'/') ch = L'\\';
    if (!fileExists(full)) return false;
    loadFileByPath(full);
    ed.cur = ed.anc = {dl - 1, dc2 - 1};
    clampPos(ed.cur); ed.anc = ed.cur;
    gSecFocus = 0;
    ensureCursorVisible();
    return true;
}
static void pasteIntoConsole(HWND h, bool isTerm)
{
    if (!isTerm && !gRunning) return;
    if (!OpenClipboard(h)) return;
    if (HANDLE data = GetClipboardData(CF_UNICODETEXT))
    {
        if (const wchar_t *p = (const wchar_t *)GlobalLock(data))
        {
            std::wstring cleaned;
            for (; *p; p++)
            {
                if (*p == L'\r') continue;
                cleaned.push_back((*p == L'\n') ? L' ' : *p);
            }
            GlobalUnlock(data);
            if (!cleaned.empty())
            {
                if (isTerm)
                {
                    TermTab &tb = curTerm();
                    tb.input += cleaned; tb.sel = {}; tb.followBottom = true; tb.autoScroll = true;
                }
                else
                {
                    gOutInput += cleaned; gOutSel = {}; gOutFollowBottom = true; gOutAutoScroll = true;
                }
            }
        }
    }
    CloseClipboard();
}
static void cutOrCopyConsole(HWND h, bool isTerm, bool isCut)
{
    TermTab *tb = isTerm ? &curTerm() : NULL;
    auto &lines = isTerm ? tb->lines : gOutLines;
    std::wstring &inp = isTerm ? tb->input : gOutInput;
    ConsoleSel &sel = isTerm ? tb->sel : gOutSel;
    if (sel.active && !(sel.anc == sel.cur))
    {
        std::wstring txt = consoleSelectedText(lines, sel);
        copyTextToClipboard(h, txt);
        if (isCut && (isTerm || gRunning) && gSecInpSrcIdx >= 0)
        {
            ConsolePos a = sel.anc, b = sel.cur;
            if (b < a) std::swap(a, b);
            if (a.row == gSecInpSrcIdx && b.row == gSecInpSrcIdx && a.col >= gSecPromptLen)
            {
                int i0 = std::clamp(a.col - gSecPromptLen, 0, (int)inp.size());
                int i1 = std::clamp(b.col - gSecPromptLen, 0, (int)inp.size());
                if (i1 > i0) { inp.erase(i0, i1 - i0); sel = {}; }
            }
        }
    }
    else if (isCut && !inp.empty() && (isTerm || gRunning))
    {
        copyTextToClipboard(h, inp);
        inp.clear();
    }
}
static void consoleSelectAll(bool isTerm)
{
    TermTab *tb = isTerm ? &curTerm() : NULL;
    auto &lines = isTerm ? tb->lines : gOutLines;
    ConsoleSel &sel = isTerm ? tb->sel : gOutSel;
    int lastRow = (gSecInpSrcIdx >= 0) ? gSecInpSrcIdx : std::max(0, (int)lines.size() - 1);
    int lastCol = (gSecInpSrcIdx >= 0) ? (int)gSecInpCopy.size() : (lines.empty() ? 0 : (int)lines.back().size());
    sel.anc = {0, 0}; sel.cur = {lastRow, lastCol}; sel.active = !(sel.anc == sel.cur);
}
static void cancelSettingsDrop(HWND h)
{
    if (gSetDrop == 1 && gThemePreviewBackup >= 0)
        applyTheme(h, gThemePreviewBackup, false);
    if (gSetDrop >= 3 && gSetDrop <= 5 && !gFontPreviewBackup.empty())
    {
        std::wstring &dst = (gSetDrop == 3) ? gSet.uiFont : ((gSetDrop == 4) ? gSet.codeFont : gSet.termFont);
        if (dst != gFontPreviewBackup) { dst = gFontPreviewBackup; rebuildFonts(); if (gSetDrop == 4) { gVisValid = false; gEdVer++; } }
    }
    gSetDrop = 0; gSetDropHover = -1;
    gThemeSubGroup = -1; gThemeSubHover = -1;
    gThemePreviewBackup = -1;
    gFontPreviewBackup.clear();
}
static void deleteActiveLines()
{
    if (ed.isBinary || (ed.flcType != 0 && !gFlcSource)) return;
    Pos a, b; selRange(a, b);
    int r0 = hasSel() ? a.row : ed.cur.row;
    int r1 = hasSel() ? b.row : ed.cur.row;
    if (hasSel() && b.row > a.row && b.col == 0) r1--;
    pushUndo();
    if (r0 == 0 && r1 + 1 >= (int)ed.lines.size()) { ed.lines = {L""}; clearFolds(); }
    else { ed.lines.erase(ed.lines.begin() + r0, ed.lines.begin() + r1 + 1); shiftFolds(r0, -(r1 - r0 + 1)); }
    if (ed.lines.empty()) ed.lines.push_back(L"");
    ed.cur = ed.anc = {std::min(r0, (int)ed.lines.size() - 1), 0};
    clampPos(ed.cur); ed.anc = ed.cur;
    ed.dirty = true; gVisValid = false; ed.blockCacheValid = false; gEdVer++;
    ensureCursorVisible();
}
static void commitSettingsEdits()
{
    bool dirty = false;
    if (gCompEditing) { gSet.compiler = gCompEditBuf; gCompilerPath = resolveCompilerPath(gSet.compiler); gCompEditing = false; dirty = true; }
    if (gFlagsEditing) { gSet.compFlags = gFlagsEditBuf; gFlagsEditing = false; dirty = true; }
    if (dirty) saveSettings();
}
static LRESULT CALLBACK WndProc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    if (gModal.active && m != WM_PAINT)
    {
        switch (m)
        {
        case WM_NCHITTEST:
            // Must return HTCLIENT (never 0/HTNOWHERE) or Windows drops every click and hover!
            return HTCLIENT;
        case WM_MOUSEACTIVATE:
            return MA_ACTIVATE;
        case WM_MOUSEMOVE:
        {
            POINT pt{GET_X_LPARAM(l), GET_Y_LPARAM(l)};
            int nh = 0;
            for (const auto &mh : gModalHits) if (PtInRect(&mh.first, pt)) { nh = mh.second; break; }
            if (nh != gModal.hover) { gModal.hover = nh; InvalidateRect(h, NULL, FALSE); }
            return 0;
        }
        case WM_LBUTTONDBLCLK:
        case WM_LBUTTONDOWN:
        {
            POINT pt{GET_X_LPARAM(l), GET_Y_LPARAM(l)};
            for (const auto &mh : gModalHits)
                if (PtInRect(&mh.first, pt))
                {
                    gModal.result = mh.second; gModal.active = false;
                    InvalidateRect(h, NULL, FALSE);
                    return 0;
                }
            return 0;
        }
        case WM_KEYDOWN:
        {
            int key = (int)w;
            if (key == VK_ESCAPE) { gModal.result = modalCancelResult(); gModal.active = false; }
            else if (key == VK_RETURN || key == VK_SPACE)
            {
                if (key == VK_SPACE) gModal.swallow = L' ';
                gModal.result = modalHasButton(gModal.hover) ? gModal.hover : (modalHasButton(IDYES) ? IDYES : IDOK);
                gModal.active = false;
            }
            else if (key == 'Y' && modalHasButton(IDYES)) { gModal.result = IDYES; gModal.swallow = L'y'; gModal.active = false; }
            else if (key == 'N' && modalHasButton(IDNO)) { gModal.result = IDNO; gModal.swallow = L'n'; gModal.active = false; }
            else if ((key == VK_LEFT || key == VK_RIGHT || key == VK_TAB) && !gModalHits.empty())
            {
                int cur = -1;
                for (size_t i = 0; i < gModalHits.size(); i++) if (gModalHits[i].second == gModal.hover) { cur = (int)i; break; }
                int n = (int)gModalHits.size();
                cur = (cur < 0) ? 0 : ((cur + ((key == VK_LEFT) ? n - 1 : 1)) % n);
                gModal.hover = gModalHits[cur].second;
            }
            InvalidateRect(h, NULL, FALSE);
            return 0;
        }
        case WM_SETCURSOR:
        {
            POINT pt{}; GetCursorPos(&pt); ScreenToClient(h, &pt);
            bool onBtn = false;
            for (const auto &mh : gModalHits) if (PtInRect(&mh.first, pt)) { onBtn = true; break; }
            SetCursor(LoadCursorW(NULL, onBtn ? IDC_HAND : IDC_ARROW));
            return TRUE;
        }
        case WM_CLOSE:
            gModal.result = modalCancelResult(); gModal.active = false;
            InvalidateRect(h, NULL, FALSE);
            return 0;
        case WM_ERASEBKGND:
            return 1;
        case WM_CHAR:
        case WM_SYSCHAR:
        case WM_KEYUP:
        case WM_SYSKEYDOWN:
        case WM_LBUTTONUP:
        case WM_RBUTTONDOWN:
        case WM_RBUTTONUP:
        case WM_MOUSEWHEEL:
        case WM_TIMER:
            return 0;
        case WM_NCCALCSIZE:
        case WM_GETMINMAXINFO:
        case WM_CAPTURECHANGED:
        case WM_SIZE:
        case WM_DPICHANGED:
        case WM_DESTROY:
        case WM_APP_OUT:
        case WM_APP_TERM:
        case WM_APP_RUNDONE:
        case WM_APP_INST:
        case WM_APP_TOOLINF:
            break;
        default:
            return DefWindowProcW(h, m, w, l);
        }
    }
    switch (m)
    {
    case WM_CREATE:
    {
        hMain = h;
        if (!gPipeCSInit) { InitializeCriticalSection(&gPipeCS); gPipeCSInit = true; }
        if (!gInstCSInit) { InitializeCriticalSection(&gInstCS); gInstCSInit = true; }
        applyTheme(h, gThemeIdx, false);
        int corner = 2; // DWMWCP_ROUND - modern VS Code rounded corners on Win11
        DwmSetWindowAttribute(h, 33, &corner, sizeof(corner));
        MARGINS sh{0, 0, 0, 1};
        DwmExtendFrameIntoClientArea(h, &sh);
        SetTimer(h, 1, 8, NULL); // smooth caret + scroll animation clock
        gLastTickSec = gLastMoveSec = nowSec();
        gLastRecoveryWrite = gLastTickSec;
        // Force Windows to re-evaluate WM_NCCALCSIZE so the native white titlebar vanishes!
        SetWindowPos(h, NULL, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
        return 0;
    }
    case WM_APP_OUT:
        flushPendingToLines(false); InvalidateRect(h, NULL, FALSE); return 0;
    case WM_APP_TERM:
        flushPendingToLines(true); InvalidateRect(h, NULL, FALSE); return 0;
    case WM_APP_TOOLINF:
        if (gStartOpen) InvalidateRect(h, NULL, FALSE);
        return 0;
    case WM_APP_INST:
        if ((w == 1 || w == 2) && !gInstCancel.load())
        {
            PendingProjSpec spec;
            if (gInstCSInit) { EnterCriticalSection(&gInstCS); spec = gInst.pending; gInst.pending = {}; LeaveCriticalSection(&gInstCS); }
            refreshStartCmakeInfo();
            if (spec.valid) launchCreateProjectJob(spec);
        }
        InvalidateRect(h, NULL, FALSE);
        return 0;
    case WM_APP_RUNDONE:
    {
        flushPendingToLines(false);
        std::wstring actSln, openDir, openFile, rpName, rpPath, rpLabel; bool doRef = false;
        if (gPipeCSInit)
        {
            EnterCriticalSection(&gPipeCS);
            actSln.swap(gPendingActivateSln);
            openDir.swap(gPendingOpenFolder);
            openFile.swap(gPendingOpenFile);
            rpName.swap(gPendingRecentName);
            rpPath.swap(gPendingRecentPath);
            rpLabel.swap(gPendingRecentLabel);
            doRef = gPendingRefreshExp; gPendingRefreshExp = false;
            LeaveCriticalSection(&gPipeCS);
        }
        if (w == 0 && !rpPath.empty()) recordRecentProject(rpPath, rpName, rpLabel);
        if (!openDir.empty()) openFolderRoot(openDir, true);
        else if (doRef) refreshExpKeepOpen();
        if (!actSln.empty())
        {
            activateSolution(actSln, false);
            if (openFile.empty()) loadFileByPath(actSln);
        }
        if (!openFile.empty() && fileExists(openFile)) loadFileByPath(openFile);
        InvalidateRect(h, NULL, FALSE);
        return 0;
    }
    case WM_TIMER:
    {
        if (w != 1) break;
        double now = nowSec();
        float dt = (float)std::clamp(now - gLastTickSec, 0.0, 0.050);
        gLastTickSec = now;
        bool needPaint = false, edAnim = false, secAnim = false, topRAnim = false, otherAnim = false;

        // Smooth fake-scroll easing across Explorer, Picker, Quick Switch, and Secondary console
        auto easeScroll = [&](double &anim, double tgt, bool &flag) {
            double d = tgt - anim;
            if (fabs(d) > 0.004)
            {
                anim += d * (1.0 - exp(-22.0 * dt));
                if (fabs(tgt - anim) < 0.008) anim = tgt;
                flag = true; needPaint = true;
            }
            else if (anim != tgt) { anim = tgt; flag = true; needPaint = true; }
        };
        if (gExpOpen && !gExpRoot.empty()) easeScroll(gExpScrollAnim, (double)gExpScroll, otherAnim);
        if (gPickOpen) easeScroll(gPickScrollAnim, (double)gPickScroll, otherAnim);
        if (gQuickOpen) easeScroll(gQuickScrollAnim, (double)gQuickScroll, otherAnim);
        if (gStartOpen && gStartPage == 1) easeScroll(gStartScrollAnim, (double)gStartScroll, otherAnim);
        if (hasDocPreview() && gDocPreview && isMdDoc()) easeScroll(gMdScrollAnim, (double)gMdScroll, otherAnim);
        // Smooth fade for hover-only top-right Code | Preview toggle & auto-hiding scrollbars
        auto easeFade = [&](float &a, float tgt) {
            if (fabsf(tgt - a) > 0.008f)
            {
                a += (tgt - a) * (1.0f - expf(-16.0f * dt));
                if (fabsf(tgt - a) < 0.015f) a = tgt;
                otherAnim = true; needPaint = true;
            }
            else if (a != tgt) { a = tgt; otherAnim = true; needPaint = true; }
        };
        easeFade(gPrevToggleAlpha, (hasDocPreview() && gPrevHoverZone) ? 1.0f : 0.0f);
        easeFade(gEdSbAlpha, (gEdSbNear || gEdSbDrag) ? 1.0f : 0.0f);
        easeFade(gExpSbAlpha, (gExpSbNear || gExpSbDrag) ? 1.0f : 0.0f);
        easeFade(gMdSbAlpha, (gMdSbNear || gMdSbDrag) ? 1.0f : 0.0f);
        if (isJetBrainsTheme() && !IsIconic(h) && GetForegroundWindow() == h)
        {
            static double sJbTick = 0.0;
            if (now - sJbTick >= 0.08) { sJbTick = now; RECT jbCr{}; GetClientRect(h, &jbCr); RECT topR{0, 0, jbCr.right, topBarH()}; InvalidateRect(h, &topR, FALSE); }
        }
        // Auto-reload Markdown/SVG from disk every ~0.5s when clean and viewing Preview
        if (!IsIconic(h) && hasDocPreview() && gDocPreview && !ed.path.empty() && !ed.dirty && (now - gLastAutoReloadSec) >= 0.5)
        {
            gLastAutoReloadSec = now;
            ULONGLONG mt = fileMtime(ed.path);
            if (mt != 0 && mt != ed.diskMtime)
            {
                std::wstring fresh;
                if (readFileUtf8Wide(ed.path, fresh))
                {
                    setLinesFromWide(fresh);
                    WIN32_FILE_ATTRIBUTE_DATA fad{};
                    if (GetFileAttributesExW(ed.path.c_str(), GetFileExInfoStandard, &fad))
                        ed.fileSizeBytes = ((long long)fad.nFileSizeHigh << 32) | fad.nFileSizeLow;
                    ed.diskMtime = mt;
                    gMdWheelAcc = 0;
                    clampPos(ed.cur); clampPos(ed.anc);
                    ed.blockCacheValid = false; gVisValid = false; gEdVer++;
                    otherAnim = true; needPaint = true;
                }
            }
        }
        if (gSecOpen)
        {
            if (gSecTab == 1 && !gTermTabs.empty()) easeScroll(curTerm().scrollAnim, curTerm().scroll, secAnim);
            else if (gSecTab == 0) easeScroll(gOutScrollAnim, gOutScroll, secAnim);
        }

        // Smooth scroll easing (only repaint when rounded pixel row shifts, keep caret locked to its line!)
        double sd = ed.targetScrollY - ed.scrollY;
        if (fabs(sd) > 0.25 || ed.scrollY != ed.targetScrollY)
        {
            double prevSY = ed.scrollY;
            if (fabs(sd) > 0.25) ed.scrollY += sd * (1.0 - exp(-24.0 * dt));
            else ed.scrollY = ed.targetScrollY;
            int prevPx = (int)lround(prevSY), curPx = (int)lround(ed.scrollY);
            if (curPx != prevPx)
            {
                float dsy = (float)(curPx - prevPx);
                if (gCaretLeadX >= 0.0f) { gCaretLeadY -= dsy; gCaretTrailY -= dsy; gCaretTY -= dsy; }
                edAnim = true; needPaint = true;
            }
        }

        // Hyprland dual-edge caret spring
        if (gCaretLeadX >= 0.0f && gCaretTX >= 0.0f)
        {
            float dist = hypotf(gCaretTX - gCaretLeadX, gCaretTY - gCaretLeadY);
            if (dist > 600.0f)
            {
                gCaretLeadX = gCaretTrailX = gCaretTX;
                gCaretLeadY = gCaretTrailY = gCaretTY;
                needPaint = true;
            }
            else
            {
                float kLead = 1.0f - expf(-44.0f * dt);
                float kTrail = 1.0f - expf(-17.0f * dt);
                float nlx = gCaretLeadX + (gCaretTX - gCaretLeadX) * kLead;
                float nly = gCaretLeadY + (gCaretTY - gCaretLeadY) * kLead;
                float nrx = gCaretTrailX + (gCaretTX - gCaretTrailX) * kTrail;
                float nry = gCaretTrailY + (gCaretTY - gCaretTrailY) * kTrail;
                if (fabsf(gCaretTX - nlx) < 0.08f) nlx = gCaretTX;
                if (fabsf(gCaretTY - nly) < 0.08f) nly = gCaretTY;
                if (fabsf(gCaretTX - nrx) < 0.08f) nrx = gCaretTX;
                if (fabsf(gCaretTY - nry) < 0.08f) nry = gCaretTY;
                if (nlx != gCaretLeadX || nly != gCaretLeadY || nrx != gCaretTrailX || nry != gCaretTrailY)
                {
                    gCaretLeadX = nlx; gCaretLeadY = nly;
                    gCaretTrailX = nrx; gCaretTrailY = nry;
                    needPaint = true;
                }
            }
        }
        // Hyprland dual-edge caret spring for terminal / output / text inputs
        if (gInCaret.leadX >= 0.0f && gInCaret.tx >= 0.0f && (now - gInCaret.lastUsed) < 0.12)
        {
            float dist = hypotf(gInCaret.tx - gInCaret.leadX, gInCaret.ty - gInCaret.leadY);
            if (dist > 600.0f)
            {
                gInCaret.leadX = gInCaret.trailX = gInCaret.tx;
                gInCaret.leadY = gInCaret.trailY = gInCaret.ty;
                needPaint = true;
            }
            else
            {
                float kLead = 1.0f - expf(-44.0f * dt);
                float kTrail = 1.0f - expf(-17.0f * dt);
                float nlx = gInCaret.leadX + (gInCaret.tx - gInCaret.leadX) * kLead;
                float nly = gInCaret.leadY + (gInCaret.ty - gInCaret.leadY) * kLead;
                float nrx = gInCaret.trailX + (gInCaret.tx - gInCaret.trailX) * kTrail;
                float nry = gInCaret.trailY + (gInCaret.ty - gInCaret.trailY) * kTrail;
                if (fabsf(gInCaret.tx - nlx) < 0.08f) nlx = gInCaret.tx;
                if (fabsf(gInCaret.ty - nly) < 0.08f) nly = gInCaret.ty;
                if (fabsf(gInCaret.tx - nrx) < 0.08f) nrx = gInCaret.tx;
                if (fabsf(gInCaret.ty - nry) < 0.08f) nry = gInCaret.ty;
                if (nlx != gInCaret.leadX || nly != gInCaret.leadY || nrx != gInCaret.trailX || nry != gInCaret.trailY)
                {
                    gInCaret.leadX = nlx; gInCaret.leadY = nly;
                    gInCaret.trailX = nrx; gInCaret.trailY = nry;
                    needPaint = true;
                }
            }
        }
        // Smooth sliding hover pills (top-left, top-right, Explorer rows)
        auto stepSlide = [&](SlideBox &sb, bool act, float tx, float ty, float tw, float th, float tr) {
            float kP = 1.0f - expf(-24.0f * dt), kA = 1.0f - expf((act ? -24.0f : -16.0f) * dt);
            float ox = sb.x, oy = sb.y, ow = sb.w, oh = sb.h, or_ = sb.r, oa = sb.a;
            if (act)
            {
                if (!sb.init || sb.a < 0.05f) { sb.x = tx; sb.y = ty; sb.w = tw; sb.h = th; sb.r = tr; sb.init = true; }
                else
                {
                    sb.x += (tx - sb.x) * kP; sb.y += (ty - sb.y) * kP;
                    sb.w += (tw - sb.w) * kP; sb.h += (th - sb.h) * kP;
                    sb.r += (tr - sb.r) * kP;
                    if (fabsf(tx - sb.x) < 0.15f) sb.x = tx;
                    if (fabsf(ty - sb.y) < 0.15f) sb.y = ty;
                    if (fabsf(tw - sb.w) < 0.15f) sb.w = tw;
                    if (fabsf(th - sb.h) < 0.15f) sb.h = th;
                    if (fabsf(tr - sb.r) < 0.15f) sb.r = tr;
                }
                sb.a += (1.0f - sb.a) * kA;
                if (sb.a > 0.99f) sb.a = 1.0f;
            }
            else
            {
                sb.a += (0.0f - sb.a) * kA;
                if (sb.a < 0.01f) sb.a = 0.0f;
            }
            if (sb.x != ox || sb.y != oy || sb.w != ow || sb.h != oh || sb.r != or_ || sb.a != oa)
                { otherAnim = true; needPaint = true; }
        };
        int tlIdx = (gMenuOpen >= 0) ? (5 + gMenuOpen) : ((gTopHover >= 5 && gTopHover <= 7) ? gTopHover : -1);
        if (tlIdx >= 0)
        {
            const RECT &tr = gTopBtns[tlIdx];
            stepSlide(gTopLSlide, true, (float)tr.left, (float)tr.top, (float)(tr.right - tr.left), (float)(tr.bottom - tr.top), (float)dpx(5));
        }
        else stepSlide(gTopLSlide, false, 0, 0, 0, 0, (float)dpx(5));

        // Stationary fade for top-right controls (min, max, close, settings, run)
        float kTR = 1.0f - expf(-30.0f * dt);
        for (int i = 0; i < 5; i++)
        {
            float tgt = (gTopHover == i || (i == 3 && gSettingsOpen)) ? 1.0f : 0.0f;
            float prev = gTopRAlpha[i];
            if (fabsf(tgt - prev) > 0.01f) gTopRAlpha[i] += (tgt - prev) * kTR;
            else gTopRAlpha[i] = tgt;
            if (fabsf(gTopRAlpha[i] - tgt) < 0.015f) gTopRAlpha[i] = tgt;
            if (gTopRAlpha[i] != prev) { topRAnim = true; needPaint = true; }
        }

        bool expCreating = (gExpPromptMode == 1 || gExpPromptMode == 2) && !gExpPromptParent.empty();
        if (gExpOpen && !gExpRoot.empty() && gExpHover >= 0 && !expCreating)
        {
            int y0 = expListTop();
            int rowH = dpx(24);
            int vis = std::max(1, (int)((gExpRect.bottom - y0) / rowH));
            double rel = (double)gExpHover - gExpScrollAnim;
            if (rel > -1.0 && rel < vis + 1.0)
            {
                float lx = (float)(gExpRect.left + (gSet.expSide == 1 ? 1 : 0) + dpx(4));
                float rx = (float)(gExpRect.right - (gSet.expSide == 0 ? 1 : 0) - dpx(4));
                stepSlide(gExpSlide, true, lx, (float)(y0 + rel * rowH + dpx(1)), std::max(0.0f, rx - lx), (float)std::max(1, rowH - dpx(2)), (float)dpx(5));
            }
            else stepSlide(gExpSlide, false, 0, 0, 0, 0, (float)dpx(5));
        }
        else stepSlide(gExpSlide, false, 0, 0, 0, 0, (float)dpx(5));

        // Pulsing ghost preview row inside Explorer while naming a new file/folder (~25 Hz)
        static double sLastGhostPaint = 0.0;
        if ((gExpPromptMode == 1 || gExpPromptMode == 2) && gExpOpen && (now - sLastGhostPaint) >= 0.04)
        {
            sLastGhostPaint = now;
            InvalidateRect(h, &gExpRect, FALSE);
        }
        // Crash recovery: snapshot dirty text buffers after a short idle (or every 10s while typing).
        static uint64_t sSeenVer = 0;
        static double sEditAt = 0.0;
        if (gEdVer != sSeenVer) { sSeenVer = gEdVer; sEditAt = now; }
        if (hasAnyDirtyBuffer() && gEdVer != gLastRecoveryVer && gLastRecoveryWrite > 0.0 &&
            (now - sEditAt >= 1.0 || now - gLastRecoveryWrite >= 10.0))
            writeRecoverySnapshot();
        // Idle caret breathing/blink for terminal / output / text inputs
        if (!needPaint && gInCaret.owner != 0 && gInCaret.leadX >= 0.0f && gInCaret.tx >= 0.0f && inputCaretVisible())
        {
            double inIdle = now - gInCaret.lastMove;
            bool tick = false;
            if (inIdle > 0.45)
            {
                if (gSet.caretStyle == 0)
                {
                    if ((now - gInCaret.lastBreathe) >= 0.033) { gInCaret.lastBreathe = now; tick = true; }
                }
                else if (gSet.caretStyle == 1)
                {
                    bool curB = (fmod(inIdle - 0.45, 1.0) < 0.55);
                    if (curB != gInCaret.blinkOn) { gInCaret.blinkOn = curB; tick = true; }
                }
            }
            if (tick)
            {
                if (!gSettingsOpen && !gShortcutsOpen && !gPickOpen && !gInst.open && !gModal.active && gCtxOpen == 0 && gMenuOpen < 0 &&
                    gInBg.valid && gInBg.rc.right > gInBg.rc.left && gInBg.rc.bottom > gInBg.rc.top)
                {
                    gInCaretFastPending = true;
                    InvalidateRect(h, &gInBg.rc, FALSE);
                }
                else needPaint = true;
            }
        }
        // Smart idle caret throttling: Solid=0 Hz, Classic blink=2 Hz, Smooth breathe=~30 Hz (caret-only dirty rect!)
        bool edCaretVis = !ed.isBinary && !(ed.flcType != 0 && !gFlcSource) && !(hasDocPreview() && gDocPreview) && gSecFocus == 0 &&
                          !gPickOpen && !gSettingsOpen && !gShortcutsOpen && !gStartOpen && !gInst.open && !gModal.active && gMenuOpen < 0 && gCtxOpen == 0 && GetFocus() == h &&
                          !anyTextInputActive();
        bool caretOnly = false;
        double idle = now - gLastMoveSec;
        if (!needPaint && edCaretVis && idle > 0.45)
        {
            if (gSet.caretStyle == 0 && (now - gLastBreathePaint) >= 0.033)
            {
                gLastBreathePaint = now;
                caretOnly = true;
            }
            else if (gSet.caretStyle == 1)
            {
                bool curB = (fmod(idle - 0.45, 1.0) < 0.55);
                if (curB != gCaretBlinkOn) { gCaretBlinkOn = curB; caretOnly = true; }
            }
        }
        if (needPaint)
        {
            bool hasOvl = gPickOpen || gSettingsOpen || gShortcutsOpen || gQuickOpen || gStartOpen || gInst.open || gModal.active ||
                          gMenuOpen >= 0 || gCtxOpen != 0 || gFindOpen || gGotoOpen || ed.acOpen ||
                          gExpDockActive || gSecDockActive;
            if (!otherAnim && !hasOvl && edAnim && !secAnim && !topRAnim)
            {
                RECT cr{}; GetClientRect(h, &cr);
                RECT er = edRect(cr.right, cr.bottom);
                RECT ecRc{er.left, er.top - edPad(), er.right, er.bottom};
                InvalidateRect(h, &ecRc, FALSE);
            }
            else if (!otherAnim && !hasOvl && secAnim && !edAnim && !topRAnim && gSecOpen)
                InvalidateRect(h, &gSecRect, FALSE);
            else if (!otherAnim && !hasOvl && topRAnim && !edAnim && !secAnim)
            {
                RECT cr{}; GetClientRect(h, &cr);
                RECT tbRc{0, 0, cr.right, topBarH()};
                InvalidateRect(h, &tbRc, FALSE);
            }
            else
                InvalidateRect(h, NULL, FALSE);
        }
        else if (caretOnly && gEdCacheValid && gCaretLeadX >= 0.0f && fabsf(gCaretLeadX - gCaretTrailX) < 0.8f && fabsf(gCaretLeadY - gCaretTrailY) < 0.8f)
        {
            RECT cr2{(int)floorf(gCaretLeadX) - 3, (int)floorf(gCaretLeadY) - 3,
                     (int)ceilf(gCaretLeadX + gCaretW) + 3, (int)ceilf(gCaretLeadY + gCaretH) + 3};
            InvalidateRect(h, &cr2, FALSE);
        }
        else if (caretOnly)
            InvalidateRect(h, NULL, FALSE);
        return 0;
    }
    case WM_NCCALCSIZE:
        if (w)
        {
            if (IsZoomed(h))
            {
                MONITORINFO mi{sizeof(mi)};
                if (GetMonitorInfoW(MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST), &mi))
                    ((NCCALCSIZE_PARAMS *)l)->rgrc[0] = mi.rcWork;
            }
            return 0;
        }
        return DefWindowProcW(h, m, w, l);
    case WM_NCHITTEST:
    {
        POINT pt{GET_X_LPARAM(l), GET_Y_LPARAM(l)};
        RECT rc{}; GetWindowRect(h, &rc);
        POINT cp{pt.x - rc.left, pt.y - rc.top};
        if (!IsZoomed(h))
        {
            int b = dpx(6);
            bool inSb = (pt.x >= rc.left + dpx(2) && pt.x < rc.right - dpx(2) &&
                         pt.y >= rc.top + dpx(2) && pt.y < rc.bottom - dpx(2) &&
                         (PtInRect(&gEdSbTrack, cp) || PtInRect(&gExpSbTrack, cp)));
            if (!inSb)
            {
                bool L = pt.x < rc.left + b, R = pt.x >= rc.right - b;
                bool T = pt.y < rc.top + b, B = pt.y >= rc.bottom - b;
                if (T && L) return HTTOPLEFT;
                if (T && R) return HTTOPRIGHT;
                if (B && L) return HTBOTTOMLEFT;
                if (B && R) return HTBOTTOMRIGHT;
                if (L) return HTLEFT;
                if (R) return HTRIGHT;
                if (T) return HTTOP;
                if (B) return HTBOTTOM;
            }
        }
        if (cp.y < topBarH())
        {
            layoutTopBar(rc.right - rc.left);
            for (int i = 0; i < 8; i++)
                if (PtInRect(&gTopBtns[i], cp)) return HTCLIENT;
            if (gSln.active && gSlnPillRc.right > gSlnPillRc.left && PtInRect(&gSlnPillRc, cp)) return HTCLIENT;
            return HTCAPTION;
        }
        return HTCLIENT;
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_GETMINMAXINFO:
        ((MINMAXINFO *)l)->ptMinTrackSize.x = dpx(520);
        ((MINMAXINFO *)l)->ptMinTrackSize.y = dpx(360);
        return 0;
    case WM_PAINT:
    {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(h, &ps);
        RECT rc{}; GetClientRect(h, &rc);
        paint(dc, rc.right, rc.bottom, &ps.rcPaint);
        EndPaint(h, &ps);
        return 0;
    }
    case WM_DPICHANGED:
    {
        gDpi = HIWORD(w);
        rebuildFonts();
        gVisValid = false;
        const RECT *nr = (const RECT *)l;
        if (nr) SetWindowPos(h, NULL, nr->left, nr->top, nr->right - nr->left, nr->bottom - nr->top, SWP_NOZORDER | SWP_NOACTIVATE);
        InvalidateRect(h, NULL, FALSE);
        return 0;
    }
    case WM_CAPTURECHANGED:
        ed.dragging = false; gSetSliderDrag = 0; gEdSbDrag = gExpSbDrag = false;
        gExpResizing = gSecResizing = false;
        gExpDockDrag = gExpDockActive = gSecDockDrag = gSecDockActive = false;
        gFlcPanning = false; gSvgPanning = false; gMdSbDrag = false;
        gPickPinDragIdx = -1; gPickPinDropIdx = -1; gPickPinDragging = false;
        gOutSel.dragging = false;
        for (auto &tp : gTermTabs) if (tp) tp->sel.dragging = false;
        return 0;
    case WM_SETFOCUS:
    case WM_KILLFOCUS:
        InvalidateRect(h, NULL, FALSE);
        return 0;
    case WM_SIZE:
    {
        MARGINS sh = IsZoomed(h) ? MARGINS{0, 0, 0, 0} : MARGINS{0, 0, 0, 1};
        DwmExtendFrameIntoClientArea(h, &sh);
        gStartGlVerDrop = false;
        gVisValid = false;
        InvalidateRect(h, NULL, FALSE);
        return 0;
    }
    case WM_MBUTTONDOWN:
    {
        if (gPickOpen || gQuickOpen || gSettingsOpen || gShortcutsOpen || gProjSetOpen || gStartOpen || gInst.open || gMenuOpen >= 0 || gCtxOpen != 0) return 0;
        POINT pt{GET_X_LPARAM(l), GET_Y_LPARAM(l)};
        if (PtInRect(&gTabBarRc, pt))
        {
            for (const auto &th : gFileTabHits)
                if (PtInRect(&th.first, pt)) { closeFileTab(th.second); return 0; }
        }
        if (gSecOpen && gSecTab == 1)
        {
            for (int ti = 0; ti < (int)gTermTabs.size() && ti < kMaxTermTabs; ti++)
            {
                if (PtInRect(&gTermTabRc[ti], pt))
                { closeTermTab(ti); InvalidateRect(h, NULL, FALSE); return 0; }
            }
        }
        return DefWindowProcW(h, m, w, l);
    }
    case WM_RBUTTONDOWN:
    {
        SetFocus(h);
        if (gStartOpen || gInst.open || gProjSetOpen) return 0;
        int mx = GET_X_LPARAM(l), my = GET_Y_LPARAM(l);
        POINT pt{mx, my};
        if (gPickOpen)
        {
            for (const auto &ph : gPickHits)
            {
                if (ph.second >= 100 && ph.second - 100 < (int)gPickQuickPaths.size() && PtInRect(&ph.first, pt))
                {
                    std::wstring unpin = normDir(gPickQuickPaths[ph.second - 100]);
                    auto &pd = gSet.pinnedDirs;
                    pd.erase(std::remove_if(pd.begin(), pd.end(), [&](const std::wstring &s) { return _wcsicmp(s.c_str(), unpin.c_str()) == 0; }), pd.end());
                    gSet.pinnedSet = true;
                    saveSettings();
                    InvalidateRect(h, NULL, FALSE);
                    return 0;
                }
            }
            return 0;
        }
        cancelSettingsDrop(h);
        commitSettingsEdits();
        gMenuOpen = -1; gSettingsOpen = false; gShortcutsOpen = false;
        if (my < topBarH()) return 0;
        if (PtInRect(&gTabBarRc, pt)) return 0;
        if (gExpOpen && !gExpRoot.empty() && PtInRect(&gExpRect, pt))
        {
            gExpFocus = true; gSecFocus = 0;
            int y0 = expListTop();
            gCtxExpIdx = -1;
            if (gExpPromptMode != 4 && my >= y0)
            {
                int idx = (int)floor(gExpScrollAnim + (double)(my - y0) / dpx(24));
                if (idx >= 0 && idx < (int)gExpFlat.size())
                {
                    gCtxExpIdx = idx;
                    std::wstring k = expKey(gExpFlat[idx].path);
                    if (gExpSelSet.count(k) == 0) { gExpSelSet.clear(); gExpSelSet.insert(k); gExpAnchorPath = k; }
                    gExpSelIdx = idx;
                }
            }
            gCtxOpen = 2; gCtxX = mx; gCtxY = my; gCtxHover = -1;
            InvalidateRect(h, NULL, FALSE);
            return 0;
        }
        if (gSecOpen && PtInRect(&gSecRect, pt) && my >= gSecHeadRect.bottom &&
            !(gSecTab == 1 && gTermRailRc.right > gTermRailRc.left && PtInRect(&gTermRailRc, pt)))
        {
            gExpFocus = false;
            gSecFocus = gSecTab + 1;
            gCtxOpen = (gSecTab == 1) ? 4 : 5;
            gCtxX = mx; gCtxY = my; gCtxHover = -1;
            InvalidateRect(h, NULL, FALSE);
            return 0;
        }
        gExpFocus = false;
        gCtxOpen = 1; gCtxX = mx; gCtxY = my; gCtxHover = -1;
        InvalidateRect(h, NULL, FALSE);
        return 0;
    }
    case WM_LBUTTONDOWN:
    {
        SetFocus(h);
        int mx = GET_X_LPARAM(l), my = GET_Y_LPARAM(l);
        POINT pt{mx, my};
        // Right-click context menu clicks
        if (gCtxOpen != 0)
        {
            for (const auto &ch : gCtxHits)
            {
                if (PtInRect(&ch.first, pt))
                {
                    int act = ch.second;
                    gCtxOpen = 0; gCtxHover = -1;
                    if (act == 101 && !ed.isBinary) { if (copyTextToClipboard(h, selectedText())) { pushUndo(); deleteSelection(); ensureCursorVisible(); } }
                    else if (act == 102 && !ed.isBinary) copyTextToClipboard(h, selectedText());
                    else if (act == 103 && !ed.isBinary && OpenClipboard(h)) { HANDLE data = GetClipboardData(CF_UNICODETEXT); if (data) { const wchar_t *p = (const wchar_t *)GlobalLock(data); if (p) { pushUndo(); insertText(p); GlobalUnlock(data); } } CloseClipboard(); ensureCursorVisible(); }
                    else if (act == 104 && !ed.isBinary) { ed.anc = {0, 0}; ed.cur = {(int)ed.lines.size() - 1, (int)ed.lines.back().size()}; }
                    else if (act == 105) { gFindOpen = true; gReplaceOpen = false; gFocusReplace = false; gGotoOpen = false; syncInCursor(1, gFindQuery, true); }
                    else if (act == 106) { gGotoOpen = true; gFindOpen = false; gReplaceOpen = false; gGotoText.clear(); syncInCursor(2, gGotoText, true); }
                    else if (act == 107) toggleComment();
                    else if (act == 108) { gSet.wordWrap = !gSet.wordWrap; gVisValid = false; saveSettings(); }
                    else if (act == 201 && gCtxExpIdx >= 0 && gCtxExpIdx < (int)gExpFlat.size()) loadFileByPath(gExpFlat[gCtxExpIdx].path);
                    else if (act == 202) revealInExplorer((gCtxExpIdx >= 0 && gCtxExpIdx < (int)gExpFlat.size()) ? gExpFlat[gCtxExpIdx].path : gExpRoot);
                    else if (act == 203 && gCtxExpIdx > 0 && gCtxExpIdx < (int)gExpFlat.size()) { gExpPromptMode = 3; gExpRenamePath = gExpFlat[gCtxExpIdx].path; gExpPromptBuf = gExpFlat[gCtxExpIdx].name; syncInCursor(3, gExpPromptBuf, true); }
                    else if (act == 204)
                        deleteExplorerSelection(gCtxExpIdx, (GetKeyState(VK_SHIFT) & 0x8000) != 0);
                    else if (act == 401) cutOrCopyConsole(h, gSecTab == 1, false);
                    else if (act == 402) pasteIntoConsole(h, gSecTab == 1);
                    else if (act == 403) cutOrCopyConsole(h, gSecTab == 1, true);
                    else if (act == 404) consoleSelectAll(gSecTab == 1);
                    else if (act == 405)
                    {
                        if (gSecTab == 1) { TermTab &tb = curTerm(); tb.lines.clear(); tb.input.clear(); tb.sel = {}; tb.scroll = 0; tb.scrollAnim = 0.0; tb.followBottom = true; tb.autoScroll = true; tb.trimLeadingBlank = true; gSecVer++; }
                        else { gOutLines.clear(); gOutInput.clear(); gOutSel = {}; gOutScroll = 0; gOutScrollAnim = 0.0; gOutFollowBottom = true; gOutAutoScroll = true; gSecVer++; }
                    }
                    else if (act == 205) startExpCreatePrompt(1);
                    else if (act == 206) startExpCreatePrompt(2);
                    else if (act == 207) refreshExpKeepOpen();
                    else if (act == 208) { gExpPromptMode = 4; gExpPromptBuf.clear(); gExpSearchRes.clear(); syncInCursor(3, gExpPromptBuf, true); }
                    else if (act >= 300 && act - 300 < (int)gTermShells.size())
                    {
                        TermTab &tb = curTerm();
                        gSet.termShell = gTermShells[act - 300].id;
                        tb.shellId = gSet.termShell;
                        tb.shellLabel = gTermShells[act - 300].label;
                        saveSettings();
                        stopTerminal(tb);
                        tb.lines.clear(); tb.input.clear(); tb.sel = {}; tb.trimLeadingBlank = true; gSecVer++;
                        tb.scroll = 0; tb.scrollAnim = 0.0; tb.autoScroll = true; tb.followBottom = true;
                        gSecTab = 1; gSecFocus = 2;
                        startTerminal(tb);
                    }
                    InvalidateRect(h, NULL, FALSE);
                    return 0;
                }
            }
            gCtxOpen = 0; gCtxHover = -1;
            InvalidateRect(h, NULL, FALSE);
            return 0;
        }
        // Dropdown menu click (or toggle same menu closed / switch menu on topbar)
        if (gMenuOpen >= 0)
        {
            for (const auto &mh : gMenuHits)
            {
                if (PtInRect(&mh.first, pt))
                {
                    int act = mh.second;
                    gMenuOpen = -1;
                    gMenuHover = -1;
                    if (act == 0) newEmptyBuffer();
                    else if (act == 1) startNewSession();
                    else if (act == 2) openFileDialog();
                    else if (act == 3) openFolderDialog();
                    else if (act == 4) openQuickSwitch();
                    else if (act == 5) saveFile(false);
                    else if (act == 6)
                    {
                        if (gExpRoot.empty()) openFolderDialog();
                        if (!gExpRoot.empty())
                        {
                            std::wstring cmPath = joinPath(gExpRoot, L"CMakeLists.txt");
                            if (fileExists(cmPath) && !isCatppManagedCmake(cmPath))
                                showAppModal(L"This folder already has a custom CMakeLists.txt.\nCatPP won't overwrite it. Add '# catpp-managed' on line 1 if you want automatic management.", L"Setup OpenGL", MB_OK | MB_ICONINFORMATION);
                            else
                            {
                                CreateDirectoryW(joinPath(gExpRoot, L"src").c_str(), NULL);
                                CreateDirectoryW(joinPath(gExpRoot, L"include").c_str(), NULL);
                                CreateDirectoryW(joinPath(gExpRoot, L"third_party").c_str(), NULL);
                                std::wstring mainCpp = joinPath(gExpRoot, L"src\\main.cpp");
                                if (!fileExists(mainCpp))
                                {
                                    bool hasGlad1 = !findSubdirWithFile(gExpRoot, L"glad\\glad.h", 5).empty();
                                    std::string starter = hasGlad1
                                        ? "#include <glad/glad.h>\n#include <GLFW/glfw3.h>\n#include <iostream>\n\n"
                                          "static const char* kVert = R\"(\n#version 330 core\nlayout (location = 0) in vec3 aPos;\nlayout (location = 1) in vec3 aColor;\nout vec3 vColor;\nvoid main() {\n    vColor = aColor;\n    gl_Position = vec4(aPos, 1.0);\n}\n)\";\n"
                                          "static const char* kFrag = R\"(\n#version 330 core\nin vec3 vColor;\nout vec4 FragColor;\nvoid main() {\n    FragColor = vec4(vColor, 1.0);\n}\n)\";\n\n"
                                          "static GLuint compile(GLenum t, const char* s) { GLuint sh = glCreateShader(t); glShaderSource(sh, 1, &s, nullptr); glCompileShader(sh); return sh; }\n\n"
                                          "int main() {\n    if (!glfwInit()) return -1;\n    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);\n    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);\n    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);\n    GLFWwindow* w = glfwCreateWindow(1024, 640, \"CatPP OpenGL\", nullptr, nullptr);\n    if (!w) { glfwTerminate(); return -1; }\n    glfwMakeContextCurrent(w); glfwSwapInterval(1);\n    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) { std::cerr << \"GLAD init failed\\n\"; return -1; }\n    GLuint vs = compile(GL_VERTEX_SHADER, kVert), fs = compile(GL_FRAGMENT_SHADER, kFrag);\n    GLuint prog = glCreateProgram(); glAttachShader(prog, vs); glAttachShader(prog, fs); glLinkProgram(prog);\n    glDeleteShader(vs); glDeleteShader(fs);\n    float verts[] = { -0.6f, -0.5f, 0.0f, 1.0f, 0.2f, 0.3f,  0.6f, -0.5f, 0.0f, 0.2f, 0.9f, 0.4f,  0.0f, 0.6f, 0.0f, 0.2f, 0.5f, 1.0f };\n"
                                          "    GLuint vao = 0, vbo = 0; glGenVertexArrays(1, &vao); glGenBuffers(1, &vbo);\n    glBindVertexArray(vao); glBindBuffer(GL_ARRAY_BUFFER, vbo);\n    glBufferData(GL_ARRAY_BUFFER, sizeof(verts), verts, GL_STATIC_DRAW);\n    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0); glEnableVertexAttribArray(0);\n    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(3 * sizeof(float))); glEnableVertexAttribArray(1);\n"
                                          "    while (!glfwWindowShouldClose(w)) {\n        if (glfwGetKey(w, GLFW_KEY_ESCAPE) == GLFW_PRESS) glfwSetWindowShouldClose(w, GLFW_TRUE);\n        glClearColor(0.08f, 0.09f, 0.12f, 1.0f); glClear(GL_COLOR_BUFFER_BIT);\n        glUseProgram(prog); glBindVertexArray(vao); glDrawArrays(GL_TRIANGLES, 0, 3);\n        glfwSwapBuffers(w); glfwPollEvents();\n    }\n    glDeleteVertexArrays(1, &vao); glDeleteBuffers(1, &vbo); glDeleteProgram(prog);\n    glfwDestroyWindow(w); glfwTerminate();\n    return 0;\n}\n"
                                        : "#include <GLFW/glfw3.h>\n#include <GL/gl.h>\n#include <iostream>\n\n"
                                          "// Zero-download starter! Drop GLAD into third_party/glad to use OpenGL 3.3+ shaders (type 'triangle').\n"
                                          "int main() {\n    if (!glfwInit()) { std::cerr << \"GLFW init failed\\n\"; return -1; }\n"
                                          "    GLFWwindow* w = glfwCreateWindow(1024, 640, \"CatPP OpenGL\", nullptr, nullptr);\n"
                                          "    if (!w) { glfwTerminate(); return -1; }\n"
                                          "    glfwMakeContextCurrent(w); glfwSwapInterval(1);\n"
                                          "    while (!glfwWindowShouldClose(w)) {\n        if (glfwGetKey(w, GLFW_KEY_ESCAPE) == GLFW_PRESS) glfwSetWindowShouldClose(w, GLFW_TRUE);\n"
                                          "        int fw = 1, fh = 1; glfwGetFramebufferSize(w, &fw, &fh); glViewport(0, 0, fw, fh);\n"
                                          "        glClearColor(0.08f, 0.09f, 0.12f, 1.0f); glClear(GL_COLOR_BUFFER_BIT);\n"
                                          "        glBegin(GL_TRIANGLES);\n        glColor3f(1.0f, 0.25f, 0.35f); glVertex2f(-0.6f, -0.5f);\n        glColor3f(0.2f, 0.9f, 0.45f); glVertex2f(0.6f, -0.5f);\n        glColor3f(0.25f, 0.55f, 1.0f); glVertex2f(0.0f, 0.6f);\n        glEnd();\n        glfwSwapBuffers(w); glfwPollEvents();\n    }\n    glfwDestroyWindow(w); glfwTerminate();\n    return 0;\n}\n";
                                    writeUtf8Atomic(mainCpp, starter);
                                }
                                std::wstring msg;
                                syncAutoCMake(gExpRoot, true, msg);
                                refreshExpKeepOpen();
                                if (fileExists(mainCpp)) loadFileByPath(mainCpp);
                                showAppModal(L"OpenGL project ready!\n\n" + msg + L"\n\nPress Ctrl+R (Run) to build and launch.", L"Setup OpenGL", MB_OK | MB_ICONINFORMATION);
                            }
                        }
                    }
                    else if (act == 7)
                    {
                        std::wstring msg;
                        syncAutoCMake(gExpRoot, true, msg);
                        refreshExpKeepOpen();
                        showAppModal(msg, L"Sync CMakeLists.txt", MB_OK | MB_ICONINFORMATION);
                    }
                    else if (act == 8)
                    {
                        if (gExpRoot.empty()) openFolderDialog();
                        if (!gExpRoot.empty()) generateSolutionForRoot(gExpRoot);
                    }
                    else if (act == 9)
                    {
                        if (!gSln.active)
                        {
                            if (!gExpRoot.empty()) generateSolutionForRoot(gExpRoot);
                            else showAppModal(L"Open a .sln / .slnx file or run File -> Generate Solution... first.", L"Build Solution", MB_OK | MB_ICONINFORMATION);
                        }
                        else startSolutionBuild(false);
                    }
                    else if (act == 10) { openStartMenu(0); }
                    else if (act == 11) { openProjectSettings(); }
                    else if (act == 12) { PendingProjSpec empty; openToolsCheck(false, empty); }
                    else if (act == 13) { gSettingsOpen = true; gShortcutsOpen = false; gCompEditing = false; gFlagsEditing = false; }
                    else if (act == 14) PostMessageW(h, WM_CLOSE, 0, 0);
                    else if (act == 100) undoStep();
                    else if (act == 101) redoStep();
                    else if (act == 102) { gFindOpen = true; gReplaceOpen = false; gFocusReplace = false; gGotoOpen = false; syncInCursor(1, gFindQuery, true); }
                    else if (act == 103) { gFindOpen = true; gReplaceOpen = true; gFocusReplace = !gFindQuery.empty(); gGotoOpen = false; syncInCursor(gFocusReplace ? 10 : 1, gFocusReplace ? gReplaceText : gFindQuery, true); }
                    else if (act == 104) { gGotoOpen = true; gFindOpen = false; gReplaceOpen = false; gGotoText.clear(); syncInCursor(2, gGotoText, true); }
                    else if (act == 105) toggleComment();
                    else if (act == 200) { if (gExpRoot.empty()) openFolderDialog(); else { gExpOpen = !gExpOpen; if (!gExpOpen) gExpFocus = false; } }
                    else if (act == 201) { gSecOpen = !gSecOpen; if (gSecOpen && gSecTab == 1) startTerminal(curTerm()); if (!gSecOpen) gSecFocus = 0; gVisValid = false; }
                    else if (act == 202) { if (gRunning) stopRun(); else startRun(); }
                    else if (act == 203) { gShortcutsOpen = true; gSettingsOpen = false; }
                    else if (act == 204) { applyTheme(h, (gThemeIdx + 1) % kNumThemes); saveSettings(); }
                    else if (act == 205) { zoomApp(h, 1, false); }
                    else if (act == 206) { zoomApp(h, -1, false); }
                    else if (act == 207) { zoomApp(h, 0, true); }
                    InvalidateRect(h, NULL, FALSE);
                    return 0;
                }
            }
            // Clicking same menu button toggles it closed; another switches directly
            for (int i = 0; i < 3; i++)
            {
                if (PtInRect(&gTopBtns[5 + i], pt))
                {
                    gMenuOpen = (gMenuOpen == i) ? -1 : i;
                    gMenuHover = -1;
                    InvalidateRect(h, NULL, FALSE);
                    return 0;
                }
            }
            gMenuOpen = -1;
            gMenuHover = -1;
            InvalidateRect(h, NULL, FALSE);
            if (my < topBarH()) break;
            return 0;
        }
        // Cancel inline New file / New folder / Rename prompt when clicking outside its input
        if (gExpPromptMode >= 1 && gExpPromptMode <= 3 && !PtInRect(&gExpPromptRc, pt))
        {
            bool onExpBtn = false;
            for (int b = 0; b < 3; b++) if (PtInRect(&gExpBtns[b], pt)) onExpBtn = true;
            if (!onExpBtn)
            {
                gExpPromptMode = 0; gExpPromptBuf.clear();
                InvalidateRect(h, NULL, FALSE);
                return 0;
            }
        }
        // Topbar button clicks
        if (my < topBarH())
        {
            RECT cr{}; GetClientRect(h, &cr);
            layoutTopBar(cr.right);
            if (PtInRect(&gTopBtns[0], pt)) { ShowWindow(h, SW_MINIMIZE); return 0; }
            if (PtInRect(&gTopBtns[1], pt)) { ShowWindow(h, IsZoomed(h) ? SW_RESTORE : SW_MAXIMIZE); return 0; }
            if (PtInRect(&gTopBtns[2], pt)) { PostMessageW(h, WM_CLOSE, 0, 0); return 0; }
            if (gPickOpen || gQuickOpen || gShortcutsOpen || gStartOpen || gInst.open) return 0;
            if (PtInRect(&gTopBtns[3], pt)) { cancelSettingsDrop(h); commitSettingsEdits(); gSettingsOpen = !gSettingsOpen; gMenuOpen = -1; InvalidateRect(h, NULL, FALSE); return 0; }
            if (PtInRect(&gTopBtns[4], pt)) { if (gRunning) stopRun(); else startRun(); InvalidateRect(h, NULL, FALSE); return 0; }
            if (gSln.active && gSlnPillRc.right > gSlnPillRc.left && PtInRect(&gSlnPillRc, pt))
            { gSln.config = (gSln.config == L"Debug") ? L"Release" : L"Debug"; InvalidateRect(h, NULL, FALSE); return 0; }
            for (int i = 0; i < 3; i++)
                if (PtInRect(&gTopBtns[5 + i], pt)) { gSettingsOpen = false; gMenuOpen = i; gMenuHover = -1; InvalidateRect(h, NULL, FALSE); return 0; }
            return 0;
        }
        if (gPickOpen)
        {
            if (!PtInRect(&gPickRc, pt)) { closePicker(); InvalidateRect(h, NULL, FALSE); return 0; }
            for (const auto &ph : gPickHits)
            {
                if (PtInRect(&ph.first, pt))
                {
                    if (ph.second == 1)
                    {
                        if (gPickSave) savePickerCommit();
                        else if (gPickSel >= 0 && gPickSel < (int)gPickList.size())
                            commitPicker(gPickList[gPickSel].path, gPickList[gPickSel].dir, true);
                        else if (gPickFolder)
                            commitPicker(gPickDir, true, true);
                    }
                    else if (ph.second == 2) closePicker();
                    else if (ph.second == 300)
                    {
                        std::wstring cur = normDir(gPickDir);
                        auto &pd = gSet.pinnedDirs;
                        auto it = std::find_if(pd.begin(), pd.end(), [&](const std::wstring &s) { return _wcsicmp(s.c_str(), cur.c_str()) == 0; });
                        if (it != pd.end()) pd.erase(it);
                        else pd.push_back(cur);
                        gSet.pinnedSet = true;
                        saveSettings();
                    }
                    else if (ph.second >= 200 && ph.second - 200 < (int)gPickCrumbPaths.size())
                    {
                        gPickPathEdit = false; gPickFileEdit = false;
                        loadPickerDir(gPickCrumbPaths[ph.second - 200]);
                    }
                    else if (ph.second >= 100 && ph.second - 100 < (int)gPickQuickPaths.size())
                    {
                        gPickPinDragIdx = ph.second - 100;
                        gPickPinDragStartX = mx;
                        gPickPinDragging = false;
                        gPickPinDropIdx = -1;
                        SetCapture(h);
                        InvalidateRect(h, NULL, FALSE); return 0;
                    }
                    InvalidateRect(h, NULL, FALSE); return 0;
                }
            }
            if (PtInRect(&gPickPathRc, pt)) { gPickPathEdit = true; gPickFileEdit = false; gPickPathBuf = gPickDir; syncInCursor(5, gPickPathBuf, true); InvalidateRect(h, NULL, FALSE); return 0; }
            if (gPickSave && PtInRect(&gPickFileRc, pt)) { gPickFileEdit = true; gPickPathEdit = false; syncInCursor(8, gPickFileBuf, true); InvalidateRect(h, NULL, FALSE); return 0; }
            gPickPathEdit = false;
            gPickFileEdit = false;
            if (PtInRect(&gPickListRc, pt))
            {
                int idx = (my >= gPickListRc.top + dpx(4)) ? (gPickScroll + (my - (gPickListRc.top + dpx(4))) / dpx(24)) : -1;
                if (idx >= 0 && idx < (int)gPickList.size())
                {
                    const auto &en = gPickList[idx];
                    if (gPickSave)
                    {
                        DWORD tk = GetTickCount();
                        bool dbl = (idx == gPickLastClickIdx && (tk - gPickLastClickTick) < GetDoubleClickTime());
                        gPickLastClickTick = tk; gPickLastClickIdx = idx;
                        gPickSel = idx;
                        if (!en.dir) gPickFileBuf = en.name;
                        if (dbl)
                        {
                            if (en.dir) loadPickerDir(en.path);
                            else savePickerCommit();
                        }
                    }
                    else
                    {
                        DWORD tk = GetTickCount();
                        bool dbl = (idx == gPickLastClickIdx && (tk - gPickLastClickTick) < GetDoubleClickTime());
                        gPickLastClickTick = tk; gPickLastClickIdx = idx;
                        gPickSel = idx;
                        if (dbl) commitPicker(en.path, en.dir);
                    }
                    InvalidateRect(h, NULL, FALSE);
                }
                else
                {
                    gPickSel = -1;
                    InvalidateRect(h, NULL, FALSE);
                }
            }
            return 0;
        }
        if (gInst.open)
        {
            for (const auto &ih : gInst.hits)
            {
                if (PtInRect(&ih.first, pt))
                {
                    if (ih.second == 1) startInstDownload();
                    else if (ih.second == 2) cancelInstDownload();
                    else if (ih.second == 3)
                    {
                        if (gInstCSInit) { EnterCriticalSection(&gInstCS); gInst.open = false; gInst.pending = {}; LeaveCriticalSection(&gInstCS); }
                        else { gInst.open = false; gInst.pending = {}; }
                        InvalidateRect(h, NULL, FALSE);
                    }
                    return 0;
                }
            }
            return 0;
        }
        if (gStartOpen)
        {
            if (gStartGlVerDrop)
            {
                for (const auto &dh : gStartDropHits)
                {
                    if (PtInRect(&dh.first, pt))
                    { gStartGlVer = dh.second; gStartGlVerDrop = false; InvalidateRect(h, NULL, FALSE); return 0; }
                }
                gStartGlVerDrop = false;
                InvalidateRect(h, NULL, FALSE);
                return 0;
            }
            if (!PtInRect(&gStartRc, pt)) { gStartOpen = false; gStartEditField = 0; InvalidateRect(h, NULL, FALSE); return 0; }
            for (const auto &sh : gStartHits)
            {
                if (PtInRect(&sh.first, pt))
                {
                    int id = sh.second;
                    if (id == 1) { gStartPage = 0; gStartEditField = 12; syncInCursor(12, gStartName, true); }
                    else if (id == 2) { gStartPage = 1; gStartEditField = 0; loadRecentProjects(); }
                    else if (id == 3 || id == 4) { gStartOpen = false; gStartEditField = 0; }
                    else if (id >= 10 && id <= 12) { gStartType = id - 10; if ((gStartType == 1 && gStartCppMode == 1) || gStartType == 2) refreshStartCmakeInfo(); }
                    else if (id >= 20 && id <= 22) gStartGlMode = id - 20;
                    else if (id == 25) gStartCppMode = 0;
                    else if (id == 26) { gStartCppMode = 1; refreshStartCmakeInfo(); }
                    else if (id == 60) { gStartGlVerDrop = !gStartGlVerDrop; gStartGlVerHover = -1; }
                    else if (id == 61) gStartUseLightweight = true;
                    else if (id == 62) gStartUseLightweight = false;
                    else if (id == 30) { gStartEditField = 12; syncInCursor(12, gStartName); }
                    else if (id == 31) { gStartEditField = 13; syncInCursor(13, gStartDir); }
                    else if (id == 32) { gStartPickForDir = true; openPicker(true, false, true); return 0; }
                    else if (id == 40) { startCreateProject(); return 0; }
                    else if (id == 51) { gStartPickForOpen = true; openPicker(true, false, true); return 0; }
                    else if (id == 50 && gStartSelProj >= 0 && gStartSelProj < (int)gRecentProjects.size())
                        openRecentProject(gRecentProjects[gStartSelProj]);
                    else if (id >= 100 && id - 100 < (int)gRecentProjects.size())
                    {
                        static DWORD sLastProjClick = 0; static int sLastProjIdx = -1;
                        int idx = id - 100;
                        DWORD nowT = GetTickCount();
                        if (idx == sLastProjIdx && (nowT - sLastProjClick) <= GetDoubleClickTime())
                        { openRecentProject(gRecentProjects[idx]); sLastProjIdx = -1; }
                        else { gStartSelProj = idx; sLastProjIdx = idx; sLastProjClick = nowT; }
                    }
                    InvalidateRect(h, NULL, FALSE);
                    return 0;
                }
            }
            return 0;
        }
        if (gQuickOpen)
        {
            if (!PtInRect(&gQuickRc, pt)) { gQuickOpen = false; InvalidateRect(h, NULL, FALSE); return 0; }
            if (PtInRect(&gQuickListRc, pt))
            {
                int idx = gQuickScroll + (my - (gQuickListRc.top + dpx(4))) / dpx(26);
                if (idx >= 0 && idx < (int)gQuickFiltered.size())
                {
                    std::wstring target = gQuickFiltered[idx];
                    gQuickOpen = false;
                    loadFileByPath(target);
                    InvalidateRect(h, NULL, FALSE);
                }
            }
            return 0;
        }
        if (gFindOpen && (PtInRect(&gFindInputRc, pt) || (gReplaceOpen && (PtInRect(&gReplaceInputRc, pt) || PtInRect(&gReplaceBtnRc, pt) || PtInRect(&gReplaceAllBtnRc, pt)))))
        {
            if (PtInRect(&gFindInputRc, pt)) { gFocusReplace = false; syncInCursor(1, gFindQuery); }
            else if (gReplaceOpen && PtInRect(&gReplaceInputRc, pt)) { gFocusReplace = true; syncInCursor(10, gReplaceText); }
            else if (gReplaceOpen && PtInRect(&gReplaceBtnRc, pt)) replaceOne();
            else if (gReplaceOpen && PtInRect(&gReplaceAllBtnRc, pt)) replaceAll();
            InvalidateRect(h, NULL, FALSE);
            return 0;
        }
        if (gShortcutsOpen) { gShortcutsOpen = false; InvalidateRect(h, NULL, FALSE); return 0; }
        if (gProjSetOpen)
        {
            if (!PtInRect(&gProjSetRc, pt)) { gProjSetOpen = false; InvalidateRect(h, NULL, FALSE); return 0; }
            for (const auto &ph : gProjSetHits)
            {
                if (PtInRect(&ph.first, pt))
                {
                    int id = ph.second;
                    if (id == 1) applyProjectSettings(gProjSetMode, gProjSetStd);
                    else if (id == 2) gProjSetOpen = false;
                    else if (id >= 10 && id < 16) gProjSetMode = id - 10;
                    else if (id == 20) gProjSetStd = 17;
                    else if (id == 21) gProjSetStd = 20;
                    else if (id == 22) gProjSetStd = 23;
                    InvalidateRect(h, NULL, FALSE);
                    return 0;
                }
            }
            return 0;
        }
        if (gSettingsOpen)
        {
            if (gSetDrop != 0)
            {
                if (gSetDrop == 1 && gThemeSubGroup >= 0 && PtInRect(&gThemeSubRc, pt))
                {
                    for (const auto &sh : gThemeSubHits)
                        if (PtInRect(&sh.first, pt))
                        {
                            gThemePreviewBackup = -1; gSetDrop = 0; gSetDropHover = -1;
                            gThemeSubGroup = -1; gThemeSubHover = -1;
                            applyTheme(h, sh.second, true);
                            saveSettings();
                            InvalidateRect(h, NULL, FALSE);
                            return 0;
                        }
                    return 0;
                }
                if (PtInRect(&gSetDropRc, pt))
                {
                    for (const auto &dh : gSetDropHits)
                    {
                        if (PtInRect(&dh.first, pt))
                        {
                            if (gSetDrop == 1)
                            {
                                const auto &grp = THEME_GROUPS[dh.second];
                                if (grp.count > 1)
                                {
                                    gThemeSubGroup = dh.second; gThemeSubHover = -1;
                                    InvalidateRect(h, NULL, FALSE);
                                    return 0;
                                }
                                gThemePreviewBackup = -1; gSetDrop = 0; gSetDropHover = -1;
                                gThemeSubGroup = -1; gThemeSubHover = -1;
                                applyTheme(h, grp.ids[0], true);
                                saveSettings();
                            }
                            else if (gSetDrop == 2)
                            {
                                gSet.keymap = dh.second;
                                gSetDrop = 0; gSetDropHover = -1;
                                saveSettings();
                            }
                            else
                            {
                                const auto &fl = (gSetDrop == 3) ? gUiFonts : gCodeFonts;
                                if (dh.second >= 0 && dh.second < (int)fl.size())
                                {
                                    if (gSetDrop == 3) gSet.uiFont = fl[dh.second];
                                    else if (gSetDrop == 4) { gSet.codeFont = fl[dh.second]; gVisValid = false; gEdVer++; }
                                    else gSet.termFont = fl[dh.second];
                                    rebuildFonts();
                                    saveSettings();
                                }
                                gFontPreviewBackup.clear();
                                gSetDrop = 0; gSetDropHover = -1;
                            }
                            InvalidateRect(h, NULL, FALSE);
                            return 0;
                        }
                    }
                    return 0;
                }
                cancelSettingsDrop(h);
                InvalidateRect(h, NULL, FALSE);
                return 0;
            }
            if (!PtInRect(&gSetPanelRc, pt))
            {
                cancelSettingsDrop(h);
                commitSettingsEdits();
                gSettingsOpen = false; InvalidateRect(h, NULL, FALSE); return 0;
            }
            for (const auto &hit : gSetHits)
            {
                if (PtInRect(&hit.first, pt))
                {
                    if (hit.second >= 40 && hit.second <= 44)
                    {
                        commitSettingsEdits();
                        int want = (hit.second - 40) + 1;
                        if (gSetDrop == want) cancelSettingsDrop(h);
                        else
                        {
                            cancelSettingsDrop(h);
                            gSetDrop = want; gSetDropHover = -1;
                            if (want == 1)
                            {
                                gThemePreviewBackup = gThemeIdx;
                                int cg = themeGroupOf(gThemeIdx);
                                gThemeSubGroup = (THEME_GROUPS[cg].count > 1) ? cg : -1;
                                gThemeSubHover = -1;
                            }
                            else if (want >= 3 && want <= 5)
                            {
                                gFontPreviewBackup = (want == 3) ? gSet.uiFont : ((want == 4) ? gSet.codeFont : gSet.termFont);
                            }
                        }
                        InvalidateRect(h, NULL, FALSE);
                        return 0;
                    }
                    if (hit.second == 31 || hit.second == 33)
                    {
                        commitSettingsEdits();
                        gSetSliderDrag = hit.second;
                        const RECT &tr = gSliderRc[hit.second == 31 ? 0 : 1];
                        int padK = dpx(6);
                        double frac = std::clamp((double)(mx - (tr.left + padK)) / std::max(1, (int)(tr.right - tr.left) - padK * 2), 0.0, 1.0);
                        int val = std::clamp((int)lround(frac * 40.0) * 5, 0, 200);
                        if (hit.second == 31) gSet.haloUiPct = val;
                        else gSet.haloCodePct = val;
                        SetCapture(h);
                        InvalidateRect(h, NULL, FALSE);
                        return 0;
                    }
                    if (hit.second == 12) { if (gFlagsEditing) { gSet.compFlags = gFlagsEditBuf; gFlagsEditing = false; saveSettings(); } if (!gCompEditing) { gCompEditing = true; gCompEditBuf = gSet.compiler; } syncInCursor(4, gCompEditBuf, true); InvalidateRect(h, NULL, FALSE); return 0; }
                    if (hit.second == 32) { if (gCompEditing) { gSet.compiler = gCompEditBuf; gCompilerPath = resolveCompilerPath(gSet.compiler); gCompEditing = false; saveSettings(); } if (!gFlagsEditing) { gFlagsEditing = true; gFlagsEditBuf = gSet.compFlags; } syncInCursor(9, gFlagsEditBuf, true); InvalidateRect(h, NULL, FALSE); return 0; }
                    commitSettingsEdits();
                    if (hit.second == 13) { gSet.wordWrap = !gSet.wordWrap; gVisValid = false; }
                    else if (hit.second == 14) { if (!isSynthwaveTheme()) gSet.haloMode = !gSet.haloMode; }
                    else if (hit.second == 15) gSet.haloNoise = !gSet.haloNoise;
                    else if (hit.second == 16) { gSet.themeLayout = !gSet.themeLayout; gEdVer++; }
                    else if (hit.second == 2) { gFontPt = std::max(8, gFontPt - 1); rebuildFonts(); gVisValid = false; }
                    else if (hit.second == 3) { gFontPt = std::min(32, gFontPt + 1); rebuildFonts(); gVisValid = false; }
                    else if (hit.second == 4) gSet.tabSize = (gSet.tabSize == 4) ? 2 : 4;
                    else if (hit.second == 9) { gSet.lineHeightPct = std::max(150, gSet.lineHeightPct - 5); rebuildFonts(); gVisValid = false; }
                    else if (hit.second == 11) { gSet.lineHeightPct = std::min(200, gSet.lineHeightPct + 5); rebuildFonts(); gVisValid = false; }
                    else if (hit.second == 10) gSet.caretStyle = (gSet.caretStyle + 1) % 3;
                    else if (hit.second == 5) gSet.autoClose = !gSet.autoClose;
                    else if (hit.second == 6) gSet.lineHl = !gSet.lineHl;
                    else if (hit.second == 7) gSet.indentGuides = !gSet.indentGuides;
                    else if (hit.second == 8) gSet.bracketMatch = !gSet.bracketMatch;
                    saveSettings();
                    InvalidateRect(h, NULL, FALSE);
                    return 0;
                }
            }
            return 0;
        }
        // Explorer header buttons, scrollbar, edge resize, header dock-drag, and row clicks
        if (gExpOpen && !gExpRoot.empty())
        {
            for (int b = 0; b < 3; b++)
            {
                if (PtInRect(&gExpBtns[b], pt))
                {
                    if (b == 0) startExpCreatePrompt(1);
                    else if (b == 1) startExpCreatePrompt(2);
                    else { gExpPromptMode = (gExpPromptMode == 4) ? 0 : 4; gExpPromptBuf.clear(); gExpSearchRes.clear(); if (gExpPromptMode == 4) syncInCursor(3, gExpPromptBuf, true); }
                    InvalidateRect(h, NULL, FALSE);
                    return 0;
                }
            }
            if (PtInRect(&gExpSbTrack, pt))
            {
                gExpSbDrag = true; gSbGrabY = my; gSbGrabScroll = gExpScroll;
                if (!PtInRect(&gExpSbThumb, pt))
                {
                    const auto &list = expActiveList();
                    int y0 = gExpSbTrack.top, th = std::max(1, (int)(gExpSbTrack.bottom - y0));
                    int vis = std::max(1, th / dpx(24));
                    double frac = std::clamp((double)(my - y0) / th, 0.0, 1.0);
                    gExpScroll = (int)(frac * std::max(0, (int)list.size() - vis));
                    gExpScrollAnim = (double)gExpScroll;
                    gSbGrabScroll = gExpScroll;
                }
                SetCapture(h); InvalidateRect(h, NULL, FALSE); return 0;
            }
            int sepX = (gSet.expSide == 1) ? gExpRect.left : gExpRect.right;
            if (my >= topBarH() && abs(mx - sepX) <= dpx(6))
            {
                gExpResizing = true;
                SetCapture(h);
                return 0;
            }
            if (PtInRect(&gExpHeadRect, pt))
            {
                gExpDockDrag = true; gExpDockActive = false;
                gExpDockStartX = mx; gExpDockPreview = gSet.expSide;
                SetCapture(h);
                return 0;
            }
            if (PtInRect(&gExpRect, pt))
            {
                gExpFocus = true; gSecFocus = 0;
                int rowH = dpx(24), y0 = expListTop();
                const auto &list = expActiveList();
                if (my >= y0)
                {
                    int idx = (int)floor(gExpScrollAnim + (double)(my - y0) / rowH);
                    if (idx >= 0 && idx < (int)list.size())
                    {
                        bool ctrlM = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
                        bool shiftM = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
                        std::wstring k = expKey(list[idx].path);
                        int startMin = (gExpPromptMode == 4) ? 0 : 1;
                        int ancIdx = expFindIdxByKey(list, gExpAnchorPath);
                        if (ctrlM && shiftM && ancIdx >= 0)
                        {
                            // Smart Ctrl+Shift+Click: add range if anchor is selected (or none), else remove range.
                            int lo = std::min(ancIdx, idx), hi = std::max(ancIdx, idx);
                            if (lo != hi && lo < startMin) lo = startMin;
                            bool addMode = gExpSelSet.empty() || isExpSelected(list[ancIdx].path);
                            for (int ri = lo; ri <= hi; ri++)
                            {
                                std::wstring rk = expKey(list[ri].path);
                                if (addMode) gExpSelSet.insert(rk);
                                else gExpSelSet.erase(rk);
                            }
                            gExpSelIdx = idx;
                        }
                        else if (shiftM && ancIdx >= 0)
                        {
                            gExpSelSet.clear();
                            int lo = std::min(ancIdx, idx), hi = std::max(ancIdx, idx);
                            if (lo != hi && lo < startMin) lo = startMin;
                            for (int ri = lo; ri <= hi; ri++) gExpSelSet.insert(expKey(list[ri].path));
                            gExpSelIdx = idx;
                        }
                        else if (ctrlM)
                        {
                            if (gExpSelSet.count(k)) gExpSelSet.erase(k);
                            else gExpSelSet.insert(k);
                            gExpSelIdx = idx; gExpAnchorPath = k;
                        }
                        else if (gExpPromptMode == 4)
                        {
                            gExpSelSet.clear(); gExpSelSet.insert(k); gExpSelIdx = idx; gExpAnchorPath = k;
                            loadFileByPath(list[idx].path); gExpFocus = true;
                        }
                        else
                        {
                            DWORD tk = GetTickCount();
                            bool isDbl = (!gExpLastClickPath.empty() && gExpLastClickPath == k && (tk - gExpLastClickTick) < GetDoubleClickTime());
                            gExpSelSet.clear(); gExpSelSet.insert(k); gExpSelIdx = idx; gExpAnchorPath = k;
                            if (list[idx].dir)
                            {
                                gExpLastClickPath.clear(); gExpLastClickTick = 0;
                                toggleExpFolder(idx);
                            }
                            else if (isDbl && fileExtLower(list[idx].path) == L"exe")
                            {
                                gExpLastClickPath.clear(); gExpLastClickTick = 0;
                                INT_PTR sr = (INT_PTR)ShellExecuteW(h, L"open", list[idx].path.c_str(), NULL, dirOfPath(list[idx].path).c_str(), SW_SHOWNORMAL);
                                if (sr <= 32) showAppModal(L"Could not launch executable:\r\n" + list[idx].path, L"CatPP", MB_OK | MB_ICONERROR);
                            }
                            else
                            {
                                gExpLastClickPath = k; gExpLastClickTick = tk;
                                loadFileByPath(list[idx].path); gExpFocus = true;
                            }
                        }
                        InvalidateRect(h, NULL, FALSE);
                    }
                    else { clearExpSel(); InvalidateRect(h, NULL, FALSE); }
                }
                return 0;
            }
        }
        gExpFocus = false;
        // Secondary panel resize edge, tab/close clicks, header drag-to-dock, body focus
        if (gSecOpen && gSecRect.right > gSecRect.left && gSecRect.bottom > gSecRect.top)
        {
            bool onEdge = (gSet.secDock == 0 && abs(my - gSecRect.top) <= dpx(6) && mx >= gSecRect.left && mx <= gSecRect.right) ||
                          (gSet.secDock == 1 && abs(my - gSecRect.bottom) <= dpx(6) && mx >= gSecRect.left && mx <= gSecRect.right) ||
                          (gSet.secDock == 2 && abs(mx - gSecRect.right) <= dpx(6) && my >= gSecRect.top && my <= gSecRect.bottom) ||
                          (gSet.secDock == 3 && abs(mx - gSecRect.left) <= dpx(6) && my >= gSecRect.top && my <= gSecRect.bottom);
            if (onEdge) { gSecResizing = true; SetCapture(h); return 0; }
            if (PtInRect(&gSecCloseRc, pt)) { gSecOpen = false; gSecFocus = 0; InvalidateRect(h, NULL, FALSE); return 0; }
            if (gSecTab == 1 && PtInRect(&gSecShellRc, pt))
            {
                gTermShells = detectShells();
                if (!gTermShells.empty())
                {
                    gCtxOpen = 3; gCtxX = gSecShellRc.left; gCtxY = gSecShellRc.bottom + dpx(4); gCtxHover = -1;
                }
                InvalidateRect(h, NULL, FALSE); return 0;
            }
            if (gSecTab == 1)
            {
                for (int ti = 0; ti < (int)gTermTabs.size() && ti < kMaxTermTabs; ti++)
                {
                    if (gTermTabCloseRc[ti].right > gTermTabCloseRc[ti].left && PtInRect(&gTermTabCloseRc[ti], pt))
                    { closeTermTab(ti); gSecRowMap.clear(); gSecInpSrcIdx = -1; gSecPromptLen = 0; gSecInpCopy.clear(); gSecVer++; InvalidateRect(h, NULL, FALSE); return 0; }
                    if (PtInRect(&gTermTabRc[ti], pt))
                    { gTermIdx = ti; gSecFocus = 2; gSecRowMap.clear(); gSecInpSrcIdx = -1; gSecPromptLen = 0; gSecInpCopy.clear(); gSecVer++; startTerminal(curTerm()); InvalidateRect(h, NULL, FALSE); return 0; }
                }
                if (gTermAddRc.right > gTermAddRc.left && PtInRect(&gTermAddRc, pt))
                { addTermTab(); gSecFocus = 2; gSecRowMap.clear(); gSecInpSrcIdx = -1; gSecPromptLen = 0; gSecInpCopy.clear(); gSecVer++; InvalidateRect(h, NULL, FALSE); return 0; }
            }
            for (int ti = 0; ti < 2; ti++)
                if (PtInRect(&gSecTabRc[ti], pt)) { gSecTab = ti; gSecFocus = ti + 1; gSecRowMap.clear(); gSecInpSrcIdx = -1; gSecPromptLen = 0; gSecInpCopy.clear(); gSecVer++; if (ti == 1) startTerminal(curTerm()); InvalidateRect(h, NULL, FALSE); return 0; }
            if (PtInRect(&gSecHeadRect, pt))
            {
                gSecDockDrag = true; gSecDockActive = false;
                gSecDockStartX = mx; gSecDockStartY = my; gSecDockPreview = gSet.secDock;
                SetCapture(h); return 0;
            }
            if (PtInRect(&gSecRect, pt))
            {
                gSecFocus = gSecTab + 1;
                bool inRail = (gSecTab == 1 && gTermRailRc.right > gTermRailRc.left && PtInRect(&gTermRailRc, pt));
                if (!inRail && my >= gSecHeadRect.bottom && my < gSecRect.bottom && mx >= gSecRect.left && mx < gSecRect.right)
                {
                    ConsoleSel &sel = (gSecTab == 1) ? curTerm().sel : gOutSel;
                    gSecDownX = mx; gSecDownY = my;
                    sel.anc = sel.cur = consoleHitTest(mx, my);
                    sel.dragging = true; sel.active = false;
                    SetCapture(h);
                }
                InvalidateRect(h, NULL, FALSE); return 0;
            }
        }
        gSecFocus = 0;
        if (PtInRect(&gTabBarRc, pt))
        {
            for (const auto &ch : gFileTabCloseHits)
                if (PtInRect(&ch.first, pt)) { closeFileTab(ch.second); return 0; }
            for (const auto &th : gFileTabHits)
                if (PtInRect(&th.first, pt))
                {
                    if (!th.second.empty()) loadFileByPath(th.second);
                    InvalidateRect(h, NULL, FALSE);
                    return 0;
                }
            return 0;
        }
        // Hover-only top-right Code | Preview toggle for Markdown & SVG
        if (hasDocPreview() && gPrevToggleAlpha > 0.05f && PtInRect(&gPrevToggleRc, pt))
        {
            int mid = (gPrevToggleRc.left + gPrevToggleRc.right) / 2;
            gDocPreview = (mx >= mid);
            InvalidateRect(h, NULL, FALSE);
            return 0;
        }
        if (hasDocPreview() && gDocPreview)
        {
            if (isSvgDoc())
            {
                gSvgPanning = true; gSvgGrabX = mx; gSvgGrabY = my;
                gSvgGrabPX = gSvgPanX; gSvgGrabPY = gSvgPanY;
                SetCapture(h);
            }
            else if (PtInRect(&gMdSbTrack, pt))
            {
                gMdSbDrag = true; gSbGrabY = my; gSbGrabScroll = gMdScroll;
                if (!PtInRect(&gMdSbThumb, pt))
                {
                    int th = std::max(1, (int)(gMdSbTrack.bottom - gMdSbTrack.top));
                    double frac = std::clamp((double)(my - gMdSbTrack.top) / th, 0.0, 1.0);
                    gMdScroll = (int)(frac * std::max(0, gMdTotalH - th));
                    gMdScrollAnim = (double)gMdScroll;
                    gSbGrabScroll = gMdScroll;
                }
                SetCapture(h);
            }
            InvalidateRect(h, NULL, FALSE);
            return 0;
        }
        // Floating Canvas | Source pill & pan on .flc1/.flc2/.flc3 canvas
        if (ed.flcType != 0 && !ed.isBinary && PtInRect(&gFlcToggleRc, pt))
        {
            int mid = (gFlcToggleRc.left + gFlcToggleRc.right) / 2;
            gFlcSource = (mx >= mid);
            InvalidateRect(h, NULL, FALSE);
            return 0;
        }
        if (ed.flcType != 0 && !gFlcSource && !ed.isBinary)
        {
            gFlcPanning = true; gFlcGrabX = mx; gFlcGrabY = my;
            gFlcGrabPX = gFlcPanX; gFlcGrabPY = gFlcPanY;
            SetCapture(h);
            return 0;
        }
        // Editor scrollbar track / thumb drag
        if (!ed.isBinary && PtInRect(&gEdSbTrack, pt))
        {
            gEdSbDrag = true; gSbGrabY = my; gSbGrabScroll = ed.targetScrollY;
            if (!PtInRect(&gEdSbThumb, pt))
            {
                int vh = std::max(1, (int)(gEdSbTrack.bottom - gEdSbTrack.top));
                double maxY = editorMaxScrollY(vh);
                double frac = std::clamp((double)(my - gEdSbTrack.top) / vh, 0.0, 1.0);
                ed.scrollY = ed.targetScrollY = frac * maxY;
                gSbGrabScroll = ed.targetScrollY;
            }
            SetCapture(h); InvalidateRect(h, NULL, FALSE); return 0;
        }
        if (ed.isBinary) return 0;
        {
            RECT crF{}; GetClientRect(h, &crF);
            RECT erF = edRect(crF.right, crF.bottom);
            HDC fdc = GetDC(h);
            int gwF = fdc ? gutterWidth(fdc) : dpx(48);
            if (fdc) ReleaseDC(h, fdc);
            if (mx >= erF.left + gwF - dpx(20) && mx < erF.left + gwF && my >= erF.top && my < erF.bottom)
            {
                ensureVisRows(wrapColsFor(erF, gwF));
                if (!gVisRows.empty())
                {
                    int vi = std::clamp((int)floor((my - erF.top + ed.scrollY) / gLineH), 0, (int)gVisRows.size() - 1);
                    if (gVisRows[vi].col0 == 0)
                    {
                        int lnIdx = gVisRows[vi].line;
                        int fe = foldEndLine(lnIdx);
                        if (fe > lnIdx)
                        {
                            if (!gFoldedLines.erase(lnIdx)) gFoldedLines.insert(lnIdx);
                            gFoldVer++; gVisValid = false;
                            if (ed.cur.row > lnIdx && ed.cur.row <= fe) ed.cur = ed.anc = {lnIdx, 0};
                            InvalidateRect(h, NULL, FALSE);
                            return 0;
                        }
                    }
                }
            }
        }
        Pos p = hitTest(mx, my);
        ed.cur = p;
        if (!(GetKeyState(VK_SHIFT) & 0x8000)) ed.anc = p;
        ed.dragging = true;
        ed.acOpen = false;
        SetCapture(h);
        InvalidateRect(h, NULL, FALSE);
        return 0;
    }
    case WM_LBUTTONDBLCLK:
    {
        int mx = GET_X_LPARAM(l), my = GET_Y_LPARAM(l);
        // Forward rapid clicks on Settings, menus, topbar, Explorer, or picker so double-click open stays responsive.
        if (gPickOpen || gSettingsOpen || gStartOpen || gInst.open || gMenuOpen >= 0 || my < topBarH() ||
            (gExpOpen && !gExpRoot.empty() && PtInRect(&gExpRect, POINT{mx, my})))
            return WndProc(h, WM_LBUTTONDOWN, w, l);
        if (ed.isBinary || gShortcutsOpen || gProjSetOpen || gQuickOpen || gCtxOpen != 0 ||
            (gFindOpen && (PtInRect(&gFindInputRc, POINT{mx, my}) || (gReplaceOpen && (PtInRect(&gReplaceInputRc, POINT{mx, my}) || PtInRect(&gReplaceBtnRc, POINT{mx, my}) || PtInRect(&gReplaceAllBtnRc, POINT{mx, my}))))) ||
            (gSecOpen && PtInRect(&gSecRect, POINT{mx, my})) ||
            (ed.flcType != 0 && !gFlcSource) || (hasDocPreview() && gDocPreview))
            return 0;
        Pos p = hitTest(mx, my);
        const std::wstring &ln = ed.lines[p.row];
        int a = p.col, b = p.col;
        while (a > 0 && (iswalnum(ln[a - 1]) || ln[a - 1] == L'_')) a--;
        while (b < (int)ln.size() && (iswalnum(ln[b]) || ln[b] == L'_')) b++;
        ed.anc = {p.row, a}; ed.cur = {p.row, b};
        InvalidateRect(h, NULL, FALSE);
        return 0;
    }
    case WM_MOUSEMOVE:
    {
        if (!gMouseTrack)
        {
            TRACKMOUSEEVENT tme{sizeof(tme), TME_LEAVE, h, 0};
            if (TrackMouseEvent(&tme)) gMouseTrack = true;
        }
        int mx = GET_X_LPARAM(l), my = GET_Y_LPARAM(l);
        if (gSetSliderDrag == 31 || gSetSliderDrag == 33)
        {
            const RECT &tr = gSliderRc[gSetSliderDrag == 31 ? 0 : 1];
            int padK = dpx(6);
            double frac = std::clamp((double)(mx - (tr.left + padK)) / std::max(1, (int)(tr.right - tr.left) - padK * 2), 0.0, 1.0);
            int val = std::clamp((int)lround(frac * 40.0) * 5, 0, 200);
            int &tgt = (gSetSliderDrag == 31) ? gSet.haloUiPct : gSet.haloCodePct;
            if (tgt != val) { tgt = val; InvalidateRect(h, NULL, FALSE); }
            return 0;
        }
        if (gSvgPanning)
        {
            gSvgPanX = gSvgGrabPX + (float)(mx - gSvgGrabX);
            gSvgPanY = gSvgGrabPY + (float)(my - gSvgGrabY);
            InvalidateRect(h, NULL, FALSE); return 0;
        }
        if (gMdSbDrag)
        {
            int trackH = std::max(1, (int)(gMdSbTrack.bottom - gMdSbTrack.top));
            int thH = std::max(1, (int)(gMdSbThumb.bottom - gMdSbThumb.top));
            int maxS = std::max(0, gMdTotalH - trackH);
            double ns = gSbGrabScroll + (double)(my - gSbGrabY) * maxS / std::max(1, trackH - thH);
            gMdScroll = std::clamp((int)lround(ns), 0, maxS);
            gMdScrollAnim = (double)gMdScroll;
            InvalidateRect(h, NULL, FALSE); return 0;
        }
        if (gFlcPanning)
        {
            gFlcPanX = gFlcGrabPX + (float)(mx - gFlcGrabX);
            gFlcPanY = gFlcGrabPY + (float)(my - gFlcGrabY);
            InvalidateRect(h, NULL, FALSE); return 0;
        }
        if (gEdSbDrag)
        {
            int vh = std::max(1, (int)(gEdSbTrack.bottom - gEdSbTrack.top));
            int thH = std::max(1, (int)(gEdSbThumb.bottom - gEdSbThumb.top));
            double maxY = editorMaxScrollY(vh);
            double prevSY = ed.scrollY;
            double ny = gSbGrabScroll + (double)(my - gSbGrabY) * maxY / std::max(1, vh - thH);
            ed.scrollY = ed.targetScrollY = std::max(0.0, std::min(maxY, ny));
            float dsy = (float)((int)lround(ed.scrollY) - (int)lround(prevSY));
            if (dsy != 0.0f && gCaretLeadY >= 0.0f) { gCaretLeadY -= dsy; gCaretTrailY -= dsy; gCaretTY -= dsy; }
            InvalidateRect(h, NULL, FALSE); return 0;
        }
        if (gExpSbDrag)
        {
            const auto &list = expActiveList();
            int trackH = std::max(1, (int)(gExpSbTrack.bottom - gExpSbTrack.top));
            int thH = std::max(1, (int)(gExpSbThumb.bottom - gExpSbThumb.top));
            int vis = std::max(1, trackH / dpx(24));
            int maxS = std::max(0, (int)list.size() - vis);
            double ns = gSbGrabScroll + (double)(my - gSbGrabY) * maxS / std::max(1, trackH - thH);
            gExpScroll = std::max(0, std::min(maxS, (int)lround(ns)));
            gExpScrollAnim = (double)gExpScroll;
            InvalidateRect(h, NULL, FALSE); return 0;
        }
        if (gSecResizing)
        {
            RECT cr{}; GetClientRect(h, &cr);
            int b = IsZoomed(h) ? 0 : 1, sw = expWpx();
            if (gSet.secDock == 0) gSet.secH = std::clamp(MulDiv(cr.bottom - b - my, 96, gDpi), 90, 520);
            else if (gSet.secDock == 1) gSet.secH = std::clamp(MulDiv(my - topBarH(), 96, gDpi), 90, 520);
            else if (gSet.secDock == 2) gSet.secW = std::clamp(MulDiv(mx - (gSet.expSide == 0 ? b + sw : b), 96, gDpi), 180, 720);
            else gSet.secW = std::clamp(MulDiv((gSet.expSide == 1 ? cr.right - b - sw : cr.right - b) - mx, 96, gDpi), 180, 720);
            gVisValid = false; InvalidateRect(h, NULL, FALSE); return 0;
        }
        if (gSecDockDrag)
        {
            RECT cr{}; GetClientRect(h, &cr);
            if (!gSecDockActive && hypot(mx - gSecDockStartX, my - gSecDockStartY) > dpx(14)) gSecDockActive = true;
            if (gSecDockActive)
            {
                int b = IsZoomed(h) ? 0 : 1;
                int sx = (gSet.expSide == 0) ? (b + expWpx()) : b;
                int ex = (gSet.expSide == 1) ? (cr.right - b - expWpx()) : (cr.right - b);
                double fx = (double)(mx - sx) / std::max(1, ex - sx);
                double fy = (double)(my - topBarH()) / std::max(1, (int)(cr.bottom - b - topBarH()));
                double dB = 1.0 - fy, dT = fy, dL = fx, dR = 1.0 - fx;
                double mn = std::min(std::min(dB, dT), std::min(dL, dR));
                gSecDockPreview = (mn == dB) ? 0 : (mn == dT ? 1 : (mn == dL ? 2 : 3));
                InvalidateRect(h, NULL, FALSE);
            }
            return 0;
        }
        if (gExpResizing)
        {
            RECT cr{}; GetClientRect(h, &cr);
            int nw = (gSet.expSide == 1) ? (cr.right - mx) : mx;
            gSet.expW = std::clamp(MulDiv(nw, 96, gDpi), 140, 480);
            InvalidateRect(h, NULL, FALSE);
            return 0;
        }
        if (gExpDockDrag)
        {
            RECT cr{}; GetClientRect(h, &cr);
            if (!gExpDockActive && abs(mx - gExpDockStartX) > dpx(14)) gExpDockActive = true;
            if (gExpDockActive) { gExpDockPreview = (mx < cr.right / 2) ? 0 : 1; InvalidateRect(h, NULL, FALSE); }
            return 0;
        }
        if ((gSecTab == 1 && !gTermTabs.empty() && curTerm().sel.dragging) || (gSecTab == 0 && gOutSel.dragging))
        {
            ConsoleSel &sel = (gSecTab == 1) ? curTerm().sel : gOutSel;
            double &sc = (gSecTab == 1) ? curTerm().scroll : gOutScroll;
            bool &follow = (gSecTab == 1) ? curTerm().followBottom : gOutFollowBottom;
            int vis = std::max(1, (gSecBodyBot - gSecBodyTop) / std::max(1, gSecLineH));
            int maxS = std::max(0, (int)gSecRowMap.size() - vis);
            if (my < gSecBodyTop) { sc = std::max(0.0, sc - 1.0); follow = (sc >= maxS - 0.01); }
            else if (my >= gSecBodyBot) { sc = std::min((double)maxS, sc + 1.0); follow = (sc >= maxS - 0.01); }
            sel.cur = consoleHitTest(mx, my);
            sel.active = !(sel.anc == sel.cur);
            InvalidateRect(h, NULL, FALSE);
            return 0;
        }
        if (ed.dragging)
        {
            ed.cur = hitTest(mx, my);
            ensureCursorVisible();
            InvalidateRect(h, NULL, FALSE);
            return 0;
        }
        int nh = -1, nsh = -1, nmh = -1, neh = -1, nbh = -1, nch = -1, nsb = 0, nsec = -1, npkh = -1, npkb = -1;
        POINT pt{mx, my};
        if (gCtxOpen != 0)
        {
            for (size_t i = 0; i < gCtxHits.size(); i++)
                if (PtInRect(&gCtxHits[i].first, pt)) { nch = (int)i; break; }
        }
        else if (gInst.open)
        {
            if (my < topBarH())
                for (int i = 0; i < 3; i++) if (PtInRect(&gTopBtns[i], pt)) { nh = i; break; }
            int nih = -1;
            for (const auto &ih : gInst.hits) if (PtInRect(&ih.first, pt)) { nih = ih.second; break; }
            if (nih != gInst.hover) { gInst.hover = nih; InvalidateRect(h, NULL, FALSE); }
            if (nh != gTopHover || gSlnPillHover) { gTopHover = nh; gSlnPillHover = false; InvalidateRect(h, NULL, FALSE); }
            return 0;
        }
        else if (gStartOpen)
        {
            if (my < topBarH())
                for (int i = 0; i < 3; i++) if (PtInRect(&gTopBtns[i], pt)) { nh = i; break; }
            if (gStartGlVerDrop)
            {
                int ndh = -1;
                for (const auto &dh : gStartDropHits) if (PtInRect(&dh.first, pt)) { ndh = dh.second; break; }
                if (ndh != gStartGlVerHover) { gStartGlVerHover = ndh; InvalidateRect(h, NULL, FALSE); }
            }
            else
            {
                int nhs = -1;
                for (const auto &sh : gStartHits) if (PtInRect(&sh.first, pt)) { nhs = sh.second; break; }
                if (nhs != gStartHover) { gStartHover = nhs; InvalidateRect(h, NULL, FALSE); }
            }
            if (nh != gTopHover || gSlnPillHover) { gTopHover = nh; gSlnPillHover = false; InvalidateRect(h, NULL, FALSE); }
            return 0;
        }
        else if (my < topBarH())
        {
            for (int i = 0; i < 8; i++) if (PtInRect(&gTopBtns[i], pt)) { nh = i; break; }
            bool sph = (gSln.active && gSlnPillRc.right > gSlnPillRc.left && PtInRect(&gSlnPillRc, pt));
            if (sph != gSlnPillHover) { gSlnPillHover = sph; InvalidateRect(h, NULL, FALSE); }
            if (gMenuOpen >= 0 && nh >= 5 && nh <= 7 && (nh - 5) != gMenuOpen)
            {
                gMenuOpen = nh - 5;
                nmh = -1;
                InvalidateRect(h, NULL, FALSE);
            }
        }
        else if (gPickOpen)
        {
            if (gPickPinDragIdx >= 0)
            {
                if (!gPickPinDragging && abs(mx - gPickPinDragStartX) > dpx(6)) gPickPinDragging = true;
                if (gPickPinDragging)
                {
                    int nPills = (int)gPickQuickPaths.size();
                    int nd = nPills;
                    for (const auto &ph : gPickHits)
                    {
                        if (ph.second >= 100 && ph.second < 100 + nPills)
                        {
                            int mid = (ph.first.left + ph.first.right) / 2;
                            if (mx < mid) { nd = ph.second - 100; break; }
                        }
                    }
                    if (nd != gPickPinDropIdx) { gPickPinDropIdx = nd; InvalidateRect(h, NULL, FALSE); }
                }
                return 0;
            }
            if (gSlnPillHover) { gSlnPillHover = false; InvalidateRect(h, NULL, FALSE); }
            if (PtInRect(&gPickRc, pt))
            {
                for (const auto &ph : gPickHits) if (PtInRect(&ph.first, pt)) { npkb = ph.second; break; }
                if (PtInRect(&gPickListRc, pt) && my >= gPickListRc.top + dpx(4))
                {
                    int idx = gPickScroll + (my - (gPickListRc.top + dpx(4))) / dpx(24);
                    if (idx >= 0 && idx < (int)gPickList.size()) npkh = idx;
                }
            }
        }
        else if (gProjSetOpen)
        {
            int nph = -1;
            for (const auto &ph : gProjSetHits) if (PtInRect(&ph.first, pt)) { nph = ph.second; break; }
            if (nph != gProjSetHover) { gProjSetHover = nph; InvalidateRect(h, NULL, FALSE); }
            return 0;
        }
        else if (gQuickOpen || gShortcutsOpen) {}
        else if (gMenuOpen >= 0)
        {
            for (size_t i = 0; i < gMenuHits.size(); i++)
                if (PtInRect(&gMenuHits[i].first, pt)) { nmh = (int)i; break; }
        }
        else if (gSettingsOpen)
        {
            if (gSetDrop != 0)
            {
                int ndh = -1, nvh = -1;
                if (gSetDrop == 1 && gThemeSubGroup >= 0 && PtInRect(&gThemeSubRc, pt))
                {
                    for (size_t i = 0; i < gThemeSubHits.size(); i++)
                        if (PtInRect(&gThemeSubHits[i].first, pt)) { nvh = (int)i; break; }
                    if (nvh != gThemeSubHover)
                    {
                        gThemeSubHover = nvh;
                        if (nvh >= 0) applyTheme(h, gThemeSubHits[nvh].second, false);
                        InvalidateRect(h, NULL, FALSE);
                    }
                    return 0;
                }
                if (PtInRect(&gSetDropRc, pt))
                {
                    for (size_t i = 0; i < gSetDropHits.size(); i++)
                        if (PtInRect(&gSetDropHits[i].first, pt)) { ndh = (int)i; break; }
                }
                if (ndh != gSetDropHover || nvh != gThemeSubHover)
                {
                    gSetDropHover = ndh; gThemeSubHover = nvh;
                    if (gSetDrop == 1 && ndh >= 0 && ndh < kNumThemeGroups)
                    {
                        const auto &grp = THEME_GROUPS[ndh];
                        if (grp.count > 1)
                        {
                            gThemeSubGroup = ndh;
                            int prev = grp.ids[0];
                            for (int k = 0; k < grp.count; k++) if (grp.ids[k] == gThemePreviewBackup) prev = grp.ids[k];
                            applyTheme(h, prev, false);
                        }
                        else
                        {
                            gThemeSubGroup = -1;
                            applyTheme(h, grp.ids[0], false);
                        }
                    }
                    else if (gSetDrop >= 3 && gSetDrop <= 5 && !gFontPreviewBackup.empty())
                    {
                        const auto &fl = (gSetDrop == 3) ? gUiFonts : gCodeFonts;
                        std::wstring &dst = (gSetDrop == 3) ? gSet.uiFont : ((gSetDrop == 4) ? gSet.codeFont : gSet.termFont);
                        std::wstring wantF = (ndh >= 0 && ndh < (int)fl.size()) ? fl[ndh] : gFontPreviewBackup;
                        if (dst != wantF) { dst = wantF; rebuildFonts(); if (gSetDrop == 4) { gVisValid = false; gEdVer++; } }
                    }
                    InvalidateRect(h, NULL, FALSE);
                }
                return 0;
            }
            for (const auto &hit : gSetHits) if (PtInRect(&hit.first, pt)) { nsh = hit.second; break; }
        }
        else if (gSecOpen && PtInRect(&gSecRect, pt) && (PtInRect(&gSecHeadRect, pt) || (gSecTab == 1 && PtInRect(&gTermRailRc, pt))))
        {
            if (PtInRect(&gSecCloseRc, pt)) nsec = 2;
            else if (gSecTab == 1 && PtInRect(&gSecShellRc, pt)) nsec = 3;
            else if (gSecTab == 1 && gTermAddRc.right > gTermAddRc.left && PtInRect(&gTermAddRc, pt)) nsec = 4;
            else
            {
                if (gSecTab == 1)
                {
                    for (int ti = 0; ti < (int)gTermTabs.size() && ti < kMaxTermTabs && nsec < 0; ti++)
                    {
                        if (gTermTabCloseRc[ti].right > gTermTabCloseRc[ti].left && PtInRect(&gTermTabCloseRc[ti], pt)) nsec = 20 + ti;
                        else if (PtInRect(&gTermTabRc[ti], pt)) nsec = 10 + ti;
                    }
                }
                if (nsec < 0) for (int ti = 0; ti < 2; ti++) if (PtInRect(&gSecTabRc[ti], pt)) { nsec = ti; break; }
            }
        }
        else if (gExpOpen && !gExpRoot.empty() && PtInRect(&gExpRect, pt))
        {
            for (int b = 0; b < 3; b++) if (PtInRect(&gExpBtns[b], pt)) { nbh = b; break; }
            if (PtInRect(&gExpSbTrack, pt)) nsb = 2;
            int y0 = expListTop();
            if (nbh < 0 && nsb == 0 && my >= y0)
            {
                const auto &list = expActiveList();
                int idx = (int)floor(gExpScrollAnim + (double)(my - y0) / dpx(24));
                if (idx >= 0 && idx < (int)list.size()) neh = idx;
            }
        }
        else if (PtInRect(&gTabBarRc, pt))
        {
            int nfh = -1, nfch = -1;
            for (size_t i = 0; i < gFileTabHits.size(); i++)
                if (PtInRect(&gFileTabHits[i].first, pt)) { nfh = (int)i; break; }
            for (size_t i = 0; i < gFileTabCloseHits.size(); i++)
                if (PtInRect(&gFileTabCloseHits[i].first, pt)) { nfch = (int)i; break; }
            if (nfh != gFileTabHover || nfch != gFileTabCloseHover)
            { gFileTabHover = nfh; gFileTabCloseHover = nfch; InvalidateRect(h, &gTabBarRc, FALSE); }
        }
        else if (PtInRect(&gMdSbTrack, pt)) nsb = 3;
        else if (PtInRect(&gEdSbTrack, pt)) nsb = 1;
        {
            bool overlayOpen = (gQuickOpen || gShortcutsOpen || gProjSetOpen || gMenuOpen >= 0 || gSettingsOpen || gPickOpen || gStartOpen || gInst.open || gCtxOpen != 0 || gModal.active);
            if (overlayOpen)
                gEdSbNear = gExpSbNear = gMdSbNear = false;
            else
            {
                int nearPad = dpx(32);
                RECT edNear = {gEdSbTrack.left - nearPad, gEdSbTrack.top, gEdSbTrack.right, gEdSbTrack.bottom};
                RECT expNear = {gExpSbTrack.left - nearPad, gExpSbTrack.top, gExpSbTrack.right, gExpSbTrack.bottom};
                RECT mdNear = {gMdSbTrack.left - nearPad, gMdSbTrack.top, gMdSbTrack.right, gMdSbTrack.bottom};
                gEdSbNear = (gEdSbTrack.right > gEdSbTrack.left) && PtInRect(&edNear, pt);
                gExpSbNear = (gExpSbTrack.right > gExpSbTrack.left) && PtInRect(&expNear, pt);
                gMdSbNear = (gMdSbTrack.right > gMdSbTrack.left) && PtInRect(&mdNear, pt);
            }
        }
        if (my >= topBarH() && gSlnPillHover) gSlnPillHover = false;
        if (!PtInRect(&gTabBarRc, pt) && (gFileTabHover != -1 || gFileTabCloseHover != -1))
        { gFileTabHover = gFileTabCloseHover = -1; InvalidateRect(h, &gTabBarRc, FALSE); }
        bool nPrevHov = hasDocPreview() && !gSettingsOpen && !gShortcutsOpen && !gPickOpen && !gQuickOpen && !gStartOpen && !gInst.open && gMenuOpen < 0 && gCtxOpen == 0 && PtInRect(&gPrevHotZoneRc, pt);
        if (nPrevHov != gPrevHoverZone) { gPrevHoverZone = nPrevHov; InvalidateRect(h, NULL, FALSE); }
        if (nh != gTopHover || nsh != gSetHover || nmh != gMenuHover || neh != gExpHover || nbh != gExpBtnHover || nch != gCtxHover || nsb != gSbHover || nsec != gSecHover || npkh != gPickHover || npkb != gPickBtnHover)
        {
            gTopHover = nh; gSetHover = nsh; gMenuHover = nmh; gExpHover = neh; gExpBtnHover = nbh; gCtxHover = nch; gSbHover = nsb; gSecHover = nsec; gPickHover = npkh; gPickBtnHover = npkb;
            InvalidateRect(h, NULL, FALSE);
        }
        return 0;
    }
    case WM_MOUSELEAVE:
        gMouseTrack = false;
        if (gTopHover != -1 || gSetHover != -1 || gMenuHover != -1 || gExpHover != -1 || gExpBtnHover != -1 || gCtxHover != -1 || gSbHover != 0 || gSecHover != -1 || gPickHover != -1 || gPickBtnHover != -1 || gStartHover != -1 || gStartGlVerHover != -1 || gInst.hover != -1 || gProjSetHover != -1 || gPrevHoverZone || gSlnPillHover || gFileTabHover != -1 || gFileTabCloseHover != -1 || gEdSbNear || gExpSbNear || gMdSbNear)
        {
            gTopHover = gSetHover = gMenuHover = gExpHover = gExpBtnHover = gCtxHover = gSecHover = gPickHover = gPickBtnHover = gStartHover = gStartGlVerHover = gInst.hover = gProjSetHover = gFileTabHover = gFileTabCloseHover = -1;
            gSbHover = 0; gPrevHoverZone = false; gSlnPillHover = false;
            gEdSbNear = gExpSbNear = gMdSbNear = false;
            InvalidateRect(h, NULL, FALSE);
        }
        return 0;
    case WM_LBUTTONUP:
        if (gPickPinDragIdx >= 0)
        {
            int srcQ = gPickPinDragIdx, dstQ = gPickPinDropIdx;
            bool dragged = gPickPinDragging;
            gPickPinDragIdx = -1; gPickPinDropIdx = -1; gPickPinDragging = false;
            ReleaseCapture();
            if (srcQ < (int)gPickQuickPaths.size())
            {
                if (dragged && dstQ >= 0 && dstQ != srcQ && dstQ != srcQ + 1)
                {
                    auto findPin = [&](const std::wstring &p) -> int {
                        for (size_t i = 0; i < gSet.pinnedDirs.size(); i++)
                            if (_wcsicmp(gSet.pinnedDirs[i].c_str(), p.c_str()) == 0) return (int)i;
                        return -1;
                    };
                    int sIdx = findPin(gPickQuickPaths[srcQ]);
                    if (sIdx >= 0)
                    {
                        std::wstring moved = gSet.pinnedDirs[sIdx];
                        int insIdx = (int)gSet.pinnedDirs.size();
                        if (dstQ < (int)gPickQuickPaths.size())
                        {
                            int dIdx = findPin(gPickQuickPaths[dstQ]);
                            if (dIdx >= 0) insIdx = dIdx;
                        }
                        else if (!gPickQuickPaths.empty())
                        {
                            int lastIdx = findPin(gPickQuickPaths.back());
                            if (lastIdx >= 0) insIdx = lastIdx + 1;
                        }
                        gSet.pinnedDirs.erase(gSet.pinnedDirs.begin() + sIdx);
                        if (sIdx < insIdx) insIdx--;
                        insIdx = std::clamp(insIdx, 0, (int)gSet.pinnedDirs.size());
                        gSet.pinnedDirs.insert(gSet.pinnedDirs.begin() + insIdx, moved);
                        gSet.pinnedSet = true;
                        saveSettings();
                    }
                }
                else if (!dragged)
                {
                    gPickPathEdit = false; gPickFileEdit = false;
                    loadPickerDir(gPickQuickPaths[srcQ]);
                }
            }
            InvalidateRect(h, NULL, FALSE); return 0;
        }
        if (gSetSliderDrag) { gSetSliderDrag = 0; saveSettings(); ReleaseCapture(); InvalidateRect(h, NULL, FALSE); return 0; }
        if (gFlcPanning || gSvgPanning) { gFlcPanning = gSvgPanning = false; ReleaseCapture(); return 0; }
        if (gSecResizing) { gSecResizing = false; saveSettings(); ReleaseCapture(); return 0; }
        if (gSecDockDrag)
        {
            if (gSecDockActive) { gSet.secDock = gSecDockPreview; gVisValid = false; saveSettings(); }
            gSecDockDrag = gSecDockActive = false;
            ReleaseCapture(); InvalidateRect(h, NULL, FALSE); return 0;
        }
        if (gEdSbDrag || gExpSbDrag || gMdSbDrag) { gEdSbDrag = gExpSbDrag = gMdSbDrag = false; ReleaseCapture(); InvalidateRect(h, NULL, FALSE); return 0; }
        if (gExpResizing) { gExpResizing = false; saveSettings(); ReleaseCapture(); return 0; }
        if (gExpDockDrag)
        {
            if (gExpDockActive) { gSet.expSide = gExpDockPreview; saveSettings(); }
            gExpDockDrag = gExpDockActive = false;
            ReleaseCapture(); InvalidateRect(h, NULL, FALSE); return 0;
        }
        if ((gSecTab == 1 && !gTermTabs.empty() && curTerm().sel.dragging) || (gSecTab == 0 && gOutSel.dragging))
        {
            ConsoleSel &sel = (gSecTab == 1) ? curTerm().sel : gOutSel;
            sel.dragging = false;
            ReleaseCapture();
            int mx = GET_X_LPARAM(l), my = GET_Y_LPARAM(l);
            if (sel.anc == sel.cur)
            {
                sel.active = false;
                if (gSecTab == 0 && hypot((double)(mx - gSecDownX), (double)(my - gSecDownY)) <= dpx(4))
                    tryJumpOutputDiag(mx, my);
            }
            InvalidateRect(h, NULL, FALSE);
            return 0;
        }
        if (ed.dragging) { ed.dragging = false; ReleaseCapture(); }
        return 0;
    case WM_MOUSEWHEEL:
    {
        int delta = GET_WHEEL_DELTA_WPARAM(w);
        POINT pt{GET_X_LPARAM(l), GET_Y_LPARAM(l)}; ScreenToClient(h, &pt);
        auto stepWheel = [&](int &acc, int &sc, int maxS) {
            acc += delta;
            int step = acc / 40;
            acc -= step * 40;
            if (step != 0)
            {
                sc = std::clamp(sc - step, 0, maxS);
                InvalidateRect(h, NULL, FALSE);
            }
        };
        if (gInst.open) return 0;
        if (gStartOpen)
        {
            if (gStartPage == 0)
            {
                if (gStartGlVerDrop) { gStartGlVerDrop = false; gStartGlVerHover = -1; InvalidateRect(h, NULL, FALSE); return 0; }
                if (PtInRect(&gStartRc, pt))
                {
                    gStartFormWheelAcc += delta;
                    int step = gStartFormWheelAcc / 40;
                    gStartFormWheelAcc -= step * 40;
                    if (step != 0)
                    {
                        gStartFormScroll = std::clamp(gStartFormScroll - step * dpx(16), 0, gStartFormMaxScroll);
                        InvalidateRect(h, NULL, FALSE);
                    }
                }
            }
            else if (gStartPage == 1 && PtInRect(&gStartListRc, pt))
            {
                int vis = std::max(1, (int)((gStartListRc.bottom - gStartListRc.top - dpx(8)) / dpx(48)));
                stepWheel(gStartWheelAcc, gStartScroll, std::max(0, (int)gRecentProjects.size() - vis));
            }
            return 0;
        }
        if (gQuickOpen)
        {
            if (PtInRect(&gQuickListRc, pt))
            {
                int vis = std::max(1, (int)((gQuickListRc.bottom - gQuickListRc.top - dpx(8)) / dpx(26)));
                stepWheel(gQuickWheelAcc, gQuickScroll, std::max(0, (int)gQuickFiltered.size() - vis));
            }
            return 0;
        }
        if (gPickOpen)
        {
            if (PtInRect(&gPickListRc, pt))
            {
                int vis = std::max(1, (int)((gPickListRc.bottom - gPickListRc.top - dpx(8)) / dpx(24)));
                stepWheel(gPickWheelAcc, gPickScroll, std::max(0, (int)gPickList.size() - vis));
            }
            return 0;
        }
        if (gSettingsOpen || gShortcutsOpen || gProjSetOpen || gMenuOpen >= 0 || gCtxOpen != 0) return 0;
        if ((LOWORD(w) & MK_CONTROL) || (GetKeyState(VK_CONTROL) & 0x8000))
        {
            bool overSec = gSecOpen && PtInRect(&gSecRect, pt);
            zoomApp(h, delta, false, overSec);
            return 0;
        }
        if (PtInRect(&gTabBarRc, pt))
        {
            gFileTabScrollX = std::max(0, gFileTabScrollX - (delta / 120) * dpx(80));
            InvalidateRect(h, &gTabBarRc, FALSE);
            return 0;
        }
        if (gExpOpen && !gExpRoot.empty() && PtInRect(&gExpRect, pt))
        {
            const auto &list = expActiveList();
            int y0 = expListTop();
            int rowH = dpx(24);
            int vis = std::max(1, (int)((gExpRect.bottom - y0) / rowH));
            stepWheel(gExpWheelAcc, gExpScroll, std::max(0, (int)list.size() - vis));
            if (pt.y >= y0)
            {
                int idx = (int)floor(gExpScrollAnim + (double)(pt.y - y0) / rowH);
                int nh = (idx >= 0 && idx < (int)list.size()) ? idx : -1;
                if (nh != gExpHover) { gExpHover = nh; InvalidateRect(h, NULL, FALSE); }
            }
            return 0;
        }
        if (gSecOpen && PtInRect(&gSecRect, pt))
        {
            int vis = std::max(1, (gSecBodyBot - gSecBodyTop) / std::max(1, gSecLineH));
            int maxS = std::max(0, (int)gSecRowMap.size() - vis);
            double &sc = (gSecTab == 1) ? curTerm().scroll : gOutScroll;
            double &scAnim = (gSecTab == 1) ? curTerm().scrollAnim : gOutScrollAnim;
            bool &follow = (gSecTab == 1) ? curTerm().followBottom : gOutFollowBottom;
            int wl = wheelLines();
            double stepRows = (wl < 0) ? (double)vis * (delta / 120.0) : (delta / 120.0) * wl;
            sc = std::clamp(sc - stepRows, 0.0, (double)maxS);
            // Precision trackpad micro-deltas track 1:1 immediately with zero sluggish quantization
            if (abs(delta) < 120 && fabs(sc - scAnim) < 2.5) scAnim = sc;
            follow = (sc >= maxS - 0.01);
            InvalidateRect(h, &gSecRect, FALSE);
            return 0;
        }
        RECT crW{}; GetClientRect(h, &crW);
        RECT erW = edRect(crW.right, crW.bottom);
        if (hasDocPreview() && gDocPreview && PtInRect(&erW, pt))
        {
            if (isSvgDoc()) { zoomApp(h, delta, false); }
            else
            {
                int vh = std::max(1, (int)(erW.bottom - (erW.top - edPad())));
                int maxMd = std::max(0, gMdTotalH - vh);
                if (abs(delta) < 120)
                {
                    gMdScroll = std::clamp(gMdScroll - (int)lround((delta / 40.0) * dpx(24)), 0, maxMd);
                    gMdScrollAnim = (double)gMdScroll;
                    InvalidateRect(h, NULL, FALSE);
                }
                else
                {
                    gMdWheelAcc += delta;
                    int step = gMdWheelAcc / 40;
                    gMdWheelAcc -= step * 40;
                    if (step != 0)
                    {
                        gMdScroll = std::clamp(gMdScroll - step * dpx(24), 0, maxMd);
                        InvalidateRect(h, NULL, FALSE);
                    }
                }
            }
            return 0;
        }
        if (ed.flcType != 0 && !gFlcSource && !ed.isBinary && PtInRect(&erW, pt))
        {
            zoomApp(h, delta, false);
            return 0;
        }
        if ((LOWORD(w) & MK_CONTROL) || (GetKeyState(VK_CONTROL) & 0x8000))
        {
            zoomApp(h, delta, false);
        }
        else
        {
            int vh = std::max(1, (int)(erW.bottom - erW.top));
            double maxY = editorMaxScrollY(vh);
            int wl = wheelLines();
            double stepPx = (wl < 0) ? std::max((double)gLineH, (double)vh - gLineH) * (delta / 120.0)
                                     : (delta / 120.0) * gLineH * wl;
            ed.targetScrollY = std::clamp(ed.targetScrollY - stepPx, 0.0, maxY);
            // Precision trackpad micro-deltas follow 1:1 without sluggish spring lag
            if (abs(delta) < 120 && fabs(ed.targetScrollY - ed.scrollY) < gLineH * 2.5)
            {
                int prevPx = (int)lround(ed.scrollY);
                ed.scrollY = ed.targetScrollY;
                int curPx = (int)lround(ed.scrollY);
                if (curPx != prevPx && gCaretLeadX >= 0.0f)
                { float dsy = (float)(curPx - prevPx); gCaretLeadY -= dsy; gCaretTrailY -= dsy; gCaretTY -= dsy; }
            }
            RECT ecRc{erW.left, erW.top - edPad(), erW.right, erW.bottom};
            InvalidateRect(h, &ecRc, FALSE);
            return 0;
        }
        InvalidateRect(h, NULL, FALSE);
        return 0;
    }
    case WM_MOUSEHWHEEL:
    {
        POINT hpt{GET_X_LPARAM(l), GET_Y_LPARAM(l)}; ScreenToClient(h, &hpt);
        if (!gSet.wordWrap && !ed.isBinary && !(hasDocPreview() && gDocPreview) && !(ed.flcType != 0 && !gFlcSource) &&
            !gPickOpen && !gQuickOpen && !gSettingsOpen && !gShortcutsOpen && !gStartOpen && !gInst.open && gMenuOpen < 0 && gCtxOpen == 0 &&
            !(gExpOpen && PtInRect(&gExpRect, hpt)) && !(gSecOpen && PtInRect(&gSecRect, hpt)))
        {
            int delta = GET_WHEEL_DELTA_WPARAM(w);
            double prevSX = ed.scrollX;
            ed.scrollX = std::clamp(ed.scrollX + (delta / 120.0) * gCharW * 4.0, 0.0, 20000.0);
            if (ed.scrollX != prevSX)
            {
                if (gCaretLeadX >= 0.0f)
                { float dsx = (float)(ed.scrollX - prevSX); gCaretLeadX -= dsx; gCaretTrailX -= dsx; gCaretTX -= dsx; }
                RECT cr{}; GetClientRect(h, &cr);
                RECT er = edRect(cr.right, cr.bottom);
                RECT ecRc{er.left, er.top - edPad(), er.right, er.bottom};
                InvalidateRect(h, &ecRc, FALSE);
            }
        }
        return 0;
    }
    case WM_SETCURSOR:
        if (LOWORD(l) == HTCLIENT)
        {
            POINT pt{}; GetCursorPos(&pt); ScreenToClient(h, &pt);
            if (gMenuOpen >= 0 || gCtxOpen != 0) { SetCursor(LoadCursorW(NULL, IDC_HAND)); return TRUE; }
            if (pt.y < topBarH())
            {
                bool onBtn = false;
                if (gStartOpen || gInst.open)
                {
                    for (int i = 0; i < 3; i++) if (PtInRect(&gTopBtns[i], pt)) { onBtn = true; break; }
                }
                else
                {
                    onBtn = (gSln.active && gSlnPillRc.right > gSlnPillRc.left && PtInRect(&gSlnPillRc, pt));
                    for (int i = 0; i < 8; i++) if (PtInRect(&gTopBtns[i], pt)) { onBtn = true; break; }
                }
                SetCursor(LoadCursorW(NULL, onBtn ? IDC_HAND : IDC_ARROW));
                return TRUE;
            }
            if (gPickOpen)
            {
                for (const auto &ph : gPickHits)
                {
                    if (gPickPathEdit && ph.second >= 200) continue;
                    if (PtInRect(&ph.first, pt)) { SetCursor(LoadCursorW(NULL, IDC_HAND)); return TRUE; }
                }
                if (PtInRect(&gPickPathRc, pt) || (gPickSave && PtInRect(&gPickFileRc, pt))) { SetCursor(LoadCursorW(NULL, IDC_IBEAM)); return TRUE; }
                SetCursor(LoadCursorW(NULL, PtInRect(&gPickListRc, pt) ? IDC_HAND : IDC_ARROW));
                return TRUE;
            }
            if (gInst.open)
            {
                for (const auto &ih : gInst.hits) if (PtInRect(&ih.first, pt)) { SetCursor(LoadCursorW(NULL, IDC_HAND)); return TRUE; }
                SetCursor(LoadCursorW(NULL, IDC_ARROW));
                return TRUE;
            }
            if (gStartOpen)
            {
                if (gStartGlVerDrop)
                {
                    SetCursor(LoadCursorW(NULL, PtInRect(&gStartDropRc, pt) ? IDC_HAND : IDC_ARROW));
                    return TRUE;
                }
                if (gStartPage == 0 && (PtInRect(&gStartNameRc, pt) || PtInRect(&gStartDirRc, pt)))
                { SetCursor(LoadCursorW(NULL, IDC_IBEAM)); return TRUE; }
                for (const auto &sh : gStartHits) if (PtInRect(&sh.first, pt)) { SetCursor(LoadCursorW(NULL, IDC_HAND)); return TRUE; }
                SetCursor(LoadCursorW(NULL, IDC_ARROW));
                return TRUE;
            }
            if (gQuickOpen)
            {
                if (PtInRect(&gQuickInputRc, pt)) { SetCursor(LoadCursorW(NULL, IDC_IBEAM)); return TRUE; }
                SetCursor(LoadCursorW(NULL, PtInRect(&gQuickListRc, pt) ? IDC_HAND : IDC_ARROW));
                return TRUE;
            }
            if (gProjSetOpen)
            {
                bool onH = false;
                for (const auto &ph : gProjSetHits) if (PtInRect(&ph.first, pt)) { onH = true; break; }
                SetCursor(LoadCursorW(NULL, onH ? IDC_HAND : IDC_ARROW));
                return TRUE;
            }
            if (gShortcutsOpen) { SetCursor(LoadCursorW(NULL, IDC_ARROW)); return TRUE; }
            if (gFindOpen && (PtInRect(&gFindInputRc, pt) || (gReplaceOpen && PtInRect(&gReplaceInputRc, pt))))
            { SetCursor(LoadCursorW(NULL, IDC_IBEAM)); return TRUE; }
            if (gFindOpen && gReplaceOpen && (PtInRect(&gReplaceBtnRc, pt) || PtInRect(&gReplaceAllBtnRc, pt)))
            { SetCursor(LoadCursorW(NULL, IDC_HAND)); return TRUE; }
            if (gSettingsOpen)
            {
                if (gSetDrop != 0)
                {
                    bool onDrop = PtInRect(&gSetDropRc, pt) || (gSetDrop == 1 && gThemeSubGroup >= 0 && PtInRect(&gThemeSubRc, pt));
                    SetCursor(LoadCursorW(NULL, onDrop ? IDC_HAND : IDC_ARROW));
                    return TRUE;
                }
                for (const auto &hit : gSetHits)
                {
                    if (PtInRect(&hit.first, pt))
                    {
                        SetCursor(LoadCursorW(NULL, (hit.second == 12 || hit.second == 32) ? IDC_IBEAM : IDC_HAND));
                        return TRUE;
                    }
                }
                SetCursor(LoadCursorW(NULL, IDC_ARROW));
                return TRUE;
            }
            if (PtInRect(&gTabBarRc, pt))
            {
                bool onTab = false;
                for (const auto &th : gFileTabHits) if (PtInRect(&th.first, pt)) { onTab = true; break; }
                SetCursor(LoadCursorW(NULL, onTab ? IDC_HAND : IDC_ARROW));
                return TRUE;
            }
            if (gExpOpen && !gExpRoot.empty())
            {
                for (int b = 0; b < 3; b++) if (PtInRect(&gExpBtns[b], pt)) { SetCursor(LoadCursorW(NULL, IDC_HAND)); return TRUE; }
                if (PtInRect(&gExpSbTrack, pt)) { SetCursor(LoadCursorW(NULL, IDC_ARROW)); return TRUE; }
                int sepX = (gSet.expSide == 1) ? gExpRect.left : gExpRect.right;
                if (pt.y >= topBarH() && abs(pt.x - sepX) <= dpx(6)) { SetCursor(LoadCursorW(NULL, IDC_SIZEWE)); return TRUE; }
                if (PtInRect(&gExpHeadRect, pt)) { SetCursor(LoadCursorW(NULL, IDC_SIZEALL)); return TRUE; }
                if (PtInRect(&gExpRect, pt)) { SetCursor(LoadCursorW(NULL, IDC_HAND)); return TRUE; }
            }
            if (gSecOpen && gSecRect.right > gSecRect.left && gSecRect.bottom > gSecRect.top)
            {
                bool onH = (gSet.secDock == 0 && abs(pt.y - gSecRect.top) <= dpx(6) && pt.x >= gSecRect.left && pt.x <= gSecRect.right) ||
                           (gSet.secDock == 1 && abs(pt.y - gSecRect.bottom) <= dpx(6) && pt.x >= gSecRect.left && pt.x <= gSecRect.right);
                bool onV = (gSet.secDock == 2 && abs(pt.x - gSecRect.right) <= dpx(6) && pt.y >= gSecRect.top && pt.y <= gSecRect.bottom) ||
                           (gSet.secDock == 3 && abs(pt.x - gSecRect.left) <= dpx(6) && pt.y >= gSecRect.top && pt.y <= gSecRect.bottom);
                if (onH) { SetCursor(LoadCursorW(NULL, IDC_SIZENS)); return TRUE; }
                if (onV) { SetCursor(LoadCursorW(NULL, IDC_SIZEWE)); return TRUE; }
                if (PtInRect(&gSecCloseRc, pt) || (gSecTab == 1 && (PtInRect(&gSecShellRc, pt) || PtInRect(&gTermAddRc, pt))) || PtInRect(&gSecTabRc[0], pt) || PtInRect(&gSecTabRc[1], pt)) { SetCursor(LoadCursorW(NULL, IDC_HAND)); return TRUE; }
                if (gSecTab == 1)
                {
                    for (int ti = 0; ti < (int)gTermTabs.size() && ti < kMaxTermTabs; ti++)
                        if (PtInRect(&gTermTabRc[ti], pt)) { SetCursor(LoadCursorW(NULL, IDC_HAND)); return TRUE; }
                    if (gTermRailRc.right > gTermRailRc.left && PtInRect(&gTermRailRc, pt)) { SetCursor(LoadCursorW(NULL, IDC_ARROW)); return TRUE; }
                }
                if (PtInRect(&gSecHeadRect, pt)) { SetCursor(LoadCursorW(NULL, IDC_SIZEALL)); return TRUE; }
                if (gSecTab == 0 && pt.y >= gSecBodyTop && pt.y < gSecBodyBot && pt.x >= gSecBodyLeft && pt.x < gSecBodyRight)
                {
                    int row = gSecScrollDrawn + (pt.y - gSecBodyTop + gSecOffY) / std::max(1, gSecLineH);
                    if (row >= 0 && row < (int)gSecRowMap.size())
                    {
                        int li = gSecRowMap[row].srcIdx;
                        std::wstring df; int dl = 0, dc2 = 1;
                        if (li >= 0 && li < (int)gOutLines.size() && parseCompilerDiag(gOutLines[li], df, dl, dc2))
                        { SetCursor(LoadCursorW(NULL, IDC_HAND)); return TRUE; }
                    }
                }
                if (PtInRect(&gSecRect, pt)) { SetCursor(LoadCursorW(NULL, IDC_IBEAM)); return TRUE; }
            }
            if (hasDocPreview() && gPrevToggleAlpha > 0.05f && PtInRect(&gPrevToggleRc, pt)) { SetCursor(LoadCursorW(NULL, IDC_HAND)); return TRUE; }
            if (hasDocPreview() && gDocPreview) { SetCursor(LoadCursorW(NULL, isSvgDoc() ? IDC_SIZEALL : IDC_ARROW)); return TRUE; }
            if (ed.flcType != 0 && !ed.isBinary && PtInRect(&gFlcToggleRc, pt)) { SetCursor(LoadCursorW(NULL, IDC_HAND)); return TRUE; }
            if (ed.flcType != 0 && !gFlcSource && !ed.isBinary) { SetCursor(LoadCursorW(NULL, IDC_SIZEALL)); return TRUE; }
            if (PtInRect(&gEdSbTrack, pt)) { SetCursor(LoadCursorW(NULL, IDC_ARROW)); return TRUE; }
            if (ed.isBinary) { SetCursor(LoadCursorW(NULL, IDC_ARROW)); return TRUE; }
            SetCursor(LoadCursorW(NULL, IDC_IBEAM));
            return TRUE;
        }
        break;
    case WM_CHAR:
    {
        wchar_t ch = (wchar_t)w;
        if (gModal.swallow)
        {
            wchar_t sw = gModal.swallow;
            gModal.swallow = 0;
            if ((ch | 32) == (sw | 32)) return 0;
        }
        if (ch < 32 || ch == 127) return 0; // block Ctrl+Backspace DEL (0x7F)!
        if (gCtxOpen != 0 || gMenuOpen >= 0 || gShortcutsOpen || gInst.open) return 0;
        if (gStartOpen)
        {
            if (gStartPage == 0)
            {
                if (gStartEditField == 12 && !wcschr(L"\\/:*?\"<>|", ch) && editInputChar(12, gStartName, ch)) InvalidateRect(h, NULL, FALSE);
                else if (gStartEditField == 13 && editInputChar(13, gStartDir, ch)) InvalidateRect(h, NULL, FALSE);
            }
            return 0;
        }
        if (gQuickOpen)
        {
            if (editInputChar(11, gQuickQuery, ch)) { filterQuickSwitch(); InvalidateRect(h, NULL, FALSE); }
            return 0;
        }
        if (gPickOpen)
        {
            if (gPickPathEdit && editInputChar(5, gPickPathBuf, ch)) InvalidateRect(h, NULL, FALSE);
            else if (gPickSave && gPickFileEdit && editInputChar(8, gPickFileBuf, ch)) InvalidateRect(h, NULL, FALSE);
            return 0;
        }
        if (gProjSetOpen) return 0;
        if (gSettingsOpen)
        {
            if (gCompEditing && editInputChar(4, gCompEditBuf, ch)) InvalidateRect(h, NULL, FALSE);
            else if (gFlagsEditing && editInputChar(9, gFlagsEditBuf, ch)) InvalidateRect(h, NULL, FALSE);
            return 0;
        }
        if (gExpPromptMode != 0)
        {
            if (gExpPromptMode != 4 && wcschr(L"\\/:*?\"<>|", ch)) return 0;
            if (editInputChar(3, gExpPromptBuf, ch))
            {
                if (gExpPromptMode == 4) { gExpScroll = 0; gExpScrollAnim = 0.0; runExpSearch(); }
                InvalidateRect(h, NULL, FALSE);
            }
            return 0;
        }
        if (gFindOpen)
        {
            if (gReplaceOpen && gFocusReplace) editInputChar(10, gReplaceText, ch);
            else if (editInputChar(1, gFindQuery, ch)) jumpFind(false);
            InvalidateRect(h, NULL, FALSE);
            return 0;
        }
        if (gGotoOpen)
        {
            if (iswdigit(ch) && editInputChar(2, gGotoText, ch)) InvalidateRect(h, NULL, FALSE);
            return 0;
        }
        if (gSecFocus == 1 || gSecFocus == 2)
        {
            if (gSecFocus == 1 && gRunning) { gOutInput.push_back(ch); gOutFollowBottom = true; gOutAutoScroll = true; }
            else if (gSecFocus == 2) { TermTab &tb = curTerm(); tb.input.push_back(ch); tb.followBottom = true; tb.autoScroll = true; }
            InvalidateRect(h, NULL, FALSE);
            return 0;
        }
        gExpFocus = false;
        if (ed.isBinary || (ed.flcType != 0 && !gFlcSource) || (hasDocPreview() && gDocPreview)) return 0;
        if (gSet.autoClose && !hasSel() && isCloseDelim(ch) && ed.cur.col < (int)ed.lines[ed.cur.row].size() &&
            ed.lines[ed.cur.row][ed.cur.col] == ch)
        {
            // Skip over already-present closing delimiter (no edit, no undo entry)
            ed.cur.col++;
            ed.anc = ed.cur;
            ensureCursorVisible();
            InvalidateRect(h, NULL, FALSE);
            return 0;
        }
        pushUndo();
        if (gSet.autoClose)
        {
            if (wchar_t cp = closePair(ch))
            {
                if (hasSel())
                {
                    std::wstring wrapped = std::wstring(1, ch) + selectedText() + std::wstring(1, cp);
                    insertText(wrapped);
                }
                else
                {
                    insertText(std::wstring(1, ch) + std::wstring(1, cp));
                    ed.cur.col--;
                    ed.anc = ed.cur;
                }
                ed.acOpen = false;
                ensureCursorVisible();
                InvalidateRect(h, NULL, FALSE);
                return 0;
            }
        }
        insertText(std::wstring(1, ch));
        updateAutocomplete();
        ensureCursorVisible();
        InvalidateRect(h, NULL, FALSE);
        return 0;
    }
    case WM_SYSKEYDOWN:
    {
        bool ctrlS = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
        bool shiftS = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
        const KeymapDef &kmS = KM();
        if (!gPickOpen && !gQuickOpen && !gSettingsOpen && !gShortcutsOpen && !gStartOpen && !gInst.open &&
            !gCtxOpen && gMenuOpen < 0 && gExpPromptMode == 0 && !gFindOpen && !gGotoOpen)
        {
            if (matchCombo(kmS.run, w, ctrlS, shiftS, true) ||
                matchCombo(kmS.explorer, w, ctrlS, shiftS, true) ||
                matchCombo(kmS.panel, w, ctrlS, shiftS, true) ||
                matchCombo(kmS.quickOpen, w, ctrlS, shiftS, true) ||
                matchCombo(kmS.settings, w, ctrlS, shiftS, true) ||
                (gSecFocus == 0 && !ed.isBinary && !(ed.flcType != 0 && !gFlcSource) &&
                 (matchCombo(kmS.moveUp, w, ctrlS, shiftS, true) ||
                  matchCombo(kmS.moveDn, w, ctrlS, shiftS, true) ||
                  matchCombo(kmS.dupLine, w, ctrlS, shiftS, true) ||
                  matchCombo(kmS.delLine, w, ctrlS, shiftS, true))))
                return WndProc(h, WM_KEYDOWN, w, l);
        }
        return DefWindowProcW(h, m, w, l);
    }
    case WM_KEYDOWN:
    {
        gModal.swallow = 0;
        bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
        bool shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
        bool alt = (GetKeyState(VK_MENU) & 0x8000) != 0;
        if (ctrl && !alt && (w == VK_OEM_PLUS || w == VK_ADD)) { zoomApp(h, 1, false); return 0; }
        if (ctrl && !alt && (w == VK_OEM_MINUS || w == VK_SUBTRACT)) { zoomApp(h, -1, false); return 0; }
        if (ctrl && !alt && !shift && (w == '0' || w == VK_NUMPAD0)) { zoomApp(h, 0, true); return 0; }
        if (gCtxOpen != 0)
        {
            if (w == VK_ESCAPE) { gCtxOpen = 0; gCtxHover = -1; InvalidateRect(h, NULL, FALSE); }
            return 0;
        }
        if (gExpPromptMode != 0)
        {
            if (w == VK_ESCAPE) { gExpPromptMode = 0; gExpPromptBuf.clear(); gExpSearchRes.clear(); InvalidateRect(h, NULL, FALSE); return 0; }
            bool chg = false;
            if (editInputKey(h, 3, gExpPromptBuf, w, ctrl, chg))
            {
                if (chg && gExpPromptMode == 4) { gExpScroll = 0; gExpScrollAnim = 0.0; runExpSearch(); }
                InvalidateRect(h, NULL, FALSE);
                return 0;
            }
            if (w == VK_RETURN)
            {
                if (gExpPromptMode == 4 && !gExpSearchRes.empty())
                { loadFileByPath(gExpSearchRes[0].path); gExpPromptMode = 0; }
                else if (gExpPromptMode != 4 && isValidWinName(gExpPromptBuf))
                {
                    if (gExpPromptMode == 1)
                    {
                        std::wstring np = joinPath(gExpPromptParent, gExpPromptBuf);
                        HANDLE hf = CreateFileW(np.c_str(), GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
                        if (hf != INVALID_HANDLE_VALUE)
                        {
                            int ft = flcTypeFromExt(fileExtLower(np));
                            if (ft != 0)
                            {
                                std::string u = toUtf8(flcSeedText(ft));
                                DWORD wr = 0; WriteFile(hf, u.data(), (DWORD)u.size(), &wr, NULL);
                            }
                            CloseHandle(hf);
                            refreshExpKeepOpen(gExpPromptParent);
                            loadFileByPath(np);
                        }
                        else if (fileExists(np))
                        {
                            refreshExpKeepOpen(gExpPromptParent);
                            loadFileByPath(np);
                        }
                    }
                    else if (gExpPromptMode == 2)
                    {
                        std::wstring np = joinPath(gExpPromptParent, gExpPromptBuf);
                        CreateDirectoryW(np.c_str(), NULL);
                        refreshExpKeepOpen(gExpPromptParent);
                    }
                    else if (gExpPromptMode == 3)
                    {
                        size_t sl = gExpRenamePath.find_last_of(L"\\/");
                        if (sl != std::wstring::npos)
                        {
                            std::wstring oldP = gExpRenamePath;
                            std::wstring np = oldP.substr(0, sl + 1) + gExpPromptBuf;
                            if (wcscmp(oldP.c_str(), np.c_str()) != 0)
                            {
                                if (MoveFileW(oldP.c_str(), np.c_str()))
                                {
                                    auto remapPath = [&](std::wstring &s) -> bool {
                                        if (_wcsicmp(s.c_str(), oldP.c_str()) == 0) { s = np; return true; }
                                        if (s.size() > oldP.size() &&
                                            _wcsnicmp(s.c_str(), oldP.c_str(), oldP.size()) == 0 &&
                                            (s[oldP.size()] == L'\\' || s[oldP.size()] == L'/'))
                                        { s = np + s.substr(oldP.size()); return true; }
                                        return false;
                                    };
                                    if (remapPath(ed.path))
                                    {
                                        std::wstring ext = fileExtLower(ed.path);
                                        ed.lang = langFromPath(ed.path);
                                        ed.flcType = flcTypeFromExt(ext);
                                        ed.isCpp = (ed.lang == LANG_CPP);
                                        ed.blockCacheValid = false; gVisValid = false; gEdVer++;
                                    }
                                    for (auto &slot : gBufCache)
                                    {
                                        if (remapPath(slot.path))
                                        {
                                            std::wstring ext = fileExtLower(slot.path);
                                            slot.lang = langFromPath(slot.path);
                                            slot.flcType = flcTypeFromExt(ext);
                                            slot.isCpp = (slot.lang == LANG_CPP);
                                        }
                                    }
                                    remapFileTab(oldP, np);
                                    for (auto &mp : gMruPaths) remapPath(mp);
                                    for (auto &fe : gExpFlat) remapPath(fe.path);
                                    if (!gExpAnchorPath.empty()) remapPath(gExpAnchorPath);
                                    if (!gExpSelSet.empty())
                                    {
                                        std::unordered_set<std::wstring> next;
                                        for (auto sp : gExpSelSet) { remapPath(sp); next.insert(expKey(sp)); }
                                        gExpSelSet = std::move(next);
                                    }
                                }
                                else
                                    showAppModal(L"Could not rename \"" + expDisplayName(oldP) + L"\" (name may already exist or file is in use).", L"CatPP", MB_OK | MB_ICONERROR);
                            }
                            refreshExpKeepOpen();
                        }
                    }
                    gExpPromptMode = 0; gExpPromptBuf.clear();
                }
                InvalidateRect(h, NULL, FALSE);
            }
            return 0;
        }
        if (gMenuOpen >= 0)
        {
            if (w == VK_ESCAPE) { gMenuOpen = -1; gMenuHover = -1; InvalidateRect(h, NULL, FALSE); }
            return 0;
        }
        if (gInst.open)
        {
            bool asking = false, done = false;
            if (gInstCSInit) { EnterCriticalSection(&gInstCS); asking = gInst.asking; done = gInst.done; LeaveCriticalSection(&gInstCS); }
            else { asking = gInst.asking; done = gInst.done; }
            if (w == VK_ESCAPE) { cancelInstDownload(); }
            else if (w == VK_RETURN && asking) { startInstDownload(); }
            else if (w == VK_RETURN && done)
            {
                if (gInstCSInit) { EnterCriticalSection(&gInstCS); gInst.open = false; gInst.pending = {}; LeaveCriticalSection(&gInstCS); }
                else { gInst.open = false; gInst.pending = {}; }
                InvalidateRect(h, NULL, FALSE);
            }
            return 0;
        }
        if (gStartOpen)
        {
            if (gStartGlVerDrop)
            {
                if (w == VK_ESCAPE) { gStartGlVerDrop = false; gStartGlVerHover = -1; InvalidateRect(h, NULL, FALSE); }
                else if (w == VK_UP) { gStartGlVer = (gStartGlVer + kNumGlVers - 1) % kNumGlVers; InvalidateRect(h, NULL, FALSE); }
                else if (w == VK_DOWN) { gStartGlVer = (gStartGlVer + 1) % kNumGlVers; InvalidateRect(h, NULL, FALSE); }
                else if (w == VK_RETURN) { gStartGlVerDrop = false; gStartGlVerHover = -1; InvalidateRect(h, NULL, FALSE); }
                return 0;
            }
            if (w == VK_ESCAPE) { gStartOpen = false; gStartEditField = 0; InvalidateRect(h, NULL, FALSE); return 0; }
            if (gStartPage == 0)
            {
                if (w == VK_TAB)
                {
                    gStartEditField = (gStartEditField == 12) ? 13 : 12;
                    gStartFormScroll = (gStartEditField == 12) ? std::min(gStartFormScroll, dpx(64)) : gStartFormMaxScroll;
                    syncInCursor(gStartEditField, gStartEditField == 12 ? gStartName : gStartDir, true);
                    InvalidateRect(h, NULL, FALSE); return 0;
                }
                if (w == VK_RETURN) { startCreateProject(); return 0; }
                bool chg = false;
                if (gStartEditField == 12 && editInputKey(h, 12, gStartName, w, ctrl, chg)) InvalidateRect(h, NULL, FALSE);
                else if (gStartEditField == 13 && editInputKey(h, 13, gStartDir, w, ctrl, chg)) InvalidateRect(h, NULL, FALSE);
            }
            else
            {
                if (w == VK_UP && gStartSelProj > 0) { gStartSelProj--; if (gStartSelProj < gStartScroll) gStartScroll = gStartSelProj; InvalidateRect(h, NULL, FALSE); }
                else if (w == VK_DOWN && gStartSelProj + 1 < (int)gRecentProjects.size())
                {
                    gStartSelProj++;
                    int vis = std::max(1, (int)((gStartListRc.bottom - gStartListRc.top - dpx(8)) / dpx(48)));
                    if (gStartSelProj >= gStartScroll + vis) gStartScroll = gStartSelProj - vis + 1;
                    InvalidateRect(h, NULL, FALSE);
                }
                else if (w == VK_RETURN && gStartSelProj >= 0 && gStartSelProj < (int)gRecentProjects.size())
                { openRecentProject(gRecentProjects[gStartSelProj]); InvalidateRect(h, NULL, FALSE); }
            }
            return 0;
        }
        if (gQuickOpen)
        {
            if (w == VK_ESCAPE) { gQuickOpen = false; InvalidateRect(h, NULL, FALSE); return 0; }
            if (w == VK_UP && gQuickSel > 0) { gQuickSel--; if (gQuickSel < gQuickScroll) gQuickScroll = gQuickSel; InvalidateRect(h, NULL, FALSE); return 0; }
            if (w == VK_DOWN && gQuickSel + 1 < (int)gQuickFiltered.size())
            {
                gQuickSel++;
                int vis = std::max(1, (int)((gQuickListRc.bottom - gQuickListRc.top - dpx(8)) / dpx(26)));
                if (gQuickSel >= gQuickScroll + vis) gQuickScroll = gQuickSel - vis + 1;
                InvalidateRect(h, NULL, FALSE);
                return 0;
            }
            if (w == VK_RETURN)
            {
                if (gQuickSel >= 0 && gQuickSel < (int)gQuickFiltered.size())
                {
                    std::wstring target = gQuickFiltered[gQuickSel];
                    gQuickOpen = false;
                    loadFileByPath(target);
                }
                else gQuickOpen = false;
                InvalidateRect(h, NULL, FALSE);
                return 0;
            }
            bool chg = false;
            if (editInputKey(h, 11, gQuickQuery, w, ctrl, chg))
            {
                if (chg) filterQuickSwitch();
                InvalidateRect(h, NULL, FALSE);
            }
            return 0;
        }
        if (gPickOpen)
        {
            if (w == VK_ESCAPE) closePicker();
            else if (gPickPathEdit)
            {
                bool chg = false;
                if (editInputKey(h, 5, gPickPathBuf, w, ctrl, chg)) {}
                else if (w == VK_RETURN) { loadPickerDir(gPickPathBuf); gPickPathEdit = false; }
            }
            else if (gPickFileEdit)
            {
                bool chg = false;
                if (editInputKey(h, 8, gPickFileBuf, w, ctrl, chg)) {}
                else if (w == VK_RETURN) savePickerCommit();
            }
            else if (w == VK_UP && gPickSel > 0)
            {
                gPickSel--;
                if (gPickSel < gPickScroll) gPickScroll = gPickSel;
                if (gPickSave && gPickSel >= 0 && gPickSel < (int)gPickList.size() && !gPickList[gPickSel].dir)
                    gPickFileBuf = gPickList[gPickSel].name;
            }
            else if (w == VK_DOWN && gPickSel + 1 < (int)gPickList.size())
            {
                gPickSel++;
                int vis = std::max(1, (int)((gPickListRc.bottom - gPickListRc.top - dpx(8)) / dpx(24)));
                if (gPickSel >= gPickScroll + vis) gPickScroll = gPickSel - vis + 1;
                if (gPickSave && gPickSel >= 0 && gPickSel < (int)gPickList.size() && !gPickList[gPickSel].dir)
                    gPickFileBuf = gPickList[gPickSel].name;
            }
            else if (w == VK_BACK) loadPickerDir(parentDirOf(gPickDir));
            else if (w == VK_RETURN)
            {
                if (gPickSave) savePickerCommit();
                else if (gPickSel >= 0 && gPickSel < (int)gPickList.size()) commitPicker(gPickList[gPickSel].path, gPickList[gPickSel].dir);
                else if (gPickFolder) commitPicker(gPickDir, true, true);
            }
            InvalidateRect(h, NULL, FALSE);
            return 0;
        }
        const KeymapDef &km = KM();
        if (ctrl && w == 'K' && !shift && !alt) { cancelSettingsDrop(h); commitSettingsEdits(); gShortcutsOpen = !gShortcutsOpen; gSettingsOpen = false; gProjSetOpen = false; gMenuOpen = -1; InvalidateRect(h, NULL, FALSE); return 0; }
        if (gProjSetOpen)
        {
            if (w == VK_ESCAPE) { gProjSetOpen = false; InvalidateRect(h, NULL, FALSE); }
            else if (w == VK_RETURN) { applyProjectSettings(gProjSetMode, gProjSetStd); InvalidateRect(h, NULL, FALSE); }
            return 0;
        }
        if (gShortcutsOpen) { if (w == VK_ESCAPE) { gShortcutsOpen = false; InvalidateRect(h, NULL, FALSE); } return 0; }
        if (matchCombo(km.settings, w, ctrl, shift, alt) || (ctrl && w == VK_OEM_COMMA && !shift && !alt)) { cancelSettingsDrop(h); commitSettingsEdits(); gSettingsOpen = !gSettingsOpen; gShortcutsOpen = false; gProjSetOpen = false; gMenuOpen = -1; gFindOpen = gReplaceOpen = gGotoOpen = false; InvalidateRect(h, NULL, FALSE); return 0; }
        if (gSettingsOpen)
        {
            if (gSetDrop != 0)
            {
                if (w == VK_ESCAPE) { cancelSettingsDrop(h); InvalidateRect(h, NULL, FALSE); }
                return 0;
            }
            if (gCompEditing)
            {
                bool chg = false;
                if (w == VK_ESCAPE) { gCompEditing = false; InvalidateRect(h, NULL, FALSE); }
                else if (editInputKey(h, 4, gCompEditBuf, w, ctrl, chg)) InvalidateRect(h, NULL, FALSE);
                else if (w == VK_RETURN) { gSet.compiler = gCompEditBuf; gCompilerPath = resolveCompilerPath(gSet.compiler); gCompEditing = false; saveSettings(); InvalidateRect(h, NULL, FALSE); }
                return 0;
            }
            if (gFlagsEditing)
            {
                bool chg = false;
                if (w == VK_ESCAPE) { gFlagsEditing = false; InvalidateRect(h, NULL, FALSE); }
                else if (editInputKey(h, 9, gFlagsEditBuf, w, ctrl, chg)) InvalidateRect(h, NULL, FALSE);
                else if (w == VK_RETURN) { gSet.compFlags = gFlagsEditBuf; gFlagsEditing = false; saveSettings(); InvalidateRect(h, NULL, FALSE); }
                return 0;
            }
            if (w == VK_ESCAPE) { gSettingsOpen = false; InvalidateRect(h, NULL, FALSE); }
            return 0;
        }
        // Global app hotkeys follow active Keymap (default: CatPP) even when OUTPUT or TERMINAL has focus
        if (matchCombo(km.run, w, ctrl, shift, alt)) { if (gRunning) { stopRun(); InvalidateRect(h, NULL, FALSE); } else startRun(); return 0; }
        if (matchCombo(km.quickOpen, w, ctrl, shift, alt)) { gExpFocus = false; openQuickSwitch(); InvalidateRect(h, NULL, FALSE); return 0; }
        if (matchCombo(km.find, w, ctrl, shift, alt)) { gExpFocus = false; gSecFocus = 0; gFindOpen = true; gReplaceOpen = false; gFocusReplace = false; gGotoOpen = false; if (hasSel()) { std::wstring s = selectedText(); if (s.find_first_of(L"\r\n") == std::wstring::npos) gFindQuery = s; } syncInCursor(1, gFindQuery, true); InvalidateRect(h, NULL, FALSE); return 0; }
        if (matchCombo(km.replace, w, ctrl, shift, alt)) { gExpFocus = false; gSecFocus = 0; gFindOpen = true; gReplaceOpen = true; gGotoOpen = false; if (hasSel()) { std::wstring s = selectedText(); if (s.find_first_of(L"\r\n") == std::wstring::npos) gFindQuery = s; } gFocusReplace = !gFindQuery.empty(); syncInCursor(gFocusReplace ? 10 : 1, gFocusReplace ? gReplaceText : gFindQuery, true); InvalidateRect(h, NULL, FALSE); return 0; }
        if (matchCombo(km.gotoLine, w, ctrl, shift, alt)) { gExpFocus = false; gSecFocus = 0; gGotoOpen = true; gFindOpen = false; gReplaceOpen = false; gGotoText.clear(); syncInCursor(2, gGotoText, true); InvalidateRect(h, NULL, FALSE); return 0; }
        if (matchCombo(km.panel, w, ctrl, shift, alt) || (ctrl && w == VK_OEM_3 && !shift && !alt)) { gExpFocus = false; gSecOpen = !gSecOpen; if (gSecOpen) { if (gSecTab == 1) startTerminal(curTerm()); gSecFocus = gSecTab + 1; } else gSecFocus = 0; gVisValid = false; InvalidateRect(h, NULL, FALSE); return 0; }
        if (ctrl && w == 'O' && !alt) { gExpFocus = false; if (shift) openFolderDialog(); else openFileDialog(); return 0; }
        if (ctrl && w == 'E' && shift && !alt)
        {
            std::wstring target = (gExpOpen && gExpFocus && gExpSelIdx >= 0 && gExpSelIdx < (int)gExpFlat.size()) ? gExpFlat[gExpSelIdx].path : (!ed.path.empty() ? ed.path : gExpRoot);
            if (!target.empty()) revealInExplorer(target);
            return 0;
        }
        if (ctrl && shift && !alt && w == 'B')
        {
            if (gSln.active) startSolutionBuild(false);
            else if (!gExpRoot.empty()) generateSolutionForRoot(gExpRoot);
            return 0;
        }
        if (matchCombo(km.explorer, w, ctrl, shift, alt) || (gSet.keymap == KM_CATPP && ctrl && w == 'B' && !shift && !alt))
        {
            if (gExpRoot.empty()) openFolderDialog(); else { gExpOpen = !gExpOpen; if (!gExpOpen) gExpFocus = false; }
            InvalidateRect(h, NULL, FALSE); return 0;
        }
        if (ctrl && w == 'S' && !alt) { saveFile(shift); return 0; }
        if (ctrl && w == 'N' && !alt)
        {
            if (shift && !gExpRoot.empty())
            {
                gExpOpen = true; gExpFocus = true; gSecFocus = 0;
                startExpCreatePrompt(2);
                InvalidateRect(h, NULL, FALSE); return 0;
            }
            if (!shift && gExpOpen && gExpFocus && gExpPromptMode == 0 && !gExpRoot.empty())
            {
                startExpCreatePrompt(1);
                InvalidateRect(h, NULL, FALSE); return 0;
            }
            gExpFocus = false; gSecFocus = 0; newEmptyBuffer(); InvalidateRect(h, NULL, FALSE); return 0;
        }
        if (ctrl && w == 'T' && !shift && !alt) { applyTheme(h, (gThemeIdx + 1) % kNumThemes); saveSettings(); InvalidateRect(h, NULL, FALSE); return 0; }
        if (gSecFocus == 1 || gSecFocus == 2)
        {
            bool isTerm = (gSecFocus == 2);
            TermTab *tb = isTerm ? &curTerm() : NULL;
            std::wstring &inp = isTerm ? tb->input : gOutInput;
            ConsoleSel &sel = isTerm ? tb->sel : gOutSel;
            bool &autoSc = isTerm ? tb->autoScroll : gOutAutoScroll;
            bool &follow = isTerm ? tb->followBottom : gOutFollowBottom;
            if (w == VK_ESCAPE)
            {
                if (sel.active) sel = {};
                else gSecFocus = 0;
                InvalidateRect(h, NULL, FALSE); return 0;
            }
            if (ctrl && w == 'A') { consoleSelectAll(isTerm); InvalidateRect(h, NULL, FALSE); return 0; }
            if (ctrl && w == 'L') { (isTerm ? tb->lines : gOutLines).clear(); inp.clear(); sel = {}; if (isTerm) { tb->scroll = 0; tb->scrollAnim = 0.0; tb->trimLeadingBlank = true; } else { gOutScroll = 0; gOutScrollAnim = 0.0; } follow = true; autoSc = true; gSecVer++; InvalidateRect(h, NULL, FALSE); return 0; }
            if (ctrl && w == 'V') { pasteIntoConsole(h, isTerm); InvalidateRect(h, NULL, FALSE); return 0; }
            if (ctrl && w == 'X') { cutOrCopyConsole(h, isTerm, true); InvalidateRect(h, NULL, FALSE); return 0; }
            if (ctrl && w == 'C')
            {
                if (sel.active) { cutOrCopyConsole(h, isTerm, false); InvalidateRect(h, NULL, FALSE); return 0; }
                if (shift) return 0;
                if (!isTerm) stopRun();
                else if (!inp.empty())
                {
                    if (tb->lines.empty()) tb->lines.push_back(L"");
                    tb->lines.back() += inp + L"^C";
                    tb->lines.push_back(L"");
                    inp.clear(); sel = {}; follow = true; autoSc = true; gSecVer++;
                    InvalidateRect(h, NULL, FALSE);
                }
                else writeStdinBytes(true, "\x03");
                return 0;
            }
            if (w == VK_BACK) { if (!inp.empty()) popCodePoint(inp); InvalidateRect(h, NULL, FALSE); return 0; }
            if (w == VK_RETURN)
            {
                if (isTerm)
                {
                    if (!tb->started)
                    {
                        inp.clear(); sel = {}; follow = true; autoSc = true;
                        startTerminal(*tb);
                        InvalidateRect(h, NULL, FALSE); return 0;
                    }
                    std::wstring trimmed = trimW(inp);
                    std::wstring lo = toLowerW(trimmed);
                    if (!inp.empty())
                    {
                        tb->hist.push_back(inp);
                        if (tb->hist.size() > 200) tb->hist.erase(tb->hist.begin());
                        tb->histIdx = -1;
                    }
                    // Intercept cls/clear/Clear-Host locally because piped consoles throw "The handle is invalid"
                    if (lo == L"cls" || lo == L"clear" || lo == L"clear-host")
                    {
                        tb->lines.clear(); inp.clear(); sel = {};
                        tb->scroll = 0.0; tb->scrollAnim = 0.0;
                        tb->trimLeadingBlank = true;
                        follow = true; autoSc = true; gSecVer++;
                        writeStdinLine(true, L"");
                        InvalidateRect(h, NULL, FALSE); return 0;
                    }
                    // PowerShell 7 / Windows PowerShell echo stdin back on stdout; avoid doubling the command line.
                    bool shellEchoes = (tb->shellLabel == L"PowerShell 7" || tb->shellLabel == L"PowerShell");
                    if (!shellEchoes)
                    {
                        if (tb->lines.empty()) tb->lines.push_back(L"");
                        tb->lines.back() += inp; tb->lines.push_back(L"");
                        gSecVer++;
                    }
                    writeStdinLine(true, inp);
                    sel = {}; follow = true; autoSc = true;
                }
                else if (gRunning)
                {
                    gOutLines.push_back(inp);
                    gOutLines.push_back(L"");
                    writeStdinLine(false, inp);
                    sel = {}; follow = true; autoSc = true;
                }
                inp.clear(); InvalidateRect(h, NULL, FALSE); return 0;
            }
            if (isTerm && w == VK_UP && !tb->hist.empty())
            {
                if (tb->histIdx < 0) tb->histIdx = (int)tb->hist.size() - 1;
                else if (tb->histIdx > 0) tb->histIdx--;
                inp = tb->hist[tb->histIdx]; follow = true; autoSc = true; InvalidateRect(h, NULL, FALSE); return 0;
            }
            if (isTerm && w == VK_DOWN && tb->histIdx >= 0)
            {
                if (++tb->histIdx >= (int)tb->hist.size()) { tb->histIdx = -1; inp.clear(); }
                else inp = tb->hist[tb->histIdx];
                follow = true; autoSc = true;
                InvalidateRect(h, NULL, FALSE); return 0;
            }
            return 0;
        }
        if (gFindOpen)
        {
            if (w == VK_ESCAPE) { gFindOpen = false; gReplaceOpen = false; gFocusReplace = false; InvalidateRect(h, NULL, FALSE); return 0; }
            if (gReplaceOpen && w == VK_TAB) { gFocusReplace = !gFocusReplace; syncInCursor(gFocusReplace ? 10 : 1, gFocusReplace ? gReplaceText : gFindQuery, true); InvalidateRect(h, NULL, FALSE); return 0; }
            if (w == VK_RETURN || w == VK_F3)
            {
                if (gReplaceOpen && gFocusReplace && w == VK_RETURN) replaceOne();
                else jumpFind(shift);
                InvalidateRect(h, NULL, FALSE);
                return 0;
            }
            if (ctrl && w == 'H') { gReplaceOpen = true; gFocusReplace = true; syncInCursor(10, gReplaceText, true); InvalidateRect(h, NULL, FALSE); return 0; }
            bool chg = false;
            int owner = (gReplaceOpen && gFocusReplace) ? 10 : 1;
            std::wstring &buf = (gReplaceOpen && gFocusReplace) ? gReplaceText : gFindQuery;
            if (editInputKey(h, owner, buf, w, ctrl, chg)) { if (chg && owner == 1) jumpFind(false); InvalidateRect(h, NULL, FALSE); }
            return 0;
        }
        if (gGotoOpen)
        {
            if (w == VK_ESCAPE) { gGotoOpen = false; InvalidateRect(h, NULL, FALSE); return 0; }
            bool chg = false;
            if (editInputKey(h, 2, gGotoText, w, ctrl, chg)) { InvalidateRect(h, NULL, FALSE); return 0; }
            if (w == VK_RETURN)
            {
                long long raw = _wcstoi64(gGotoText.c_str(), NULL, 10);
                int target = (int)std::clamp(raw, 1LL, (long long)ed.lines.size()) - 1;
                ed.cur = ed.anc = {target, 0};
                clampPos(ed.cur); ed.anc = ed.cur;
                gGotoOpen = false;
                ensureCursorVisible(); InvalidateRect(h, NULL, FALSE);
            }
            return 0;
        }
        if (gExpOpen && gExpFocus && gExpPromptMode == 0 && !gExpRoot.empty())
        {
            if (w == VK_ESCAPE) { gExpFocus = false; InvalidateRect(h, NULL, FALSE); return 0; }
            if (w == VK_F2 && !ctrl && !alt)
            {
                if (gExpSelIdx > 0 && gExpSelIdx < (int)gExpFlat.size())
                {
                    gExpPromptMode = 3;
                    gExpRenamePath = gExpFlat[gExpSelIdx].path;
                    gExpPromptBuf = gExpFlat[gExpSelIdx].name;
                    syncInCursor(3, gExpPromptBuf, true);
                }
                InvalidateRect(h, NULL, FALSE);
                return 0;
            }
            if (ctrl && w == 'A' && !shift && !alt)
            {
                gExpSelSet.clear();
                const auto &list = expActiveList();
                size_t start = (gExpPromptMode == 4) ? 0 : 1;
                for (size_t i = start; i < list.size(); i++) gExpSelSet.insert(expKey(list[i].path));
                if (start < list.size()) { gExpSelIdx = (int)start; gExpAnchorPath = expKey(list[start].path); }
                InvalidateRect(h, NULL, FALSE);
                return 0;
            }
            if (w == VK_DELETE && !ctrl && !alt)
            {
                deleteExplorerSelection(gExpSelIdx, shift);
                InvalidateRect(h, NULL, FALSE);
                return 0;
            }
            if (w != VK_SHIFT && w != VK_CONTROL && w != VK_MENU) gExpFocus = false;
        }
        if (ed.acOpen)
        {
            if (w == VK_DOWN) { ed.acSel = (ed.acSel + 1) % (int)ed.acList.size(); InvalidateRect(h, NULL, FALSE); return 0; }
            if (w == VK_UP) { ed.acSel = (ed.acSel + (int)ed.acList.size() - 1) % (int)ed.acList.size(); InvalidateRect(h, NULL, FALSE); return 0; }
            if (w == VK_ESCAPE) { ed.acOpen = false; InvalidateRect(h, NULL, FALSE); return 0; }
            if (w == VK_TAB || w == VK_RETURN) { acceptSnippet(); InvalidateRect(h, NULL, FALSE); return 0; }
        }
        if (matchCombo(km.moveUp, w, ctrl, shift, alt)) { moveActiveLine(h, -1); return 0; }
        if (matchCombo(km.moveDn, w, ctrl, shift, alt)) { moveActiveLine(h, 1); return 0; }
        if (matchCombo(km.dupLine, w, ctrl, shift, alt)) { if (ed.isBinary || (ed.flcType != 0 && !gFlcSource)) return 0; pushUndo(); ed.lines.insert(ed.lines.begin() + ed.cur.row + 1, ed.lines[ed.cur.row]); shiftFolds(ed.cur.row + 1, 1); ed.cur.row++; ed.anc = ed.cur; ed.dirty = true; gVisValid = false; ed.blockCacheValid = false; gEdVer++; ensureCursorVisible(); InvalidateRect(h, NULL, FALSE); return 0; }
        if (matchCombo(km.delLine, w, ctrl, shift, alt)) { deleteActiveLines(); InvalidateRect(h, NULL, FALSE); return 0; }
        if (matchCombo(km.comment, w, ctrl, shift, alt)) { toggleComment(); InvalidateRect(h, NULL, FALSE); return 0; }
        if (ctrl)
        {
            if (w == 'A') { if (!ed.isBinary) { ed.anc = {0, 0}; ed.cur = {(int)ed.lines.size() - 1, (int)ed.lines.back().size()}; InvalidateRect(h, NULL, FALSE); } return 0; }
            if (w == 'Z') { if (shift) redoStep(); else undoStep(); InvalidateRect(h, NULL, FALSE); return 0; }
            if (w == 'Y') { redoStep(); InvalidateRect(h, NULL, FALSE); return 0; }
            if (w == 'C' || w == 'X')
            {
                if (copyTextToClipboard(h, selectedText()) && w == 'X' && !ed.isBinary)
                { pushUndo(); deleteSelection(); ensureCursorVisible(); InvalidateRect(h, NULL, FALSE); }
                return 0;
            }
            if (w == 'V')
            {
                if (ed.isBinary) return 0;
                if (OpenClipboard(h))
                {
                    HANDLE data = GetClipboardData(CF_UNICODETEXT);
                    if (data) { const wchar_t *p = (const wchar_t *)GlobalLock(data); if (p) { pushUndo(); insertText(p); GlobalUnlock(data); } }
                    CloseClipboard();
                    ensureCursorVisible(); InvalidateRect(h, NULL, FALSE);
                }
                return 0;
            }
            if (w == VK_LEFT)
            {
                if (ed.isBinary) return 0;
                ed.cur = wordStepLeft(ed.cur);
                if (!shift) ed.anc = ed.cur;
                ed.acOpen = false;
                ensureCursorVisible(); InvalidateRect(h, NULL, FALSE); return 0;
            }
            if (w == VK_RIGHT)
            {
                if (ed.isBinary) return 0;
                ed.cur = wordStepRight(ed.cur);
                if (!shift) ed.anc = ed.cur;
                ed.acOpen = false;
                ensureCursorVisible(); InvalidateRect(h, NULL, FALSE); return 0;
            }
            if (w == VK_BACK)
            {
                if (ed.isBinary) return 0;
                Pos start = wordStepLeft(ed.cur);
                if (hasSel() || !(start == ed.cur))
                {
                    pushUndo();
                    if (hasSel()) deleteSelection();
                    else { ed.anc = ed.cur; ed.cur = start; deleteSelection(); }
                    ed.dirty = true;
                    updateAutocomplete();
                }
                ensureCursorVisible(); InvalidateRect(h, NULL, FALSE); return 0;
            }
            if (w == VK_DELETE)
            {
                if (ed.isBinary) return 0;
                Pos end = wordStepRight(ed.cur);
                if (hasSel() || !(end == ed.cur))
                {
                    pushUndo();
                    if (hasSel()) deleteSelection();
                    else { ed.anc = ed.cur; ed.cur = end; deleteSelection(); }
                    ed.dirty = true;
                    updateAutocomplete();
                }
                ensureCursorVisible(); InvalidateRect(h, NULL, FALSE); return 0;
            }
        }
        if (ed.isBinary || (ed.flcType != 0 && !gFlcSource) || (hasDocPreview() && gDocPreview)) return 0;
        if (w == VK_F3) { jumpFind(shift); InvalidateRect(h, NULL, FALSE); return 0; }
        auto allLeadingSpaces = [](const std::wstring &s, int upto) {
            for (int i = 0; i < upto && i < (int)s.size(); i++) if (s[i] != L' ') return false;
            return true;
        };
        if (w == VK_LEFT)
        {
            std::wstring &ln = ed.lines[ed.cur.row];
            int ts = std::max(1, gSet.tabSize);
            if (ed.cur.col > 0)
            {
                if (allLeadingSpaces(ln, ed.cur.col)) ed.cur.col = ((ed.cur.col - 1) / ts) * ts;
                else ed.cur.col = prevCodePoint(ln, ed.cur.col);
            }
            else if (ed.cur.row > 0) { ed.cur.row--; ed.cur.col = (int)ed.lines[ed.cur.row].size(); }
            if (!shift) ed.anc = ed.cur;
            ed.acOpen = false;
        }
        else if (w == VK_RIGHT)
        {
            std::wstring &ln = ed.lines[ed.cur.row];
            int ts = std::max(1, gSet.tabSize);
            if (ed.cur.col < (int)ln.size())
            {
                int step = ts - (ed.cur.col % ts);
                bool canJump = allLeadingSpaces(ln, ed.cur.col) && (ed.cur.col + step <= (int)ln.size());
                if (canJump) for (int k = 0; k < step; k++) if (ln[ed.cur.col + k] != L' ') { canJump = false; break; }
                ed.cur.col = canJump ? (ed.cur.col + step) : nextCodePoint(ln, ed.cur.col);
            }
            else if (ed.cur.row + 1 < (int)ed.lines.size()) { ed.cur.row++; ed.cur.col = 0; }
            if (!shift) ed.anc = ed.cur;
            ed.acOpen = false;
        }
        else if (w == VK_UP) { if (ed.cur.row > 0) ed.cur.row--; clampPos(ed.cur); if (!shift) ed.anc = ed.cur; }
        else if (w == VK_DOWN) { if (ed.cur.row + 1 < (int)ed.lines.size()) ed.cur.row++; clampPos(ed.cur); if (!shift) ed.anc = ed.cur; }
        else if (w == VK_HOME)
        {
            const std::wstring &ln = ed.lines[ed.cur.row];
            int firstNon = 0;
            while (firstNon < (int)ln.size() && (ln[firstNon] == L' ' || ln[firstNon] == L'\t')) firstNon++;
            ed.cur.col = (ed.cur.col == firstNon) ? 0 : firstNon;
            if (!shift) ed.anc = ed.cur;
        }
        else if (w == VK_END) { ed.cur.col = (int)ed.lines[ed.cur.row].size(); if (!shift) ed.anc = ed.cur; }
        else if (w == VK_PRIOR || w == VK_NEXT)
        {
            RECT cr{}; GetClientRect(h, &cr);
            int step = std::max(1, (int)((edRect(cr.right, cr.bottom).bottom - edRect(cr.right, cr.bottom).top) / std::max(1, gLineH)) - 1);
            ed.cur.row = std::max(0, std::min((int)ed.lines.size() - 1, ed.cur.row + (w == VK_PRIOR ? -step : step)));
            clampPos(ed.cur);
            if (!shift) ed.anc = ed.cur;
        }
        else if (w == VK_RETURN)
        {
            if (ed.isBinary) return 0;
            pushUndo();
            bool hadS = hasSel();
            Pos sA, sB; selRange(sA, sB);
            const std::wstring &indLn = ed.lines[hadS ? sA.row : ed.cur.row];
            std::wstring ind;
            for (wchar_t c : indLn) { if (c == L' ' || c == L'\t') ind.push_back(c); else break; }
            std::wstring step(gSet.tabSize, L' ');
            // Smart Enter: indent after any opening bracket and split matching pairs.
            if (!hadS)
            {
                int p = ed.cur.col - 1;
                while (p >= 0 && (indLn[p] == L' ' || indLn[p] == L'\t')) p--;
                wchar_t prev = (p >= 0) ? indLn[p] : 0;
                int q = ed.cur.col;
                while (q < (int)indLn.size() && (indLn[q] == L' ' || indLn[q] == L'\t')) q++;
                wchar_t next = (q < (int)indLn.size()) ? indLn[q] : 0;
                int openDepth = 0;
                wchar_t qch = 0;
                int lim = std::clamp(ed.cur.col, 0, (int)indLn.size());
                for (int k = 0; k < lim; k++)
                {
                    wchar_t ch = indLn[k];
                    if (qch) { if (ch == L'\\' && k + 1 < lim) k++; else if (ch == qch) qch = 0; continue; }
                    if (ch == L'/' && k + 1 < lim && indLn[k + 1] == L'/') break;
                    if (ch == L'/' && k + 1 < lim && indLn[k + 1] == L'*')
                    {
                        size_t e = indLn.find(L"*/", k + 2);
                        if (e == std::wstring::npos || e >= (size_t)lim) break;
                        k = (int)e + 1;
                        continue;
                    }
                    if (ch == L'\'' && k > 0 && k + 1 < lim && iswalnum(indLn[k - 1]) && iswalnum(indLn[k + 1])) continue;
                    if (ch == L'"' || ch == L'\'') { qch = ch; continue; }
                    if (ch == L'{' || ch == L'(' || ch == L'[') openDepth++;
                    else if ((ch == L'}' || ch == L')' || ch == L']') && openDepth > 0) openDepth--;
                }
                bool open = openDepth > 0;
                wchar_t cp = closePair(prev);
                if (open && (prev == L'{' || prev == L'(' || prev == L'[') && cp != 0 && next == cp)
                {
                    insertText(L"\n" + ind + step + L"\n" + ind);
                    ed.cur.row--;
                    ed.cur.col = (int)(ind.size() + step.size());
                    ed.anc = ed.cur;
                }
                else
                {
                    if (open) ind += step;
                    insertText(L"\n" + ind);
                }
            }
            else insertText(L"\n" + ind);
        }
        else if (w == VK_TAB)
        {
            std::wstring step(gSet.tabSize, L' ');
            Pos a, b; selRange(a, b);
            if (hasSel() && (a.row != b.row || shift))
            {
                int r0 = a.row, r1 = (b.row > a.row && b.col == 0) ? (b.row - 1) : b.row;
                bool changed = false;
                for (int r = r0; r <= r1; r++)
                {
                    if (shift)
                    {
                        int rem = 0;
                        while (rem < gSet.tabSize && rem < (int)ed.lines[r].size() && ed.lines[r][rem] == L' ') rem++;
                        if (rem == 0 && !ed.lines[r].empty() && ed.lines[r][0] == L'\t') rem = 1;
                        if (rem > 0) { if (!changed) { pushUndo(); changed = true; } ed.lines[r].erase(0, rem); }
                    }
                    else { if (!changed) { pushUndo(); changed = true; } ed.lines[r].insert(0, step); }
                }
                if (changed) { ed.anc = {r0, 0}; ed.cur = {r1, (int)ed.lines[r1].size()}; ed.dirty = true; gVisValid = false; ed.blockCacheValid = false; gEdVer++; }
            }
            else if (shift)
            {
                std::wstring &ln = ed.lines[ed.cur.row];
                int rem = 0;
                while (rem < gSet.tabSize && rem < (int)ln.size() && ln[rem] == L' ') rem++;
                if (rem == 0 && !ln.empty() && ln[0] == L'\t') rem = 1;
                if (rem > 0) { pushUndo(); ln.erase(0, rem); ed.cur.col = std::max(0, ed.cur.col - rem); ed.anc = ed.cur; ed.dirty = true; gVisValid = false; ed.blockCacheValid = false; gEdVer++; }
            }
            else { pushUndo(); insertText(step); }
        }
        else if (w == VK_BACK)
        {
            if (ed.isBinary) return 0;
            if (hasSel() || ed.cur.col > 0 || ed.cur.row > 0)
            {
                pushUndo();
                if (hasSel()) deleteSelection();
                else if (ed.cur.col > 0)
                {
                    std::wstring &ln = ed.lines[ed.cur.row];
                    int ts = std::max(1, gSet.tabSize);
                    // Smart pair delete between empty (), [], {}, "", ''
                    if (gSet.autoClose && ed.cur.col < (int)ln.size() && closePair(ln[ed.cur.col - 1]) == ln[ed.cur.col])
                        ln.erase(ed.cur.col, 1);
                    if (allLeadingSpaces(ln, ed.cur.col))
                    {
                        int to = ((ed.cur.col - 1) / ts) * ts;
                        ln.erase(to, ed.cur.col - to);
                        ed.cur.col = to;
                    }
                    else ed.cur.col = eraseBeforeCodePoint(ln, ed.cur.col);
                    ed.anc = ed.cur; ed.dirty = true; gVisValid = false; ed.blockCacheValid = false; gEdVer++;
                }
                else if (ed.cur.row > 0)
                {
                    int prevLen = (int)ed.lines[ed.cur.row - 1].size();
                    ed.lines[ed.cur.row - 1] += ed.lines[ed.cur.row];
                    ed.lines.erase(ed.lines.begin() + ed.cur.row);
                    shiftFolds(ed.cur.row, -1);
                    ed.cur = {ed.cur.row - 1, prevLen}; ed.anc = ed.cur; ed.dirty = true; gVisValid = false; ed.blockCacheValid = false; gEdVer++;
                }
                updateAutocomplete();
            }
        }
        else if (w == VK_DELETE)
        {
            if (ed.isBinary) return 0;
            if (hasSel() || ed.cur.col < (int)ed.lines[ed.cur.row].size() || ed.cur.row + 1 < (int)ed.lines.size())
            {
                pushUndo();
                if (hasSel()) deleteSelection();
                else if (ed.cur.col < (int)ed.lines[ed.cur.row].size())
                {
                    std::wstring &ln = ed.lines[ed.cur.row];
                    int ts = std::max(1, gSet.tabSize);
                    int step = ts - (ed.cur.col % ts);
                    bool canDel = allLeadingSpaces(ln, ed.cur.col) && (ed.cur.col + step <= (int)ln.size());
                    if (canDel) for (int k = 0; k < step; k++) if (ln[ed.cur.col + k] != L' ') { canDel = false; break; }
                    if (canDel) ln.erase(ed.cur.col, step);
                    else ed.cur.col = eraseAtCodePoint(ln, ed.cur.col);
                    ed.dirty = true; gVisValid = false; ed.blockCacheValid = false; gEdVer++;
                }
                else if (ed.cur.row + 1 < (int)ed.lines.size()) { ed.lines[ed.cur.row] += ed.lines[ed.cur.row + 1]; ed.lines.erase(ed.lines.begin() + ed.cur.row + 1); shiftFolds(ed.cur.row + 1, -1); ed.dirty = true; gVisValid = false; ed.blockCacheValid = false; gEdVer++; }
                updateAutocomplete();
            }
        }
        else return 0;
        ensureCursorVisible();
        InvalidateRect(h, NULL, FALSE);
        return 0;
    }
    case WM_CLOSE:
        if (!confirmAllDirtyBuffers()) return 0;
        DestroyWindow(h);
        return 0;
    case WM_QUERYENDSESSION:
        if (hasAnyDirtyBuffer()) writeRecoverySnapshot(false);
        return TRUE;
    case WM_ENDSESSION:
        if (w && hasAnyDirtyBuffer()) writeRecoverySnapshot(false);
        return 0;
    case WM_DESTROY:
    {
        gClosing = true;
        KillTimer(h, 1);
        cancelInstDownload();
        stopRun();
        stopAllTerminals();
        waitRecoveryThread();
        bool instAlive = false, runAlive = false;
        HANDLE htInst = NULL, htRun = NULL;
        if (gInstCSInit) { EnterCriticalSection(&gInstCS); htInst = gInstThread; gInstThread = NULL; LeaveCriticalSection(&gInstCS); }
        if (gPipeCSInit) { EnterCriticalSection(&gPipeCS); htRun = gRunThread; gRunThread = NULL; LeaveCriticalSection(&gPipeCS); }
        if (htInst) { if (WaitForSingleObject(htInst, 2000) == WAIT_TIMEOUT) instAlive = true; else CloseHandle(htInst); }
        if (htRun) { if (WaitForSingleObject(htRun, 2000) == WAIT_TIMEOUT) runAlive = true; else CloseHandle(htRun); }
        if (gBackDC) { DeleteDC(gBackDC); gBackDC = NULL; }
        if (gBackBmp) { DeleteObject(gBackBmp); gBackBmp = NULL; }
        if (gEdCacheDC) { DeleteDC(gEdCacheDC); gEdCacheDC = NULL; }
        if (gEdCacheBmp) { DeleteObject(gEdCacheBmp); gEdCacheBmp = NULL; }
        if (gRowClipRgn) DeleteObject(gRowClipRgn);
        if (gFontCode) DeleteObject(gFontCode);
        if (gFontBold) DeleteObject(gFontBold);
        if (gFontTerm) DeleteObject(gFontTerm);
        if (gFontUI) DeleteObject(gFontUI);
        gPreviewImg.reset();
        if (gFontTiny) DeleteObject(gFontTiny);
        if (gPipeCSInit && !runAlive) { DeleteCriticalSection(&gPipeCS); gPipeCSInit = false; }
        if (gInstCSInit && !instAlive) { DeleteCriticalSection(&gInstCS); gInstCSInit = false; }
        if (gRecCSInit) { DeleteCriticalSection(&gRecCS); gRecCSInit = false; }
        PostQuitMessage(0);
        return 0;
    }
    }
    return DefWindowProcW(h, m, w, l);
}

int WINAPI wWinMain(HINSTANCE hi, HINSTANCE, LPWSTR lpCmdLine, int)
{
    if (auto fn = (BOOL(WINAPI *)(HANDLE))(void *)GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetProcessDpiAwarenessContext"))
        fn((HANDLE)-4); // DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2
    else
        SetProcessDPIAware();
    HDC sdc = GetDC(NULL); gDpi = GetDeviceCaps(sdc, LOGPIXELSX); ReleaseDC(NULL, sdc);
    timeBeginPeriod(1);
    InitializeCriticalSection(&gRecCS); gRecCSInit = true;
    GdiplusStartupInput gi; GdiplusStartup(&gGdiToken, &gi, NULL);
    loadDiskFonts();
    loadEmbeddedFont(101); // Google Sans Code Regular (fallback)
    loadSettings();
    rebuildFonts();
    gCompilerPath = resolveCompilerPath(gSet.compiler); // MinGW g++.exe (relative paths OK)
    bool fileArgLoaded = false, folderArgLoaded = false, newSession = false;
    if (lpCmdLine && lpCmdLine[0])
    {
        std::wstring arg = lpCmdLine;
        while (!arg.empty() && iswspace(arg.front())) arg.erase(arg.begin());
        while (!arg.empty() && iswspace(arg.back())) arg.pop_back();
        if (_wcsicmp(arg.c_str(), L"--new-session") == 0)
        {
            newSession = true;
            arg.clear();
        }
        else if (arg.size() >= 2 && arg.front() == L'"' && arg.back() == L'"')
            arg = arg.substr(1, arg.size() - 2);
        if (!arg.empty())
        {
            DWORD attr = GetFileAttributesW(arg.c_str());
            if (attr != INVALID_FILE_ATTRIBUTES)
            {
                if (attr & FILE_ATTRIBUTE_DIRECTORY) { openFolderRoot(arg); folderArgLoaded = true; }
                else { loadFileByPath(arg); fileArgLoaded = true; }
            }
        }
    }
    if (!newSession && !folderArgLoaded && !gSet.lastFolder.empty())
    {
        DWORD la = GetFileAttributesW(gSet.lastFolder.c_str());
        if (la != INVALID_FILE_ATTRIBUTES && (la & FILE_ATTRIBUTE_DIRECTORY))
            openFolderRoot(gSet.lastFolder, false);
    }
    if (!newSession && !fileArgLoaded && hasRecoveryFiles()) { loadRecoveredBuffer(); loadRecoveredSlots(); }
    if (!newSession && !fileArgLoaded && !folderArgLoaded) openStartMenu(0);

    WNDCLASSEXW wc{sizeof(wc)};
    wc.style = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hi;
    wc.hIcon = LoadIconW(hi, MAKEINTRESOURCEW(1));
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.lpszClassName = L"CatPP2";
    RegisterClassExW(&wc);

    int ww = dpx(1040), wh = dpx(660);
    int sx = (GetSystemMetrics(SM_CXSCREEN) - ww) / 2;
    int sy = (GetSystemMetrics(SM_CYSCREEN) - wh) / 2;
    HWND h = CreateWindowExW(0, L"CatPP2", L"CatPP",
                             WS_OVERLAPPEDWINDOW, sx, sy, ww, wh, NULL, NULL, hi, NULL);
    ShowWindow(h, SW_SHOW);
    UpdateWindow(h);

    MSG msg{};
    while (GetMessageW(&msg, NULL, 0, 0) > 0)
    {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    GdiplusShutdown(gGdiToken);
    timeEndPeriod(1);
    return 0;
}
