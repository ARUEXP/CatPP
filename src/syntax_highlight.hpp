// ---------------------------------------------------------------------------
// Minimal fast C++ syntax tokenizer (single-pass per visible line)
// ---------------------------------------------------------------------------
static constexpr std::wstring_view CPP_KW[] = {
    L"alignas", L"alignof", L"and", L"asm", L"break", L"case", L"catch", L"class",
    L"co_await", L"co_return", L"co_yield", L"concept", L"const", L"consteval", L"constexpr", L"constinit",
    L"continue", L"decltype", L"default", L"delete", L"do", L"else", L"enum", L"explicit",
    L"export", L"extern", L"false", L"for", L"friend", L"goto", L"if", L"inline",
    L"mutable", L"namespace", L"new", L"noexcept", L"nullptr", L"operator", L"private", L"protected",
    L"public", L"register", L"requires", L"return", L"sizeof", L"static", L"static_assert", L"struct",
    L"switch", L"template", L"this", L"throw", L"true", L"try", L"typedef", L"typeid",
    L"typename", L"union", L"using", L"virtual", L"volatile", L"while"
};
static constexpr std::wstring_view CPP_TYPES[] = {
    L"array", L"auto", L"bool", L"cerr", L"char", L"char16_t", L"char32_t", L"char8_t",
    L"cin", L"cout", L"double", L"endl", L"float", L"int", L"int16_t", L"int32_t",
    L"int64_t", L"int8_t", L"long", L"map", L"pair", L"set", L"short", L"signed",
    L"size_t", L"std", L"string", L"uint16_t", L"uint32_t", L"uint64_t", L"uint8_t", L"unordered_map",
    L"unordered_set", L"unsigned", L"vector", L"void", L"wchar_t"
};
static constexpr std::wstring_view PY_KW[] = {
    L"False", L"None", L"True", L"and", L"as", L"assert", L"async", L"await",
    L"break", L"class", L"continue", L"def", L"del", L"elif", L"else", L"except",
    L"finally", L"for", L"from", L"global", L"if", L"import", L"in", L"is",
    L"lambda", L"nonlocal", L"not", L"or", L"pass", L"raise", L"return", L"try",
    L"while", L"with", L"yield"
};
static constexpr std::wstring_view PY_BUILTINS[] = {
    L"abs", L"bool", L"dict", L"enumerate", L"filter", L"float", L"int", L"isinstance",
    L"len", L"list", L"map", L"max", L"min", L"open", L"print", L"range",
    L"self", L"set", L"str", L"sum", L"super", L"tuple", L"type", L"zip"
};
static constexpr std::wstring_view BAT_KW[] = {
    L"call", L"cd", L"cls", L"copy", L"defined", L"del", L"do", L"echo",
    L"else", L"enableextensions", L"endlocal", L"equ", L"errorlevel", L"exist", L"exit", L"for",
    L"goto", L"gtr", L"if", L"in", L"lss", L"md", L"mkdir", L"move",
    L"neq", L"not", L"nul", L"off", L"on", L"pause", L"rd", L"rmdir",
    L"set", L"setlocal"
};
static constexpr std::wstring_view PS1_KW[] = {
    L"and", L"begin", L"break", L"catch", L"class", L"continue", L"do", L"else",
    L"elseif", L"end", L"eq", L"exit", L"finally", L"for", L"foreach", L"function",
    L"ge", L"gt", L"if", L"in", L"le", L"like", L"lt", L"ne",
    L"not", L"or", L"param", L"process", L"return", L"switch", L"throw", L"try",
    L"using", L"while"
};
static constexpr std::wstring_view CMAKE_KW[] = {
    L"add_compile_definitions", L"add_compile_options", L"add_custom_command", L"add_custom_target", L"add_definitions", L"add_dependencies",
    L"add_executable", L"add_library", L"add_link_options", L"add_subdirectory", L"add_test", L"block",
    L"break", L"cmake_minimum_required", L"cmake_parse_arguments", L"cmake_path", L"cmake_policy", L"configure_file",
    L"continue", L"define_property", L"else", L"elseif", L"enable_language", L"enable_testing",
    L"endblock", L"endforeach", L"endfunction", L"endif", L"endmacro", L"endwhile",
    L"execute_process", L"fetchcontent_declare", L"fetchcontent_makeavailable", L"file", L"find_file", L"find_library",
    L"find_package", L"find_path", L"find_program", L"foreach", L"function", L"get_filename_component",
    L"get_property", L"get_target_property", L"if", L"include", L"include_directories", L"include_guard",
    L"install", L"link_directories", L"link_libraries", L"list", L"macro", L"mark_as_advanced",
    L"math", L"message", L"option", L"project", L"return", L"separate_arguments",
    L"set", L"set_property", L"set_source_files_properties", L"set_target_properties", L"set_tests_properties", L"string",
    L"target_compile_definitions", L"target_compile_features", L"target_compile_options", L"target_include_directories", L"target_link_directories", L"target_link_libraries",
    L"target_link_options", L"target_precompile_headers", L"target_sources", L"unset", L"while"
};
static constexpr std::wstring_view CMAKE_CONST[] = {
    L"AND", L"APPEND", L"BOOL", L"BUILD_SHARED_LIBS", L"CACHE", L"COMMAND", L"COMPONENTS", L"CONFIG",
    L"DEFINED", L"EQUAL", L"EXISTS", L"FALSE", L"FATAL_ERROR", L"FILEPATH", L"FORCE", L"GET",
    L"GLOB", L"GLOB_RECURSE", L"GREATER", L"GREATER_EQUAL", L"INTERFACE", L"INTERNAL", L"IS_DIRECTORY", L"LESS",
    L"LESS_EQUAL", L"MATCHES", L"NOT", L"OFF", L"ON", L"OR", L"PARENT_SCOPE", L"PATH",
    L"PRIVATE", L"PUBLIC", L"QUIET", L"REGEX", L"REQUIRED", L"SEND_ERROR", L"SHARED", L"STATIC",
    L"STATUS", L"STREQUAL", L"STRGREATER", L"STRING", L"STRLESS", L"TARGET", L"TARGETS", L"TRUE",
    L"VERSION", L"WARNING"
};
static constexpr std::wstring_view JS_KW[] = {
    L"async", L"await", L"break", L"case", L"catch", L"class", L"const", L"continue",
    L"debugger", L"default", L"delete", L"do", L"else", L"export", L"extends", L"false",
    L"finally", L"for", L"function", L"if", L"import", L"in", L"instanceof", L"let",
    L"new", L"null", L"of", L"return", L"static", L"super", L"switch", L"this",
    L"throw", L"true", L"try", L"typeof", L"undefined", L"var", L"void", L"while",
    L"yield"
};
static constexpr std::wstring_view JS_TYPES[] = {
    L"Array", L"BigInt", L"Boolean", L"Date", L"Error", L"JSON", L"Map", L"Math",
    L"Number", L"Object", L"Promise", L"RegExp", L"Set", L"String", L"Symbol",
    L"console", L"document", L"globalThis", L"window"
};
static constexpr std::wstring_view OBJC_KW[] = {
    L"BOOL", L"NO", L"Nil", L"YES", L"assign", L"atomic", L"copy", L"id",
    L"instancetype", L"nil", L"nonatomic", L"nonnull", L"nullable", L"readonly",
    L"readwrite", L"retain", L"self", L"strong", L"super", L"weak"
};
static constexpr std::wstring_view GLSL_KW[] = {
    L"attribute", L"binding", L"buffer", L"centroid", L"coherent", L"compatibility", L"core",
    L"discard", L"es", L"flat", L"highp", L"in", L"inout", L"layout", L"location",
    L"lowp", L"mediump", L"noperspective", L"out", L"patch", L"precision", L"readonly",
    L"restrict", L"sample", L"smooth", L"std140", L"std430", L"subroutine", L"uniform",
    L"varying", L"writeonly"
};
static constexpr std::wstring_view GLSL_TYPES[] = {
    L"bvec2", L"bvec3", L"bvec4", L"dmat2", L"dmat3", L"dmat4",
    L"dvec2", L"dvec3", L"dvec4", L"image2D", L"isampler2D",
    L"ivec2", L"ivec3", L"ivec4", L"mat2", L"mat3", L"mat4",
    L"sampler2D", L"sampler2DArray", L"sampler2DMS", L"sampler3D", L"samplerCube",
    L"uint", L"usampler2D", L"uvec2", L"uvec3", L"uvec4", L"vec2", L"vec3", L"vec4"
};
static constexpr std::wstring_view HLSL_KW[] = {
    L"cbuffer", L"clip", L"column_major", L"discard", L"groupshared", L"in", L"inout",
    L"linear", L"nointerpolation", L"noperspective", L"out", L"packoffset", L"register",
    L"row_major", L"tbuffer", L"unorm"
};
static constexpr std::wstring_view HLSL_TYPES[] = {
    L"RWStructuredBuffer", L"RWTexture2D", L"SamplerComparisonState", L"SamplerState",
    L"StructuredBuffer", L"Texture2D", L"Texture2DArray", L"Texture3D", L"TextureCube",
    L"bool2", L"bool3", L"bool4", L"float2", L"float2x2", L"float3", L"float3x3",
    L"float4", L"float4x4", L"half", L"half2", L"half3", L"half4",
    L"int2", L"int3", L"int4", L"uint", L"uint2", L"uint3", L"uint4"
};
static constexpr std::wstring_view RC_KW[] = {
    L"ACCELERATORS", L"AUTOCHECKBOX", L"BEGIN", L"BITMAP", L"BLOCK", L"CAPTION",
    L"CHECKBOX", L"CLASS", L"COMBOBOX", L"CONTROL", L"CTEXT", L"CURSOR",
    L"DEFPUSHBUTTON", L"DIALOG", L"DIALOGEX", L"DISCARDABLE", L"EDITTEXT", L"END",
    L"EXSTYLE", L"FILEFLAGS", L"FILEFLAGSMASK", L"FILEOS", L"FILESUBTYPE", L"FILETYPE",
    L"FILEVERSION", L"FONT", L"GROUPBOX", L"ICON", L"LANGUAGE", L"LISTBOX", L"LTEXT",
    L"MENU", L"MENUITEM", L"POPUP", L"PRODUCTVERSION", L"PUSHBUTTON", L"RADIOBUTTON",
    L"RCDATA", L"RTEXT", L"SEPARATOR", L"STRINGTABLE", L"STYLE", L"VALUE", L"VERSIONINFO"
};
static void drawScriptLine(HDC dc, std::wstring_view ln, int x0, int y, const ThemeColors &t, int clipLeft, int clipRight, Lang lang, int startBraceDepth = -1)
{
    int x = x0;
    size_t i = 0, n = ln.size();
    auto emit = [&](size_t a, size_t b, COLORREF col) {
        if (b <= a || x > clipRight) return;
        int approxW = (int)(b - a) * gCharW;
        if (x + approxW < clipLeft) { x += approxW; return; }
        SIZE sz{};
        GetTextExtentPoint32W(dc, ln.data() + a, (int)(b - a), &sz);
        if (x + sz.cx >= clipLeft)
        {
            SetTextColor(dc, col);
            TextOutW(dc, x, y, ln.data() + a, (int)(b - a));
        }
        x += sz.cx;
    };
    int bd = startBraceDepth;
    auto emitBrace = [&](size_t k) {
        if (ln[k] == L'}') { if (bd > 0) bd--; }
        emit(k, k + 1, braceRainbowColor(bd, t));
        if (ln[k] == L'{') bd++;
    };
    size_t fn = ln.find_first_not_of(L" \t");
    if (lang == LANG_FLC)
    {
        if (fn != std::wstring::npos && (ln[fn] == L'#' || (fn + 1 < n && ln[fn] == L'/' && ln[fn + 1] == L'/')))
        { emit(0, n, t.comment); return; }
    while (i < n && x <= clipRight)
        {
            if (i + 1 < n && ln[i] == L'-' && ln[i + 1] == L'>') { emit(i, i + 2, t.keyword); i += 2; continue; }
            if (i + 2 < n && ln[i] == L'.' && ln[i + 1] == L'.' && ln[i + 2] == L'>') { emit(i, i + 3, t.preproc); i += 3; continue; }
            if (ln[i] == L'<') { size_t e = ln.find(L'>', i + 1); size_t k = (e == std::wstring::npos) ? n : e + 1; emit(i, k, t.type); i = k; continue; }
            if (ln[i] == L'(') { size_t e = ln.find(L')', i + 1); size_t k = (e == std::wstring::npos) ? n : e + 1; emit(i, k, t.func); i = k; continue; }
            if (ln[i] == L'[') { size_t e = ln.find(L']', i + 1); size_t k = (e == std::wstring::npos) ? n : e + 1; emit(i, k, t.string); i = k; continue; }
            if (ln[i] == L':') { emit(i, n, t.muted); return; }
            emit(i, i + 1, t.text); i++;
        }
        return;
    }
    if (lang == LANG_MD)
    {
        if (fn != std::wstring::npos && ln[fn] == L'#') { emit(0, n, t.keyword); return; }
        if (fn != std::wstring::npos && ln[fn] == L'>') { emit(0, n, t.comment); return; }
        if (fn != std::wstring::npos && (ln.compare(fn, 3, L"---") == 0 || ln.compare(fn, 3, L"***") == 0 || ln.compare(fn, 3, L"___") == 0 || ln.compare(fn, 3, L"```") == 0))
        { emit(0, n, t.muted); return; }
        if (fn != std::wstring::npos && ((ln[fn] == L'-' || ln[fn] == L'*' || ln[fn] == L'+') && fn + 1 < n && ln[fn + 1] == L' '))
        {
            emit(0, fn + 1, t.preproc); i = fn + 1;
            if (i + 4 <= n && (ln.compare(i, 4, L" [ ]") == 0 || ln.compare(i, 4, L" [x]") == 0 || ln.compare(i, 4, L" [X]") == 0))
            { emit(i, i + 4, t.type); i += 4; }
        }
        else if (fn != std::wstring::npos && iswdigit(ln[fn]))
        {
            size_t k = fn; while (k < n && iswdigit(ln[k])) k++;
            if (k + 1 < n && ln[k] == L'.' && ln[k + 1] == L' ') { emit(0, k + 1, t.preproc); i = k + 1; }
        }
    while (i < n && x <= clipRight)
        {
            wchar_t c = ln[i];
            if (c == L'`') { size_t e = ln.find(L'`', i + 1); size_t k = (e == std::wstring::npos) ? n : e + 1; emit(i, k, t.string); i = k; continue; }
            if (c == L'*' && i + 1 < n && ln[i + 1] == L'*') { size_t e = ln.find(L"**", i + 2); size_t k = (e == std::wstring::npos) ? n : e + 2; emit(i, k, t.type); i = k; continue; }
            if (c == L'~' && i + 1 < n && ln[i + 1] == L'~') { size_t e = ln.find(L"~~", i + 2); size_t k = (e == std::wstring::npos) ? n : e + 2; emit(i, k, t.muted); i = k; continue; }
            if (c == L'*' && i + 1 < n && !iswspace(ln[i + 1])) { size_t e = ln.find(L'*', i + 1); if (e != std::wstring::npos) { emit(i, e + 1, t.type); i = e + 1; continue; } }
            if (c == L'<' ) { size_t e = ln.find(L'>', i + 1); if (e != std::wstring::npos) { emit(i, e + 1, t.preproc); i = e + 1; continue; } }
            if (c == L'[' || (c == L'!' && i + 1 < n && ln[i + 1] == L'['))
            {
                size_t e = ln.find(L']', i + 1);
                if (e != std::wstring::npos) { emit(i, e + 1, t.func); i = e + 1; continue; }
            }
            if (c == L'(' && i > 0 && ln[i - 1] == L']') { size_t e = ln.find(L')', i + 1); if (e != std::wstring::npos) { emit(i, e + 1, t.string); i = e + 1; continue; } }
            if (c == L'|') { emit(i, i + 1, t.op); i++; continue; }
            size_t k = i + 1;
            while (k < n && !wcschr(L"`*~<[|!", ln[k]) && !(ln[k] == L'(' && k > 0 && ln[k - 1] == L']')) k++;
            emit(i, k, t.text); i = k;
        }
        return;
    }
    if (lang == LANG_HTML) // HTML, XML, SVG, plist, .plist.in
    {
    while (i < n && x <= clipRight)
        {
            wchar_t c = ln[i];
            if (bd >= 0 && (c == L'{' || c == L'}')) { emitBrace(i); i++; continue; }
            if (c == L'<' && i + 3 < n && ln.compare(i, 4, L"<!--") == 0)
            {
                size_t e = ln.find(L"-->", i + 4);
                size_t k = (e == std::wstring::npos) ? n : e + 3;
                emit(i, k, t.comment); i = k; continue;
            }
            if (c == L'<')
            {
                size_t k = i + 1;
                if (k < n && (ln[k] == L'/' || ln[k] == L'?' || ln[k] == L'!')) k++;
                size_t nmStart = k;
                while (k < n && (iswalnum(ln[k]) || ln[k] == L'_' || ln[k] == L'-' || ln[k] == L':' || ln[k] == L'.')) k++;
                emit(i, i + 1, t.op);
                if (nmStart > i + 1) emit(i + 1, nmStart, t.preproc);
                if (k > nmStart) emit(nmStart, k, (i + 1 < n && (ln[i + 1] == L'?' || ln[i + 1] == L'!')) ? t.preproc : t.keyword);
                i = k;
            while (i < n && x <= clipRight)
                {
                    wchar_t ac = ln[i];
                    if (ac == L'>') { emit(i, i + 1, t.op); i++; break; }
                    if ((ac == L'/' || ac == L'?') && i + 1 < n && ln[i + 1] == L'>') { emit(i, i + 2, t.op); i += 2; break; }
                    if (ac == L'"' || ac == L'\'')
                    {
                        size_t s = i + 1;
                        while (s < n && ln[s] != ac) s++;
                        if (s < n) s++;
                        emit(i, s, t.string); i = s; continue;
                    }
                    if (bd >= 0 && (ac == L'{' || ac == L'}')) { emitBrace(i); i++; continue; }
                    if (ac == L'@')
                    {
                        size_t e = ln.find(L'@', i + 1);
                        if (e != std::wstring::npos && e > i + 1 && e - i < 64)
                        {
                            bool okVar = true;
                            for (size_t q = i + 1; q < e; q++) if (!iswalnum(ln[q]) && ln[q] != L'_') { okVar = false; break; }
                            if (okVar) { emit(i, e + 1, t.preproc); i = e + 1; continue; }
                        }
                    }
                    if (iswalpha(ac) || ac == L'_' || ac == L':')
                    {
                        size_t e = i + 1;
                        while (e < n && (iswalnum(ln[e]) || ln[e] == L'_' || ln[e] == L'-' || ln[e] == L':' || ln[e] == L'.')) e++;
                        emit(i, e, t.type); i = e; continue;
                    }
                    if (ac == L'=') { emit(i, i + 1, t.op); i++; continue; }
                    emit(i, i + 1, t.text); i++;
                }
                continue;
            }
            if (c == L'@')
            {
                size_t e = ln.find(L'@', i + 1);
                if (e != std::wstring::npos && e > i + 1 && e - i < 48)
                {
                    bool okVar = true;
                    for (size_t q = i + 1; q < e; q++) if (!iswalnum(ln[q]) && ln[q] != L'_') { okVar = false; break; }
                    if (okVar) { emit(i, e + 1, t.preproc); i = e + 1; continue; }
                }
            }
            if (c == L'&')
            {
                size_t e = ln.find(L';', i + 1);
                if (e != std::wstring::npos && e - i <= 10) { emit(i, e + 1, t.number); i = e + 1; continue; }
            }
            size_t k = i + 1;
            while (k < n && ln[k] != L'<' && ln[k] != L'@' && ln[k] != L'&' && (bd < 0 || (ln[k] != L'{' && ln[k] != L'}'))) k++;
            emit(i, k, t.text); i = k;
        }
        return;
    }
    if (lang == LANG_JSON)
    {
    while (i < n && x <= clipRight)
        {
            wchar_t c = ln[i];
            if (c == L'/' && i + 1 < n && ln[i + 1] == L'/') { emit(i, n, t.comment); return; }
            if (c == L'{' || c == L'}')
            {
                if (bd >= 0) emitBrace(i);
                else emit(i, i + 1, t.op);
                i++;
                continue;
            }
            if (c == L'"')
            {
                size_t k = i + 1;
                while (k < n && ln[k] != L'"') { if (ln[k] == L'\\' && k + 1 < n) k++; k++; }
                if (k < n) k++;
                size_t after = k;
                while (after < n && iswspace(ln[after])) after++;
                emit(i, k, (after < n && ln[after] == L':') ? t.type : t.string);
                i = k; continue;
            }
            if (iswdigit(c) || (c == L'-' && i + 1 < n && iswdigit(ln[i + 1])))
            {
                size_t k = i + 1;
                while (k < n && (iswalnum(ln[k]) || ln[k] == L'.' || ln[k] == L'+' || ln[k] == L'-')) k++;
                emit(i, k, t.number); i = k; continue;
            }
            if (iswalpha(c))
            {
                size_t k = i + 1;
                while (k < n && iswalpha(ln[k])) k++;
                std::wstring_view w(ln.data() + i, k - i);
                emit(i, k, (w == L"true" || w == L"false" || w == L"null") ? t.keyword : t.text);
                i = k; continue;
            }
            emit(i, i + 1, wcschr(L"{}[]:,", c) ? t.op : t.text);
            i++;
        }
        return;
    }
    if (lang == LANG_BAT && fn != std::wstring::npos)
    {
        if (ln.compare(fn, 2, L"::") == 0) { emit(0, n, t.comment); return; }
        if (toLowerW(std::wstring_view(ln.data() + fn, std::min<size_t>(3, n - fn))) == L"rem" && (fn + 3 == n || iswspace(ln[fn + 3]))) { emit(0, n, t.comment); return; }
        if (ln[fn] == L':') { emit(0, n, t.func); return; }
    }
    while (i < n && x <= clipRight)
    {
        wchar_t c = ln[i];
        if ((lang == LANG_PY || lang == LANG_PS1 || lang == LANG_CMAKE || lang == LANG_IN) && c == L'#')
        {
            if (lang == LANG_IN && i == fn)
            {
                size_t k = i + 1; while (k < n && (iswalnum(ln[k]) || ln[k] == L'_')) k++;
                static constexpr std::wstring_view kInPP[] = {
                    L"#cmakedefine", L"#cmakedefine01", L"#define", L"#elif", L"#else",
                    L"#endif", L"#error", L"#if", L"#ifdef", L"#ifndef", L"#include", L"#pragma", L"#undef"
                };
                if (inSortedList(std::wstring_view(ln.data() + i, k - i), kInPP))
                { emit(i, k, t.preproc); i = k; continue; }
            }
            emit(i, n, t.comment); return;
        }
        if ((lang == LANG_CMAKE || lang == LANG_IN) && c == L'@')
        {
            size_t e = ln.find(L'@', i + 1);
            if (e != std::wstring::npos && e > i + 1 && e - i < 64)
            {
                bool okVar = true;
                for (size_t q = i + 1; q < e; q++) if (!iswalnum(ln[q]) && ln[q] != L'_') { okVar = false; break; }
                if (okVar) { emit(i, e + 1, t.preproc); i = e + 1; continue; }
            }
        }
        if ((lang == LANG_CMAKE || lang == LANG_IN) && c == L'$')
        {
            size_t br = ln.find(L'{', i + 1);
            if (br != std::wstring::npos && (br == i + 1 || ln.compare(i + 1, br - i - 1, L"ENV") == 0 || ln.compare(i + 1, br - i - 1, L"CACHE") == 0))
            {
                size_t cl = ln.find(L'}', br + 1);
                size_t k = (cl == std::wstring::npos) ? n : cl + 1;
                emit(i, k, t.type); i = k; continue;
            }
        }
        if (lang == LANG_IN)
        {
            if (c == L'-' && i + 1 < n && (iswalpha(ln[i + 1]) || ln[i + 1] == L'-') && (i == 0 || iswspace(ln[i - 1])))
            {
                size_t k = i + 1;
                while (k < n && !iswspace(ln[k]) && ln[k] != L'=' && ln[k] != L':') k++;
                emit(i, k, t.func); i = k; continue;
            }
            if (c == L'"' || c == L'\'')
            {
                size_t k = i + 1;
                while (k < n && ln[k] != c) { if (ln[k] == L'\\' && k + 1 < n) k++; k++; }
                if (k < n) k++;
                emit(i, k, t.string); i = k; continue;
            }
            if (iswdigit(c)) { size_t k = i + 1; while (k < n && (iswalnum(ln[k]) || ln[k] == L'.')) k++; emit(i, k, t.number); i = k; continue; }
            if (iswalpha(c) || c == L'_' || (lang == LANG_CSS && c == L'-' && i + 1 < n && ln[i + 1] == L'-'))
            {
                size_t k = i + 1;
                while (k < n && (iswalnum(ln[k]) || ln[k] == L'_' || ln[k] == L'.')) k++;
                size_t af = k; while (af < n && iswspace(ln[af])) af++;
                std::wstring_view wd(ln.data() + i, k - i);
                std::wstring lo = toLowerW(wd);
                COLORREF col = t.text;
                if (af < n && (ln[af] == L'=' || ln[af] == L':') && (i == fn || (fn != std::wstring::npos && ln.compare(fn, 12, L"#cmakedefine") != 0))) col = t.type;
                else if (lo == L"on" || lo == L"off" || lo == L"yes" || lo == L"no" || lo == L"true" || lo == L"false") col = t.keyword;
                else if (lo == L"requires" || lo == L"version" || lo == L"name" || lo == L"description" || lo == L"url" || lo == L"libs" || lo == L"cflags") col = t.type;
                emit(i, k, col); i = k; continue;
            }
            emit(i, i + 1, wcschr(L"=+-*/<>!&|^:;,.(){}[]@", c) ? t.op : t.text);
            i++;
            continue;
        }
        if (lang == LANG_PY && c == L'@' && i == fn) { size_t k = i + 1; while (k < n && (iswalnum(ln[k]) || ln[k] == L'_' || ln[k] == L'.')) k++; emit(i, k, t.preproc); i = k; continue; }
        if (lang == LANG_PS1 && c == L'$') { size_t k = i + 1; while (k < n && (iswalnum(ln[k]) || ln[k] == L'_' || ln[k] == L':')) k++; emit(i, k, t.type); i = k; continue; }
        if (lang == LANG_BAT && (c == L'%' || c == L'!'))
        {
            size_t k = i + 1;
            if (c == L'%' && k < n && ln[k] == L'~') { k++; while (k < n && (iswalpha(ln[k]) || iswdigit(ln[k]))) k++; }
            else { while (k < n && ln[k] != c && !iswspace(ln[k])) k++; if (k < n && ln[k] == c) k++; }
            emit(i, k, t.type); i = k; continue;
        }
        if (c == L'"' || (lang != LANG_CMAKE && c == L'\''))
        {
            size_t k = i + 1;
            while (k < n && ln[k] != c) { if ((lang == LANG_PY || lang == LANG_PS1 || lang == LANG_CMAKE) && (ln[k] == L'\\' || (lang == LANG_PS1 && ln[k] == L'`')) && k + 1 < n) k++; k++; }
            if (k < n) k++;
            emit(i, k, t.string); i = k; continue;
        }
        if (iswdigit(c)) { size_t k = i + 1; while (k < n && (iswalnum(ln[k]) || ln[k] == L'.')) k++; emit(i, k, t.number); i = k; continue; }
        if (iswalpha(c) || c == L'_' || (lang == LANG_BAT && c == L'@'))
        {
            size_t k = i + 1;
            while (k < n && (iswalnum(ln[k]) || ln[k] == L'_' || (lang == LANG_PS1 && ln[k] == L'-'))) k++;
            std::wstring_view word(ln.data() + i, k - i);
            COLORREF col = t.text;
            if (lang == LANG_PY) { if (inSortedList(word, PY_KW)) col = t.keyword; else if (inSortedList(word, PY_BUILTINS)) col = t.type; else if (k < n && ln[k] == L'(') col = t.func; }
            else if (lang == LANG_CMAKE)
            {
                std::wstring lo = toLowerW(word);
                if (inSortedList(lo, CMAKE_KW)) col = t.keyword;
                else if (inSortedList(word, CMAKE_CONST)) col = t.preproc;
                else if (k < n && ln[k] == L'(') col = t.func;
            }
            else if (lang == LANG_BAT || lang == LANG_PS1)
            {
                std::wstring lo = toLowerW(word);
                if (lang == LANG_BAT) { if (lo[0] == L'@' || inSortedList(lo, BAT_KW)) col = t.keyword; }
                else { if (inSortedList(lo, PS1_KW) || lo[0] == L'-') col = t.keyword; else if (word.find(L'-') != std::wstring_view::npos) col = t.func; }
            }
            emit(i, k, col); i = k; continue;
        }
        if (lang == LANG_PS1 && c == L'-' && i + 1 < n && iswalpha(ln[i + 1])) { size_t k = i + 1; while (k < n && (iswalnum(ln[k]) || ln[k] == L'-')) k++; emit(i, k, t.preproc); i = k; continue; }
        emit(i, i + 1, wcschr(L"=+-*/<>!&|^:;,.(){}[]@", c) ? t.op : t.text);
        i++;
    }
}
static void drawHighlightedLine(HDC dc, std::wstring_view ln, int x0, int y, const ThemeColors &t, bool &inBlockComment, int clipLeft, int clipRight, Lang lang = LANG_CPP, LineLexState *ioRaw = NULL, int rawRow = -1, int rowTopPx = -1, const RECT *selRc = NULL)
{
    int x = x0;
    size_t i = 0, n = ln.size();
    int braceDepth = ioRaw ? (int)ioRaw->braceDepth : 0;
    auto lineHasRawBody = [&](int row) -> bool {
        if (row < 0 || row >= (int)ed.lines.size()) return false;
        const std::wstring &l = ed.lines[row];
        if (row < (int)ed.lexAt.size() && ed.lexAt[row].rawDelimId >= 0)
        {
            const std::wstring &dm = rawDelimStr(ed.lexAt[row].rawDelimId);
            size_t e = findRawStringEnd(l, 0, dm);
            if (e == std::wstring::npos) return true;
            return e > 0;
        }
        if (row < (int)ed.lexAt.size() && ed.lexAt[row].inBlock) return false;
        wchar_t qs = 0;
        for (size_t k = 0; k + 1 < l.size(); k++)
        {
            if (qs) { if (l[k] == L'\\' && k + 1 < l.size()) k++; else if (l[k] == qs) qs = 0; continue; }
            if (l[k] == L'/' && l[k + 1] == L'/') break;
            if (l[k] == L'/' && l[k + 1] == L'*') { size_t e = l.find(L"*/", k + 2); if (e == std::wstring::npos) break; k = e + 1; continue; }
            if (l[k] == L'"' || l[k] == L'\'') { qs = l[k]; continue; }
            if (l[k] != L'R') continue;
            std::wstring dm; size_t bs = 0;
            if (isRawStringStart(l, k, dm, bs) && findRawStringEnd(l, bs, dm) == std::wstring::npos)
                return l.size() > bs;
        }
        return false;
    };
    auto emit = [&](size_t a, size_t b, COLORREF col) {
        if (b <= a || x > clipRight) return;
        int approxW = (int)(b - a) * gCharW;
        if (x + approxW < clipLeft) { x += approxW; return; }
        SIZE sz{};
        GetTextExtentPoint32W(dc, ln.data() + a, (int)(b - a), &sz);
        if (x + sz.cx >= clipLeft)
        {
            SetTextColor(dc, col);
            TextOutW(dc, x, y, ln.data() + a, (int)(b - a));
        }
        x += sz.cx;
    };
    auto emitRawSpan = [&](size_t a, size_t b, Lang rLang, bool &ioRawBlk, bool contFromPrev, bool contToNext, int startRawDepth) {
        if (b <= a) return;
        if (rLang == LANG_PLAIN) { emit(a, b, t.string); return; }
        SIZE sz{};
        GetTextExtentPoint32W(dc, ln.data() + a, (int)(b - a), &sz);
        int segW = (int)sz.cx;
        if (x + segW >= clipLeft && x <= clipRight)
        {
            int bx0 = std::max(clipLeft, x), bx1 = std::min(clipRight, x + segW);
            int by0 = (rowTopPx >= 0) ? rowTopPx : y;
            int by1 = (rowTopPx >= 0) ? (rowTopPx + gLineH) : (y + std::max(gCaretH, gLineH));
            if (bx1 > bx0)
            {
                COLORREF rawBg = blendRgb(t.bgEditor, t.string, 0.065f);
                int rad = dpx(3);
                bool roundTop = (rowTopPx >= 0) && !contFromPrev, roundBot = (rowTopPx >= 0) && !contToNext;
                auto fillPiece = [&](int fx0, int fx1, bool rl, bool rr) {
                    if (fx1 <= fx0) return;
                    RECT fr{fx0, by0, fx1, by1};
                    if (!roundTop && !roundBot) { fillRectFast(dc, fr, rawBg); return; }
                    if (roundTop && roundBot && rl && rr)
                    {
                        roundFill(dc, fr, rad, rawBg);
                        return;
                    }
                    Graphics g(dc);
                    g.SetSmoothingMode(SmoothingModeAntiAlias);
                    SolidBrush br(Color(255, GetRValue(rawBg), GetGValue(rawBg), GetBValue(rawBg)));
                    float px = (float)fx0, py = (float)by0, pw = (float)(fx1 - fx0), ph = (float)(by1 - by0);
                    float rr0 = (float)std::max(0, std::min(rad, (int)std::min(pw, ph) / 2));
                    if (rr0 <= 0.0f) { fillRectFast(dc, fr, rawBg); return; }
                    PointF pts[20];
                    int pc = 0;
                    auto addCorner = [&](float cx, float cy, float cornerX, float cornerY, float a0, float a1, bool rounded) {
                        if (!rounded) { pts[pc++] = PointF(cornerX, cornerY); return; }
                        for (int s = 0; s <= 3; s++)
                        {
                            float ang = (a0 + (a1 - a0) * s / 3.0f) * 3.14159265f / 180.0f;
                            pts[pc++] = PointF(cx + cosf(ang) * rr0, cy + sinf(ang) * rr0);
                        }
                    };
                    addCorner(px + rr0, py + rr0, px, py, 180, 270, roundTop && rl);
                    addCorner(px + pw - rr0, py + rr0, px + pw, py, 270, 360, roundTop && rr);
                    addCorner(px + pw - rr0, py + ph - rr0, px + pw, py + ph, 0, 90, roundBot && rr);
                    addCorner(px + rr0, py + ph - rr0, px, py + ph, 90, 180, roundBot && rl);
                    GraphicsPath gp;
                    gp.AddPolygon(pts, pc);
                    g.FillPath(&br, &gp);
                };
                if (selRc && selRc->right > selRc->left && bx1 > (int)selRc->left && bx0 < (int)selRc->right)
                {
                    fillPiece(bx0, std::min(bx1, (int)selRc->left), x >= clipLeft, false);
                    fillPiece(std::max(bx0, (int)selRc->right), bx1, false, x + segW <= clipRight);
                }
                else fillPiece(bx0, bx1, x >= clipLeft, x + segW <= clipRight);
            }
            ThemeColors rt = makeRawCodeTheme(t);
            std::wstring_view sub = ln.substr(a, b - a);
            if (usesCBlockComments(rLang))
            {
                LineLexState inner{};
                inner.braceDepth = (uint16_t)std::clamp(startRawDepth, 0, 65535);
                drawHighlightedLine(dc, sub, x, y, rt, ioRawBlk, clipLeft, clipRight, rLang, &inner);
            }
            else drawScriptLine(dc, sub, x, y, rt, clipLeft, clipRight, rLang, startRawDepth);
        }
        x += segW;
    };

    if (ioRaw && ioRaw->rawDelimId >= 0)
    {
        const std::wstring &dm = rawDelimStr(ioRaw->rawDelimId);
        size_t endR = findRawStringEnd(ln, 0, dm);
        bool rBlk = (ioRaw->rawInBlock != 0);
        bool prevVis = (rawRow >= 0) ? lineHasRawBody(rawRow - 1) : true;
        bool nextVis = (rawRow >= 0) ? lineHasRawBody(rawRow + 1) : true;
        int rawDepthStart = (int)ioRaw->rawBraceDepth;
        if (endR == std::wstring::npos) { emitRawSpan(0, n, (Lang)ioRaw->rawLang, rBlk, prevVis, nextVis, rawDepthStart); return; }
        emitRawSpan(0, endR, (Lang)ioRaw->rawLang, rBlk, prevVis, false, rawDepthStart);
        size_t closeEnd = endR + 1 + dm.size() + 1;
        emit(endR, closeEnd, t.string);
        i = closeEnd;
        ioRaw->rawDelimId = -1; ioRaw->rawLang = 0; ioRaw->rawSvg = 0; ioRaw->rawInBlock = 0;
    }

    if (inBlockComment)
    {
        size_t end = ln.find(L"*/", i);
        if (end == std::wstring::npos) { emit(i, n, t.comment); return; }
        emit(i, end + 2, t.comment);
        i = end + 2;
        inBlockComment = false;
    }

    // Leading preprocessor directive (C/C++/ObjC/GLSL/HLSL/RC)
    size_t firstNon = ln.find_first_not_of(L" \t");
    if (lang != LANG_JS && lang != LANG_CSS && firstNon != std::wstring::npos && ln[firstNon] == L'#' && i == 0)
    {
        emit(0, firstNon, t.text);
        size_t k = firstNon + 1;
        while (k < n && iswalpha(ln[k])) k++;
        emit(firstNon, k, t.preproc);
        i = k;
        if (ln.compare(firstNon, k - firstNon, L"#include") == 0 || ln.compare(firstNon, k - firstNon, L"#import") == 0)
        {
            size_t lt = ln.find(L'<', i);
            size_t gt = (lt != std::wstring::npos) ? ln.find(L'>', lt) : std::wstring::npos;
            if (lt != std::wstring::npos && gt != std::wstring::npos)
            {
                emit(i, lt, t.text);
                emit(lt, gt + 1, t.string);
                i = gt + 1;
            }
        }
    }

    const bool isInFile = (rawRow >= 0 && fileExtLower(ed.path) == L"in");
    while (i < n && x <= clipRight)
    {
        wchar_t c = ln[i];
        if (lang != LANG_CSS && c == L'/' && i + 1 < n && ln[i + 1] == L'/') { emit(i, n, t.comment); return; }
        if (c == L'/' && i + 1 < n && ln[i + 1] == L'*')
        {
            size_t end = ln.find(L"*/", i + 2);
            if (end == std::wstring::npos) { emit(i, n, t.comment); inBlockComment = true; return; }
            emit(i, end + 2, t.comment);
            i = end + 2;
            continue;
        }
        if ((lang == LANG_CPP || lang == LANG_OBJC) && c == L'R')
        {
            std::wstring dm; size_t bs = 0;
            if (isRawStringStart(ln, i, dm, bs))
            {
                bool isSvg = false;
                size_t endR = findRawStringEnd(ln, bs, dm);
                Lang rl = (endR == std::wstring_view::npos && rawRow >= 0 && rawRow < (int)ed.rawOpenLang.size() && ed.rawOpenLang[rawRow] != 255)
                              ? (Lang)ed.rawOpenLang[rawRow]
                              : ((rawRow >= 0 && rawRow < (int)ed.lines.size())
                                     ? detectRawLang(dm, ed.lines, (size_t)rawRow, bs, isSvg)
                                     : detectRawLangSeg(dm, &ln, NULL, 0, bs, isSvg));
                emit(i, bs, t.string);
                bool rBlk = false;
                bool nextVis = (rawRow >= 0) ? lineHasRawBody(rawRow + 1) : true;
                if (endR == std::wstring_view::npos)
                {
                    emitRawSpan(bs, n, rl, rBlk, false, nextVis, 0);
                    return;
                }
                emitRawSpan(bs, endR, rl, rBlk, false, false, 0);
                size_t closeEnd = endR + 1 + dm.size() + 1;
                emit(endR, closeEnd, t.string);
                i = closeEnd;
                continue;
            }
        }
        if (lang != LANG_OBJC && lang != LANG_CSS && c == L'@' && isInFile)
        {
            size_t e = ln.find(L'@', i + 1);
            if (e != std::wstring::npos && e > i + 1 && e - i < 64)
            {
                bool okVar = true;
                for (size_t q = i + 1; q < e; q++) if (!iswalnum(ln[q]) && ln[q] != L'_') { okVar = false; break; }
                if (okVar) { emit(i, e + 1, t.preproc); i = e + 1; continue; }
            }
        }
        if (lang == LANG_OBJC && c == L'@')
        {
            if (i + 1 < n && ln[i + 1] == L'"')
            {
                size_t k = i + 2;
                while (k < n && ln[k] != L'"') { if (ln[k] == L'\\' && k + 1 < n) k++; k++; }
                if (k < n) k++;
                emit(i, k, t.string); i = k; continue;
            }
            size_t k = i + 1;
            while (k < n && (iswalnum(ln[k]) || ln[k] == L'_')) k++;
            emit(i, k, (k > i + 1) ? t.keyword : t.op); i = k; continue;
        }
        if (lang == LANG_CSS && c == L'@' && i + 1 < n && iswalpha(ln[i + 1]))
        {
            size_t k = i + 1;
            while (k < n && (iswalnum(ln[k]) || ln[k] == L'-' || ln[k] == L'_')) k++;
            emit(i, k, t.preproc); i = k; continue;
        }
        if (lang == LANG_CSS && c == L'#' && i + 1 < n && iswxdigit(ln[i + 1]))
        {
            size_t k = i + 1;
            while (k < n && iswxdigit(ln[k])) k++;
            emit(i, k, (k - i <= 9) ? t.number : t.func); i = k; continue;
        }
        if (c == L'"' || c == L'\'' || (lang == LANG_JS && c == L'`'))
        {
            size_t k = i + 1;
            while (k < n && ln[k] != c) { if (ln[k] == L'\\' && k + 1 < n) k++; k++; }
            if (k < n) k++;
            emit(i, k, t.string);
            i = k;
            continue;
        }
        if (iswdigit(c))
        {
            size_t k = i + 1;
            while (k < n && (iswalnum(ln[k]) || ln[k] == L'.' || (lang == LANG_CSS && ln[k] == L'%') || (lang != LANG_CSS && ln[k] == L'\''))) k++;
            emit(i, k, t.number);
            i = k;
            continue;
        }
        if (iswalpha(c) || c == L'_' || (lang == LANG_CSS && c == L'-' && i + 1 < n && ln[i + 1] == L'-'))
        {
            size_t k = i + 1;
            while (k < n && (iswalnum(ln[k]) || ln[k] == L'_' || (lang == LANG_CSS && ln[k] == L'-'))) k++;
            std::wstring_view word(ln.data() + i, k - i);
            COLORREF col = t.text;
            if (lang == LANG_JS)
            {
                if (inSortedList(word, JS_KW)) col = t.keyword;
                else if (inSortedList(word, JS_TYPES)) col = t.type;
                else if (k < n && ln[k] == L'(') col = t.func;
            }
            else if (lang == LANG_CSS)
            {
                size_t af = k; while (af < n && iswspace(ln[af])) af++;
                if (af < n && ln[af] == L':') col = t.type;
                else if (k < n && ln[k] == L'(') col = t.func;
                else if (word.size() > 2 && word[0] == L'-' && word[1] == L'-') col = t.preproc;
            }
            else if (lang == LANG_RC)
            {
                if (inSortedList(word, RC_KW)) col = t.keyword;
                else if (inSortedList(word, CPP_KW)) col = t.keyword;
                else if (k < n && ln[k] == L'(') col = t.func;
            }
            else
            {
                if (inSortedList(word, CPP_KW)) col = t.keyword;
                else if (inSortedList(word, CPP_TYPES)) col = t.type;
                else if (lang == LANG_OBJC && (inSortedList(word, OBJC_KW) || (word.size() > 2 && word.substr(0, 2) == L"NS"))) col = (word.size() > 2 && word.substr(0, 2) == L"NS") ? t.type : t.keyword;
                else if (lang == LANG_GLSL && inSortedList(word, GLSL_KW)) col = t.keyword;
                else if (lang == LANG_GLSL && (inSortedList(word, GLSL_TYPES) || (word.size() > 3 && word.substr(0, 3) == L"gl_"))) col = t.type;
                else if (lang == LANG_HLSL && inSortedList(word, HLSL_KW)) col = t.keyword;
                else if (lang == LANG_HLSL && (inSortedList(word, HLSL_TYPES) || (word.size() > 3 && word.substr(0, 3) == L"SV_"))) col = t.type;
                else if (lang == LANG_CPP && (word.size() > 3 && (word.substr(0, 3) == L"GL_" || word.substr(0, 4) == L"KHR_" || word.substr(0, 4) == L"GLM_" || word.substr(0, 5) == L"GLFW_"))) col = t.preproc;
                else if (lang == LANG_CPP && (word == L"GLboolean" || word == L"GLbyte" || word == L"GLubyte" || word == L"GLshort" || word == L"GLushort" ||
                         word == L"GLint" || word == L"GLuint" || word == L"GLsizei" || word == L"GLenum" || word == L"GLfloat" || word == L"GLdouble" ||
                         word == L"GLchar" || word == L"GLbitfield" || word == L"GLintptr" || word == L"GLsizeiptr" || word == L"GLuint64" || word == L"GLsync" ||
                         word == L"GLFWwindow" || word == L"GLFWmonitor" || word == L"GLFWcursor" || word == L"GLFWimage" || word == L"GLFWvidmode" || word == L"GLFWgammaramp" ||
                         word == L"GLADloadproc")) col = t.type;
                else if (k < n && ln[k] == L'(') col = t.func;
            }
            emit(i, k, col);
            i = k;
            continue;
        }
        if (c == L'{' || c == L'}')
        {
            if (c == L'}') { if (braceDepth > 0) braceDepth--; }
            emit(i, i + 1, braceRainbowColor(braceDepth, t));
            if (c == L'{') braceDepth++;
            i++;
            continue;
        }
        if (wcschr(L"+-*/%=!<>&|^~?:;,.()[]", c))
        {
            emit(i, i + 1, t.op);
            i++;
            continue;
        }
        emit(i, i + 1, t.text);
        i++;
    }
}

