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
#include <mutex>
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


#include "src/config_data.hpp"
#include "src/state_and_procs.hpp"
#include "src/build_runner.hpp"
#include "src/ui_helpers_icons.hpp"
#include "src/editor_core.hpp"
#include "src/files_and_tools.hpp"
#include "src/syntax_highlight.hpp"
#include "src/previews_flc.hpp"
#include "src/paint.hpp"
#include "src/wndproc.hpp"
