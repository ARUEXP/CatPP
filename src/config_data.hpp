// ---------------------------------------------------------------------------
// Themes (16 palettes grouped into 10 dropdown entries with variant submenus)
// ---------------------------------------------------------------------------
struct ThemeColors
{
    const wchar_t *name;
    COLORREF bgWindow, bgEditor, bgPanel, border, text, muted;
    COLORREF keyword, type, preproc, string, number, func, comment, op;
    COLORREF selBg, lineHl, accent, runGreen, errRed;
};

static constexpr int kNumThemes = 16;
static constexpr int kThemeLight = 4;
static constexpr int kThemeLatte = 10;
static constexpr int kThemeSynthwave = 14;

static const ThemeColors THEMES[kNumThemes] = {
    { // 0: AMOLED (Void)
        L"AMOLED",
        RGB(0, 0, 0), RGB(0, 0, 0), RGB(0, 0, 0), RGB(42, 42, 42),
        RGB(255, 255, 255), RGB(98, 98, 98),
        RGB(210, 166, 255), RGB(255, 198, 109), RGB(255, 123, 134),
        RGB(126, 231, 135), RGB(255, 171, 112), RGB(121, 192, 255),
        RGB(110, 118, 129), RGB(165, 214, 250),
        RGB(48, 48, 52), RGB(16, 16, 18), RGB(240, 240, 240),
        RGB(235, 235, 235), RGB(220, 220, 220)
    },
    { // 1: One Dark (Atom classic)
        L"One Dark",
        RGB(33, 37, 43), RGB(40, 44, 52), RGB(33, 37, 43), RGB(56, 61, 70),
        RGB(171, 178, 191), RGB(92, 99, 112),
        RGB(198, 120, 221), RGB(229, 192, 123), RGB(224, 108, 117),
        RGB(152, 195, 121), RGB(209, 154, 102), RGB(97, 175, 239),
        RGB(92, 99, 112), RGB(86, 182, 194),
        RGB(62, 68, 81), RGB(44, 49, 58), RGB(224, 224, 228),
        RGB(224, 224, 228), RGB(200, 200, 204)
    },
    { // 2: VS Code Dark Modern (default)
        L"Dark Modern",
        RGB(24, 24, 24), RGB(31, 31, 31), RGB(24, 24, 24), RGB(43, 43, 43),
        RGB(204, 204, 204), RGB(133, 133, 133),
        RGB(86, 156, 214), RGB(78, 201, 176), RGB(197, 134, 192),
        RGB(206, 145, 120), RGB(181, 206, 168), RGB(220, 220, 170),
        RGB(106, 153, 85), RGB(212, 212, 212),
        RGB(58, 58, 62), RGB(38, 38, 38), RGB(230, 230, 230),
        RGB(230, 230, 230), RGB(204, 204, 204)
    },
    { // 3: Halo
        L"Halo",
        RGB(6, 7, 8), RGB(8, 9, 10), RGB(12, 13, 15), RGB(36, 38, 42),
        RGB(238, 224, 198), RGB(108, 100, 88),
        RGB(255, 86, 78), RGB(255, 190, 96), RGB(82, 232, 212),
        RGB(142, 240, 126), RGB(255, 196, 104), RGB(108, 238, 150),
        RGB(182, 162, 134), RGB(108, 224, 218),
        RGB(48, 50, 56), RGB(18, 19, 22), RGB(240, 234, 224),
        RGB(235, 230, 222), RGB(210, 205, 198)
    },
    { // 4: VS Code Light Modern
        L"Light",
        RGB(248, 248, 248), RGB(255, 255, 255), RGB(243, 243, 243), RGB(229, 229, 229),
        RGB(59, 59, 59), RGB(110, 118, 129),
        RGB(0, 0, 255), RGB(38, 127, 153), RGB(175, 0, 219),
        RGB(163, 21, 21), RGB(9, 134, 88), RGB(121, 94, 38),
        RGB(0, 128, 0), RGB(59, 59, 59),
        RGB(214, 218, 224), RGB(236, 236, 240), RGB(36, 36, 40),
        RGB(36, 36, 40), RGB(90, 90, 96)
    },
    { // 5: One Dark Pro (deeper charcoal, higher-contrast vivid accents)
        L"One Dark Pro",
        RGB(28, 31, 36), RGB(35, 39, 46), RGB(30, 34, 40), RGB(52, 57, 68),
        RGB(187, 194, 207), RGB(99, 109, 131),
        RGB(213, 127, 238), RGB(236, 198, 126), RGB(239, 89, 111),
        RGB(137, 202, 120), RGB(209, 154, 102), RGB(82, 173, 245),
        RGB(92, 99, 112), RGB(43, 186, 197),
        RGB(59, 66, 82), RGB(42, 47, 56), RGB(232, 234, 238),
        RGB(232, 234, 238), RGB(206, 206, 210)
    },
    { // 6: Monokai (classic)
        L"Monokai",
        RGB(30, 31, 28), RGB(39, 40, 34), RGB(30, 31, 28), RGB(58, 58, 50),
        RGB(248, 248, 242), RGB(117, 113, 94),
        RGB(249, 38, 114), RGB(102, 217, 239), RGB(249, 38, 114),
        RGB(230, 219, 116), RGB(174, 129, 255), RGB(166, 226, 46),
        RGB(117, 113, 94), RGB(253, 151, 31),
        RGB(73, 72, 62), RGB(52, 53, 45), RGB(242, 242, 236),
        RGB(242, 242, 236), RGB(220, 220, 214)
    },
    { // 7: Monokai Pro
        L"Monokai Pro",
        RGB(34, 31, 34), RGB(45, 42, 46), RGB(34, 31, 34), RGB(64, 62, 65),
        RGB(252, 252, 250), RGB(114, 112, 114),
        RGB(255, 97, 136), RGB(120, 220, 232), RGB(255, 97, 136),
        RGB(255, 216, 102), RGB(171, 157, 242), RGB(169, 220, 118),
        RGB(114, 112, 114), RGB(252, 152, 103),
        RGB(74, 71, 76), RGB(56, 53, 57), RGB(252, 252, 250),
        RGB(252, 252, 250), RGB(224, 224, 224)
    },
    { // 8: Monokai AMOLED
        L"Monokai AMOLED",
        RGB(0, 0, 0), RGB(0, 0, 0), RGB(8, 8, 8), RGB(38, 38, 38),
        RGB(248, 248, 242), RGB(117, 113, 94),
        RGB(249, 38, 114), RGB(102, 217, 239), RGB(255, 97, 136),
        RGB(230, 219, 116), RGB(174, 129, 255), RGB(166, 226, 46),
        RGB(117, 113, 94), RGB(253, 151, 31),
        RGB(48, 47, 42), RGB(18, 18, 16), RGB(248, 248, 242),
        RGB(248, 248, 242), RGB(220, 220, 214)
    },
    { // 9: Sublime (dark chrome everywhere, light classic code editor)
        L"Sublime",
        RGB(28, 28, 30), RGB(248, 248, 242), RGB(36, 36, 38), RGB(54, 54, 58),
        RGB(224, 224, 226), RGB(136, 136, 142),
        RGB(215, 23, 99), RGB(0, 128, 155), RGB(130, 50, 190),
        RGB(165, 92, 0), RGB(108, 60, 200), RGB(62, 130, 0),
        RGB(132, 130, 118), RGB(39, 40, 34),
        RGB(56, 56, 62), RGB(40, 40, 44), RGB(238, 238, 240),
        RGB(238, 238, 240), RGB(210, 210, 214)
    },
    { // 10: Catppuccin Latte (light)
        L"Latte",
        RGB(230, 233, 239), RGB(239, 241, 245), RGB(220, 224, 232), RGB(204, 208, 218),
        RGB(76, 79, 105), RGB(124, 127, 147),
        RGB(136, 57, 239), RGB(223, 142, 29), RGB(210, 15, 57),
        RGB(64, 160, 43), RGB(254, 100, 11), RGB(30, 102, 245),
        RGB(140, 143, 161), RGB(23, 146, 153),
        RGB(204, 208, 218), RGB(228, 231, 237), RGB(76, 79, 105),
        RGB(64, 160, 43), RGB(210, 15, 57)
    },
    { // 11: Catppuccin Frapp\u00E9
        L"Frapp\u00E9",
        RGB(41, 44, 60), RGB(48, 52, 70), RGB(35, 38, 52), RGB(65, 69, 89),
        RGB(198, 208, 245), RGB(131, 139, 167),
        RGB(202, 158, 230), RGB(229, 200, 144), RGB(231, 130, 132),
        RGB(166, 209, 137), RGB(239, 159, 118), RGB(140, 170, 238),
        RGB(115, 121, 148), RGB(129, 200, 190),
        RGB(81, 87, 109), RGB(57, 62, 82), RGB(198, 208, 245),
        RGB(166, 209, 137), RGB(231, 130, 132)
    },
    { // 12: Catppuccin Macchiato
        L"Macchiato",
        RGB(30, 32, 48), RGB(36, 39, 58), RGB(24, 25, 38), RGB(54, 58, 79),
        RGB(202, 211, 245), RGB(128, 135, 162),
        RGB(198, 160, 246), RGB(238, 212, 159), RGB(237, 135, 150),
        RGB(166, 218, 149), RGB(245, 169, 127), RGB(138, 173, 244),
        RGB(110, 115, 141), RGB(139, 213, 202),
        RGB(73, 77, 100), RGB(44, 48, 70), RGB(202, 211, 245),
        RGB(166, 218, 149), RGB(237, 135, 150)
    },
    { // 13: Catppuccin Mocha
        L"Mocha",
        RGB(24, 24, 37), RGB(30, 30, 46), RGB(17, 17, 27), RGB(49, 50, 68),
        RGB(205, 214, 244), RGB(127, 132, 156),
        RGB(203, 166, 247), RGB(249, 226, 175), RGB(243, 139, 168),
        RGB(166, 227, 161), RGB(250, 179, 135), RGB(137, 180, 250),
        RGB(108, 112, 134), RGB(148, 226, 213),
        RGB(69, 71, 90), RGB(38, 38, 56), RGB(205, 214, 244),
        RGB(166, 227, 161), RGB(243, 139, 168)
    },
    { // 14: SynthWave'84 (built-in neon glow; Halo Glow toggle shows Built-in)
        L"SynthWave'84",
        RGB(36, 27, 47), RGB(38, 35, 53), RGB(28, 21, 38), RGB(52, 41, 79),
        RGB(255, 255, 255), RGB(132, 139, 189),
        RGB(255, 126, 219), RGB(254, 222, 93), RGB(254, 68, 80),
        RGB(114, 241, 184), RGB(255, 139, 57), RGB(54, 249, 246),
        RGB(132, 139, 189), RGB(54, 249, 246),
        RGB(68, 52, 102), RGB(52, 41, 79), RGB(255, 126, 219),
        RGB(114, 241, 184), RGB(254, 68, 80)
    },
    { // 15: Dracula
        L"Dracula",
        RGB(33, 34, 44), RGB(40, 42, 54), RGB(25, 26, 33), RGB(68, 71, 90),
        RGB(248, 248, 242), RGB(98, 114, 164),
        RGB(255, 121, 198), RGB(139, 233, 253), RGB(189, 147, 249),
        RGB(241, 250, 140), RGB(189, 147, 249), RGB(80, 250, 123),
        RGB(98, 114, 164), RGB(255, 184, 108),
        RGB(68, 71, 90), RGB(50, 52, 66), RGB(248, 248, 242),
        RGB(80, 250, 123), RGB(255, 85, 85)
    }
};

struct ThemeGroup { const wchar_t *label; int count; int ids[4]; };
static const ThemeGroup THEME_GROUPS[] = {
    {L"AMOLED",       1, {0, 0, 0, 0}},
    {L"One Dark",     2, {1, 5, 0, 0}},
    {L"Dark Modern",  1, {2, 0, 0, 0}},
    {L"Halo",         1, {3, 0, 0, 0}},
    {L"Light",        1, {4, 0, 0, 0}},
    {L"Monokai",      3, {6, 7, 8, 0}},
    {L"Sublime",      1, {9, 0, 0, 0}},
    {L"Catppuccin",   4, {10, 11, 12, 13}},
    {L"SynthWave'84", 1, {14, 0, 0, 0}},
    {L"Dracula",      1, {15, 0, 0, 0}}
};
static constexpr int kNumThemeGroups = (int)(sizeof(THEME_GROUPS) / sizeof(THEME_GROUPS[0]));

static int themeGroupOf(int idx)
{
    for (int g = 0; g < kNumThemeGroups; g++)
        for (int k = 0; k < THEME_GROUPS[g].count; k++)
            if (THEME_GROUPS[g].ids[k] == idx) return g;
    return 2;
}
static std::wstring themeDisplayLabel(int idx)
{
    int g = themeGroupOf(idx);
    if (THEME_GROUPS[g].count == 1) return THEMES[idx].name;
    if (g == 7) return std::wstring(L"Catppuccin ") + THEMES[idx].name;
    return THEMES[idx].name;
}

static int gThemeIdx = 2;
static const ThemeColors &TH() { return THEMES[gThemeIdx]; }
static inline bool colorIsLight(COLORREF c) { return (GetRValue(c) * 299 + GetGValue(c) * 587 + GetBValue(c) * 114) >= 140000; }
static inline bool isLightTheme() { return colorIsLight(TH().bgWindow); }
static inline bool isLightEditor() { return colorIsLight(TH().bgEditor); }
static inline bool isSynthwaveTheme() { return gThemeIdx == kThemeSynthwave; }
static inline bool isMixedLightEd() { return !isLightTheme() && isLightEditor(); }
static inline COLORREF edTextCol()   { return isMixedLightEd() ? RGB(39, 40, 34)    : TH().text; }
static inline COLORREF edMutedCol()  { return isMixedLightEd() ? RGB(130, 128, 118) : TH().muted; }
static inline COLORREF edLineHlCol() { return isMixedLightEd() ? RGB(238, 238, 230) : TH().lineHl; }
static inline COLORREF edSelBgCol()  { return isMixedLightEd() ? RGB(214, 218, 224) : TH().selBg; }
static inline COLORREF edBorderCol() { return isMixedLightEd() ? RGB(218, 216, 206) : TH().border; }
static inline COLORREF edAccentCol() { return isMixedLightEd() ? RGB(39, 40, 34)    : TH().accent; }
static inline COLORREF selTextCol() { return isLightTheme() ? RGB(20, 20, 24) : RGB(255, 255, 255); }
static inline COLORREF selMutedCol() { return isLightTheme() ? RGB(82, 82, 90) : RGB(225, 225, 225); }
static inline COLORREF accentHoverCol() { return isLightTheme() ? RGB(14, 14, 18) : RGB(255, 255, 255); }
static inline Color sbThumbColor(bool hot, bool lightSurface = false, float alpha = 1.0f)
{
    bool lt = lightSurface || isLightTheme();
    BYTE base = lt ? (hot ? 140 : 68) : (hot ? 145 : 64);
    BYTE a = (BYTE)std::clamp((int)lroundf(base * std::clamp(alpha, 0.0f, 1.0f)), 0, 255);
    return lt ? Color(a, 0, 0, 0) : Color(a, 255, 255, 255);
}

// ---------------------------------------------------------------------------
// Keymaps (default: CatPP; switchable live from Settings -> Keymap dropdown)
// ---------------------------------------------------------------------------
struct KeyCombo { int vk; bool ctrl, shift, alt; const wchar_t *label; };
struct KeymapDef
{
    const wchar_t *name;
    KeyCombo run, explorer, panel, quickOpen, dupLine, delLine, moveUp, moveDn, comment, gotoLine, settings, find, replace;
};
static constexpr int KM_CATPP = 0, KM_VSCODE = 1, KM_NEOVIM = 2, KM_JETBRAINS = 3, KM_CODEBLOCKS = 4, KM_SUBLIME = 5, KM_ATOM = 6, KM_BRACKETS = 7, kNumKeymaps = 8;
static const KeymapDef KEYMAPS[kNumKeymaps] = {
    { // 0: CatPP (default)
        L"CatPP",
        {'R', true, false, false, L"Ctrl+R"}, {'E', true, false, false, L"Ctrl+E"}, {'J', true, false, false, L"Ctrl+J"},
        {'P', true, false, false, L"Ctrl+P"}, {'D', true, false, false, L"Ctrl+D"}, {'K', true, true, false, L"Ctrl+Shift+K"},
        {VK_UP, false, false, true, L"Alt+Up"}, {VK_DOWN, false, false, true, L"Alt+Down"}, {VK_OEM_2, true, false, false, L"Ctrl+/"},
        {'G', true, false, false, L"Ctrl+G"}, {VK_OEM_COMMA, true, false, false, L"Ctrl+,"}, {'F', true, false, false, L"Ctrl+F"}, {'H', true, false, false, L"Ctrl+H"}
    },
    { // 1: VSCode
        L"VSCode",
        {VK_F5, false, false, false, L"F5"}, {'B', true, false, false, L"Ctrl+B"}, {'J', true, false, false, L"Ctrl+J"},
        {'P', true, false, false, L"Ctrl+P"}, {VK_DOWN, false, true, true, L"Alt+Shift+Dn"}, {'K', true, true, false, L"Ctrl+Shift+K"},
        {VK_UP, false, false, true, L"Alt+Up"}, {VK_DOWN, false, false, true, L"Alt+Down"}, {VK_OEM_2, true, false, false, L"Ctrl+/"},
        {'G', true, false, false, L"Ctrl+G"}, {VK_OEM_COMMA, true, false, false, L"Ctrl+,"}, {'F', true, false, false, L"Ctrl+F"}, {'H', true, false, false, L"Ctrl+H"}
    },
    { // 2: NeoVim (navigation/action shortcuts, non-trapping)
        L"NeoVim",
        {VK_F5, false, false, false, L"F5"}, {'N', true, false, false, L"Ctrl+N"}, {VK_OEM_3, true, false, false, L"Ctrl+`"},
        {'P', true, false, false, L"Ctrl+P"}, {'D', true, false, false, L"Ctrl+D"}, {'K', true, true, false, L"Ctrl+Shift+K"},
        {'K', false, false, true, L"Alt+K"}, {'J', false, false, true, L"Alt+J"}, {VK_OEM_2, true, false, false, L"Ctrl+/"},
        {'G', true, false, false, L"Ctrl+G"}, {VK_OEM_COMMA, true, false, false, L"Ctrl+,"}, {'F', true, false, false, L"Ctrl+F"}, {'H', true, false, false, L"Ctrl+H"}
    },
    { // 3: JetBrains
        L"JetBrains",
        {VK_F10, false, true, false, L"Shift+F10"}, {'1', false, false, true, L"Alt+1"}, {VK_F12, false, false, true, L"Alt+F12"},
        {'N', true, true, false, L"Ctrl+Shift+N"}, {'D', true, false, false, L"Ctrl+D"}, {'Y', true, false, false, L"Ctrl+Y"},
        {VK_UP, true, true, false, L"Ctrl+Shift+Up"}, {VK_DOWN, true, true, false, L"Ctrl+Shift+Dn"}, {VK_OEM_2, true, false, false, L"Ctrl+/"},
        {'G', true, false, false, L"Ctrl+G"}, {'S', true, false, true, L"Ctrl+Alt+S"}, {'F', true, false, false, L"Ctrl+F"}, {'R', true, false, false, L"Ctrl+R"}
    },
    { // 4: Code Blocks
        L"Code Blocks",
        {VK_F9, false, false, false, L"F9"}, {VK_F2, false, true, false, L"Shift+F2"}, {VK_F2, false, false, false, L"F2"},
        {'G', false, false, true, L"Alt+G"}, {'D', true, false, false, L"Ctrl+D"}, {'L', true, false, false, L"Ctrl+L"},
        {VK_UP, false, false, true, L"Alt+Up"}, {VK_DOWN, false, false, true, L"Alt+Down"}, {'C', true, true, false, L"Ctrl+Shift+C"},
        {'G', true, false, false, L"Ctrl+G"}, {VK_OEM_COMMA, true, false, false, L"Ctrl+,"}, {'F', true, false, false, L"Ctrl+F"}, {'R', true, false, false, L"Ctrl+R"}
    },
    { // 5: Sublime Text
        L"Sublime Text",
        {'B', true, false, false, L"Ctrl+B"}, {'E', true, true, false, L"Ctrl+Shift+E"}, {VK_OEM_3, true, false, false, L"Ctrl+`"},
        {'P', true, false, false, L"Ctrl+P"}, {'D', true, true, false, L"Ctrl+Shift+D"}, {'K', true, true, false, L"Ctrl+Shift+K"},
        {VK_UP, true, true, false, L"Ctrl+Shift+Up"}, {VK_DOWN, true, true, false, L"Ctrl+Shift+Dn"}, {VK_OEM_2, true, false, false, L"Ctrl+/"},
        {'G', true, false, false, L"Ctrl+G"}, {VK_OEM_COMMA, true, false, false, L"Ctrl+,"}, {'F', true, false, false, L"Ctrl+F"}, {'H', true, false, false, L"Ctrl+H"}
    },
    { // 6: Atom
        L"Atom",
        {VK_F5, false, false, false, L"F5"}, {VK_OEM_5, true, false, false, L"Ctrl+\\"}, {VK_OEM_3, true, false, false, L"Ctrl+`"},
        {'P', true, false, false, L"Ctrl+P"}, {'D', true, true, false, L"Ctrl+Shift+D"}, {'K', true, true, false, L"Ctrl+Shift+K"},
        {VK_UP, true, false, false, L"Ctrl+Up"}, {VK_DOWN, true, false, false, L"Ctrl+Down"}, {VK_OEM_2, true, false, false, L"Ctrl+/"},
        {'G', true, false, false, L"Ctrl+G"}, {VK_OEM_COMMA, true, false, false, L"Ctrl+,"}, {'F', true, false, false, L"Ctrl+F"}, {'H', true, false, false, L"Ctrl+H"}
    },
    { // 7: Brackets
        L"Brackets",
        {VK_F5, false, false, false, L"F5"}, {'E', true, false, true, L"Ctrl+Alt+E"}, {'T', true, false, true, L"Ctrl+Alt+T"},
        {'O', true, true, false, L"Ctrl+Shift+O"}, {'D', true, false, false, L"Ctrl+D"}, {'D', true, true, false, L"Ctrl+Shift+D"},
        {VK_UP, true, true, false, L"Ctrl+Shift+Up"}, {VK_DOWN, true, true, false, L"Ctrl+Shift+Dn"}, {VK_OEM_2, true, false, false, L"Ctrl+/"},
        {'G', true, false, false, L"Ctrl+G"}, {VK_OEM_COMMA, true, false, false, L"Ctrl+,"}, {'F', true, false, false, L"Ctrl+F"}, {'H', true, false, false, L"Ctrl+H"}
    }
};
static inline bool matchCombo(const KeyCombo &kc, WPARAM w, bool ctrl, bool shift, bool alt)
{
    return kc.vk != 0 && (int)w == kc.vk && ctrl == kc.ctrl && shift == kc.shift && alt == kc.alt;
}

// ---------------------------------------------------------------------------
// Built-in Snippets (C/C++/Headers, Objective-C, GLSL, HLSL, Markdown, SVG)
// ---------------------------------------------------------------------------
enum SnipGroup : uint8_t { SNIP_CPP = 0, SNIP_OBJC = 1, SNIP_GLSL = 2, SNIP_HLSL = 3, SNIP_MD = 4, SNIP_SVG = 5, SNIP_CMAKE = 6 };
struct Snippet { const wchar_t *trigger; const wchar_t *desc; const wchar_t *tpl; uint8_t group = SNIP_CPP; };

static const std::vector<Snippet> &builtinSnippets()
{
    static const std::vector<Snippet> v = {
        {L"cpp", L"Basic C++ template", L"#include <iostream>\nusing namespace std;\n\nint main() {\n    |\n    return 0;\n}"},
        {L"main", L"main function", L"int main(int argc, char* argv[]) {\n    |\n    return 0;\n}"},
        {L"inc", L"#include <...>", L"#include <|>"},
        {L"incq", L"#include \"...\"", L"#include \"|.h\""},
        {L"def", L"#define macro", L"#define |"},
        {L"once", L"#pragma once", L"#pragma once"},
        {L"ifdef", L"include guard", L"#ifndef FILE_H\n#define FILE_H\n\n#endif // FILE_H"},
        {L"assert", L"runtime assert", L"assert(|);"},
        {L"sassert", L"compile-time assert", L"static_assert(|, \"msg\");"},
        {L"uns", L"using namespace std;", L"using namespace std;"},
        {L"alias", L"type alias", L"using | = int;"},
        {L"cin", L"cin >> |;", L"cin >> |;"},
        {L"cout", L"cout << |;", L"cout << |;"},
        {L"cendl", L"cout << | << endl;", L"cout << | << endl;"},
        {L"printf", L"printf with newline", L"printf(\"%|\\n\");"},
        {L"scanf", L"scanf %d into var", L"scanf(\"%d\", &|);"},
        {L"getline", L"read whole line", L"getline(cin, |);"},
        {L"fin", L"ifstream (<fstream>)", L"ifstream in(\"|\");"},
        {L"fout", L"ofstream (<fstream>)", L"ofstream out(\"|\");"},
        {L"fastio", L"speed up cin / cout", L"ios::sync_with_stdio(false);\ncin.tie(nullptr);"},
        {L"if", L"if statement", L"if (|) {\n    \n}"},
        {L"ifelse", L"if-else statement", L"if (|) {\n    \n} else {\n    \n}"},
        {L"elif", L"if-else if-else", L"if (|) {\n    \n} else if () {\n    \n} else {\n    \n}"},
        {L"for", L"for loop (i)", L"for (int i = 0; i < |; i++) {\n    \n}"},
        {L"forj", L"for loop (j)", L"for (int j = 0; j < |; j++) {\n    \n}"},
        {L"forr", L"range-based for", L"for (const auto& | : container) {\n    \n}"},
        {L"while", L"while loop", L"while (|) {\n    \n}"},
        {L"wtrue", L"while (true) loop", L"while (true) {\n    |\n}"},
        {L"dowhile", L"do-while loop", L"do {\n    |\n} while ();"},
        {L"switch", L"switch statement", L"switch (|) {\n    case :\n        break;\n    default:\n        break;\n}"},
        {L"func", L"void function", L"void |() {\n    \n}"},
        {L"lambda", L"capture-by-ref lambda", L"auto f = [&](|) {\n    \n};"},
        {L"ctor", L"constructor + init list", L"|()\n    : member()\n{\n}"},
        {L"dtor", L"destructor", L"~|() {\n    \n}"},
        {L"class", L"class definition", L"class | {\npublic:\n    \nprivate:\n    \n};"},
        {L"struct", L"struct definition", L"struct | {\n    \n};"},
        {L"inherit", L"class : public Base", L"class | : public Base {\npublic:\n    \n};"},
        {L"virtual", L"virtual method", L"virtual void |() {\n    \n}"},
        {L"purevirt", L"pure virtual = 0", L"virtual void |() = 0;"},
        {L"enum", L"enum class", L"enum class | {\n    \n};"},
        {L"union", L"union", L"union | {\n    \n};"},
        {L"namespace", L"namespace block", L"namespace | {\n\n}"},
        {L"tmpl", L"function template", L"template <typename T>\nvoid |() {\n    \n}"},
        {L"tcls", L"class template", L"template <typename T>\nclass | {\n    \n};"},
        {L"try", L"try-catch block", L"try {\n    |\n} catch (const std::exception& e) {\n    \n}"},
        {L"catch", L"catch exception", L"catch (const std::exception& |) {\n    \n}"},
        {L"catchall", L"catch anything", L"catch (...) {\n    \n}"},
        {L"throw", L"throw runtime_error", L"throw std::runtime_error(\"|\");"},
        {L"vec", L"std::vector", L"vector<|> "},
        {L"vint", L"vector<int>", L"vector<int> |;"},
        {L"arr", L"std::array", L"array<int, |> a;"},
        {L"map", L"map", L"map<int, int> |;"},
        {L"umap", L"unordered_map", L"unordered_map<int, int> |;"},
        {L"set", L"set", L"set<int> |;"},
        {L"uset", L"unordered_set", L"unordered_set<int> |;"},
        {L"stack", L"stack", L"stack<int> |;"},
        {L"queue", L"queue", L"queue<int> |;"},
        {L"deque", L"deque", L"deque<int> |;"},
        {L"list", L"list", L"list<int> |;"},
        {L"pair", L"pair", L"pair<int, int> |;"},
        {L"str", L"std::string", L"string |;"},
        {L"sort", L"sort a ascending", L"sort(a.begin(), a.end());"},
        {L"sortd", L"sort a descending", L"sort(a.rbegin(), a.rend());"},
        {L"rev", L"reverse a", L"reverse(a.begin(), a.end());"},
        {L"uniq", L"dedupe sorted a", L"a.erase(unique(a.begin(), a.end()), a.end());"},
        {L"lb", L"lower_bound index in a", L"lower_bound(a.begin(), a.end(), |) - a.begin();"},
        {L"accum", L"sum of a (<numeric>)", L"accumulate(a.begin(), a.end(), 0LL);"},
        {L"maxel", L"max element of a", L"*max_element(a.begin(), a.end());"},
        {L"minel", L"min element of a", L"*min_element(a.begin(), a.end());"},
        {L"itr", L"iterator to a.begin()", L"auto | = a.begin();"},
        {L"uptr", L"unique_ptr (<memory>)", L"std::unique_ptr<int> | = std::make_unique<int>();"},
        {L"sptr", L"shared_ptr (<memory>)", L"std::shared_ptr<int> | = std::make_shared<int>();"},
        {L"thread", L"std::thread (<thread>)", L"std::thread t([&]() {\n    |\n});\nt.join();"},
        {L"mutex", L"std::mutex (<mutex>)", L"std::mutex |;"},
        {L"lock", L"lock_guard on a mutex", L"std::lock_guard<std::mutex> lock(|);"},
        // C & Header (.c, .h, .hpp, .cxx)
        {L"hdr", L"Header file (#pragma once)", L"#pragma once\n\n|", SNIP_CPP},
        {L"guard", L"Classic #ifndef include guard", L"#ifndef |MY_HEADER_H\n#define MY_HEADER_H\n\n#ifdef __cplusplus\nextern \"C\" {\n#endif\n\n\n\n#ifdef __cplusplus\n}\n#endif\n\n#endif // MY_HEADER_H", SNIP_CPP},
        {L"externc", L"extern \"C\" block", L"#ifdef __cplusplus\nextern \"C\" {\n#endif\n|\n#ifdef __cplusplus\n}\n#endif", SNIP_CPP},
        {L"mainc", L"C main() template", L"#include <stdio.h>\n\nint main(int argc, char *argv[]) {\n    |\n    return 0;\n}", SNIP_CPP},
        {L"structc", L"typedef struct (C)", L"typedef struct | {\n    int value;\n} Name;", SNIP_CPP},
        {L"typedef", L"typedef alias", L"typedef | Name;", SNIP_CPP},
        {L"malloc", L"malloc with NULL check", L"void *| = malloc(size);\nif (!) {\n    return NULL;\n}", SNIP_CPP},
        {L"calloc", L"calloc zero-initialized array", L"int *| = (int *)calloc(count, sizeof(int));", SNIP_CPP},
        {L"fopen", L"fopen + fclose block", L"FILE *f = fopen(\"|\", \"r\");\nif (f) {\n    \n    fclose(f);\n}", SNIP_CPP},
        {L"fprintf", L"fprintf(stderr, ...)", L"fprintf(stderr, \"%|\\n\");", SNIP_CPP},
        {L"hpp", L"C++ header class skeleton", L"#pragma once\n\nclass | {\npublic:\n    \n    \nprivate:\n    \n};", SNIP_CPP},
        {L"cxx", L"Modern C++ source template", L"#include <iostream>\n\nint main() {\n    |\n    return 0;\n}", SNIP_CPP},
        // Objective-C (.m, .mm)
        {L"interface", L"@interface class decl", L"@interface | : NSObject\n\n@end", SNIP_OBJC},
        {L"impl", L"@implementation class", L"@implementation |\n\n@end", SNIP_OBJC},
        {L"proto", L"@protocol declaration", L"@protocol | <NSObject>\n\n@end", SNIP_OBJC},
        {L"prop", L"@property (strong, nonatomic)", L"@property (strong, nonatomic) | *name;", SNIP_OBJC},
        {L"propa", L"@property (assign, nonatomic)", L"@property (assign, nonatomic) | name;", SNIP_OBJC},
        {L"propw", L"@property (weak, nonatomic)", L"@property (weak, nonatomic) | *name;", SNIP_OBJC},
        {L"method", L"Instance method -(...)", L"- (void)| {\n    \n}", SNIP_OBJC},
        {L"cmethod", L"Class method +(...)", L"+ (instancetype)| {\n    \n}", SNIP_OBJC},
        {L"initm", L"- (instancetype)init", L"- (instancetype)init {\n    self = [super init];\n    if (self) {\n        |\n    }\n    return self;\n}", SNIP_OBJC},
        {L"dealloc", L"- (void)dealloc", L"- (void)dealloc {\n    |\n}", SNIP_OBJC},
        {L"pool", L"@autoreleasepool block", L"@autoreleasepool {\n    |\n}", SNIP_OBJC},
        {L"nslog", L"NSLog(@\"...\")", L"NSLog(@\"%|\");", SNIP_OBJC},
        {L"nsstr", L"NSString *s = @\"...\";", L"NSString *| = @\"\";", SNIP_OBJC},
        {L"nsarr", L"NSArray literal", L"NSArray *| = @[];", SNIP_OBJC},
        {L"nsdict", L"NSDictionary literal", L"NSDictionary *| = @{};", SNIP_OBJC},
        {L"import", L"#import \"Header.h\"", L"#import \"|.h\"", SNIP_OBJC},
        {L"importf", L"#import <Foundation/Foundation.h>", L"#import <Foundation/Foundation.h>\n|", SNIP_OBJC},
        {L"mainm", L"Objective-C main()", L"#import <Foundation/Foundation.h>\n\nint main(int argc, const char *argv[]) {\n    @autoreleasepool {\n        NSLog(@\"|\");\n    }\n    return 0;\n}", SNIP_OBJC},
        {L"tryobj", L"@try / @catch / @finally", L"@try {\n    |\n} @catch (NSException *ex) {\n    NSLog(@\"%@\", ex);\n} @finally {\n    \n}", SNIP_OBJC},
        {L"block", L"Obj-C block variable", L"void (^|)(void) = ^{\n    \n};", SNIP_OBJC},
        {L"sel", L"@selector(...)", L"@selector(|)", SNIP_OBJC},
        {L"each", L"Fast enumeration for-in", L"for (id | in array) {\n    \n}", SNIP_OBJC},
        // GLSL (.glsl, .vert, .frag, .geom, .comp)
        {L"glsl", L"#version 330 core header", L"#version 330 core\n|", SNIP_GLSL},
        {L"vert", L"GLSL vertex shader template", L"#version 330 core\n\nlayout (location = 0) in vec3 aPos;\nlayout (location = 1) in vec2 aUV;\n\nuniform mat4 uMVP;\nout vec2 vUV;\n\nvoid main() {\n    vUV = aUV;\n    gl_Position = uMVP * vec4(aPos, 1.0);\n    |\n}", SNIP_GLSL},
        {L"frag", L"GLSL fragment shader template", L"#version 330 core\n\nin vec2 vUV;\nout vec4 FragColor;\n\nuniform sampler2D uTex;\n\nvoid main() {\n    FragColor = texture(uTex, vUV);\n    |\n}", SNIP_GLSL},
        {L"comp", L"GLSL compute shader template", L"#version 430 core\nlayout (local_size_x = 8, local_size_y = 8, local_size_z = 1) in;\n\nvoid main() {\n    uvec3 id = gl_GlobalInvocationID;\n    |\n}", SNIP_GLSL},
        {L"layout", L"layout (location = N)", L"layout (location = |) in vec3 aPos;", SNIP_GLSL},
        {L"uniform", L"uniform declaration", L"uniform | uValue;", SNIP_GLSL},
        {L"ubo", L"Uniform buffer block", L"layout (std140, binding = 0) uniform | {\n    mat4 view;\n    mat4 proj;\n};", SNIP_GLSL},
        {L"vec2", L"vec2 variable", L"vec2 | = vec2(0.0);", SNIP_GLSL},
        {L"vec3", L"vec3 variable", L"vec3 | = vec3(0.0);", SNIP_GLSL},
        {L"vec4", L"vec4 variable", L"vec4 | = vec4(1.0);", SNIP_GLSL},
        {L"ivec2", L"ivec2 variable", L"ivec2 | = ivec2(0);", SNIP_GLSL},
        {L"mat3", L"mat3 identity", L"mat3 | = mat3(1.0);", SNIP_GLSL},
        {L"mat4", L"mat4 identity", L"mat4 | = mat4(1.0);", SNIP_GLSL},
        {L"samp2d", L"uniform sampler2D", L"uniform sampler2D |;", SNIP_GLSL},
        {L"sampcube", L"uniform samplerCube", L"uniform samplerCube |;", SNIP_GLSL},
        {L"main", L"GLSL main()", L"void main() {\n    |\n}", SNIP_GLSL},
        {L"struct", L"GLSL struct", L"struct | {\n    vec3 pos;\n};", SNIP_GLSL},
        {L"mix", L"mix(a, b, t)", L"mix(|, b, t)", SNIP_GLSL},
        {L"smooth", L"smoothstep(e0, e1, x)", L"smoothstep(0.0, 1.0, |)", SNIP_GLSL},
        {L"fresnel", L"Schlick Fresnel helper", L"vec3 fresnelSchlick(float cosTheta, vec3 F0) {\n    return F0 + (1.0 - F0) * pow(clamp(1.0 - cosTheta, 0.0, 1.0), 5.0);\n}|", SNIP_GLSL},
        {L"phong", L"Basic Blinn-Phong diffuse+spec", L"vec3 N = normalize(vNormal);\nvec3 L = normalize(uLightPos - vWorldPos);\nvec3 V = normalize(uViewPos - vWorldPos);\nvec3 H = normalize(L + V);\nfloat diff = max(dot(N, L), 0.0);\nfloat spec = pow(max(dot(N, H), 0.0), 32.0);\n|", SNIP_GLSL},
        // HLSL (.hlsl, .fx, .hlsli)
        {L"hlsl", L"HLSL VS+PS boilerplate", L"cbuffer FrameCB : register(b0) {\n    float4x4 uMVP;\n};\n\nstruct VSIn  { float3 pos : POSITION; float2 uv : TEXCOORD0; };\nstruct VSOut { float4 pos : SV_Position; float2 uv : TEXCOORD0; };\n\nVSOut VSMain(VSIn i) {\n    VSOut o;\n    o.pos = mul(uMVP, float4(i.pos, 1.0));\n    o.uv = i.uv;\n    return o;\n}\n\nfloat4 PSMain(VSOut i) : SV_Target {\n    |\n    return float4(i.uv, 1.0, 1.0);\n}", SNIP_HLSL},
        {L"vs", L"HLSL vertex shader", L"VSOut VSMain(VSIn input) {\n    VSOut o;\n    o.pos = mul(uMVP, float4(input.pos, 1.0));\n    |\n    return o;\n}", SNIP_HLSL},
        {L"ps", L"HLSL pixel shader", L"float4 PSMain(VSOut input) : SV_Target {\n    |\n    return float4(1.0, 1.0, 1.0, 1.0);\n}", SNIP_HLSL},
        {L"cs", L"HLSL compute shader", L"[numthreads(8, 8, 1)]\nvoid CSMain(uint3 id : SV_DispatchThreadID) {\n    |\n}", SNIP_HLSL},
        {L"cbuffer", L"cbuffer register(b0)", L"cbuffer | : register(b0) {\n    float4x4 mvp;\n};", SNIP_HLSL},
        {L"tex2d", L"Texture2D register(t0)", L"Texture2D | : register(t0);", SNIP_HLSL},
        {L"samp", L"SamplerState register(s0)", L"SamplerState | : register(s0);", SNIP_HLSL},
        {L"vsin", L"VSIn struct", L"struct VSIn {\n    float3 pos : POSITION;\n    float2 uv  : TEXCOORD0;\n};|", SNIP_HLSL},
        {L"vsout", L"VSOut struct", L"struct VSOut {\n    float4 pos : SV_Position;\n    float2 uv  : TEXCOORD0;\n};|", SNIP_HLSL},
        {L"float2", L"float2 variable", L"float2 | = float2(0.0, 0.0);", SNIP_HLSL},
        {L"float3", L"float3 variable", L"float3 | = float3(0.0, 0.0, 0.0);", SNIP_HLSL},
        {L"float4", L"float4 variable", L"float4 | = float4(1.0, 1.0, 1.0, 1.0);", SNIP_HLSL},
        {L"float4x4", L"float4x4 matrix", L"float4x4 |;", SNIP_HLSL},
        {L"mul", L"mul(mat, vec)", L"mul(|, float4(pos, 1.0))", SNIP_HLSL},
        {L"lerp", L"lerp(a, b, t)", L"lerp(|, b, t)", SNIP_HLSL},
        {L"sat", L"saturate(x)", L"saturate(|)", SNIP_HLSL},
        {L"struct", L"HLSL struct", L"struct | {\n    float3 pos;\n};", SNIP_HLSL},
        // Markdown (.md, .markdown)
        {L"h1", L"Heading 1", L"# |", SNIP_MD},
        {L"h2", L"Heading 2", L"## |", SNIP_MD},
        {L"h3", L"Heading 3", L"### |", SNIP_MD},
        {L"h4", L"Heading 4", L"#### |", SNIP_MD},
        {L"h5", L"Heading 5", L"##### |", SNIP_MD},
        {L"h6", L"Heading 6", L"###### |", SNIP_MD},
        {L"bold", L"Bold text **...**", L"**|**", SNIP_MD},
        {L"italic", L"Italic text *...*", L"*|*", SNIP_MD},
        {L"strike", L"Strikethrough ~~...~~", L"~~|~~", SNIP_MD},
        {L"code", L"Inline code `...`", L"`|`", SNIP_MD},
        {L"codeblk", L"Fenced code block", L"```|\n\n```", SNIP_MD},
        {L"cppblk", L"C++ fenced code block", L"```cpp\n|\n```", SNIP_MD},
        {L"jsblk", L"JS fenced code block", L"```js\n|\n```", SNIP_MD},
        {L"pyblk", L"Python fenced code block", L"```py\n|\n```", SNIP_MD},
        {L"shblk", L"Shell fenced code block", L"```sh\n|\n```", SNIP_MD},
        {L"link", L"Link [text](url)", L"[|text](https://example.com)", SNIP_MD},
        {L"img", L"Image ![alt](path)", L"![|alt](image.png)", SNIP_MD},
        {L"ul", L"Bullet list", L"- |\n- \n- ", SNIP_MD},
        {L"ol", L"Numbered list", L"1. |\n2. \n3. ", SNIP_MD},
        {L"task", L"Unchecked task item", L"- [ ] |", SNIP_MD},
        {L"taskx", L"Checked task item", L"- [x] |", SNIP_MD},
        {L"quote", L"Blockquote", L"> |", SNIP_MD},
        {L"table", L"Markdown table", L"| Column A | Column B |\n| :--- | :--- |\n| | | |\n| | |", SNIP_MD},
        {L"hr", L"Horizontal rule", L"---\n|", SNIP_MD},
        {L"details", L"Collapsible <details>", L"<details>\n<summary>|</summary>\n\nContent\n\n</details>", SNIP_MD},
        {L"badge", L"Shields.io badge", L"![|label](https://img.shields.io/badge/label-value-18181b?style=for-the-badge)", SNIP_MD},
        {L"note", L"GitHub NOTE callout", L"> [!NOTE]\n> |", SNIP_MD},
        {L"tip", L"GitHub TIP callout", L"> [!TIP]\n> |", SNIP_MD},
        {L"warn", L"GitHub WARNING callout", L"> [!WARNING]\n> |", SNIP_MD},
        {L"frontmatter", L"YAML frontmatter", L"---\ntitle: |\ndate: 2026-12-29\n---\n", SNIP_MD},
        {L"readme", L"Clean README template", L"# |Project Name\n\nShort description.\n\n## Features\n\n- Feature 1\n- Feature 2\n\n## Usage\n\n```sh\n./run\n```\n", SNIP_MD},
        // SVG (.svg)
        {L"svg", L"SVG document root", L"<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 256 256\" width=\"256\" height=\"256\">\n  |\n</svg>", SNIP_SVG},
        {L"svgview", L"SVG responsive viewBox", L"<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 100 100\">\n  |\n</svg>", SNIP_SVG},
        {L"rect", L"<rect> element", L"<rect x=\"|16\" y=\"16\" width=\"64\" height=\"64\" rx=\"8\" fill=\"#4f8cff\" />", SNIP_SVG},
        {L"rrect", L"Rounded card <rect>", L"<rect x=\"|8\" y=\"8\" width=\"240\" height=\"120\" rx=\"16\" fill=\"#1e1e2e\" stroke=\"#45475a\" stroke-width=\"2\" />", SNIP_SVG},
        {L"circle", L"<circle> element", L"<circle cx=\"|128\" cy=\"128\" r=\"48\" fill=\"#50fa7b\" />", SNIP_SVG},
        {L"ellipse", L"<ellipse> element", L"<ellipse cx=\"|128\" cy=\"128\" rx=\"64\" ry=\"36\" fill=\"#bd93f9\" />", SNIP_SVG},
        {L"line", L"<line> element", L"<line x1=\"|16\" y1=\"16\" x2=\"112\" y2=\"112\" stroke=\"currentColor\" stroke-width=\"4\" stroke-linecap=\"round\" />", SNIP_SVG},
        {L"polyline", L"<polyline> element", L"<polyline points=\"|16,80 48,32 80,64 112,24\" fill=\"none\" stroke=\"currentColor\" stroke-width=\"3\" />", SNIP_SVG},
        {L"polygon", L"<polygon> triangle", L"<polygon points=\"|64,16 112,104 16,104\" fill=\"#ffb86c\" />", SNIP_SVG},
        {L"path", L"<path> element", L"<path d=\"M |16 64 C 48 16, 80 112, 112 64\" fill=\"none\" stroke=\"currentColor\" stroke-width=\"4\" stroke-linecap=\"round\" />", SNIP_SVG},
        {L"text", L"<text> element", L"<text x=\"|128\" y=\"128\" font-size=\"24\" text-anchor=\"middle\" fill=\"currentColor\">Hello</text>", SNIP_SVG},
        {L"g", L"<g> transform group", L"<g transform=\"translate(|0, 0)\">\n  \n</g>", SNIP_SVG},
        {L"defs", L"<defs> block", L"<defs>\n  |\n</defs>", SNIP_SVG},
        {L"lingrad", L"<linearGradient> def", L"<linearGradient id=\"|grad\" x1=\"0%\" y1=\"0%\" x2=\"100%\" y2=\"100%\">\n  <stop offset=\"0%\" stop-color=\"#ff7edb\" />\n  <stop offset=\"100%\" stop-color=\"#36f9f6\" />\n</linearGradient>", SNIP_SVG},
        {L"radgrad", L"<radialGradient> def", L"<radialGradient id=\"|rgrad\" cx=\"50%\" cy=\"50%\" r=\"50%\">\n  <stop offset=\"0%\" stop-color=\"#ffffff\" />\n  <stop offset=\"100%\" stop-color=\"#1e1e2e\" />\n</radialGradient>", SNIP_SVG},
        {L"stop", L"Gradient <stop>", L"<stop offset=\"|50%\" stop-color=\"#ffffff\" stop-opacity=\"1\" />", SNIP_SVG},
        {L"clip", L"<clipPath> def", L"<clipPath id=\"|clip\">\n  <rect x=\"0\" y=\"0\" width=\"100\" height=\"100\" rx=\"12\" />\n</clipPath>", SNIP_SVG},
        {L"mask", L"<mask> def", L"<mask id=\"|m\">\n  <rect width=\"100%\" height=\"100%\" fill=\"white\" />\n</mask>", SNIP_SVG},
        {L"use", L"<use href=\"#...\" />", L"<use href=\"#|\" x=\"0\" y=\"0\" />", SNIP_SVG},
        {L"icon", L"24x24 stroke icon template", L"<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 24 24\" width=\"24\" height=\"24\" fill=\"none\" stroke=\"currentColor\" stroke-width=\"2\" stroke-linecap=\"round\" stroke-linejoin=\"round\">\n  |\n</svg>", SNIP_SVG},
        {L"card", L"Gradient SVG card sample", L"<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 320 180\" width=\"320\" height=\"180\">\n  <defs>\n    <linearGradient id=\"bg\" x1=\"0%\" y1=\"0%\" x2=\"100%\" y2=\"100%\">\n      <stop offset=\"0%\" stop-color=\"#2b2d42\" />\n      <stop offset=\"100%\" stop-color=\"#1a1b26\" />\n    </linearGradient>\n  </defs>\n  <rect x=\"8\" y=\"8\" width=\"304\" height=\"164\" rx=\"16\" fill=\"url(#bg)\" stroke=\"#414868\" stroke-width=\"2\" />\n  <circle cx=\"64\" cy=\"90\" r=\"28\" fill=\"#7aa2f7\" />\n  <text x=\"112\" y=\"96\" font-size=\"22\" fill=\"#c0caf5\">|CatPP SVG</text>\n</svg>", SNIP_SVG},
        {L"arrow", L"Simple arrow path", L"<path d=\"M |4 12 L 20 12 M 14 6 L 20 12 L 14 18\" fill=\"none\" stroke=\"currentColor\" stroke-width=\"2\" stroke-linecap=\"round\" stroke-linejoin=\"round\" />", SNIP_SVG},
        {L"star", L"5-point star polygon", L"<polygon points=\"|50,5 61,35 95,35 67,57 78,90 50,70 22,90 33,57 5,35 39,35\" fill=\"#fede5d\" />", SNIP_SVG},
        {L"check", L"Checkmark path", L"<path d=\"M |5 13 L 10 18 L 19 6\" fill=\"none\" stroke=\"#50fa7b\" stroke-width=\"2.5\" stroke-linecap=\"round\" stroke-linejoin=\"round\" />", SNIP_SVG},
        // OpenGL / GLAD / GLFW (C & C++)
        {L"gladinc", L"#include <glad/glad.h> (GLAD 1)", L"#include <glad/glad.h>\n#include <GLFW/glfw3.h>\n|", SNIP_CPP},
        {L"glad2inc", L"#include <glad/gl.h> (GLAD 2)", L"#include <glad/gl.h>\n#include <GLFW/glfw3.h>\n|", SNIP_CPP},
        {L"gladload", L"GLAD 1 loader check", L"if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {\n    std::cerr << \"Failed to initialize GLAD\\n\";\n    glfwTerminate();\n    return -1;\n}|", SNIP_CPP},
        {L"glad2load", L"GLAD 2 loader check", L"if (!gladLoadGL(glfwGetProcAddress)) {\n    std::cerr << \"Failed to initialize GLAD\\n\";\n    glfwTerminate();\n    return -1;\n}|", SNIP_CPP},
        {L"glfwinc", L"#include <GLFW/glfw3.h>", L"#include <GLFW/glfw3.h>\n|", SNIP_CPP},
        {L"glfwinit", L"GLFW init + OpenGL 3.3 Core hints", L"if (!glfwInit()) {\n    std::cerr << \"Failed to initialize GLFW\\n\";\n    return -1;\n}\nglfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, |3);\nglfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);\nglfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);", SNIP_CPP},
        {L"glfwwin", L"Create GLFW window + make current", L"GLFWwindow* window = glfwCreateWindow(|1280, 720, \"OpenGL Window\", nullptr, nullptr);\nif (!window) {\n    std::cerr << \"Failed to create GLFW window\\n\";\n    glfwTerminate();\n    return -1;\n}\nglfwMakeContextCurrent(window);\nglfwSwapInterval(1);", SNIP_CPP},
        {L"glfwloop", L"GLFW main render loop", L"while (!glfwWindowShouldClose(window)) {\n    glClearColor(0.08f, 0.09f, 0.11f, 1.0f);\n    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);\n    |\n    glfwSwapBuffers(window);\n    glfwPollEvents();\n}", SNIP_CPP},
        {L"glfwresize", L"GLFW framebuffer resize callback", L"void framebufferSizeCallback(GLFWwindow*, int width, int height) {\n    glViewport(0, 0, width, height);\n}|", SNIP_CPP},
        {L"glfwkey", L"GLFW key callback (Esc closes)", L"void keyCallback(GLFWwindow* window, int key, int, int action, int) {\n    if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS)\n        glfwSetWindowShouldClose(window, GLFW_TRUE);\n    |\n}", SNIP_CPP},
        {L"glfwmouse", L"GLFW cursor position callback", L"void cursorPosCallback(GLFWwindow*, double xpos, double ypos) {\n    |\n}", SNIP_CPP},
        {L"glfwscroll", L"GLFW scroll wheel callback", L"void scrollCallback(GLFWwindow*, double xoff, double yoff) {\n    |\n}", SNIP_CPP},
        {L"glfwcleanup", L"Destroy GLFW window & terminate", L"glfwDestroyWindow(window);\nglfwTerminate();|", SNIP_CPP},
        {L"glfwmain", L"Complete OpenGL 3.3 + GLFW + GLAD app", L"#include <glad/glad.h>\n#include <GLFW/glfw3.h>\n#include <iostream>\n\nstatic void framebufferSizeCallback(GLFWwindow*, int w, int h) { glViewport(0, 0, w, h); }\n\nint main() {\n    if (!glfwInit()) return -1;\n    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);\n    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);\n    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);\n    GLFWwindow* window = glfwCreateWindow(1280, 720, \"|App\", nullptr, nullptr);\n    if (!window) { glfwTerminate(); return -1; }\n    glfwMakeContextCurrent(window);\n    glfwSwapInterval(1);\n    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {\n        std::cerr << \"Failed to initialize GLAD\\n\";\n        glfwDestroyWindow(window);\n        glfwTerminate();\n        return -1;\n    }\n    glfwSetFramebufferSizeCallback(window, framebufferSizeCallback);\n    while (!glfwWindowShouldClose(window)) {\n        if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)\n            glfwSetWindowShouldClose(window, GLFW_TRUE);\n        glClearColor(0.08f, 0.09f, 0.12f, 1.0f);\n        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);\n        glfwSwapBuffers(window);\n        glfwPollEvents();\n    }\n    glfwDestroyWindow(window);\n    glfwTerminate();\n    return 0;\n}", SNIP_CPP},
        {L"glvao", L"Create VAO + VBO + attrib 0", L"GLuint vao = 0, vbo = 0;\nglGenVertexArrays(1, &vao);\nglGenBuffers(1, &vbo);\nglBindVertexArray(vao);\nglBindBuffer(GL_ARRAY_BUFFER, vbo);\nglBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);\nglVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);\nglEnableVertexAttribArray(0);\n|", SNIP_CPP},
        {L"glvbo", L"Create & upload VBO", L"GLuint vbo = 0;\nglGenBuffers(1, &vbo);\nglBindBuffer(GL_ARRAY_BUFFER, vbo);\nglBufferData(GL_ARRAY_BUFFER, sizeof(|vertices), vertices, GL_STATIC_DRAW);", SNIP_CPP},
        {L"glebo", L"Create & upload EBO index buffer", L"GLuint ebo = 0;\nglGenBuffers(1, &ebo);\nglBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);\nglBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(|indices), indices, GL_STATIC_DRAW);", SNIP_CPP},
        {L"glattrib", L"glVertexAttribPointer + enable", L"glVertexAttribPointer(|0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);\nglEnableVertexAttribArray(0);", SNIP_CPP},
        {L"glshader", L"Compile GLSL shader with log check", L"GLuint compileShader(GLenum type, const char* source) {\n    GLuint shader = glCreateShader(type);\n    glShaderSource(shader, 1, &source, nullptr);\n    glCompileShader(shader);\n    GLint success = 0;\n    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);\n    if (!success) {\n        char infoLog[512];\n        glGetShaderInfoLog(shader, sizeof(infoLog), nullptr, infoLog);\n        std::cerr << \"Shader compile error:\\n\" << infoLog << '\\n';\n        glDeleteShader(shader);\n        return 0;\n    }\n    return shader;\n}|", SNIP_CPP},
        {L"glprog", L"Link GLSL shader program with log", L"GLuint linkProgram(GLuint vs, GLuint fs) {\n    GLuint prog = glCreateProgram();\n    glAttachShader(prog, vs);\n    glAttachShader(prog, fs);\n    glLinkProgram(prog);\n    GLint success = 0;\n    glGetProgramiv(prog, GL_LINK_STATUS, &success);\n    if (!success) {\n        char infoLog[512];\n        glGetProgramInfoLog(prog, sizeof(infoLog), nullptr, infoLog);\n        std::cerr << \"Program link error:\\n\" << infoLog << '\\n';\n        glDeleteProgram(prog);\n        return 0;\n    }\n    return prog;\n}|", SNIP_CPP},
        {L"gltex2d", L"Create & configure 2D texture", L"GLuint tex = 0;\nglGenTextures(1, &tex);\nglBindTexture(GL_TEXTURE_2D, tex);\nglTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);\nglTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);\nglTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);\nglTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);\nglTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, |w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);\nglGenerateMipmap(GL_TEXTURE_2D);", SNIP_CPP},
        {L"glfbo", L"Create FBO + color tex + depth RBO", L"GLuint fbo = 0, colorTex = 0, rbo = 0;\nglGenFramebuffers(1, &fbo);\nglBindFramebuffer(GL_FRAMEBUFFER, fbo);\nglGenTextures(1, &colorTex);\nglBindTexture(GL_TEXTURE_2D, colorTex);\nglTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, |w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);\nglTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);\nglTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);\nglFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, colorTex, 0);\nglGenRenderbuffers(1, &rbo);\nglBindRenderbuffer(GL_RENDERBUFFER, rbo);\nglRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, w, h);\nglFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, rbo);\nif (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)\n    std::cerr << \"Framebuffer incomplete!\\n\";\nglBindFramebuffer(GL_FRAMEBUFFER, 0);", SNIP_CPP},
        {L"glclear", L"glClearColor + glClear", L"glClearColor(|0.1f, 0.1f, 0.12f, 1.0f);\nglClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);", SNIP_CPP},
        {L"gldraw", L"Bind VAO + glDrawArrays", L"glBindVertexArray(|vao);\nglDrawArrays(GL_TRIANGLES, 0, 3);", SNIP_CPP},
        {L"gldrawidx", L"Bind VAO + glDrawElements", L"glBindVertexArray(|vao);\nglDrawElements(GL_TRIANGLES, indexCount, GL_UNSIGNED_INT, 0);", SNIP_CPP},
        {L"glunif", L"Set mat4 uniform", L"glUniformMatrix4fv(glGetUniformLocation(program, \"|uMVP\"), 1, GL_FALSE, &mvp[0][0]);", SNIP_CPP},
        {L"glblend", L"Enable standard alpha blending", L"glEnable(GL_BLEND);\nglBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);|", SNIP_CPP},
        {L"gldepth", L"Enable depth test + backface cull", L"glEnable(GL_DEPTH_TEST);\nglEnable(GL_CULL_FACE);\nglCullFace(GL_BACK);|", SNIP_CPP},
        {L"glcb", L"OpenGL 4.3+ debug callback", L"void APIENTRY glDebugCb(GLenum, GLenum type, GLuint id, GLenum severity, GLsizei, const GLchar* msg, const void*) {\n    if (severity == GL_DEBUG_SEVERITY_NOTIFICATION) return;\n    std::cerr << \"[GL \" << id << \"] \" << msg << '\\n';\n}\n// glEnable(GL_DEBUG_OUTPUT); glDebugMessageCallback(glDebugCb, nullptr);|", SNIP_CPP},
        // GLSL extras
        {L"ssbo", L"Shader Storage Buffer Object", L"layout (std430, binding = 0) buffer | {\n    vec4 data[];\n};", SNIP_GLSL},
        {L"mvp", L"gl_Position = uMVP * vec4(aPos, 1.0)", L"gl_Position = uProj * uView * uModel * vec4(|aPos, 1.0);", SNIP_GLSL},
        {L"texel", L"Sample 2D texture", L"texture(|uTex, vUV)", SNIP_GLSL},
        {L"gamma", L"Linear to sRGB gamma correction", L"pow(max(|color, vec3(0.0)), vec3(1.0 / 2.2))", SNIP_GLSL},
        // CMake (CMakeLists.txt, .cmake, .cmake.in)
        {L"cmmin", L"cmake_minimum_required(VERSION 3.20)", L"cmake_minimum_required(VERSION |3.20)", SNIP_CMAKE},
        {L"cmproj", L"project(... LANGUAGES C CXX)", L"project(|app LANGUAGES C CXX)", SNIP_CMAKE},
        {L"cmcpp", L"C++20 + compile_commands.json", L"set(CMAKE_CXX_STANDARD |20)\nset(CMAKE_CXX_STANDARD_REQUIRED ON)\nset(CMAKE_EXPORT_COMPILE_COMMANDS ON)", SNIP_CMAKE},
        {L"cmexec", L"add_executable target", L"add_executable(|app\n    src/main.cpp\n)", SNIP_CMAKE},
        {L"cmlib", L"add_library STATIC", L"add_library(|mylib STATIC\n    src/lib.cpp\n)", SNIP_CMAKE},
        {L"cmopts", L"option(NAME desc OFF)", L"option(|ENABLE_FEATURE \"Enable feature\" OFF)", SNIP_CMAKE},
        {L"cmsubdir", L"add_subdirectory(...)", L"add_subdirectory(|third_party/lib)", SNIP_CMAKE},
        {L"cminc", L"target_include_directories PRIVATE", L"target_include_directories(|app PRIVATE\n    src\n)", SNIP_CMAKE},
        {L"cmlink", L"target_link_libraries PRIVATE", L"target_link_libraries(|app PRIVATE\n    glfw\n    opengl32\n)", SNIP_CMAKE},
        {L"cmdefs", L"target_compile_definitions PRIVATE", L"target_compile_definitions(|app PRIVATE\n    NOMINMAX\n)", SNIP_CMAKE},
        {L"cmflags", L"target_compile_options warnings", L"target_compile_options(|app PRIVATE -Wall -Wextra)", SNIP_CMAKE},
        {L"cmglfw", L"Vendored GLFW (skip docs/tests/examples)", L"set(GLFW_BUILD_DOCS OFF CACHE BOOL \"\" FORCE)\nset(GLFW_BUILD_TESTS OFF CACHE BOOL \"\" FORCE)\nset(GLFW_BUILD_EXAMPLES OFF CACHE BOOL \"\" FORCE)\nadd_subdirectory(|third_party/glfw)", SNIP_CMAKE},
        {L"cmglad", L"Auto-detect GLAD 1 / GLAD 2 source", L"if(EXISTS \"${CMAKE_CURRENT_SOURCE_DIR}/third_party/glad/src/gl.c\")\n    set(GLAD_SRC \"third_party/glad/src/gl.c\")\nelse()\n    set(GLAD_SRC \"third_party/glad/src/glad.c\")\nendif()\ntarget_sources(|app PRIVATE \"${GLAD_SRC}\")\ntarget_include_directories(app PRIVATE \"third_party/glad/include\")", SNIP_CMAKE},
        {L"cmgl", L"find_package(OpenGL) + link", L"find_package(OpenGL REQUIRED)\ntarget_link_libraries(|app PRIVATE OpenGL::GL)", SNIP_CMAKE},
        {L"cmfetch", L"FetchContent_Declare + MakeAvailable", L"include(FetchContent)\nFetchContent_Declare(\n    |glfw\n    GIT_REPOSITORY https://github.com/glfw/glfw.git\n    GIT_TAG 3.4\n)\nFetchContent_MakeAvailable(glfw)", SNIP_CMAKE},
        {L"cmcopy", L"Post-build copy shaders/assets to target dir", L"add_custom_command(TARGET |app POST_BUILD\n    COMMAND ${CMAKE_COMMAND} -E copy_directory\n        \"${CMAKE_CURRENT_SOURCE_DIR}/shaders\"\n        \"$<TARGET_FILE_DIR:app>/shaders\"\n)", SNIP_CMAKE},
        {L"cmcfg", L"configure_file(... @ONLY) for .in", L"configure_file(\n    \"${CMAKE_CURRENT_SOURCE_DIR}/|config.h.in\"\n    \"${CMAKE_CURRENT_BINARY_DIR}/config.h\"\n    @ONLY\n)", SNIP_CMAKE},
        {L"cmwin", L"Windows system libs (gdi32/user32/shell32)", L"if(WIN32)\n    target_link_libraries(|app PRIVATE opengl32 gdi32 user32 shell32)\nendif()", SNIP_CMAKE},
        {L"cmtest", L"enable_testing + add_test", L"enable_testing()\nadd_test(NAME |unit COMMAND app_tests)", SNIP_CMAKE},
        {L"cmopengl", L"Full OpenGL + GLFW + GLAD CMakeLists.txt", L"cmake_minimum_required(VERSION 3.20)\nproject(|app LANGUAGES C CXX)\n\nset(CMAKE_CXX_STANDARD 20)\nset(CMAKE_CXX_STANDARD_REQUIRED ON)\nset(CMAKE_EXPORT_COMPILE_COMMANDS ON)\n\nset(GLFW_BUILD_DOCS OFF CACHE BOOL \"\" FORCE)\nset(GLFW_BUILD_TESTS OFF CACHE BOOL \"\" FORCE)\nset(GLFW_BUILD_EXAMPLES OFF CACHE BOOL \"\" FORCE)\nadd_subdirectory(third_party/glfw)\n\nadd_executable(${PROJECT_NAME}\n    src/main.cpp\n    third_party/glad/src/glad.c\n)\ntarget_include_directories(${PROJECT_NAME} PRIVATE\n    third_party/glad/include\n)\nif(WIN32)\n    target_link_libraries(${PROJECT_NAME} PRIVATE glfw opengl32 gdi32 user32 shell32)\nelse()\n    find_package(OpenGL REQUIRED)\n    target_link_libraries(${PROJECT_NAME} PRIVATE glfw OpenGL::GL)\nendif()", SNIP_CMAKE},
        // Plain-English Beginner C++ Snippets
        {L"hello", L"Hello World program (beginner)", L"#include <iostream>\n\nint main() {\n    std::cout << \"|Hello, World!\\n\";\n    return 0;\n}", SNIP_CPP},
        {L"print", L"Print text with newline", L"std::cout << | << '\\n';", SNIP_CPP},
        {L"ask", L"Ask user & read input", L"std::cout << \"|Enter value: \";\nstd::cin >> value;", SNIP_CPP},
        {L"input", L"Read input into variable", L"std::cin >> |;", SNIP_CPP},
        {L"readstr", L"Read full line with spaces", L"std::string |line;\nstd::getline(std::cin, line);", SNIP_CPP},
        {L"num", L"Whole number variable (int)", L"int |x = 0;", SNIP_CPP},
        {L"dec", L"Decimal variable (double)", L"double |x = 0.0;", SNIP_CPP},
        {L"text", L"Text variable (string)", L"std::string |s = \"\";", SNIP_CPP},
        {L"flag", L"True/false variable (bool)", L"bool |ok = false;", SNIP_CPP},
        {L"yesno", L"Simple if / else choice", L"if (|) {\n    \n} else {\n    \n}", SNIP_CPP},
        {L"loop", L"Repeat N times", L"for (int i = 0; i < |10; i++) {\n    \n}", SNIP_CPP},
        {L"foreach", L"Go through every item", L"for (const auto& |item : items) {\n    \n}", SNIP_CPP},
        {L"wait", L"Pause for milliseconds", L"std::this_thread::sleep_for(std::chrono::milliseconds(|100));", SNIP_CPP},
        {L"timer", L"Measure elapsed time (ms)", L"auto t0 = std::chrono::steady_clock::now();\n|\nauto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();\nstd::cout << ms << \" ms\\n\";", SNIP_CPP},
        {L"rand", L"Random integer in [lo, hi]", L"std::mt19937 rng(std::random_device{}());\nstd::uniform_int_distribution<int> dist(|1, 100);\nint val = dist(rng);", SNIP_CPP},
        {L"readfile", L"Read text file line by line", L"std::ifstream in(\"|file.txt\");\nstd::string line;\nwhile (std::getline(in, line)) {\n    \n}", SNIP_CPP},
        {L"writefile", L"Write text to file", L"std::ofstream out(\"|file.txt\");\nout << \"hello\\n\";", SNIP_CPP},
        {L"split", L"Split string by space", L"std::istringstream iss(|text);\nstd::vector<std::string> parts;\nfor (std::string w; iss >> w;) parts.push_back(w);", SNIP_CPP},
        {L"swap", L"Swap two values", L"std::swap(|a, b);", SNIP_CPP},
        {L"clamp", L"Keep value in [lo, hi]", L"std::clamp(|x, lo, hi)", SNIP_CPP},
        {L"prime", L"Check if number is prime", L"bool isPrime(long long n) {\n    if (n < 2) return false;\n    for (long long i = 2; i * i <= n; i++)\n        if (n % i == 0) return false;\n    return true;\n}|", SNIP_CPP},
        {L"gcd", L"Greatest common divisor", L"std::gcd(|a, b)", SNIP_CPP},
        {L"lcm", L"Least common multiple", L"std::lcm(|a, b)", SNIP_CPP},
        {L"binary", L"Binary search in sorted vector", L"int lo = 0, hi = (int)a.size() - 1, idx = -1;\nwhile (lo <= hi) {\n    int mid = lo + (hi - lo) / 2;\n    if (a[mid] == |target) { idx = mid; break; }\n    if (a[mid] < target) lo = mid + 1; else hi = mid - 1;\n}", SNIP_CPP},
        {L"grid", L"2D grid (rows x cols)", L"std::vector<std::vector<int>> grid(|rows, std::vector<int>(cols, 0));", SNIP_CPP},
        {L"menu", L"Console choice menu loop", L"int choice = 0;\ndo {\n    std::cout << \"1. |Option A\\n0. Exit\\n> \";\n    std::cin >> choice;\n    switch (choice) {\n        case 1: break;\n    }\n} while (choice != 0);", SNIP_CPP},
        {L"vec3f", L"Lightweight 3D math Vec3 struct", L"struct Vec3 {\n    float x = 0, y = 0, z = 0;\n    Vec3 operator+(const Vec3& o) const { return {x + o.x, y + o.y, z + o.z}; }\n    Vec3 operator-(const Vec3& o) const { return {x - o.x, y - o.y, z - o.z}; }\n    Vec3 operator*(float s) const { return {x * s, y * s, z * s}; }\n    float dot(const Vec3& o) const { return x * o.x + y * o.y + z * o.z; }\n};|", SNIP_CPP},
        {L"window", L"Beginner OpenGL window (GLFW + GLAD)", L"#include <glad/glad.h>\n#include <GLFW/glfw3.h>\n#include <iostream>\n\nint main() {\n    if (!glfwInit()) return -1;\n    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);\n    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);\n    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);\n    GLFWwindow* w = glfwCreateWindow(1280, 720, \"|My Window\", nullptr, nullptr);\n    if (!w) { glfwTerminate(); return -1; }\n    glfwMakeContextCurrent(w);\n    glfwSwapInterval(1);\n    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) return -1;\n    while (!glfwWindowShouldClose(w)) {\n        if (glfwGetKey(w, GLFW_KEY_ESCAPE) == GLFW_PRESS) glfwSetWindowShouldClose(w, GLFW_TRUE);\n        glClearColor(0.09f, 0.10f, 0.14f, 1.0f);\n        glClear(GL_COLOR_BUFFER_BIT);\n        glfwSwapBuffers(w);\n        glfwPollEvents();\n    }\n    glfwDestroyWindow(w);\n    glfwTerminate();\n    return 0;\n}", SNIP_CPP},
        {L"triangle", L"Complete OpenGL 3.3 RGB triangle", L"#include <glad/glad.h>\n#include <GLFW/glfw3.h>\n#include <iostream>\n\nstatic const char* kVert = R\"(\n#version 330 core\nlayout (location = 0) in vec3 aPos;\nlayout (location = 1) in vec3 aColor;\nout vec3 vColor;\nvoid main() {\n    vColor = aColor;\n    gl_Position = vec4(aPos, 1.0);\n}\n)\";\nstatic const char* kFrag = R\"(\n#version 330 core\nin vec3 vColor;\nout vec4 FragColor;\nvoid main() {\n    FragColor = vec4(vColor, 1.0);\n}\n)\";\n\nstatic GLuint compile(GLenum type, const char* src) {\n    GLuint s = glCreateShader(type);\n    glShaderSource(s, 1, &src, nullptr);\n    glCompileShader(s);\n    return s;\n}\nint main() {\n    if (!glfwInit()) return -1;\n    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);\n    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);\n    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);\n    GLFWwindow* w = glfwCreateWindow(1024, 640, \"|Triangle\", nullptr, nullptr);\n    if (!w) { glfwTerminate(); return -1; }\n    glfwMakeContextCurrent(w);\n    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) return -1;\n    GLuint vs = compile(GL_VERTEX_SHADER, kVert), fs = compile(GL_FRAGMENT_SHADER, kFrag);\n    GLuint prog = glCreateProgram();\n    glAttachShader(prog, vs); glAttachShader(prog, fs); glLinkProgram(prog);\n    glDeleteShader(vs); glDeleteShader(fs);\n    float verts[] = {\n        -0.6f, -0.5f, 0.0f,  1.0f, 0.2f, 0.3f,\n         0.6f, -0.5f, 0.0f,  0.2f, 0.9f, 0.4f,\n         0.0f,  0.6f, 0.0f,  0.2f, 0.5f, 1.0f\n    };\n    GLuint vao = 0, vbo = 0;\n    glGenVertexArrays(1, &vao); glGenBuffers(1, &vbo);\n    glBindVertexArray(vao); glBindBuffer(GL_ARRAY_BUFFER, vbo);\n    glBufferData(GL_ARRAY_BUFFER, sizeof(verts), verts, GL_STATIC_DRAW);\n    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);\n    glEnableVertexAttribArray(0);\n    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(3 * sizeof(float)));\n    glEnableVertexAttribArray(1);\n    while (!glfwWindowShouldClose(w)) {\n        if (glfwGetKey(w, GLFW_KEY_ESCAPE) == GLFW_PRESS) glfwSetWindowShouldClose(w, GLFW_TRUE);\n        glClearColor(0.08f, 0.09f, 0.12f, 1.0f);\n        glClear(GL_COLOR_BUFFER_BIT);\n        glUseProgram(prog); glBindVertexArray(vao); glDrawArrays(GL_TRIANGLES, 0, 3);\n        glfwSwapBuffers(w); glfwPollEvents();\n    }\n    glDeleteVertexArrays(1, &vao); glDeleteBuffers(1, &vbo); glDeleteProgram(prog);\n    glfwDestroyWindow(w); glfwTerminate();\n    return 0;\n}", SNIP_CPP},
        {L"shaderfile", L"Load GLSL shader file to string", L"std::string loadText(const char* path) {\n    std::ifstream f(path);\n    return std::string((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());\n}|", SNIP_CPP},
        {L"fps", L"Delta time & FPS counter", L"double lastT = glfwGetTime(), fpsT = lastT; int frames = 0;\n// inside loop:\ndouble now = glfwGetTime(), dt = now - lastT; lastT = now; frames++;\nif (now - fpsT >= 1.0) { std::cout << frames << \" FPS\\n\"; frames = 0; fpsT = now; }|", SNIP_CPP},
        // Plain-English GLSL Snippets
        {L"circle", L"Smooth SDF circle", L"float d = length(vUV - 0.5) - |0.25;\nfloat alpha = smoothstep(0.01, -0.01, d);", SNIP_GLSL},
        {L"box", L"2D SDF rounded box", L"vec2 q = abs(vUV - 0.5) - vec2(|0.3, 0.2);\nfloat d = length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - 0.04;", SNIP_GLSL},
        {L"gradient", L"Smooth 2-color gradient", L"vec3 col = mix(vec3(0.1, 0.2, 0.6), vec3(1.0, 0.4, 0.5), |vUV.y);", SNIP_GLSL},
        {L"uv", L"Normalized screen UV", L"vec2 uv = gl_FragCoord.xy / |uResolution;", SNIP_GLSL},
        {L"time", L"uniform float uTime", L"uniform float uTime;|", SNIP_GLSL},
        {L"res", L"uniform vec2 uResolution", L"uniform vec2 uResolution;|", SNIP_GLSL},
        {L"wave", L"Animated sine wave", L"float w = 0.5 + 0.5 * sin(|uTime * 2.0 + vUV.x * 6.28318);", SNIP_GLSL},
        {L"color", L"RGB vec3 color", L"vec3 |col = vec3(1.0, 0.5, 0.2);", SNIP_GLSL},
        // Plain-English CMake Snippets
        {L"app", L"Simple C++20 CMakeLists.txt", L"cmake_minimum_required(VERSION 3.20)\nproject(|my_app LANGUAGES CXX)\n\nset(CMAKE_CXX_STANDARD 20)\nset(CMAKE_CXX_STANDARD_REQUIRED ON)\nset(CMAKE_EXPORT_COMPILE_COMMANDS ON)\n\nfile(GLOB_RECURSE SRC CONFIGURE_DEPENDS src/*.cpp)\nadd_executable(${PROJECT_NAME} ${SRC})\ntarget_include_directories(${PROJECT_NAME} PRIVATE include src)", SNIP_CMAKE},
        {L"game", L"OpenGL game CMakeLists.txt + shaders", L"cmake_minimum_required(VERSION 3.20)\nproject(|my_game LANGUAGES C CXX)\n\nset(CMAKE_CXX_STANDARD 20)\nset(CMAKE_CXX_STANDARD_REQUIRED ON)\nset(CMAKE_EXPORT_COMPILE_COMMANDS ON)\n\nset(GLFW_BUILD_DOCS OFF CACHE BOOL \"\" FORCE)\nset(GLFW_BUILD_TESTS OFF CACHE BOOL \"\" FORCE)\nset(GLFW_BUILD_EXAMPLES OFF CACHE BOOL \"\" FORCE)\nadd_subdirectory(third_party/glfw)\n\nfile(GLOB_RECURSE SRC CONFIGURE_DEPENDS src/*.cpp src/*.c)\nadd_executable(${PROJECT_NAME} ${SRC} third_party/glad/src/glad.c)\ntarget_include_directories(${PROJECT_NAME} PRIVATE include src third_party/glad/include)\ntarget_link_libraries(${PROJECT_NAME} PRIVATE glfw opengl32 gdi32 user32 shell32)", SNIP_CMAKE},
        {L"headers", L"Add include/ header folder", L"target_include_directories(${PROJECT_NAME} PRIVATE |include)", SNIP_CMAKE},
        {L"sources", L"Auto-find src/*.cpp files", L"file(GLOB_RECURSE SRC CONFIGURE_DEPENDS |src/*.cpp)", SNIP_CMAKE},
        {L"assets", L"Copy assets/ next to executable", L"add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD\n    COMMAND ${CMAKE_COMMAND} -E copy_directory\n        \"${CMAKE_CURRENT_SOURCE_DIR}/|assets\"\n        \"$<TARGET_FILE_DIR:${PROJECT_NAME}>/assets\")", SNIP_CMAKE},
        {L"shaders", L"Copy shaders/ next to executable", L"add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD\n    COMMAND ${CMAKE_COMMAND} -E copy_directory\n        \"${CMAKE_CURRENT_SOURCE_DIR}/|shaders\"\n        \"$<TARGET_FILE_DIR:${PROJECT_NAME}>/shaders\")", SNIP_CMAKE},
        {L"warnings", L"Enable compiler warnings", L"target_compile_options(${PROJECT_NAME} PRIVATE -Wall -Wextra|)", SNIP_CMAKE},
        {L"release", L"Default to Release build", L"if(NOT CMAKE_BUILD_TYPE)\n    set(CMAKE_BUILD_TYPE Release CACHE STRING \"Build type\" FORCE)\nendif()|", SNIP_CMAKE}
    };
    return v;
}

