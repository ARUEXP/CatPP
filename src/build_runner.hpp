static bool syncAutoCMake(const std::wstring &root, bool forceCreate, std::wstring &outMsg, const std::wstring &compilerOverride = L"", const std::wstring &slnCfgOverride = L"")
{
    if (root.empty() || !dirExistsW(root)) { outMsg = L"Open a project folder first."; return false; }
    std::wstring cmPath = joinPath(root, L"CMakeLists.txt");
    bool exists = fileExists(cmPath);
    if (exists && !isCatppManagedCmake(cmPath))
    { outMsg = L"CMakeLists.txt is manually managed (no '# catpp-managed' header). Left untouched."; return false; }
    if (!exists && !forceCreate) return false;

    // Preserve user's chosen C++ standard if regenerating a managed file
    std::string cxxStd = std::to_string((gProjCxxStd == 17 || gProjCxxStd == 20 || gProjCxxStd == 23) ? gProjCxxStd : 20);
    if (exists)
    {
        std::ifstream pin(cmPath.c_str(), std::ios::binary);
        std::string line;
        while (std::getline(pin, line))
        {
            size_t fn = line.find_first_not_of(" \t\r");
            if (fn == std::string::npos || line[fn] == '#') continue;
            size_t sp = line.find("CMAKE_CXX_STANDARD", fn);
            if (sp == std::string::npos) continue;
            size_t p = sp + 18;
            if (p >= line.size() || (line[p] != ' ' && line[p] != '\t')) continue;
            while (p < line.size() && (line[p] == ' ' || line[p] == '\t' || line[p] == '"')) p++;
            size_t e = p;
            while (e < line.size() && isdigit((unsigned char)line[e])) e++;
            if (e > p) { cxxStd = line.substr(p, e - p); break; }
        }
    }

    // Collect project source files + scan #include directives
    std::vector<std::wstring> sources;
    DepFlags deps{};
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
                std::wstring loNm = toLowerW(nm);
                if (dep >= 6 || loNm == L"build" || loNm.rfind(L"build-", 0) == 0 || loNm.rfind(L"cmake-build-", 0) == 0 ||
                    loNm == L"out" || loNm == L".git" || loNm == L"third_party" || loNm == L"deps" ||
                    loNm == L"vendor" || loNm == L"examples" || loNm == L"tests")
                    continue;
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
                }
                else if (e == L"h" || e == L"hpp" || e == L"hxx")
                {
                    std::ifstream fin(full.c_str(), std::ios::binary);
                    std::string buf(32768, '\0');
                    fin.read(&buf[0], (std::streamsize)buf.size());
                    buf.resize((size_t)fin.gcount());
                    scanIncludeDeps(buf, deps);
                }
            }
        } while (FindNextFileW(hf, &fd));
        FindClose(hf);
    }
    std::sort(sources.begin(), sources.end());
    bool needGl = deps.gl, needGlu = deps.glu, needGlew = deps.glew, needGlfw = deps.glfw;
    bool needGlad1 = deps.glad1, needGlad2 = deps.glad2, needGlm = deps.glm, needStb = deps.stb;
    bool needImGui = deps.imgui, needSdl2 = deps.sdl2, needThreads = deps.threads;

    std::wstring tp = joinPath(root, L"third_party"), dpDir = joinPath(root, L"deps"), vnDir = joinPath(root, L"vendor");
    auto findInLibDirs = [&](const wchar_t *rel, int depth) -> std::wstring {
        const std::wstring *const bases[] = {&tp, &dpDir, &vnDir, &root};
        for (const std::wstring *base : bases)
        {
            std::wstring f = findSubdirWithFile(*base, rel, (*base == root) ? std::max(depth, 5) : depth);
            if (!f.empty()) return f;
        }
        return L"";
    };
    auto inSources = [&](const std::wstring &p) {
        for (const auto &s : sources) if (_wcsicmp(s.c_str(), p.c_str()) == 0) return true;
        return false;
    };
    std::wstring glfwDir = needGlfw ? findInLibDirs(L"include\\GLFW\\glfw3.h", 4) : L"";
    bool glfwHasCmake = !glfwDir.empty() && fileExists(joinPath(glfwDir, L"CMakeLists.txt"));
    std::wstring glad1Inc = needGlad1 ? findInLibDirs(L"glad\\glad.h", 5) : L"";
    std::wstring glad2Inc = needGlad2 ? findInLibDirs(L"glad\\gl.h", 5) : L"";
    std::wstring gladInc = !glad2Inc.empty() ? glad2Inc : glad1Inc;
    std::wstring gladCFile;
    if (needGlad2 || needGlad1)
    {
        const wchar_t *wantC = needGlad2 ? L"gl.c" : L"glad.c";
        for (const std::wstring *base : {&tp, &dpDir, &vnDir})
        {
            std::wstring d = findSubdirWithFile(*base, wantC, 5);
            if (!d.empty()) { std::wstring cand = joinPath(d, wantC); if (!inSources(cand)) { gladCFile = cand; break; } }
        }
        if (gladCFile.empty() && needGlad1 && !needGlad2)
        {
            std::wstring d = findSubdirWithFile(root, L"glad.c", 5);
            if (!d.empty()) { std::wstring cand = joinPath(d, L"glad.c"); if (!inSources(cand)) gladCFile = cand; }
        }
    }
    std::wstring glmInc = needGlm ? findInLibDirs(L"glm\\glm.hpp", 5) : L"";
    std::wstring stbInc = needStb ? findInLibDirs(L"stb_image.h", 5) : L"";
    std::wstring imguiDir = needImGui ? findInLibDirs(L"imgui.h", 4) : L"";
    auto discLibs = discoverLibs(root, slnCfgOverride.empty() ? L"Debug" : slnCfgOverride);
    std::wstring localGlfwLib = (needGlfw && !glfwHasCmake) ? findMatchingDiscoveredLib(discLibs, L"glfw3") : L"";
    std::wstring localGlewLib = needGlew ? findMatchingDiscoveredLib(discLibs, L"glew32") : L"";
    std::wstring localSdl2Lib = needSdl2 ? findMatchingDiscoveredLib(discLibs, L"SDL2") : L"";

    size_t sl = root.find_last_of(L"\\/");
    std::string pName = toUtf8(sanitizeProjName((sl == std::wstring::npos) ? root : root.substr(sl + 1)));
    if (pName.empty()) pName = "app";

    bool hasC = !gladCFile.empty();
    for (const auto &s : sources) if (fileExtLower(s) == L"c") { hasC = true; break; }

    std::string cm;
    cm += "# catpp-managed (CatPP auto-updates sources, headers & libraries on Run/Sync)\n";
    cm += "# Remove the first line above if you want to manage this file manually.\n";
    cm += "cmake_minimum_required(VERSION 3.20)\n";
    cm += "project(" + pName + (hasC ? " LANGUAGES C CXX)\n\n" : " LANGUAGES CXX)\n\n");
    cm += "set(CMAKE_CXX_STANDARD " + cxxStd + ")\n";
    cm += "set(CMAKE_CXX_STANDARD_REQUIRED ON)\n";
    cm += "set(CMAKE_EXPORT_COMPILE_COMMANDS ON)\n\n";

    std::string compDir = toUtf8(dirOfPath(resolveCompilerPath(compilerOverride.empty() ? gSet.compiler : compilerOverride)));
    bool sysGlfw = !compDir.empty() &&
                   (fileExists(joinPath(dirOfPath(fromUtf8(compDir)), L"lib\\libglfw3.a")) ||
                    fileExists(joinPath(dirOfPath(fromUtf8(compDir)), L"lib\\libglfw3dll.a")));
    bool fetchGlfw = false;
    if (needGlfw)
    {
        if (glfwHasCmake)
        {
            cm += "set(GLFW_BUILD_DOCS OFF CACHE BOOL \"\" FORCE)\n";
            cm += "set(GLFW_BUILD_TESTS OFF CACHE BOOL \"\" FORCE)\n";
            cm += "set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL \"\" FORCE)\n";
            cm += "add_subdirectory(\"" + toUtf8(relPathFrom(root, glfwDir)) + "\")\n\n";
        }
        else if (!sysGlfw && localGlfwLib.empty())
        {
            fetchGlfw = true;
            cm += "include(FetchContent)\n";
            cm += "FetchContent_Declare(\n    glfw\n    GIT_REPOSITORY https://github.com/glfw/glfw.git\n    GIT_TAG 3.4\n)\n";
            cm += "set(GLFW_BUILD_DOCS OFF CACHE BOOL \"\" FORCE)\n";
            cm += "set(GLFW_BUILD_TESTS OFF CACHE BOOL \"\" FORCE)\n";
            cm += "set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL \"\" FORCE)\n";
            cm += "FetchContent_MakeAvailable(glfw)\n\n";
        }
    }

    cm += "add_executable(${PROJECT_NAME}\n";
    if (sources.empty()) cm += "    src/main.cpp\n";
    else for (const auto &s : sources) cm += "    \"" + toUtf8(relPathFrom(root, s)) + "\"\n";
    if (!gladCFile.empty())
        cm += "    \"" + toUtf8(relPathFrom(root, gladCFile)) + "\"\n";
    if (!imguiDir.empty())
    {
        static const wchar_t *imCore[] = {L"imgui.cpp", L"imgui_draw.cpp", L"imgui_tables.cpp", L"imgui_widgets.cpp"};
        for (const wchar_t *f : imCore)
            if (fileExists(joinPath(imguiDir, f)) && !inSources(joinPath(imguiDir, f)))
                cm += "    \"" + toUtf8(relPathFrom(root, joinPath(imguiDir, f))) + "\"\n";
        if (needGlfw && fileExists(joinPath(imguiDir, L"backends\\imgui_impl_glfw.cpp")))
            cm += "    \"" + toUtf8(relPathFrom(root, joinPath(imguiDir, L"backends\\imgui_impl_glfw.cpp"))) + "\"\n";
        if ((needGl || needGlfw || needGlad1 || needGlad2 || needGlew) && fileExists(joinPath(imguiDir, L"backends\\imgui_impl_opengl3.cpp")))
            cm += "    \"" + toUtf8(relPathFrom(root, joinPath(imguiDir, L"backends\\imgui_impl_opengl3.cpp"))) + "\"\n";
    }
    cm += ")\n\n";

    std::vector<std::wstring> incs;
    auto pushInc = [&](const std::wstring &p) {
        if (p.empty()) return;
        std::wstring rel = relPathFrom(root, p);
        for (const auto &x : incs) if (_wcsicmp(x.c_str(), rel.c_str()) == 0) return;
        incs.push_back(rel);
    };
    if (dirExistsW(joinPath(root, L"include"))) pushInc(joinPath(root, L"include"));
    if (dirExistsW(joinPath(root, L"src"))) pushInc(joinPath(root, L"src"));
    if (!glad1Inc.empty()) pushInc(glad1Inc);
    if (!glad2Inc.empty()) pushInc(glad2Inc);
    if (!glmInc.empty()) pushInc(glmInc);
    if (!stbInc.empty()) pushInc(stbInc);
    if (!imguiDir.empty()) { pushInc(imguiDir); if (dirExistsW(joinPath(imguiDir, L"backends"))) pushInc(joinPath(imguiDir, L"backends")); }
    if (!incs.empty())
    {
        cm += "target_include_directories(${PROJECT_NAME} PRIVATE\n";
        for (const auto &i : incs) cm += "    \"" + toUtf8(i) + "\"\n";
        cm += ")\n\n";
    }

    std::vector<std::wstring> libDirs;
    auto pushLibDir = [&](const std::wstring &lp) {
        if (lp.empty()) return;
        std::wstring d = relPathFrom(root, dirOfPath(lp));
        for (const auto &x : libDirs) if (_wcsicmp(x.c_str(), d.c_str()) == 0) return;
        libDirs.push_back(d);
    };
    if (!localGlewLib.empty()) pushLibDir(localGlewLib);
    if (!localSdl2Lib.empty()) pushLibDir(localSdl2Lib);
    if (!libDirs.empty())
    {
        cm += "target_link_directories(${PROJECT_NAME} PRIVATE\n";
        for (const auto &ld : libDirs) cm += "    \"" + toUtf8(ld) + "\"\n";
        cm += ")\n\n";
    }
    std::vector<std::string> libs;
    if (needGlfw)
    {
        if (glfwHasCmake || fetchGlfw) libs.push_back("glfw");
        else if (!localGlfwLib.empty()) libs.push_back("\"${CMAKE_CURRENT_SOURCE_DIR}/" + toUtf8(relPathFrom(root, localGlfwLib)) + "\"");
        else libs.push_back("glfw3");
    }
    if (needSdl2) libs.push_back("SDL2");
    if (needGlew) libs.push_back("glew32");
    if (needGlu) libs.push_back("glu32");
    if (needGl || needGlfw || needGlad1 || needGlad2)
    { libs.push_back("opengl32"); libs.push_back("gdi32"); libs.push_back("user32"); libs.push_back("shell32"); }
    if (needThreads) libs.push_back("pthread");
    if (!libs.empty())
    {
        cm += "target_link_libraries(${PROJECT_NAME} PRIVATE";
        for (const auto &lb : libs) cm += " " + lb;
        cm += ")\n\n";
    }

    for (const wchar_t *resDir : {L"shaders", L"assets"})
    {
        if (dirExistsW(joinPath(root, resDir)))
        {
            std::string rd = toUtf8(resDir);
            cm += "add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD\n";
            cm += "    COMMAND ${CMAKE_COMMAND} -E copy_directory\n";
            cm += "        \"${CMAKE_CURRENT_SOURCE_DIR}/" + rd + "\"\n";
            cm += "        \"$<TARGET_FILE_DIR:${PROJECT_NAME}>/" + rd + "\")\n";
        }
    }

    if (!writeUtf8Atomic(cmPath, cm)) { outMsg = L"Could not write CMakeLists.txt."; return false; }
    outMsg = L"CMakeLists.txt synced (" + std::to_wstring(std::max<size_t>(1, sources.size())) + L" source file(s), " +
             std::to_wstring(incs.size()) + L" include dir(s), " + std::to_wstring(libs.size()) + L" lib(s)).";
    return true;
}
static std::wstring buildAutoGlArgs(const std::wstring &srcPath, const std::wstring &cwd, const std::wstring &compDir, std::wstring &outSummary, const std::wstring &expRootOverride = L"", const std::wstring &slnCfgOverride = L"")
{
    std::ifstream in(srcPath.c_str(), std::ios::binary);
    if (!in) return L"";
    std::string head(32768, '\0');
    in.read(&head[0], (std::streamsize)head.size());
    head.resize((size_t)in.gcount());
    DepFlags d{};
    scanIncludeDeps(head, d);
    bool needGl = d.gl, needGlu = d.glu, needGlew = d.glew, needGlfw = d.glfw;
    bool needGlad1 = d.glad1, needGlad2 = d.glad2, needGlm = d.glm, needStb = d.stb;
    bool needSdl2 = d.sdl2, needThreads = d.threads, needWinsock = d.winsock;
    if (!needGl && !needGlfw && !needGlad1 && !needGlad2 && !needGlm && !needStb && !needSdl2 && !needThreads && !needWinsock) return L"";
    std::wstring args, sum;
    std::vector<std::wstring> roots;
    if (!cwd.empty()) roots.push_back(cwd);
    if (!expRootOverride.empty() && _wcsicmp(expRootOverride.c_str(), cwd.c_str()) != 0) roots.push_back(expRootOverride);
    auto safeArgPath = [](const std::wstring &p) {
        return winQuoteArg(stripTrailSlash(p));
    };
    auto addIncDeep = [&](const wchar_t *relHeader) {
        for (const auto &rt : roots)
        {
            std::wstring found = findSubdirWithFile(rt, relHeader, 5);
            if (!found.empty()) { args += L" -I" + safeArgPath(found); return; }
        }
    };
    if (needGlad1) addIncDeep(L"glad\\glad.h");
    if (needGlad2) addIncDeep(L"glad\\gl.h");
    if (needGlfw) addIncDeep(L"GLFW\\glfw3.h");
    if (needGlm) addIncDeep(L"glm\\glm.hpp");
    if (needStb) addIncDeep(L"stb_image.h");
    if (needGlad1 || needGlad2)
    {
        const wchar_t *cName = needGlad2 ? L"gl.c" : L"glad.c";
        bool foundC = false;
        for (const auto &rt : roots)
        {
            if (foundC) break;
            for (const wchar_t *sub : {L"third_party", L"deps", L"vendor"})
            {
                std::wstring found = findSubdirWithFile(joinPath(rt, sub), cName, 5);
                if (!found.empty()) { args += L" " + safeArgPath(joinPath(found, cName)); sum += cName; sum += L" "; foundC = true; break; }
            }
            if (!foundC && needGlad1 && !needGlad2)
            {
                std::wstring found = findSubdirWithFile(rt, cName, 5);
                if (!found.empty()) { args += L" " + safeArgPath(joinPath(found, cName)); sum += cName; sum += L" "; foundC = true; }
            }
        }
    }
    std::wstring libDir = joinPath(dirOfPath(compDir), L"lib");
    std::wstring cfgUse = slnCfgOverride.empty() ? L"Debug" : slnCfgOverride;
    std::vector<std::wstring> discLibs;
    for (const auto &rt : roots)
    {
        auto part = discoverLibs(rt, cfgUse);
        discLibs.insert(discLibs.end(), part.begin(), part.end());
    }
    if (needGlfw)
    {
        if (fileExists(joinPath(libDir, L"libglfw3.a")) || fileExists(joinPath(libDir, L"libglfw3dll.a")))
        { args += L" -lglfw3"; sum += L"-lglfw3 "; }
        else
        {
            std::wstring local = findMatchingDiscoveredLib(discLibs, L"glfw3");
            if (!local.empty()) { args += L" " + safeArgPath(local); sum += L"glfw3.lib "; }
        }
    }
    if (needSdl2) { args += L" -lSDL2"; sum += L"-lSDL2 "; }
    if (needGlew) { args += L" -lglew32"; sum += L"-lglew32 "; }
    if (needGlu) { args += L" -lglu32"; sum += L"-lglu32 "; }
    if (needGl || needGlfw || needGlad1 || needGlad2)
    { args += L" -lopengl32 -lgdi32 -luser32 -lshell32"; sum += L"-lopengl32 -lgdi32 -luser32 -lshell32 "; }
    if (needThreads) { args += L" -lpthread"; sum += L"-lpthread "; }
    if (needWinsock) { args += L" -lws2_32"; sum += L"-lws2_32 "; }
    outSummary = sum;
    return args;
}
static bool parseCompilerDiag(const std::wstring &line, std::wstring &outFile, int &outLine, int &outCol)
{
    std::wstring s = line;
    // Strip optional parallel MSBuild prefix ("1>") and leading whitespace
    size_t lead = 0;
    while (lead < s.size() && iswspace(s[lead])) lead++;
    size_t dg = lead;
    while (dg < s.size() && iswdigit(s[dg])) dg++;
    if (dg > lead && dg < s.size() && s[dg] == L'>') lead = dg + 1;
    if (lead > 0) s.erase(0, lead);
    // MSVC / MSBuild diagnostic format: path\file.cpp(line,col): error Cxxxx: ...
    auto hasDiagWord = [](const std::wstring &tail) {
        auto match = [&](const wchar_t *kw, size_t kl) {
            return tail.size() >= kl && _wcsnicmp(tail.c_str(), kw, kl) == 0 &&
                   (tail.size() == kl || tail[kl] == L':' || iswspace(tail[kl]));
        };
        return match(L"error", 5) || match(L"warning", 7) || match(L"fatal error", 11) || match(L"note", 4);
    };
    size_t lp = 0;
    while ((lp = s.find(L'(', lp)) != std::wstring::npos)
    {
        if (lp > 0 && lp + 1 < s.size() && iswdigit(s[lp + 1]))
        {
            size_t rp = s.find(L')', lp + 1);
            if (rp != std::wstring::npos && rp + 1 < s.size() && s[rp + 1] == L':')
            {
                std::wstring inside = s.substr(lp + 1, rp - lp - 1);
                bool digitsOk = true; size_t commaCnt = 0;
                for (wchar_t dc : inside)
                {
                    if (dc == L',') { commaCnt++; if (commaCnt > 1) digitsOk = false; }
                    else if (!iswdigit(dc)) digitsOk = false;
                }
                if (digitsOk)
                {
                    size_t cm = inside.find(L',');
                    int mLn = _wtoi(inside.c_str()), mCol = (cm != std::wstring::npos) ? _wtoi(inside.c_str() + cm + 1) : 1;
                    if (mLn > 0)
                    {
                        std::wstring tail = s.substr(rp + 2);
                        while (!tail.empty() && iswspace(tail.front())) tail.erase(tail.begin());
                        if (hasDiagWord(tail))
                        {
                            outFile = s.substr(0, lp);
                            outLine = mLn;
                            outCol = std::max(1, mCol);
                            return true;
                        }
                    }
                }
            }
        }
        lp++;
    }
    const std::wstring incPfx = L"In file included from ";
    if (s.rfind(incPfx, 0) == 0) s.erase(0, incPfx.size());
    size_t n = s.size();
    size_t start = (n >= 3 && iswalpha(s[0]) && s[1] == L':' && (s[2] == L'\\' || s[2] == L'/')) ? 2 : 0;
    size_t c1 = s.find(L':', start);
    if (c1 == std::wstring::npos || c1 == 0 || c1 + 1 >= n || !iswdigit(s[c1 + 1])) return false;
    size_t p = c1 + 1;
    int ln = 0;
    while (p < n && iswdigit(s[p])) { if (ln < 100000000) ln = ln * 10 + (s[p] - L'0'); p++; }
    if (ln <= 0 || p >= n || (s[p] != L':' && s[p] != L',')) return false;
    int col = 1;
    if (s[p] == L':' && p + 1 < n && iswdigit(s[p + 1]))
    {
        col = 0;
        p++;
        while (p < n && iswdigit(s[p])) { if (col < 100000000) col = col * 10 + (s[p] - L'0'); p++; }
        if (col <= 0) col = 1;
        if (p >= n || (s[p] != L':' && s[p] != L',')) return false;
    }
    bool isInc = (line.rfind(incPfx, 0) == 0);
    if (!isInc)
    {
        std::wstring tail = s.substr(p + 1);
        while (!tail.empty() && iswspace(tail.front())) tail.erase(tail.begin());
        if (_wcsnicmp(tail.c_str(), L"error", 5) != 0 &&
            _wcsnicmp(tail.c_str(), L"warning", 7) != 0 &&
            _wcsnicmp(tail.c_str(), L"fatal error", 11) != 0 &&
            _wcsnicmp(tail.c_str(), L"note", 4) != 0)
            return false;
    }
    outFile = s.substr(0, c1);
    outLine = ln;
    outCol = col;
    return true;
}
struct RunJob
{
    std::wstring srcPath, exePath, compiler, compFlags, cwd, cmakeExe, cmakeRoot;
    std::wstring slnPath, slnConfig, slnPlatform, vsGen, pythonExe;
    std::wstring projName, projDir, glfwTag, expRootSnapshot, slnConfigSnapshot;
    std::vector<SlnProject> slnProjects;
    uint64_t gen;
    int mode = 0; // 0=CMake/single-file, 1=build/run .sln/.slnx, 2=CMake generate VS solution, 3=create/setup project, 4=run Python
    int projType = 0, glMode = 0, glVer = 0, cxxStdSnapshot = 20;
    bool tempSrc = false, isCmake = false, autoSyncCmake = false, runAfter = true, useLightweightVs = true;
};
static DWORD WINAPI runWorkerProc(LPVOID param)
{
    RunJob *job = (RunJob *)param;
    auto utf8 = [](const std::wstring &w) { return toUtf8(w); };
    auto cleanup = [&]() {
        if (!job->isCmake) DeleteFileW(job->exePath.c_str());
        if (job->tempSrc) DeleteFileW(job->srcPath.c_str());
    };
    auto isStale = [&]() {
        if (!gPipeCSInit) return (bool)gClosing;
        EnterCriticalSection(&gPipeCS);
        bool s = (gRunGen != job->gen || gClosing);
        LeaveCriticalSection(&gPipeCS);
        return s;
    };
    auto push = [&](const std::string &s) { if (!isStale()) appendPipeUtf8(false, s); };
    auto finish = [&](DWORD code) {
        bool stale = false;
        if (gPipeCSInit)
        {
            EnterCriticalSection(&gPipeCS);
            if (gRunGen == job->gen) gRunning = false;
            else stale = true;
            LeaveCriticalSection(&gPipeCS);
        }
        cleanup();
        if (!stale && !gClosing && hMain) PostMessageW(hMain, WM_APP_RUNDONE, code, 0);
        delete job;
    };
    auto runStep = [&](const std::wstring &cmd, const std::wstring &cwd, const std::wstring &envPath, DWORD &outExit) {
        if (isStale()) return false;
        HANDLE jobH = createKillOnCloseJob();
        HANDLE hp = NULL, hi = NULL, ho = NULL;
        if (!spawnPiped(cmd, cwd, hp, hi, ho, envPath, jobH, false))
        {
            if (jobH) CloseHandle(jobH);
            return false;
        }
        bool cancelled = false;
        if (gPipeCSInit)
        {
            EnterCriticalSection(&gPipeCS);
            if (gRunGen != job->gen || gClosing) cancelled = true;
            else { gRunProc = hp; gRunJob = jobH; }
            LeaveCriticalSection(&gPipeCS);
        }
        if (cancelled)
        {
            CloseHandle(hi); CloseHandle(ho);
            if (jobH) { TerminateJobObject(jobH, 1); CloseHandle(jobH); }
            TerminateProcess(hp, 1);
            WaitForSingleObject(hp, 2000);
            CloseHandle(hp);
            return false;
        }
        CloseHandle(hi);
        char b[4096]; DWORD got = 0;
        std::string carry;
        while (ReadFile(ho, b, sizeof(b), &got, NULL) && got > 0)
        {
            if (isStale()) break;
            std::string ready = decodeUtf8Carry(carry, b, got);
            if (!ready.empty()) push(ready);
        }
        if (!isStale() && !carry.empty()) push(carry);
        CloseHandle(ho);
        WaitForSingleObject(hp, INFINITE);
        outExit = 1; GetExitCodeProcess(hp, &outExit);
        if (gPipeCSInit)
        {
            EnterCriticalSection(&gPipeCS);
            if (gRunProc == hp) gRunProc = NULL;
            if (gRunJob == jobH) gRunJob = NULL;
            else jobH = NULL; // stopRun already closed it
            LeaveCriticalSection(&gPipeCS);
        }
        CloseHandle(hp);
        if (jobH) CloseHandle(jobH);
        return true;
    };
    LARGE_INTEGER f{}, t0{}, t1{}; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&t0);
    std::wstring compDir = dirOfPath(job->compiler);
    std::wstring envPath = compDir;
    std::wstring runExe = job->exePath;
    if (job->mode == 4)
    {
        if (job->pythonExe.empty() || !fileExists(job->pythonExe))
        { push("python.exe not found. Install Python or add it to PATH.\n"); finish(1); return 0; }
        std::wstring pyCmd = winQuoteArg(job->pythonExe) + L" -u " + winQuoteArg(job->srcPath);
        DWORD pExit = 1;
        if (!runStep(pyCmd, job->cwd, envPath, pExit))
        { if (isStale()) { cleanup(); delete job; return 0; } push("Failed to launch Python.\n"); finish(1); return 0; }
        QueryPerformanceCounter(&t1);
        double ms = (double)(t1.QuadPart - t0.QuadPart) * 1000.0 / (double)f.QuadPart;
        if (!isStale())
        {
            char tail[96]; snprintf(tail, sizeof(tail), "\n[exit %lu \xC2\xB7 %.0f ms]\n", (unsigned long)pExit, ms);
            push(tail);
        }
        finish(pExit); return 0;
    }
    if (job->mode == 3)
    {
        // Automatic project creator & LearnOpenGL GLFW + GLAD setup (CMake C++, VS C++, manual, C++, Python)
        std::wstring safeName = sanitizeProjName(job->projName);
        std::wstring pRoot = joinPath(job->projDir, safeName);
        ensureDirTreeW(pRoot);
        std::wstring lbl = projectLabelFor(job->projType, job->glMode);
        auto queueOpen = [&](const std::wstring &openFile, const std::wstring &actSln = L"") {
            if (gPipeCSInit)
            {
                EnterCriticalSection(&gPipeCS);
                if (gRunGen == job->gen && !gClosing)
                {
                    gPendingOpenFolder = pRoot;
                    gPendingOpenFile = openFile;
                    gPendingActivateSln = actSln;
                    gPendingRecentName = safeName;
                    gPendingRecentPath = pRoot;
                    gPendingRecentLabel = lbl;
                    gPendingRefreshExp = true;
                }
                LeaveCriticalSection(&gPipeCS);
            }
        };
        if (job->projType == 0)
        {
            std::wstring pyFile = joinPath(pRoot, L"main.py");
            if (!fileExists(pyFile))
                writeUtf8Atomic(pyFile, "def main():\n    print(\"Hello from " + utf8(safeName) + "!\")\n\n\nif __name__ == \"__main__\":\n    main()\n");
            push("[project ready] " + utf8(pRoot) + " (" + utf8(lbl) + ")\nPress Ctrl+R to run main.py.\n");
            queueOpen(pyFile);
            finish(0); return 0;
        }
        if (job->projType == 1)
        {
            if (job->glMode == 0)
            {
                std::wstring mainCpp = joinPath(pRoot, L"main.cpp");
                if (!fileExists(mainCpp))
                    writeUtf8Atomic(mainCpp,
                        "#include <iostream>\n"
                        "using std::cout;\n"
                        "using std::cin;\n\n"
                        "int main() {\n"
                        "    cout << \"Hello World!\";\n"
                        "    return 0;\n"
                        "}\n");
                push("[project ready] " + utf8(pRoot) + " (" + utf8(lbl) + ")\nPress Ctrl+R to compile & run main.cpp.\n");
                queueOpen(mainCpp);
                finish(0); return 0;
            }
            CreateDirectoryW(joinPath(pRoot, L"src").c_str(), NULL);
            CreateDirectoryW(joinPath(pRoot, L"include").c_str(), NULL);
            std::wstring mainCpp = joinPath(pRoot, L"src\\main.cpp");
            if (!fileExists(mainCpp))
                writeUtf8Atomic(mainCpp, "#include <iostream>\n\nint main() {\n    std::cout << \"Hello from " + utf8(safeName) + "!\\n\";\n    return 0;\n}\n");
            std::wstring sm;
            syncAutoCMake(pRoot, true, sm, job->compiler, job->slnConfigSnapshot);
            push("[project ready] " + utf8(pRoot) + " (" + utf8(lbl) + ")\n" + utf8(sm) + "\nPress Ctrl+R to build & run.\n");
            queueOpen(mainCpp);
            finish(0); return 0;
        }
        // OpenGL (manual / CMake C++ / VS C++)
        CreateDirectoryW(joinPath(pRoot, L"src").c_str(), NULL);
        CreateDirectoryW(joinPath(pRoot, L"include").c_str(), NULL);
        if (job->glMode != 0) CreateDirectoryW(joinPath(pRoot, L"libs").c_str(), NULL);
        CreateDirectoryW(joinPath(pRoot, L"third_party").c_str(), NULL);
        const GlVerOpt &gv = kGlVers[std::clamp(job->glVer, 0, kNumGlVers - 1)];
        bool isCompat = (wcscmp(gv.profile, L"compatibility") == 0);
        bool isGl32 = (gv.maj == 3 && gv.min == 2);
        std::string glslV = utf8(gv.glslVer);
        std::wstring mainCpp = joinPath(pRoot, L"src\\main.cpp");
        std::string vertAttribs = isGl32
            ? "in vec3 aPos;\nin vec3 aColor;\n"
            : "layout (location = 0) in vec3 aPos;\nlayout (location = 1) in vec3 aColor;\n";
        std::string bindAttribs = isGl32
            ? "    glBindAttribLocation(prog, 0, \"aPos\"); glBindAttribLocation(prog, 1, \"aColor\");\n"
            : "";
        std::string glStarter =
            "#include <glad/glad.h>\n#include <GLFW/glfw3.h>\n#include <iostream>\n\n"
            "static const char* kVert = R\"(\n#version " + glslV + "\n" + vertAttribs + "out vec3 vColor;\nvoid main() {\n    vColor = aColor;\n    gl_Position = vec4(aPos, 1.0);\n}\n)\";\n"
            "static const char* kFrag = R\"(\n#version " + glslV + "\nin vec3 vColor;\nout vec4 FragColor;\nvoid main() {\n    FragColor = vec4(vColor, 1.0);\n}\n)\";\n\n"
            "static GLuint compile(GLenum t, const char* s) {\n    GLuint sh = glCreateShader(t); glShaderSource(sh, 1, &s, nullptr); glCompileShader(sh); return sh;\n}\n\n"
            "int main() {\n    if (!glfwInit()) { std::cerr << \"GLFW init failed\\n\"; return -1; }\n"
            "    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, " + std::to_string(gv.maj) + ");\n"
            "    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, " + std::to_string(gv.min) + ");\n"
            "    glfwWindowHint(GLFW_OPENGL_PROFILE, " + std::string(isCompat ? "GLFW_OPENGL_COMPAT_PROFILE" : "GLFW_OPENGL_CORE_PROFILE") + ");\n"
            "    GLFWwindow* win = glfwCreateWindow(800, 600, \"" + utf8(safeName) + "\", nullptr, nullptr);\n"
            "    if (!win) { std::cerr << \"Window creation failed\\n\"; glfwTerminate(); return -1; }\n"
            "    glfwMakeContextCurrent(win);\n    glfwSwapInterval(1);\n"
            "    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) { std::cerr << \"GLAD init failed\\n\"; glfwDestroyWindow(win); glfwTerminate(); return -1; }\n"
            "    GLuint vs = compile(GL_VERTEX_SHADER, kVert), fs = compile(GL_FRAGMENT_SHADER, kFrag);\n"
            "    GLuint prog = glCreateProgram(); glAttachShader(prog, vs); glAttachShader(prog, fs);\n" + bindAttribs +
            "    glLinkProgram(prog);\n    glDeleteShader(vs); glDeleteShader(fs);\n"
            "    float verts[] = {\n        -0.5f, -0.5f, 0.0f, 1.0f, 0.3f, 0.3f,\n         0.5f, -0.5f, 0.0f, 0.3f, 0.9f, 0.4f,\n         0.0f,  0.5f, 0.0f, 0.3f, 0.6f, 1.0f\n    };\n"
            "    GLuint vao = 0, vbo = 0;\n    glGenVertexArrays(1, &vao); glGenBuffers(1, &vbo);\n"
            "    glBindVertexArray(vao); glBindBuffer(GL_ARRAY_BUFFER, vbo);\n"
            "    glBufferData(GL_ARRAY_BUFFER, sizeof(verts), verts, GL_STATIC_DRAW);\n"
            "    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0); glEnableVertexAttribArray(0);\n"
            "    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(3 * sizeof(float))); glEnableVertexAttribArray(1);\n"
            "    while (!glfwWindowShouldClose(win)) {\n"
            "        if (glfwGetKey(win, GLFW_KEY_ESCAPE) == GLFW_PRESS) glfwSetWindowShouldClose(win, GLFW_TRUE);\n"
            "        int fw = 1, fh = 1; glfwGetFramebufferSize(win, &fw, &fh); glViewport(0, 0, fw, fh);\n"
            "        glClearColor(0.08f, 0.09f, 0.12f, 1.0f); glClear(GL_COLOR_BUFFER_BIT);\n"
            "        glUseProgram(prog); glBindVertexArray(vao); glDrawArrays(GL_TRIANGLES, 0, 3);\n"
            "        glfwSwapBuffers(win); glfwPollEvents();\n    }\n"
            "    glDeleteVertexArrays(1, &vao); glDeleteBuffers(1, &vbo); glDeleteProgram(prog);\n"
            "    glfwDestroyWindow(win); glfwTerminate();\n    return 0;\n}\n";
        if (!fileExists(mainCpp)) writeUtf8Atomic(mainCpp, glStarter);
        if (job->glMode == 2)
        {
            std::wstring md = joinPath(pRoot, L"SETUP_MANUAL.md");
            writeUtf8Atomic(md,
                "# " + utf8(safeName) + " (OpenGL manual setup)\n\n"
                "Target: **OpenGL " + utf8(gv.label) + "**\n\n"
                "Folders created:\n- `src/main.cpp` \u2014 OpenGL " + utf8(gv.label) + " starter\n- `include/` \u2014 put `GLFW/`, `glad/`, `KHR/` here\n- `libs/` \u2014 put `glfw3.lib` or `libglfw3.a` here\n- `third_party/` \u2014 put source libraries here\n\n"
                "## Build GLFW with CMake CLI\n```cmd\ncmake -S third_party/glfw -B third_party/glfw/build -G Ninja -DCMAKE_BUILD_TYPE=Debug\ncmake --build third_party/glfw/build --parallel\n```\n\n"
                "## Build manually with MinGW\n```cmd\ng++ -std=c++20 src/main.cpp src/glad.c -Iinclude -Llibs -l:glfw3.lib -lopengl32 -lgdi32 -luser32 -lshell32 -o app.exe\n```\n");
            push("[project ready] " + utf8(pRoot) + " (OpenGL (manual) \u00B7 " + utf8(gv.label) + ")\nOpen SETUP_MANUAL.md for terminal steps.\n");
            queueOpen(md);
            finish(0); return 0;
        }
        // Automated latest GLFW + version-matched GLAD cache under %LOCALAPPDATA%\CatPP\deps
        std::wstring depsCache = joinPath(catppDataDir(), L"deps");
        ensureDirTreeW(depsCache);
        std::wstring curlExe = systemToolPath(L"curl.exe");
        std::wstring tarExe = systemToolPath(L"tar.exe");
        std::wstring gTag = job->glfwTag;
        if (gTag.empty() || !isSafeGlfwTag(gTag)) gTag = resolveLatestGlfwTag();
        if (gTag.empty() || !isSafeGlfwTag(gTag)) gTag = findNewestCachedGlfwTag();
        if (gTag.empty() || !isSafeGlfwTag(gTag)) { push("Failed to determine latest GLFW release. Check internet connection.\n"); finish(1); return 0; }
        std::wstring glfwCache = cachedGlfwDirFor(gTag);
        std::wstring gladCache = cachedGladDirFor(job->glVer);
        std::wstring uniq = std::to_wstring(GetCurrentProcessId()) + L"_" + std::to_wstring(job->gen);
        auto runQuiet = [&](const std::wstring &cmd, const std::wstring &cwd, DWORD &ex) {
            return runStep(cmd, cwd, envPath, ex) && !isStale() && ex == 0;
        };
        if (!fileExists(joinPath(glfwCache, L"CMakeLists.txt")))
        {
            push("[setup 1/4] Downloading official GLFW " + utf8(gTag) + " source...\n");
            std::wstring zip = joinPath(depsCache, L"glfw-" + gTag + L"-" + uniq + L".zip");
            std::wstring stage = joinPath(depsCache, L".stage-glfw-" + uniq);
            deleteDirTreeFast(stage); ensureDirTreeW(stage);
            DWORD ex = 1;
            if (!runQuiet(winQuoteArg(curlExe) + L" -fsSL --retry 2 -m 60 -o " + winQuoteArg(zip) + L" " + winQuoteArg(L"https://github.com/glfw/glfw/archive/refs/tags/" + gTag + L".zip"), depsCache, ex))
            { DeleteFileW(zip.c_str()); deleteDirTreeFast(stage); push("Failed to download GLFW " + utf8(gTag) + ".\n"); finish(1); return 0; }
            if (!runQuiet(winQuoteArg(tarExe) + L" -xf " + winQuoteArg(zip) + L" -C " + winQuoteArg(stage), depsCache, ex))
            { DeleteFileW(zip.c_str()); deleteDirTreeFast(stage); push("Failed to extract glfw-" + utf8(gTag) + ".zip.\n"); finish(1); return 0; }
            DeleteFileW(zip.c_str());
            std::wstring inner = joinPath(stage, L"glfw-" + gTag);
            if (!fileExists(joinPath(inner, L"CMakeLists.txt")))
            { deleteDirTreeFast(stage); push("Downloaded GLFW archive is missing CMakeLists.txt.\n"); finish(1); return 0; }
            deleteDirTreeFast(glfwCache);
            if (!MoveFileExW(inner.c_str(), glfwCache.c_str(), MOVEFILE_WRITE_THROUGH))
            { copyDirTreeW(inner, glfwCache); }
            deleteDirTreeFast(stage);
            if (!fileExists(joinPath(glfwCache, L"CMakeLists.txt")))
            { push("Failed to install GLFW " + utf8(gTag) + " into cache.\n"); finish(1); return 0; }
        }
        else push("[setup 1/4] Using cached GLFW " + utf8(gTag) + " source.\n");

        if (!fileExists(joinPath(gladCache, L"include\\glad\\glad.h")) || !fileExists(joinPath(gladCache, L"src\\glad.c")))
        {
            push("[setup 2/4] Generating official GLAD (OpenGL " + utf8(gv.label) + ")...\n");
            std::wstring post = std::wstring(L"language=c&specification=gl&api=gl%3D") + gv.apiVer + L"&profile=" + gv.profile + L"&loader=on";
            std::wstring genUrl = captureCmdFirstLine(winQuoteArg(curlExe) + L" -fsSL --retry 2 -m 20 -o NUL -w \"%{url_effective}\" -d " + winQuoteArg(post) + L" \"https://glad.dav1d.de/generate\"");
            if (!isSafeUrl(genUrl, L"https://glad.dav1d.de/generated/"))
            { push("Failed to generate GLAD from glad.dav1d.de.\n"); finish(1); return 0; }
            if (genUrl.back() != L'/') genUrl.push_back(L'/');
            std::wstring gZip = joinPath(depsCache, L"glad-" + uniq + L".zip");
            std::wstring stage = joinPath(depsCache, L".stage-glad-" + uniq);
            deleteDirTreeFast(stage); ensureDirTreeW(stage);
            DWORD ex = 1;
            if (!runQuiet(winQuoteArg(curlExe) + L" -fsSL --retry 2 -m 30 -o " + winQuoteArg(gZip) + L" " + winQuoteArg(genUrl + L"glad.zip"), depsCache, ex))
            { DeleteFileW(gZip.c_str()); deleteDirTreeFast(stage); push("Failed to download glad.zip.\n"); finish(1); return 0; }
            if (!runQuiet(winQuoteArg(tarExe) + L" -xf " + winQuoteArg(gZip) + L" -C " + winQuoteArg(stage), depsCache, ex))
            { DeleteFileW(gZip.c_str()); deleteDirTreeFast(stage); push("Failed to extract glad.zip.\n"); finish(1); return 0; }
            DeleteFileW(gZip.c_str());
            if (!fileExists(joinPath(stage, L"include\\glad\\glad.h")) || !fileExists(joinPath(stage, L"src\\glad.c")))
            { deleteDirTreeFast(stage); push("Generated GLAD archive is incomplete.\n"); finish(1); return 0; }
            deleteDirTreeFast(gladCache);
            if (!MoveFileExW(stage.c_str(), gladCache.c_str(), MOVEFILE_WRITE_THROUGH))
            { copyDirTreeW(stage, gladCache); deleteDirTreeFast(stage); }
            if (!fileExists(joinPath(gladCache, L"include\\glad\\glad.h")) || !fileExists(joinPath(gladCache, L"src\\glad.c")))
            { push("Failed to install GLAD into cache.\n"); finish(1); return 0; }
        }
        else push("[setup 2/4] Using cached GLAD (OpenGL " + utf8(gv.label) + ").\n");

        std::wstring projGlfw = joinPath(pRoot, L"third_party\\glfw");
        push("[setup 3/4] Installing GLFW " + utf8(gTag) + " & GLAD (" + utf8(gv.label) + ") into project...\n");
        copyDirTreeW(glfwCache, projGlfw);
        copyDirTreeW(joinPath(gladCache, L"include"), joinPath(pRoot, L"include"));
        if (!CopyFileW(joinPath(gladCache, L"src\\glad.c").c_str(), joinPath(pRoot, L"src\\glad.c").c_str(), FALSE))
        { push("Failed to copy src\\glad.c into project.\n"); finish(1); return 0; }

        std::wstring cmakeExe = job->cmakeExe.empty() ? findCMake() : job->cmakeExe;
        std::wstring cmakeDir = dirOfPath(cmakeExe);
        if (!cmakeDir.empty() && _wcsicmp(cmakeDir.c_str(), compDir.c_str()) != 0)
            envPath = envPath.empty() ? cmakeDir : (envPath + L";" + cmakeDir);
        const MsBuildInfo &mb = probeMsBuild();
        if (job->glMode == 1 && cmakeExe.empty())
        { push("CMake not found. Run File -> Tools & Dependencies... to install portable CMake.\n"); finish(1); return 0; }
        bool useLw = (job->glMode == 1) && (job->useLightweightVs || mb.exe.empty() || mb.cmakeGen.empty());
        if (job->glMode == 1)
        {
            copyDirTreeW(joinPath(projGlfw, L"include\\GLFW"), joinPath(pRoot, L"include\\GLFW"));
            std::wstring gBuild = joinPath(projGlfw, L"build");
            DWORD ex = 1;
            if (useLw)
            {
                // Lightweight VS-style workflow (NO Visual Studio IDE / MSVC required!)
                if (job->compiler.empty() || !fileExists(job->compiler))
                { push("MinGW g++.exe not found. Run File -> Tools & Dependencies... to install w64devkit.\n"); finish(1); return 0; }
                std::wstring ninja = findNinja(cmakeDir);
                std::wstring nDir = dirOfPath(ninja);
                if (!nDir.empty() && _wcsicmp(nDir.c_str(), compDir.c_str()) != 0 && _wcsicmp(nDir.c_str(), cmakeDir.c_str()) != 0)
                    envPath = envPath.empty() ? nDir : (envPath + L";" + nDir);
                push("[setup 4/4] Lightweight mode: CMake CLI building glfw3.lib without Visual Studio...\n");
                std::wstring gCfg = winQuoteArg(cmakeExe) + L" -S " + winQuoteArg(stripTrailSlash(projGlfw)) + L" -B " + winQuoteArg(stripTrailSlash(gBuild));
                if (!ninja.empty()) gCfg += L" -G Ninja";
                else if (fileExists(compDir + L"\\mingw32-make.exe")) gCfg += L" -G \"MinGW Makefiles\"";
                std::wstring cc = joinPath(compDir, L"gcc.exe");
                if (!compDir.empty() && fileExists(cc)) gCfg += L" -DCMAKE_C_COMPILER=" + winQuoteArg(cc);
                gCfg += L" -DCMAKE_BUILD_TYPE=Debug -DGLFW_BUILD_DOCS=OFF -DGLFW_BUILD_TESTS=OFF -DGLFW_BUILD_EXAMPLES=OFF";
                if (!runQuiet(gCfg, pRoot, ex))
                { push("\n[setup failed during GLFW CMake configure]\n"); finish(ex ? ex : 1); return 0; }
                if (!runQuiet(winQuoteArg(cmakeExe) + L" --build " + winQuoteArg(stripTrailSlash(gBuild)) + L" --parallel", gBuild, ex))
                { push("\n[setup failed building GLFW static library]\n"); finish(ex ? ex : 1); return 0; }
                std::wstring builtA = findSubdirWithFile(gBuild, L"libglfw3.a", 5);
                if (builtA.empty()) { push("Warning: libglfw3.a not found under third_party\\glfw\\build.\n"); finish(1); return 0; }
                if (!CopyFileW(joinPath(builtA, L"libglfw3.a").c_str(), joinPath(pRoot, L"libs\\glfw3.lib").c_str(), FALSE))
                { push("Failed to copy libglfw3.a -> libs\\glfw3.lib.\n"); finish(1); return 0; }
                push("[lib] Built glfw3.lib -> libs\\glfw3.lib (lightweight MinGW static archive)\n");
                std::wstring slnxPath, sMsg;
                if (!generateNativeSolution(pRoot, slnxPath, sMsg))
                { push(utf8(sMsg) + "\n"); finish(1); return 0; }
                push("[solution] " + utf8(sMsg) + "\n");
                std::wstring dbgDir = joinPath(pRoot, L"Debug");
                std::wstring objDir = joinPath(pRoot, L"build\\obj\\Debug");
                ensureDirTreeW(dbgDir); ensureDirTreeW(objDir);
                std::wstring incDir = stripTrailSlash(joinPath(pRoot, L"include"));
                std::wstring gladObj = joinPath(objDir, L"glad.o");
                std::wstring mainObj = joinPath(objDir, L"main.o");
                std::wstring outExe = joinPath(dbgDir, safeName + L".exe");
                push("[build] Compiling " + utf8(safeName) + " -> Debug\\" + utf8(safeName) + ".exe...\n");
                std::wstring ccUse = (!compDir.empty() && fileExists(cc)) ? cc : job->compiler;
                std::wstring cGlad = winQuoteArg(ccUse) + L" -g -O0 -I" + winQuoteArg(incDir) + L" -c " + winQuoteArg(joinPath(pRoot, L"src\\glad.c")) + L" -o " + winQuoteArg(gladObj);
                std::wstring cMain = winQuoteArg(job->compiler) + L" -g -O0 -std=c++20 -I" + winQuoteArg(incDir) + L" -c " + winQuoteArg(mainCpp) + L" -o " + winQuoteArg(mainObj);
                std::wstring lCmd = winQuoteArg(job->compiler) + L" -g -O0 " + winQuoteArg(mainObj) + L" " + winQuoteArg(gladObj) + L" " + winQuoteArg(joinPath(pRoot, L"libs\\glfw3.lib")) +
                                    L" -lopengl32 -lgdi32 -luser32 -lshell32 -o " + winQuoteArg(outExe);
                if (!runQuiet(cGlad, pRoot, ex) || !runQuiet(cMain, pRoot, ex) || !runQuiet(lCmd, pRoot, ex))
                { push("\n[project build failed]\n"); queueOpen(mainCpp, slnxPath); finish(ex ? ex : 1); return 0; }
                push("\n[project ready] " + utf8(lbl) + " (Lightweight, OpenGL " + utf8(gv.label) + ") \u2014 press Ctrl+R to run Debug\\" + utf8(safeName) + ".exe!\n");
                queueOpen(mainCpp, slnxPath);
                finish(0); return 0;
            }
            // Native Visual Studio MSBuild workflow
            push("[setup 4/4] CMake CLI generating Visual Studio build inside third_party\\glfw\\build...\n");
            std::wstring gCfg = winQuoteArg(cmakeExe) + L" -S " + winQuoteArg(stripTrailSlash(projGlfw)) + L" -B " + winQuoteArg(stripTrailSlash(gBuild)) +
                                L" -G " + winQuoteArg(mb.cmakeGen) + L" -A x64 -DGLFW_BUILD_DOCS=OFF -DGLFW_BUILD_TESTS=OFF -DGLFW_BUILD_EXAMPLES=OFF";
            if (!runQuiet(gCfg, pRoot, ex))
            { push("\n[setup failed during GLFW CMake configure]\n"); finish(ex ? ex : 1); return 0; }
            std::wstring glfwSln = findSlnInDir(gBuild);
            if (glfwSln.empty()) { push("No GLFW solution found in third_party\\glfw\\build.\n"); finish(1); return 0; }
            push("[msbuild] Building glfw3.lib (Debug|x64)...\n");
            if (!runQuiet(winQuoteArg(mb.exe) + L" " + winQuoteArg(glfwSln) + L" /p:Configuration=Debug /p:Platform=x64 /m /nologo /v:minimal", gBuild, ex))
            { push("\n[setup failed building glfw3.lib]\n"); finish(ex ? ex : 1); return 0; }
            std::wstring builtGlfw = findSubdirWithFile(gBuild, L"glfw3.lib", 5);
            if (!builtGlfw.empty())
            {
                std::wstring srcLib = joinPath(builtGlfw, L"glfw3.lib");
                if (!CopyFileW(srcLib.c_str(), joinPath(pRoot, L"libs\\glfw3.lib").c_str(), FALSE))
                { push("Failed to copy glfw3.lib -> libs\\glfw3.lib.\n"); finish(1); return 0; }
                push("[lib] Copied glfw3.lib -> libs\\glfw3.lib\n");
            }
            else { push("Warning: glfw3.lib not found under third_party\\glfw\\build.\n"); finish(1); return 0; }
            std::wstring slnxPath, sMsg;
            if (!generateNativeSolution(pRoot, slnxPath, sMsg))
            { push(utf8(sMsg) + "\n"); finish(1); return 0; }
            push("[solution] " + utf8(sMsg) + "\n");
            push("[msbuild] Building " + utf8(safeName) + " (Debug|x64)...\n");
            if (!runQuiet(winQuoteArg(mb.exe) + L" " + winQuoteArg(slnxPath) + L" /p:Configuration=Debug /p:Platform=x64 /m /nologo /v:minimal", pRoot, ex))
            { push("\n[project build failed]\n"); queueOpen(mainCpp, slnxPath); finish(ex ? ex : 1); return 0; }
            push("\n[project ready] " + utf8(lbl) + " (MSBuild, OpenGL " + utf8(gv.label) + ") \u2014 press Ctrl+R to run Debug\\" + utf8(safeName) + ".exe!\n");
            queueOpen(mainCpp, slnxPath);
            finish(0); return 0;
        }
        // OpenGL (CMake C++)
        std::wstring sm;
        syncAutoCMake(pRoot, true, sm, job->compiler, job->slnConfigSnapshot);
        push("[setup 4/4] " + utf8(sm) + "\n");
        if (!cmakeExe.empty())
        {
            std::wstring bDir = joinPath(pRoot, L"build");
            std::wstring ninja = findNinja(cmakeDir);
            std::wstring nDir = dirOfPath(ninja);
            if (!nDir.empty() && _wcsicmp(nDir.c_str(), compDir.c_str()) != 0 && _wcsicmp(nDir.c_str(), cmakeDir.c_str()) != 0)
                envPath = envPath.empty() ? nDir : (envPath + L";" + nDir);
            std::wstring cCmd = winQuoteArg(cmakeExe) + L" -S " + winQuoteArg(stripTrailSlash(pRoot)) + L" -B " + winQuoteArg(stripTrailSlash(bDir));
            if (!ninja.empty()) cCmd += L" -G Ninja";
            else if (fileExists(compDir + L"\\mingw32-make.exe")) cCmd += L" -G \"MinGW Makefiles\"";
            std::wstring cc = joinPath(compDir, L"gcc.exe");
            if (!compDir.empty() && fileExists(cc)) cCmd += L" -DCMAKE_C_COMPILER=" + winQuoteArg(cc);
            if (!job->compiler.empty() && fileExists(job->compiler)) cCmd += L" -DCMAKE_CXX_COMPILER=" + winQuoteArg(job->compiler);
            cCmd += L" -DCMAKE_EXPORT_COMPILE_COMMANDS=ON";
            DWORD ex = 1;
            if (!runQuiet(cCmd, pRoot, ex))
            { push("\n[cmake configure failed]\n"); queueOpen(mainCpp); finish(ex ? ex : 1); return 0; }
            if (!runQuiet(winQuoteArg(cmakeExe) + L" --build " + winQuoteArg(stripTrailSlash(bDir)) + L" --parallel", pRoot, ex))
            { push("\n[cmake build failed]\n"); queueOpen(mainCpp); finish(ex ? ex : 1); return 0; }
        }
        push("\n[project ready] " + utf8(lbl) + " (OpenGL " + utf8(gv.label) + ") \u2014 press Ctrl+R to run!\n");
        queueOpen(mainCpp);
        finish(0); return 0;
    }
    if (job->mode == 2)
    {
        // CMake -> Visual Studio solution (.slnx/.sln) inside build\ (exact LearnOpenGL workflow)
        std::wstring buildDir = joinPath(job->cmakeRoot, L"build");
        CreateDirectoryW(buildDir.c_str(), NULL);
        std::wstring cachePath = joinPath(buildDir, L"CMakeCache.txt");
        if (fileExists(cachePath) && !isStale())
        {
            std::ifstream cin(cachePath.c_str(), std::ios::binary);
            std::string ctxt((std::istreambuf_iterator<char>(cin)), std::istreambuf_iterator<char>());
            std::string wantGen = "CMAKE_GENERATOR:INTERNAL=" + utf8(job->vsGen);
            if (!cacheHomeMatches(cachePath, job->cmakeRoot) || ctxt.find(wantGen) == std::string::npos)
            {
                push("[solution: clearing incompatible build cache]\n");
                DeleteFileW(cachePath.c_str());
                deleteDirTreeFast(joinPath(buildDir, L"CMakeFiles"));
            }
        }
        std::wstring cmakeDir = dirOfPath(job->cmakeExe);
        if (!cmakeDir.empty() && _wcsicmp(cmakeDir.c_str(), compDir.c_str()) != 0)
            envPath = envPath.empty() ? cmakeDir : (envPath + L";" + cmakeDir);
        std::wstring cmd = winQuoteArg(job->cmakeExe) + L" -S " + winQuoteArg(stripTrailSlash(job->cmakeRoot)) + L" -B " + winQuoteArg(stripTrailSlash(buildDir)) + L" -G " + winQuoteArg(job->vsGen) + L" -A x64";
        push("[solution: cmake -G \"" + utf8(job->vsGen) + "\" -A x64]\n");
        DWORD exitCode = 1;
        if (!runStep(cmd, job->cmakeRoot, envPath, exitCode) || isStale())
        { if (isStale()) { cleanup(); delete job; return 0; } push("Failed to launch cmake.\n"); finish(1); return 0; }
        if (exitCode != 0)
        { push("\n[solution generation failed, exit " + std::to_string(exitCode) + "]\n"); finish(exitCode); return 0; }
        std::wstring foundSln = findSlnInDir(buildDir);
        if (!foundSln.empty())
        {
            push("[solution generated] " + utf8(foundSln) + "\n");
            if (gPipeCSInit)
            {
                EnterCriticalSection(&gPipeCS);
                if (gRunGen == job->gen && !gClosing) { gPendingActivateSln = foundSln; gPendingRefreshExp = true; }
                LeaveCriticalSection(&gPipeCS);
            }
        }
        else push("[solution] CMake succeeded, no .sln/.slnx found in build\\.\n");
        finish(0); return 0;
    }
    if (job->mode == 1)
    {
        // Build (and optionally run) Visual Studio .sln / .slnx into Debug or Release folder
        std::wstring slnDir = dirOfPath(job->slnPath);
        std::wstring cfg = job->slnConfig.empty() ? L"Debug" : job->slnConfig;
        std::wstring plat = job->slnPlatform.empty() ? L"x64" : job->slnPlatform;
        const MsBuildInfo &mb = probeMsBuild();
        auto scanArtifacts = [&](const std::wstring &base, std::vector<std::wstring> &outLibs, std::wstring &outExe) {
            std::wstring cfgLo = toLowerW(cfg);
            ULONGLONG bestExeTime = 0, matchExeTime = 0;
            std::wstring matchExe;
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
                        std::wstring lo = toLowerW(nm);
                        if (dep >= 4 || lo == L".git" || lo == L"cmakefiles" || lo == L"obj" || lo == L"_deps") continue;
                        q.push_back({full, dep + 1});
                    }
                    else
                    {
                        std::wstring loDir = toLowerW(d);
                        bool inCfg = (loDir.size() >= cfgLo.size() + 1 &&
                                      loDir.compare(loDir.size() - cfgLo.size(), cfgLo.size(), cfgLo) == 0 &&
                                      loDir[loDir.size() - cfgLo.size() - 1] == L'\\');
                        if (!inCfg) continue;
                        std::wstring e = fileExtLower(nm);
                        if (e == L"lib" || e == L"a") outLibs.push_back(full);
                        else if (e == L"exe")
                        {
                            size_t dt = nm.rfind(L'.');
                            std::wstring stem = toLowerW((dt == std::wstring::npos) ? nm : nm.substr(0, dt));
                            if (stem.find(L"compilerid") != std::wstring::npos || isUtilityProjName(stem)) continue;
                            ULONGLONG ft = ((ULONGLONG)fd.ftLastWriteTime.dwHighDateTime << 32) | fd.ftLastWriteTime.dwLowDateTime;
                            bool isSub = (loDir.find(L"\\examples") != std::wstring::npos || loDir.find(L"\\tests") != std::wstring::npos);
                            for (const auto &pr : job->slnProjects)
                            {
                                if (!isUtilityProjName(pr.name) && _wcsicmp(pr.name.c_str(), stem.c_str()) == 0 && ft >= matchExeTime)
                                { matchExeTime = ft; matchExe = full; }
                            }
                            if (!isSub && ft >= bestExeTime) { bestExeTime = ft; outExe = full; }
                        }
                    }
                } while (FindNextFileW(hf, &fd));
                FindClose(hf);
            }
            if (!matchExe.empty()) outExe = matchExe;
        };
        std::vector<std::wstring> builtLibs;
        std::wstring builtExe;
        bool forceLw = false;
        {
            std::wstring gCache;
            if (readFileUtf8Wide(joinPath(slnDir, L"third_party\\glfw\\build\\CMakeCache.txt"), gCache))
            {
                if (gCache.find(L"CMAKE_GENERATOR:INTERNAL=Ninja") != std::wstring::npos ||
                    gCache.find(L"CMAKE_GENERATOR:INTERNAL=MinGW") != std::wstring::npos)
                    forceLw = true;
            }
        }
        if (!mb.exe.empty() && !forceLw)
        {
            std::wstring cmd = winQuoteArg(mb.exe) + L" " + winQuoteArg(job->slnPath) + L" /p:Configuration=" + cfg + L" /p:Platform=" + plat + L" /m /nologo /v:minimal";
            push("[msbuild " + utf8(cfg) + "|" + utf8(plat) + "] " + utf8(job->slnPath) + "\n");
            DWORD exitCode = 1;
            if (!runStep(cmd, slnDir, envPath, exitCode) || isStale())
            { if (isStale()) { cleanup(); delete job; return 0; } push("Failed to launch MSBuild.exe.\n"); finish(1); return 0; }
            if (gPipeCSInit) { EnterCriticalSection(&gPipeCS); if (gRunGen == job->gen && !gClosing) gPendingRefreshExp = true; LeaveCriticalSection(&gPipeCS); }
            if (exitCode != 0)
            { push("\n[solution build failed, exit " + std::to_string(exitCode) + "]\n"); finish(exitCode); return 0; }
            scanArtifacts(slnDir, builtLibs, builtExe);
        }
        else
        {
            // Pure MinGW fallback when Visual Studio MSBuild is not installed
            std::wstring outCfgDir = joinPath(slnDir, cfg);
            CreateDirectoryW(outCfgDir.c_str(), NULL);
            std::wstring cmRoot = findCMakeRoot(job->slnPath);
            if (!cmRoot.empty() && !job->cmakeExe.empty())
            {
                std::wstring cmakeDir = dirOfPath(job->cmakeExe);
                if (!cmakeDir.empty() && _wcsicmp(cmakeDir.c_str(), compDir.c_str()) != 0)
                    envPath = envPath.empty() ? cmakeDir : (envPath + L";" + cmakeDir);
                std::wstring bDir = joinPath(cmRoot, L"build-mingw");
                std::wstring cachePath = joinPath(bDir, L"CMakeCache.txt");
                if (fileExists(cachePath) && !cacheHomeMatches(cachePath, cmRoot) && !isStale())
                {
                    DeleteFileW(cachePath.c_str());
                    deleteDirTreeFast(joinPath(bDir, L"CMakeFiles"));
                }
                std::wstring ninja = findNinja(cmakeDir);
                std::wstring nDir = dirOfPath(ninja);
                if (!nDir.empty() && _wcsicmp(nDir.c_str(), compDir.c_str()) != 0 && _wcsicmp(nDir.c_str(), cmakeDir.c_str()) != 0)
                    envPath = envPath.empty() ? nDir : (envPath + L";" + nDir);
                std::wstring cfgCmd = winQuoteArg(job->cmakeExe) + L" -S " + winQuoteArg(stripTrailSlash(cmRoot)) + L" -B " + winQuoteArg(stripTrailSlash(bDir)) + L" -DCMAKE_BUILD_TYPE=" + winQuoteArg(cfg);
                if (!fileExists(cachePath))
                {
                    if (!ninja.empty()) cfgCmd += L" -G Ninja";
                    else if (fileExists(compDir + L"\\mingw32-make.exe")) cfgCmd += L" -G \"MinGW Makefiles\"";
                    std::wstring cc = joinPath(compDir, L"gcc.exe");
                    if (!compDir.empty() && fileExists(cc)) cfgCmd += L" -DCMAKE_C_COMPILER=" + winQuoteArg(cc);
                    if (!job->compiler.empty() && fileExists(job->compiler)) cfgCmd += L" -DCMAKE_CXX_COMPILER=" + winQuoteArg(job->compiler);
                }
                push("[mingw fallback: cmake " + utf8(cfg) + "]\n");
                DWORD exitCode = 1;
                if (!runStep(cfgCmd, cmRoot, envPath, exitCode) || isStale() || exitCode != 0)
                { if (isStale()) { cleanup(); delete job; return 0; } push("\n[solution build failed, exit " + std::to_string(exitCode) + "]\n"); finish(exitCode); return 0; }
                std::wstring bldCmd = winQuoteArg(job->cmakeExe) + L" --build " + winQuoteArg(stripTrailSlash(bDir)) + L" --parallel";
                if (!runStep(bldCmd, cmRoot, envPath, exitCode) || isStale() || exitCode != 0)
                { if (isStale()) { cleanup(); delete job; return 0; } push("\n[solution build failed, exit " + std::to_string(exitCode) + "]\n"); finish(exitCode); return 0; }
                std::wstring preferStem = parseCmakeTarget(cmRoot);
                std::wstring fExe = findNewestExe(bDir, preferStem);
                if (!fExe.empty())
                {
                    size_t sl = fExe.find_last_of(L"\\/");
                    std::wstring dst = joinPath(outCfgDir, sl == std::wstring::npos ? fExe : fExe.substr(sl + 1));
                    CopyFileW(fExe.c_str(), dst.c_str(), FALSE);
                    builtExe = dst;
                }
                for (const auto &lb : discoverLibs(bDir, cfg))
                {
                    size_t sl = lb.find_last_of(L"\\/");
                    std::wstring dst = joinPath(outCfgDir, sl == std::wstring::npos ? lb : lb.substr(sl + 1));
                    CopyFileW(lb.c_str(), dst.c_str(), FALSE);
                    builtLibs.push_back(dst);
                }
            }
            else
            {
                if (job->compiler.empty() || !fileExists(job->compiler))
                { push("Neither MSBuild nor MinGW g++.exe was found.\n"); finish(1); return 0; }
                std::wstring arExe = joinPath(compDir, L"ar.exe");
                std::wstring ccExe = joinPath(compDir, L"gcc.exe");
                for (const auto &pr : job->slnProjects)
                {
                    if (isUtilityProjName(pr.name)) continue;
                    VcxInfo vi{};
                    if (!parseVcxproj(pr.path, vi, slnDir) || vi.sources.empty()) continue;
                    std::wstring tName = vi.targetName.empty() ? pr.name : vi.targetName;
                    if (!isValidWinName(tName)) { push("Skipping unsafe target name in .vcxproj.\n"); continue; }
                    bool isLib = (_wcsicmp(vi.configType.c_str(), L"StaticLibrary") == 0);
                    bool isDll = (_wcsicmp(vi.configType.c_str(), L"DynamicLibrary") == 0);
                    std::wstring incs, lDirs, lFlags, defs;
                    for (const auto &id : vi.incDirs) incs += L" -I" + winQuoteArg(stripTrailSlash(id));
                    lDirs += L" -L" + winQuoteArg(stripTrailSlash(outCfgDir));
                    for (const auto &ld : vi.libDirs) lDirs += L" -L" + winQuoteArg(stripTrailSlash(ld));
                    for (const auto &df : vi.defs) if (isSafeToken(df)) defs += L" -D" + winQuoteArg(df);
                    for (const auto &lb : vi.libs)
                    {
                        if (!isSafeToken(lb)) continue;
                        std::wstring direct;
                        for (const auto &ld : vi.libDirs)
                        {
                            std::wstring cand = joinPath(ld, lb);
                            if (fileExists(cand)) { direct = cand; break; }
                        }
                        if (!direct.empty())
                            lFlags += L" " + winQuoteArg(direct);
                        else
                        {
                            std::wstring lo = toLowerW(lb);
                            std::wstring base = (lo.size() > 4 && lo.compare(lo.size() - 4, 4, L".lib") == 0) ? lb.substr(0, lb.size() - 4) : lb;
                            if (isSafeToken(base)) lFlags += L" -l" + base;
                        }
                    }
                    std::wstring opt = (_wcsicmp(cfg.c_str(), L"Debug") == 0) ? L"-g -O0" : L"-O2";
                    std::wstring stdF = (vi.cxxStd == L"stdcpp23" || vi.cxxStd == L"stdcpplatest") ? L"-std=c++23" :
                                        ((vi.cxxStd == L"stdcpp20") ? L"-std=c++20" : L"");
                    push("[mingw fallback: " + utf8(tName) + " -> " + utf8(cfg) + "\\]\n");
                    std::wstring objDir = joinPath(slnDir, L"build\\obj\\" + cfg + L"\\" + tName);
                    ensureDirTreeW(objDir);
                    std::wstring objs;
                    for (size_t si = 0; si < vi.sources.size(); si++)
                    {
                        std::wstring src = vi.sources[si];
                        std::wstring obj = joinPath(objDir, L"o_" + std::to_wstring(si) + L".o");
                        bool isC = (fileExtLower(src) == L"c");
                        std::wstring cmd = winQuoteArg(isC && fileExists(ccExe) ? ccExe : job->compiler) + L" " +
                                           opt + (isC ? L"" : L" " + stdF) + defs + incs + L" -c " + winQuoteArg(src) + L" -o " + winQuoteArg(obj);
                        DWORD ex = 1;
                        if (!runStep(cmd, slnDir, envPath, ex) || isStale() || ex != 0)
                        { if (isStale()) { cleanup(); delete job; return 0; } finish(ex); return 0; }
                        objs += L" " + winQuoteArg(obj);
                    }
                    if (isLib && fileExists(arExe))
                    {
                        std::wstring outLib = joinPath(outCfgDir, L"lib" + tName + L".a");
                        DWORD ex = 1;
                        if (!runStep(winQuoteArg(arExe) + L" rcs " + winQuoteArg(outLib) + objs, slnDir, envPath, ex) || isStale() || ex != 0)
                        { if (isStale()) { cleanup(); delete job; return 0; } finish(ex); return 0; }
                        builtLibs.push_back(outLib);
                    }
                    else if (isDll)
                    {
                        std::wstring outDll = joinPath(outCfgDir, tName + L".dll");
                        std::wstring cmd = winQuoteArg(job->compiler) + L" -shared " + opt + objs + lDirs + lFlags + L" -o " + winQuoteArg(outDll);
                        DWORD ex = 1;
                        if (!runStep(cmd, slnDir, envPath, ex) || isStale() || ex != 0)
                        { if (isStale()) { cleanup(); delete job; return 0; } finish(ex); return 0; }
                        builtLibs.push_back(outDll);
                    }
                    else
                    {
                        std::wstring outExe = joinPath(outCfgDir, tName + L".exe");
                        std::wstring cmd = winQuoteArg(job->compiler) + L" " + opt + objs + lDirs + lFlags + L" -o " + winQuoteArg(outExe);
                        DWORD ex = 1;
                        if (!runStep(cmd, slnDir, envPath, ex) || isStale() || ex != 0)
                        {
                            if (isStale()) { cleanup(); delete job; return 0; }
                            push("\n[tip: MSVC .lib files require Visual Studio MSBuild; MinGW expects lib*.a archives]\n");
                            finish(ex); return 0;
                        }
                        builtExe = outExe;
                    }
                }
            }
            if (gPipeCSInit) { EnterCriticalSection(&gPipeCS); if (gRunGen == job->gen && !gClosing) gPendingRefreshExp = true; LeaveCriticalSection(&gPipeCS); }
        }
        for (const auto &lb : builtLibs)
        {
            WIN32_FILE_ATTRIBUTE_DATA fad{};
            long long sz = 0;
            if (GetFileAttributesExW(lb.c_str(), GetFileExInfoStandard, &fad))
                sz = ((long long)fad.nFileSizeHigh << 32) | fad.nFileSizeLow;
            push("[lib] " + utf8(relPathFrom(slnDir, lb)) + " (" + utf8(fmtBytes(sz)) + ")\n");
        }
        QueryPerformanceCounter(&t1);
        double ms = (double)(t1.QuadPart - t0.QuadPart) * 1000.0 / (double)f.QuadPart;
        if (!job->runAfter || builtExe.empty())
        {
            char doneMsg[160];
            snprintf(doneMsg, sizeof(doneMsg), "\n[solution built \xC2\xB7 %zu lib(s)%s \xC2\xB7 %.0f ms]\n",
                     builtLibs.size(), builtExe.empty() ? "" : " + exe", ms);
            push(doneMsg);
            finish(0); return 0;
        }
        runExe = builtExe;
        job->cwd = dirOfPath(builtExe);
        std::wstring extraLib = joinPath(slnDir, L"libs");
        if (dirExistsW(extraLib)) envPath = envPath.empty() ? extraLib : (extraLib + L";" + envPath);
    }
    else if (job->isCmake)
    {
        if (job->cmakeExe.empty() || !fileExists(job->cmakeExe))
        {
            push("cmake.exe not found. Run install.bat to install/repair CMake.\n");
            finish(1); return 0;
        }
        if (job->autoSyncCmake && !isStale())
        {
            std::wstring syncMsg;
            if (syncAutoCMake(job->cmakeRoot, false, syncMsg, job->compiler, job->slnConfigSnapshot) && !syncMsg.empty())
                push("[auto-cmake] " + utf8(syncMsg) + "\n");
        }
        std::wstring cmakeDir = dirOfPath(job->cmakeExe);
        if (!cmakeDir.empty() && _wcsicmp(cmakeDir.c_str(), compDir.c_str()) != 0)
            envPath = envPath.empty() ? cmakeDir : (envPath + L";" + cmakeDir);
        std::wstring buildDir = joinPath(job->cmakeRoot, L"build");
        std::wstring ninja = findNinja(cmakeDir);
        std::wstring cachePath = joinPath(buildDir, L"CMakeCache.txt");
        bool hasCache = fileExists(cachePath);
        if (hasCache && !cacheHomeMatches(cachePath, job->cmakeRoot))
        {
            push("[cmake: stale build cache detected \xE2\x80\x94 reconfiguring]\n");
            DeleteFileW(cachePath.c_str());
            deleteDirTreeFast(joinPath(buildDir, L"CMakeFiles"));
            if (fileExists(cachePath))
                push("[cmake: warning \xE2\x80\x94 could not remove stale CMakeCache.txt (file locked?)]\n");
            hasCache = false;
        }
        std::wstring cfg = winQuoteArg(job->cmakeExe) + L" -S " + winQuoteArg(stripTrailSlash(job->cmakeRoot)) + L" -B " + winQuoteArg(stripTrailSlash(buildDir));
        // Preserve existing generator when CMakeCache.txt already exists to prevent mismatch errors.
        if (!hasCache)
        {
            if (!ninja.empty()) cfg += L" -G Ninja";
            else if (fileExists(compDir + L"\\mingw32-make.exe")) cfg += L" -G \"MinGW Makefiles\"";
            std::wstring cc = joinPath(compDir, L"gcc.exe");
            if (!compDir.empty() && fileExists(cc))
                cfg += L" -DCMAKE_C_COMPILER=" + winQuoteArg(cc);
            if (!job->compiler.empty() && fileExists(job->compiler))
                cfg += L" -DCMAKE_CXX_COMPILER=" + winQuoteArg(job->compiler);
            cfg += L" -DCMAKE_EXPORT_COMPILE_COMMANDS=ON";
        }
        push("[cmake configure]\n");
        DWORD exitCode = 1;
        if (!runStep(cfg, job->cmakeRoot, envPath, exitCode))
        { if (isStale()) { cleanup(); delete job; return 0; } push("Failed to launch cmake: " + utf8(job->cmakeExe) + "\n"); finish(1); return 0; }
        if (isStale()) { cleanup(); delete job; return 0; }
        if (exitCode != 0)
        {
            push("\n[CatPP tip: missing GLFW/GLAD/GLM? Put libs in third_party\\ or click File -> Setup OpenGL... / Sync CMakeLists.txt]\n");
            push("\n[compile failed, exit " + std::to_string(exitCode) + "]\n");
            finish(exitCode); return 0;
        }
        push("[cmake build]\n");
        std::wstring bld = winQuoteArg(job->cmakeExe) + L" --build " + winQuoteArg(stripTrailSlash(buildDir)) + L" --parallel";
        if (!runStep(bld, job->cmakeRoot, envPath, exitCode))
        { if (isStale()) { cleanup(); delete job; return 0; } push("Failed to run cmake --build.\n"); finish(1); return 0; }
        if (isStale()) { cleanup(); delete job; return 0; }
        if (exitCode != 0)
        {
            push("\n[CatPP tip: missing GLFW/GLAD/GLM? Put libs in third_party\\ or click File -> Setup OpenGL... / Sync CMakeLists.txt]\n");
            push("\n[compile failed, exit " + std::to_string(exitCode) + "]\n");
            finish(exitCode); return 0;
        }
        std::wstring stem = parseCmakeTarget(job->cmakeRoot);
        if (stem.empty() && !job->srcPath.empty())
        {
            size_t sl = job->srcPath.find_last_of(L"\\/");
            std::wstring leaf = (sl == std::wstring::npos) ? job->srcPath : job->srcPath.substr(sl + 1);
            size_t dt = leaf.rfind(L'.');
            stem = (dt == std::wstring::npos) ? leaf : leaf.substr(0, dt);
        }
        runExe = findNewestExe(buildDir, stem);
        if (runExe.empty()) { push("CMake build succeeded, but no executable was found in build\\.\n"); finish(1); return 0; }
    }
    else
    {
        if (job->compiler.empty() || !fileExists(job->compiler))
        {
            push("MinGW g++.exe not found. Install MSYS2 MinGW64 or set Compiler in Settings.\n");
            finish(1); return 0;
        }
        std::wstring flags = job->compFlags.empty() ? L"-O2" : job->compFlags;
        if (flags.find(L"-std=") == std::wstring::npos && job->cxxStdSnapshot >= 17 && fileExtLower(job->srcPath) != L"c")
            flags += L" -std=c++" + std::to_wstring(job->cxxStdSnapshot);
        std::wstring glSummary;
        std::wstring glArgs = buildAutoGlArgs(job->srcPath, job->cwd, compDir, glSummary, job->expRootSnapshot, job->slnConfigSnapshot);
        if (!glSummary.empty()) push("[opengl auto-link: " + utf8(glSummary) + "]\n");
        std::wstring cCmd = winQuoteArg(job->compiler) + L" " + flags + L" " + winQuoteArg(job->srcPath) + glArgs + L" -o " + winQuoteArg(job->exePath);
        DWORD cExit = 1;
        if (!runStep(cCmd, job->cwd, envPath, cExit))
        {
            if (isStale()) { cleanup(); delete job; return 0; }
            push("Failed to launch compiler: " + utf8(job->compiler) + "\n");
            finish(1); return 0;
        }
        if (isStale()) { cleanup(); delete job; return 0; }
        if (cExit != 0 || !fileExists(job->exePath))
        {
            if (!glSummary.empty())
                push("\n[CatPP tip: for multi-file OpenGL projects with GLFW/GLAD, click File -> Setup OpenGL...]\n");
            push("\n[compile failed, exit " + std::to_string(cExit) + "]\n");
            finish(cExit); return 0;
        }
    }
    std::wstring exeDirPath = dirOfPath(runExe);
    std::wstring runPath = envPath;
    if (!exeDirPath.empty() && _wcsicmp(exeDirPath.c_str(), compDir.c_str()) != 0)
        runPath = runPath.empty() ? exeDirPath : (exeDirPath + L";" + runPath);
    if (!job->cwd.empty() && _wcsicmp(job->cwd.c_str(), exeDirPath.c_str()) != 0 && _wcsicmp(job->cwd.c_str(), compDir.c_str()) != 0)
        runPath = runPath.empty() ? job->cwd : (runPath + L";" + job->cwd);
    HANDLE rJob = createKillOnCloseJob();
    HANDLE rProc = NULL, rIn = NULL, rOut = NULL;
    std::wstring rCmd = winQuoteArg(runExe);
    if (!spawnPiped(rCmd, job->cwd, rProc, rIn, rOut, runPath, rJob, true))
    {
        if (rJob) CloseHandle(rJob);
        push("Failed to launch compiled binary.\n");
        finish(1); return 0;
    }
    bool cancelled = false;
    if (gPipeCSInit)
    {
        EnterCriticalSection(&gPipeCS);
        if (gRunGen != job->gen || gClosing) cancelled = true;
        else { gRunProc = rProc; gRunStdinW = rIn; gRunJob = rJob; }
        LeaveCriticalSection(&gPipeCS);
    }
    if (cancelled)
    {
        CloseHandle(rIn); CloseHandle(rOut);
        if (rJob) { TerminateJobObject(rJob, 1); CloseHandle(rJob); }
        TerminateProcess(rProc, 1);
        WaitForSingleObject(rProc, 2000); // let the image unmap so the temp exe can be deleted
        CloseHandle(rProc);
        cleanup();
        delete job; return 0;
    }
    char buf[4096]; DWORD got = 0;
    std::string rCarry;
    while (ReadFile(rOut, buf, sizeof(buf), &got, NULL) && got > 0)
    {
        if (isStale()) break;
        std::string ready = decodeUtf8Carry(rCarry, buf, got);
        if (!ready.empty()) push(ready);
    }
    if (!isStale() && !rCarry.empty()) push(rCarry);
    CloseHandle(rOut);
    WaitForSingleObject(rProc, INFINITE);
    DWORD rExit = 0; GetExitCodeProcess(rProc, &rExit);
    QueryPerformanceCounter(&t1);
    double ms = (double)(t1.QuadPart - t0.QuadPart) * 1000.0 / (double)f.QuadPart;
    HANDLE closeIn = NULL;
    if (gPipeCSInit)
    {
        EnterCriticalSection(&gPipeCS);
        if (gRunProc == rProc) gRunProc = NULL;
        if (gRunStdinW == rIn) { closeIn = gRunStdinW; gRunStdinW = NULL; }
        if (gRunJob == rJob) gRunJob = NULL;
        else rJob = NULL;
        LeaveCriticalSection(&gPipeCS);
    }
    else closeIn = rIn;
    CloseHandle(rProc);
    if (rJob) CloseHandle(rJob);
    if (closeIn) CloseHandle(closeIn);
    if (!isStale())
    {
        char tail[96]; snprintf(tail, sizeof(tail), "\n[exit %lu \xC2\xB7 %.0f ms]\n", (unsigned long)rExit, ms);
        push(tail);
    }
    finish(rExit);
    return 0;
}
