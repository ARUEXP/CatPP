// CatPP v2 - From-scratch unified Win32 C++ editor
// Step 1: Single-canvas editor (line numbers + code drawn in the exact same
// loop, font, HDC, and baseline - zero RichEdit, zero separate gutter window).

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#ifndef UNICODE
#define UNICODE
#endif
#include <windows.h>
#include <windowsx.h>
#include <dwmapi.h>
#include <gdiplus.h>
#include <shellapi.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cwctype>
#include <deque>
#include <fstream>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include <mmsystem.h>
#pragma comment(lib, "winmm.lib")
#pragma comment(lib, "gdiplus.lib")
#pragma comment(lib, "dwmapi.lib")

using namespace Gdiplus;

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
static inline Color sbThumbColor(bool hot, bool lightSurface = false)
{
    bool lt = lightSurface || isLightTheme();
    return lt ? Color(hot ? 140 : 68, 0, 0, 0) : Color(hot ? 145 : 64, 255, 255, 255);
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
static std::wstring findCompiler()
{
    std::wstring dir = exeDir();
    std::wstring cands[] = {
        dir + L"\\mingw64\\bin\\g++.exe",
        dir + L"\\compiler\\mingw64\\bin\\g++.exe",
        dir + L"\\compiler\\bin\\g++.exe",
        dir + L"\\g++.exe",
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
    int haloUiPct = 100;    // 0..200
    int keymap = 0;         // 0=CatPP .. 7=Brackets
    int expSide = 0;        // 0=left, 1=right
    int expW = 240;         // logical px
    int secDock = 0;        // 0=bottom, 1=top, 2=left, 3=right
    int secH = 210;         // logical px (top/bottom)
    int secW = 340;         // logical px (left/right)
    std::wstring compiler;  // empty = auto (MinGW g++.exe), supports relative like ./mingw64/bin/g++.exe
    std::wstring compFlags; // empty = default (-O2, compiler default C++ standard)
    std::wstring termShell; // empty = auto (pwsh -> powershell -> cmd -> gitbash -> msys2)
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
static int gSetSliderDrag = 0; // 0=none, 31=ui glow
static RECT gSliderRc[1]{};
static int gSetDrop = 0;            // 0=none, 1=theme dropdown, 2=keymap dropdown
static int gSetDropHover = -1;
static int gThemeSubGroup = -1;     // THEME_GROUPS index whose variant submenu is open
static int gThemeSubHover = -1;
static int gThemePreviewBackup = -1;
static RECT gSetDropBtnRc[2]{};     // 0=Theme, 1=Keymap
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
    uint64_t ver = 0;
    bool wordWrap = false, lineHl = false, indentGuides = false, bracketMatch = false;
    bool haloMode = false, haloNoise = false, isBin = false, isImg = false, flcSrc = false, docPrev = false, findOpen = false;
    void *prevImg = NULL;
    int panX = 0, panY = 0, zoomI = 0, mdScroll = 0;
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
               ancR == o.ancR && ancC == o.ancC && flcType == o.flcType && fsz == o.fsz && ver == o.ver &&
               wordWrap == o.wordWrap && lineHl == o.lineHl && indentGuides == o.indentGuides &&
               bracketMatch == o.bracketMatch && haloMode == o.haloMode && haloNoise == o.haloNoise &&
               isBin == o.isBin && isImg == o.isImg && flcSrc == o.flcSrc && docPrev == o.docPrev && findOpen == o.findOpen &&
               prevImg == o.prevImg && panX == o.panX && panY == o.panY && zoomI == o.zoomI && mdScroll == o.mdScroll &&
               path == o.path && findQ == o.findQ;
    }
};
static EdCacheKey gEdCacheKey;
static bool gEdCacheValid = false;
static RECT gPickRc{}, gPickListRc{}, gPickPathRc{}, gPickFileRc{};
static std::vector<std::pair<RECT, int>> gPickHits; // 1=Open/Save, 2=Cancel, 100+i=quick, 200+i=breadcrumb
static std::vector<std::wstring> gPickQuickPaths, gPickCrumbPaths;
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
static std::wstring findCMake()
{
    std::wstring dir = exeDir();
    std::vector<std::wstring> cands = {
        dir + L"\\cmake.exe",
        L"C:\\msys64\\mingw64\\bin\\cmake.exe",
        L"C:\\msys64\\ucrt64\\bin\\cmake.exe",
        L"C:\\Program Files\\CMake\\bin\\cmake.exe",
        L"C:\\mingw64\\bin\\cmake.exe",
    };
    return findFirstExisting(cands, L"cmake.exe");
}
static std::wstring findNinja(const std::wstring &cmakeDir)
{
    std::vector<std::wstring> cands;
    if (!cmakeDir.empty()) cands.push_back(cmakeDir + L"\\ninja.exe");
    cands.push_back(L"C:\\msys64\\mingw64\\bin\\ninja.exe");
    cands.push_back(L"C:\\msys64\\ucrt64\\bin\\ninja.exe");
    return findFirstExisting(cands, L"ninja.exe");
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
static std::wstring fileExtLower(const std::wstring &p);
static std::wstring resolveCompilerPath(const std::wstring &configured);
static bool writeUtf8Atomic(const std::wstring &path, const std::string &u);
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
static bool isCatppManagedCmake(const std::wstring &cmakePath)
{
    std::ifstream in(cmakePath.c_str(), std::ios::binary);
    if (!in) return false;
    std::string head(256, '\0');
    in.read(&head[0], (std::streamsize)head.size());
    head.resize((size_t)in.gcount());
    return head.find("# catpp-managed") != std::string::npos;
}
static bool syncAutoCMake(const std::wstring &root, bool forceCreate, std::wstring &outMsg, const std::wstring &compilerOverride = L"")
{
    if (root.empty() || !dirExistsW(root)) { outMsg = L"Open a project folder first."; return false; }
    std::wstring cmPath = joinPath(root, L"CMakeLists.txt");
    bool exists = fileExists(cmPath);
    if (exists && !isCatppManagedCmake(cmPath))
    { outMsg = L"CMakeLists.txt is manually managed (no '# catpp-managed' header). Left untouched."; return false; }
    if (!exists && !forceCreate) return false;

    // Preserve user's chosen C++ standard if regenerating a managed file
    std::string cxxStd = "20";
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

    std::wstring projName = root;
    size_t sl = projName.find_last_of(L"\\/");
    if (sl != std::wstring::npos) projName = projName.substr(sl + 1);
    std::string pName;
    for (wchar_t c : projName) pName.push_back((iswalnum(c) || c == L'_' || c == L'-') ? (char)c : '_');
    if (pName.empty() || (!isalpha((unsigned char)pName[0]) && pName[0] != '_')) pName = "app";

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
        else if (!sysGlfw)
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

    std::vector<std::string> libs;
    if (needGlfw) libs.push_back((glfwHasCmake || fetchGlfw) ? "glfw" : "glfw3");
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
static std::wstring buildAutoGlArgs(const std::wstring &srcPath, const std::wstring &cwd, const std::wstring &compDir, std::wstring &outSummary)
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
    if (!gExpRoot.empty() && _wcsicmp(gExpRoot.c_str(), cwd.c_str()) != 0) roots.push_back(gExpRoot);
    auto safeArgPath = [](std::wstring p) {
        if (p.size() == 3 && p[1] == L':' && p[2] == L'\\') p[2] = L'/';
        return p;
    };
    auto addIncDeep = [&](const wchar_t *relHeader) {
        for (const auto &rt : roots)
        {
            std::wstring found = findSubdirWithFile(rt, relHeader, 5);
            if (!found.empty()) { args += L" -I\"" + safeArgPath(found) + L"\""; return; }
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
                if (!found.empty()) { args += L" \"" + safeArgPath(joinPath(found, cName)) + L"\""; sum += cName; sum += L" "; foundC = true; break; }
            }
            if (!foundC && needGlad1 && !needGlad2)
            {
                std::wstring found = findSubdirWithFile(rt, cName, 5);
                if (!found.empty()) { args += L" \"" + safeArgPath(joinPath(found, cName)) + L"\""; sum += cName; sum += L" "; foundC = true; }
            }
        }
    }
    std::wstring libDir = joinPath(dirOfPath(compDir), L"lib");
    if (needGlfw && (fileExists(joinPath(libDir, L"libglfw3.a")) || fileExists(joinPath(libDir, L"libglfw3dll.a"))))
    { args += L" -lglfw3"; sum += L"-lglfw3 "; }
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
struct RunJob { std::wstring srcPath, exePath, compiler, compFlags, cwd, cmakeExe, cmakeRoot; uint64_t gen; bool tempSrc = false, isCmake = false, autoSyncCmake = false; };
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
    if (job->isCmake)
    {
        if (job->cmakeExe.empty() || !fileExists(job->cmakeExe))
        {
            push("cmake.exe not found. Run install.bat to install/repair CMake.\n");
            finish(1); return 0;
        }
        if (job->autoSyncCmake && !isStale())
        {
            std::wstring syncMsg;
            if (syncAutoCMake(job->cmakeRoot, false, syncMsg, job->compiler) && !syncMsg.empty())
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
        std::wstring cmakeArgRoot = job->cmakeRoot;
        if (cmakeArgRoot.size() == 3 && cmakeArgRoot[1] == L':' && cmakeArgRoot[2] == L'\\') cmakeArgRoot[2] = L'/';
        std::wstring cfg = L"\"" + job->cmakeExe + L"\" -S \"" + cmakeArgRoot + L"\" -B \"" + buildDir + L"\"";
        // Preserve existing generator when CMakeCache.txt already exists to prevent mismatch errors.
        if (!hasCache)
        {
            if (!ninja.empty()) cfg += L" -G Ninja";
            else if (fileExists(compDir + L"\\mingw32-make.exe")) cfg += L" -G \"MinGW Makefiles\"";
            std::wstring cc = joinPath(compDir, L"gcc.exe");
            if (!compDir.empty() && fileExists(cc))
                cfg += L" -DCMAKE_C_COMPILER=\"" + cc + L"\"";
            if (!job->compiler.empty() && fileExists(job->compiler))
                cfg += L" -DCMAKE_CXX_COMPILER=\"" + job->compiler + L"\"";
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
        std::wstring bld = L"\"" + job->cmakeExe + L"\" --build \"" + buildDir + L"\" --parallel";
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
        std::wstring glSummary;
        std::wstring glArgs = buildAutoGlArgs(job->srcPath, job->cwd, compDir, glSummary);
        if (!glSummary.empty()) push("[opengl auto-link: " + utf8(glSummary) + "]\n");
        std::wstring cCmd = L"\"" + job->compiler + L"\" " + flags + L" \"" + job->srcPath + L"\"" + glArgs + L" -o \"" + job->exePath + L"\"";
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
    std::wstring rCmd = L"\"" + runExe + L"\"";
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
static void clearExpSel() { gExpSelSet.clear(); gExpSelIdx = -1; gExpAnchorPath.clear(); }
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
    gExpRoot = d;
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
static void syncInCursor(int owner, const std::wstring &buf, bool toEnd);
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
static void openPicker(bool folder, bool save = false);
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
    wchar_t prof[MAX_PATH] = {};
    if (GetEnvironmentVariableW(L"USERPROFILE", prof, MAX_PATH) > 0)
    {
        std::wstring hp = prof;
        pushIfDir(hp);
        pushIfDir(hp + L"\\Documents");
        pushIfDir(hp + L"\\Downloads");
        pushIfDir(hp + L"\\Desktop");
    }
    pushIfDir(L"C:\\");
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
        << "haloUiPct=" << gSet.haloUiPct << "\n"
        << "keymap=" << gSet.keymap << "\n"
        << "expSide=" << gSet.expSide << "\n"
        << "expW=" << gSet.expW << "\n"
        << "secDock=" << gSet.secDock << "\n"
        << "secH=" << gSet.secH << "\n"
        << "secW=" << gSet.secW << "\n"
        << "compiler=" << toUtf8(gSet.compiler) << "\n"
        << "compFlags=" << toUtf8(gSet.compFlags) << "\n"
        << "shell=" << toUtf8(gSet.termShell) << "\n"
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
        else if (validInt && k == "haloUiPct" && iv >= 0 && iv <= 200) gSet.haloUiPct = iv;
        else if (validInt && k == "expSide" && (iv == 0 || iv == 1)) gSet.expSide = iv;
        else if (validInt && k == "expW" && iv >= 140 && iv <= 480) gSet.expW = iv;
        else if (validInt && k == "secDock" && iv >= 0 && iv <= 3) gSet.secDock = iv;
        else if (validInt && k == "secH" && iv >= 90 && iv <= 520) gSet.secH = iv;
        else if (validInt && k == "secW" && iv >= 180 && iv <= 720) gSet.secW = iv;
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
    SetDCBrushColor(dc, fill);
    SetDCPenColor(dc, border == CLR_INVALID ? fill : border);
    HGDIOBJ ob = SelectObject(dc, GetStockObject(DC_BRUSH));
    HGDIOBJ op = SelectObject(dc, GetStockObject(DC_PEN));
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
static HFONT gFontCode = NULL, gFontBold = NULL, gFontUI = NULL, gFontTiny = NULL;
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
            if (gInSelAll) { buf.clear(); gInCursor = 0; gInSelAll = false; }
            buf.insert((size_t)gInCursor, clip);
            gInCursor += (int)clip.size();
            outChanged = true;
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
    }
    return false;
}
static bool anyTextInputActive()
{
    return gFindOpen || gGotoOpen || gQuickOpen || gExpPromptMode != 0 ||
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
    uint8_t rawLang = 0;
    uint8_t rawSvg = 0;
    uint8_t rawInBlock = 0;
    int16_t rawDelimId = -1; // -1=none, >=0 index into Editor::rawDelims (0 = "")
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
    static std::wstring nm, ext;
    nm = toLowerW(name);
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
        gVisValid = false;
        gEdVer++;
        gLastRecoveryVer = gEdVer;
        gRecoveredNotice = true;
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
    bool dirty = false, isBinary = false, isImage = false, isCpp = false, flcSource = false, docPreview = false;
    Lang lang = LANG_PLAIN;
    int flcType = 0;
    long long fileSizeBytes = 0;
    ULONGLONG diskMtime = 0;
};
static std::vector<BufSlot> gBufCache;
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
    s.undo = ed.undo; s.redo = ed.redo; s.dirty = ed.dirty;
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
    ed.undo = std::move(s.undo); ed.redo = std::move(s.redo); ed.dirty = s.dirty;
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
        if (restoreFromCache(p)) return;
    }
    std::ifstream in(p.c_str(), std::ios::binary | std::ios::ate);
    if (!in) return;
    long long fsz = (long long)in.tellg();
    if (fsz < 0) return;
    if (!cacheCurrent && !confirmDiscardChanges()) return;
    in.seekg(0, std::ios::beg);
    ed.path = p;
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
    return {work.left, work.top + edPad(), work.right, work.bottom};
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
    return sW = sz.cx + dpx(24);
}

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

static void rebuildFonts()
{
    if (gFontCode) DeleteObject(gFontCode);
    if (gFontBold) DeleteObject(gFontBold);
    if (gFontUI) DeleteObject(gFontUI);
    if (gFontTiny) DeleteObject(gFontTiny);
    int h = -MulDiv(gFontPt, gDpi, 72);
    gFontCode = CreateFontW(h, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                            OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                            FIXED_PITCH, L"Google Sans Code");
    gFontBold = CreateFontW(h, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                            OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                            FIXED_PITCH, L"Google Sans Code");
    gFontUI = CreateFontW(-MulDiv(10, gDpi, 72), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                          OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                          DEFAULT_PITCH, L"Google Sans Code");
    gFontTiny = CreateFontW(-MulDiv(8, gDpi, 72), 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                            OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                            DEFAULT_PITCH, L"Google Sans Code");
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
            std::wstring &first = ed.lines[ed.cur.row];
            std::wstring tail = first.substr(ed.cur.col);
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

static bool findMatchingBracket(Pos from, Pos &outA, Pos &outB)
{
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
        int depth = 0;
        Pos q = p;
        for (int steps = 0; steps < 20000; steps++)
        {
            wchar_t c = ed.lines[q.row][q.col];
            if (c == ch) depth++;
            else if (c == match && --depth == 0) { outA = p; outB = q; return true; }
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
    if (!usesCBlockComments(ed.lang)) return;
    if (ed.blockCacheValid && ed.lexAt.size() == ed.lines.size()) return;
    ed.lexAt.assign(ed.lines.size(), LineLexState{});
    ed.rawDelims.clear();
    ed.rawDelims.push_back(L"");
    ed.rawOpenLang.assign(ed.lines.size(), 255);
    LineLexState st{};
    bool allowRaw = (ed.lang == LANG_CPP || ed.lang == LANG_OBJC);
    for (size_t r = 0; r < ed.lines.size(); r++)
    {
        ed.lexAt[r] = st;
        const std::wstring &ln = ed.lines[r];
        size_t i = 0;
        auto scanRawComments = [&](size_t a, size_t b) {
            if (!usesCBlockComments((Lang)st.rawLang)) return;
            wchar_t rs = 0;
            for (size_t q = a; q < b; q++)
            {
                if (rs) { if (ln[q] == L'\\' && q + 1 < b) q++; else if (ln[q] == rs) rs = 0; continue; }
                if (!st.rawInBlock && (ln[q] == L'"' || ln[q] == L'\'')) { rs = ln[q]; continue; }
                if (q + 1 >= b) break;
                if (!st.rawInBlock && st.rawLang != LANG_CSS && ln[q] == L'/' && ln[q + 1] == L'/') break;
                if (!st.rawInBlock && ln[q] == L'/' && ln[q + 1] == L'*') { st.rawInBlock = 1; q++; }
                else if (st.rawInBlock && ln[q] == L'*' && ln[q + 1] == L'/') { st.rawInBlock = 0; q++; }
            }
        };
        if (st.rawDelimId >= 0)
        {
            const std::wstring &dm = rawDelimStr(st.rawDelimId);
            size_t endR = findRawStringEnd(ln, 0, dm);
            if (endR == std::wstring::npos) { scanRawComments(0, ln.size()); continue; }
            i = endR + 1 + dm.size() + 1;
            st.rawDelimId = -1; st.rawLang = 0; st.rawSvg = 0; st.rawInBlock = 0;
        }
        wchar_t inStr = 0;
        for (; i < ln.size(); i++)
        {
            if (inStr)
            {
                if (ln[i] == L'\\' && i + 1 < ln.size()) { i++; continue; }
                if (ln[i] == inStr) inStr = 0;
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
                            scanRawComments(bs, ln.size());
                        }
                        break;
                    }
                    i = endR + 1 + dm.size();
                    continue;
                }
            }
            if (!st.inBlock && ln[i] == L'\'' && i > 0 && i + 1 < ln.size() && iswalnum(ln[i - 1]) && iswalnum(ln[i + 1])) continue;
            if (!st.inBlock && (ln[i] == L'"' || ln[i] == L'\'')) { inStr = ln[i]; continue; }
            if (i + 1 >= ln.size()) break;
            if (ed.lang != LANG_CSS && !st.inBlock && ln[i] == L'/' && ln[i + 1] == L'/') break;
            if (!st.inBlock && ln[i] == L'/' && ln[i + 1] == L'*') { st.inBlock = 1; i++; }
            else if (st.inBlock && ln[i] == L'*' && ln[i + 1] == L'/') { st.inBlock = 0; i++; }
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
static void updateAutocomplete()
{
    int grp = activeSnipGroup();
    if (grp < 0) { ed.acOpen = false; ed.acList.clear(); return; }
    std::wstring w = wordBeforeCursor();
    ed.acList.clear();
    if (w.empty()) { ed.acOpen = false; return; }
    std::wstring lo = toLowerW(w);
    for (const auto &s : builtinSnippets())
    {
        if (s.group != grp && !(grp == SNIP_OBJC && s.group == SNIP_CPP)) continue;
        std::wstring_view tr(s.trigger);
        if (tr.size() >= lo.size() && tr.substr(0, lo.size()) == lo)
            ed.acList.push_back(&s);
    }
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
static void openPicker(bool folder, bool save)
{
    gPickFolder = folder; gPickSave = save; gPickOpen = true; gPickPathEdit = false; gPickFileEdit = false;
    gPickSaveDone = false; gPickSaveResult.clear();
    gSettingsOpen = false; gShortcutsOpen = false; gQuickOpen = false; gMenuOpen = -1; gCtxOpen = 0; gFindOpen = false; gReplaceOpen = false; gGotoOpen = false;
    std::wstring start = (save && !ed.path.empty()) ? parentDirOf(ed.path) : (!gExpRoot.empty() ? gExpRoot : L"");
    if (start.empty() && !ed.path.empty()) start = parentDirOf(ed.path);
    if (start.empty())
    {
        wchar_t prof[MAX_PATH] = {};
        if (GetEnvironmentVariableW(L"USERPROFILE", prof, MAX_PATH) > 0)
            start = std::wstring(prof) + L"\\Documents";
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
static void closePicker()
{
    gPickOpen = false; gPickPathEdit = false; gPickFileEdit = false; gPickSave = false;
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
        closePicker();
        openFolderRoot(target);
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
static bool saveFile(bool forceAs)
{
    if (ed.isBinary) return false;
    std::wstring p = ed.path;
    if (p.empty() || forceAs)
    {
        if (!pickSavePath(p)) return false;
    }
    long long savedBytes = 0;
    if (!writeLinesAtomic(p, ed.lines, &savedBytes))
    { showAppModal(L"Could not save file.", L"CatPP", MB_OK | MB_ICONERROR); return false; }
    int dupSlot = findBufSlot(p);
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
static void undoStep()
{
    if (ed.isBinary || ed.undo.empty()) return;
    ed.redo.push_back({ed.lines, ed.cur, ed.anc, ed.dirty});
    auto s = std::move(ed.undo.back()); ed.undo.pop_back();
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
    std::vector<int> decisions(gBufCache.size(), 0); // 1=save, 2=discard
    for (size_t i = 0; i < gBufCache.size(); i++)
    {
        const auto &s = gBufCache[i];
        if (!s.dirty || s.isBinary) continue;
        size_t sl = s.path.find_last_of(L"\\/");
        std::wstring nm = (sl == std::wstring::npos) ? s.path : s.path.substr(sl + 1);
        int r = showAppModal(L"Save changes to " + nm + L"?", L"CatPP", MB_YESNOCANCEL | MB_ICONWARNING);
        if (r == IDYES) decisions[i] = 1;
        else if (r == IDNO) decisions[i] = 2;
        else return false;
    }
    if (saveActive && !saveFile(false)) return false;
    for (size_t i = 0; i < gBufCache.size(); i++)
    {
        if (decisions[i] != 1) continue;
        auto &s = gBufCache[i];
        if (s.path.empty())
        {
            saveActiveToCache();
            if (!restoreFromCache(s.path) || !saveFile(false)) return false;
        }
        else
        {
            long long nBytes = 0;
            if (!writeLinesAtomic(s.path, s.lines, &nBytes))
            { showAppModal(L"Could not save " + s.path + L".", L"CatPP", MB_OK | MB_ICONERROR); return false; }
            s.fileSizeBytes = nBytes; s.diskMtime = fileMtime(s.path); s.dirty = false;
        }
    }
    if (discardActive) { ed.dirty = false; ed.acOpen = false; ed.acList.clear(); }
    for (size_t i = 0; i < gBufCache.size() && i < decisions.size(); i++)
        if (decisions[i] == 2) gBufCache[i].dirty = false;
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
static void startRun()
{
    if (ed.isBinary) return;
    if (!saveAllDirtyBuffers()) return;
    stopRun();
    gSecOpen = true; gSecTab = 0; gSecFocus = 1;
    gOutLines.clear(); gOutInput.clear(); gOutScroll = 0; gOutScrollAnim = 0.0; gOutAutoScroll = true; gOutFollowBottom = true; gOutSel = {};
    if (gPipeCSInit) { EnterCriticalSection(&gPipeCS); gOutPending.clear(); gOutTruncNoted = false; LeaveCriticalSection(&gPipeCS); }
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
    RunJob *job = new RunJob{srcPath, exePath, gCompilerPath, gSet.compFlags, cwd, cmakeExe, cmakeRoot, gen, tempSrc, isCmake, autoSyncCmake};
    HANDLE ht = CreateThread(NULL, 0, runWorkerProc, job, 0, NULL);
    if (ht) CloseHandle(ht);
    else
    {
        if (tempSrc) DeleteFileW(srcPath.c_str());
        delete job;
        if (gPipeCSInit) { EnterCriticalSection(&gPipeCS); if (gRunGen == gen) gRunning = false; LeaveCriticalSection(&gPipeCS); }
        else gRunning = false;
    }
    InvalidateRect(hMain, NULL, FALSE);
}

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
static void drawScriptLine(HDC dc, std::wstring_view ln, int x0, int y, const ThemeColors &t, int clipLeft, int clipRight, Lang lang)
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
            while (k < n && ln[k] != L'<' && ln[k] != L'@' && ln[k] != L'&') k++;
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
            if (iswalpha(c) || c == L'_')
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
static void drawHighlightedLine(HDC dc, std::wstring_view ln, int x0, int y, const ThemeColors &t, bool &inBlockComment, int clipLeft, int clipRight, Lang lang = LANG_CPP, LineLexState *ioRaw = NULL, int rawRow = -1, int rowTopPx = -1)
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
    auto emitRawSpan = [&](size_t a, size_t b, Lang rLang, bool &ioRawBlk) {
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
            if (bx1 > bx0) fillRectFast(dc, RECT{bx0, by0, bx1, by1}, blendRgb(t.bgEditor, t.string, 0.065f));
            ThemeColors rt = makeRawCodeTheme(t);
            std::wstring_view sub = ln.substr(a, b - a);
            if (usesCBlockComments(rLang)) drawHighlightedLine(dc, sub, x, y, rt, ioRawBlk, clipLeft, clipRight, rLang);
            else drawScriptLine(dc, sub, x, y, rt, clipLeft, clipRight, rLang);
        }
        x += segW;
    };

    if (ioRaw && ioRaw->rawDelimId >= 0)
    {
        const std::wstring &dm = rawDelimStr(ioRaw->rawDelimId);
        size_t endR = findRawStringEnd(ln, 0, dm);
        bool rBlk = (ioRaw->rawInBlock != 0);
        if (endR == std::wstring::npos) { emitRawSpan(0, n, (Lang)ioRaw->rawLang, rBlk); return; }
        emitRawSpan(0, endR, (Lang)ioRaw->rawLang, rBlk);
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
                if (endR == std::wstring_view::npos)
                {
                    emitRawSpan(bs, n, rl, rBlk);
                    return;
                }
                emitRawSpan(bs, endR, rl, rBlk);
                size_t closeEnd = endR + 1 + dm.size() + 1;
                emit(endR, closeEnd, t.string);
                i = closeEnd;
                continue;
            }
        }
        if (lang != LANG_OBJC && lang != LANG_CSS && c == L'@' && rawRow >= 0 && fileExtLower(ed.path) == L"in")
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
        if (iswalpha(c) || c == L'_')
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
        if (wcschr(L"+-*/%=!<>&|^~?:;,.(){}[]", c))
        {
            emit(i, i + 1, t.op);
            i++;
            continue;
        }
        emit(i, i + 1, t.text);
        i++;
    }
}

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
                    for (const auto &cl : b.lines)
                    {
                        if (cy + gLineH >= top && cy <= bot)
                        {
                            if (fl == LANG_PLAIN) { SetTextColor(dc, t.text); TextOutW(dc, x0 + dpx(14), cy + gTextPadY, cl.c_str(), (int)cl.size()); }
                            else if (usesCBlockComments(fl)) drawHighlightedLine(dc, cl, x0 + dpx(14), cy + gTextPadY, t, inBlk, x0 + dpx(10), x0 + contentW - dpx(10), fl);
                            else drawScriptLine(dc, cl, x0 + dpx(14), cy + gTextPadY, t, x0 + dpx(10), x0 + contentW - dpx(10), fl);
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
    gMdTotalH = renderPass(false);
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
        Graphics sg(dc); sg.SetSmoothingMode(SmoothingModeAntiAlias);
        GraphicsPath gp; addRoundRectPath(gp, (float)sbX, (float)thY, (float)sbW, (float)thH, (float)(sbW / 2.0f));
        SolidBrush sb(sbThumbColor(gSbHover == 3 || gMdSbDrag, isLightEditor()));
        sg.FillPath(&sb, &gp);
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

// ---------------------------------------------------------------------------
// Unified single-pass Paint (line numbers + code in the EXACT same loop!)
// ---------------------------------------------------------------------------
static void ensureBackbuffer(HDC ref, int w, int h)
{
    if (gBackDC && w == gBackW && h == gBackH) return;
    if (gBackDC) { DeleteDC(gBackDC); gBackDC = NULL; } // release selection before deleting the bitmap
    if (gBackBmp) { DeleteObject(gBackBmp); gBackBmp = NULL; }
    gBackDC = CreateCompatibleDC(ref);
    BITMAPINFO bi{};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = -h; // top-down
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    void *bits = NULL;
    gBackBmp = CreateDIBSection(ref, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
    gBackBits = (uint32_t *)bits;
    if (!gBackDC || !gBackBmp || !gBackBits)
    {
        if (gBackDC) { DeleteDC(gBackDC); gBackDC = NULL; }
        if (gBackBmp) { DeleteObject(gBackBmp); gBackBmp = NULL; }
        gBackBits = NULL; gBackW = gBackH = 0;
        return;
    }
    SelectObject(gBackDC, gBackBmp);
    gBackW = w;
    gBackH = h;
}

static void boxBlurRGB(const std::vector<float> &src, std::vector<float> &tmp, std::vector<float> &dst, int w, int h, int rad)
{
    if (w <= 0 || h <= 0 || rad <= 0) { dst = src; return; }
    float inv = 1.0f / (float)(rad * 2 + 1);
    int w3 = w * 3;
    // Horizontal running-sum pass (branchless interior for auto-vectorization)
    for (int y = 0; y < h; y++)
    {
        const float *srow = src.data() + (size_t)y * w3;
        float *trow = tmp.data() + (size_t)y * w3;
        float sr = 0, sg = 0, sb = 0;
        for (int k = -rad; k <= rad; k++)
        {
            int cx = k < 0 ? 0 : (k >= w ? w - 1 : k);
            sr += srow[cx * 3]; sg += srow[cx * 3 + 1]; sb += srow[cx * 3 + 2];
        }
        int midEnd = w - rad - 1;
        if (midEnd <= rad)
        {
            for (int x = 0; x < w; x++)
            {
                trow[x * 3] = sr * inv; trow[x * 3 + 1] = sg * inv; trow[x * 3 + 2] = sb * inv;
                int ox = x - rad < 0 ? 0 : x - rad, ix = x + rad + 1 >= w ? w - 1 : x + rad + 1;
                sr += srow[ix * 3] - srow[ox * 3];
                sg += srow[ix * 3 + 1] - srow[ox * 3 + 1];
                sb += srow[ix * 3 + 2] - srow[ox * 3 + 2];
            }
        }
        else
        {
            for (int x = 0; x < rad; x++)
            {
                trow[x * 3] = sr * inv; trow[x * 3 + 1] = sg * inv; trow[x * 3 + 2] = sb * inv;
                int ix = x + rad + 1;
                sr += srow[ix * 3] - srow[0];
                sg += srow[ix * 3 + 1] - srow[1];
                sb += srow[ix * 3 + 2] - srow[2];
            }
            for (int x = rad; x < midEnd; x++)
            {
                trow[x * 3] = sr * inv; trow[x * 3 + 1] = sg * inv; trow[x * 3 + 2] = sb * inv;
                int ox = (x - rad) * 3, ix = (x + rad + 1) * 3;
                sr += srow[ix] - srow[ox];
                sg += srow[ix + 1] - srow[ox + 1];
                sb += srow[ix + 2] - srow[ox + 2];
            }
            int last3 = (w - 1) * 3;
            for (int x = midEnd; x < w; x++)
            {
                trow[x * 3] = sr * inv; trow[x * 3 + 1] = sg * inv; trow[x * 3 + 2] = sb * inv;
                int ox = (x - rad) * 3;
                sr += srow[last3] - srow[ox];
                sg += srow[last3 + 1] - srow[ox + 1];
                sb += srow[last3 + 2] - srow[ox + 2];
            }
        }
    }
    // Vertical running-sum pass in row-major order (colSum stays in L1 cache!)
    static std::vector<float> colSum;
    colSum.assign((size_t)w3, 0.0f);
    for (int k = -rad; k <= rad; k++)
    {
        int cy = k < 0 ? 0 : (k >= h ? h - 1 : k);
        const float *tr = tmp.data() + (size_t)cy * w3;
        for (int i = 0; i < w3; i++) colSum[i] += tr[i];
    }
    for (int y = 0; y < h; y++)
    {
        float *dr = dst.data() + (size_t)y * w3;
        for (int i = 0; i < w3; i++) dr[i] = colSum[i] * inv;
        int oy = y - rad < 0 ? 0 : y - rad, iy = y + rad + 1 >= h ? h - 1 : y + rad + 1;
        const float *orow = tmp.data() + (size_t)oy * w3;
        const float *irow = tmp.data() + (size_t)iy * w3;
        for (int i = 0; i < w3; i++) colSum[i] += irow[i] - orow[i];
    }
}

// Blur only bright icon/text pixels inside seedRc over uniform bg (no outer box halo)
static void applyInkHalo(const RECT &seedRc, COLORREF bg, int pad, float gain)
{
    if ((!gSet.haloMode && !isSynthwaveTheme()) || isLightTheme() || gSet.haloUiPct <= 0 || !gBackBits || gBackW <= 0 || gBackH <= 0) return;
    GdiFlush();
    if (pad < 0) pad = dpx(11);
    int sx0 = std::max(0, (int)seedRc.left), sy0 = std::max(0, (int)seedRc.top);
    int sx1 = std::min(gBackW, (int)seedRc.right), sy1 = std::min(gBackH, (int)seedRc.bottom);
    if (sx1 <= sx0 || sy1 <= sy0) return;
    int px0 = std::max(0, sx0 - pad), py0 = std::max(0, sy0 - pad);
    int px1 = std::min(gBackW, sx1 + pad), py1 = std::min(gBackH, sy1 + pad);
    int pw = px1 - px0, ph = py1 - py0;
    if (pw <= 1 || ph <= 1) return;

    int br = GetRValue(bg), bgG = GetGValue(bg), bb = GetBValue(bg);
    static std::vector<float> seed, tmp, in1, in2, out1, out2;
    size_t cnt = (size_t)pw * ph * 3;
    seed.assign(cnt, 0.0f);
    bool anySeed = false;
    for (int y = sy0; y < sy1; y++)
    {
        uint32_t *row = gBackBits + (size_t)y * gBackW;
        size_t dy = (size_t)(y - py0) * pw;
        for (int x = sx0; x < sx1; x++)
        {
            uint32_t px = row[x];
            int dr = (int)((px >> 16) & 0xFF) - br; if (dr < 0) dr = 0;
            int dg = (int)((px >> 8) & 0xFF) - bgG; if (dg < 0) dg = 0;
            int db = (int)(px & 0xFF) - bb;          if (db < 0) db = 0;
            if (dr + dg + db < 24) continue;
            size_t oi = (dy + (x - px0)) * 3;
            seed[oi] = (float)dr; seed[oi + 1] = (float)dg; seed[oi + 2] = (float)db;
            anySeed = true;
        }
    }
    if (!anySeed) return;
    tmp.resize(cnt); in1.resize(cnt); in2.resize(cnt); out1.resize(cnt); out2.resize(cnt);
    int r1 = std::max(1, dpx(2)), r2 = std::max(2, dpx(4));
    boxBlurRGB(seed, tmp, in1, pw, ph, r1);
    boxBlurRGB(in1, tmp, in2, pw, ph, r1);
    boxBlurRGB(seed, tmp, out1, pw, ph, r2);
    boxBlurRGB(out1, tmp, out2, pw, ph, r2);
    float uiScale = gSet.haloUiPct / 100.0f;
    float kIn = 0.34f * gain * uiScale, kOut = 0.38f * gain * uiScale;
    for (int y = py0; y < py1; y++)
    {
        uint32_t *row = gBackBits + (size_t)y * gBackW;
        size_t dy = (size_t)(y - py0) * pw;
        for (int x = px0; x < px1; x++)
        {
            size_t oi = (dy + (x - px0)) * 3;
            float gr = in2[oi] * kIn + out2[oi] * kOut;
            float gg = in2[oi + 1] * kIn + out2[oi + 1] * kOut;
            float gb = in2[oi + 2] * kIn + out2[oi + 2] * kOut;
            if (gr < 0.6f && gg < 0.6f && gb < 0.6f) { row[x] |= 0xFF000000u; continue; }
            uint32_t px = row[x];
            int r = (int)((px >> 16) & 0xFF) + (int)gr; if (r > 255) r = 255;
            int g = (int)((px >> 8) & 0xFF) + (int)gg;  if (g > 255) g = 255;
            int b = (int)(px & 0xFF) + (int)gb;         if (b > 255) b = 255;
            row[x] = 0xFF000000u | (r << 16) | (g << 8) | b;
        }
    }
}

static int8_t gNoiseTile[256 * 256];
static bool gNoiseTileInit = false;
static void ensureNoiseTile()
{
    if (gNoiseTileInit) return;
    uint32_t rng = 0xC47BB202u;
    auto nxt = [&]() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return (int)(rng & 0xFF); };
    for (int i = 0; i < 256 * 256; i++)
        gNoiseTile[i] = (int8_t)(((nxt() + nxt()) >> 1) - 128);
    gNoiseTileInit = true;
}
static void applyNoiseRect(const RECT &rc, int rad = 0, int scrollOffY = 0)
{
    if (!gSet.haloNoise || !gBackBits || gBackW <= 0 || gBackH <= 0) return;
    ensureNoiseTile();
    GdiFlush();
    int x0 = std::max(0, (int)rc.left), y0 = std::max(0, (int)rc.top);
    int x1 = std::min(gBackW, (int)rc.right), y1 = std::min(gBackH, (int)rc.bottom);
    if (x1 <= x0 || y1 <= y0) return;
    int amp = isLightTheme() ? 5 : ((gThemeIdx == 0 || gThemeIdx == 3 || isSynthwaveTheme()) ? 11 : 8);
    int r = std::max(0, rad), r2 = r * r;
    for (int y = y0; y < y1; y++)
    {
        uint32_t *row = gBackBits + (size_t)y * gBackW;
        int ny = ((y + scrollOffY) & 255) << 8;
        int dy = (r > 0 && y < rc.top + r) ? (rc.top + r - y) : ((r > 0 && y >= rc.bottom - r) ? (y - (rc.bottom - r - 1)) : 0);
        for (int x = x0; x < x1; x++)
        {
            if (dy > 0)
            {
                int dx = (x < rc.left + r) ? (rc.left + r - x) : ((x >= rc.right - r) ? (x - (rc.right - r - 1)) : 0);
                if (dx > 0 && dx * dx + dy * dy > r2) continue;
            }
            int n = ((int)gNoiseTile[ny | (x & 255)] * amp) >> 7;
            if (!n) { row[x] |= 0xFF000000u; continue; }
            uint32_t px = row[x];
            int cr = (int)((px >> 16) & 0xFF) + n; if ((unsigned)cr > 255u) cr = cr < 0 ? 0 : 255;
            int cg = (int)((px >> 8) & 0xFF) + n;  if ((unsigned)cg > 255u) cg = cg < 0 ? 0 : 255;
            int cb = (int)(px & 0xFF) + n;         if ((unsigned)cb > 255u) cb = cb < 0 ? 0 : 255;
            if (cr == 13 && cg == 11 && cb == 12) cr = 14;
            row[x] = 0xFF000000u | (cr << 16) | (cg << 8) | cb;
        }
    }
}

static void applyHaloPass(uint32_t *bits, int bw, int bh, int x0, int y0, int x1, int y1, const ThemeColors &t, int scrollOffY = 0)
{
    if (!bits) return;
    x0 = std::max(0, x0); y0 = std::max(0, y0);
    x1 = std::min(bw, x1); y1 = std::min(bh, y1);
    if (x1 <= x0 || y1 <= y0) return;

    // 1. Quarter-res (4x4) token extraction + branchless row-major blur -> fixed-point uint16 grid
    int gw = (x1 - x0 + 3) / 4, gh = (y1 - y0 + 3) / 4;
    static std::vector<uint16_t> combI;
    bool synth = isSynthwaveTheme();
    bool doHalo = ((synth || (gSet.haloMode && !isLightEditor())) && gw > 2 && gh > 2);
    if (doHalo)
    {
        static std::vector<float> seed, tmp, inner1, inner2, outer1, outer2;
        size_t cnt = (size_t)gw * gh * 3;
        seed.assign(cnt, 0.0f);
        bool anySeed = false;
        int bgLum = std::max((int)GetRValue(t.bgEditor), std::max((int)GetGValue(t.bgEditor), (int)GetBValue(t.bgEditor)));
        bool darkFilm = (gThemeIdx == 0 || gThemeIdx == 3 || synth);
        int lumGate = bgLum + (synth ? 80 : (darkFilm ? 110 : 122));
        int satGate = synth ? 24 : 36;
        int cR = GetRValue(t.comment), cG = GetGValue(t.comment), cB = GetBValue(t.comment);
        for (int hy = 0; hy < gh; hy++)
        {
            int sy0 = y0 + hy * 4, sy1 = std::min(y1, sy0 + 4);
            for (int hx = 0; hx < gw; hx++)
            {
                int sx0 = x0 + hx * 4, sx1 = std::min(x1, sx0 + 4);
                float ar = 0, ag = 0, ab = 0;
                for (int sy = sy0; sy < sy1; sy++)
                {
                    uint32_t *row = bits + (size_t)sy * bw;
                    for (int sx = sx0; sx < sx1; sx++)
                    {
                        uint32_t px = row[sx];
                        int r = (px >> 16) & 0xFF, g = (px >> 8) & 0xFF, b = px & 0xFF;
                        int mx = r > g ? (r > b ? r : b) : (g > b ? g : b);
                        if (mx <= lumGate) continue;
                        int mn = r < g ? (r < b ? r : b) : (g < b ? g : b);
                        int sat = mx - mn;
                        if (sat > satGate)
                        {
                            int dr = r - cR, dg = g - cG, db = b - cB;
                            if (dr * dr + dg * dg + db * db < 2800) continue;
                            float wgt = sat >= (satGate + 68) ? 1.0f : (float)(sat - satGate) * (1.0f / 68.0f);
                            ar += r * wgt; ag += g * wgt; ab += b * wgt;
                        }
                    }
                }
                if (ar + ag + ab > 0.0f)
                {
                    size_t oi = ((size_t)hy * gw + hx) * 3;
                    seed[oi] = ar * 0.0625f; seed[oi + 1] = ag * 0.0625f; seed[oi + 2] = ab * 0.0625f;
                    anySeed = true;
                }
            }
        }
        if (!anySeed) doHalo = false;
        else
        {
            tmp.resize(cnt); inner1.resize(cnt); inner2.resize(cnt); outer1.resize(cnt); outer2.resize(cnt); combI.resize(cnt);
            boxBlurRGB(seed, tmp, inner1, gw, gh, 2);
            boxBlurRGB(inner1, tmp, inner2, gw, gh, 2);
            boxBlurRGB(seed, tmp, outer1, gw, gh, 5);
            boxBlurRGB(outer1, tmp, outer2, gw, gh, 5);
            float codeScale = synth ? 0.65f : 0.50f;
            float kIn = (synth ? 1.25f : (darkFilm ? 1.15f : 0.90f)) * codeScale * 16.0f;
            float kOut = (synth ? 1.45f : (darkFilm ? 1.25f : 0.95f)) * codeScale * 16.0f;
            for (size_t i = 0; i < cnt; i++)
            {
                float v = inner2[i] * kIn + outer2[i] * kOut;
                combI[i] = (uint16_t)(v <= 0.0f ? 0 : (v >= 4080.0f ? 4080 : (int)v));
            }
        }
    }

    // 2. Cached matte film grain tile (256x256, zero flicker)
    if (gSet.haloNoise) ensureNoiseTile();
    if (!doHalo && !gSet.haloNoise) return;
    int amp = isLightEditor() ? 5 : ((gThemeIdx == 0 || gThemeIdx == 3 || synth) ? 11 : 8);
    bool doNoise = gSet.haloNoise;

    // 3. Single merged read-modify-write sweep (integer fixed-point 4x4 bilinear, zero floats!)
    for (int y = y0; y < y1; y++)
    {
        int ry = y - y0;
        uint32_t *row = bits + (size_t)y * bw;
        int ny = ((y + scrollOffY) & 255) << 8;
        if (!doHalo)
        {
            for (int x = x0; x < x1; x++)
            {
                int n = ((int)gNoiseTile[ny | (x & 255)] * amp) >> 7;
                if (!n) { row[x] |= 0xFF000000u; continue; }
                uint32_t px = row[x];
                int r = (int)((px >> 16) & 0xFF) + n; if ((unsigned)r > 255u) r = r < 0 ? 0 : 255;
                int g = (int)((px >> 8) & 0xFF) + n;  if ((unsigned)g > 255u) g = g < 0 ? 0 : 255;
                int b = (int)(px & 0xFF) + n;         if ((unsigned)b > 255u) b = b < 0 ? 0 : 255;
                if (r == 13 && g == 11 && b == 12) r = 14; // Avoid Windows PrintWindow/DWM colorkey RGB(13,11,12).
                row[x] = 0xFF000000u | (r << 16) | (g << 8) | b;
            }
            continue;
        }
        int yA = ry >> 2;
        int yB = (yA + 1 < gh) ? yA + 1 : yA;
        int wy1 = ry & 3, wy0 = 4 - wy1;
        const uint16_t *rA = combI.data() + (size_t)yA * gw * 3;
        const uint16_t *rB = combI.data() + (size_t)yB * gw * 3;
        for (int x = x0; x < x1; x++)
        {
            int rx = x - x0;
            int xA = rx >> 2;
            int xB = (xA + 1 < gw) ? xA + 1 : xA;
            int wx1 = rx & 3, wx0 = 4 - wx1;
            int w00 = wx0 * wy0, w10 = wx1 * wy0, w01 = wx0 * wy1, w11 = wx1 * wy1;
            int iA = xA * 3, iB = xB * 3;
            int gr = (rA[iA] * w00 + rA[iB] * w10 + rB[iA] * w01 + rB[iB] * w11) >> 8;
            int gg = (rA[iA + 1] * w00 + rA[iB + 1] * w10 + rB[iA + 1] * w01 + rB[iB + 1] * w11) >> 8;
            int gb = (rA[iA + 2] * w00 + rA[iB + 2] * w10 + rB[iA + 2] * w01 + rB[iB + 2] * w11) >> 8;
            int n = doNoise ? (((int)gNoiseTile[ny | (x & 255)] * amp) >> 7) : 0;
            if ((gr | gg | gb | n) == 0) { row[x] |= 0xFF000000u; continue; }
            uint32_t px = row[x];
            int r = (int)((px >> 16) & 0xFF) + gr + n; if ((unsigned)r > 255u) r = r < 0 ? 0 : 255;
            int g = (int)((px >> 8) & 0xFF) + gg + n;  if ((unsigned)g > 255u) g = g < 0 ? 0 : 255;
            int b = (int)(px & 0xFF) + gb + n;         if ((unsigned)b > 255u) b = b < 0 ? 0 : 255;
            if (r == 13 && g == 11 && b == 12) r = 14; // Avoid Windows PrintWindow/DWM colorkey RGB(13,11,12).
            row[x] = 0xFF000000u | (r << 16) | (g << 8) | b;
        }
    }
}

static void drawConsoleLine(HDC dc, const wchar_t *s, int len, int col0, int x0, int y, const ThemeColors &t, bool muted, int clipRight, bool isTerm)
{
    if (len <= 0) return;
    if (muted || len > 2000)
    {
        SetTextColor(dc, muted ? t.muted : t.text);
        TextOutW(dc, x0, y, s, len);
        return;
    }
    int x = x0, i = 0;
    auto emit = [&](int a, int b, COLORREF col) {
        if (b <= a || x > clipRight) return;
        SIZE sz{};
        GetTextExtentPoint32W(dc, s + a, b - a, &sz);
        SetTextColor(dc, col);
        TextOutW(dc, x, y, s + a, b - a);
        x += sz.cx;
    };
    auto inLowerSorted = [](std::wstring_view a, const std::wstring_view *list, size_t cnt) -> bool {
        if (a.size() > 32) return false;
        wchar_t buf[32];
        for (size_t k = 0; k < a.size(); k++) buf[k] = (wchar_t)towlower(a[k]);
        return std::binary_search(list, list + cnt, std::wstring_view(buf, a.size()));
    };
    static constexpr std::wstring_view kConCmds[] = {
        L"bash", L"cat", L"cd", L"clang", L"clear", L"cls", L"cmake", L"cmd", L"copy", L"cp", L"curl",
        L"del", L"dir", L"echo", L"exit", L"find", L"g++", L"gcc", L"gh", L"git", L"grep", L"ls",
        L"make", L"mkdir", L"move", L"mv", L"ninja", L"pwd", L"pwsh", L"py", L"python", L"rm", L"sh", L"type"
    };
    static constexpr std::wstring_view kConErrs[] = {
        L"commandnotfoundexception", L"error", L"exception", L"failed", L"fatal", L"undefined"
    };
    static constexpr std::wstring_view kConWarns[] = {
        L"note", L"skipped", L"warn", L"warning"
    };
    static constexpr std::wstring_view kConOks[] = {
        L"done", L"ok", L"passed", L"succeeded", L"success"
    };
    bool expectCmd = false;
    // Highlight shell prompt prefix at start of logical line
    if (col0 == 0)
    {
        std::wstring_view sv(s, (size_t)len);
        if (isTerm)
        {
            if (sv.size() >= 3 && sv[0] == L'P' && sv[1] == L'S' && sv[2] == L' ')
            {
                size_t gt = sv.find(L'>');
                if (gt != std::wstring_view::npos && gt < 160)
                { emit(0, 2, t.keyword); emit(2, (int)gt, t.type); emit((int)gt, (int)gt + 1, t.keyword); i = (int)gt + 1; expectCmd = true; }
            }
            else if (sv.size() >= 3 && iswalpha(sv[0]) && sv[1] == L':' && (sv[2] == L'\\' || sv[2] == L'/'))
            {
                size_t gt = sv.find(L'>');
                if (gt != std::wstring_view::npos && gt < 160)
                { emit(0, (int)gt, t.type); emit((int)gt, (int)gt + 1, t.keyword); i = (int)gt + 1; expectCmd = true; }
            }
            else if (sv.size() >= 2 && (sv[0] == L'$' || sv[0] == L'>' || sv[0] == L'#') && sv[1] == L' ')
            { emit(0, 1, t.keyword); i = 1; expectCmd = true; }
            else
            {
                size_t dPos = sv.find(L"$ ");
                if (dPos != std::wstring_view::npos && dPos > 0 && dPos < 100)
                {
                    std::wstring_view pfx = sv.substr(0, dPos);
                    size_t at = pfx.find(L'@');
                    bool looksPrompt = (pfx[0] == L'[' || at != std::wstring_view::npos ||
                                        pfx.find(L'~') != std::wstring_view::npos ||
                                        pfx.find(L'/') != std::wstring_view::npos ||
                                        pfx.find(L'\\') != std::wstring_view::npos ||
                                        pfx.find(L' ') == std::wstring_view::npos);
                    if (looksPrompt)
                    {
                        if (at != std::wstring_view::npos)
                        { emit(0, (int)at, t.func); emit((int)at, (int)dPos, t.type); }
                        else emit(0, (int)dPos, t.type);
                        emit((int)dPos, (int)dPos + 1, t.keyword);
                        i = (int)dPos + 1; expectCmd = true;
                    }
                }
            }
        }
        else if (sv.size() >= 2 && sv[0] == L'[' && sv.find(L']') != std::wstring_view::npos)
        {
            size_t rb = sv.find(L']');
            if (rb < 48) { emit(0, (int)rb + 1, t.preproc); i = (int)rb + 1; }
        }
        else if (sv.size() >= 3 && sv[0] == L'-' && sv[1] == L'-' && sv[2] == L' ')
        {
            emit(0, 2, t.op); i = 2;
        }
    }
    while (i < len && x <= clipRight)
    {
        wchar_t c = s[i];
        if (iswspace(c))
        {
            int k = i + 1; while (k < len && iswspace(s[k])) k++;
            emit(i, k, t.text); i = k; continue;
        }
        if (isTerm && c == L'#' && (i == 0 || iswspace(s[i - 1]))) { emit(i, len, t.comment); return; }
        if ((c == L'"' || c == L'`') || (c == L'\'' && (i == 0 || !iswalnum(s[i - 1]))))
        {
            int k = i + 1;
            while (k < len && s[k] != c) { if (s[k] == L'\\' && k + 1 < len) k++; k++; }
            if (k < len) k++;
            emit(i, k, t.string); i = k; expectCmd = false; continue;
        }
        if (c == L'$' && i + 1 < len && (iswalpha(s[i + 1]) || s[i + 1] == L'_' || s[i + 1] == L'{'))
        {
            int k = i + 1;
            if (s[k] == L'{') { while (k < len && s[k] != L'}') k++; if (k < len) k++; }
            else { while (k < len && (iswalnum(s[k]) || s[k] == L'_' || s[k] == L':')) k++; }
            emit(i, k, t.type); i = k; expectCmd = false; continue;
        }
        if (c == L'%' && i + 1 < len && (iswalpha(s[i + 1]) || s[i + 1] == L'_'))
        {
            int k = i + 1;
            while (k < len && s[k] != L'%' && !iswspace(s[k])) k++;
            if (k < len && s[k] == L'%') { k++; emit(i, k, t.type); i = k; expectCmd = false; continue; }
        }
        if (c == L'-' && i + 1 < len && (iswalpha(s[i + 1]) || s[i + 1] == L'-') && (i == 0 || iswspace(s[i - 1])))
        {
            int k = i + 1;
            while (k < len && !iswspace(s[k]) && s[k] != L'=' && s[k] != L':') k++;
            emit(i, k, t.preproc); i = k; expectCmd = false; continue;
        }
        // Windows / Unix paths + compiler file:line:col diagnostics
        bool unixPathLead = (c == L'/' && i + 1 < len && (iswalnum(s[i + 1]) || s[i + 1] == L'.') &&
                             (i == 0 || iswspace(s[i - 1]) || wcschr(L"(:='\"", s[i - 1]) != NULL));
        if ((i + 2 < len && iswalpha(c) && s[i + 1] == L':' && (s[i + 2] == L'\\' || s[i + 2] == L'/')) ||
            (c == L'.' && i + 1 < len && (s[i + 1] == L'/' || s[i + 1] == L'\\' || (s[i + 1] == L'.' && i + 2 < len && (s[i + 2] == L'/' || s[i + 2] == L'\\')))) ||
            unixPathLead)
        {
            int k = i + 1;
            while (k < len && !iswspace(s[k]) && s[k] != L'"' && s[k] != L'\'' && s[k] != L',' && s[k] != L';' && s[k] != L')' && s[k] != L']') k++;
            int endScan = (k > i + 1 && s[k - 1] == L':') ? (k - 1) : k;
            int numStart = endScan;
            int p = endScan;
            while (p > i + 2)
            {
                int q = p;
                while (q > i && iswdigit(s[q - 1])) q--;
                if (q < p && q > i && s[q - 1] == L':') { numStart = q - 1; p = q - 1; }
                else break;
            }
            emit(i, numStart, t.type);
            if (numStart < endScan) emit(numStart, endScan, t.number);
            if (endScan < k) emit(endScan, k, t.op);
            i = k; expectCmd = false; continue;
        }
        if (iswdigit(c) && (i == 0 || !isIdentChW(s[i - 1])))
        {
            int k = i + 1;
            while (k < len && (iswalnum(s[k]) || s[k] == L'.')) k++;
            emit(i, k, t.number); i = k; expectCmd = false; continue;
        }
        if (iswalpha(c) || c == L'_')
        {
            int k = i + 1;
            while (k < len && (iswalnum(s[k]) || s[k] == L'_' || s[k] == L'+' || s[k] == L'-')) k++;
            std::wstring_view w(s + i, (size_t)(k - i));
            COLORREF col = t.text;
            if (inLowerSorted(w, kConErrs, std::size(kConErrs))) col = t.keyword;
            else if (inLowerSorted(w, kConWarns, std::size(kConWarns))) col = t.preproc;
            else if (inLowerSorted(w, kConOks, std::size(kConOks))) col = t.string;
            else if (expectCmd || inLowerSorted(w, kConCmds, std::size(kConCmds))) col = t.func;
            else if (k < len && s[k] == L':') col = t.type;
            emit(i, k, col); i = k; expectCmd = false; continue;
        }
        emit(i, i + 1, wcschr(L"|&;><=+-*/:.,()[]{}", c) ? t.op : t.text);
        if (c == L'|' || c == L';' || (c == L'&' && i > 0 && s[i - 1] == L'&')) expectCmd = true;
        i++;
    }
}
static void ensureEdCache(HDC ref, int cw, int ch)
{
    if (gEdCacheDC && cw == gEdCacheW && ch == gEdCacheH) return;
    if (gEdCacheDC) { DeleteDC(gEdCacheDC); gEdCacheDC = NULL; } // release selection before deleting the bitmap
    if (gEdCacheBmp) { DeleteObject(gEdCacheBmp); gEdCacheBmp = NULL; }
    gEdCacheDC = CreateCompatibleDC(ref);
    BITMAPINFO bi{};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = cw;
    bi.bmiHeader.biHeight = -ch; // top-down DIB matching gBackDC (eliminates DDB<->DIB stalls!)
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    void *bits = NULL;
    gEdCacheBmp = CreateDIBSection(ref, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
    if (!gEdCacheDC || !gEdCacheBmp || !bits)
    {
        if (gEdCacheDC) { DeleteDC(gEdCacheDC); gEdCacheDC = NULL; }
        if (gEdCacheBmp) { DeleteObject(gEdCacheBmp); gEdCacheBmp = NULL; }
        gEdCacheW = gEdCacheH = 0;
        gEdCacheValid = false;
        return;
    }
    SelectObject(gEdCacheDC, gEdCacheBmp);
    gEdCacheW = cw;
    gEdCacheH = ch;
    gEdCacheValid = false;
}

static void paint(HDC hdc, int w, int h, const RECT *dirtyRc = NULL)
{
    if (w <= 0 || h <= 0) return;
    ensureBackbuffer(hdc, w, h);
    if (!gBackDC || !gBackBits) return;
    HDC dc = gBackDC;
    const ThemeColors &t = TH();
    // Idle caret animation for text inputs: restore the tiny saved background rect, redraw only
    // the caret, and blit that rect (skips full-window paint and Halo passes at 30 Hz).
    if (dirtyRc && gInCaretFastPending && gInBg.valid && gInBg.bw == w && gInBg.bh == h &&
        gInCaret.owner != 0 && inputCaretVisible() && !gSettingsOpen && !gShortcutsOpen &&
        !gPickOpen && !gModal.active && gCtxOpen == 0 && gMenuOpen < 0 &&
        dirtyRc->right > dirtyRc->left && dirtyRc->bottom > dirtyRc->top &&
        dirtyRc->left >= gInBg.rc.left && dirtyRc->top >= gInBg.rc.top &&
        dirtyRc->right <= gInBg.rc.right && dirtyRc->bottom <= gInBg.rc.bottom)
    {
        gInCaretFastPending = false;
        int rx = gInBg.rc.left, ry = gInBg.rc.top, rw = gInBg.rc.right - rx, rh = gInBg.rc.bottom - ry;
        for (int y = 0; y < rh; y++)
            memcpy(gBackBits + (size_t)(ry + y) * gBackW + rx, &gInBg.px[(size_t)y * rw], (size_t)rw * sizeof(uint32_t));
        GdiFlush();
        double now = nowSec();
        gInCaret.lastUsed = now;
        drawSmoothCaretBeam(gBackDC, gInCaret.leadX, gInCaret.leadY, gInCaret.trailX, gInCaret.trailY,
                            gInCaret.w, gInCaret.h, caretAlphaFor(now - gInCaret.lastMove), gInBg.col, gInBg.clip);
        GdiFlush();
        BitBlt(hdc, rx, ry, rw, rh, gBackDC, rx, ry, SRCCOPY);
        return;
    }
    gInCaretFastPending = false;
    gInBg.valid = false;
    SetBkMode(dc, TRANSPARENT);

    RECT er = edRect(w, h);
    int gutW = gutterWidth(dc);
    int codeX = er.left + gutW;
    if (gSet.wordWrap) ed.scrollX = 0.0;
    ensureVisRows(wrapColsFor(er, gutW));
    int firstVR = std::max(0, (int)floor((ed.scrollY - edPad()) / gLineH));
    int lastVR = std::min((int)gVisRows.size() - 1, (int)ceil((ed.scrollY + (er.bottom - er.top)) / gLineH));
    int firstCol = std::max(0, (int)(ed.scrollX / gCharW));
    int visCols = std::max(8, (int)((er.right - codeX) / gCharW) + 4);

    bool flcCanvasMode = (ed.flcType != 0 && !gFlcSource && !ed.isBinary);
    bool docPreviewMode = (hasDocPreview() && gDocPreview);
    ThemeColors edT = t;
    edT.text = edTextCol(); edT.muted = edMutedCol(); edT.lineHl = edLineHlCol();
    edT.selBg = edSelBgCol(); edT.border = edBorderCol(); edT.accent = edAccentCol();

    // Cached editor surface (skips text layout, GDI draws, Halo blur & noise on caret blink/hover/modals!)
    int ecX = er.left, ecY = er.top - edPad(), ecW = std::max(0, (int)(er.right - er.left)), ecH = std::max(0, (int)(er.bottom - ecY));
    EdCacheKey ck{
        w, h, (int)er.left, (int)er.top, (int)er.right, (int)er.bottom, gDpi, gThemeIdx, gFontPt, gSet.lineHeightPct, gSet.tabSize,
        (int)lround(ed.scrollY), (int)lround(ed.scrollX), ed.cur.row, ed.cur.col, ed.anc.row, ed.anc.col, ed.flcType,
        ed.fileSizeBytes, gEdVer, gSet.wordWrap, gSet.lineHl, gSet.indentGuides, gSet.bracketMatch,
        gSet.haloMode, gSet.haloNoise, ed.isBinary, ed.isImage, gFlcSource, docPreviewMode, gFindOpen,
        (void *)gPreviewImg.get(),
        isSvgDoc() ? (int)lroundf(gSvgPanX) : (int)lroundf(gFlcPanX),
        isSvgDoc() ? (int)lroundf(gSvgPanY) : (int)lroundf(gFlcPanY),
        isSvgDoc() ? (int)lroundf(gSvgZoom * 1000.0f) : (int)lroundf(gFlcZoom * 1000.0f),
        (int)lround(gMdScrollAnim),
        ed.path, gFindOpen ? gFindQuery : std::wstring()
    };
    bool edCacheHit = (ecW > 0 && ecH > 0 && gEdCacheValid && gEdCacheW == ecW && gEdCacheH == ecH && gEdCacheKey == ck);

    // Caret-only dirty-rect fast path (~1.5 KB BitBlt instead of 4-8 MB full-window redraw when idle!)
    // IMPORTANT: returns BEFORE resetting gEdSbTrack/gEdSbThumb/gFlcToggleRc so scrollbar stays grabbable!
    if (dirtyRc && edCacheHit && !ed.isBinary && !flcCanvasMode && !docPreviewMode && gSecFocus == 0 &&
        !gPickOpen && !gSettingsOpen && !gShortcutsOpen && !gModal.active && gMenuOpen < 0 && gCtxOpen == 0 &&
        !gFindOpen && !gGotoOpen && !ed.acOpen && !anyTextInputActive() && gCaretLeadX >= 0.0f &&
        dirtyRc->right > dirtyRc->left && dirtyRc->bottom > dirtyRc->top &&
        dirtyRc->left >= ecX && dirtyRc->top >= ecY &&
        dirtyRc->right <= er.right - dpx(12) && dirtyRc->bottom <= er.bottom - 1 &&
        dirtyRc->right - dirtyRc->left < dpx(80) && dirtyRc->bottom - dirtyRc->top < dpx(80))
    {
        int rx = dirtyRc->left, ry = dirtyRc->top, rw = dirtyRc->right - rx, rh = dirtyRc->bottom - ry;
        BitBlt(dc, rx, ry, rw, rh, gEdCacheDC, rx - ecX, ry - ecY, SRCCOPY);
        if (GetFocus() == hMain)
        {
            double idle = std::max(0.0, nowSec() - gLastMoveSec);
            float alpha = 1.0f;
            if (idle > 0.45)
            {
                if (gSet.caretStyle == 0)
                {
                    float ph = (float)fmod(idle - 0.45, 1.05) / 1.05f;
                    alpha = 0.16f + 0.84f * (0.5f + 0.5f * cosf(ph * 6.2831853f));
                }
                else if (gSet.caretStyle == 1)
                    alpha = (fmod(idle - 0.45, 1.0) < 0.55) ? 1.0f : 0.0f;
            }
            BYTE a = (BYTE)std::clamp((int)lroundf(alpha * 255.0f), 0, 255);
            if (a > 0)
            {
                Graphics g(dc);
                g.SetSmoothingMode(SmoothingModeAntiAlias);
                g.SetClip(Rect(std::max(rx, codeX), std::max(ry, ecY),
                               std::max(0, (rx + rw) - std::max(rx, codeX)),
                               std::max(0, (ry + rh) - std::max(ry, ecY))));
                SolidBrush hb(Color(a, GetRValue(edT.text), GetGValue(edT.text), GetBValue(edT.text)));
                float cw = (float)gCaretW, ch = (float)gCaretH;
                float rad = std::min(cw * 0.5f, 1.5f);
                GraphicsPath hp;
                addRoundRectPath(hp, gCaretLeadX, gCaretLeadY, cw, ch, rad);
                g.FillPath(&hb, &hp);
            }
        }
        BitBlt(hdc, rx, ry, rw, rh, dc, rx, ry, SRCCOPY);
        return;
    }

    gEdSbTrack = gEdSbThumb = {0, 0, 0, 0};
    gFlcToggleRc = gPrevToggleRc = gPrevHotZoneRc = gMdSbTrack = gMdSbThumb = {0, 0, 0, 0};
    if (hasDocPreview())
        gPrevHotZoneRc = {er.right - dpx(180), er.top - edPad(), er.right, er.top - edPad() + dpx(56)};

    if (edCacheHit)
    {
        BitBlt(dc, ecX, ecY, ecW, ecH, gEdCacheDC, 0, 0, SRCCOPY);
    }
    else
    {
        int scrollDy = ck.scrollY - gEdCacheKey.scrollY;
        bool canShift = (ecW > 0 && ecH > 0 && gEdCacheValid && gEdCacheW == ecW && gEdCacheH == ecH &&
                         !ed.isBinary && !flcCanvasMode && !docPreviewMode && gEdCacheKey.sameExceptScrollY(ck) &&
                         scrollDy != 0 && abs(scrollDy) < ecH - dpx(32));
        int drawY0 = ecY, drawY1 = ecY + ecH;
        if (canShift)
        {
            int haloPad = (gSet.haloMode || isSynthwaveTheme()) ? std::max(dpx(44), 40) : 0;
            if (scrollDy > 0)
            {
                BitBlt(dc, ecX, ecY, ecW, ecH - scrollDy, gEdCacheDC, 0, scrollDy, SRCCOPY);
                drawY0 = std::max(ecY, ecY + ecH - scrollDy - haloPad);
                drawY1 = ecY + ecH;
            }
            else
            {
                int ad = -scrollDy;
                BitBlt(dc, ecX, ecY + ad, ecW, ecH - ad, gEdCacheDC, 0, 0, SRCCOPY);
                drawY0 = ecY;
                drawY1 = std::min(ecY + ecH, ecY + ad + haloPad);
            }
            fillRectFast(dc, RECT{ecX, drawY0, ecX + ecW, drawY1}, t.bgEditor);
        }
        else
        {
            RECT ecRc{ecX, ecY, ecX + ecW, ecY + ecH};
            fillRectFast(dc, ecRc, t.bgEditor);
        }
        if (docPreviewMode)
        {
            if (isSvgDoc()) drawSvgPreview(dc, er, edT);
            else drawMdPreview(dc, er, edT);
            if (gSet.haloNoise) applyNoiseRect({er.left, ecY, er.right, er.bottom}, 0, isSvgDoc() ? 0 : (int)lround(gMdScrollAnim));
        }
        else if (flcCanvasMode)
        {
            drawFlcCanvas(dc, er, edT);
            if (gSet.haloMode || gSet.haloNoise || isSynthwaveTheme())
            {
                GdiFlush();
                applyHaloPass(gBackBits, gBackW, gBackH, er.left, ecY, er.right, er.bottom, edT, ck.scrollY);
            }
        }
        else if (ed.isBinary)
        {
            int cx = (er.left + er.right) / 2, cy = (er.top + er.bottom) / 2;
            if (ed.isImage && gPreviewImg)
            {
                int maxW = std::max(dpx(64), (int)(er.right - er.left - dpx(80)));
                int maxH = std::max(dpx(64), (int)(er.bottom - er.top - dpx(120)));
                int dw = gPreviewW, dh = gPreviewH;
                if (dw < dpx(128) && dh < dpx(128))
                {
                    int scale = std::min(maxW / std::max(1, dw), maxH / std::max(1, dh));
                    scale = std::clamp(scale, 1, 4);
                    dw *= scale; dh *= scale;
                }
                if (dw > maxW || dh > maxH)
                {
                    double s = std::min((double)maxW / std::max(1, dw), (double)maxH / std::max(1, dh));
                    dw = std::max(1, (int)(dw * s)); dh = std::max(1, (int)(dh * s));
                }
                RECT ir{cx - dw / 2, cy - dh / 2 - dpx(16), cx + dw / 2, cy + dh / 2 - dpx(16)};
                RECT frame{ir.left - dpx(6), ir.top - dpx(6), ir.right + dpx(6), ir.bottom + dpx(6)};
                drawShadow(dc, frame, dpx(8));
                roundFill(dc, frame, dpx(8), t.bgPanel, t.border);
                // Subtle monochrome checkerboard for transparent PNG/ICO
                int cell = dpx(10);
                for (int yy = ir.top; yy < ir.bottom; yy += cell)
                    for (int xx = ir.left; xx < ir.right; xx += cell)
                    {
                        RECT tile{xx, yy, std::min((int)ir.right, xx + cell), std::min((int)ir.bottom, yy + cell)};
                        fillRectFast(dc, tile, (((xx - ir.left) / cell + (yy - ir.top) / cell) & 1) ? RGB(44, 44, 46) : RGB(30, 30, 32));
                    }
                Graphics ig(dc);
                ig.SetInterpolationMode(gPreviewW <= 64 ? InterpolationModeNearestNeighbor : InterpolationModeHighQualityBicubic);
                ig.DrawImage(gPreviewImg.get(), (int)ir.left, (int)ir.top, dw, dh);
                SelectObject(dc, gFontUI);
                SetTextColor(dc, t.muted);
                std::wstring info = docName() + L"  (" + std::to_wstring(gPreviewW) + L"\u00D7" + std::to_wstring(gPreviewH) + L" \u00B7 " + fmtBytes(ed.fileSizeBytes) + L")";
                RECT tr{er.left + dpx(20), frame.bottom + dpx(12), er.right - dpx(20), frame.bottom + dpx(36)};
                DrawTextW(dc, info.c_str(), -1, &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
            }
            else
            {
                int isz = dpx(44);
                drawFileIcon(dc, docName(), false, false, cx - isz / 2, cy - dpx(66), isz, t, false);
                SelectObject(dc, gFontBold);
                SetTextColor(dc, t.text);
                std::wstring hdr = docName() + L"  (" + fmtBytes(ed.fileSizeBytes) + L")";
                RECT hr{er.left + dpx(24), cy - dpx(10), er.right - dpx(24), cy + dpx(18)};
                DrawTextW(dc, hdr.c_str(), -1, &hr, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
                SelectObject(dc, gFontUI);
                SetTextColor(dc, t.muted);
                RECT sr{er.left + dpx(24), cy + dpx(20), er.right - dpx(24), cy + dpx(44)};
                DrawTextW(dc, ed.binReason.c_str(), -1, &sr, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            }
        }
        else
        {
            // Cached per-line block-comment & raw-string state: O(1) per frame after first pass!
            if (usesCBlockComments(ed.lang)) ensureLexCache();

            Pos selA, selB;
            bool sel = hasSel();
            if (sel) selRange(selA, selB);
            Pos bmA{-1, -1}, bmB{-1, -1};
            bool hasBM = (usesCBlockComments(ed.lang) || ed.lang == LANG_JSON) && gSet.bracketMatch && findMatchingBracket(ed.cur, bmA, bmB);
            if (!gRowClipRgn) gRowClipRgn = CreateRectRgn(0, 0, 1, 1);
            SetDCPenColor(dc, edT.border);
            HGDIOBJ guideOld = SelectObject(dc, GetStockObject(DC_PEN));

            // ONE SINGLE LOOP over visual rows: line number + code share exact y AND exact vertical clip [drawY0, drawY1]!
            for (int vi = firstVR; vi <= lastVR; vi++)
            {
                const VisualRow &vr = gVisRows[vi];
                int r = vr.line;
                int rowTop = er.top + vi * gLineH - ck.scrollY;
                if (rowTop + gLineH <= drawY0 || rowTop >= drawY1) continue;
                int textY = rowTop + gTextPadY;
                bool active = (r == ed.cur.row);
                const std::wstring &ln = ed.lines[r];
                int rowEndCol = vr.col0 + vr.len;
                int drawX0 = codeX - vr.col0 * gCharW - ck.scrollX;
                int clipT = std::max(drawY0, rowTop), clipB = std::min(drawY1, rowTop + gLineH);

                SetRectRgn(gRowClipRgn, er.left, clipT, er.right, clipB);
                SelectClipRgn(dc, gRowClipRgn);

                if (active && gSet.lineHl && !sel)
                {
                    RECT hl{er.left, rowTop, er.right, rowTop + gLineH};
                    fillRectFast(dc, hl, edT.lineHl);
                }

                if (gSet.indentGuides && vr.col0 == 0)
                {
                    int lead = 0, maxLead = std::min((int)ln.size(), firstCol + visCols);
                    while (lead < maxLead && ln[lead] == L' ') lead++;
                    for (int col = gSet.tabSize; col < lead; col += gSet.tabSize)
                    {
                        int gx = codeX + col * gCharW - ck.scrollX;
                        if (gx < codeX) continue;
                        MoveToEx(dc, gx, rowTop, NULL);
                        LineTo(dc, gx, rowTop + gLineH);
                    }
                }

                if (gFindOpen && !gFindQuery.empty() && ln.size() <= 20000)
                {
                    size_t fp = std::min((size_t)vr.col0, ln.size());
                    while ((fp = ln.find(gFindQuery, fp)) != std::wstring::npos && (int)fp < rowEndCol)
                    {
                        int fx0 = std::max(codeX, drawX0 + (int)fp * gCharW);
                        if (fx0 > er.right) break;
                        int fx1 = std::min((int)er.right, drawX0 + std::min(rowEndCol, (int)(fp + gFindQuery.size())) * gCharW);
                        if (fx1 > fx0) roundFill(dc, RECT{fx0, rowTop + 1, fx1, rowTop + gLineH - 1}, dpx(3), edT.selBg, edT.accent);
                        fp += gFindQuery.size();
                    }
                }

                if (hasBM)
                {
                    for (const Pos &bp : {bmA, bmB})
                    {
                        if (bp.row == r && bp.col >= vr.col0 && bp.col < rowEndCol)
                        {
                            int bx = drawX0 + bp.col * gCharW;
                            if (bx + gCharW > codeX && bx < er.right)
                                roundFill(dc, RECT{std::max(codeX, bx), rowTop + 1, std::min((int)er.right, bx + gCharW), rowTop + gLineH - 1}, dpx(2), edT.lineHl, edT.accent);
                        }
                    }
                }

                if (sel && r >= selA.row && r <= selB.row)
                {
                    int c0 = (r == selA.row) ? selA.col : 0;
                    int c1 = (r == selB.row) ? selB.col : (int)ln.size();
                    int vc0 = std::max(vr.col0, c0), vc1 = std::min(rowEndCol, c1);
                    if (vc1 > vc0 || (r < selB.row && c1 >= rowEndCol && vc0 <= rowEndCol))
                    {
                        int sx0 = drawX0 + vc0 * gCharW;
                        int sx1 = drawX0 + vc1 * gCharW;
                        if (r < selB.row && c1 >= rowEndCol) sx1 += gCharW / 2;
                        RECT sr{std::max(codeX, sx0), rowTop + 1, std::min((int)er.right, sx1), rowTop + gLineH - 1};
                        if (sr.right > sr.left) roundFill(dc, sr, dpx(3), edT.selBg);
                    }
                }

                if (vr.col0 == 0)
                {
                    wchar_t nb[32];
                    wsprintfW(nb, L"%d.", r + 1);
                    SelectObject(dc, active ? gFontBold : gFontCode);
                    SetTextColor(dc, active ? edT.text : edT.muted);
                    SetTextAlign(dc, TA_RIGHT | TA_TOP);
                    TextOutW(dc, codeX - dpx(14), textY, nb, (int)wcslen(nb));
                }

                SelectObject(dc, gFontCode);
                SetTextAlign(dc, TA_LEFT | TA_TOP);
                int rowRight = std::min((int)(er.right - dpx(10)), codeX + vr.len * gCharW + 1);
                SetRectRgn(gRowClipRgn, codeX, clipT, rowRight, clipB);
                SelectClipRgn(dc, gRowClipRgn);
                if (ed.lang == LANG_PLAIN || ln.size() > 4000)
                {
                    size_t s0 = std::min((size_t)(vr.col0 + (gSet.wordWrap ? 0 : firstCol)), ln.size());
                    size_t maxLen = std::min((size_t)rowEndCol - std::min(s0, (size_t)rowEndCol), (size_t)visCols);
                    if (maxLen > 0)
                    {
                        SetTextColor(dc, edT.text);
                        TextOutW(dc, drawX0 + (int)s0 * gCharW, textY, ln.data() + s0, (int)maxLen);
                    }
                }
                else if (usesCBlockComments(ed.lang))
                {
                    LineLexState rst = (r < (int)ed.lexAt.size()) ? ed.lexAt[r] : LineLexState{};
                    bool inBlock = (rst.inBlock != 0);
                    drawHighlightedLine(dc, ln, drawX0, textY, edT, inBlock, codeX, rowRight, ed.lang, &rst, r, rowTop);
                }
                else
                {
                    drawScriptLine(dc, ln, drawX0, textY, edT, codeX, rowRight, ed.lang);
                }
                SelectClipRgn(dc, NULL);
            }
            SelectClipRgn(dc, NULL);
            SelectObject(dc, guideOld);

            if (gSet.haloMode || gSet.haloNoise || isSynthwaveTheme())
            {
                GdiFlush();
                applyHaloPass(gBackBits, gBackW, gBackH, er.left, drawY0, er.right, drawY1, edT, ck.scrollY);
            }
        }
        if (ecW > 0 && ecH > 0)
        {
            GdiFlush();
            ensureEdCache(dc, ecW, ecH);
            if (gEdCacheDC && gEdCacheBmp)
            {
                BitBlt(gEdCacheDC, 0, 0, ecW, ecH, dc, ecX, ecY, SRCCOPY);
                gEdCacheKey = std::move(ck);
                gEdCacheValid = true;
            }
        }
    }

    // Sleek floating monochrome vertical scrollbar (drawn over cached surface!)
    if (!flcCanvasMode && !ed.isBinary)
    {
        int vh = std::max(1, (int)(er.bottom - er.top));
        double totalH = (double)gVisRows.size() * gLineH;
        if (totalH > vh)
        {
            int sbW = dpx(6), sbX = er.right - sbW - dpx(4);
            gEdSbTrack = {sbX - dpx(8), ecY, er.right, er.bottom};
            double maxY = std::max(1.0, editorMaxScrollY(vh));
            int thH = std::max(dpx(28), (int)(vh * (vh / (totalH + std::min(std::max(0, vh - gLineH), gLineH * 4)))));
            int thY = er.top + (int)((vh - thH) * std::clamp(ed.scrollY / maxY, 0.0, 1.0));
            gEdSbThumb = {sbX, thY, sbX + sbW, thY + thH};
            Graphics sbg(dc); sbg.SetSmoothingMode(SmoothingModeAntiAlias);
            GraphicsPath gp; addRoundRectPath(gp, (float)sbX, (float)thY, (float)sbW, (float)thH, (float)(sbW / 2.0f));
            SolidBrush sb(sbThumbColor(gSbHover == 1 || gEdSbDrag, isLightEditor()));
            sbg.FillPath(&sb, &gp);
        }
    }

    // Built-in Hyprland / Neovide elastic smear caret (drawn in the EXACT same canvas pass!)
    if (!ed.isBinary && !flcCanvasMode && !docPreviewMode && gSecFocus == 0 && GetFocus() == hMain && !anyTextInputActive())
    {
        float cw = (float)gCaretW, ch = (float)gCaretH;
        int cvr = findVisRow(ed.cur);
        const auto &cv = gVisRows[cvr];
        const std::wstring &cln = ed.lines[cv.line];
        int relCol = std::max(0, std::min((int)cln.size() - cv.col0, ed.cur.col - cv.col0));
        bool nonAscii = false;
        for (int i = 0; i < relCol; i++) if (cln[cv.col0 + i] >= 128) { nonAscii = true; break; }
        int advPx = relCol * gCharW;
        if (nonAscii && relCol > 0)
        {
            SelectObject(dc, gFontCode);
            SIZE csz{}; GetTextExtentPoint32W(dc, cln.data() + cv.col0, relCol, &csz);
            advPx = (int)csz.cx;
        }
        float tx = (float)(codeX + advPx - ed.scrollX);
        float ty = (float)(er.top + cvr * gLineH - ed.scrollY + gCaretPadY);
        if (ed.cur.row != gPrevCurRow || ed.cur.col != gPrevCurCol)
        {
            gPrevCurRow = ed.cur.row;
            gPrevCurCol = ed.cur.col;
            gLastMoveSec = nowSec();
        }
        gCaretTX = tx;
        gCaretTY = ty;
        if (gCaretLeadX < 0.0f) { gCaretLeadX = gCaretTrailX = tx; gCaretLeadY = gCaretTrailY = ty; }

        double idle = std::max(0.0, nowSec() - gLastMoveSec);
        float alpha = 1.0f;
        if (idle > 0.45)
        {
            if (gSet.caretStyle == 0)
            {
                float ph = (float)fmod(idle - 0.45, 1.05) / 1.05f;
                alpha = 0.16f + 0.84f * (0.5f + 0.5f * cosf(ph * 6.2831853f));
            }
            else if (gSet.caretStyle == 1)
                alpha = (fmod(idle - 0.45, 1.0) < 0.55) ? 1.0f : 0.0f;
        }
        BYTE a = (BYTE)std::clamp((int)lroundf(alpha * 255.0f), 0, 255);
        if (a > 0)
        {
            RECT caretClip{codeX, ecY, (int)er.right, (int)er.bottom};
            drawSmoothCaretBeam(dc, gCaretLeadX, gCaretLeadY, gCaretTrailX, gCaretTrailY,
                                cw, ch, alpha, edT.text, caretClip);
        }
    }

    // Editor-only scroll fast path: skip Topbar, Explorer, Secondary & their noise passes!
    if (dirtyRc && !gPickOpen && !gSettingsOpen && !gShortcutsOpen && !gQuickOpen && !gModal.active &&
        gMenuOpen < 0 && gCtxOpen == 0 && !gFindOpen && !gGotoOpen && !ed.acOpen &&
        !gExpDockActive && !gSecDockActive && !(hasDocPreview() && gPrevToggleAlpha > 0.02f) &&
        !(ed.flcType != 0 && !ed.isBinary) &&
        dirtyRc->right > dirtyRc->left && dirtyRc->bottom > dirtyRc->top &&
        dirtyRc->left >= ecX && dirtyRc->top >= ecY &&
        dirtyRc->right <= ecX + ecW && dirtyRc->bottom <= ecY + ecH)
    {
        int rx = dirtyRc->left, ry = dirtyRc->top, rw = dirtyRc->right - rx, rh = dirtyRc->bottom - ry;
        BitBlt(hdc, rx, ry, rw, rh, dc, rx, ry, SRCCOPY);
        return;
    }

    // Hover-only top-right Code | Preview pill for Markdown (.md) and SVG (.svg)
    if (hasDocPreview())
    {
        int pw = dpx(136), ph = dpx(28);
        gPrevToggleRc = {er.right - pw - dpx(16), er.top - edPad() + dpx(10), er.right - dpx(16), er.top - edPad() + dpx(10) + ph};
        if (gPrevToggleAlpha > 0.02f)
        {
            float a = gPrevToggleAlpha;
            auto mx = [&](COLORREF bg, COLORREF fg) {
                return RGB((int)(GetRValue(bg) + (GetRValue(fg) - GetRValue(bg)) * a),
                           (int)(GetGValue(bg) + (GetGValue(fg) - GetGValue(bg)) * a),
                           (int)(GetBValue(bg) + (GetBValue(fg) - GetBValue(bg)) * a));
            };
            COLORREF pBg = mx(edT.bgEditor, t.bgPanel), pBr = mx(edT.bgEditor, t.border);
            COLORREF pAc = mx(edT.bgEditor, t.accent), pMu = mx(edT.bgEditor, t.muted), pTx = mx(edT.bgEditor, t.bgEditor);
            roundFill(dc, gPrevToggleRc, dpx(7), pBg, pBr);
            int mid = (gPrevToggleRc.left + gPrevToggleRc.right) / 2;
            RECT rC{gPrevToggleRc.left + dpx(3), gPrevToggleRc.top + dpx(3), mid, gPrevToggleRc.bottom - dpx(3)};
            RECT rP{mid, gPrevToggleRc.top + dpx(3), gPrevToggleRc.right - dpx(3), gPrevToggleRc.bottom - dpx(3)};
            roundFill(dc, gDocPreview ? rP : rC, dpx(5), pAc);
            SelectObject(dc, gFontUI);
            SetTextColor(dc, gDocPreview ? pMu : pTx);
            DrawTextW(dc, L"Code", -1, &rC, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            SetTextColor(dc, gDocPreview ? pTx : pMu);
            DrawTextW(dc, L"Preview", -1, &rP, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }
    }

    // Floating Canvas | Source pill for .flc1 / .flc2 / .flc3 files
    if (ed.flcType != 0 && !ed.isBinary)
    {
        int pw = dpx(124), ph = dpx(28);
        gFlcToggleRc = {er.right - pw - dpx(16), er.top - edPad() + dpx(10), er.right - dpx(16), er.top - edPad() + dpx(10) + ph};
        drawShadow(dc, gFlcToggleRc, dpx(7));
        roundFill(dc, gFlcToggleRc, dpx(7), t.bgPanel, t.border);
        int mid = (gFlcToggleRc.left + gFlcToggleRc.right) / 2;
        RECT rC{gFlcToggleRc.left + dpx(3), gFlcToggleRc.top + dpx(3), mid, gFlcToggleRc.bottom - dpx(3)};
        RECT rS{mid, gFlcToggleRc.top + dpx(3), gFlcToggleRc.right - dpx(3), gFlcToggleRc.bottom - dpx(3)};
        roundFill(dc, gFlcSource ? rS : rC, dpx(5), t.accent);
        SelectObject(dc, gFontUI);
        SetTextColor(dc, gFlcSource ? t.muted : t.bgEditor);
        DrawTextW(dc, L"Canvas", -1, &rC, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        SetTextColor(dc, gFlcSource ? t.bgEditor : t.muted);
        DrawTextW(dc, L"Source", -1, &rS, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }

    // Autocomplete / snippets popup (drawn right inside the same canvas!)
    if (ed.acOpen && !ed.acList.empty() && gSecFocus == 0 && !gExpFocus)
    {
        int show = std::min(8, (int)ed.acList.size());
        int rowH = dpx(24);
        int pw = std::min(dpx(380), std::max(dpx(220), (int)(er.right - er.left - dpx(20)))), ph = show * rowH + dpx(4);
        int cvr2 = findVisRow(ed.cur);
        int px = codeX + (ed.cur.col - gVisRows[cvr2].col0) * gCharW - (int)lround(ed.scrollX);
        int py = er.top + (cvr2 + 1) * gLineH - (int)lround(ed.scrollY) + dpx(2);
        if (px + pw > er.right) px = std::max((int)er.left, (int)er.right - pw);
        if (py + ph > er.bottom) py = std::max((int)er.top, py - ph - gLineH - dpx(4));

        RECT pr{px, py, px + pw, py + ph};
        drawShadow(dc, pr, dpx(6));
        roundFill(dc, pr, dpx(6), t.bgPanel, t.border);

        SelectObject(dc, gFontUI);
        SetTextAlign(dc, TA_LEFT | TA_TOP);
        int acBase = std::max(0, std::min(ed.acSel - show + 1, (int)ed.acList.size() - show));
        for (int i = 0; i < show; i++)
        {
            int idx = acBase + i;
            const Snippet *s = ed.acList[idx];
            int ry = py + dpx(2) + i * rowH;
            if (idx == ed.acSel)
                roundFill(dc, RECT{px + dpx(3), ry + 1, px + pw - dpx(3), ry + rowH - 1}, dpx(4), t.selBg);
            SetTextColor(dc, t.text);
            RECT tr{px + dpx(10), ry, px + dpx(105), ry + rowH};
            DrawTextW(dc, s->trigger, -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            SetTextColor(dc, t.muted);
            RECT dr{px + dpx(108), ry, px + pw - dpx(10), ry + rowH};
            DrawTextW(dc, s->desc, -1, &dr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        }
        applyNoiseRect(pr, dpx(6));
    }

    // Inline floating card with notched-label Find / Replace / Go-to-Line inputs (top-right)
    gFindInputRc = gReplaceInputRc = gReplaceBtnRc = gReplaceAllBtnRc = {};
    if (gFindOpen || gGotoOpen)
    {
        int bw = dpx(280), bh = dpx(34);
        int x1 = er.right - dpx(18), x0 = x1 - bw, y0 = er.top + dpx(12);
        RECT br{x0, y0, x1, y0 + bh};
        if (gFindOpen && gReplaceOpen)
        {
            RECT rr{x0, y0 + bh + dpx(12), x1, y0 + bh * 2 + dpx(12)};
            int btnY = rr.bottom + dpx(8), btnH = dpx(26);
            RECT bRep{x1 - dpx(138), btnY, x1 - dpx(60), btnY + btnH};
            RECT bAll{x1 - dpx(54), btnY, x1, btnY + btnH};
            RECT card{x0 - dpx(10), y0 - dpx(12), x1 + dpx(10), btnY + btnH + dpx(10)};
            drawShadow(dc, card, dpx(9));
            roundFill(dc, card, dpx(9), t.bgPanel, t.border);
            drawNotchedInput(dc, br, L"Find", gFindQuery, !gFocusReplace, t.bgPanel, t, 1);
            drawNotchedInput(dc, rr, L"Replace", gReplaceText, gFocusReplace, t.bgPanel, t, 10);
            roundFill(dc, bRep, dpx(6), t.bgEditor, t.border);
            roundFill(dc, bAll, dpx(6), t.accent);
            SelectObject(dc, gFontUI);
            SetTextColor(dc, t.text); DrawTextW(dc, L"Replace", -1, &bRep, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            SetTextColor(dc, t.bgEditor); DrawTextW(dc, L"All", -1, &bAll, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            gFindInputRc = br; gReplaceInputRc = rr; gReplaceBtnRc = bRep; gReplaceAllBtnRc = bAll;
            applyNoiseRect(card, dpx(9));
        }
        else
        {
            RECT card{x0 - dpx(10), y0 - dpx(12), x1 + dpx(10), y0 + bh + dpx(10)};
            drawShadow(dc, card, dpx(9));
            roundFill(dc, card, dpx(9), t.bgPanel, t.border);
            const std::wstring &q = gFindOpen ? gFindQuery : gGotoText;
            drawNotchedInput(dc, br, gFindOpen ? L"Find" : L"Go to line", q, true, t.bgPanel, t, gFindOpen ? 1 : 2);
            if (gFindOpen) gFindInputRc = br;
            applyNoiseRect(card, dpx(9));
        }
    }

    // Single-canvas Explorer sidebar (zero child HWNDs)
    gExpSbTrack = gExpSbThumb = {0, 0, 0, 0};
    if (gExpOpen && !gExpRoot.empty() && gExpRect.right > gExpRect.left)
    {
        RECT ef{gExpRect.left, topBarH(), gExpRect.right, gExpRect.bottom};
        fillRectFast(dc, ef, t.bgWindow);

        SelectObject(dc, gFontUI);
        SetTextColor(dc, t.muted);
        int bsz = dpx(24), step = dpx(26), by = (gExpHeadRect.top + gExpHeadRect.bottom - bsz) / 2;
        for (int b = 0; b < 3; b++)
        {
            int bx = gExpHeadRect.right - dpx(8) - (3 - b) * step + dpx(2);
            gExpBtns[b] = {bx, by, bx + bsz, by + bsz};
            bool hi = (gExpBtnHover == b || (b == 2 && gExpPromptMode == 4));
            COLORREF bgCol = hi ? t.lineHl : t.bgWindow;
            if (hi) roundFill(dc, gExpBtns[b], dpx(5), t.lineHl);
            {
                COLORREF ic = hi ? t.accent : t.muted;
                int cx = (gExpBtns[b].left + gExpBtns[b].right) / 2;
                int cy = (gExpBtns[b].top + gExpBtns[b].bottom) / 2;
                int lw = std::max(1, (int)lroundf(dpxf(1.0f)));
                HPEN hp = (lw > 1) ? CreatePen(PS_SOLID, lw, ic) : NULL;
                if (!hp) SetDCPenColor(dc, ic);
                HGDIOBJ oPen = SelectObject(dc, hp ? (HGDIOBJ)hp : GetStockObject(DC_PEN));
                if (b == 0) // New File: crisp pixel-snapped document + badge plus centered in 24x24
                {
                    int l = cx - dpx(5), r = cx + dpx(3), tp = cy - dpx(6), bt = cy + dpx(5), f = dpx(3);
                    MoveToEx(dc, l, tp, NULL); LineTo(dc, r - f, tp);
                    LineTo(dc, r, tp + f); LineTo(dc, r, bt);
                    LineTo(dc, l, bt); LineTo(dc, l, tp);
                    MoveToEx(dc, r - f, tp, NULL); LineTo(dc, r - f, tp + f); LineTo(dc, r, tp + f);
                    int px = cx + dpx(4), py = cy + dpx(4), a = dpx(2);
                    fillRectFast(dc, {px - a - 1, py - a - 1, px + a + 2, py + a + 2}, bgCol);
                    MoveToEx(dc, px - a, py, NULL); LineTo(dc, px + a + 1, py);
                    MoveToEx(dc, px, py - a, NULL); LineTo(dc, px, py + a + 1);
                }
                else if (b == 1) // New Folder: crisp pixel-snapped tabbed folder + badge plus centered in 24x24
                {
                    int l = cx - dpx(6), r = cx + dpx(5), tp = cy - dpx(5), bt = cy + dpx(5);
                    int t1 = l + dpx(4), t2 = l + dpx(6), mid = tp + dpx(2);
                    MoveToEx(dc, l, tp, NULL); LineTo(dc, t1, tp);
                    LineTo(dc, t2, mid); LineTo(dc, r, mid);
                    LineTo(dc, r, bt); LineTo(dc, l, bt); LineTo(dc, l, tp);
                    int px = cx + dpx(4), py = cy + dpx(4), a = dpx(2);
                    fillRectFast(dc, {px - a - 1, py - a - 1, px + a + 2, py + a + 2}, bgCol);
                    MoveToEx(dc, px - a, py, NULL); LineTo(dc, px + a + 1, py);
                    MoveToEx(dc, px, py - a, NULL); LineTo(dc, px, py + a + 1);
                }
                else // Find Files: crisp pixel-snapped magnifying glass centered in 24x24
                {
                    int ocx = cx - dpx(1), ocy = cy - dpx(1), r = std::max(3, dpx(4));
                    HGDIOBJ ob = SelectObject(dc, GetStockObject(NULL_BRUSH));
                    Ellipse(dc, ocx - r, ocy - r, ocx + r + 1, ocy + r + 1);
                    SelectObject(dc, ob);
                    int hx0 = ocx + (int)lround(r * 0.72), hy0 = ocy + (int)lround(r * 0.72);
                    int hx1 = cx + dpx(5), hy1 = cy + dpx(5);
                    MoveToEx(dc, hx0, hy0, NULL); LineTo(dc, hx1 + 1, hy1 + 1);
                }
                SelectObject(dc, oPen);
                if (hp) DeleteObject(hp);
            }
            if (hi) applyInkHalo(gExpBtns[b], bgCol, dpx(11), 1.15f);
        }
        RECT htr{gExpHeadRect.left + dpx(14), gExpHeadRect.top, gExpBtns[0].left - dpx(6), gExpHeadRect.bottom};
        DrawTextW(dc, L"EXPLORER", -1, &htr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        SetDCPenColor(dc, t.border);
        HGDIOBJ osp = SelectObject(dc, GetStockObject(DC_PEN));
        MoveToEx(dc, gExpHeadRect.left, gExpHeadRect.bottom - 1, NULL); LineTo(dc, gExpHeadRect.right, gExpHeadRect.bottom - 1);
        int sepX = (gSet.expSide == 1) ? gExpRect.left : (gExpRect.right - 1);
        MoveToEx(dc, sepX, topBarH(), NULL); LineTo(dc, sepX, gExpRect.bottom);
        SelectObject(dc, osp);

        int y0 = gExpHeadRect.bottom + dpx(4);
        gExpPromptRc = {0, 0, 0, 0};
        if (gExpPromptMode != 0)
        {
            const wchar_t *pl = (gExpPromptMode == 1) ? L"New File" : (gExpPromptMode == 2 ? L"New Folder" : (gExpPromptMode == 3 ? L"Rename" : L"Find Files"));
            RECT pb{gExpRect.left + dpx(8), y0 + dpx(8), gExpRect.right - dpx(8), y0 + dpx(36)};
            gExpPromptRc = {pb.left, pb.top - dpx(8), pb.right, pb.bottom};
            drawNotchedInput(dc, pb, pl, gExpPromptBuf, true, t.bgWindow, t, 3);
            y0 += dpx(44);
        }
        const auto &baseList = expActiveList();
        bool creatingInDir = (gExpPromptMode == 1 || gExpPromptMode == 2) && !gExpPromptParent.empty();
        // Inject a live flickering ghost preview row directly beneath gExpPromptParent (never touches gExpFlat/disk!)
        ExpEntry ghostEn{};
        struct DispRow { const ExpEntry *en; int flatIdx; bool isGhost; };
        static std::vector<DispRow> disp;
        disp.clear();
        disp.reserve(baseList.size() + (creatingInDir ? 1 : 0));
        bool ghostAdded = false;
        for (size_t i = 0; i < baseList.size(); i++)
        {
            disp.push_back({&baseList[i], (int)i, false});
            if (creatingInDir && !ghostAdded && baseList[i].dir &&
                _wcsicmp(baseList[i].path.c_str(), gExpPromptParent.c_str()) == 0)
            {
                ghostEn.dir = (gExpPromptMode == 2);
                ghostEn.open = false;
                ghostEn.depth = baseList[i].depth + 1;
                ghostEn.name = gExpPromptBuf.empty() ? (ghostEn.dir ? L"new folder..." : L"new file...") : gExpPromptBuf;
                ghostEn.path = joinPath(gExpPromptParent, ghostEn.name);
                disp.push_back({&ghostEn, -1, true});
                ghostAdded = true;
            }
        }
        int rowH = dpx(24);
        int vis = std::max(1, (int)((gExpRect.bottom - y0) / rowH));
        int maxExpS = std::max(0, (int)disp.size() - vis);
        gExpScroll = std::clamp(gExpScroll, 0, maxExpS);
        gExpScrollAnim = std::clamp(gExpScrollAnim, 0.0, (double)maxExpS);
        int expBase = (int)floor(gExpScrollAnim);
        int expOffY = (int)lround((gExpScrollAnim - expBase) * rowH);
        int expL = gExpRect.left + (gSet.expSide == 1 ? 1 : 0);
        int expR = gExpRect.right - (gSet.expSide == 0 ? 1 : 0);
        bool noExplicitSel = gExpSelSet.empty();
        bool expLight = isLightTheme();
        int expBarW = std::max(2, dpx(2));
        float ghostPulse = creatingInDir ? (0.5f + 0.5f * cosf((float)fmod(nowSec(), 1.35) / 1.35f * 6.2831853f)) : 1.0f;
        auto mixRgb = [](COLORREF a, COLORREF b, float f) {
            return RGB((int)(GetRValue(a) + (GetRValue(b) - GetRValue(a)) * f),
                       (int)(GetGValue(a) + (GetGValue(b) - GetGValue(a)) * f),
                       (int)(GetBValue(a) + (GetBValue(b) - GetBValue(a)) * f));
        };
        COLORREF expCurDimBg = mixRgb(t.bgWindow, t.selBg, 0.28f);
        COLORREF expHovRgb = mixRgb(t.bgWindow, expLight ? RGB(0, 0, 0) : RGB(255, 255, 255), expLight ? 0.055f : 0.07f);
        COLORREF expFocusBar = gExpFocus ? t.accent : mixRgb(t.bgWindow, t.accent, 0.45f);
        COLORREF expDimBar = mixRgb(t.bgWindow, t.accent, 0.45f);
        if (!gRowClipRgn) gRowClipRgn = CreateRectRgn(0, 0, 1, 1);
        SetRectRgn(gRowClipRgn, expL, y0, expR, gExpRect.bottom);
        SelectClipRgn(dc, gRowClipRgn);
        // Selected/active/ghost row fills: full-width anchored strip + crisp left edge accent bar
        for (int i = 0; i < vis + 2; i++)
        {
            int di = expBase + i;
            if (di >= (int)disp.size()) break;
            const auto &dr = disp[di];
            const auto &en = *dr.en;
            int ry = y0 + i * rowH - expOffY;
            if (dr.isGhost)
            {
                COLORREF gBg = mixRgb(t.bgWindow, t.lineHl, ghostPulse);
                fillRectFast(dc, {expL, ry, expR, ry + rowH}, gBg);
                COLORREF gBar = mixRgb(t.bgWindow, t.accent, ghostPulse);
                fillRectFast(dc, {expL, ry, expL + expBarW, ry + rowH}, gBar);
                continue;
            }
            bool isCur = !en.dir && !ed.path.empty() && _wcsicmp(en.path.c_str(), ed.path.c_str()) == 0;
            bool isSel = isExpSelected(en.path);
            bool isSelBar = isSel || (noExplicitSel && isCur);
            bool isCreateDst = creatingInDir && en.dir && _wcsicmp(en.path.c_str(), gExpPromptParent.c_str()) == 0;
            if (isSelBar)
            {
                fillRectFast(dc, {expL, ry, expR, ry + rowH}, t.selBg);
                fillRectFast(dc, {expL, ry, expL + expBarW, ry + rowH}, isSel ? expFocusBar : expDimBar);
            }
            else if (isCur)
                fillRectFast(dc, {expL, ry, expR, ry + rowH}, expCurDimBg);
            else if (isCreateDst)
                fillRectFast(dc, {expL, ry, expR, ry + rowH}, t.lineHl);
        }
        {
            Graphics expG(dc); expG.SetSmoothingMode(SmoothingModeAntiAlias);
            expG.SetClip(Rect(expL, y0, std::max(0, expR - expL), std::max(0, (int)(gExpRect.bottom - y0))));
            // Single smooth inset rounded hover pill (translucent, borderless, clear of the left selection bar)
            if (gExpSlide.a > 0.01f && gExpSlide.w > 1.0f && !creatingInDir)
            {
                BYTE maxA = expLight ? 14 : 18;
                BYTE al = (BYTE)std::min(255, (int)lroundf(gExpSlide.a * (float)maxA));
                SolidBrush sb(expLight ? Color(al, 0, 0, 0) : Color(al, 255, 255, 255));
                GraphicsPath hp;
                addRoundRectPath(hp, gExpSlide.x, gExpSlide.y, gExpSlide.w, gExpSlide.h, gExpSlide.r);
                expG.FillPath(&sb, &hp);
            }
            SetDCPenColor(dc, t.muted);
            for (int i = 0; i < vis + 2; i++)
            {
                int di = expBase + i;
                if (di >= (int)disp.size()) break;
                const auto &dr = disp[di];
                const auto &en = *dr.en;
                int ry = y0 + i * rowH - expOffY;
                int ix = gExpRect.left + dpx(12) + en.depth * dpx(14);
                int cy = ry + rowH / 2;
                int isz = dpx(16);
                if (dr.isGhost)
                {
                    COLORREF gTxt = mixRgb(t.bgWindow, gExpPromptBuf.empty() ? t.muted : t.accent, 0.20f + 0.80f * ghostPulse);
                    ThemeColors gt = t;
                    gt.accent = gTxt; gt.text = gTxt; gt.muted = mixRgb(t.bgWindow, t.muted, 0.20f + 0.80f * ghostPulse);
                    drawFileIcon(dc, en.name, en.dir, false, ix + dpx(7), cy - isz / 2, isz, gt, false, &expG);
                    SetTextColor(dc, gTxt);
                    RECT tr{ix + dpx(7) + isz + dpx(6), ry, gExpRect.right - dpx(10), ry + rowH};
                    DrawTextW(dc, en.name.c_str(), -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
                    continue;
                }
                int idx = dr.flatIdx;
                bool isCur = !en.dir && !ed.path.empty() && _wcsicmp(en.path.c_str(), ed.path.c_str()) == 0;
                bool isSel = isExpSelected(en.path);
                bool brightRow = isSel || (noExplicitSel && isCur);
                COLORREF rowBg = brightRow ? t.selBg : (isCur ? expCurDimBg : (idx == gExpHover ? expHovRgb : t.bgWindow));
                if (en.dir)
                {
                    HGDIOBJ ocp = SelectObject(dc, GetStockObject(DC_PEN));
                    int c = dpx(3);
                    if (en.open) { MoveToEx(dc, ix - c, cy - c / 2, NULL); LineTo(dc, ix, cy + c / 2 + 1); LineTo(dc, ix + c + 1, cy - c / 2 - 1); }
                    else         { MoveToEx(dc, ix - c / 2, cy - c, NULL); LineTo(dc, ix + c / 2 + 1, cy); LineTo(dc, ix - c / 2 - 1, cy + c + 1); }
                    SelectObject(dc, ocp);
                }
                drawFileIcon(dc, en.name, en.dir, en.open, ix + dpx(7), cy - isz / 2, isz, t, brightRow, &expG);
                SetTextColor(dc, brightRow ? selTextCol() : (en.dir ? t.accent : t.text));
                RECT tr{ix + dpx(7) + isz + dpx(6), ry, gExpRect.right - dpx(10), ry + rowH};
                DrawTextW(dc, en.name.c_str(), -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
                if (!creatingInDir && idx == gExpHover)
                {
                    RECT inkRc{ix - dpx(6), ry + 1, gExpRect.right - dpx(10), ry + rowH - 1};
                    applyInkHalo(inkRc, rowBg, dpx(10), 1.3f);
                }
            }
        }
        SelectClipRgn(dc, NULL);
        // Explorer sleek monochrome scrollbar
        if ((int)disp.size() > vis && gExpRect.bottom - y0 > dpx(8))
        {
            int sbW = dpx(5), sbX = gExpRect.right - sbW - dpx(4);
            int trackH = gExpRect.bottom - y0;
            gExpSbTrack = {sbX - dpx(3), y0, gExpRect.right, gExpRect.bottom};
            int thH = std::min(trackH, std::max(dpx(24), trackH * vis / (int)disp.size()));
            int maxS = std::max(1, (int)disp.size() - vis);
            int thY = y0 + (int)((trackH - thH) * std::clamp(gExpScrollAnim / maxS, 0.0, 1.0));
            gExpSbThumb = {sbX, thY, sbX + sbW, thY + thH};
            Graphics sbg(dc); sbg.SetSmoothingMode(SmoothingModeAntiAlias);
            GraphicsPath gp; addRoundRectPath(gp, (float)sbX, (float)thY, (float)sbW, (float)thH, (float)(sbW / 2.0f));
            SolidBrush sb(sbThumbColor(gSbHover == 2 || gExpSbDrag));
            sbg.FillPath(&sb, &gp);
        }

        if (gExpDockActive)
        {
            Graphics dg(dc);
            int pw = std::min(dpx(260), w / 3);
            RECT pr = (gExpDockPreview == 0) ? RECT{0, topBarH(), pw, h} : RECT{w - pw, topBarH(), w, h};
            SolidBrush df(isLightTheme() ? Color(32, 0, 0, 0) : Color(45, 255, 255, 255));
            Pen dp(isLightTheme() ? Color(140, 0, 0, 0) : Color(180, 255, 255, 255), 2.0f);
            dg.FillRectangle(&df, (float)pr.left, (float)pr.top, (float)(pr.right - pr.left), (float)(pr.bottom - pr.top));
            dg.DrawRectangle(&dp, (float)pr.left + 1.0f, (float)pr.top + 1.0f, (float)(pr.right - pr.left) - 2.0f, (float)(pr.bottom - pr.top) - 2.0f);
        }
        applyNoiseRect({gExpRect.left, gExpHeadRect.bottom, gExpRect.right, gExpRect.bottom}, 0, (int)lround(gExpScrollAnim * dpx(24)));
    }

    // Secondary Panel (OUTPUT + live TERMINAL, zero child HWNDs, NO PROBLEMS tab)
    if (gSecOpen && gSecRect.right > gSecRect.left && gSecRect.bottom > gSecRect.top)
    {
        fillRectFast(dc, gSecRect, t.bgWindow);
        // Header strip separators (flush with Explorer when docked Left/Right)
        SetDCPenColor(dc, t.border);
        HGDIOBJ osp = SelectObject(dc, GetStockObject(DC_PEN));
        MoveToEx(dc, gSecHeadRect.left, gSecHeadRect.bottom - 1, NULL); LineTo(dc, gSecHeadRect.right, gSecHeadRect.bottom - 1);
        if (gSet.secDock == 0) { MoveToEx(dc, gSecRect.left, gSecRect.top, NULL); LineTo(dc, gSecRect.right, gSecRect.top); }
        else if (gSet.secDock == 1) { MoveToEx(dc, gSecRect.left, gSecRect.bottom - 1, NULL); LineTo(dc, gSecRect.right, gSecRect.bottom - 1); }
        else if (gSet.secDock == 2) { MoveToEx(dc, gSecRect.right - 1, gSecRect.top, NULL); LineTo(dc, gSecRect.right - 1, gSecRect.bottom); }
        else { MoveToEx(dc, gSecRect.left, gSecRect.top, NULL); LineTo(dc, gSecRect.left, gSecRect.bottom); }
        SelectObject(dc, osp);

        SelectObject(dc, gFontUI);
        static const wchar_t *tabs[2] = {L"OUTPUT", L"TERMINAL"};
        static const int tabOrder[2] = {1, 0}; // visual order: TERMINAL first, OUTPUT second
        int tx = gSecHeadRect.left + dpx(12);
        for (int tk = 0; tk < 2; tk++)
        {
            int ti = tabOrder[tk];
            SIZE sz{}; GetTextExtentPoint32W(dc, tabs[ti], (int)wcslen(tabs[ti]), &sz);
            gSecTabRc[ti] = {tx, gSecHeadRect.top, tx + sz.cx + dpx(12), gSecHeadRect.bottom};
            bool act = (gSecTab == ti);
            SetTextColor(dc, (act || gSecHover == ti) ? t.text : t.muted);
            DrawTextW(dc, tabs[ti], -1, &gSecTabRc[ti], DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            if (act || gSecHover == ti)
            {
                RECT sr{gSecTabRc[ti].left + dpx(2), gSecTabRc[ti].top + dpx(2), gSecTabRc[ti].right - dpx(2), gSecTabRc[ti].bottom - dpx(3)};
                applyInkHalo(sr, t.bgWindow, dpx(10), 1.35f);
            }
            if (act)
            {
                RECT ur{gSecTabRc[ti].left + dpx(4), gSecHeadRect.bottom - dpx(2), gSecTabRc[ti].right - dpx(4), gSecHeadRect.bottom};
                fillRectFast(dc, ur, t.accent);
                applyInkHalo(ur, t.bgWindow, dpx(8), 0.7f);
            }
            tx = gSecTabRc[ti].right + dpx(6);
        }
        int cs = dpx(24);
        gSecCloseRc = {gSecHeadRect.right - dpx(8) - cs, (gSecHeadRect.top + gSecHeadRect.bottom - cs) / 2,
                       gSecHeadRect.right - dpx(8), (gSecHeadRect.top + gSecHeadRect.bottom + cs) / 2};
        gSecShellRc = {};
        gTermAddRc = {};
        gTermRailRc = {};
        for (int i = 0; i < kMaxTermTabs; i++) { gTermTabRc[i] = {}; gTermTabCloseRc[i] = {}; }
        bool showTermRail = false;
        int railW = 0;
        if (gSecTab == 1)
        {
            TermTab &tb = curTerm();
            if (tb.shellLabel == L"Shell" && !gTermShells.empty())
            {
                std::wstring want = tb.shellId.empty() ? gSet.termShell : tb.shellId;
                tb.shellLabel = gTermShells[0].label;
                for (const auto &s : gTermShells)
                    if (!want.empty() && _wcsicmp(s.id.c_str(), want.c_str()) == 0) { tb.shellLabel = s.label; break; }
            }
            // Right-aligned controls on header strip: [Shell ▾] [+] [×] (keeps OUTPUT | TERMINAL unmistakable!)
            int rxEnd = gSecCloseRc.left - dpx(6);
            if ((int)gTermTabs.size() < kMaxTermTabs)
            {
                int addSz = dpx(24);
                int ay0 = (gSecHeadRect.top + gSecHeadRect.bottom - addSz) / 2;
                if (rxEnd - addSz > gSecTabRc[0].right + dpx(8))
                {
                    gTermAddRc = {rxEnd - addSz, ay0, rxEnd, ay0 + addSz};
                    if (gSecHover == 4) roundFill(dc, gTermAddRc, dpx(5), t.lineHl, t.border);
                    SetDCPenColor(dc, gSecHover == 4 ? t.accent : t.muted);
                    HGDIOBJ op2 = SelectObject(dc, GetStockObject(DC_PEN));
                    int ax = (gTermAddRc.left + gTermAddRc.right) / 2, ay = (gTermAddRc.top + gTermAddRc.bottom) / 2, ar = dpx(4);
                    MoveToEx(dc, ax - ar, ay, NULL); LineTo(dc, ax + ar + 1, ay);
                    MoveToEx(dc, ax, ay - ar, NULL); LineTo(dc, ax, ay + ar + 1);
                    SelectObject(dc, op2);
                    if (gSecHover == 4) applyInkHalo(gTermAddRc, t.lineHl, dpx(10), 1.35f);
                    rxEnd = gTermAddRc.left - dpx(6);
                }
            }
            std::wstring slbl = tb.shellLabel + L"  \u25BE";
            SIZE ssz{}; GetTextExtentPoint32W(dc, slbl.c_str(), (int)slbl.size(), &ssz);
            int sw2 = ssz.cx + dpx(20), sh2 = dpx(24);
            int sx1 = rxEnd, sx0 = sx1 - sw2;
            int sy0 = (gSecHeadRect.top + gSecHeadRect.bottom - sh2) / 2;
            if (sx0 > gSecTabRc[0].right + dpx(8))
            {
                gSecShellRc = {sx0, sy0, sx1, sy0 + sh2};
                roundFill(dc, gSecShellRc, dpx(5), gSecHover == 3 ? t.lineHl : t.bgEditor, t.border);
                SetTextColor(dc, gSecHover == 3 ? t.text : t.muted);
                DrawTextW(dc, slbl.c_str(), -1, &gSecShellRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                if (gSecHover == 3) applyInkHalo(gSecShellRc, t.lineHl, dpx(10), 1.35f);
            }
            // VS Code-style right-side vertical session sidebar when > 1 terminal tab (never confused with OUTPUT/TERMINAL!)
            if (gTermTabs.size() > 1)
            {
                railW = std::min(dpx(124), std::max(dpx(76), (int)(gSecRect.right - gSecRect.left) / 3));
                gTermRailRc = {gSecRect.right - railW, gSecHeadRect.bottom, gSecRect.right - (gSet.secDock == 2 ? 1 : 0), gSecRect.bottom - (gSet.secDock == 1 ? 1 : 0)};
                showTermRail = (gTermRailRc.right > gTermRailRc.left + dpx(40));
                if (showTermRail)
                {
                    fillRectFast(dc, gTermRailRc, t.bgPanel);
                    SetDCPenColor(dc, t.border);
                    HGDIOBJ ol = SelectObject(dc, GetStockObject(DC_PEN));
                    MoveToEx(dc, gTermRailRc.left, gTermRailRc.top, NULL);
                    LineTo(dc, gTermRailRc.left, gTermRailRc.bottom);
                    SelectObject(dc, ol);
                    int rRowH = dpx(24), rY = gTermRailRc.top + dpx(4);
                    for (int ti = 0; ti < (int)gTermTabs.size() && ti < kMaxTermTabs; ti++)
                    {
                        if (rY + rRowH > gTermRailRc.bottom - dpx(2)) break;
                        auto &tab = *gTermTabs[ti];
                        if (tab.shellLabel == L"Shell" && !gTermShells.empty())
                        {
                            std::wstring want = tab.shellId.empty() ? gSet.termShell : tab.shellId;
                            tab.shellLabel = gTermShells[0].label;
                            for (const auto &s : gTermShells)
                                if (!want.empty() && _wcsicmp(s.id.c_str(), want.c_str()) == 0) { tab.shellLabel = s.label; break; }
                        }
                        RECT rr{gTermRailRc.left + 1, rY, gTermRailRc.right, rY + rRowH};
                        gTermTabRc[ti] = rr;
                        bool act = (ti == gTermIdx);
                        bool hov = (gSecHover == 10 + ti || gSecHover == 20 + ti);
                        if (act || hov) fillRectFast(dc, rr, act ? t.selBg : t.lineHl);
                        if (act) fillRectFast(dc, {rr.left, rr.top, rr.left + dpx(2), rr.bottom}, t.accent);
                        bool showX = (act || hov);
                        std::wstring rlbl = std::to_wstring(ti + 1) + L"  " + shortShellLabel(tab.shellLabel);
                        RECT tr2{rr.left + dpx(10), rr.top, rr.right - (showX ? dpx(22) : dpx(6)), rr.bottom};
                        SetTextColor(dc, act ? selTextCol() : (hov ? t.text : t.muted));
                        DrawTextW(dc, rlbl.c_str(), -1, &tr2, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
                        if (showX)
                        {
                            int xs = dpx(18);
                            gTermTabCloseRc[ti] = {rr.right - dpx(4) - xs, rr.top + (rRowH - xs) / 2, rr.right - dpx(4), rr.top + (rRowH + xs) / 2};
                            SetDCPenColor(dc, gSecHover == 20 + ti ? t.accent : (act ? selTextCol() : t.muted));
                            HGDIOBJ ox = SelectObject(dc, GetStockObject(DC_PEN));
                            int xx = (gTermTabCloseRc[ti].left + gTermTabCloseRc[ti].right) / 2;
                            int xy = (gTermTabCloseRc[ti].top + gTermTabCloseRc[ti].bottom) / 2;
                            int xr = dpx(3);
                            MoveToEx(dc, xx - xr, xy - xr, NULL); LineTo(dc, xx + xr + 1, xy + xr + 1);
                            MoveToEx(dc, xx + xr, xy - xr, NULL); LineTo(dc, xx - xr - 1, xy + xr + 1);
                            SelectObject(dc, ox);
                        }
                        rY += rRowH;
                    }
                }
            }
        }
        if (gSecHover == 2) roundFill(dc, gSecCloseRc, dpx(4), t.lineHl);
        {
            SetDCPenColor(dc, gSecHover == 2 ? t.accent : t.muted);
            HGDIOBJ oxp = SelectObject(dc, GetStockObject(DC_PEN));
            int cx = (gSecCloseRc.left + gSecCloseRc.right) / 2, cy = (gSecCloseRc.top + gSecCloseRc.bottom) / 2, r = dpx(4);
            MoveToEx(dc, cx - r, cy - r, NULL); LineTo(dc, cx + r + 1, cy + r + 1);
            MoveToEx(dc, cx + r, cy - r, NULL); LineTo(dc, cx - r - 1, cy + r + 1);
            SelectObject(dc, oxp);
        }
        if (gSecHover == 2) applyInkHalo(gSecCloseRc, t.lineHl, dpx(11), 1.45f);

        // Console body (wrapped visual rows, zero-copy indexing into lines!)
        int bodyTop = gSecHeadRect.bottom + dpx(6);
        int bodyBot = gSecRect.bottom - dpx(6);
        int bodyLeft = gSecRect.left + dpx(12);
        int bodyRight = (showTermRail ? gTermRailRc.left : gSecRect.right) - dpx(12);
        int lh = std::max(dpx(16), gLineH - dpx(2));
        TermTab *actTb = (gSecTab == 1) ? &curTerm() : NULL;
        auto &lines = actTb ? actTb->lines : gOutLines;
        std::wstring &inp = actTb ? actTb->input : gOutInput;
        double &sc = actTb ? actTb->scroll : gOutScroll;
        double &scAnim = actTb ? actTb->scrollAnim : gOutScrollAnim;
        bool &autoSc = actTb ? actTb->autoScroll : gOutAutoScroll;
        ConsoleSel &sel = actTb ? actTb->sel : gOutSel;
        int vis = std::max(1, (bodyBot - bodyTop) / lh);
        bool showInp = (gSecTab == 1) || (gSecTab == 0 && gRunning);
        bool appendNew = showInp && !(gSecTab == 1 && !lines.empty());
        bool focused = (gSecFocus == (gSecTab == 1 ? 2 : 1)) && (GetFocus() == hMain);
        int totalLogical = (int)lines.size() + (appendNew ? 1 : 0);
        SelectObject(dc, gFontCode);
        static int sAdvFontPt = -1, sAdvDpi = -1;
        static double sAdvVal = 8.0;
        if (sAdvFontPt != gFontPt || sAdvDpi != gDpi)
        {
            SIZE sw{};
            GetTextExtentPoint32W(dc, L"MMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMM", 64, &sw);
            sAdvVal = (sw.cx > 8) ? (sw.cx / 64.0) : (double)std::max(1, gCharW);
            sAdvFontPt = gFontPt; sAdvDpi = gDpi;
        }
        double adv = sAdvVal;
        int wrapCols = std::max(8, (int)((bodyRight - bodyLeft - dpx(2)) / adv));
        struct ConsoleRow { int srcIdx, col0, len; bool muted, isInp; };
        static std::vector<ConsoleRow> rows;
        static uint64_t sRowVer = 0, sRowTermGen = 0;
        static size_t sRowLines = 0; static int sRowTab = -1, sRowCols = -1, sRowInpRow = -1, sRowInpStart = -1;
        static bool sRowWrap = true, sRowShowInp = false; static std::wstring sRowInp;
        uint64_t actGen = actTb ? actTb->gen : 0;
        bool fullWrap = (sRowVer != gSecVer || sRowLines != lines.size() || sRowTab != gSecTab || sRowTermGen != actGen ||
                         sRowCols != wrapCols || sRowWrap != gSet.wordWrap || sRowShowInp != showInp ||
                         (gSecRowMap.empty() && totalLogical > 0));
        bool inpOnly = (!fullWrap && sRowInp != inp);
        auto isMutedLine = [](const std::wstring &s) {
            return s.rfind(L"[exit ", 0) == 0 || s.rfind(L"[compile failed", 0) == 0;
        };
        auto addWrapped = [&](const std::wstring &ln, bool muted, int srcIdx, bool isInp) {
            int n = (int)ln.size();
            if (!gSet.wordWrap || n <= wrapCols || n > 20000)
            { rows.push_back({srcIdx, 0, n, muted, isInp}); return; }
            int c0 = 0;
            while (c0 < n)
            {
                int rem = n - c0;
                if (rem <= wrapCols) { rows.push_back({srcIdx, c0, rem, muted, isInp}); break; }
                int cut = c0 + wrapCols;
                int sp = cut;
                while (sp > c0 + wrapCols / 2 && ln[sp] != L' ' && ln[sp] != L'\t') sp--;
                if (ln[sp] == L' ' || ln[sp] == L'\t') cut = sp + 1;
                if (cut < n && cut > c0 + 1 && isLowSurrogate(ln[cut]) && isHighSurrogate(ln[cut - 1])) cut--;
                rows.push_back({srcIdx, c0, cut - c0, muted, isInp});
                c0 = cut;
            }
        };
        int inpRowLast = sRowInpRow;
        if (fullWrap)
        {
            sRowVer = gSecVer; sRowLines = lines.size(); sRowTab = gSecTab; sRowTermGen = actGen; sRowCols = wrapCols;
            sRowWrap = gSet.wordWrap; sRowShowInp = showInp; sRowInp = inp;
            rows.clear();
            gSecInpCopy.clear();
            gSecPromptLen = 0; gSecInpSrcIdx = -1;
            sRowInpStart = -1;
            inpRowLast = -1;
            for (int li = 0; li < totalLogical; li++)
            {
                const std::wstring *pLn = (li < (int)lines.size()) ? &lines[li] : NULL;
                if (showInp && li == totalLogical - 1)
                {
                    sRowInpStart = (int)rows.size();
                    gSecInpCopy.clear();
                    if (!appendNew && pLn) { gSecInpCopy += *pLn; gSecPromptLen = (int)pLn->size(); }
                    gSecInpCopy += inp;
                    gSecInpSrcIdx = li;
                    addWrapped(gSecInpCopy, pLn && isMutedLine(*pLn), li, true);
                    inpRowLast = (int)rows.size() - 1;
                }
                else if (pLn)
                    addWrapped(*pLn, isMutedLine(*pLn), li, false);
            }
            sRowInpRow = inpRowLast;
            gSecRowMap.resize(rows.size());
            for (size_t ri = 0; ri < rows.size(); ri++)
                gSecRowMap[ri] = {rows[ri].srcIdx, rows[ri].col0, rows[ri].len};
        }
        else if (inpOnly && showInp && sRowInpStart >= 0 && sRowInpStart <= (int)rows.size())
        {
            sRowInp = inp;
            int li = totalLogical - 1;
            const std::wstring *pLn = (!appendNew && li >= 0 && li < (int)lines.size()) ? &lines[li] : NULL;
            rows.resize((size_t)sRowInpStart);
            gSecInpCopy.clear();
            if (pLn) { gSecInpCopy += *pLn; gSecPromptLen = (int)pLn->size(); }
            else gSecPromptLen = 0;
            gSecInpCopy += inp;
            gSecInpSrcIdx = li;
            addWrapped(gSecInpCopy, pLn && isMutedLine(*pLn), li, true);
            inpRowLast = (int)rows.size() - 1;
            sRowInpRow = inpRowLast;
            gSecRowMap.resize(rows.size());
            for (size_t ri = (size_t)sRowInpStart; ri < rows.size(); ri++)
                gSecRowMap[ri] = {rows[ri].srcIdx, rows[ri].col0, rows[ri].len};
        }
        int totalRows = (int)rows.size();
        int maxS = std::max(0, totalRows - vis);
        if (autoSc)
        {
            sc = (double)maxS;
            if ((double)maxS - scAnim > vis) scAnim = (double)maxS;
            autoSc = false;
        }
        sc = std::clamp(sc, 0.0, (double)maxS);
        scAnim = std::clamp(scAnim, 0.0, (double)maxS);
        int secBase = (int)floor(scAnim);
        int secOffY = (int)lround((scAnim - secBase) * lh);
        gSecBodyTop = bodyTop; gSecBodyBot = bodyBot; gSecBodyLeft = bodyLeft; gSecBodyRight = bodyRight;
        gSecLineH = lh; gSecScrollDrawn = secBase; gSecOffY = secOffY; gSecAdv = adv;
        bool hasCSel = sel.active && !(sel.anc == sel.cur);
        ConsolePos sa = sel.anc, sb = sel.cur;
        if (sb < sa) std::swap(sa, sb);
        SetTextAlign(dc, TA_LEFT | TA_TOP);
        if (!gRowClipRgn) gRowClipRgn = CreateRectRgn(0, 0, 1, 1);
        SetRectRgn(gRowClipRgn, bodyLeft, bodyTop, bodyRight, bodyBot);
        SelectClipRgn(dc, gRowClipRgn);
        for (int i = 0; i < vis + 2 && secBase + i < totalRows; i++)
        {
            const auto &row = rows[secBase + i];
            int ry = bodyTop + i * lh - secOffY;
            if (hasCSel && row.srcIdx >= sa.row && row.srcIdx <= sb.row)
            {
                int cStart = (row.srcIdx == sa.row) ? sa.col : row.col0;
                int cEnd = (row.srcIdx == sb.row) ? sb.col : (row.col0 + row.len);
                cStart = std::max(cStart, row.col0);
                cEnd = std::min(cEnd, row.col0 + row.len);
                if (cEnd > cStart || (row.srcIdx < sb.row && cStart <= row.col0 + row.len && row.col0 + row.len == cEnd))
                {
                    int x0 = bodyLeft + (int)lround((cStart - row.col0) * adv);
                    int x1 = bodyLeft + (int)lround((cEnd - row.col0) * adv);
                    if (row.srcIdx < sb.row && cEnd == row.col0 + row.len && x1 - x0 < dpx(6)) x1 = x0 + dpx(6);
                    if (x1 > x0) fillRectFast(dc, {x0, ry, std::min(bodyRight, x1), ry + lh}, t.selBg);
                }
            }
            if (row.len <= 0) continue;
            if (!row.isInp && (row.srcIdx < 0 || row.srcIdx >= (int)lines.size())) continue;
            const std::wstring *rs = row.isInp ? &gSecInpCopy : &lines[row.srcIdx];
            if (row.col0 >= (int)rs->size()) continue;
            int rlen = std::min(row.len, (int)rs->size() - row.col0);
            drawConsoleLine(dc, rs->data() + row.col0, rlen, row.col0, bodyLeft, ry, t, row.muted, bodyRight, gSecTab == 1);
        }
        SelectClipRgn(dc, NULL);
        if (focused && showInp && inpRowLast >= secBase && inpRowLast <= secBase + vis + 1 && !rows.empty())
        {
            const auto &cr = rows[inpRowLast];
            float cx = (float)(bodyLeft + ((int)gSecInpCopy.size() - cr.col0) * adv);
            float cy = (float)(bodyTop + (inpRowLast - secBase) * lh - secOffY + (lh - gCaretH) / 2 + dpx(1));
            RECT clip{bodyLeft, bodyTop, bodyRight, bodyBot};
            drawInputCaret(dc, gSecTab == 1 ? 7 : 6, cx, cy, (float)gCaretW, (float)gCaretH, t.text, clip);
        }

        if (gSecDockActive)
        {
            Graphics dg(dc);
            int b = IsZoomed(hMain) ? 0 : 1;
            int sx = (gSet.expSide == 0) ? (b + expWpx()) : b;
            int ex = (gSet.expSide == 1) ? (w - b - expWpx()) : (w - b);
            int ww = ex - sx, wh = (h - b) - topBarH();
            RECT pr{};
            if (gSecDockPreview == 0) pr = {sx, h - b - wh / 3, ex, h - b};
            else if (gSecDockPreview == 1) pr = {sx, topBarH(), ex, topBarH() + wh / 3};
            else if (gSecDockPreview == 2) pr = {sx, topBarH(), sx + ww / 3, h - b};
            else pr = {ex - ww / 3, topBarH(), ex, h - b};
            SolidBrush df(isLightTheme() ? Color(32, 0, 0, 0) : Color(45, 255, 255, 255));
            Pen dp(isLightTheme() ? Color(140, 0, 0, 0) : Color(180, 255, 255, 255), 2.0f);
            dg.FillRectangle(&df, (float)pr.left, (float)pr.top, (float)(pr.right - pr.left), (float)(pr.bottom - pr.top));
            dg.DrawRectangle(&dp, (float)pr.left + 1.0f, (float)pr.top + 1.0f, (float)(pr.right - pr.left) - 2.0f, (float)(pr.bottom - pr.top) - 2.0f);
        }
        applyNoiseRect({gSecRect.left, gSecHeadRect.bottom, gSecRect.right, gSecRect.bottom}, 0, (int)lround(scAnim * lh));
    }

    // Built-in rounded Keyboard Shortcuts modal (Ctrl+K) — dynamically shows active keymap
    if (gShortcutsOpen)
    {
        const KeymapDef &km = KM();
        int pw = std::min(dpx(660), w - dpx(40)), ph = std::min(dpx(430), std::max(dpx(200), h - dpx(24)));
        int px = (w - pw) / 2, py = (h - ph) / 2;
        gShortcutsRc = {px, py, px + pw, py + ph};
        drawShadow(dc, gShortcutsRc, dpx(10));
        roundFill(dc, gShortcutsRc, dpx(10), t.bgPanel, t.border);
        SelectObject(dc, gFontBold);
        SetTextColor(dc, t.text);
        std::wstring sht = std::wstring(L"Keyboard Shortcuts  \u00B7  ") + km.name;
        RECT hr{px + dpx(20), py + dpx(16), px + pw - dpx(20), py + dpx(40)};
        DrawTextW(dc, sht.c_str(), -1, &hr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        const wchar_t *keys[][2] = {
            {L"Ctrl+N", L"New file"}, {L"Ctrl+O", L"Open file"},
            {L"Ctrl+Shift+O", L"Open folder"}, {km.quickOpen.label, L"Quick switch"},
            {L"Ctrl+S", L"Save file"}, {km.explorer.label, L"Toggle Explorer"},
            {km.panel.label, L"Secondary panel"}, {km.run.label, L"Compile & Run"},
            {km.settings.label, L"Settings"}, {L"Ctrl+K", L"Shortcuts menu"},
            {L"Ctrl+T", L"Cycle theme"}, {km.find.label, L"Find"},
            {km.replace.label, L"Find & Replace"}, {km.gotoLine.label, L"Go to line"},
            {km.comment.label, L"Toggle comment"}, {km.dupLine.label, L"Duplicate line"},
            {km.delLine.label, L"Delete line"}, {km.moveUp.label, L"Move line up"},
            {km.moveDn.label, L"Move line down"}, {L"Ctrl++ / - / 0", L"Zoom / Reset"}
        };
        SelectObject(dc, gFontUI);
        int colW = (pw - dpx(40)) / 2, rh = dpx(32);
        for (int i = 0; i < 20; i++)
        {
            int cx = px + dpx(20) + (i % 2) * colW;
            int cy = py + dpx(54) + (i / 2) * rh;
            RECT kr{cx, cy, cx + dpx(150), cy + rh};
            RECT dr{cx + dpx(158), cy, cx + colW - dpx(8), cy + rh};
            SetTextColor(dc, t.accent);
            DrawTextW(dc, keys[i][0], -1, &kr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            SetTextColor(dc, t.text);
            DrawTextW(dc, keys[i][1], -1, &dr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        }
        applyNoiseRect(gShortcutsRc, dpx(10));
    }

    // Built-in rounded Settings panel (Ctrl+,)
    gSetHits.clear(); gSetDropHits.clear(); gThemeSubHits.clear();
    gSetDropBtnRc[0] = gSetDropBtnRc[1] = gSetDropRc = gThemeSubRc = {};
    if (gSettingsOpen)
    {
        int pw = std::min(dpx(640), w - dpx(40));
        int ph = std::min(dpx(584), std::max(dpx(260), h - dpx(24)));
        int px = (w - pw) / 2, py = (h - ph) / 2;
        gSetPanelRc = {px, py, px + pw, py + ph};
        drawShadow(dc, gSetPanelRc, dpx(10));
        roundFill(dc, gSetPanelRc, dpx(10), t.bgPanel, t.border);

        SelectObject(dc, gFontBold);
        SetTextColor(dc, t.text);
        RECT hr{px + dpx(20), py + dpx(12), px + pw - dpx(20), py + dpx(36)};
        DrawTextW(dc, L"Settings  (Ctrl+,)", -1, &hr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

        SelectObject(dc, gFontUI);
        int ry = py + dpx(44), rh = dpx(30);
        auto drawRow = [&](const wchar_t *label, const wchar_t *btnTxt, int id, bool active, bool disabled = false) {
            SetTextColor(dc, t.text);
            RECT lr{px + dpx(20), ry, px + pw - dpx(195), ry + rh};
            DrawTextW(dc, label, -1, &lr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            RECT br{px + pw - dpx(148), ry + dpx(3), px + pw - dpx(20), ry + rh - dpx(3)};
            COLORREF fill = disabled ? t.bgEditor
                                     : (active ? (gSetHover == id ? accentHoverCol() : t.accent)
                                               : (gSetHover == id ? t.lineHl : t.bgEditor));
            COLORREF brd = (active && !disabled) ? fill : t.border;
            roundFill(dc, br, dpx(6), fill, brd);
            SetTextColor(dc, disabled ? t.muted : (active ? t.bgEditor : t.text));
            DrawTextW(dc, btnTxt, -1, &br, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            if (!disabled && !active && gSetHover == id)
            {
                RECT sr{br.left + dpx(4), br.top + dpx(3), br.right - dpx(4), br.bottom - dpx(3)};
                applyInkHalo(sr, fill, dpx(9), 1.35f);
            }
            if (!disabled) gSetHits.push_back({br, id});
            ry += rh;
        };
        auto drawDropBtn = [&](const wchar_t *label, const std::wstring &valTxt, int id, int dropIdx) {
            SetTextColor(dc, t.text);
            RECT lr{px + dpx(20), ry, px + pw - dpx(230), ry + rh};
            DrawTextW(dc, label, -1, &lr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            RECT br{px + pw - dpx(214), ry + dpx(3), px + pw - dpx(20), ry + rh - dpx(3)};
            gSetDropBtnRc[dropIdx] = br;
            bool open = (gSetDrop == dropIdx + 1);
            COLORREF fill = (open || gSetHover == id) ? t.lineHl : t.bgEditor;
            roundFill(dc, br, dpx(6), fill, open ? t.accent : t.border);
            RECT tr{br.left + dpx(10), br.top, br.right - dpx(24), br.bottom};
            SetTextColor(dc, t.text);
            DrawTextW(dc, valTxt.c_str(), -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
            // Crisp chevron down
            int ccx = br.right - dpx(13), ccy = (br.top + br.bottom) / 2, cs = dpx(3);
            SetDCPenColor(dc, open ? t.text : t.muted);
            HGDIOBJ op = SelectObject(dc, GetStockObject(DC_PEN));
            MoveToEx(dc, ccx - cs, ccy - cs / 2, NULL); LineTo(dc, ccx, ccy + cs / 2 + 1); LineTo(dc, ccx + cs + 1, ccy - cs / 2 - 1);
            SelectObject(dc, op);
            if (gSetHover == id && !open) applyInkHalo(tr, fill, dpx(8), 1.15f);
            gSetHits.push_back({br, id});
            ry += rh;
        };
        auto drawSlider = [&](const wchar_t *label, int valPct, int minV, int maxV, const std::wstring &suffix, int id, int sIdx) {
            SetTextColor(dc, t.text);
            RECT lr{px + dpx(20), ry, px + pw - dpx(250), ry + rh};
            DrawTextW(dc, label, -1, &lr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            int cy = ry + rh / 2, th = dpx(18);
            RECT tr{px + pw - dpx(240), cy - th / 2, px + pw - dpx(66), cy + th / 2};
            gSliderRc[sIdx] = tr;
            int tw = std::max(1, (int)(tr.right - tr.left));
            float frac = std::clamp((float)(valPct - minV) / std::max(1, maxV - minV), 0.0f, 1.0f);
            int padK = dpx(6);
            int kx = tr.left + padK + (int)lround(frac * std::max(1, tw - padK * 2));
            {
                Graphics sg(dc);
                sg.SetSmoothingMode(SmoothingModeAntiAlias);
                float rad = (float)th * 0.5f;
                GraphicsPath gp;
                addRoundRectPath(gp, (float)tr.left, (float)tr.top, (float)tw, (float)th, rad);
                auto mixC = [](COLORREF a, COLORREF b, float f) {
                    return Color(255, (BYTE)(GetRValue(a) + (GetRValue(b) - GetRValue(a)) * f),
                                      (BYTE)(GetGValue(a) + (GetGValue(b) - GetGValue(a)) * f),
                                      (BYTE)(GetBValue(a) + (GetBValue(b) - GetBValue(a)) * f));
                };
                SolidBrush trBg(mixC(t.bgPanel, t.accent, 0.08f));
                sg.FillPath(&trBg, &gp);
                sg.SetClip(&gp);
                SolidBrush flBg(mixC(t.bgPanel, t.accent, 0.22f));
                sg.FillRectangle(&flBg, (float)tr.left, (float)tr.top, (float)(kx - tr.left), (float)th);
                sg.ResetClip();
                Pen bd(isLightTheme() ? Color(36, 0, 0, 0) : Color(36, 255, 255, 255), 1.0f);
                sg.DrawPath(&bd, &gp);
                // Vertical rounded-pill thumb
                float kw = (float)dpx(10), kh = (float)dpx(15);
                GraphicsPath kp;
                addRoundRectPath(kp, kx - kw * 0.5f, cy - kh * 0.5f, kw, kh, kw * 0.45f);
                SolidBrush kSh(Color(70, 0, 0, 0));
                GraphicsPath ksp;
                addRoundRectPath(ksp, kx - kw * 0.5f, cy - kh * 0.5f + 1.0f, kw, kh, kw * 0.45f);
                sg.FillPath(&kSh, &ksp);
                SolidBrush knob(Color(255, GetRValue(t.accent), GetGValue(t.accent), GetBValue(t.accent)));
                sg.FillPath(&knob, &kp);
            }
            if (gSetHover == id || gSetSliderDrag == id)
            {
                RECT kr{kx - dpx(7), cy - dpx(9), kx + dpx(7), cy + dpx(9)};
                applyInkHalo(kr, t.bgPanel, dpx(9), 0.7f);
            }
            SetTextColor(dc, t.muted);
            std::wstring vt = std::to_wstring(valPct) + suffix;
            RECT vr{px + pw - dpx(60), ry, px + pw - dpx(20), ry + rh};
            DrawTextW(dc, vt.c_str(), -1, &vr, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
            RECT hit{tr.left - dpx(4), ry + dpx(2), tr.right + dpx(4), ry + rh - dpx(2)};
            gSetHits.push_back({hit, id});
            ry += rh;
        };
        // Unified segmented stepper: [ value | - | + ]
        auto drawStepper = [&](const wchar_t *label, const std::wstring &valTxt, int idMinus, int idPlus) {
            SetTextColor(dc, t.text);
            RECT lr{px + dpx(20), ry, px + pw - dpx(155), ry + rh};
            DrawTextW(dc, label, -1, &lr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            RECT box{px + pw - dpx(148), ry + dpx(4), px + pw - dpx(20), ry + rh - dpx(4)};
            int bw = box.right - box.left, bh = box.bottom - box.top;
            int split1 = box.left + dpx(58), split2 = box.left + dpx(93);
            RECT bm{split1, box.top, split2, box.bottom};
            RECT bp{split2, box.top, box.right, box.bottom};
            {
                Graphics sg(dc);
                sg.SetSmoothingMode(SmoothingModeAntiAlias);
                GraphicsPath gp;
                addRoundRectPath(gp, (float)box.left, (float)box.top, (float)bw - 1.0f, (float)bh - 1.0f, (float)dpx(6));
                SolidBrush bg(Color(255, GetRValue(t.bgEditor), GetGValue(t.bgEditor), GetBValue(t.bgEditor)));
                sg.FillPath(&bg, &gp);
                sg.SetClip(&gp);
                SolidBrush hv(isLightTheme() ? Color(22, 0, 0, 0) : Color(38, 255, 255, 255));
                if (gSetHover == idMinus) sg.FillRectangle(&hv, bm.left, bm.top, bm.right - bm.left, bh);
                if (gSetHover == idPlus)  sg.FillRectangle(&hv, bp.left, bp.top, bp.right - bp.left, bh);
                sg.ResetClip();
                Pen bd(Color(255, GetRValue(t.border), GetGValue(t.border), GetBValue(t.border)), 1.0f);
                sg.DrawPath(&bd, &gp);
                sg.DrawLine(&bd, (float)split1, (float)box.top, (float)split1, (float)box.bottom - 1.0f);
                sg.DrawLine(&bd, (float)split2, (float)box.top, (float)split2, (float)box.bottom - 1.0f);
                Pen ic(Color(255, GetRValue(t.text), GetGValue(t.text), GetBValue(t.text)), 1.4f);
                float arm = (float)dpx(4), cy = (box.top + box.bottom) * 0.5f;
                float mcx = (bm.left + bm.right) * 0.5f, pcx = (bp.left + bp.right) * 0.5f;
                sg.DrawLine(&ic, mcx - arm, cy, mcx + arm, cy);
                sg.DrawLine(&ic, pcx - arm, cy, pcx + arm, cy);
                sg.DrawLine(&ic, pcx, cy - arm, pcx, cy + arm);
            }
            if (gSetHover == idMinus || gSetHover == idPlus)
            {
                const RECT &hrc = (gSetHover == idMinus) ? bm : bp;
                RECT sr{hrc.left + dpx(3), hrc.top + dpx(3), hrc.right - dpx(3), hrc.bottom - dpx(3)};
                int tgt = isLightTheme() ? 0 : 255;
                int wt = isLightTheme() ? 22 : 38;
                COLORREF hvBg = RGB(GetRValue(t.bgEditor) + (tgt - GetRValue(t.bgEditor)) * wt / 255,
                                    GetGValue(t.bgEditor) + (tgt - GetGValue(t.bgEditor)) * wt / 255,
                                    GetBValue(t.bgEditor) + (tgt - GetBValue(t.bgEditor)) * wt / 255);
                applyInkHalo(sr, hvBg, dpx(9), 1.45f);
            }
            SetTextColor(dc, t.text);
            RECT bv{box.left + dpx(10), box.top, split1 - dpx(4), box.bottom};
            DrawTextW(dc, valTxt.c_str(), -1, &bv, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            gSetHits.push_back({bm, idMinus});
            gSetHits.push_back({bp, idPlus});
            ry += rh;
        };
        drawDropBtn(L"Theme", themeDisplayLabel(gThemeIdx), 40, 0);
        drawDropBtn(L"Keymap", KM().name, 41, 1);
        drawStepper(L"Font Size", std::to_wstring(gFontPt) + L" pt", 2, 3);
        drawRow(L"Tab Size", gSet.tabSize == 2 ? L"2 spaces" : L"4 spaces", 4, false);
        drawStepper(L"Line Height", std::to_wstring(gSet.lineHeightPct) + L"%", 9, 11);
        static const wchar_t *cNames[3] = {L"Smooth", L"Classic", L"Solid"};
        drawRow(L"Caret Style", cNames[gSet.caretStyle], 10, true);
        drawRow(L"Word Wrap", gSet.wordWrap ? L"On" : L"Off", 13, gSet.wordWrap);
        drawRow(L"Halo Glow", isSynthwaveTheme() ? L"Built-in" : (gSet.haloMode ? L"On" : L"Off"), 14, gSet.haloMode && !isSynthwaveTheme(), isSynthwaveTheme());
        drawSlider(L"UI Glow", gSet.haloUiPct, 0, 200, L"%", 31, 0);
        drawRow(L"Film Noise", gSet.haloNoise ? L"On" : L"Off", 15, gSet.haloNoise);
        drawRow(L"Auto-Close Pairs", gSet.autoClose ? L"On" : L"Off", 5, gSet.autoClose);
        drawRow(L"Line Highlight", gSet.lineHl ? L"On" : L"Off", 6, gSet.lineHl);
        drawRow(L"Indent Guides", gSet.indentGuides ? L"On" : L"Off", 7, gSet.indentGuides);
        drawRow(L"Bracket Match", gSet.bracketMatch ? L"On" : L"Off", 8, gSet.bracketMatch);

        // Editable Compiler path & flags rows with notched floating labels
        ry += dpx(12);
        RECT cb{px + dpx(20), ry, px + pw - dpx(20), ry + dpx(36)};
        std::wstring showC = gCompEditing ? gCompEditBuf : (gSet.compiler.empty() ? gCompilerPath : gSet.compiler);
        drawNotchedInput(dc, cb, L"Compiler (auto / g++.exe)", showC, gCompEditing, t.bgPanel, t, 4);
        gSetHits.push_back({cb, 12});
        ry += dpx(50);
        RECT fb{px + dpx(20), ry, px + pw - dpx(20), ry + dpx(36)};
        std::wstring showF = gFlagsEditing ? gFlagsEditBuf : (gSet.compFlags.empty() ? L"-O2" : gSet.compFlags);
        drawNotchedInput(dc, fb, L"Compiler flags (default: -O2)", showF, gFlagsEditing, t.bgPanel, t, 9);
        gSetHits.push_back({fb, 32});
        applyNoiseRect(gSetPanelRc, dpx(10));

        // Theme / Keymap floating dropdowns (+ side variant submenu for theme groups)
        if (gSetDrop == 1 || gSetDrop == 2)
        {
            bool isTheme = (gSetDrop == 1);
            const RECT &anchor = gSetDropBtnRc[isTheme ? 0 : 1];
            int cnt = isTheme ? kNumThemeGroups : kNumKeymaps;
            int drh = dpx(26), dw = anchor.right - anchor.left, dh = cnt * drh + dpx(8);
            int dx = anchor.left, dy = anchor.bottom + dpx(4);
            if (dy + dh > h - dpx(8)) dy = std::max(topBarH() + dpx(4), (int)anchor.top - dh - dpx(4));
            gSetDropRc = {dx, dy, dx + dw, dy + dh};
            drawShadow(dc, gSetDropRc, dpx(7));
            roundFill(dc, gSetDropRc, dpx(7), t.bgPanel, t.border);
            SelectObject(dc, gFontUI);
            int curGrp = themeGroupOf(gThemeIdx);
            int subAnchorY = dy;
            for (int i = 0; i < cnt; i++)
            {
                RECT ir{dx + dpx(4), dy + dpx(4) + i * drh, dx + dw - dpx(4), dy + dpx(4) + (i + 1) * drh};
                bool hov = (gSetDropHover == i) || (isTheme && gThemeSubGroup == i);
                bool sel = isTheme ? (curGrp == i) : (gSet.keymap == i);
                if (hov) roundFill(dc, ir, dpx(4), t.selBg);
                else if (sel) roundFill(dc, ir, dpx(4), t.lineHl);
                RECT itr{ir.left + dpx(8), ir.top, ir.right - dpx(20), ir.bottom};
                SetTextColor(dc, hov ? selTextCol() : (sel ? t.accent : t.text));
                const wchar_t *lbl = isTheme ? THEME_GROUPS[i].label : KEYMAPS[i].name;
                DrawTextW(dc, lbl, -1, &itr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
                if (isTheme && THEME_GROUPS[i].count > 1)
                {
                    int ccx = ir.right - dpx(9), ccy = (ir.top + ir.bottom) / 2, cs = dpx(3);
                    SetDCPenColor(dc, hov ? selMutedCol() : t.muted);
                    HGDIOBJ op = SelectObject(dc, GetStockObject(DC_PEN));
                    MoveToEx(dc, ccx - cs / 2, ccy - cs, NULL); LineTo(dc, ccx + cs / 2 + 1, ccy); LineTo(dc, ccx - cs / 2 - 1, ccy + cs + 1);
                    SelectObject(dc, op);
                    if (gThemeSubGroup == i) subAnchorY = ir.top - dpx(4);
                }
                else if (sel)
                {
                    SetTextColor(dc, hov ? selMutedCol() : t.muted);
                    RECT dot{ir.right - dpx(18), ir.top, ir.right - dpx(6), ir.bottom};
                    DrawTextW(dc, L"\u2022", -1, &dot, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                }
                gSetDropHits.push_back({ir, i});
            }
            applyNoiseRect(gSetDropRc, dpx(7));

            // Side variant submenu for One Dark / Monokai / Catppuccin
            if (isTheme && gThemeSubGroup >= 0 && gThemeSubGroup < kNumThemeGroups && THEME_GROUPS[gThemeSubGroup].count > 1)
            {
                const auto &grp = THEME_GROUPS[gThemeSubGroup];
                int sw = dpx(164), sh = grp.count * drh + dpx(8);
                int sx = gSetDropRc.right + dpx(4);
                if (sx + sw > w - dpx(6)) sx = std::max(dpx(6), (int)gSetDropRc.left - sw - dpx(4));
                int sy = std::clamp(subAnchorY, topBarH() + dpx(4), std::max(topBarH() + dpx(4), h - sh - dpx(8)));
                gThemeSubRc = {sx, sy, sx + sw, sy + sh};
                drawShadow(dc, gThemeSubRc, dpx(7));
                roundFill(dc, gThemeSubRc, dpx(7), t.bgPanel, t.border);
                for (int k = 0; k < grp.count; k++)
                {
                    int ti = grp.ids[k];
                    RECT ir{sx + dpx(4), sy + dpx(4) + k * drh, sx + sw - dpx(4), sy + dpx(4) + (k + 1) * drh};
                    bool hov = (gThemeSubHover == k);
                    bool sel = (gThemeIdx == ti);
                    if (hov) roundFill(dc, ir, dpx(4), t.selBg);
                    else if (sel) roundFill(dc, ir, dpx(4), t.lineHl);
                    RECT itr{ir.left + dpx(8), ir.top, ir.right - dpx(20), ir.bottom};
                    SetTextColor(dc, hov ? selTextCol() : (sel ? t.accent : t.text));
                    DrawTextW(dc, THEMES[ti].name, -1, &itr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
                    if (sel)
                    {
                        SetTextColor(dc, hov ? selMutedCol() : t.muted);
                        RECT dot{ir.right - dpx(18), ir.top, ir.right - dpx(6), ir.bottom};
                        DrawTextW(dc, L"\u2022", -1, &dot, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                    }
                    gThemeSubHits.push_back({ir, ti});
                }
                applyNoiseRect(gThemeSubRc, dpx(7));
            }
        }
    }

    // Custom frameless Topbar (Step 3)
    {
        layoutTopBar(w);
        int th = topBarH();
        RECT tr{0, 0, w, th};
        fillRectFast(dc, tr, t.bgWindow);

        // Shared smooth sliding pill strictly for top-left (File/Edit/View)
        auto drawSlide = [&](const SlideBox &sb) {
            if (sb.a <= 0.01f || sb.w <= 1.0f) return;
            Graphics sg(dc); sg.SetSmoothingMode(SmoothingModeAntiAlias);
            BYTE al = (BYTE)std::min(255, (int)lroundf(sb.a * 255.0f));
            SolidBrush br(Color(al, GetRValue(t.lineHl), GetGValue(t.lineHl), GetBValue(t.lineHl)));
            if (sb.r > 0.5f)
            {
                GraphicsPath gp;
                addRoundRectPath(gp, sb.x, sb.y, sb.w, sb.h, std::min(sb.r, std::min(sb.w, sb.h) * 0.5f));
                sg.FillPath(&br, &gp);
            }
            else
                sg.FillRectangle(&br, sb.x, sb.y, sb.w, sb.h);
        };
        drawSlide(gTopLSlide);
        // Stationary per-button hover fades for top-right controls (zero horizontal jitter!)
        auto drawTopRBtnBg = [&](int idx, float rad) {
            float a = (idx == 3 && gSettingsOpen) ? 1.0f : gTopRAlpha[idx];
            if (a <= 0.01f) return;
            const RECT &rc = gTopBtns[idx];
            Graphics sg(dc); sg.SetSmoothingMode(SmoothingModeAntiAlias);
            BYTE al = (BYTE)std::min(255, (int)lroundf(a * 255.0f));
            SolidBrush br(Color(al, GetRValue(t.lineHl), GetGValue(t.lineHl), GetBValue(t.lineHl)));
            if (rad > 0.5f)
            {
                GraphicsPath gp;
                addRoundRectPath(gp, (float)rc.left, (float)rc.top, (float)(rc.right - rc.left), (float)(rc.bottom - rc.top), rad);
                sg.FillPath(&br, &gp);
            }
            else
                sg.FillRectangle(&br, (int)rc.left, (int)rc.top, (int)(rc.right - rc.left), (int)(rc.bottom - rc.top));
        };
        for (int i = 0; i < 3; i++) drawTopRBtnBg(i, 0.0f);
        drawTopRBtnBg(3, (float)dpx(5));
        drawTopRBtnBg(4, (float)dpx(5));

        // Menu buttons: File / Edit / View (clean left edge, no C badge)
        SelectObject(dc, gFontUI);
        static const wchar_t *mNames[3] = {L"File", L"Edit", L"View"};
        for (int i = 0; i < 3; i++)
        {
            bool hi = (gTopHover == 5 + i || gMenuOpen == i);
            SetTextColor(dc, hi ? t.text : t.muted);
            DrawTextW(dc, mNames[i], -1, &gTopBtns[5 + i], DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            if (hi)
            {
                RECT sr{gTopBtns[5 + i].left + dpx(2), gTopBtns[5 + i].top + dpx(2), gTopBtns[5 + i].right - dpx(2), gTopBtns[5 + i].bottom - dpx(2)};
                applyInkHalo(sr, t.lineHl, dpx(11), 1.35f);
            }
        }

        // Centered file title + dirty dot
        std::wstring title = docName() + (ed.dirty ? L"  \u2022" : L"");
        if (gRecoveredNotice) title += ed.dirty ? L"  Recovered" : L"  \u00B7 Recovered";
        SetTextColor(dc, t.muted);
        RECT trc{dpx(200), 0, gTopBtns[4].left - dpx(12), th};
        if (trc.right > trc.left + dpx(40))
            DrawTextW(dc, title.c_str(), -1, &trc, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

        // Run & Settings buttons (shared sliding pill behind; Halo Glow applies to icon strokes only)
        COLORREF runBg = (gTopHover == 4) ? t.lineHl : t.bgWindow;
        COLORREF gearBg = (gTopHover == 3 || gSettingsOpen) ? t.lineHl : t.bgWindow;
        {
            Graphics tg(dc);
            tg.SetSmoothingMode(SmoothingModeAntiAlias);
            // Run triangle / Stop square (monochrome)
            int rx = (gTopBtns[4].left + gTopBtns[4].right) / 2, ry2 = th / 2, s = dpx(5);
            COLORREF rcol = (gTopHover == 4 || gRunning) ? t.accent : t.text;
            SolidBrush rb(Color(255, GetRValue(rcol), GetGValue(rcol), GetBValue(rcol)));
            if (gRunning) tg.FillRectangle(&rb, rx - s + 1, ry2 - s + 1, s * 2 - 2, s * 2 - 2);
            else { PointF tri[3] = {{(float)(rx - s + 1), (float)(ry2 - s)}, {(float)(rx + s), (float)ry2}, {(float)(rx - s + 1), (float)(ry2 + s)}}; tg.FillPolygon(&rb, tri, 3); }
            // Crisp single-path 8-tooth Settings cogwheel (exact DPI float radii, pixel-centered!)
            float gx = floorf((gTopBtns[3].left + gTopBtns[3].right) * 0.5f) + 0.5f;
            float gy = floorf(th * 0.5f) + 0.5f;
            COLORREF gc = (gTopHover == 3 || gSettingsOpen) ? t.text : t.muted;
            Pen gp(Color(255, GetRValue(gc), GetGValue(gc), GetBValue(gc)), std::max(1.1f, dpxf(1.2f)));
            gp.SetLineJoin(LineJoinRound);
            const int teeth = 8;
            const float rIn = dpxf(4.7f), rOut = dpxf(6.7f), step = 6.2831853f / teeth;
            PointF pts[32];
            for (int k = 0; k < teeth; k++)
            {
                float a = k * step;
                pts[k * 4 + 0] = {gx + cosf(a - step * 0.29f) * rIn,  gy + sinf(a - step * 0.29f) * rIn};
                pts[k * 4 + 1] = {gx + cosf(a - step * 0.17f) * rOut, gy + sinf(a - step * 0.17f) * rOut};
                pts[k * 4 + 2] = {gx + cosf(a + step * 0.17f) * rOut, gy + sinf(a + step * 0.17f) * rOut};
                pts[k * 4 + 3] = {gx + cosf(a + step * 0.29f) * rIn,  gy + sinf(a + step * 0.29f) * rIn};
            }
            GraphicsPath gear;
            gear.AddPolygon(pts, 32);
            tg.DrawPath(&gp, &gear);
            float rCore = dpxf(2.2f);
            tg.DrawEllipse(&gp, gx - rCore, gy - rCore, rCore * 2.0f, rCore * 2.0f);
        }
        if (gTopHover == 4 || gRunning) applyInkHalo(gTopBtns[4], runBg, dpx(12), 0.85f);
        if (gTopHover == 3 || gSettingsOpen) applyInkHalo(gTopBtns[3], gearBg, dpx(12), 1.45f);

        // Window controls: [min][max/restore][close]
        bool activeWin = (GetForegroundWindow() == hMain);
        HGDIOBJ obW = SelectObject(dc, GetStockObject(NULL_BRUSH));
        HGDIOBJ opW = SelectObject(dc, GetStockObject(DC_PEN));
        for (int i = 0; i < 3; i++)
        {
            const RECT &rb = gTopBtns[i];
            SetDCPenColor(dc, (gTopHover == i) ? t.accent : (activeWin ? t.text : t.muted));
            int cx = (rb.left + rb.right) / 2, cy = (rb.top + rb.bottom) / 2, g2 = dpx(5);
            if (i == 0) { MoveToEx(dc, cx - g2, cy, NULL); LineTo(dc, cx + g2 + 1, cy); }
            else if (i == 1)
            {
                if (IsZoomed(hMain)) { Rectangle(dc, cx - g2 + dpx(2), cy - g2, cx + g2 + 1, cy + g2 - dpx(1)); Rectangle(dc, cx - g2, cy - g2 + dpx(2), cx + g2 - dpx(1), cy + g2 + 1); }
                else Rectangle(dc, cx - g2, cy - g2, cx + g2 + 1, cy + g2 + 1);
            }
            else { MoveToEx(dc, cx - g2, cy - g2, NULL); LineTo(dc, cx + g2 + 1, cy + g2 + 1); MoveToEx(dc, cx + g2, cy - g2, NULL); LineTo(dc, cx - g2 - 1, cy + g2 + 1); }
            if (gTopHover == i)
            {
                RECT sr{rb.left + 1, rb.top + 1, rb.right - 1, rb.bottom - 1};
                applyInkHalo(sr, t.lineHl, dpx(12), 1.45f);
            }
        }
        // Crisp 1px separator between topbar and editor
        SetDCPenColor(dc, t.border);
        MoveToEx(dc, 0, th - 1, NULL); LineTo(dc, w, th - 1);
        SelectObject(dc, opW); SelectObject(dc, obW);

        // Minimal rounded menu dropdown (if open)
        gMenuHits.clear();
        if (gMenuOpen >= 0)
        {
            struct MItem { const wchar_t *label, *key; };
            const KeymapDef &km = KM();
            const MItem fItems[] = {{L"New", L"Ctrl+N"}, {L"New Session", L""}, {L"Open File", L"Ctrl+O"}, {L"Open Folder", L"Ctrl+Shift+O"}, {L"Quick Switch", km.quickOpen.label}, {L"Save", L"Ctrl+S"}, {L"Setup OpenGL...", L""}, {L"Sync CMakeLists.txt", L""}, {L"Settings...", km.settings.label}, {L"Exit", L""}};
            const MItem eItems[] = {{L"Undo", L"Ctrl+Z"}, {L"Redo", L"Ctrl+Y"}, {L"Find", km.find.label}, {L"Replace", km.replace.label}, {L"Go to Line", km.gotoLine.label}, {L"Comment", km.comment.label}};
            const MItem vItems[] = {{L"Explorer", km.explorer.label}, {L"Secondary Panel", km.panel.label}, {L"Run", km.run.label}, {L"Shortcuts", L"Ctrl+K"}, {L"Cycle Theme", L"Ctrl+T"}, {L"Zoom In", L"Ctrl++"}, {L"Zoom Out", L"Ctrl+-"}, {L"Reset Zoom", L"Ctrl+0"}};
            const MItem *items = (gMenuOpen == 0) ? fItems : (gMenuOpen == 1 ? eItems : vItems);
            int cnt = (gMenuOpen == 0) ? 10 : (gMenuOpen == 1 ? 6 : 8);
            int mx = gTopBtns[5 + gMenuOpen].left, my = th + dpx(2);
            int mw = dpx(268), rh = dpx(28), mh = cnt * rh + dpx(8);
            RECT mr{mx, my, mx + mw, my + mh};
            drawShadow(dc, mr, dpx(7));
            roundFill(dc, mr, dpx(7), t.bgPanel, t.border);
            SelectObject(dc, gFontUI);
            for (int i = 0; i < cnt; i++)
            {
                RECT ir{mx + dpx(6), my + dpx(4) + i * rh, mx + mw - dpx(6), my + dpx(4) + (i + 1) * rh};
                if (gMenuHover == i) roundFill(dc, ir, dpx(4), t.selBg);
                RECT itr{ir.left + dpx(8), ir.top, ir.right - dpx(8), ir.bottom};
                SetTextColor(dc, gMenuHover == i ? selTextCol() : t.text);
                DrawTextW(dc, items[i].label, -1, &itr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
                if (items[i].key[0])
                {
                    SetTextColor(dc, gMenuHover == i ? selMutedCol() : t.muted);
                    DrawTextW(dc, items[i].key, -1, &itr, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
                }
                if (gMenuHover == i) applyInkHalo(itr, t.selBg, dpx(10), 1.35f);
                gMenuHits.push_back({ir, gMenuOpen * 10 + i});
            }
            applyNoiseRect(mr, dpx(7));
        }
    }

    // Right-click context menu (code editor & Explorer)
    gCtxHits.clear();
    if (gCtxOpen != 0)
    {
        struct CItem { const wchar_t *label, *key; int id; };
        static const CItem edItems[] = {
            {L"Cut", L"Ctrl+X", 101}, {L"Copy", L"Ctrl+C", 102}, {L"Paste", L"Ctrl+V", 103},
            {L"Select All", L"Ctrl+A", 104}, {L"Find", L"Ctrl+F", 105}, {L"Go to Line", L"Ctrl+G", 106},
            {L"Toggle Comment", L"Ctrl+/", 107}, {L"Word Wrap", L"", 108}
        };
        static const CItem exFileItems[] = {
            {L"Open", L"", 201}, {L"Reveal in Explorer", L"Ctrl+Shift+E", 202}, {L"Rename", L"F2", 203},
            {L"Delete", L"Del", 204}, {L"New File", L"Ctrl+N", 205}, {L"New Folder", L"Ctrl+Shift+N", 206}
        };
        static const CItem exDirItems[] = {
            {L"New File", L"Ctrl+N", 205}, {L"New Folder", L"Ctrl+Shift+N", 206}, {L"Reveal in Explorer", L"Ctrl+Shift+E", 202},
            {L"Rename", L"F2", 203}, {L"Delete", L"Del", 204}, {L"Refresh", L"", 207}
        };
        static const CItem exEmptyItems[] = {
            {L"New File", L"Ctrl+N", 205}, {L"New Folder", L"Ctrl+Shift+N", 206}, {L"Find Files", L"", 208}, {L"Refresh", L"", 207}
        };
        static const CItem termItems[] = {
            {L"Copy", L"Ctrl+C", 401}, {L"Paste", L"Ctrl+V", 402}, {L"Cut", L"Ctrl+X", 403},
            {L"Select All", L"Ctrl+A", 404}, {L"Clear", L"Ctrl+L", 405}
        };
        static const CItem outItems[] = {
            {L"Copy", L"Ctrl+C", 401}, {L"Paste", L"Ctrl+V", 402},
            {L"Select All", L"Ctrl+A", 404}, {L"Clear", L"Ctrl+L", 405}
        };
        std::vector<CItem> shItems;
        const CItem *items = edItems; int cnt = 8;
        if (gCtxOpen == 2)
        {
            if (gCtxExpIdx >= 0 && gCtxExpIdx < (int)gExpFlat.size())
            { items = gExpFlat[gCtxExpIdx].dir ? exDirItems : exFileItems; cnt = 6; }
            else { items = exEmptyItems; cnt = 4; }
        }
        else if (gCtxOpen == 3)
        {
            std::wstring curLbl = curTerm().shellLabel;
            for (size_t i = 0; i < gTermShells.size(); i++)
            {
                bool isCur = (_wcsicmp(gTermShells[i].label.c_str(), curLbl.c_str()) == 0);
                shItems.push_back({gTermShells[i].label.c_str(), isCur ? L"\u2022" : L"", 300 + (int)i});
            }
            items = shItems.data(); cnt = (int)shItems.size();
        }
        else if (gCtxOpen == 4) { items = termItems; cnt = 5; }
        else if (gCtxOpen == 5) { items = outItems; cnt = 4; }
        int mw = (gCtxOpen == 2) ? dpx(304) : dpx(214), rh = dpx(28), mh = cnt * rh + dpx(8);
        int mx = std::min(gCtxX, std::max(0, w - mw - dpx(6)));
        int my = std::min(gCtxY, std::max(topBarH(), h - mh - dpx(6)));
        RECT mr{mx, my, mx + mw, my + mh};
        drawShadow(dc, mr, dpx(7));
        roundFill(dc, mr, dpx(7), t.bgPanel, t.border);
        SelectObject(dc, gFontUI);
        for (int i = 0; i < cnt; i++)
        {
            RECT ir{mx + dpx(6), my + dpx(4) + i * rh, mx + mw - dpx(6), my + dpx(4) + (i + 1) * rh};
            if (gCtxHover == i) roundFill(dc, ir, dpx(4), t.selBg);
            RECT itr{ir.left + dpx(8), ir.top, ir.right - dpx(8), ir.bottom};
            SetTextColor(dc, gCtxHover == i ? selTextCol() : t.text);
            DrawTextW(dc, items[i].label, -1, &itr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            const wchar_t *rk = (items[i].id == 108) ? (gSet.wordWrap ? L"On" : L"Off") : items[i].key;
            if (rk[0])
            {
                SetTextColor(dc, gCtxHover == i ? selMutedCol() : t.muted);
                DrawTextW(dc, rk, -1, &itr, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
            }
            if (gCtxHover == i) applyInkHalo(itr, t.selBg, dpx(10), 1.35f);
            gCtxHits.push_back({ir, items[i].id});
        }
        applyNoiseRect(mr, dpx(7));
    }

    // Instant built-in Open / Save / Open Folder modal (all in-app)
    gPickHits.clear(); gPickQuickPaths.clear(); gPickCrumbPaths.clear();
    if (gPickOpen)
    {
        int pw = std::min(dpx(660), w - dpx(48)), ph = std::min(dpx(476), h - dpx(72));
        int px = (w - pw) / 2, py = (h - ph) / 2;
        gPickRc = {px, py, px + pw, py + ph};
        drawShadow(dc, gPickRc, dpx(12));
        roundFill(dc, gPickRc, dpx(12), t.bgPanel, t.border);

        SelectObject(dc, gFontBold); SetTextColor(dc, t.text);
        RECT hr{px + dpx(20), py + dpx(14), px + pw - dpx(20), py + dpx(36)};
        DrawTextW(dc, gPickFolder ? L"Open Folder" : (gPickSave ? L"Save File" : L"Open File"), -1, &hr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

        // Pinned quick-jump pills (right-click a pill to unpin) + Pin/Unpin current folder button
        SelectObject(dc, gFontUI);
        std::wstring curNorm = normDir(gPickDir);
        bool curPinned = false;
        for (const auto &pd : gSet.pinnedDirs)
            if (_wcsicmp(pd.c_str(), curNorm.c_str()) == 0) { curPinned = true; break; }
        const wchar_t *pinLbl = curPinned ? L"Unpin" : L"Pin";
        SIZE pinSz{}; GetTextExtentPoint32W(dc, pinLbl, (int)wcslen(pinLbl), &pinSz);
        int pinW = pinSz.cx + dpx(18), qy = py + dpx(42), qh = dpx(24);
        RECT pinRc{px + pw - dpx(20) - pinW, qy, px + pw - dpx(20), qy + qh};
        int maxQuickX = pinRc.left - dpx(8);
        int qx = px + dpx(20);
        for (const auto &target : gSet.pinnedDirs)
        {
            if (target.empty()) continue;
            DWORD a = GetFileAttributesW(target.c_str());
            if (a == INVALID_FILE_ATTRIBUTES || !(a & FILE_ATTRIBUTE_DIRECTORY)) continue;
            std::wstring lbl = quickPinLabel(target);
            SIZE sz{}; GetTextExtentPoint32W(dc, lbl.c_str(), (int)lbl.size(), &sz);
            int qw = sz.cx + dpx(18);
            if (qx + qw > maxQuickX) break;
            RECT qr{qx, qy, qx + qw, qy + qh};
            int id = 100 + (int)gPickQuickPaths.size();
            bool act = (_wcsicmp(curNorm.c_str(), target.c_str()) == 0);
            roundFill(dc, qr, dpx(6), act ? t.selBg : (gPickBtnHover == id ? t.lineHl : t.bgEditor), t.border);
            SetTextColor(dc, (act || gPickBtnHover == id) ? t.text : t.muted);
            DrawTextW(dc, lbl.c_str(), -1, &qr, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
            gPickHits.push_back({qr, id});
            gPickQuickPaths.push_back(target);
            qx += qw + dpx(6);
        }
        roundFill(dc, pinRc, dpx(6), gPickBtnHover == 300 ? t.lineHl : t.bgEditor, curPinned ? t.accent : t.border);
        SetTextColor(dc, (curPinned || gPickBtnHover == 300) ? t.text : t.muted);
        DrawTextW(dc, pinLbl, -1, &pinRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        gPickHits.push_back({pinRc, 300});

        // Notched Path bar: clickable Explorer-style breadcrumbs, or editable input with blinking caret
        gPickPathRc = {px + dpx(20), py + dpx(82), px + pw - dpx(20), py + dpx(114)};
        drawNotchedInput(dc, gPickPathRc, L"Path", gPickPathEdit ? gPickPathBuf : L"", gPickPathEdit, t.bgPanel, t, 5);
        if (!gPickPathEdit)
        {
            std::vector<std::pair<std::wstring, std::wstring>> segs;
            std::wstring cur = gPickDir, acc;
            bool isUnc = (cur.rfind(L"\\\\", 0) == 0);
            size_t i = isUnc ? 2 : 0;
            while (i < cur.size())
            {
                size_t j = cur.find_first_of(L"\\/", i);
                std::wstring part = (j == std::wstring::npos) ? cur.substr(i) : cur.substr(i, j - i);
                if (!part.empty())
                {
                    if (acc.empty()) acc = isUnc ? (L"\\\\" + part) : ((part.size() == 2 && part[1] == L':') ? (part + L"\\") : part);
                    else acc += (acc.back() == L'\\' ? L"" : L"\\") + part;
                    segs.push_back({part, acc});
                }
                if (j == std::wstring::npos) break;
                i = j + 1;
            }
            SelectObject(dc, gFontUI);
            int maxW = (int)(gPickPathRc.right - gPickPathRc.left - dpx(24));
            SIZE sepSz{}; GetTextExtentPoint32W(dc, L" \u203A ", 3, &sepSz);
            int startSeg = 0;
            auto segW = [&](int k) { SIZE s{}; GetTextExtentPoint32W(dc, segs[k].first.c_str(), (int)segs[k].first.size(), &s); return s.cx + dpx(8); };
            int totalW = 0;
            for (int k = (int)segs.size() - 1; k >= 0; k--)
            {
                int w1 = segW(k) + (k < (int)segs.size() - 1 ? sepSz.cx : 0);
                if (totalW + w1 > maxW && k < (int)segs.size() - 1) { startSeg = k + 1; break; }
                totalW += w1;
            }
            int bx = gPickPathRc.left + dpx(10);
            int by0 = gPickPathRc.top + dpx(5), by1 = gPickPathRc.bottom - dpx(5);
            for (int k = startSeg; k < (int)segs.size(); k++)
            {
                int sw = segW(k);
                RECT sr{bx, by0, std::min((int)(gPickPathRc.right - dpx(8)), bx + sw), by1};
                int id = 200 + (int)gPickCrumbPaths.size();
                if (gPickBtnHover == id) roundFill(dc, sr, dpx(4), t.lineHl);
                SetTextColor(dc, (k == (int)segs.size() - 1 || gPickBtnHover == id) ? t.text : t.muted);
                DrawTextW(dc, segs[k].first.c_str(), -1, &sr, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
                gPickHits.push_back({sr, id});
                gPickCrumbPaths.push_back(segs[k].second);
                bx = sr.right;
                if (k + 1 < (int)segs.size() && bx + sepSz.cx < gPickPathRc.right - dpx(12))
                {
                    RECT srr{bx, by0, bx + sepSz.cx, by1};
                    SetTextColor(dc, t.muted);
                    DrawTextW(dc, L"\u203A", -1, &srr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                    bx += sepSz.cx;
                }
            }
        }

        if (gPickSave)
        {
            gPickFileRc = {px + dpx(20), py + dpx(120), px + pw - dpx(20), py + dpx(152)};
            drawNotchedInput(dc, gPickFileRc, L"File name", gPickFileBuf, gPickFileEdit, t.bgPanel, t, 8);
        }
        else gPickFileRc = {};

        // Directory listing
        gPickListRc = {px + dpx(20), py + (gPickSave ? dpx(162) : dpx(124)), px + pw - dpx(20), py + ph - dpx(56)};
        roundFill(dc, gPickListRc, dpx(8), t.bgEditor, t.border);
        int rowH = dpx(24), vis = std::max(1, (int)((gPickListRc.bottom - gPickListRc.top - dpx(8)) / rowH));
        int maxS = std::max(0, (int)gPickList.size() - vis);
        gPickScroll = std::clamp(gPickScroll, 0, maxS);
        gPickScrollAnim = std::clamp(gPickScrollAnim, 0.0, (double)maxS);
        int pickBase = (int)floor(gPickScrollAnim);
        int pickOffY = (int)lround((gPickScrollAnim - pickBase) * rowH);
        if (!gRowClipRgn) gRowClipRgn = CreateRectRgn(0, 0, 1, 1);
        SetRectRgn(gRowClipRgn, gPickListRc.left + 1, gPickListRc.top + 1, gPickListRc.right - 1, gPickListRc.bottom - 1);
        SelectClipRgn(dc, gRowClipRgn);
        {
            Graphics pickG(dc); pickG.SetSmoothingMode(SmoothingModeAntiAlias);
            pickG.SetClip(Rect(gPickListRc.left + 1, gPickListRc.top + 1, std::max(0, (int)(gPickListRc.right - gPickListRc.left - 2)), std::max(0, (int)(gPickListRc.bottom - gPickListRc.top - 2))));
            for (int i = 0; i < vis + 2; i++)
            {
                int idx = pickBase + i;
                if (idx >= (int)gPickList.size()) break;
                const auto &en = gPickList[idx];
                int ry = gPickListRc.top + dpx(4) + i * rowH - pickOffY;
                RECT rr{gPickListRc.left + dpx(4), ry, gPickListRc.right - dpx(10), ry + rowH};
                if (idx == gPickSel || idx == gPickHover)
                    roundFill(dc, rr, dpx(4), idx == gPickSel ? t.selBg : t.lineHl);
                int isz = dpx(16);
                drawFileIcon(dc, en.name, en.dir, false, rr.left + dpx(8), ry + (rowH - isz) / 2, isz, t, idx == gPickSel, &pickG);
                SetTextColor(dc, idx == gPickSel ? selTextCol() : (en.dir ? t.accent : t.text));
                RECT tr{rr.left + dpx(8) + isz + dpx(8), ry, rr.right - dpx(8), ry + rowH};
                DrawTextW(dc, en.name.c_str(), -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
            }
        }
        SelectClipRgn(dc, NULL);
        if ((int)gPickList.size() > vis)
        {
            int sbW = dpx(5), sbX = gPickListRc.right - sbW - dpx(3);
            int th = std::max(0, (int)(gPickListRc.bottom - gPickListRc.top - dpx(8)));
            int thH = std::min(th, std::max(dpx(22), th * vis / (int)gPickList.size()));
            int thY = gPickListRc.top + dpx(4) + (int)(std::max(0, th - thH) * (gPickScrollAnim / std::max(1, maxS)));
            Graphics sbg(dc); sbg.SetSmoothingMode(SmoothingModeAntiAlias);
            GraphicsPath gp; addRoundRectPath(gp, (float)sbX, (float)thY, (float)sbW, (float)thH, sbW * 0.5f);
            SolidBrush sb(sbThumbColor(false)); sbg.FillPath(&sb, &gp);
        }

        // Footer buttons: Cancel | Save / Open Folder / Open
        int fy = py + ph - dpx(44), fh = dpx(30);
        RECT bOpen{px + pw - dpx(138), fy, px + pw - dpx(20), fy + fh};
        RECT bCan{bOpen.left - dpx(88), fy, bOpen.left - dpx(8), fy + fh};
        roundFill(dc, bCan, dpx(6), gPickBtnHover == 2 ? t.lineHl : t.bgEditor, t.border);
        roundFill(dc, bOpen, dpx(6), gPickBtnHover == 1 ? accentHoverCol() : t.accent);
        SetTextColor(dc, t.text); DrawTextW(dc, L"Cancel", -1, &bCan, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        SetTextColor(dc, t.bgEditor); DrawTextW(dc, gPickFolder ? L"Open Folder" : (gPickSave ? L"Save" : L"Open"), -1, &bOpen, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        gPickHits.push_back({bOpen, 1});
        gPickHits.push_back({bCan, 2});
        applyNoiseRect(gPickRc, dpx(12));
    }

    if (gQuickOpen)
    {
        int pw = std::min(dpx(560), w - dpx(48)), ph = std::min(dpx(380), h - dpx(80));
        int px = (w - pw) / 2, py = std::max(topBarH() + dpx(18), (h - ph) / 3);
        gQuickRc = {px, py, px + pw, py + ph};
        drawShadow(dc, gQuickRc, dpx(10));
        roundFill(dc, gQuickRc, dpx(10), t.bgPanel, t.border);
        gQuickInputRc = {px + dpx(16), py + dpx(18), px + pw - dpx(16), py + dpx(52)};
        drawNotchedInput(dc, gQuickInputRc, L"Quick switch (Ctrl+P)", gQuickQuery, true, t.bgPanel, t, 11);
        gQuickListRc = {px + dpx(16), py + dpx(62), px + pw - dpx(16), py + ph - dpx(14)};
        roundFill(dc, gQuickListRc, dpx(7), t.bgEditor, t.border);
        int rowH = dpx(26), vis = std::max(1, (int)((gQuickListRc.bottom - gQuickListRc.top - dpx(8)) / rowH));
        int maxS = std::max(0, (int)gQuickFiltered.size() - vis);
        gQuickScroll = std::clamp(gQuickScroll, 0, maxS);
        gQuickScrollAnim = std::clamp(gQuickScrollAnim, 0.0, (double)maxS);
        int qBase = (int)floor(gQuickScrollAnim);
        int qOffY = (int)lround((gQuickScrollAnim - qBase) * rowH);
        if (!gRowClipRgn) gRowClipRgn = CreateRectRgn(0, 0, 1, 1);
        SetRectRgn(gRowClipRgn, gQuickListRc.left + 1, gQuickListRc.top + 1, gQuickListRc.right - 1, gQuickListRc.bottom - 1);
        SelectClipRgn(dc, gRowClipRgn);
        SelectObject(dc, gFontUI);
        {
            Graphics qg(dc); qg.SetSmoothingMode(SmoothingModeAntiAlias);
            for (int i = 0; i < vis + 2 && qBase + i < (int)gQuickFiltered.size(); i++)
            {
                int idx = qBase + i;
                const std::wstring &fp = gQuickFiltered[idx];
                int ry = gQuickListRc.top + dpx(4) + i * rowH - qOffY;
                RECT rr{gQuickListRc.left + dpx(4), ry, gQuickListRc.right - dpx(4), ry + rowH};
                if (idx == gQuickSel)
                    roundFill(dc, rr, dpx(4), t.selBg);
                size_t sl = fp.find_last_of(L"\\/");
                std::wstring leaf = (sl == std::wstring::npos) ? fp : fp.substr(sl + 1);
                std::wstring rawLeaf = leaf;
                bool dty = (!ed.path.empty() && _wcsicmp(ed.path.c_str(), fp.c_str()) == 0 && ed.dirty) || isCachedDirty(fp);
                if (dty) leaf += L"  \u2022";
                std::wstring sub = (!gExpRoot.empty() && fp.size() > gExpRoot.size() + 1 && _wcsnicmp(fp.c_str(), gExpRoot.c_str(), gExpRoot.size()) == 0)
                                       ? dirOfPath(fp.substr(gExpRoot.size() + 1)) : dirOfPath(fp);
                int isz = dpx(16);
                drawFileIcon(dc, rawLeaf, false, false, rr.left + dpx(8), ry + (rowH - isz) / 2, isz, t, idx == gQuickSel, &qg);
                RECT lr{rr.left + dpx(8) + isz + dpx(8), ry, rr.right - dpx(8), ry + rowH};
                SetTextColor(dc, idx == gQuickSel ? selTextCol() : t.text);
                DrawTextW(dc, leaf.c_str(), -1, &lr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
                if (!sub.empty())
                {
                    SetTextColor(dc, idx == gQuickSel ? selMutedCol() : t.muted);
                    RECT sr{rr.left + dpx(190), ry, rr.right - dpx(10), ry + rowH};
                    if (sr.right > sr.left + dpx(40))
                        DrawTextW(dc, sub.c_str(), -1, &sr, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_PATH_ELLIPSIS | DT_NOPREFIX);
                }
            }
        }
        SelectClipRgn(dc, NULL);
        if (gQuickFiltered.empty())
        {
            SetTextColor(dc, t.muted);
            DrawTextW(dc, L"No matching files", -1, &gQuickListRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }
        applyNoiseRect(gQuickRc, dpx(10));
    }

    if (gModal.active)
    {
        gModalHits.clear();
        Graphics mg(dc);
        mg.SetSmoothingMode(SmoothingModeAntiAlias);
        SolidBrush dim(Color(isLightTheme() ? 58 : 130, 0, 0, 0));
        mg.FillRectangle(&dim, 0, 0, w, h);
        int pad = dpx(22), mw = std::min(dpx(460), std::max(dpx(240), w - dpx(40)));
        SelectObject(dc, gFontUI);
        RECT calc{0, 0, mw - pad * 2, 0};
        DrawTextW(dc, gModal.text.c_str(), -1, &calc, DT_LEFT | DT_WORDBREAK | DT_NOPREFIX | DT_CALCRECT | DT_EDITCONTROL);
        int textH = std::max(dpx(18), (int)(calc.bottom - calc.top));
        int titleH = dpx(24), btnH = dpx(30), btnW = dpx(84), gap = dpx(10);
        int btnIds[3], btnCnt = 0;
        int ty = modalType();
        if (ty == MB_YESNOCANCEL) { btnIds[btnCnt++] = IDYES; btnIds[btnCnt++] = IDNO; btnIds[btnCnt++] = IDCANCEL; }
        else if (ty == MB_YESNO) { btnIds[btnCnt++] = IDYES; btnIds[btnCnt++] = IDNO; }
        else if (ty == MB_OKCANCEL) { btnIds[btnCnt++] = IDOK; btnIds[btnCnt++] = IDCANCEL; }
        else { btnIds[btnCnt++] = IDOK; }
        int mh = std::min(std::max(dpx(120), h - dpx(24)), pad + titleH + dpx(8) + textH + dpx(20) + btnH + pad);
        int mx = (w - mw) / 2, my = (h - mh) / 2;
        gModalRc = {mx, my, mx + mw, my + mh};
        drawShadow(dc, gModalRc, dpx(12));
        roundFill(dc, gModalRc, dpx(12), t.bgPanel, t.border);
        SelectObject(dc, gFontBold);
        SetTextColor(dc, t.text);
        RECT hr{mx + pad, my + pad - dpx(2), mx + mw - pad, my + pad + titleH};
        DrawTextW(dc, gModal.title.c_str(), -1, &hr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
        SelectObject(dc, gFontUI);
        SetTextColor(dc, t.text);
        RECT tr{mx + pad, my + pad + titleH + dpx(8), mx + mw - pad, my + pad + titleH + dpx(8) + textH + dpx(2)};
        DrawTextW(dc, gModal.text.c_str(), -1, &tr, DT_LEFT | DT_WORDBREAK | DT_NOPREFIX | DT_EDITCONTROL);
        int bx = mx + mw - pad - (btnCnt * btnW + (btnCnt - 1) * gap), by = my + mh - pad - btnH;
        for (int i = 0; i < btnCnt; i++)
        {
            RECT br{bx + i * (btnW + gap), by, bx + i * (btnW + gap) + btnW, by + btnH};
            bool primary = (btnIds[i] == IDOK || btnIds[i] == IDYES);
            bool hov = (gModal.hover == btnIds[i]);
            if (primary) roundFill(dc, br, dpx(6), hov ? accentHoverCol() : t.accent);
            else roundFill(dc, br, dpx(6), hov ? t.lineHl : t.bgEditor, t.border);
            SetTextColor(dc, primary ? t.bgEditor : t.text);
            const wchar_t *lbl = btnIds[i] == IDOK ? L"OK" : (btnIds[i] == IDYES ? L"Yes" : (btnIds[i] == IDNO ? L"No" : L"Cancel"));
            DrawTextW(dc, lbl, -1, &br, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            gModalHits.push_back({br, btnIds[i]});
        }
        applyNoiseRect(gModalRc, dpx(12));
    }

    // Flush 1px border when restored, borderless when maximized
    if (!IsZoomed(hMain))
    {
        SetDCPenColor(dc, t.border);
        HGDIOBJ op = SelectObject(dc, GetStockObject(DC_PEN)), ob = SelectObject(dc, GetStockObject(NULL_BRUSH));
        Rectangle(dc, 0, 0, w, h);
        SelectObject(dc, op); SelectObject(dc, ob);
    }

    // Stamp opaque alpha on the bottom extended DWM row only when restored (no DWM glass when maximized!)
    if (!IsZoomed(hMain) && gBackBits && w > 0 && h > 0)
    {
        GdiFlush();
        uint32_t *row = gBackBits + (size_t)(h - 1) * w;
        for (int x = 0; x < w; x++) row[x] |= 0xFF000000u;
    }

    BitBlt(hdc, 0, 0, w, h, dc, 0, 0, SRCCOPY);
}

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
    int codeX = er.left + gutW;
    int vi = std::max(0, std::min((int)gVisRows.size() - 1, (int)floor((y - er.top + ed.scrollY) / gLineH)));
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
    gSetDrop = 0; gSetDropHover = -1;
    gThemeSubGroup = -1; gThemeSubHover = -1;
    gThemePreviewBackup = -1;
}
static void deleteActiveLines()
{
    if (ed.isBinary || (ed.flcType != 0 && !gFlcSource)) return;
    Pos a, b; selRange(a, b);
    int r0 = hasSel() ? a.row : ed.cur.row;
    int r1 = hasSel() ? b.row : ed.cur.row;
    if (hasSel() && b.row > a.row && b.col == 0) r1--;
    pushUndo();
    if (r0 == 0 && r1 + 1 >= (int)ed.lines.size()) ed.lines = {L""};
    else ed.lines.erase(ed.lines.begin() + r0, ed.lines.begin() + r1 + 1);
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
    case WM_APP_RUNDONE:
        flushPendingToLines(false); InvalidateRect(h, NULL, FALSE); return 0;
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
        if (hasDocPreview() && gDocPreview && isMdDoc()) easeScroll(gMdScrollAnim, (double)gMdScroll, otherAnim);
        // Smooth fade for hover-only top-right Code | Preview toggle
        {
            float tgtA = (hasDocPreview() && gPrevHoverZone) ? 1.0f : 0.0f;
            if (fabsf(tgtA - gPrevToggleAlpha) > 0.008f)
            {
                gPrevToggleAlpha += (tgtA - gPrevToggleAlpha) * (1.0f - expf(-20.0f * dt));
                if (fabsf(tgtA - gPrevToggleAlpha) < 0.015f) gPrevToggleAlpha = tgtA;
                otherAnim = true; needPaint = true;
            }
            else if (gPrevToggleAlpha != tgtA) { gPrevToggleAlpha = tgtA; otherAnim = true; needPaint = true; }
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
                if (!gSettingsOpen && !gShortcutsOpen && !gPickOpen && !gModal.active && gCtxOpen == 0 && gMenuOpen < 0 &&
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
                          !gPickOpen && !gSettingsOpen && !gShortcutsOpen && !gModal.active && gMenuOpen < 0 && gCtxOpen == 0 && GetFocus() == h &&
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
            bool hasOvl = gPickOpen || gSettingsOpen || gShortcutsOpen || gQuickOpen || gModal.active ||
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
        gFlcPanning = false;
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
        gVisValid = false;
        InvalidateRect(h, NULL, FALSE);
        return 0;
    }
    case WM_MBUTTONDOWN:
    {
        if (gPickOpen || gQuickOpen || gSettingsOpen || gShortcutsOpen || gMenuOpen >= 0 || gCtxOpen != 0) return 0;
        if (gSecOpen && gSecTab == 1)
        {
            POINT pt{GET_X_LPARAM(l), GET_Y_LPARAM(l)};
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
                    else if (act == 8) { gSettingsOpen = true; gShortcutsOpen = false; gCompEditing = false; gFlagsEditing = false; }
                    else if (act == 9) PostMessageW(h, WM_CLOSE, 0, 0);
                    else if (act == 10) undoStep();
                    else if (act == 11) redoStep();
                    else if (act == 12) { gFindOpen = true; gReplaceOpen = false; gFocusReplace = false; gGotoOpen = false; syncInCursor(1, gFindQuery, true); }
                    else if (act == 13) { gFindOpen = true; gReplaceOpen = true; gFocusReplace = !gFindQuery.empty(); gGotoOpen = false; syncInCursor(gFocusReplace ? 10 : 1, gFocusReplace ? gReplaceText : gFindQuery, true); }
                    else if (act == 14) { gGotoOpen = true; gFindOpen = false; gReplaceOpen = false; gGotoText.clear(); syncInCursor(2, gGotoText, true); }
                    else if (act == 15) toggleComment();
                    else if (act == 20) { if (gExpRoot.empty()) openFolderDialog(); else { gExpOpen = !gExpOpen; if (!gExpOpen) gExpFocus = false; } }
                    else if (act == 21) { gSecOpen = !gSecOpen; if (gSecOpen && gSecTab == 1) startTerminal(curTerm()); if (!gSecOpen) gSecFocus = 0; gVisValid = false; }
                    else if (act == 22) { if (gRunning) stopRun(); else startRun(); }
                    else if (act == 23) { gShortcutsOpen = true; gSettingsOpen = false; }
                    else if (act == 24) { applyTheme(h, (gThemeIdx + 1) % kNumThemes); saveSettings(); }
                    else if (act == 25) { gFontPt = std::min(32, gFontPt + 1); rebuildFonts(); gVisValid = false; saveSettings(); }
                    else if (act == 26) { gFontPt = std::max(8, gFontPt - 1); rebuildFonts(); gVisValid = false; saveSettings(); }
                    else if (act == 27) { gFontPt = 11; rebuildFonts(); gVisValid = false; saveSettings(); }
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
            if (gPickOpen || gQuickOpen || gShortcutsOpen) return 0;
            if (PtInRect(&gTopBtns[3], pt)) { cancelSettingsDrop(h); commitSettingsEdits(); gSettingsOpen = !gSettingsOpen; gMenuOpen = -1; InvalidateRect(h, NULL, FALSE); return 0; }
            if (PtInRect(&gTopBtns[4], pt)) { if (gRunning) stopRun(); else startRun(); InvalidateRect(h, NULL, FALSE); return 0; }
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
                        gPickPathEdit = false; gPickFileEdit = false;
                        loadPickerDir(gPickQuickPaths[ph.second - 100]);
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
                            else
                            {
                                gSet.keymap = dh.second;
                                gSetDrop = 0; gSetDropHover = -1;
                                saveSettings();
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
                    if (hit.second == 40 || hit.second == 41)
                    {
                        commitSettingsEdits();
                        int want = (hit.second == 40) ? 1 : 2;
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
                        }
                        InvalidateRect(h, NULL, FALSE);
                        return 0;
                    }
                    if (hit.second == 31)
                    {
                        commitSettingsEdits();
                        gSetSliderDrag = 31;
                        const RECT &tr = gSliderRc[0];
                        int padK = dpx(6);
                        double frac = std::clamp((double)(mx - (tr.left + padK)) / std::max(1, (int)(tr.right - tr.left) - padK * 2), 0.0, 1.0);
                        gSet.haloUiPct = std::clamp((int)lround(frac * 40.0) * 5, 0, 200);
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
                            gExpSelSet.clear(); gExpSelSet.insert(k); gExpSelIdx = idx; gExpAnchorPath = k;
                            if (list[idx].dir) toggleExpFolder(idx);
                            else { loadFileByPath(list[idx].path); gExpFocus = true; }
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
                    if (gTermShells.empty()) gTermShells = detectShells();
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
        if (gPickOpen || gSettingsOpen || gMenuOpen >= 0 || my < topBarH() ||
            (gExpOpen && !gExpRoot.empty() && PtInRect(&gExpRect, POINT{mx, my})))
            return WndProc(h, WM_LBUTTONDOWN, w, l);
        if (ed.isBinary || gShortcutsOpen || gQuickOpen || gCtxOpen != 0 ||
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
        if (gSetSliderDrag == 31)
        {
            const RECT &tr = gSliderRc[0];
            int padK = dpx(6);
            double frac = std::clamp((double)(mx - (tr.left + padK)) / std::max(1, (int)(tr.right - tr.left) - padK * 2), 0.0, 1.0);
            int val = std::clamp((int)lround(frac * 40.0) * 5, 0, 200);
            if (gSet.haloUiPct != val) { gSet.haloUiPct = val; InvalidateRect(h, NULL, FALSE); }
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
        else if (my < topBarH())
        {
            for (int i = 0; i < 8; i++) if (PtInRect(&gTopBtns[i], pt)) { nh = i; break; }
            if (gMenuOpen >= 0 && nh >= 5 && nh <= 7 && (nh - 5) != gMenuOpen)
            {
                gMenuOpen = nh - 5;
                nmh = -1;
                InvalidateRect(h, NULL, FALSE);
            }
        }
        else if (gPickOpen)
        {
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
        else if (PtInRect(&gMdSbTrack, pt)) nsb = 3;
        else if (PtInRect(&gEdSbTrack, pt)) nsb = 1;
        bool nPrevHov = hasDocPreview() && !gSettingsOpen && !gShortcutsOpen && !gPickOpen && !gQuickOpen && gMenuOpen < 0 && gCtxOpen == 0 && PtInRect(&gPrevHotZoneRc, pt);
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
        if (gTopHover != -1 || gSetHover != -1 || gMenuHover != -1 || gExpHover != -1 || gExpBtnHover != -1 || gCtxHover != -1 || gSbHover != 0 || gSecHover != -1 || gPickHover != -1 || gPickBtnHover != -1 || gPrevHoverZone)
        {
            gTopHover = gSetHover = gMenuHover = gExpHover = gExpBtnHover = gCtxHover = gSecHover = gPickHover = gPickBtnHover = -1;
            gSbHover = 0; gPrevHoverZone = false;
            InvalidateRect(h, NULL, FALSE);
        }
        return 0;
    case WM_LBUTTONUP:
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
        if (gSettingsOpen || gShortcutsOpen || gMenuOpen >= 0 || gCtxOpen != 0) return 0;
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
            if (isSvgDoc()) { gSvgZoom = std::clamp(gSvgZoom * (delta > 0 ? 1.12f : 0.89f), 0.2f, 8.0f); InvalidateRect(h, NULL, FALSE); }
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
            gFlcZoom = std::clamp(gFlcZoom * (delta > 0 ? 1.1f : 0.91f), 0.4f, 2.5f);
            InvalidateRect(h, NULL, FALSE);
            return 0;
        }
        if (GetKeyState(VK_CONTROL) & 0x8000)
        {
            gFontPt = std::clamp(gFontPt + (delta > 0 ? 1 : -1), 8, 32);
            rebuildFonts(); gVisValid = false;
            int vh = std::max(1, (int)(erW.bottom - erW.top));
            HDC tdc = GetDC(h);
            int gw = tdc ? gutterWidth(tdc) : dpx(44);
            if (tdc) ReleaseDC(h, tdc);
            ensureVisRows(wrapColsFor(erW, gw));
            double maxY = editorMaxScrollY(vh);
            ed.targetScrollY = std::clamp(ed.targetScrollY, 0.0, maxY);
            ed.scrollY = std::clamp(ed.scrollY, 0.0, maxY);
            saveSettings();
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
            !gPickOpen && !gQuickOpen && !gSettingsOpen && !gShortcutsOpen && gMenuOpen < 0 && gCtxOpen == 0 &&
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
                for (int i = 0; i < 8; i++) if (PtInRect(&gTopBtns[i], pt)) { onBtn = true; break; }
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
            if (gQuickOpen)
            {
                if (PtInRect(&gQuickInputRc, pt)) { SetCursor(LoadCursorW(NULL, IDC_IBEAM)); return TRUE; }
                SetCursor(LoadCursorW(NULL, PtInRect(&gQuickListRc, pt) ? IDC_HAND : IDC_ARROW));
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
            if (gShortcutsOpen || ed.isBinary) { SetCursor(LoadCursorW(NULL, IDC_ARROW)); return TRUE; }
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
        if (gCtxOpen != 0 || gMenuOpen >= 0 || gShortcutsOpen) return 0;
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
        if (!gPickOpen && !gQuickOpen && !gSettingsOpen && !gShortcutsOpen &&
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
        if (ctrl && w == 'K' && !shift && !alt) { cancelSettingsDrop(h); commitSettingsEdits(); gShortcutsOpen = !gShortcutsOpen; gSettingsOpen = false; gMenuOpen = -1; InvalidateRect(h, NULL, FALSE); return 0; }
        if (gShortcutsOpen) { if (w == VK_ESCAPE) { gShortcutsOpen = false; InvalidateRect(h, NULL, FALSE); } return 0; }
        if (matchCombo(km.settings, w, ctrl, shift, alt) || (ctrl && w == VK_OEM_COMMA && !shift && !alt)) { cancelSettingsDrop(h); commitSettingsEdits(); gSettingsOpen = !gSettingsOpen; gShortcutsOpen = false; gMenuOpen = -1; gFindOpen = gReplaceOpen = gGotoOpen = false; InvalidateRect(h, NULL, FALSE); return 0; }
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
        if (matchCombo(km.dupLine, w, ctrl, shift, alt)) { if (ed.isBinary || (ed.flcType != 0 && !gFlcSource)) return 0; pushUndo(); ed.lines.insert(ed.lines.begin() + ed.cur.row + 1, ed.lines[ed.cur.row]); ed.cur.row++; ed.anc = ed.cur; ed.dirty = true; gVisValid = false; ed.blockCacheValid = false; gEdVer++; ensureCursorVisible(); InvalidateRect(h, NULL, FALSE); return 0; }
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
            if (w == VK_OEM_PLUS || w == VK_ADD) { gFontPt = std::min(32, gFontPt + 1); rebuildFonts(); gVisValid = false; saveSettings(); InvalidateRect(h, NULL, FALSE); return 0; }
            if (w == VK_OEM_MINUS || w == VK_SUBTRACT) { gFontPt = std::max(8, gFontPt - 1); rebuildFonts(); gVisValid = false; saveSettings(); InvalidateRect(h, NULL, FALSE); return 0; }
            if (w == '0') { gFontPt = 11; rebuildFonts(); gVisValid = false; saveSettings(); InvalidateRect(h, NULL, FALSE); return 0; }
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
        if (w == VK_LEFT) { if (ed.cur.col > 0) ed.cur.col = prevCodePoint(ed.lines[ed.cur.row], ed.cur.col); else if (ed.cur.row > 0) { ed.cur.row--; ed.cur.col = (int)ed.lines[ed.cur.row].size(); } if (!shift) ed.anc = ed.cur; ed.acOpen = false; }
        else if (w == VK_RIGHT) { if (ed.cur.col < (int)ed.lines[ed.cur.row].size()) ed.cur.col = nextCodePoint(ed.lines[ed.cur.row], ed.cur.col); else if (ed.cur.row + 1 < (int)ed.lines.size()) { ed.cur.row++; ed.cur.col = 0; } if (!shift) ed.anc = ed.cur; ed.acOpen = false; }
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
            // Smart Enter between { and } splits cleanly into 3 lines!
            if (!hadS && ed.cur.col > 0 && indLn[ed.cur.col - 1] == L'{' && ed.cur.col < (int)indLn.size() && indLn[ed.cur.col] == L'}')
            {
                insertText(L"\n" + ind + step + L"\n" + ind);
                ed.cur.row--;
                ed.cur.col = (int)(ind.size() + step.size());
                ed.anc = ed.cur;
            }
            else
            {
                if (!hadS && ed.cur.col > 0 && indLn[ed.cur.col - 1] == L'{') ind += step;
                insertText(L"\n" + ind);
            }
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
                if (changed) { ed.anc = {r0, 0}; ed.cur = {r1, (int)ed.lines[r1].size()}; ed.dirty = true; }
            }
            else if (shift)
            {
                std::wstring &ln = ed.lines[ed.cur.row];
                int rem = 0;
                while (rem < gSet.tabSize && rem < (int)ln.size() && ln[rem] == L' ') rem++;
                if (rem == 0 && !ln.empty() && ln[0] == L'\t') rem = 1;
                if (rem > 0) { pushUndo(); ln.erase(0, rem); ed.cur.col = std::max(0, ed.cur.col - rem); ed.anc = ed.cur; ed.dirty = true; }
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
                    // Smart pair delete between empty (), [], {}, "", ''
                    if (gSet.autoClose && ed.cur.col < (int)ln.size() && closePair(ln[ed.cur.col - 1]) == ln[ed.cur.col])
                        ln.erase(ed.cur.col, 1);
                    ed.cur.col = eraseBeforeCodePoint(ln, ed.cur.col);
                    ed.anc = ed.cur; ed.dirty = true;
                }
                else if (ed.cur.row > 0)
                {
                    int prevLen = (int)ed.lines[ed.cur.row - 1].size();
                    ed.lines[ed.cur.row - 1] += ed.lines[ed.cur.row];
                    ed.lines.erase(ed.lines.begin() + ed.cur.row);
                    ed.cur = {ed.cur.row - 1, prevLen}; ed.anc = ed.cur; ed.dirty = true;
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
                else if (ed.cur.col < (int)ed.lines[ed.cur.row].size()) { ed.cur.col = eraseAtCodePoint(ed.lines[ed.cur.row], ed.cur.col); ed.dirty = true; }
                else if (ed.cur.row + 1 < (int)ed.lines.size()) { ed.lines[ed.cur.row] += ed.lines[ed.cur.row + 1]; ed.lines.erase(ed.lines.begin() + ed.cur.row + 1); ed.dirty = true; }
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
        gClosing = true;
        KillTimer(h, 1);
        stopRun();
        stopAllTerminals();
        waitRecoveryThread();
        if (gBackDC) { DeleteDC(gBackDC); gBackDC = NULL; }
        if (gBackBmp) { DeleteObject(gBackBmp); gBackBmp = NULL; }
        if (gEdCacheDC) { DeleteDC(gEdCacheDC); gEdCacheDC = NULL; }
        if (gEdCacheBmp) { DeleteObject(gEdCacheBmp); gEdCacheBmp = NULL; }
        if (gRowClipRgn) DeleteObject(gRowClipRgn);
        if (gFontCode) DeleteObject(gFontCode);
        if (gFontBold) DeleteObject(gFontBold);
        if (gFontUI) DeleteObject(gFontUI);
        gPreviewImg.reset();
        if (gFontTiny) DeleteObject(gFontTiny);
        if (gPipeCSInit) { DeleteCriticalSection(&gPipeCS); gPipeCSInit = false; }
        if (gRecCSInit) { DeleteCriticalSection(&gRecCS); gRecCSInit = false; }
        PostQuitMessage(0);
        return 0;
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
    loadEmbeddedFont(101); // Google Sans Code Regular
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
