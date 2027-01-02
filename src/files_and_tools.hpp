// ---------------------------------------------------------------------------
// File I/O (Ctrl+O / Ctrl+S) & instant built-in picker (< 5 ms)
// ---------------------------------------------------------------------------
static std::wstring parentDirOf(const std::wstring &dir)
{
    std::wstring d = dir;
    while (d.size() > 3 && (d.back() == L'\\' || d.back() == L'/')) d.pop_back();
    size_t sl = d.find_last_of(L"\\/");
    if (sl == std::wstring::npos) return d;
    if (sl <= 2 && d.size() >= 2 && d[1] == L':') return d.substr(0, 3);
    return d.substr(0, sl);
}
static void loadPickerDir(const std::wstring &dir)
{
    std::wstring d = dir;
    while (d.size() > 3 && (d.back() == L'\\' || d.back() == L'/')) d.pop_back();
    DWORD attr = GetFileAttributesW(d.c_str());
    if (attr == INVALID_FILE_ATTRIBUTES || !(attr & FILE_ATTRIBUTE_DIRECTORY)) return;
    gPickDir = d;
    gPickPathBuf = d;
    gPickScroll = 0; gPickScrollAnim = 0.0; gPickSel = -1; gPickHover = -1; gPickLastClickIdx = -1;
    gPickList.clear();
    if (d.size() > 3) gPickList.push_back({L"..", parentDirOf(d), true});
    std::wstring pat = (d.back() == L'\\') ? (d + L"*") : (d + L"\\*");
    WIN32_FIND_DATAW fd{};
    HANDLE hf = FindFirstFileW(pat.c_str(), &fd);
    if (hf != INVALID_HANDLE_VALUE)
    {
        std::vector<PickEntry> dirs, files;
        do
        {
            std::wstring nm = fd.cFileName;
            if (nm == L"." || nm == L"..") continue;
            bool isDir = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
            if (gPickFolder && !isDir) continue;
            std::wstring full = (d.back() == L'\\') ? (d + nm) : (d + L"\\" + nm);
            if (isDir) dirs.push_back({nm, full, true});
            else files.push_back({nm, full, false});
        } while (FindNextFileW(hf, &fd));
        FindClose(hf);
        auto cmp = [](const PickEntry &a, const PickEntry &b) { return _wcsicmp(a.name.c_str(), b.name.c_str()) < 0; };
        std::sort(dirs.begin(), dirs.end(), cmp);
        std::sort(files.begin(), files.end(), cmp);
        gPickList.reserve(gPickList.size() + dirs.size() + files.size());
        for (auto &e : dirs) gPickList.push_back(std::move(e));
        for (auto &e : files) gPickList.push_back(std::move(e));
    }
}
static void openPicker(bool folder, bool save, bool fromStart)
{
    if (!fromStart) { gStartPickForDir = false; gStartPickForOpen = false; }
    gPickFolder = folder; gPickSave = save; gPickOpen = true; gPickPathEdit = false; gPickFileEdit = false;
    gPickSaveDone = false; gPickSaveResult.clear();
    gSettingsOpen = false; gShortcutsOpen = false; gQuickOpen = false; gStartOpen = false; gMenuOpen = -1; gCtxOpen = 0; gFindOpen = false; gReplaceOpen = false; gGotoOpen = false;
    std::wstring start = (save && !ed.path.empty()) ? parentDirOf(ed.path) : (!gExpRoot.empty() ? gExpRoot : L"");
    if (start.empty() && !ed.path.empty()) start = parentDirOf(ed.path);
    if (start.empty())
    {
        std::wstring prof = safeGetEnvVar(L"USERPROFILE");
        if (!prof.empty()) start = prof + L"\\Documents";
    }
    if (start.empty()) start = L"C:\\";
    loadPickerDir(start);
    gPickFileBuf.clear();
    if (save)
    {
        gPickFileBuf = L"main.cpp";
        if (!ed.path.empty())
        {
            size_t sl = ed.path.find_last_of(L"\\/");
            gPickFileBuf = (sl == std::wstring::npos) ? ed.path : ed.path.substr(sl + 1);
        }
        gPickFileEdit = true;
        syncInCursor(8, gPickFileBuf, true);
    }
    InvalidateRect(hMain, NULL, FALSE);
    UpdateWindow(hMain);
}
static void openRecentProject(RecentProject rp)
{
    gStartOpen = false; gStartEditField = 0; gStartSelProj = 0;
    recordRecentProject(rp.path, rp.name, rp.label);
    openFolderRoot(rp.path);
    std::wstring autoSln = (rp.label == L"OpenGL (VS C++)") ? findSlnInDir(rp.path) : L"";
    if (!autoSln.empty())
    {
        activateSolution(autoSln, false);
        std::wstring mc = joinPath(rp.path, L"src\\main.cpp");
        loadFileByPath(fileExists(mc) ? mc : autoSln);
    }
    else if (fileExists(joinPath(rp.path, L"main.py"))) loadFileByPath(joinPath(rp.path, L"main.py"));
    else if (fileExists(joinPath(rp.path, L"src\\main.cpp"))) loadFileByPath(joinPath(rp.path, L"src\\main.cpp"));
}
static void closePicker()
{
    gPickOpen = false; gPickPathEdit = false; gPickFileEdit = false; gPickSave = false;
    gPickPinDragIdx = -1; gPickPinDropIdx = -1; gPickPinDragging = false;
    if (gStartPickForDir || gStartPickForOpen)
    {
        gStartOpen = true;
        gStartPickForDir = gStartPickForOpen = false;
    }
}
static void commitPicker(const std::wstring &path, bool isDir, bool openNow = false)
{
    if (gPickSave)
    {
        if (isDir) { loadPickerDir(path); InvalidateRect(hMain, NULL, FALSE); }
        return;
    }
    if (gPickFolder)
    {
        if (!openNow && isDir) { loadPickerDir(path); InvalidateRect(hMain, NULL, FALSE); return; }
        std::wstring target = isDir ? path : gPickDir;
        bool forDir = gStartPickForDir, forOpen = gStartPickForOpen;
        gStartPickForDir = gStartPickForOpen = false;
        closePicker();
        if (forDir)
        {
            gStartDir = target;
            gStartOpen = true;
            gStartPage = 0;
            gStartEditField = 13;
            syncInCursor(13, gStartDir, true);
        }
        else if (forOpen)
        {
            gStartOpen = false;
            recordRecentProject(target, L"", detectProjectLabel(target));
            openFolderRoot(target);
        }
        else
        {
            recordRecentProject(target, L"", detectProjectLabel(target));
            openFolderRoot(target);
        }
        InvalidateRect(hMain, NULL, FALSE);
        UpdateWindow(hMain);
    }
    else if (isDir)
    {
        loadPickerDir(path);
        InvalidateRect(hMain, NULL, FALSE);
    }
    else
    {
        closePicker();
        loadFileByPath(path);
        InvalidateRect(hMain, NULL, FALSE);
        UpdateWindow(hMain);
    }
}
static void savePickerCommit()
{
    std::wstring nm = gPickFileBuf;
    while (!nm.empty() && iswspace(nm.front())) nm.erase(nm.begin());
    while (!nm.empty() && iswspace(nm.back())) nm.pop_back();
    if (nm.empty()) { showAppModal(L"Enter a file name.", L"Save File", MB_OK | MB_ICONWARNING); return; }
    std::wstring full;
    if (nm.find_first_of(L"\\/:") != std::wstring::npos)
    {
        full = nm;
        for (auto &c : full) if (c == L'/') c = L'\\';
        if (full.size() >= 2 && iswalpha(full[0]) && full[1] == L':' && (full.size() == 2 || full[2] != L'\\'))
        { showAppModal(L"Invalid path. Use a full path (e.g. C:\\folder\\file).", L"CatPP", MB_OK | MB_ICONWARNING); return; }
        bool isUnc = (full.size() >= 2 && full[0] == L'\\' && full[1] == L'\\');
        bool isRooted = (full.size() >= 1 && full[0] == L'\\') ||
                        (full.size() >= 3 && iswalpha(full[0]) && full[1] == L':' && full[2] == L'\\');
        if (!isUnc && !isRooted) full = joinPath(gPickDir, full);
        else if (!isUnc && full.size() >= 1 && full[0] == L'\\' && gPickDir.size() >= 2 && gPickDir[1] == L':')
            full = gPickDir.substr(0, 2) + full;
    }
    else
    {
        if (!isValidWinName(nm)) { showAppModal(L"Invalid file name.", L"CatPP", MB_OK | MB_ICONWARNING); return; }
        full = joinPath(gPickDir, nm);
    }
    size_t sl = full.find_last_of(L'\\');
    std::wstring leaf = (sl == std::wstring::npos) ? full : full.substr(sl + 1);
    std::wstring dir = (sl == std::wstring::npos) ? L"" : ((sl <= 2 && full.size() >= 2 && full[1] == L':') ? full.substr(0, 3) : full.substr(0, sl));
    if (!isValidWinName(leaf)) { showAppModal(L"Invalid file name.", L"CatPP", MB_OK | MB_ICONWARNING); return; }
    DWORD da = dir.empty() ? INVALID_FILE_ATTRIBUTES : GetFileAttributesW(dir.c_str());
    if (da == INVALID_FILE_ATTRIBUTES || !(da & FILE_ATTRIBUTE_DIRECTORY))
    { showAppModal(L"Folder does not exist.", L"CatPP", MB_OK | MB_ICONWARNING); return; }
    DWORD at = GetFileAttributesW(full.c_str());
    if (at != INVALID_FILE_ATTRIBUTES && (at & FILE_ATTRIBUTE_DIRECTORY)) { loadPickerDir(full); InvalidateRect(hMain, NULL, FALSE); return; }
    if (at != INVALID_FILE_ATTRIBUTES)
    {
        std::wstring msg = L"\"" + leaf + L"\" already exists.\r\nDo you want to replace it?";
        if (showAppModal(msg, L"Confirm Save As", MB_YESNO | MB_ICONWARNING) != IDYES) return;
    }
    gPickSaveResult = full; gPickSaveDone = true;
    closePicker();
    InvalidateRect(hMain, NULL, FALSE);
}
static bool pickSavePath(std::wstring &out)
{
    openPicker(false, true);
    MSG msg{};
    while (gPickOpen && !gPickSaveDone && IsWindow(hMain))
    {
        BOOL r = GetMessageW(&msg, NULL, 0, 0);
        if (r <= 0) { if (r == 0) PostQuitMessage((int)msg.wParam); break; }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    if (!gPickSaveDone) { closePicker(); return false; }
    out = gPickSaveResult;
    return true;
}
static void openFileDialog()
{
    openPicker(false);
}

static void syncRecoveryAfterDocChange()
{
    if (!hasAnyDirtyBuffer()) clearRecoveryFiles();
    else { writeRecoverySnapshot(false); gRecoveredNotice = false; }
}
static bool formatBufferOnSave()
{
    if (ed.isBinary || ed.isImage || ed.flcType != 0 || ed.lang == LANG_PLAIN || ed.lines.empty() || ed.lines.size() > 20000) return false;
    bool changed = false;
    bool undoPushed = false;
    auto markChanged = [&]() {
        if (!undoPushed) { pushUndo(); undoPushed = true; }
        changed = true;
    };
    bool braceLang = (ed.lang == LANG_CPP || ed.lang == LANG_OBJC || ed.lang == LANG_GLSL ||
                      ed.lang == LANG_HLSL || ed.lang == LANG_JS || ed.lang == LANG_CSS || ed.lang == LANG_JSON);
    int ts = std::max(1, gSet.tabSize);
    bool inBlk = false;
    int rawDelim = -1;
    int braceDepth = 0;
    if (braceLang) ensureLexCache();
    for (size_t r = 0; r < ed.lines.size(); r++)
    {
        std::wstring &ln = ed.lines[r];
        if (ln.size() > 8000) continue;
        size_t scanStart = 0;
        bool insideRaw = (rawDelim >= 0);
        if (braceLang && r < ed.lexAt.size())
        {
            inBlk = (ed.lexAt[r].inBlock != 0);
            rawDelim = ed.lexAt[r].rawDelimId;
            insideRaw = (rawDelim >= 0);
        }
        if (insideRaw)
        {
            // Resume scanning after closing raw-string delimiter on the same line
            const std::wstring &dm = rawDelimStr(rawDelim);
            size_t er = findRawStringEnd(ln, 0, dm);
            if (er == std::wstring::npos) continue;
            scanStart = er + 1 + dm.size();
            rawDelim = -1;
            insideRaw = false;
            inBlk = false;
        }
        // Strip trailing spaces/tabs (preserve Markdown two-space hard line breaks)
        size_t keep = ln.size();
        while (keep > 0 && (ln[keep - 1] == L' ' || ln[keep - 1] == L'\t' || ln[keep - 1] == L'\r')) keep--;
        if (ed.lang == LANG_MD && ln.size() - keep == 2 && keep > 0 && ln[keep] == L' ' && ln[keep + 1] == L' ')
            keep = ln.size();
        if (keep < ln.size()) { markChanged(); ln.resize(keep); }
        if (!braceLang) continue;
        if (scanStart == 0 && !inBlk)
        {
            size_t fn = ln.find_first_not_of(L" \t");
            if (fn == std::wstring::npos)
            {
                if (!ln.empty()) { markChanged(); ln.clear(); }
                continue;
            }
            // Only re-indent lines starting at safe boundaries; leave preprocessor directives flush-left
            int target = braceDepth;
            wchar_t fc = ln[fn];
            if (fc == L'}' || fc == L']') target = std::max(0, target - 1);
            else if (ed.lang == LANG_CPP && fc == L'#') target = 0;
            else if (ed.lang == LANG_CPP && (ln.compare(fn, 5, L"case ") == 0 || ln.compare(fn, 8, L"default:") == 0 ||
                     ln.compare(fn, 7, L"public:") == 0 || ln.compare(fn, 8, L"private:") == 0 || ln.compare(fn, 10, L"protected:") == 0))
                target = std::max(0, target - 1);
            std::wstring want((size_t)(target * ts), L' ');
            std::wstring curInd = ln.substr(0, fn);
            if (curInd != want)
            {
                markChanged();
                int delta = (int)want.size() - (int)fn;
                ln.replace(0, fn, want);
                if (ed.cur.row == (int)r && ed.cur.col >= (int)fn) ed.cur.col = std::max(0, ed.cur.col + delta);
                else if (ed.cur.row == (int)r) ed.cur.col = std::min(ed.cur.col, (int)want.size());
                if (ed.anc.row == (int)r && ed.anc.col >= (int)fn) ed.anc.col = std::max(0, ed.anc.col + delta);
                else if (ed.anc.row == (int)r) ed.anc.col = std::min(ed.anc.col, (int)want.size());
            }
        }
        // Advance braceDepth using comment/string-aware scan (carries inBlk across line start)
        wchar_t qs = 0;
        bool lineBlk = inBlk;
        for (size_t i = scanStart; i < ln.size(); i++)
        {
            wchar_t c = ln[i];
            if (lineBlk) { if (c == L'*' && i + 1 < ln.size() && ln[i + 1] == L'/') { lineBlk = false; i++; } continue; }
            if (qs) { if (c == L'\\' && i + 1 < ln.size()) i++; else if (c == qs) qs = 0; continue; }
            if (ed.lang != LANG_JSON && ed.lang != LANG_CSS && c == L'/' && i + 1 < ln.size() && ln[i + 1] == L'/') break;
            if (ed.lang != LANG_JSON && c == L'/' && i + 1 < ln.size() && ln[i + 1] == L'*') { lineBlk = true; i++; continue; }
            if (ed.lang != LANG_JSON && c == L'\'' && i > 0 && i + 1 < ln.size() && iswalnum(ln[i - 1]) && iswalnum(ln[i + 1])) continue;
            if (c == L'"' || (ed.lang != LANG_JSON && c == L'\'')) { qs = c; continue; }
            if ((ed.lang == LANG_CPP || ed.lang == LANG_OBJC) && c == L'R')
            {
                std::wstring dm; size_t bs = 0;
                if (isRawStringStart(ln, i, dm, bs))
                {
                    size_t er = findRawStringEnd(ln, bs, dm);
                    if (er == std::wstring::npos) break;
                    i = er + 1 + dm.size();
                    continue;
                }
            }
            if (c == L'{') braceDepth++;
            else if (c == L'}' && braceDepth > 0) braceDepth--;
        }
        inBlk = lineBlk;
    }
    while (ed.lines.size() > 1 && ed.lines.back().empty() && ed.lines[ed.lines.size() - 2].empty())
    { markChanged(); ed.lines.pop_back(); }
    if (changed)
    {
        clampPos(ed.cur); clampPos(ed.anc);
        ed.blockCacheValid = false; gVisValid = false; gEdVer++;
    }
    return changed;
}
static bool saveFile(bool forceAs)
{
    if (ed.isBinary) return false;
    std::wstring p = ed.path;
    if (p.empty() || forceAs)
    {
        if (!pickSavePath(p)) return false;
    }
    int dupSlot = findBufSlot(p);
    if (dupSlot >= 0 && gBufCache[dupSlot].dirty && _wcsicmp(p.c_str(), ed.path.c_str()) != 0)
    {
        if (showAppModal(L"Another open tab has unsaved changes for this file.\r\nOverwrite it and discard those changes?",
                         L"Confirm Save As", MB_YESNO | MB_ICONWARNING) != IDYES)
            return false;
    }
    Lang oldLang = ed.lang;
    bool wasUntitled = ed.path.empty();
    if (wasUntitled) ed.lang = langFromPath(p);
    size_t undoBefore = ed.undo.size();
    bool didFmt = formatBufferOnSave();
    long long savedBytes = 0;
    if (!writeLinesAtomic(p, ed.lines, &savedBytes))
    {
        if (didFmt && ed.undo.size() > undoBefore)
        {
            Snapshot s = std::move(ed.undo.back());
            ed.undo.pop_back();
            ed.lines = std::move(s.lines);
            ed.cur = s.cur; ed.anc = s.anc; ed.dirty = s.dirty;
            ed.blockCacheValid = false; gVisValid = false; gEdVer++;
        }
        if (wasUntitled) ed.lang = oldLang;
        showAppModal(L"Could not save file.", L"CatPP", MB_OK | MB_ICONERROR);
        return false;
    }
    dupSlot = findBufSlot(p);
    if (dupSlot >= 0) gBufCache.erase(gBufCache.begin() + dupSlot);
    std::wstring ext = fileExtLower(p);
    ed.path = p;
    ed.lang = langFromPath(p);
    ed.flcType = flcTypeFromExt(ext);
    ed.isCpp = (ed.lang == LANG_CPP);
    ed.fileSizeBytes = savedBytes;
    ed.diskMtime = fileMtime(p);
    if (!hasDocPreview()) gDocPreview = false;
    ed.blockCacheValid = false;
    ed.dirty = false; ed.acOpen = false; ed.acList.clear();
    gEdVer++;
    gLastRecoveryVer = gEdVer;
    touchFileTab(p);
    touchMru(p);
    syncRecoveryAfterDocChange();
    InvalidateRect(hMain, NULL, FALSE);
    return true;
}
static bool confirmDiscardChanges()
{
    if (!ed.dirty || ed.isBinary) return true;
    std::wstring msg = L"Save changes to " + docName() + L"?";
    int r = showAppModal(msg, L"CatPP", MB_YESNOCANCEL | MB_ICONWARNING);
    if (r == IDYES) return saveFile(false);
    if (r != IDNO) return false;
    ed.dirty = false; ed.acOpen = false; ed.acList.clear();
    syncRecoveryAfterDocChange();
    return true;
}
static bool newEmptyBuffer()
{
    if (!confirmDiscardChanges()) return false;
    syncRecoveryAfterDocChange();
    ed.undo.clear(); ed.redo.clear();
    gPreviewImg.reset();
    gPreviewW = gPreviewH = 0;
    ed.lines = {L""};
    ed.cur = ed.anc = {0, 0};
    ed.scrollY = ed.targetScrollY = ed.scrollX = 0;
    ed.path.clear();
    clearFolds();
    ed.dirty = false; ed.acOpen = false; ed.acList.clear();
    ed.isBinary = false;
    ed.isImage = false;
    ed.binReason.clear();
    ed.isCpp = true;
    ed.flcType = 0;
    ed.lang = LANG_CPP;
    ed.blockCacheValid = false;
    ed.lexAt.clear(); ed.rawDelims.clear(); ed.rawOpenLang.clear();
    ed.fileSizeBytes = 0;
    ed.diskMtime = 0;
    gFlcSource = false; gFlcPanX = gFlcPanY = 0.0f; gFlcZoom = 1.0f;
    gDocPreview = false; gMdScroll = 0; gMdScrollAnim = 0.0; gMdWheelAcc = 0; gPrevToggleAlpha = 0.0f; gPrevHoverZone = false;
    gSvgPanX = gSvgPanY = 0.0f; gSvgZoom = 1.0f;
    gCaretLeadX = gCaretTrailX = gCaretLeadY = gCaretTrailY = -1.0f;
    gVisValid = false;
    gEdVer++;
    gLastRecoveryVer = gEdVer;
    return true;
}
struct FileTabInfo { std::wstring path, label; bool dirty = false, active = false; };
static std::vector<FileTabInfo> collectFileTabs()
{
    std::vector<FileTabInfo> out;
    auto leaf = [](const std::wstring &p) {
        size_t sl = p.find_last_of(L"\\/");
        return (sl == std::wstring::npos) ? p : p.substr(sl + 1);
    };
    if (!ed.path.empty()) touchFileTab(ed.path);
    for (size_t i = 0; i < gFileTabOrder.size();)
    {
        const std::wstring &p = gFileTabOrder[i];
        bool isAct = (!ed.path.empty() && _wcsicmp(p.c_str(), ed.path.c_str()) == 0);
        int slot = isAct ? -1 : findBufSlot(p);
        if (!isAct && slot < 0) { gFileTabOrder.erase(gFileTabOrder.begin() + i); continue; }
        out.push_back({p, leaf(p), isAct ? ed.dirty : gBufCache[slot].dirty, isAct});
        i++;
    }
    if (ed.path.empty())
        out.push_back({L"", L"Untitled-1", ed.dirty, true});
    return out;
}
static void closeFileTab(const std::wstring &p)
{
    if (p.empty() || (!ed.path.empty() && _wcsicmp(p.c_str(), ed.path.c_str()) == 0))
    {
        if (!confirmDiscardChanges()) return;
        std::vector<FileTabInfo> tabs = collectFileTabs();
        int idx = -1;
        for (size_t i = 0; i < tabs.size(); i++) if (tabs[i].active) { idx = (int)i; break; }
        std::wstring nextPath;
        if (idx >= 0)
        {
            if (idx + 1 < (int)tabs.size() && !tabs[idx + 1].path.empty()) nextPath = tabs[idx + 1].path;
            else if (idx > 0 && !tabs[idx - 1].path.empty()) nextPath = tabs[idx - 1].path;
        }
        removeFileTab(p);
        ed.dirty = false;
        if (!nextPath.empty()) loadFileByPath(nextPath, false);
        else newEmptyBuffer();
        InvalidateRect(hMain, NULL, FALSE);
        return;
    }
    int slot = findBufSlot(p);
    if (slot < 0) { removeFileTab(p); InvalidateRect(hMain, NULL, FALSE); return; }
    if (gBufCache[slot].dirty)
    {
        size_t sl = p.find_last_of(L"\\/");
        std::wstring nm = (sl == std::wstring::npos) ? p : p.substr(sl + 1);
        int r = showAppModal(L"Save changes to " + nm + L"?", L"CatPP", MB_YESNOCANCEL | MB_ICONWARNING);
        if (r == IDYES)
        {
            if (!writeLinesAtomic(p, gBufCache[slot].lines, nullptr))
            { showAppModal(L"Could not save file.", L"CatPP", MB_OK | MB_ICONERROR); return; }
        }
        else if (r != IDNO) return;
    }
    gBufCache.erase(gBufCache.begin() + slot);
    removeFileTab(p);
    syncRecoveryAfterDocChange();
    InvalidateRect(hMain, NULL, FALSE);
}
static void undoStep()
{
    if (ed.isBinary || ed.undo.empty()) return;
    ed.redo.push_back({ed.lines, ed.cur, ed.anc, ed.dirty});
    auto s = std::move(ed.undo.back()); ed.undo.pop_back();
    if (s.lines.size() != ed.lines.size()) clearFolds();
    ed.lines = std::move(s.lines); ed.cur = s.cur; ed.anc = s.anc; ed.dirty = s.dirty;
    ed.acOpen = false; ed.acList.clear();
    clampPos(ed.cur); clampPos(ed.anc);
    ed.blockCacheValid = false; gVisValid = false; gEdVer++;
    ensureCursorVisible();
}
static void redoStep()
{
    if (ed.isBinary || ed.redo.empty()) return;
    ed.undo.push_back({ed.lines, ed.cur, ed.anc, ed.dirty});
    auto s = std::move(ed.redo.back()); ed.redo.pop_back();
    if (s.lines.size() != ed.lines.size()) clearFolds();
    ed.lines = std::move(s.lines); ed.cur = s.cur; ed.anc = s.anc; ed.dirty = s.dirty;
    ed.acOpen = false; ed.acList.clear();
    clampPos(ed.cur); clampPos(ed.anc);
    ed.blockCacheValid = false; gVisValid = false; gEdVer++;
    ensureCursorVisible();
}
static void toggleComment()
{
    if (ed.isBinary) return;
    int r0 = ed.cur.row, r1 = ed.cur.row;
    if (hasSel())
    {
        Pos a, b; selRange(a, b);
        r0 = a.row; r1 = b.row;
        if (b.row > a.row && b.col == 0) r1--;
    }
    if (ed.lang == LANG_MD || ed.lang == LANG_HTML || ed.lang == LANG_JSON || ed.lang == LANG_CSS) return;
    const wchar_t *pfx = (ed.lang == LANG_PY || ed.lang == LANG_PS1 || ed.lang == LANG_CMAKE || ed.lang == LANG_IN) ? L"#" : (ed.lang == LANG_BAT ? L"::" : L"//");
    size_t plen = wcslen(pfx);
    bool addComment = false;
    for (int r = r0; r <= r1; r++)
    {
        size_t fn = ed.lines[r].find_first_not_of(L" \t");
        if (fn != std::wstring::npos && ed.lines[r].compare(fn, plen, pfx) != 0) { addComment = true; break; }
    }
    pushUndo();
    for (int r = r0; r <= r1; r++)
    {
        std::wstring &ln = ed.lines[r];
        size_t fn = ln.find_first_not_of(L" \t");
        if (addComment)
        {
            if (fn != std::wstring::npos || r0 == r1)
                ln.insert(fn == std::wstring::npos ? 0 : fn, std::wstring(pfx) + L" ");
        }
        else if (fn != std::wstring::npos && ln.compare(fn, plen, pfx) == 0)
            ln.erase(fn, (fn + plen < ln.size() && ln[fn + plen] == L' ') ? plen + 1 : plen);
    }
    clampPos(ed.cur); clampPos(ed.anc);
    ed.dirty = true; gVisValid = false; ed.blockCacheValid = false; gEdVer++;
}
static void moveActiveLine(HWND h, int dir)
{
    if (ed.isBinary) return;
    int r = ed.cur.row, nr = r + dir;
    if (nr < 0 || nr >= (int)ed.lines.size()) return;
    pushUndo();
    std::swap(ed.lines[r], ed.lines[nr]);
    ed.cur.row = ed.anc.row = nr;
    clampPos(ed.cur); clampPos(ed.anc);
    ed.dirty = true;
    gVisValid = false; ed.blockCacheValid = false; gEdVer++;
    ensureCursorVisible();
    InvalidateRect(h, NULL, FALSE);
}
static bool copyTextToClipboard(HWND h, const std::wstring &s)
{
    if (s.empty() || !OpenClipboard(h)) return false;
    EmptyClipboard();
    HGLOBAL mem = GlobalAlloc(GMEM_MOVEABLE, (s.size() + 1) * sizeof(wchar_t));
    bool ok = false;
    if (mem)
    {
        if (void *dst = GlobalLock(mem))
        {
            memcpy(dst, s.c_str(), (s.size() + 1) * sizeof(wchar_t));
            GlobalUnlock(mem);
            ok = (SetClipboardData(CF_UNICODETEXT, mem) != NULL);
        }
        if (!ok) GlobalFree(mem);
    }
    CloseClipboard();
    return ok;
}
static std::vector<ShellOpt> detectShells()
{
    std::vector<ShellOpt> out;
    wchar_t buf[MAX_PATH] = {};
    if (SearchPathW(NULL, L"pwsh.exe", NULL, MAX_PATH, buf, NULL))
        out.push_back({L"pwsh", L"PowerShell 7", L"\"" + std::wstring(buf) + L"\" -NoLogo", L""});
    if (SearchPathW(NULL, L"powershell.exe", NULL, MAX_PATH, buf, NULL))
        out.push_back({L"powershell", L"PowerShell", L"\"" + std::wstring(buf) + L"\" -NoLogo", L""});
    if (GetEnvironmentVariableW(L"ComSpec", buf, MAX_PATH) > 0 && fileExists(buf))
        out.push_back({L"cmd", L"CMD", L"\"" + std::wstring(buf) + L"\" /Q", L""});
    else
        out.push_back({L"cmd", L"CMD", L"cmd.exe /Q", L""});
    // Non-TTY prompt loop avoids bash -i job-control/ioctl clutter while keeping --login env and real stderr.
    auto bashLoopArgs = [](const wchar_t *prefix) -> std::wstring {
        std::wstring pfx = (prefix && prefix[0]) ? (std::wstring(prefix) + L" ") : L"";
        return L" --login -c \"set +m; while true; do _d=\\\"${PWD##*/}\\\"; [ -z \\\"$_d\\\" ] && _d=\\\"$PWD\\\"; "
               L"printf \\\"" + pfx + L"%s $ \\\" \\\"$_d\\\"; IFS= read -r __c || break; "
               L"[ -n \\\"$__c\\\" ] && eval \\\"$__c\\\"; done\"";
    };
    std::wstring gitBash;
    std::wstring gbCands[2] = {L"C:\\Program Files\\Git\\bin\\bash.exe", L"C:\\Program Files (x86)\\Git\\bin\\bash.exe"};
    for (const auto &c : gbCands) if (fileExists(c)) { gitBash = c; break; }
    if (gitBash.empty() && SearchPathW(NULL, L"git.exe", NULL, MAX_PATH, buf, NULL))
    {
        std::wstring d = dirOfPath(dirOfPath(buf));
        std::wstring tryB = joinPath(d, L"bin\\bash.exe");
        if (fileExists(tryB)) gitBash = tryB;
    }
    if (!gitBash.empty())
        out.push_back({L"gitbash", L"Git Bash", L"\"" + gitBash + L"\"" + bashLoopArgs(L""), L"TERM=dumb\nCHERE_INVOKING=1"});
    if (fileExists(L"C:\\msys64\\usr\\bin\\bash.exe"))
    {
        auto hasDir = [](const wchar_t *p) { DWORD a = GetFileAttributesW(p); return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY); };
        if (hasDir(L"C:\\msys64\\mingw64"))
            out.push_back({L"msys2", L"MSYS2 MinGW64", L"\"C:\\msys64\\usr\\bin\\bash.exe\"" + bashLoopArgs(L"[MINGW64]"), L"MSYSTEM=MINGW64\nCHERE_INVOKING=1\nTERM=dumb"});
        if (hasDir(L"C:\\msys64\\ucrt64"))
            out.push_back({L"msys2_ucrt", L"MSYS2 UCRT64", L"\"C:\\msys64\\usr\\bin\\bash.exe\"" + bashLoopArgs(L"[UCRT64]"), L"MSYSTEM=UCRT64\nCHERE_INVOKING=1\nTERM=dumb"});
        out.push_back({L"msys2_msys", L"MSYS2", L"\"C:\\msys64\\usr\\bin\\bash.exe\"" + bashLoopArgs(L"[MSYS]"), L"MSYSTEM=MSYS\nCHERE_INVOKING=1\nTERM=dumb"});
    }
    if (SearchPathW(NULL, L"wsl.exe", NULL, MAX_PATH, buf, NULL))
    {
        HKEY hk = NULL;
        DWORD subs = 0;
        if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Lxss", 0, KEY_READ, &hk) == ERROR_SUCCESS)
        {
            RegQueryInfoKeyW(hk, NULL, NULL, NULL, &subs, NULL, NULL, NULL, NULL, NULL, NULL, NULL);
            RegCloseKey(hk);
        }
        if (subs > 0) out.push_back({L"wsl", L"WSL", buf, L""});
    }
    return out;
}
static const wchar_t *shortShellLabel(const std::wstring &lbl)
{
    if (lbl == L"PowerShell 7") return L"pwsh";
    if (lbl == L"PowerShell") return L"ps";
    if (lbl == L"CMD") return L"cmd";
    if (lbl == L"Git Bash") return L"bash";
    if (lbl == L"MSYS2 MinGW64") return L"mingw64";
    if (lbl == L"MSYS2 UCRT64") return L"ucrt64";
    if (lbl == L"MSYS2") return L"msys";
    if (lbl == L"WSL") return L"wsl";
    return L"sh";
}
static const ShellOpt &resolveShellFor(const std::wstring &shellId, std::wstring &outLabel)
{
    gTermShells = detectShells();
    for (const auto &s : gTermShells)
        if (!shellId.empty() && _wcsicmp(s.id.c_str(), shellId.c_str()) == 0)
        { outLabel = s.label; return s; }
    outLabel = gTermShells[0].label;
    return gTermShells[0];
}
static void startTerminal(TermTab &tb)
{
    if (tb.started) return;
    const ShellOpt &sh = resolveShellFor(tb.shellId.empty() ? gSet.termShell : tb.shellId, tb.shellLabel);
    tb.shellId = sh.id;
    std::wstring cwd = gExpRoot;
    if (cwd.empty() && !ed.path.empty()) { size_t sl = ed.path.find_last_of(L"\\/"); if (sl != std::wstring::npos) cwd = ed.path.substr(0, sl); }
    if (cwd.empty()) cwd = exeDir();
    HANDLE hR = NULL, proc = NULL, stdinW = NULL, job = createKillOnCloseJob();
    uint64_t gen = 0;
    if (spawnPiped(sh.cmd, cwd, proc, stdinW, hR, L"", job, false, sh.extraEnv))
    {
        if (gPipeCSInit) EnterCriticalSection(&gPipeCS);
        tb.proc = proc; tb.stdinW = stdinW; tb.job = job; tb.started = true; gen = ++gNextTermGen; tb.gen = gen;
        if (gPipeCSInit) LeaveCriticalSection(&gPipeCS);
        auto *ctx = new TermReadCtx{hR, gen};
        HANDLE ht = CreateThread(NULL, 0, termReaderProc, ctx, 0, NULL);
        if (ht) CloseHandle(ht);
        else { delete ctx; CloseHandle(hR); stopTerminal(tb); }
    }
    else
    {
        if (job) CloseHandle(job);
        uint64_t fgen = 0;
        if (gPipeCSInit) EnterCriticalSection(&gPipeCS);
        fgen = ++gNextTermGen; tb.gen = fgen;
        if (gPipeCSInit) LeaveCriticalSection(&gPipeCS);
        appendPipeUtf8(true, "[failed to start " + toUtf8(sh.label) + "]\n", fgen);
    }
}
static void addTermTab(const std::wstring &shellId = L"")
{
    if ((int)gTermTabs.size() >= kMaxTermTabs) return;
    auto tb = std::make_unique<TermTab>();
    tb->shellId = shellId.empty() ? gSet.termShell : shellId;
    if (gPipeCSInit) EnterCriticalSection(&gPipeCS);
    gTermTabs.push_back(std::move(tb));
    gTermIdx = (int)gTermTabs.size() - 1;
    if (gPipeCSInit) LeaveCriticalSection(&gPipeCS);
    startTerminal(*gTermTabs[gTermIdx]);
}
static void closeTermTab(int idx)
{
    if (idx < 0 || idx >= (int)gTermTabs.size()) return;
    stopTerminal(*gTermTabs[idx]);
    if (gPipeCSInit) EnterCriticalSection(&gPipeCS);
    gTermTabs.erase(gTermTabs.begin() + idx);
    if (gTermTabs.empty()) gTermIdx = 0;
    else if (gTermIdx >= (int)gTermTabs.size()) gTermIdx = (int)gTermTabs.size() - 1;
    else if (idx < gTermIdx) gTermIdx--;
    if (gPipeCSInit) LeaveCriticalSection(&gPipeCS);
    if (gTermTabs.empty()) { gSecOpen = false; gSecFocus = 0; }
}
static void startNewSession()
{
    wchar_t exe[MAX_PATH] = {};
    if (GetModuleFileNameW(NULL, exe, MAX_PATH) == 0) return;
    std::wstring cmd = L"\"" + std::wstring(exe) + L"\" --new-session";
    std::vector<wchar_t> buf(cmd.begin(), cmd.end()); buf.push_back(0);
    STARTUPINFOW si{sizeof(si)};
    PROCESS_INFORMATION pi{};
    if (CreateProcessW(exe, buf.data(), NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi))
    { CloseHandle(pi.hThread); CloseHandle(pi.hProcess); }
}
static bool confirmAllDirtyBuffers()
{
    bool saveActive = false, discardActive = false;
    if (ed.dirty && !ed.isBinary)
    {
        int r = showAppModal(L"Save changes to " + docName() + L"?", L"CatPP", MB_YESNOCANCEL | MB_ICONWARNING);
        if (r == IDYES) saveActive = true;
        else if (r == IDNO) discardActive = true;
        else return false;
    }
    std::vector<std::wstring> toSavePaths, toDiscardPaths;
    for (size_t i = 0; i < gBufCache.size(); i++)
    {
        const auto &s = gBufCache[i];
        if (!s.dirty || s.isBinary) continue;
        size_t sl = s.path.find_last_of(L"\\/");
        std::wstring nm = (sl == std::wstring::npos) ? s.path : s.path.substr(sl + 1);
        int r = showAppModal(L"Save changes to " + nm + L"?", L"CatPP", MB_YESNOCANCEL | MB_ICONWARNING);
        if (r == IDYES) toSavePaths.push_back(s.path);
        else if (r == IDNO) toDiscardPaths.push_back(s.path);
        else return false;
    }
    if (saveActive && !saveFile(false)) return false;
    for (const auto &targetPath : toSavePaths)
    {
        int slot = findBufSlot(targetPath);
        if (slot < 0) continue;
        if (targetPath.empty())
        {
            saveActiveToCache();
            if (!restoreFromCache(targetPath) || !saveFile(false)) return false;
        }
        else
        {
            auto &s = gBufCache[slot];
            long long nBytes = 0;
            if (!writeLinesAtomic(s.path, s.lines, &nBytes))
            { showAppModal(L"Could not save " + s.path + L".", L"CatPP", MB_OK | MB_ICONERROR); return false; }
            s.fileSizeBytes = nBytes; s.diskMtime = fileMtime(s.path); s.dirty = false;
        }
    }
    if (discardActive) { ed.dirty = false; ed.acOpen = false; ed.acList.clear(); }
    for (const auto &targetPath : toDiscardPaths)
    {
        int slot = findBufSlot(targetPath);
        if (slot >= 0) gBufCache[slot].dirty = false;
    }
    syncRecoveryAfterDocChange();
    return true;
}
static void filterQuickSwitch()
{
    gQuickFiltered.clear();
    std::wstring q = toLowerW(gQuickQuery);
    std::unordered_set<std::wstring> seen;
    auto addUnique = [&](const std::wstring &p) {
        if (p.empty()) return;
        std::wstring lo = toLowerW(p);
        if (!q.empty() && lo.find(q) == std::wstring::npos) return;
        if (seen.insert(lo).second) gQuickFiltered.push_back(p);
    };
    for (const auto &p : gMruPaths) addUnique(p);
    for (const auto &s : gBufCache) addUnique(s.path);
    for (const auto &p : gQuickAllFiles) addUnique(p);
    gQuickSel = gQuickFiltered.empty() ? -1 : 0;
    gQuickScroll = 0; gQuickScrollAnim = 0.0;
}
static void openQuickSwitch()
{
    gQuickOpen = true; gQuickQuery.clear(); gQuickAllFiles.clear();
    gSettingsOpen = false; gShortcutsOpen = false; gPickOpen = false; gMenuOpen = -1; gCtxOpen = 0;
    gFindOpen = false; gReplaceOpen = false; gGotoOpen = false;
    std::wstring scanRoot = gExpRoot;
    if (scanRoot.empty()) scanRoot = findCMakeRoot(ed.path);
    if (scanRoot.empty()) scanRoot = dirOfPath(ed.path);
    if (!scanRoot.empty())
    {
        std::vector<std::wstring> stack = {scanRoot};
        while (!stack.empty() && gQuickAllFiles.size() < 4000)
        {
            std::wstring dir = std::move(stack.back()); stack.pop_back();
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
                        _wcsicmp(nm.c_str(), L".git") != 0 && _wcsicmp(nm.c_str(), L"build") != 0 && _wcsicmp(nm.c_str(), L"node_modules") != 0)
                        stack.push_back(full);
                }
                else gQuickAllFiles.push_back(full);
            } while (FindNextFileW(hf, &fd) && gQuickAllFiles.size() < 4000);
            FindClose(hf);
        }
    }
    syncInCursor(11, gQuickQuery, true);
    filterQuickSwitch();
}
static bool replaceOne()
{
    if (ed.isBinary || gFindQuery.empty()) return false;
    if (hasSel() && selectedText() == gFindQuery)
    {
        pushUndo();
        insertText(gReplaceText);
        ed.dirty = true;
    }
    return jumpFind(false);
}
static int replaceAll()
{
    if (ed.isBinary || gFindQuery.empty()) return 0;
    int count = 0;
    bool pushed = false;
    for (auto &ln : ed.lines)
    {
        size_t pos = 0;
        while ((pos = ln.find(gFindQuery, pos)) != std::wstring::npos)
        {
            if (!pushed) { pushUndo(); pushed = true; }
            ln.replace(pos, gFindQuery.size(), gReplaceText);
            pos += gReplaceText.size();
            count++;
        }
    }
    if (count > 0) { ed.dirty = true; clampPos(ed.cur); ed.anc = ed.cur; gVisValid = false; ed.blockCacheValid = false; gEdVer++; ensureCursorVisible(); }
    return count;
}
static bool generateNativeSolution(const std::wstring &root, std::wstring &outSlnxPath, std::wstring &outMsg)
{
    if (root.empty() || !dirExistsW(root)) { outMsg = L"Open a project folder first."; return false; }
    std::wstring projName = root;
    size_t sl = projName.find_last_of(L"\\/");
    if (sl != std::wstring::npos) projName = projName.substr(sl + 1);
    std::wstring safeName;
    for (wchar_t c : projName) safeName.push_back((iswalnum(c) || c == L'_' || c == L'-') ? c : L'_');
    if (safeName.empty() || (!iswalpha(safeName[0]) && safeName[0] != L'_')) safeName = L"CatPPApp";

    // Scan project sources, headers, and shaders (skipping build/output/vendor dirs)
    std::vector<std::wstring> sources, headers, others;
    DepFlags deps{};
    bool hasMain = false;
    std::vector<std::pair<std::wstring, int>> stack = {{root, 0}};
    while (!stack.empty() && sources.size() < 512)
    {
        auto [d, dep] = std::move(stack.back()); stack.pop_back();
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
                std::wstring lo = toLowerW(nm);
                if (dep >= 6 || lo == L"build" || lo.rfind(L"build-", 0) == 0 || lo.rfind(L"cmake-build-", 0) == 0 ||
                    lo == L"debug" || lo == L"release" || lo == L"x64" || lo == L"out" || lo == L".git" ||
                    lo == L".vs" || lo == L"third_party" || lo == L"deps" || lo == L"vendor" ||
                    lo == L"examples" || lo == L"tests") continue;
                stack.push_back({full, dep + 1});
            }
            else
            {
                std::wstring e = fileExtLower(nm);
                if (e == L"cpp" || e == L"cc" || e == L"cxx" || e == L"c")
                {
                    sources.push_back(full);
                    std::ifstream fin(full.c_str(), std::ios::binary);
                    std::string buf(65536, '\0');
                    fin.read(&buf[0], (std::streamsize)buf.size());
                    buf.resize((size_t)fin.gcount());
                    scanIncludeDeps(buf, deps);
                    if (!hasMain && (buf.find("int main(") != std::string::npos || buf.find("int main (") != std::string::npos ||
                                     buf.find("wmain(") != std::string::npos || buf.find("WinMain(") != std::string::npos ||
                                     buf.find("wWinMain(") != std::string::npos)) hasMain = true;
                }
                else if (e == L"h" || e == L"hpp" || e == L"hxx" || e == L"hh")
                {
                    headers.push_back(full);
                    std::ifstream fin(full.c_str(), std::ios::binary);
                    std::string buf(32768, '\0');
                    fin.read(&buf[0], (std::streamsize)buf.size());
                    buf.resize((size_t)fin.gcount());
                    scanIncludeDeps(buf, deps);
                }
                else if (e == L"vert" || e == L"frag" || e == L"glsl" || e == L"geom" || e == L"comp" || e == L"hlsl")
                    others.push_back(full);
            }
        } while (FindNextFileW(hf, &fd));
        FindClose(hf);
    }
    std::sort(sources.begin(), sources.end());
    std::sort(headers.begin(), headers.end());
    std::sort(others.begin(), others.end());
    auto inSrc = [&](const std::wstring &p) {
        for (const auto &s : sources) if (_wcsicmp(s.c_str(), p.c_str()) == 0) return true;
        return false;
    };
    std::wstring tp = joinPath(root, L"third_party"), dpDir = joinPath(root, L"deps"), vnDir = joinPath(root, L"vendor");
    auto findInLib = [&](const wchar_t *rel) -> std::wstring {
        const std::wstring *const bases[] = {&tp, &dpDir, &vnDir, &root};
        for (const std::wstring *base : bases)
        {
            std::wstring f = findSubdirWithFile(*base, rel, 5);
            if (!f.empty()) return f;
        }
        return L"";
    };
    // Include vendored GLAD / ImGui sources automatically
    if (deps.glad1 || deps.glad2)
    {
        const wchar_t *gc = deps.glad2 ? L"gl.c" : L"glad.c";
        const std::wstring *const gBases[] = {&tp, &dpDir, &vnDir, &root};
        for (const std::wstring *base : gBases)
        {
            std::wstring d = findSubdirWithFile(*base, gc, 5);
            if (!d.empty()) { std::wstring f = joinPath(d, gc); if (!inSrc(f)) { sources.push_back(f); break; } }
        }
    }
    if (deps.imgui)
    {
        std::wstring imd = findInLib(L"imgui.h");
        if (!imd.empty())
        {
            for (const wchar_t *f : {L"imgui.cpp", L"imgui_draw.cpp", L"imgui_tables.cpp", L"imgui_widgets.cpp"})
            { std::wstring p = joinPath(imd, f); if (fileExists(p) && !inSrc(p)) sources.push_back(p); }
            if (deps.glfw)
            { std::wstring p = joinPath(imd, L"backends\\imgui_impl_glfw.cpp"); if (fileExists(p) && !inSrc(p)) sources.push_back(p); }
            if (deps.gl || deps.glfw || deps.glad1 || deps.glad2 || deps.glew)
            { std::wstring p = joinPath(imd, L"backends\\imgui_impl_opengl3.cpp"); if (fileExists(p) && !inSrc(p)) sources.push_back(p); }
        }
    }
    if (sources.empty()) sources.push_back(joinPath(root, L"src\\main.cpp"));

    auto winRel = [&](const std::wstring &full) {
        std::wstring r = relPathFrom(root, full);
        for (auto &c : r) if (c == L'/') c = L'\\';
        return r;
    };
    std::vector<std::wstring> incDirs;
    auto pushInc = [&](const std::wstring &p) {
        if (p.empty()) return;
        std::wstring r = winRel(p);
        for (const auto &x : incDirs) if (_wcsicmp(x.c_str(), r.c_str()) == 0) return;
        incDirs.push_back(r);
    };
    if (dirExistsW(joinPath(root, L"include"))) pushInc(joinPath(root, L"include"));
    if (deps.glfw) { std::wstring f = findInLib(L"GLFW\\glfw3.h"); if (!f.empty()) pushInc(f); }
    if (deps.glad1) { std::wstring f = findInLib(L"glad\\glad.h"); if (!f.empty()) pushInc(f); }
    if (deps.glad2) { std::wstring f = findInLib(L"glad\\gl.h"); if (!f.empty()) pushInc(f); }
    if (deps.glm) { std::wstring f = findInLib(L"glm\\glm.hpp"); if (!f.empty()) pushInc(f); }
    if (deps.stb) { std::wstring f = findInLib(L"stb_image.h"); if (!f.empty()) pushInc(f); }
    if (deps.imgui) { std::wstring f = findInLib(L"imgui.h"); if (!f.empty()) { pushInc(f); if (dirExistsW(joinPath(f, L"backends"))) pushInc(joinPath(f, L"backends")); } }

    auto discLibs = discoverLibs(root, L"Debug");
    std::vector<std::wstring> libDirs, libFiles;
    auto pushLib = [&](const std::wstring &full) {
        std::wstring ld = winRel(dirOfPath(full));
        bool hd = false; for (const auto &x : libDirs) if (_wcsicmp(x.c_str(), ld.c_str()) == 0) { hd = true; break; }
        if (!hd) libDirs.push_back(ld);
        size_t s = full.find_last_of(L"\\/");
        std::wstring fn = (s == std::wstring::npos) ? full : full.substr(s + 1);
        bool hf = false; for (const auto &x : libFiles) if (_wcsicmp(x.c_str(), fn.c_str()) == 0) { hf = true; break; }
        if (!hf) libFiles.push_back(fn);
    };
    for (const auto &lp : discLibs)
        if (fileExtLower(lp) == L"lib") pushLib(lp);
    auto pushSysLib = [&](const wchar_t *ln) {
        for (const auto &x : libFiles) if (_wcsicmp(x.c_str(), ln) == 0) return;
        libFiles.push_back(ln);
    };
    if (deps.glfw && findMatchingDiscoveredLib(discLibs, L"glfw3").empty()) pushSysLib(L"glfw3.lib");
    if (deps.glew) pushSysLib(L"glew32.lib");
    if (deps.sdl2) pushSysLib(L"SDL2.lib");
    if (deps.glu) pushSysLib(L"glu32.lib");
    if (deps.gl || deps.glfw || deps.glad1 || deps.glad2)
    { pushSysLib(L"opengl32.lib"); pushSysLib(L"gdi32.lib"); pushSysLib(L"user32.lib"); pushSysLib(L"shell32.lib"); }
    if (deps.winsock) pushSysLib(L"ws2_32.lib");

    auto joinSemi = [](const std::vector<std::wstring> &v) {
        std::wstring s;
        for (size_t i = 0; i < v.size(); i++)
        {
            if (i) s += L";";
            std::wstring esc;
            for (wchar_t c : v[i])
            {
                if (c == L'%') esc += L"%25";
                else if (c == L'$') esc += L"%24";
                else if (c == L';') esc += L"%3B";
                else esc.push_back(c);
            }
            s += xmlEscape(esc);
        }
        return s;
    };
    std::wstring incSemi = joinSemi(incDirs);
    if (!incSemi.empty()) incSemi += L";";
    incSemi += L"%(AdditionalIncludeDirectories)";
    std::wstring ldSemi = joinSemi(libDirs);
    if (!ldSemi.empty()) ldSemi += L";";
    ldSemi += L"%(AdditionalLibraryDirectories)";
    std::wstring lfSemi = joinSemi(libFiles);
    if (!lfSemi.empty()) lfSemi += L";";
    lfSemi += L"%(AdditionalDependencies)";

    const MsBuildInfo &mb = probeMsBuild();
    std::wstring toolset = mb.toolset.empty() ? L"v143" : mb.toolset;
    std::wstring projGuid = L"{" + makeDetGuid(L"proj:" + safeName) + L"}";
    std::wstring cfgType = hasMain ? L"Application" : L"StaticLibrary";
    std::wstring vcxName = safeName + L".vcxproj";

    std::wstring vx;
    vx += L"<?xml version=\"1.0\" encoding=\"utf-8\"?>\r\n";
    vx += L"<Project DefaultTargets=\"Build\" xmlns=\"http://schemas.microsoft.com/developer/msbuild/2003\">\r\n";
    vx += L"  <ItemGroup Label=\"ProjectConfigurations\">\r\n";
    vx += L"    <ProjectConfiguration Include=\"Debug|x64\"><Configuration>Debug</Configuration><Platform>x64</Platform></ProjectConfiguration>\r\n";
    vx += L"    <ProjectConfiguration Include=\"Release|x64\"><Configuration>Release</Configuration><Platform>x64</Platform></ProjectConfiguration>\r\n";
    vx += L"  </ItemGroup>\r\n";
    vx += L"  <PropertyGroup Label=\"Globals\">\r\n";
    vx += L"    <VCProjectVersion>17.0</VCProjectVersion>\r\n";
    vx += L"    <ProjectGuid>" + projGuid + L"</ProjectGuid>\r\n";
    vx += L"    <RootNamespace>" + xmlEscape(safeName) + L"</RootNamespace>\r\n";
    vx += L"    <WindowsTargetPlatformVersion>10.0</WindowsTargetPlatformVersion>\r\n";
    vx += L"  </PropertyGroup>\r\n";
    vx += L"  <Import Project=\"$(VCTargetsPath)\\Microsoft.Cpp.Default.props\" />\r\n";
    vx += L"  <PropertyGroup Condition=\"'$(Configuration)|$(Platform)'=='Debug|x64'\" Label=\"Configuration\">\r\n";
    vx += L"    <ConfigurationType>" + cfgType + L"</ConfigurationType>\r\n";
    vx += L"    <UseDebugLibraries>true</UseDebugLibraries>\r\n";
    vx += L"    <PlatformToolset>" + toolset + L"</PlatformToolset>\r\n";
    vx += L"    <CharacterSet>Unicode</CharacterSet>\r\n";
    vx += L"  </PropertyGroup>\r\n";
    vx += L"  <PropertyGroup Condition=\"'$(Configuration)|$(Platform)'=='Release|x64'\" Label=\"Configuration\">\r\n";
    vx += L"    <ConfigurationType>" + cfgType + L"</ConfigurationType>\r\n";
    vx += L"    <UseDebugLibraries>false</UseDebugLibraries>\r\n";
    vx += L"    <PlatformToolset>" + toolset + L"</PlatformToolset>\r\n";
    vx += L"    <WholeProgramOptimization>true</WholeProgramOptimization>\r\n";
    vx += L"    <CharacterSet>Unicode</CharacterSet>\r\n";
    vx += L"  </PropertyGroup>\r\n";
    vx += L"  <Import Project=\"$(VCTargetsPath)\\Microsoft.Cpp.props\" />\r\n";
    vx += L"  <PropertyGroup>\r\n";
    vx += L"    <OutDir>$(SolutionDir)$(Configuration)\\</OutDir>\r\n";
    vx += L"    <IntDir>$(SolutionDir)build\\obj\\$(Configuration)\\</IntDir>\r\n";
    vx += L"  </PropertyGroup>\r\n";
    for (const wchar_t *cf : {L"Debug", L"Release"})
    {
        bool isDbg = (wcscmp(cf, L"Debug") == 0);
        vx += L"  <ItemDefinitionGroup Condition=\"'$(Configuration)|$(Platform)'=='" + std::wstring(cf) + L"|x64'\">\r\n";
        vx += L"    <ClCompile>\r\n";
        vx += L"      <WarningLevel>Level3</WarningLevel>\r\n";
        vx += L"      <LanguageStandard>stdcpp20</LanguageStandard>\r\n";
        vx += isDbg ? L"      <Optimization>Disabled</Optimization>\r\n" : L"      <Optimization>MaxSpeed</Optimization>\r\n";
        vx += std::wstring(L"      <PreprocessorDefinitions>") + (isDbg ? L"_DEBUG;" : L"NDEBUG;") + L"_CONSOLE;%(PreprocessorDefinitions)</PreprocessorDefinitions>\r\n";
        vx += L"      <AdditionalIncludeDirectories>" + incSemi + L"</AdditionalIncludeDirectories>\r\n";
        vx += L"    </ClCompile>\r\n";
        if (hasMain)
        {
            vx += L"    <Link>\r\n";
            vx += L"      <SubSystem>Console</SubSystem>\r\n";
            vx += L"      <AdditionalLibraryDirectories>" + ldSemi + L"</AdditionalLibraryDirectories>\r\n";
            vx += L"      <AdditionalDependencies>" + lfSemi + L"</AdditionalDependencies>\r\n";
            vx += L"    </Link>\r\n";
        }
        vx += L"  </ItemDefinitionGroup>\r\n";
    }
    vx += L"  <ItemGroup>\r\n";
    for (const auto &s : sources) vx += L"    <ClCompile Include=\"" + xmlEscape(winRel(s)) + L"\" />\r\n";
    vx += L"  </ItemGroup>\r\n";
    if (!headers.empty())
    {
        vx += L"  <ItemGroup>\r\n";
        for (const auto &hd : headers) vx += L"    <ClInclude Include=\"" + xmlEscape(winRel(hd)) + L"\" />\r\n";
        vx += L"  </ItemGroup>\r\n";
    }
    if (!others.empty())
    {
        vx += L"  <ItemGroup>\r\n";
        for (const auto &ot : others) vx += L"    <None Include=\"" + xmlEscape(winRel(ot)) + L"\" />\r\n";
        vx += L"  </ItemGroup>\r\n";
    }
    vx += L"  <Import Project=\"$(VCTargetsPath)\\Microsoft.Cpp.targets\" />\r\n";
    vx += L"</Project>\r\n";

    std::wstring sln;
    sln += L"Microsoft Visual Studio Solution File, Format Version 12.00\r\n";
    sln += L"# Generated by CatPP\r\n";
    sln += L"Project(\"{8BC9CEB8-8B4A-11D0-8D11-00A0C91BC942}\") = \"" + safeName + L"\", \"" + vcxName + L"\", \"" + projGuid + L"\"\r\n";
    sln += L"EndProject\r\n";
    sln += L"Global\r\n";
    sln += L"  GlobalSection(SolutionConfigurationPlatforms) = preSolution\r\n";
    sln += L"    Debug|x64 = Debug|x64\r\n";
    sln += L"    Release|x64 = Release|x64\r\n";
    sln += L"  EndGlobalSection\r\n";
    sln += L"  GlobalSection(ProjectConfigurationPlatforms) = postSolution\r\n";
    sln += L"    " + projGuid + L".Debug|x64.ActiveCfg = Debug|x64\r\n";
    sln += L"    " + projGuid + L".Debug|x64.Build.0 = Debug|x64\r\n";
    sln += L"    " + projGuid + L".Release|x64.ActiveCfg = Release|x64\r\n";
    sln += L"    " + projGuid + L".Release|x64.Build.0 = Release|x64\r\n";
    sln += L"  EndGlobalSection\r\n";
    sln += L"EndGlobal\r\n";

    std::wstring slnx;
    slnx += L"<Solution>\r\n";
    slnx += L"  <Configurations>\r\n";
    slnx += L"    <Platform Name=\"x64\" />\r\n";
    slnx += L"  </Configurations>\r\n";
    slnx += L"  <Project Path=\"" + xmlEscape(vcxName) + L"\" />\r\n";
    slnx += L"</Solution>\r\n";

    std::wstring vcxPath = joinPath(root, vcxName);
    std::wstring slnPath = joinPath(root, safeName + L".sln");
    std::wstring slnxPath = joinPath(root, safeName + L".slnx");
    if (!writeUtf8Atomic(vcxPath, toUtf8(vx)) || !writeUtf8Atomic(slnPath, toUtf8(sln)) || !writeUtf8Atomic(slnxPath, toUtf8(slnx)))
    { outMsg = L"Failed to write solution files."; return false; }
    outSlnxPath = slnxPath;
    outMsg = L"Generated " + safeName + L".slnx, " + safeName + L".sln, and " + vcxName +
             L" (" + cfgType + L", " + std::to_wstring(sources.size()) + L" source(s), " +
             std::to_wstring(libFiles.size()) + L" lib(s), toolset " + toolset + L").";
    return true;
}
static bool launchRunJob(RunJob *job, bool openSec = true)
{
    if (gRunning) stopRun();
    if (openSec) { gSecOpen = true; gSecTab = 0; gSecFocus = 1; }
    gOutLines.clear(); gOutInput.clear(); gOutSel = {}; gOutScroll = 0; gOutScrollAnim = 0.0; gOutAutoScroll = true; gOutFollowBottom = true; gSecVer++;
    uint64_t gen = 0;
    HANDLE oldHt = NULL;
    if (gPipeCSInit)
    {
        EnterCriticalSection(&gPipeCS);
        gOutPending.clear(); gOutTruncNoted = false;
        clearPendingRunActions();
        gen = ++gRunGen; gRunning = true;
        oldHt = gRunThread; gRunThread = NULL;
        LeaveCriticalSection(&gPipeCS);
    }
    else { clearPendingRunActions(); gen = ++gRunGen; gRunning = true; }
    if (oldHt) CloseHandle(oldHt);
    job->gen = gen;
    job->expRootSnapshot = gExpRoot;
    job->slnConfigSnapshot = gSln.active ? gSln.config : L"Debug";
    HANDLE ht = CreateThread(NULL, 0, runWorkerProc, job, 0, NULL);
    if (ht)
    {
        if (gPipeCSInit) { EnterCriticalSection(&gPipeCS); if (!gRunThread) gRunThread = ht; else { CloseHandle(ht); ht = NULL; } LeaveCriticalSection(&gPipeCS); }
        else CloseHandle(ht);
        InvalidateRect(hMain, NULL, FALSE);
        return true;
    }
    delete job;
    if (gPipeCSInit) { EnterCriticalSection(&gPipeCS); if (gRunGen == gen) gRunning = false; LeaveCriticalSection(&gPipeCS); }
    else gRunning = false;
    InvalidateRect(hMain, NULL, FALSE);
    return false;
}
static void startSolutionBuild(bool runAfter)
{
    if (!gSln.active || gSln.path.empty()) return;
    if (gRunning) stopRun();
    if (!saveAllDirtyBuffers()) return;
    gCompilerPath = resolveCompilerPath(gSet.compiler);
    gLastRunCwd = gSln.dir;
    gLastRunBuildDir = joinPath(gSln.dir, gSln.config);
    RunJob *job = new RunJob{};
    job->compiler = gCompilerPath;
    job->compFlags = gSet.compFlags;
    job->cwd = gSln.dir;
    job->cmakeExe = findCMake();
    job->slnPath = gSln.path;
    job->slnConfig = gSln.config;
    job->slnPlatform = gSln.platform;
    job->slnProjects = gSln.projects;
    job->mode = 1;
    job->runAfter = runAfter;
    launchRunJob(job);
}
static void generateSolutionForRoot(const std::wstring &root)
{
    if (root.empty() || !dirExistsW(root)) { showAppModal(L"Open a project folder first.", L"Generate Solution", MB_OK | MB_ICONINFORMATION); return; }
    std::wstring cmakeFile = joinPath(root, L"CMakeLists.txt");
    std::wstring cmakeExe = findCMake();
    const MsBuildInfo &mb = probeMsBuild();
    if (fileExists(cmakeFile) && !cmakeExe.empty() && !mb.cmakeGen.empty())
    {
        if (gRunning) stopRun();
        if (!saveAllDirtyBuffers()) return;
        gLastRunCwd = root;
        gLastRunBuildDir = joinPath(root, L"build");
        RunJob *job = new RunJob{};
        job->cmakeExe = cmakeExe;
        job->cmakeRoot = root;
        job->vsGen = mb.cmakeGen;
        job->cwd = root;
        job->mode = 2;
        job->runAfter = false;
        launchRunJob(job);
        return;
    }
    std::wstring slnxPath, msg;
    if (generateNativeSolution(root, slnxPath, msg))
    {
        refreshExpKeepOpen();
        activateSolution(slnxPath, false);
        loadFileByPath(slnxPath);
        showAppModal(msg + L"\n\nPress Ctrl+Shift+B to build into " + gSln.config + L"\\ or Ctrl+R to build & run.", L"Generate Solution", MB_OK | MB_ICONINFORMATION);
    }
    else showAppModal(msg, L"Generate Solution", MB_OK | MB_ICONERROR);
}
static void launchCreateProjectJob(const PendingProjSpec &spec)
{
    gStartOpen = false; gStartEditField = 0; gStartGlVerDrop = false;
    gCompilerPath = resolveCompilerPath(gSet.compiler);
    RunJob *job = new RunJob{};
    job->mode = 3;
    job->projType = spec.projType;
    job->glMode = spec.glMode;
    job->glVer = spec.glVer;
    job->useLightweightVs = spec.useLightweight;
    job->projName = spec.name;
    job->projDir = spec.dir;
    job->glfwTag = spec.glfwTag;
    job->compiler = gCompilerPath;
    job->cmakeExe = findCMake();
    job->cwd = spec.dir;
    launchRunJob(job);
}
struct InstProbeArg { bool fromCreate; uint64_t gen; std::wstring compilerSnapshot; PendingProjSpec spec; };
static DWORD WINAPI instProbeProc(LPVOID param)
{
    std::unique_ptr<InstProbeArg> arg((InstProbeArg *)param);
    uint64_t myGen = arg->gen;
    auto stale = [&]() { return gClosing || gInstCancel.load() || myGen != gInstGen.load(); };
    auto post = [&](WPARAM wp) { if (!stale() && hMain) PostMessageW(hMain, WM_APP_INST, wp, 0); };
    std::wstring curlExe = systemToolPath(L"curl.exe");
    std::vector<InstallItem> items;
    std::wstring td = localToolsDir(), deps = joinPath(catppDataDir(), L"deps");
    std::wstring cmExe = findCMake();
    std::wstring njExe = findNinja(dirOfPath(cmExe));
    std::wstring gppExe = resolveCompilerPath(arg->compilerSnapshot);
    const MsBuildInfo &mb = probeMsBuild();
    bool needBuild = !arg->fromCreate || (arg->spec.projType == 1 && arg->spec.glMode == 1) || (arg->spec.projType == 2 && arg->spec.glMode != 2);
    bool needGl = !arg->fromCreate || (arg->spec.projType == 2 && arg->spec.glMode != 2);
    bool needLw = !arg->fromCreate || (arg->spec.projType == 1 && arg->spec.glMode == 1) ||
                  (arg->spec.projType == 2 && arg->spec.glMode == 0) ||
                  (arg->spec.projType == 2 && arg->spec.glMode == 1 && (arg->spec.useLightweight || mb.exe.empty()));
    bool anyMissing = false;

    if (needBuild && !stale())
    {
        InstallItem it; it.kind = 0; it.name = L"CMake";
        if (!cmExe.empty() && fileExists(cmExe))
        {
            it.status = 0;
            std::wstring v = captureCmdFirstLine(winQuoteArg(cmExe) + L" --version", &gInstCancel, &gInstChildProc, &gInstCS);
            it.version = (v.rfind(L"cmake version ", 0) == 0) ? v.substr(14) : L"installed";
            it.note = cmExe;
        }
        else
        {
            it.status = 1; anyMissing = true;
            std::string json = toUtf8(captureCmdOut(winQuoteArg(curlExe) + L" -fsSL -m 15 \"https://api.github.com/repos/Kitware/CMake/releases/latest\"", 524288, 18000, &gInstCancel, &gInstChildProc, &gInstCS));
            std::string tag, url; long long sz = 0;
            if (jsonFindReleaseAsset(json, "", "windows-x86_64.zip", false, tag, url, sz))
            { it.version = fromUtf8(tag); it.url = fromUtf8(url); it.dlBytes = sz; }
            else
            {
                it.version = L"4.5.2";
                it.url = L"https://github.com/Kitware/CMake/releases/download/v4.5.2/cmake-4.5.2-windows-x86_64.zip";
                it.dlBytes = 56586402;
            }
            it.estDiskBytes = 148LL * 1024 * 1024;
            it.destDir = td;
            it.zipPath = joinPath(td, L"cmake.zip");
            it.note = L"Portable -> " + td;
        }
        items.push_back(std::move(it));
    }
    if (needLw && !stale())
    {
        InstallItem it; it.kind = 1; it.name = L"Ninja";
        if (!njExe.empty() && fileExists(njExe))
        {
            it.status = 0;
            it.version = captureCmdFirstLine(winQuoteArg(njExe) + L" --version", &gInstCancel, &gInstChildProc, &gInstCS);
            if (it.version.empty()) it.version = L"installed";
            it.note = njExe;
        }
        else
        {
            it.status = 1; anyMissing = true;
            std::string json = toUtf8(captureCmdOut(winQuoteArg(curlExe) + L" -fsSL -m 15 \"https://api.github.com/repos/ninja-build/ninja/releases/latest\"", 131072, 18000, &gInstCancel, &gInstChildProc, &gInstCS));
            std::string tag, url; long long sz = 0;
            if (jsonFindReleaseAsset(json, "", "ninja-win.zip", false, tag, url, sz))
            { it.version = fromUtf8(tag); it.url = fromUtf8(url); it.dlBytes = sz; }
            else
            {
                it.version = L"v1.13.2";
                it.url = L"https://github.com/ninja-build/ninja/releases/download/v1.13.2/ninja-win.zip";
                it.dlBytes = 291570;
            }
            it.estDiskBytes = 650LL * 1024;
            it.destDir = joinPath(td, L"ninja");
            it.zipPath = joinPath(td, L"ninja.zip");
            it.note = L"Portable -> " + it.destDir;
        }
        items.push_back(std::move(it));

        InstallItem gc; gc.kind = 2; gc.name = (!gppExe.empty() && fileExists(gppExe)) ? L"MinGW-w64 GCC" : L"MinGW-w64 (w64devkit)";
        if (!gppExe.empty() && fileExists(gppExe))
        {
            gc.status = 0;
            gc.version = L"installed";
            gc.note = gppExe;
        }
        else
        {
            gc.status = 1; anyMissing = true;
            std::string json = toUtf8(captureCmdOut(winQuoteArg(curlExe) + L" -fsSL -m 15 \"https://api.github.com/repos/skeeto/w64devkit/releases/latest\"", 131072, 18000, &gInstCancel, &gInstChildProc, &gInstCS));
            std::string tag, url; long long sz = 0;
            if (jsonFindReleaseAsset(json, "w64devkit-x64-", ".7z.exe", false, tag, url, sz))
            { gc.version = fromUtf8(tag); gc.url = fromUtf8(url); gc.dlBytes = sz; }
            else
            {
                gc.version = L"v2.12.1";
                gc.url = L"https://github.com/skeeto/w64devkit/releases/download/v2.12.1/w64devkit-x64-2.12.1.7z.exe";
                gc.dlBytes = 69548888;
            }
            gc.estDiskBytes = 265LL * 1024 * 1024;
            gc.destDir = td;
            gc.zipPath = joinPath(td, L"w64devkit-x64.7z.exe");
            gc.note = L"Lightweight GCC toolchain (no Visual Studio needed)";
        }
        items.push_back(std::move(gc));
    }
    if (!arg->fromCreate && !stale())
    {
        InstallItem vi; vi.kind = 5; vi.name = L"Visual Studio MSBuild";
        if (!mb.exe.empty()) { vi.status = 0; vi.version = mb.toolset.empty() ? L"installed" : mb.toolset; vi.note = mb.exe; }
        else { vi.status = 0; vi.version = L"not installed"; vi.note = L"Optional \u2014 CatPP Lightweight mode works without VS"; }
        items.push_back(std::move(vi));
    }
    if (needGl && !stale())
    {
        std::wstring latestTag = resolveLatestGlfwTag(&gInstCancel, &gInstChildProc, &gInstCS);
        if (latestTag.empty() || !isSafeGlfwTag(latestTag)) latestTag = findNewestCachedGlfwTag();
        if (latestTag.empty() || !isSafeGlfwTag(latestTag)) latestTag = L"3.5.1";
        arg->spec.glfwTag = latestTag;
        InstallItem gf; gf.kind = 3; gf.name = L"GLFW (latest)"; gf.version = latestTag;
        std::wstring gDir = cachedGlfwDirFor(latestTag);
        if (fileExists(joinPath(gDir, L"CMakeLists.txt")))
        {
            gf.status = 0;
            gf.actualDiskBytes = dirSizeBytes(gDir);
            gf.note = L"Cached \u00B7 " + gDir;
        }
        else
        {
            gf.status = 1; anyMissing = true;
            gf.url = L"https://github.com/glfw/glfw/archive/refs/tags/" + latestTag + L".zip";
            long long cl = fetchHeadContentLen(gf.url, &gInstCancel, &gInstChildProc, &gInstCS);
            gf.dlBytes = cl > 0 ? cl : 1023262;
            gf.estDiskBytes = 6LL * 1024 * 1024;
            gf.destDir = deps;
            gf.zipPath = joinPath(deps, L"glfw-" + latestTag + L".zip");
            gf.note = L"Official GitHub release -> " + gDir;
        }
        items.push_back(std::move(gf));

        if (arg->fromCreate && !stale())
        {
            const auto &gv = kGlVers[std::clamp(arg->spec.glVer, 0, kNumGlVers - 1)];
            InstallItem gl; gl.kind = 4; gl.name = L"GLAD"; gl.version = std::wstring(L"OpenGL ") + gv.label;
            std::wstring glDir = cachedGladDirFor(arg->spec.glVer);
            if (fileExists(joinPath(glDir, L"include\\glad\\glad.h")) && fileExists(joinPath(glDir, L"src\\glad.c")))
            {
                gl.status = 0;
                gl.actualDiskBytes = dirSizeBytes(glDir);
                gl.note = L"Cached \u00B7 " + glDir;
            }
            else
            {
                gl.status = 1; anyMissing = true;
                std::wstring postBody = std::wstring(L"language=c&specification=gl&api=gl%3D") + gv.apiVer + L"&profile=" + gv.profile + L"&loader=on";
                std::wstring genUrl = captureCmdFirstLine(winQuoteArg(curlExe) + L" -fsSL -m 20 -o NUL -w \"%{url_effective}\" -d " + winQuoteArg(postBody) + L" \"https://glad.dav1d.de/generate\"", &gInstCancel, &gInstChildProc, &gInstCS);
                if (isSafeUrl(genUrl, L"https://glad.dav1d.de/generated/"))
                {
                    if (genUrl.back() != L'/') genUrl.push_back(L'/');
                    gl.url = genUrl + L"glad.zip";
                    long long cl = fetchHeadContentLen(gl.url, &gInstCancel, &gInstChildProc, &gInstCS);
                    gl.dlBytes = cl > 0 ? cl : 336389;
                }
                else gl.dlBytes = 336389;
                gl.estDiskBytes = 1300LL * 1024;
                gl.destDir = glDir;
                gl.zipPath = joinPath(deps, L"glad-" + std::wstring(gv.apiVer) + L"-" + gv.profile + L".zip");
                gl.note = L"Official glad.dav1d.de -> " + glDir;
            }
            items.push_back(std::move(gl));
        }
    }
    if (stale()) return 0;
    if (gInstCSInit)
    {
        EnterCriticalSection(&gInstCS);
        if (stale()) { LeaveCriticalSection(&gInstCS); return 0; }
        gInst.items = std::move(items);
        gInst.pending = arg->spec;
        gInst.probing = false;
        gInst.autoProceed = arg->fromCreate;
        if (arg->fromCreate && !anyMissing)
        {
            gInst.open = false;
            gInst.asking = false;
            LeaveCriticalSection(&gInstCS);
            post(1);
            return 0;
        }
        gInst.asking = anyMissing;
        gInst.done = !anyMissing;
        gInst.title = anyMissing ? L"Download & Install Tools" : L"Tools & Dependencies";
        gInst.subtitle = anyMissing ? L"Review download size and disk space before installing:" : L"All required tools and dependencies are ready.";
        LeaveCriticalSection(&gInstCS);
    }
    post(0);
    return 0;
}
static bool runInstProcWithProgress(const std::wstring &cmdLine, const std::wstring &cwd, int itemIdx, const std::wstring &watchFile, uint64_t myGen)
{
    auto stale = [&]() { return gClosing || gInstCancel.load() || myGen != gInstGen.load(); };
    if (stale()) return false;
    HANDLE hp = NULL, hi = NULL, ho = NULL;
    if (!spawnPiped(cmdLine, cwd, hp, hi, ho, L"", NULL, false)) return false;
    CloseHandle(hi); CloseHandle(ho);
    if (gInstCSInit) { EnterCriticalSection(&gInstCS); gInstChildProc = hp; LeaveCriticalSection(&gInstCS); }
    LARGE_INTEGER fq{}, tPrev{}; QueryPerformanceFrequency(&fq); QueryPerformanceCounter(&tPrev);
    long long prevSz = 0;
    while (WaitForSingleObject(hp, 120) == WAIT_TIMEOUT)
    {
        if (stale())
        {
            TerminateProcess(hp, 1);
            WaitForSingleObject(hp, 2000);
            if (gInstCSInit) { EnterCriticalSection(&gInstCS); if (gInstChildProc == hp) gInstChildProc = NULL; LeaveCriticalSection(&gInstCS); }
            CloseHandle(hp);
            return false;
        }
        if (!watchFile.empty())
        {
            WIN32_FILE_ATTRIBUTE_DATA fad{};
            long long sz = 0;
            if (GetFileAttributesExW(watchFile.c_str(), GetFileExInfoStandard, &fad))
                sz = ((long long)fad.nFileSizeHigh << 32) | fad.nFileSizeLow;
            LARGE_INTEGER tNow{}; QueryPerformanceCounter(&tNow);
            double dt = (double)(tNow.QuadPart - tPrev.QuadPart) / (double)fq.QuadPart;
            double spd = (dt > 0.05 && sz >= prevSz) ? ((double)(sz - prevSz) / dt) : 0.0;
            tPrev = tNow; prevSz = sz;
            if (gInstCSInit && !stale())
            {
                EnterCriticalSection(&gInstCS);
                if (itemIdx >= 0 && itemIdx < (int)gInst.items.size()) gInst.items[itemIdx].dlDone = sz;
                if (spd > 0.0) gInst.speedBps = (gInst.speedBps > 0.0) ? (gInst.speedBps * 0.65 + spd * 0.35) : spd;
                LeaveCriticalSection(&gInstCS);
            }
            if (!stale() && hMain) PostMessageW(hMain, WM_APP_INST, 0, 0);
        }
    }
    DWORD code = 1; GetExitCodeProcess(hp, &code);
    if (gInstCSInit) { EnterCriticalSection(&gInstCS); if (gInstChildProc == hp) gInstChildProc = NULL; LeaveCriticalSection(&gInstCS); }
    CloseHandle(hp);
    return code == 0 && !stale();
}
static DWORD WINAPI instDownloadProc(LPVOID param)
{
    uint64_t myGen = (uint64_t)(uintptr_t)param;
    auto stale = [&]() { return gClosing || gInstCancel.load() || myGen != gInstGen.load(); };
    auto post = [&](WPARAM wp) { if (!stale() && hMain) PostMessageW(hMain, WM_APP_INST, wp, 0); };
    std::wstring curlExe = systemToolPath(L"curl.exe");
    std::wstring tarExe = systemToolPath(L"tar.exe");
    bool allOk = true;
    std::wstring err;
    size_t n = 0;
    if (gInstCSInit) { EnterCriticalSection(&gInstCS); n = gInst.items.size(); LeaveCriticalSection(&gInstCS); }
    for (size_t i = 0; i < n; i++)
    {
        if (stale()) { allOk = false; break; }
        InstallItem it;
        if (gInstCSInit) { EnterCriticalSection(&gInstCS); it = gInst.items[i]; LeaveCriticalSection(&gInstCS); }
        if (it.status != 1) continue;
        ensureDirTreeW(it.destDir);
        ensureDirTreeW(dirOfPath(it.zipPath));
        if (it.kind == 4 && it.url.empty())
        {
            int gvIdx = 0;
            if (gInstCSInit) { EnterCriticalSection(&gInstCS); gvIdx = gInst.pending.glVer; LeaveCriticalSection(&gInstCS); }
            else gvIdx = gInst.pending.glVer;
            const auto &gv = kGlVers[std::clamp(gvIdx, 0, kNumGlVers - 1)];
            std::wstring postBody = std::wstring(L"language=c&specification=gl&api=gl%3D") + gv.apiVer + L"&profile=" + gv.profile + L"&loader=on";
            std::wstring genUrl = captureCmdFirstLine(winQuoteArg(curlExe) + L" -fsSL --retry 2 -m 20 -o NUL -w \"%{url_effective}\" -d " + winQuoteArg(postBody) + L" \"https://glad.dav1d.de/generate\"", &gInstCancel, &gInstChildProc, &gInstCS);
            if (!isSafeUrl(genUrl, L"https://glad.dav1d.de/generated/"))
            { allOk = false; err = L"Failed to generate GLAD from glad.dav1d.de."; if (gInstCSInit && !stale()) { EnterCriticalSection(&gInstCS); gInst.items[i].status = 6; gInst.items[i].stage = L"Failed"; LeaveCriticalSection(&gInstCS); } break; }
            if (genUrl.back() != L'/') genUrl.push_back(L'/');
            it.url = genUrl + L"glad.zip";
        }
        if (!isSafeUrl(it.url, L"https://"))
        { allOk = false; err = L"Blocked unsafe download URL for " + it.name; if (gInstCSInit && !stale()) { EnterCriticalSection(&gInstCS); gInst.items[i].status = 6; gInst.items[i].stage = L"Blocked"; LeaveCriticalSection(&gInstCS); } break; }
        if (gInstCSInit && !stale()) { EnterCriticalSection(&gInstCS); gInst.items[i].status = 3; gInst.items[i].stage = L"Downloading..."; gInst.items[i].dlDone = 0; gInst.speedBps = 0.0; LeaveCriticalSection(&gInstCS); }
        post(0);
        DeleteFileW(it.zipPath.c_str());
        bool dlOk = runInstProcWithProgress(winQuoteArg(curlExe) + L" -fsSL --retry 2 -m 300 -o " + winQuoteArg(it.zipPath) + L" " + winQuoteArg(it.url), dirOfPath(it.zipPath), (int)i, it.zipPath, myGen);
        if (!dlOk || stale())
        {
            DeleteFileW(it.zipPath.c_str());
            allOk = false;
            err = gInstCancel ? L"Cancelled." : (L"Download failed: " + it.name);
            if (gInstCSInit && !stale()) { EnterCriticalSection(&gInstCS); gInst.items[i].status = gInstCancel ? 7 : 6; gInst.items[i].stage = gInstCancel ? L"Cancelled" : L"Download failed"; LeaveCriticalSection(&gInstCS); }
            break;
        }
        WIN32_FILE_ATTRIBUTE_DATA fad{};
        long long gotSz = 0;
        if (GetFileAttributesExW(it.zipPath.c_str(), GetFileExInfoStandard, &fad))
            gotSz = ((long long)fad.nFileSizeHigh << 32) | fad.nFileSizeLow;
        if (gInstCSInit && !stale()) { EnterCriticalSection(&gInstCS); gInst.items[i].dlDone = gotSz; gInst.items[i].dlBytes = std::max(gInst.items[i].dlBytes, gotSz); gInst.items[i].status = 4; gInst.items[i].stage = L"Extracting..."; LeaveCriticalSection(&gInstCS); }
        post(0);
        std::wstring extCmd = (it.kind == 2)
            ? (winQuoteArg(it.zipPath) + L" -y -o" + winQuoteArg(stripTrailSlash(it.destDir)))
            : (winQuoteArg(tarExe) + L" -xf " + winQuoteArg(it.zipPath) + L" -C " + winQuoteArg(stripTrailSlash(it.destDir)));
        bool exOk = runInstProcWithProgress(extCmd, it.destDir, (int)i, L"", myGen);
        DeleteFileW(it.zipPath.c_str());
        if (!exOk)
        {
            allOk = false;
            err = gInstCancel ? L"Cancelled." : (L"Extraction failed: " + it.name);
            if (gInstCSInit && !stale()) { EnterCriticalSection(&gInstCS); gInst.items[i].status = gInstCancel ? 7 : 6; gInst.items[i].stage = gInstCancel ? L"Cancelled" : L"Extract failed"; LeaveCriticalSection(&gInstCS); }
            break;
        }
        long long actual = 0;
        if (it.kind == 3) actual = dirSizeBytes(cachedGlfwDirFor(it.version));
        else if (it.kind == 0)
        {
            std::wstring cm = findCMake();
            actual = !cm.empty() ? dirSizeBytes(dirOfPath(dirOfPath(cm))) : it.estDiskBytes;
        }
        else if (it.kind == 2) actual = dirSizeBytes(joinPath(it.destDir, L"w64devkit"));
        else actual = dirSizeBytes(it.destDir);
        if (gInstCSInit && !stale())
        {
            EnterCriticalSection(&gInstCS);
            gInst.items[i].actualDiskBytes = actual;
            gInst.items[i].status = 5;
            gInst.items[i].stage = L"Installed";
            LeaveCriticalSection(&gInstCS);
        }
        post(0);
    }
    if (stale()) return 0;
    bool autoGo = false;
    if (gInstCSInit)
    {
        EnterCriticalSection(&gInstCS);
        if (stale()) { LeaveCriticalSection(&gInstCS); return 0; }
        gInst.running = false;
        gInst.done = true;
        gInst.failed = !allOk && !gInstCancel;
        gInst.cancelled = (bool)gInstCancel;
        gInst.errorMsg = err;
        gInst.speedBps = 0.0;
        autoGo = allOk && gInst.autoProceed && gInst.pending.valid;
        gInst.title = allOk ? L"Tools Installed" : (gInstCancel ? L"Install Cancelled" : L"Install Failed");
        gInst.subtitle = allOk ? L"All selected tools are ready on disk." : err;
        if (autoGo) gInst.open = false;
        LeaveCriticalSection(&gInstCS);
    }
    post(autoGo ? 2 : 0);
    return 0;
}
static void waitOldInstThread()
{
    HANDLE oldHt = NULL;
    if (gInstCSInit) { EnterCriticalSection(&gInstCS); oldHt = gInstThread; gInstThread = NULL; LeaveCriticalSection(&gInstCS); }
    if (oldHt) { WaitForSingleObject(oldHt, 1500); CloseHandle(oldHt); }
}
static void openToolsCheck(bool fromCreate, const PendingProjSpec &spec)
{
    cancelInstDownload();
    waitOldInstThread();
    uint64_t myGen = ++gInstGen;
    gInstCancel = false;
    if (gInstCSInit)
    {
        EnterCriticalSection(&gInstCS);
        gInst.open = true; gInst.probing = true; gInst.asking = false; gInst.running = false;
        gInst.done = false; gInst.failed = false; gInst.cancelled = false;
        gInst.autoProceed = fromCreate; gInst.pending = spec; gInst.items.clear(); gInst.errorMsg.clear();
        gInst.title = L"Checking Tools...";
        gInst.subtitle = fromCreate ? L"Checking CMake, compiler, GLFW (latest), and GLAD..." : L"Scanning installed compilers, CMake, Ninja, MSBuild, and GLFW...";
        LeaveCriticalSection(&gInstCS);
    }
    gStartGlVerDrop = false; gMenuOpen = -1; gCtxOpen = 0; gSettingsOpen = false; gShortcutsOpen = false;
    InstProbeArg *arg = new InstProbeArg{fromCreate, myGen, gSet.compiler, spec};
    HANDLE ht = CreateThread(NULL, 0, instProbeProc, arg, 0, NULL);
    if (ht)
    {
        if (gInstCSInit) { EnterCriticalSection(&gInstCS); gInstThread = ht; LeaveCriticalSection(&gInstCS); }
        else CloseHandle(ht);
    }
    else delete arg;
    InvalidateRect(hMain, NULL, FALSE);
}
static void startInstDownload()
{
    waitOldInstThread();
    uint64_t myGen = ++gInstGen;
    gInstCancel = false;
    if (gInstCSInit)
    {
        EnterCriticalSection(&gInstCS);
        if (gInst.running) { LeaveCriticalSection(&gInstCS); return; }
        gInst.asking = false; gInst.running = true; gInst.done = false; gInst.failed = false; gInst.cancelled = false;
        gInst.title = L"Installing Tools...";
        gInst.subtitle = L"Downloading official packages into %LOCALAPPDATA%\\CatPP...";
        LeaveCriticalSection(&gInstCS);
    }
    HANDLE ht = CreateThread(NULL, 0, instDownloadProc, (LPVOID)(uintptr_t)myGen, 0, NULL);
    if (ht)
    {
        if (gInstCSInit) { EnterCriticalSection(&gInstCS); gInstThread = ht; LeaveCriticalSection(&gInstCS); }
        else CloseHandle(ht);
    }
    InvalidateRect(hMain, NULL, FALSE);
}
static void cancelInstDownload()
{
    gInstCancel = true;
    gInstGen++;
    if (gInstCSInit)
    {
        EnterCriticalSection(&gInstCS);
        if (gInstChildProc) TerminateProcess(gInstChildProc, 1);
        gInst.pending = {};
        if (!gInst.running) { gInst.open = false; gInst.asking = false; gInst.probing = false; }
        LeaveCriticalSection(&gInstCS);
    }
    InvalidateRect(hMain, NULL, FALSE);
}
static void zoomApp(HWND h, int delta, bool reset, bool forceFont)
{
    if (!forceFont && hasDocPreview() && gDocPreview && isSvgDoc())
    {
        gSvgZoom = reset ? 1.0f : std::clamp(gSvgZoom * (delta > 0 ? 1.12f : 0.89f), 0.2f, 8.0f);
        InvalidateRect(h, NULL, FALSE);
        return;
    }
    if (!forceFont && ed.flcType != 0 && !gFlcSource && !ed.isBinary)
    {
        gFlcZoom = reset ? 1.0f : std::clamp(gFlcZoom * (delta > 0 ? 1.1f : 0.91f), 0.4f, 2.5f);
        InvalidateRect(h, NULL, FALSE);
        return;
    }
    gFontPt = reset ? 11 : std::clamp(gFontPt + (delta > 0 ? 1 : -1), 8, 32);
    rebuildFonts(); gVisValid = false;
    RECT crZ{}; GetClientRect(h, &crZ);
    RECT erZ = edRect(crZ.right, crZ.bottom);
    HDC tdc = GetDC(h);
    int gw = tdc ? gutterWidth(tdc) : dpx(44);
    if (tdc) ReleaseDC(h, tdc);
    ensureVisRows(wrapColsFor(erZ, gw));
    double maxY = editorMaxScrollY(std::max(1, (int)(erZ.bottom - erZ.top)));
    ed.targetScrollY = std::clamp(ed.targetScrollY, 0.0, maxY);
    ed.scrollY = std::clamp(ed.scrollY, 0.0, maxY);
    ed.scrollX = gSet.wordWrap ? 0.0 : std::clamp(ed.scrollX, 0.0, 20000.0);
    saveSettings();
    InvalidateRect(h, NULL, FALSE);
}
static void startCreateProject()
{
    std::wstring nm = gStartName;
    while (!nm.empty() && iswspace(nm.front())) nm.erase(nm.begin());
    while (!nm.empty() && iswspace(nm.back())) nm.pop_back();
    if (nm.empty()) { showAppModal(L"Enter a project name.", L"Create New Project", MB_OK | MB_ICONWARNING); return; }
    std::wstring base = gStartDir;
    while (!base.empty() && iswspace(base.front())) base.erase(base.begin());
    while (!base.empty() && iswspace(base.back())) base.pop_back();
    if (base.empty()) { showAppModal(L"Choose a project directory.", L"Create New Project", MB_OK | MB_ICONWARNING); return; }
    std::wstring safeName = sanitizeProjName(nm);
    PendingProjSpec spec;
    spec.valid = true;
    spec.projType = gStartType;
    spec.glMode = (gStartType == 1) ? gStartCppMode : gStartGlMode;
    spec.glVer = std::clamp(gStartGlVer, 0, kNumGlVers - 1);
    spec.useLightweight = gStartUseLightweight || (gMsBuildReady.load() && gMsBuildInfo.exe.empty());
    spec.name = safeName;
    spec.dir = base;
    if (spec.projType == 0 || (spec.projType == 1 && spec.glMode == 0) || (spec.projType == 2 && spec.glMode == 2))
    {
        launchCreateProjectJob(spec);
        return;
    }
    openToolsCheck(true, spec);
}
static void openProjectSettings()
{
    if (gExpRoot.empty()) openFolderDialog();
    if (gExpRoot.empty()) return;
    loadProjectSettingsFor(gExpRoot);
    gProjSetMode = gProjMode;
    gProjSetStd = gProjCxxStd;
    gProjSetHover = -1;
    gProjSetOpen = true;
    gSettingsOpen = false; gShortcutsOpen = false; gMenuOpen = -1; gCtxOpen = 0;
}
static void applyProjectSettings(int newMode, int newStd)
{
    if (gExpRoot.empty()) return;
    bool oldIsGl = (gProjMode >= 2);
    bool newIsGl = (newMode >= 2);
    bool newIsCmake = (newMode == 1 || newMode == 3);
    bool newNeedsLibs = (newMode == 2 || newMode == 4 || newMode == 5);
    bool newIsVs = (newMode == 4 || newMode == 5);
    bool needCleanupPrompt = (oldIsGl && !newIsGl) || (!newIsCmake && fileExists(joinPath(gExpRoot, L"CMakeLists.txt")));
    if (needCleanupPrompt)
    {
        std::wstring msg = L"Switch project to " + projModeLabel(newMode) + L" (C++" + std::to_wstring(newStd) + L")?\r\n\r\n" +
                           ((oldIsGl && !newIsGl)
                                ? L"This will remove OpenGL artifacts (third_party, libs, .sln/.slnx/.vcxproj)" +
                                  std::wstring(!newIsCmake ? L", CMakeLists.txt, and build." : L".")
                                : L"This will remove CMakeLists.txt and the build folder.");
        if (showAppModal(msg, L"Project Settings", MB_YESNO | MB_ICONWARNING) != IDYES) return;
    }
    if (!saveAllDirtyBuffers()) return;
    saveProjectSettingsFor(gExpRoot, newMode, newStd);
    // Helper to move main.cpp safely and remap active/cached tabs + path
    auto moveMainAndRemap = [&](const std::wstring &from, const std::wstring &to) {
        if (fileExists(to) || !fileExists(from)) return;
        if (!MoveFileW(from.c_str(), to.c_str())) return;
        remapFileTab(from, to);
        if (_wcsicmp(ed.path.c_str(), from.c_str()) == 0)
        { ed.path = to; gEdVer++; }
        for (auto &slot : gBufCache)
            if (_wcsicmp(slot.path.c_str(), from.c_str()) == 0) slot.path = to;
    };
    auto deleteMatchingFiles = [&](const wchar_t *pat) {
        WIN32_FIND_DATAW fd{};
        HANDLE hf = FindFirstFileW((gExpRoot + L"\\" + pat).c_str(), &fd);
        if (hf != INVALID_HANDLE_VALUE)
        {
            do {
                if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
                    DeleteFileW(joinPath(gExpRoot, fd.cFileName).c_str());
            } while (FindNextFileW(hf, &fd));
            FindClose(hf);
        }
    };
    // 1. Move root main.cpp <-> src\main.cpp safely
    std::wstring rootMain = joinPath(gExpRoot, L"main.cpp");
    std::wstring srcDir = joinPath(gExpRoot, L"src");
    std::wstring srcMain = joinPath(srcDir, L"main.cpp");
    if (oldIsGl && !newIsGl)
    {
        if (gSln.active && isPathInsideDir(gSln.dir, gExpRoot))
        { gSln = {}; gSlnPillRc = {}; gSlnPillHover = false; }
        deleteMatchingFiles(L"*.sln");
        deleteMatchingFiles(L"*.slnx");
        deleteMatchingFiles(L"*.vcxproj");
        deleteMatchingFiles(L"*.vcxproj.filters");
        deleteMatchingFiles(L"*.vcxproj.user");
        deleteDirTreeFast(joinPath(gExpRoot, L"third_party"));
        deleteDirTreeFast(joinPath(gExpRoot, L"libs"));
        deleteDirTreeFast(joinPath(gExpRoot, L"Debug"));
    }
    if (newMode == 0)
    {
        moveMainAndRemap(srcMain, rootMain);
        DeleteFileW(joinPath(gExpRoot, L"CMakeLists.txt").c_str());
        deleteDirTreeFast(joinPath(gExpRoot, L"build"));
        RemoveDirectoryW(srcDir.c_str());
        RemoveDirectoryW(joinPath(gExpRoot, L"include").c_str());
        RemoveDirectoryW(joinPath(gExpRoot, L"libs").c_str());
    }
    else
    {
        CreateDirectoryW(srcDir.c_str(), NULL);
        CreateDirectoryW(joinPath(gExpRoot, L"include").c_str(), NULL);
        moveMainAndRemap(rootMain, srcMain);
        if (newIsGl)
        {
            CreateDirectoryW(joinPath(gExpRoot, L"third_party").c_str(), NULL);
            if (newNeedsLibs) CreateDirectoryW(joinPath(gExpRoot, L"libs").c_str(), NULL);
            else RemoveDirectoryW(joinPath(gExpRoot, L"libs").c_str());
        }
        else
        {
            RemoveDirectoryW(joinPath(gExpRoot, L"libs").c_str());
        }
        if (newIsCmake)
        {
            // Update active CMAKE_CXX_STANDARD line inside managed CMakeLists.txt (skip comments)
            std::wstring cmPath = joinPath(gExpRoot, L"CMakeLists.txt");
            if (fileExists(cmPath) && isCatppManagedCmake(cmPath))
            {
                std::wstring cmTxt;
                if (readFileUtf8Wide(cmPath, cmTxt))
                {
                    std::wstring rebuilt;
                    size_t pos = 0;
                    while (pos < cmTxt.size())
                    {
                        size_t e = cmTxt.find(L'\n', pos);
                        if (e == std::wstring::npos) e = cmTxt.size();
                        std::wstring ln = cmTxt.substr(pos, e - pos);
                        size_t fn = ln.find_first_not_of(L" \t");
                        if (fn != std::wstring::npos && ln[fn] != L'#')
                        {
                            for (const wchar_t *oldV : {L"17", L"20", L"23"})
                            {
                                std::wstring needle = std::wstring(L"CMAKE_CXX_STANDARD ") + oldV;
                                size_t p = ln.find(needle);
                                if (p != std::wstring::npos)
                                { ln.replace(p, needle.size(), L"CMAKE_CXX_STANDARD " + std::to_wstring(newStd)); break; }
                            }
                        }
                        rebuilt += ln;
                        if (e < cmTxt.size()) rebuilt.push_back(L'\n');
                        pos = e + 1;
                    }
                    writeUtf8Atomic(cmPath, toUtf8(rebuilt));
                }
            }
            std::wstring msg;
            syncAutoCMake(gExpRoot, true, msg, gSet.compiler, gSln.active ? gSln.config : L"Debug");
        }
        else if (newMode == 2)
        {
            DeleteFileW(joinPath(gExpRoot, L"CMakeLists.txt").c_str());
            deleteDirTreeFast(joinPath(gExpRoot, L"build"));
        }
    }
    // 2. If switching to an automated OpenGL mode without GLFW/GLAD yet, run setup
    if (newMode == 3 || newIsVs)
    {
        bool hasGlfw = dirExistsW(joinPath(gExpRoot, L"third_party\\glfw"));
        bool hasLib = fileExists(joinPath(gExpRoot, L"libs\\glfw3.lib"));
        bool hasSln = false;
        WIN32_FIND_DATAW fd{};
        HANDLE hf = FindFirstFileW((gExpRoot + L"\\*.sln*").c_str(), &fd);
        if (hf != INVALID_HANDLE_VALUE) { hasSln = true; FindClose(hf); }
        if ((newMode == 3 && !hasGlfw) || (newIsVs && (!hasLib || !hasSln)))
        {
            PendingProjSpec spec;
            spec.valid = true;
            spec.projType = 2;
            spec.glMode = (newMode == 3) ? 0 : 1;
            spec.glVer = std::clamp(gStartGlVer, 0, kNumGlVers - 1);
            spec.useLightweight = (newMode == 4);
            size_t sl = gExpRoot.find_last_of(L"\\/");
            spec.name = (sl == std::wstring::npos) ? gExpRoot : gExpRoot.substr(sl + 1);
            spec.dir = dirOfPath(gExpRoot);
            gProjSetOpen = false;
            refreshExpKeepOpen();
            openToolsCheck(true, spec);
            return;
        }
    }
    recordRecentProject(gExpRoot, L"", projModeLabel(newMode));
    gProjSetOpen = false;
    refreshExpKeepOpen();
}
static void startRun()
{
    if (gSln.active && (isSlnPath(ed.path) || fileExtLower(ed.path) == L"vcxproj" ||
        isPathInsideDir(ed.path, gSln.dir)))
    { startSolutionBuild(true); return; }
    if (ed.isBinary) return;
    if (!saveAllDirtyBuffers()) return;
    if (ed.lang == LANG_PY && !ed.path.empty())
    {
        RunJob *job = new RunJob{};
        job->mode = 4;
        job->srcPath = ed.path;
        job->cwd = dirOfPath(ed.path);
        job->pythonExe = findPython();
        gLastRunCwd = job->cwd;
        launchRunJob(job);
        return;
    }
    stopRun();
    gSecOpen = true; gSecTab = 0; gSecFocus = 1;
    gOutLines.clear(); gOutInput.clear(); gOutScroll = 0; gOutScrollAnim = 0.0; gOutAutoScroll = true; gOutFollowBottom = true; gOutSel = {}; gSecVer++;
    if (gPipeCSInit) { EnterCriticalSection(&gPipeCS); gOutPending.clear(); gOutTruncNoted = false; clearPendingRunActions(); LeaveCriticalSection(&gPipeCS); }
    uint64_t gen = 0;
    if (gPipeCSInit)
    {
        EnterCriticalSection(&gPipeCS);
        gen = ++gRunGen;
        gRunning = true;
        LeaveCriticalSection(&gPipeCS);
    }
    else gRunning = true;
    wchar_t tmp[MAX_PATH] = {};
    DWORD tl = GetTempPathW(MAX_PATH, tmp);
    if (tl == 0 || tl >= MAX_PATH)
    {
        if (gPipeCSInit) { EnterCriticalSection(&gPipeCS); if (gRunGen == gen) gRunning = false; LeaveCriticalSection(&gPipeCS); }
        else gRunning = false;
        appendPipeUtf8(false, "Could not resolve temporary directory.\n");
        InvalidateRect(hMain, NULL, FALSE);
        return;
    }
    std::wstring tag = L"catpp_" + std::to_wstring(GetCurrentProcessId()) + L"_" + std::to_wstring(gen);
    std::wstring exePath = std::wstring(tmp) + tag + L".exe";
    std::wstring srcPath = ed.path;
    bool tempSrc = false;
    if (srcPath.empty())
    {
        srcPath = std::wstring(tmp) + tag + L".cpp";
        tempSrc = true;
        std::wstring all;
        for (size_t i = 0; i < ed.lines.size(); i++) { all += ed.lines[i]; if (i + 1 < ed.lines.size()) all += L"\n"; }
        std::string u = toUtf8(all);
        bool writeOk = false;
        {
            std::ofstream out(srcPath.c_str(), std::ios::binary | std::ios::trunc);
            out.write(u.data(), (std::streamsize)u.size());
            out.flush();
            writeOk = (bool)out;
        }
        if (!writeOk)
        {
            if (gPipeCSInit) { EnterCriticalSection(&gPipeCS); if (gRunGen == gen) gRunning = false; LeaveCriticalSection(&gPipeCS); }
            else gRunning = false;
            DeleteFileW(srcPath.c_str());
            appendPipeUtf8(false, "Could not write temporary source file.\n");
            InvalidateRect(hMain, NULL, FALSE);
            return;
        }
    }
    std::wstring cwd;
    size_t sl = srcPath.find_last_of(L"\\/");
    cwd = (sl == std::wstring::npos) ? exeDir() : srcPath.substr(0, sl);
    gCompilerPath = resolveCompilerPath(gSet.compiler);
    std::wstring cmakeRoot = findCMakeRoot(ed.path);
    bool isCmake = !cmakeRoot.empty() && !tempSrc;
    std::wstring cmakeExe = isCmake ? findCMake() : L"";
    bool autoSyncCmake = false;
    if (isCmake)
    {
        cwd = cmakeRoot;
        autoSyncCmake = isCatppManagedCmake(joinPath(cmakeRoot, L"CMakeLists.txt"));
    }
    gLastRunCwd = cwd;
    gLastRunBuildDir = isCmake ? joinPath(cmakeRoot, L"build") : L"";
    RunJob *job = new RunJob{};
    job->srcPath = srcPath; job->exePath = exePath; job->compiler = gCompilerPath; job->compFlags = gSet.compFlags;
    job->cwd = cwd; job->cmakeExe = cmakeExe; job->cmakeRoot = cmakeRoot; job->gen = gen;
    job->expRootSnapshot = gExpRoot; job->slnConfigSnapshot = gSln.active ? gSln.config : L"Debug"; job->cxxStdSnapshot = gProjCxxStd;
    job->tempSrc = tempSrc; job->isCmake = isCmake; job->autoSyncCmake = autoSyncCmake;
    HANDLE oldHt = NULL;
    if (gPipeCSInit) { EnterCriticalSection(&gPipeCS); oldHt = gRunThread; gRunThread = NULL; LeaveCriticalSection(&gPipeCS); }
    if (oldHt) CloseHandle(oldHt);
    HANDLE ht = CreateThread(NULL, 0, runWorkerProc, job, 0, NULL);
    if (ht)
    {
        if (gPipeCSInit) { EnterCriticalSection(&gPipeCS); if (!gRunThread) gRunThread = ht; else { CloseHandle(ht); ht = NULL; } LeaveCriticalSection(&gPipeCS); }
        else CloseHandle(ht);
    }
    else
    {
        if (tempSrc) DeleteFileW(srcPath.c_str());
        delete job;
        if (gPipeCSInit) { EnterCriticalSection(&gPipeCS); if (gRunGen == gen) gRunning = false; LeaveCriticalSection(&gPipeCS); }
        else gRunning = false;
    }
    InvalidateRect(hMain, NULL, FALSE);
}

