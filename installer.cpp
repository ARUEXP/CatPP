// CatPP Setup - single-file installer (round 15)
//
// Embeds CatPP.exe, compiler\mingw.zip and busybox64.exe as resources and
// installs per-user to %LOCALAPPDATA%\Programs\CatPP:
//   * payloads (skipped when the installed file already matches)
//   * compiler pre-extracted to %LOCALAPPDATA%\CatPP\mingw64 (busybox unzip,
//     the same way the app bootstraps itself on first run)
//   * Start Menu + taskbar-pin shortcuts (the taskbar pin is also what the
//     RustyFiles Dock mirrors by default; when RustyFiles has its own pin
//     list (dock-pins.json, seeded) the pin is added there instead)
//   * Explorer "Open with CatPP" verbs (mirrors the app's own registration)
//   * ProgIds + default opener for .cpp/.h/.hpp/.glsl/.hlsl (previous
//     defaults are backed up under HKCU\Software\CatPP\AssocBackup)
//   * uninstall registration (its own copy lives in the install dir)
//
// Every step checks current state first and reports [skip] when the work is
// already done, so re-running the installer to update is cheap and safe.
// /uninstall removes everything again (restoring backed-up associations).
// /silent runs without a window.

#define WIN32_LEAN_AND_MEAN
#ifndef UNICODE
#define UNICODE
#endif
#include <windows.h>
#include <windowsx.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <shellapi.h>
#include <commctrl.h>
#include <objbase.h>
#include <sddl.h>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <string>
#include <vector>

static const wchar_t* APP_VERSION = L"1.2";
enum { IDR_APP = 101, IDR_ZIP = 102, IDR_BUSYBOX = 103, IDR_FONT = 104, IDI_MAIN = 1 };

// ---------------------------------------------------------------------------
// tiny utilities
// ---------------------------------------------------------------------------
static std::wstring lowerStr(const std::wstring& s) {
    std::wstring r = s;
    for (auto& c : r) c = (wchar_t)towlower(c);
    return r;
}
static bool containsCI(const std::wstring& hay, const std::wstring& needle) {
    return lowerStr(hay).find(lowerStr(needle)) != std::wstring::npos;
}
static std::wstring quote(const std::wstring& p) { return L"\"" + p + L"\""; }

// ---------------------------------------------------------------------------
// logging / progress callbacks (GUI worker thread or silent)
// ---------------------------------------------------------------------------
typedef void (*LogFn)(const wchar_t* line);
typedef void (*ProgFn)(int pct);
static LogFn g_logFn = NULL;
static ProgFn g_progFn = NULL;
static HANDLE g_logFile = INVALID_HANDLE_VALUE;
static void fileLog(const wchar_t* line) {
    if (g_logFile == INVALID_HANDLE_VALUE) return;
    char buf[4096];
    int n = WideCharToMultiByte(CP_UTF8, 0, line, -1, buf, (int)sizeof(buf), NULL, NULL);
    if (n > 1) {
        DWORD w = 0;
        WriteFile(g_logFile, buf, (DWORD)(n - 1), &w, NULL);
        WriteFile(g_logFile, "\r\n", 2, &w, NULL);
    }
}
static void LOGF(const wchar_t* fmt, ...) {
    if (!g_logFn) return;
    wchar_t buf[1024];
    va_list ap; va_start(ap, fmt);
    _vsnwprintf(buf, 1023, fmt, ap);
    va_end(ap);
    buf[1023] = 0;
    g_logFn(buf);
}
static void PROG(int pct) { if (g_progFn && pct >= 0 && pct <= 100) g_progFn(pct); }

// ---------------------------------------------------------------------------
// MD5 (compact, standard) - the UserChoice legacy hash seeds from MD5
// ---------------------------------------------------------------------------
static void md5sum(const uint8_t* data, size_t len, uint8_t out[16]) {
    static const uint8_t S[64] = {
        7,12,17,22, 7,12,17,22, 7,12,17,22, 7,12,17,22,
        5,9,14,20, 5,9,14,20, 5,9,14,20, 5,9,14,20,
        4,11,16,23, 4,11,16,23, 4,11,16,23, 4,11,16,23,
        6,10,15,21, 6,10,15,21, 6,10,15,21, 6,10,15,21 };
    static uint32_t K[64];
    static bool kInit = false;
    if (!kInit) {
        for (int i = 0; i < 64; i++)
            K[i] = (uint32_t)(fabs(sin((double)(i + 1))) * 4294967296.0);
        kInit = true;
    }
    uint32_t a0 = 0x67452301, b0 = 0xefcdab89, c0 = 0x98badcfe, d0 = 0x10325476;
    std::vector<uint8_t> msg(data, data + len);
    uint64_t bitlen = (uint64_t)len * 8;
    msg.push_back(0x80);
    while ((msg.size() % 64) != 56) msg.push_back(0);
    for (int i = 0; i < 8; i++) msg.push_back((uint8_t)(bitlen >> (8 * i)));
    for (size_t off = 0; off < msg.size(); off += 64) {
        uint32_t M[16];
        for (int i = 0; i < 16; i++)
            M[i] = msg[off + 4*i] | (msg[off+4*i+1] << 8) | (msg[off+4*i+2] << 16) | ((uint32_t)msg[off+4*i+3] << 24);
        uint32_t A = a0, B = b0, C = c0, D = d0;
        for (int i = 0; i < 64; i++) {
            uint32_t F; int g;
            if (i < 16)      { F = (B & C) | (~B & D); g = i; }
            else if (i < 32) { F = (D & B) | (~D & C); g = (5*i + 1) & 15; }
            else if (i < 48) { F = B ^ C ^ D;          g = (3*i + 5) & 15; }
            else             { F = C ^ (B | ~D);       g = (7*i) & 15; }
            F += A + K[i] + M[g];
            A = D; D = C; C = B;
            B += (F << S[i]) | (F >> (32 - S[i]));
        }
        a0 += A; b0 += B; c0 += C; d0 += D;
    }
    uint32_t h[4] = { a0, b0, c0, d0 };
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++) out[i*4+j] = (uint8_t)(h[i] >> (8 * j));
}

static std::string base64Encode(const uint8_t* data, size_t len) {
    static const char* T = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string r;
    for (size_t i = 0; i < len; i += 3) {
        uint32_t v = data[i] << 16;
        int rem = (int)std::min<size_t>(3, len - i);
        if (rem > 1) v |= data[i+1] << 8;
        if (rem > 2) v |= data[i+2];
        r += T[(v >> 18) & 63];
        r += T[(v >> 12) & 63];
        r += (rem > 1) ? T[(v >> 6) & 63] : '=';
        r += (rem > 2) ? T[v & 63] : '=';
    }
    return r;
}

// ---------------------------------------------------------------------------
// Legacy UserChoice hash (the SetUserFTA algorithm, as in PS-SFTA):
//   baseInfo = (ext + sid + progid + hexDateTime + userExperience).toLower()
//   hash     = custom two-round mixer seeded by MD5(UTF16LE(baseInfo)+"\0\0")
// ---------------------------------------------------------------------------
typedef int32_t i32;
typedef int64_t i64;
static i32 I32(i64 x) { return (i32)(uint32_t)((uint64_t)x); }
// PS-SFTA Get-ShiftRight: arithmetic shift, then XOR 0xFFFF0000 when the
// value is negative -> net effect is a LOGICAL shift right (zero-extended).
static i32 shr32(i32 v, int c) { return (i32)((uint32_t)v >> c); }
static i32 getLongLE(const uint8_t* b, size_t off) {
    i32 v; memcpy(&v, b + off, 4); return v; // little-endian host assumed (x86)
}

static std::wstring legacyHashFromBaseInfo(const std::wstring& baseInfoIn) {
    std::wstring baseInfo = lowerStr(baseInfoIn);
    std::vector<uint8_t> bytes;
    bytes.resize(baseInfo.size() * 2 + 2);
    if (!baseInfo.empty()) memcpy(bytes.data(), baseInfo.data(), baseInfo.size() * 2);
    bytes[baseInfo.size() * 2] = 0; bytes[baseInfo.size() * 2 + 1] = 0;
    uint8_t md5[16];
    md5sum(bytes.data(), bytes.size(), md5);
    i64 lengthBase = (i64)baseInfo.size() * 2 + 2;
    i64 length = ((lengthBase & 4) <= 1 ? 1 : 0) + (lengthBase >> 2) - 1;
    if (length <= 1) return L"";
    auto B = [&](size_t off) -> i32 { return getLongLE(bytes.data(), off); };
    i32 outHash[4] = { 0, 0, 0, 0 };
    // round 1 (MD51/MD52 seed from the MD5 digest, like PS-SFTA Get-Long $bytesMD5)
    {
        i64 md51 = (i64)I32(getLongLE(md5, 0) | 1) + 0x69FB0000LL;
        i64 md52 = (i64)I32(getLongLE(md5, 4) | 1) + 0x13DB0000LL;
        i32 out1 = 0, out2 = 0, cache = 0;
        size_t pdata = 0;
        i64 counter = (i64)shr32(I32(length - 2), 1) + 1;
        while (counter) {
            counter--;
            i32 r0 = I32((i64)B(pdata) + out1);
            i32 r1_0 = B(pdata + 4);
            pdata += 8;
            i32 r2_0 = I32((i64)r0 * md51 - 0x10FA9605LL * shr32(r0, 16));
            i32 r2_1 = I32(0x79F8A395LL * r2_0 + 0x689B6B9FL * shr32(r2_0, 16));
            i32 r3   = I32(0xEA970001LL * r2_1 - 0x3C101569LL * shr32(r2_1, 16));
            i32 r4_0 = I32(r3 + r1_0);
            i32 r5_0 = I32(cache + r3);
            i32 r6_0 = I32((i64)r4_0 * md52 - 0x3CE8EC25LL * shr32(r4_0, 16));
            i32 r6_1 = I32(0x59C3AF2DLL * r6_0 - 0x2232E0F1LL * shr32(r6_0, 16));
            out1 = I32(0x1EC90001LL * r6_1 + 0x35BD1EC9LL * shr32(r6_1, 16));
            out2 = I32(r5_0 + out1);
            cache = out2;
        }
        outHash[0] = out1; outHash[1] = out2;
    }
    // round 2
    {
        i64 md51 = (i64)I32(getLongLE(md5, 0) | 1);
        i64 md52 = (i64)I32(getLongLE(md5, 4) | 1);
        i32 out1 = 0, out2 = 0, cache = 0;
        size_t pdata = 0;
        i64 counter = (i64)shr32(I32(length - 2), 1) + 1;
        while (counter) {
            counter--;
            i32 r0 = I32((i64)B(pdata) + out1);
            pdata += 8;
            i32 r1_0 = I32((i64)r0 * md51);
            i32 r1_1 = I32(0xB1110000LL * r1_0 - 0x30674EEFLL * shr32(r1_0, 16));
            i32 r2_0 = I32(0x5B9F0000LL * r1_1 - 0x78F7A461LL * shr32(r1_1, 16));
            i32 r2_1 = I32(0x12CEB96DLL * shr32(r2_0, 16) - 0x46930000LL * r2_0);
            i32 r3   = I32(0x1D830000LL * r2_1 + 0x257E1D83LL * shr32(r2_1, 16));
            i32 r4_0 = I32(md52 * ((i64)r3 + B(pdata - 4)));
            i32 r4_1 = I32(0x16F50000LL * r4_0 - 0x5D8BE90BLL * shr32(r4_0, 16));
            i32 r5_0 = I32(0x96FF0000LL * r4_1 - 0x2C7C6901LL * shr32(r4_1, 16));
            i32 r5_1 = I32(0x2B890000LL * r5_0 + 0x7C932B89LL * shr32(r5_0, 16));
            out1 = I32(0x9F690000LL * r5_1 - 0x405B6097LL * shr32(r5_1, 16));
            out2 = I32(out1 + cache + r3);
            cache = out2;
        }
        outHash[2] = out1; outHash[3] = out2;
    }
    i32 hv1 = I32(outHash[2] ^ outHash[0]);
    i32 hv2 = I32(outHash[3] ^ outHash[1]);
    uint8_t res[8];
    memcpy(res, &hv1, 4); memcpy(res + 4, &hv2, 4);
    std::string b64 = base64Encode(res, 8);
    return std::wstring(b64.begin(), b64.end());
}

static std::wstring userSidString() {
    HANDLE tok = NULL;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &tok)) return L"";
    TOKEN_USER* tu = NULL;
    DWORD need = 0;
    GetTokenInformation(tok, TokenUser, NULL, 0, &need);
    std::wstring sid;
    if (need) {
        tu = (TOKEN_USER*)malloc(need);
        if (tu && GetTokenInformation(tok, TokenUser, tu, need, &need)) {
            LPWSTR s = NULL;
            if (ConvertSidToStringSidW(tu->User.Sid, &s) && s) { sid = s; LocalFree(s); }
        }
        free(tu);
    }
    if (tok) CloseHandle(tok);
    return lowerStr(sid);
}

static std::wstring userExperienceString() {
    wchar_t sys[MAX_PATH] = {};
    std::wstring dll;
    if (GetSystemDirectoryW(sys, MAX_PATH)) dll = std::wstring(sys) + L"\\Shell32.dll";
    std::wstring found;
    if (!dll.empty()) {
        HANDLE hf = CreateFileW(dll.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                NULL, OPEN_EXISTING, 0, NULL);
        if (hf != INVALID_HANDLE_VALUE) {
            LARGE_INTEGER sz{};
            if (GetFileSizeEx(hf, &sz) && sz.QuadPart > 0 && sz.QuadPart < 64 * 1024 * 1024) {
                std::vector<uint8_t> buf((size_t)sz.QuadPart + 4, 0);
                DWORD got = 0;
                if (ReadFile(hf, buf.data(), (DWORD)sz.QuadPart, &got, NULL) && got > 0) {
                    const wchar_t* needle = L"User Choice set via Windows User Experience";
                    size_t nlen = wcslen(needle) * 2;
                    for (size_t i = 0; i + nlen < got; i += 2) {
                        if (memcmp(buf.data() + i, needle, nlen) == 0) {
                            const wchar_t* p = (const wchar_t*)(buf.data() + i);
                            size_t maxc = (got - i) / 2;
                            size_t j = 0;
                            while (j < maxc && p[j]) { if (p[j] == L'}') { j++; break; } j++; }
                            found.assign(p, j);
                            break;
                        }
                    }
                }
            }
            CloseHandle(hf);
        }
    }
    if (found.empty())
        found = L"User Choice set via Windows User Experience {D18B6DD5-6124-4341-9318-804003BAFA0B}";
    return found;
}

static std::wstring hexDateTimeNow() {
    SYSTEMTIME st{};
    GetLocalTime(&st);
    st.wSecond = 0; st.wMilliseconds = 0;
    FILETIME ft{};
    SystemTimeToFileTime(&st, &ft);
    uint64_t v = ((uint64_t)ft.dwHighDateTime << 32) | ft.dwLowDateTime;
    wchar_t buf[32];
    _snwprintf(buf, 31, L"%08x%08x", (uint32_t)(v >> 32), (uint32_t)v);
    buf[31] = 0;
    return buf;
}

static std::wstring computeUserChoiceHash(const wchar_t* ext, const wchar_t* progId) {
    std::wstring baseInfo = std::wstring(ext) + userSidString() + progId +
                            hexDateTimeNow() + userExperienceString();
    return legacyHashFromBaseInfo(baseInfo); // lowercases internally, like PS-SFTA
}

// ---------------------------------------------------------------------------
// paths
// ---------------------------------------------------------------------------
static std::wstring folderPath(int csidl) {
    wchar_t buf[MAX_PATH] = {};
    if (FAILED(SHGetFolderPathW(NULL, csidl, NULL, 0, buf))) return L"";
    return buf;
}
static std::wstring localAppData() { return folderPath(CSIDL_LOCAL_APPDATA); }
static std::wstring roamAppData() { return folderPath(CSIDL_APPDATA); }
static std::wstring installDir() {
    std::wstring la = localAppData();
    if (la.empty()) {
        wchar_t tmp[MAX_PATH] = {};
        GetTempPathW(MAX_PATH, tmp);
        la = tmp;
    }
    return la + L"\\Programs\\CatPP";
}
static std::wstring appExeDest() { return installDir() + L"\\CatPP.exe"; }
static std::wstring uninstallExeDest() { return installDir() + L"\\uninstall.exe"; }
static std::wstring zipDest() { return installDir() + L"\\compiler\\mingw.zip"; }
static std::wstring mingwBaseDir() { return localAppData() + L"\\CatPP"; }
static std::wstring mingwDir() { return mingwBaseDir() + L"\\mingw64"; }
static std::wstring gppPath() { return mingwDir() + L"\\bin\\g++.exe"; }
static std::wstring startMenuDir() { return folderPath(CSIDL_PROGRAMS) + L"\\CatPP"; }
static std::wstring taskbarDir() {
    return roamAppData() + L"\\Microsoft\\Internet Explorer\\Quick Launch\\User Pinned\\TaskBar";
}
static std::wstring modulePath() {
    wchar_t buf[MAX_PATH] = {};
    GetModuleFileNameW(NULL, buf, MAX_PATH);
    return buf;
}

// ---------------------------------------------------------------------------
// file helpers
// ---------------------------------------------------------------------------
static bool ensureDir(const std::wstring& path) {
    if (path.empty()) return false;
    std::wstring p = path;
    for (size_t i = 1; i <= p.size(); i++) {
        if (i == p.size() || p[i] == L'\\' || p[i] == L'/') {
            std::wstring part = p.substr(0, i);
            if (!part.empty() && part.back() != L':')
                CreateDirectoryW(part.c_str(), NULL);
        }
    }
    return GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES;
}
static bool fileExists(const std::wstring& p) {
    return GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES;
}
static int64_t fileSizeOf(const std::wstring& p) {
    HANDLE hf = CreateFileW(p.c_str(), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (hf == INVALID_HANDLE_VALUE) return -1;
    LARGE_INTEGER sz{};
    int64_t r = -1;
    if (GetFileSizeEx(hf, &sz)) r = (int64_t)sz.QuadPart;
    CloseHandle(hf);
    return r;
}
static uint64_t resourceSize(int id) {
    HRSRC hr = FindResourceW(NULL, MAKEINTRESOURCEW(id), RT_RCDATA);
    if (!hr) return 0;
    return SizeofResource(NULL, hr);
}
static bool writeResourceToFile(int id, const std::wstring& dest) {
    HRSRC hr = FindResourceW(NULL, MAKEINTRESOURCEW(id), RT_RCDATA);
    if (!hr) return false;
    DWORD sz = SizeofResource(NULL, hr);
    HGLOBAL hg = LoadResource(NULL, hr);
    if (!hg || !sz) return false;
    const uint8_t* data = (const uint8_t*)LockResource(hg);
    if (!data) return false;
    size_t slash = dest.find_last_of(L'\\');
    if (slash != std::wstring::npos) ensureDir(dest.substr(0, slash));
    HANDLE hf = CreateFileW(dest.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    if (hf == INVALID_HANDLE_VALUE) return false;
    bool ok = true;
    DWORD off = 0;
    while (off < sz) {
        DWORD chunk = sz - off; if (chunk > 1 << 20) chunk = 1 << 20;
        DWORD wrote = 0;
        if (!WriteFile(hf, data + off, chunk, &wrote, NULL) || !wrote) { ok = false; break; }
        off += wrote;
    }
    CloseHandle(hf);
    return ok;
}
static bool runAndWait(const std::wstring& cmdline, const std::wstring& cwd, DWORD timeoutMs) {
    std::vector<wchar_t> buf(cmdline.begin(), cmdline.end());
    buf.push_back(0);
    STARTUPINFOW si{}; si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES;
    HANDLE hNul = CreateFileW(L"NUL", GENERIC_WRITE, FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    si.hStdOutput = hNul != INVALID_HANDLE_VALUE ? hNul : NULL;
    si.hStdError = hNul != INVALID_HANDLE_VALUE ? hNul : NULL;
    si.hStdInput = NULL;
    PROCESS_INFORMATION pi{};
    BOOL spawned = CreateProcessW(NULL, buf.data(), NULL, NULL, TRUE, CREATE_NO_WINDOW, NULL,
                                  cwd.empty() ? NULL : cwd.c_str(), &si, &pi);
    if (hNul != INVALID_HANDLE_VALUE) CloseHandle(hNul);
    if (!spawned) return false;
    WaitForSingleObject(pi.hProcess, timeoutMs);
    DWORD rc = 1;
    GetExitCodeProcess(pi.hProcess, &rc);
    CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    return rc == 0;
}

// ---------------------------------------------------------------------------
// registry helpers
// ---------------------------------------------------------------------------
static bool regReadString(HKEY root, const wchar_t* sub, const wchar_t* name, std::wstring& out) {
    HKEY hk = NULL;
    if (RegOpenKeyExW(root, sub, 0, KEY_QUERY_VALUE, &hk) != ERROR_SUCCESS) return false;
    wchar_t buf[2048];
    DWORD cb = sizeof(buf), type = 0;
    LSTATUS r = RegQueryValueExW(hk, name, NULL, &type, (LPBYTE)buf, &cb);
    RegCloseKey(hk);
    if (r != ERROR_SUCCESS || type != REG_SZ) return false;
    out.assign(buf, cb / sizeof(wchar_t));
    if (!out.empty() && out.back() == 0) out.pop_back();
    return true;
}
// returns 1 = written, 0 = already correct (skipped), -1 = failed
static int regWriteString(HKEY root, const wchar_t* sub, const wchar_t* name, const wchar_t* value) {
    std::wstring cur;
    if (regReadString(root, sub, name, cur) && cur == value) return 0;
    HKEY hk = NULL;
    if (RegCreateKeyExW(root, sub, 0, NULL, 0, KEY_SET_VALUE, NULL, &hk, NULL) != ERROR_SUCCESS) return -1;
    LSTATUS r = RegSetValueExW(hk, name, 0, REG_SZ, (const BYTE*)value,
                               (DWORD)((wcslen(value) + 1) * sizeof(wchar_t)));
    RegCloseKey(hk);
    return r == ERROR_SUCCESS ? 1 : -1;
}
static int regWriteDword(HKEY root, const wchar_t* sub, const wchar_t* name, uint32_t value) {
    HKEY hk = NULL;
    if (RegOpenKeyExW(root, sub, 0, KEY_QUERY_VALUE, &hk) == ERROR_SUCCESS) {
        uint32_t cur = 0; DWORD cb = 4, type = 0;
        if (RegQueryValueExW(hk, name, NULL, &type, (LPBYTE)&cur, &cb) == ERROR_SUCCESS && type == REG_DWORD && cur == value) {
            RegCloseKey(hk);
            return 0;
        }
        RegCloseKey(hk);
    }
    if (RegCreateKeyExW(root, sub, 0, NULL, 0, KEY_SET_VALUE, NULL, &hk, NULL) != ERROR_SUCCESS) return -1;
    LSTATUS r = RegSetValueExW(hk, name, 0, REG_DWORD, (const BYTE*)&value, 4);
    RegCloseKey(hk);
    return r == ERROR_SUCCESS ? 1 : -1;
}
static void regDeleteValue(HKEY root, const wchar_t* sub, const wchar_t* name) {
    HKEY hk = NULL;
    if (RegOpenKeyExW(root, sub, 0, KEY_SET_VALUE, &hk) == ERROR_SUCCESS) {
        RegDeleteValueW(hk, name);
        RegCloseKey(hk);
    }
}

// ---------------------------------------------------------------------------
// shortcuts
// ---------------------------------------------------------------------------
static bool createShortcut(const std::wstring& lnkPath, const std::wstring& target,
                           const wchar_t* args, const wchar_t* desc) {
    size_t slash = lnkPath.find_last_of(L'\\');
    if (slash != std::wstring::npos) ensureDir(lnkPath.substr(0, slash));
    IShellLinkW* psl = NULL;
    HRESULT hr = CoCreateInstance(CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER,
                                  IID_IShellLinkW, (void**)&psl);
    if (!psl) return false;
    psl->SetPath(target.c_str());
    if (args && *args) psl->SetArguments(args);
    if (desc) psl->SetDescription(desc);
    psl->SetWorkingDirectory(installDir().c_str());
    psl->SetIconLocation(target.c_str(), 0);
    IPersistFile* ppf = NULL;
    bool ok = false;
    if (SUCCEEDED(psl->QueryInterface(IID_IPersistFile, (void**)&ppf)) && ppf) {
        ok = SUCCEEDED(ppf->Save(lnkPath.c_str(), TRUE));
        ppf->Release();
    }
    psl->Release();
    return ok;
}

// ---------------------------------------------------------------------------
// Explorer verbs + progids (mirror the app's shellRegister exactly)
// ---------------------------------------------------------------------------
static void writeVerb(const wchar_t* sub, const wchar_t* label, const wchar_t* cmd, const wchar_t* exe) {
    regWriteString(HKEY_CURRENT_USER, sub, NULL, label);
    regWriteString(HKEY_CURRENT_USER, sub, L"Icon", exe);
    std::wstring cmdSub = std::wstring(sub) + L"\\command";
    regWriteString(HKEY_CURRENT_USER, cmdSub.c_str(), NULL, cmd);
}
static void registerVerbs(const std::wstring& exe) {
    std::wstring q = quote(exe) + L" \"%1\"";
    std::wstring qv = quote(exe) + L" \"%V\"";
    writeVerb(L"Software\\Classes\\*\\shell\\CatPP", L"Open with CatPP", q.c_str(), exe.c_str());
    writeVerb(L"Software\\Classes\\Directory\\shell\\CatPP", L"Open with CatPP", q.c_str(), exe.c_str());
    writeVerb(L"Software\\Classes\\Directory\\Background\\shell\\CatPP", L"Open with CatPP", qv.c_str(), exe.c_str());
    writeVerb(L"Software\\Classes\\Drive\\shell\\CatPP", L"Open with CatPP", q.c_str(), exe.c_str());
    // .floc progid, like the app
    regWriteString(HKEY_CURRENT_USER, L"Software\\Classes\\.floc", NULL, L"CatPP.floc");
    regWriteString(HKEY_CURRENT_USER, L"Software\\Classes\\CatPP.floc", NULL, L"CatPP Flowchart");
    regWriteString(HKEY_CURRENT_USER, L"Software\\Classes\\CatPP.floc\\DefaultIcon", NULL, (exe + L",0").c_str());
    writeVerb(L"Software\\Classes\\CatPP.floc\\shell\\open", L"Open", q.c_str(), exe.c_str());
}
static void removeVerbs() {
    const wchar_t* subs[] = {
        L"Software\\Classes\\*\\shell\\CatPP",
        L"Software\\Classes\\Directory\\shell\\CatPP",
        L"Software\\Classes\\Directory\\Background\\shell\\CatPP",
        L"Software\\Classes\\Drive\\shell\\CatPP",
    };
    for (auto s : subs) RegDeleteTreeW(HKEY_CURRENT_USER, s);
    std::wstring cur;
    if (regReadString(HKEY_CURRENT_USER, L"Software\\Classes\\.floc", NULL, cur) && cur == L"CatPP.floc")
        regDeleteValue(HKEY_CURRENT_USER, L"Software\\Classes\\.floc", NULL);
    RegDeleteTreeW(HKEY_CURRENT_USER, L"Software\\Classes\\CatPP.floc");
}

// ---------------------------------------------------------------------------
// file-type defaults (.cpp .h .hpp .glsl .hlsl)
// ---------------------------------------------------------------------------
struct ExtInfo { const wchar_t* ext; const wchar_t* progId; const wchar_t* friendly; };
static const ExtInfo EXTS[] = {
    { L".cpp",  L"CatPP.cpp",  L"C++ Source File" },
    { L".h",    L"CatPP.h",    L"C/C++ Header File" },
    { L".hpp",  L"CatPP.hpp",  L"C++ Header File" },
    { L".glsl", L"CatPP.glsl", L"GLSL Shader" },
    { L".hlsl", L"CatPP.hlsl", L"HLSL Shader" },
};
static const wchar_t* BACKUP_SUB = L"Software\\CatPP\\AssocBackup";

static void backupOnce(const wchar_t* name, const wchar_t* valueOrNull) {
    std::wstring existing;
    if (regReadString(HKEY_CURRENT_USER, BACKUP_SUB, name, existing)) return; // keep first-ever backup
    regWriteString(HKEY_CURRENT_USER, BACKUP_SUB, name, valueOrNull ? valueOrNull : L"(none)");
}

static void registerProgId(const ExtInfo& e, const std::wstring& exe) {
    std::wstring base = std::wstring(L"Software\\Classes\\") + e.progId;
    regWriteString(HKEY_CURRENT_USER, base.c_str(), NULL, e.friendly);
    regWriteString(HKEY_CURRENT_USER, (base + L"\\DefaultIcon").c_str(), NULL, (exe + L",0").c_str());
    writeVerb((base + L"\\shell\\open").c_str(), L"Open", (quote(exe) + L" \"%1\"").c_str(), exe.c_str());
    // OpenWithProgids (HKCU class ext) - makes the ProgId a registered handler
    std::wstring ow = std::wstring(L"Software\\Classes\\") + e.ext + L"\\OpenWithProgids";
    HKEY hk = NULL;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, ow.c_str(), 0, NULL, 0, KEY_SET_VALUE, NULL, &hk, NULL) == ERROR_SUCCESS) {
        // REG_NONE empty value named by the ProgId (PS-SFTA Register-FTA does the same)
        RegSetValueExW(hk, e.progId, 0, REG_NONE, NULL, 0);
        RegCloseKey(hk);
    }
    // RegisteredApplications capability: appear in Settings > Default apps
    std::wstring sup = L"Software\\Classes\\Applications\\CatPP.exe\\SupportedTypes";
    regWriteString(HKEY_CURRENT_USER, sup.c_str(), e.ext, e.progId);
    // suppress the "better default app" toast for our handler
    regWriteDword(HKEY_CURRENT_USER,
                  L"Software\\Microsoft\\Windows\\CurrentVersion\\ApplicationAssociationToasts",
                  (std::wstring(e.progId) + L"_" + e.ext).c_str(), 0);
}
static void registerAppCapability(const std::wstring& exe) {
    regWriteString(HKEY_CURRENT_USER, L"Software\\Classes\\Applications\\CatPP.exe", NULL, L"CatPP");
    regWriteString(HKEY_CURRENT_USER, L"Software\\Classes\\Applications\\CatPP.exe\\shell\\open\\command",
                   NULL, (quote(exe) + L" \"%1\"").c_str());
    regWriteString(HKEY_CURRENT_USER, L"Software\\Classes\\Applications\\CatPP.exe\\DefaultIcon", NULL, (exe + L",0").c_str());
    regWriteString(HKEY_CURRENT_USER, L"Software\\Classes\\Applications\\CatPP.exe\\shell\\open", NULL, L"Open");
}

// set UserChoice (ProgId + legacy hash). Returns true if it changed anything.
static bool setUserChoice(const wchar_t* ext, const wchar_t* progId) {
    std::wstring sub = std::wstring(L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\FileExts\\") +
                       ext + L"\\UserChoice";
    std::wstring cur;
    bool have = regReadString(HKEY_CURRENT_USER, sub.c_str(), L"ProgId", cur);
    if (have && cur == progId) return false; // already ours: skip
    backupOnce((std::wstring(ext) + L"_uc").c_str(), have ? cur.c_str() : NULL);
    RegDeleteTreeW(HKEY_CURRENT_USER, sub.c_str());
    std::wstring hash = computeUserChoiceHash(ext, progId);
    if (hash.empty()) return false;
    // PS-SFTA writes Hash first, then ProgId (fresh key, fresh timestamp minute)
    regWriteString(HKEY_CURRENT_USER, sub.c_str(), L"Hash", hash.c_str());
    regWriteString(HKEY_CURRENT_USER, sub.c_str(), L"ProgId", progId);
    return true;
}

static void setDefaultForExt(const ExtInfo& e) {
    std::wstring classSub = std::wstring(L"Software\\Classes\\") + e.ext;
    std::wstring cur;
    bool have = regReadString(HKEY_CURRENT_USER, classSub.c_str(), NULL, cur);
    backupOnce(e.ext, have ? cur.c_str() : NULL);
    if (!have || cur != e.progId)
        regWriteString(HKEY_CURRENT_USER, classSub.c_str(), NULL, e.progId);
    bool changed = setUserChoice(e.ext, e.progId);
    LOGF(L"  default opener %s -> CatPP (%s)", e.ext, changed ? L"set" : L"already CatPP, skipped");
}

static void removeDefaultForExt(const ExtInfo& e) {
    std::wstring classSub = std::wstring(L"Software\\Classes\\") + e.ext;
    std::wstring ucSub = std::wstring(L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\FileExts\\") +
                         e.ext + L"\\UserChoice";
    auto isOurs = [&](const wchar_t* sub, const wchar_t* name) {
        std::wstring v;
        return regReadString(HKEY_CURRENT_USER, sub, name, v) && v == e.progId;
    };
    std::wstring bakClass, bakUc;
    bool haveClassBak = regReadString(HKEY_CURRENT_USER, BACKUP_SUB, e.ext, bakClass);
    bool haveUcBak = regReadString(HKEY_CURRENT_USER, BACKUP_SUB, (std::wstring(e.ext) + L"_uc").c_str(), bakUc);
    // class default
    if (isOurs(classSub.c_str(), NULL)) {
        if (haveClassBak && bakClass != L"(none)")
            regWriteString(HKEY_CURRENT_USER, classSub.c_str(), NULL, bakClass.c_str());
        else if (haveClassBak)
            regDeleteValue(HKEY_CURRENT_USER, classSub.c_str(), NULL);
    }
    // UserChoice
    if (isOurs(ucSub.c_str(), L"ProgId")) {
        if (haveUcBak && bakUc != L"(none)") {
            RegDeleteTreeW(HKEY_CURRENT_USER, ucSub.c_str());
            std::wstring h = computeUserChoiceHash(e.ext, bakUc.c_str());
            if (!h.empty()) {
                regWriteString(HKEY_CURRENT_USER, ucSub.c_str(), L"Hash", h.c_str());
                regWriteString(HKEY_CURRENT_USER, ucSub.c_str(), L"ProgId", bakUc.c_str());
            }
        } else {
            RegDeleteTreeW(HKEY_CURRENT_USER, ucSub.c_str());
        }
    }
    // OpenWithProgids value + toast
    regDeleteValue(HKEY_CURRENT_USER, (classSub + L"\\OpenWithProgids").c_str(), e.progId);
    regDeleteValue(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\ApplicationAssociationToasts",
                   (std::wstring(e.progId) + L"_" + e.ext).c_str());
}

static bool hashVersionIsRotated() {
    // Win11 24H2+ AppDefaultHashRotation: HKLM\...\SystemProtectedUserData\<SID>\AnyoneRead\AppDefaults HashVersion=1
    std::wstring sid = userSidString();
    // the key uses the canonical-case SID; our lowercased form differs only in 's' - try both
    for (int variant = 0; variant < 2; variant++) {
        std::wstring s = sid;
        if (variant == 0 && !s.empty()) s[0] = L'S';
        std::wstring sub = L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\SystemProtectedUserData\\" + s +
                           L"\\AnyoneRead\\AppDefaults";
        HKEY hk = NULL;
        if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, sub.c_str(), 0, KEY_QUERY_VALUE, &hk) == ERROR_SUCCESS) {
            uint32_t v = 0; DWORD cb = 4, type = 0;
            LSTATUS r = RegQueryValueExW(hk, L"HashVersion", NULL, &type, (LPBYTE)&v, &cb);
            RegCloseKey(hk);
            if (r == ERROR_SUCCESS && v >= 1) return true;
        }
    }
    return false;
}

// ---------------------------------------------------------------------------
// RustyFiles dock pin (dock-pins.json)
// Schema (rf_win::dock::ownpins::PinFile): {version, seeded, pins[], left[]}
// OwnPin: {name, aumid?, exe?, launch{kind,path,args?}, icon{kind,...}}
// Only edited when seeded==true (the file is then the island's list);
// otherwise the Dock mirrors the Windows taskbar pins and our taskbar
// shortcut already covers it.
// ---------------------------------------------------------------------------
static std::string jsonEscape(const std::string& s) {
    std::string r;
    for (char c : s) {
        if (c == '\\') r += "\\\\";
        else if (c == '"') r += "\\\"";
        else if ((unsigned char)c < 0x20) { char b[8]; sprintf(b, "\\u%04x", c); r += b; }
        else r += c;
    }
    return r;
}
static std::string narrow(const std::wstring& w) {
    std::string r;
    int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), NULL, 0, NULL, NULL);
    if (n <= 0) return r;
    r.resize(n);
    WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), &r[0], n, NULL, NULL);
    return r;
}
static bool containsCIStr(const std::string& hay, const std::string& needleLower) {
    // needleLower must already be lowercase ASCII
    size_t n = needleLower.size();
    if (n == 0 || hay.size() < n) return false;
    for (size_t i = 0; i + n <= hay.size(); i++) {
        bool ok = true;
        for (size_t j = 0; j < n; j++) {
            char c = hay[i + j];
            if (c >= 'A' && c <= 'Z') c += 32;
            if (c != needleLower[j]) { ok = false; break; }
        }
        if (ok) return true;
    }
    return false;
}
// bracket-match a JSON array; startAt points just after '['. Returns index of matching ']' or npos.
static size_t matchArrayEnd(const std::string& s, size_t startAt) {
    int depth = 1;
    bool inStr = false, esc = false;
    for (size_t i = startAt; i < s.size(); i++) {
        char c = s[i];
        if (inStr) {
            if (esc) esc = false;
            else if (c == '\\') esc = true;
            else if (c == '"') inStr = false;
        } else {
            if (c == '"') inStr = true;
            else if (c == '[' || c == '{') depth++;
            else if (c == ']' || c == '}') { depth--; if (depth == 0) return i; }
        }
    }
    return std::string::npos;
}
// top-level object spans inside s[l..r] (array content)
static std::vector<std::pair<size_t, size_t>> topObjectSpans(const std::string& s, size_t l, size_t r) {
    std::vector<std::pair<size_t, size_t>> out;
    size_t i = l;
    while (i < r) {
        if (s[i] == '"') { // skip string
            i++;
            while (i < r) { if (s[i] == '\\') i++; else if (s[i] == '"') { i++; break; } i++; }
            continue;
        }
        if (s[i] == '{') {
            size_t start = i;
            int depth = 1; bool inStr = false, esc = false;
            i++;
            while (i < r && depth > 0) {
                char c = s[i];
                if (inStr) { if (esc) esc = false; else if (c == '\\') esc = true; else if (c == '"') inStr = false; }
                else if (c == '"') inStr = true;
                else if (c == '{' || c == '[') depth++;
                else if (c == '}' || c == ']') depth--;
                i++;
            }
            out.push_back({ start, i });
            continue;
        }
        i++;
    }
    return out;
}
static bool findKeyArray(const std::string& s, const char* key, size_t& arrOpen, size_t& arrClose) {
    std::string pat = std::string("\"") + key + "\"";
    size_t p = s.find(pat);
    if (p == std::string::npos) return false;
    size_t colon = s.find(':', p + pat.size());
    if (colon == std::string::npos) return false;
    size_t ob = s.find('[', colon);
    if (ob == std::string::npos) return false;
    size_t cb = matchArrayEnd(s, ob + 1);
    if (cb == std::string::npos) return false;
    arrOpen = ob; arrClose = cb;
    return true;
}
static std::string readWholeFile(const std::wstring& path, bool& okk) {
    okk = false;
    HANDLE hf = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (hf == INVALID_HANDLE_VALUE) return "";
    LARGE_INTEGER sz{};
    if (!GetFileSizeEx(hf, &sz) || sz.QuadPart < 0 || sz.QuadPart > 16 * 1024 * 1024) { CloseHandle(hf); return ""; }
    std::string data((size_t)sz.QuadPart, 0);
    DWORD got = 0;
    okk = ReadFile(hf, &data[0], (DWORD)sz.QuadPart, &got, NULL) && got == (DWORD)sz.QuadPart;
    CloseHandle(hf);
    return data;
}
static bool writeWholeFile(const std::wstring& path, const std::string& data) {
    HANDLE hf = CreateFileW(path.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    if (hf == INVALID_HANDLE_VALUE) return false;
    DWORD wrote = 0;
    bool ok = WriteFile(hf, data.data(), (DWORD)data.size(), &wrote, NULL) && wrote == data.size();
    CloseHandle(hf);
    return ok;
}
static std::wstring findDockPinsFile() {
    std::vector<std::wstring> cand;
    std::wstring ad = roamAppData();
    if (!ad.empty()) cand.push_back(ad + L"\\rustyfiles\\dock-pins.json");
    for (auto& c : cand) if (fileExists(c)) return c;
    // shallow scan of %APPDATA% and %LOCALAPPDATA% subfolders
    const wchar_t* roots[2] = { NULL, NULL };
    std::wstring la = localAppData();
    roots[0] = ad.c_str(); roots[1] = la.c_str();
    for (int r = 0; r < 2; r++) {
        if (!roots[r] || !*roots[r]) continue;
        std::wstring pat = std::wstring(roots[r]) + L"\\*";
        WIN32_FIND_DATAW fd{};
        HANDLE hf = FindFirstFileW(pat.c_str(), &fd);
        if (hf == INVALID_HANDLE_VALUE) continue;
        do {
            if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) continue;
            if (fd.cFileName[0] == L'.') continue;
            std::wstring f = std::wstring(roots[r]) + L"\\" + fd.cFileName + L"\\dock-pins.json";
            if (fileExists(f)) { FindClose(hf); return f; }
        } while (FindNextFileW(hf, &fd));
        FindClose(hf);
    }
    return L"";
}
static std::string dockPinJson(const std::wstring& exe) {
    std::string p = jsonEscape(narrow(exe));
    std::string pl = p;
    for (auto& c : pl) if (c >= 'A' && c <= 'Z') c += 32;
    return std::string("{\"name\":\"CatPP\",\"aumid\":null,\"exe\":\"") + pl +
           "\",\"launch\":{\"kind\":\"exe\",\"path\":\"" + p + "\",\"args\":\"\"}," +
           "\"icon\":{\"kind\":\"resource\",\"file\":\"" + p + "\",\"index\":0}}";
}
// add=true installs the pin, false removes it. Returns log-friendly status.
static void rustyFilesPin(bool add) {
    std::wstring path = findDockPinsFile();
    if (path.empty()) {
        LOGF(L"  RustyFiles dock: not detected (taskbar pin covers its mirror)");
        return;
    }
    bool okk = false;
    std::string s = readWholeFile(path, okk);
    if (!okk) { LOGF(L"  RustyFiles dock: dock-pins.json unreadable, skipped"); return; }
    // seeded?
    size_t sp = s.find("\"seeded\"");
    bool seeded = false;
    if (sp != std::string::npos) {
        size_t colon = s.find(':', sp);
        if (colon != std::string::npos) {
            size_t t = s.find_first_not_of(" \t\r\n", colon + 1);
            seeded = (t != std::string::npos && s.compare(t, 4, "true") == 0);
        }
    }
    if (!seeded) {
        LOGF(L"  RustyFiles dock: mirrors taskbar pins (pin placed there)");
        return;
    }
    std::string exeLower = narrow(appExeDest());
    for (auto& c : exeLower) if (c >= 'A' && c <= 'Z') c += 32;
    std::string needle = jsonEscape(exeLower);
    size_t ao = 0, ac = 0;
    bool found = containsCIStr(s, needle);
    if (add) {
        if (found) { LOGF(L"  RustyFiles dock: already pinned, skipped"); return; }
        if (!findKeyArray(s, "pins", ao, ac)) { LOGF(L"  RustyFiles dock: pins array not found, skipped"); return; }
        auto spans = topObjectSpans(s, ao + 1, ac);
        std::string pin = dockPinJson(appExeDest());
        std::string rebuilt;
        rebuilt += "[\n";
        for (auto& sp2 : spans) rebuilt += "    " + s.substr(sp2.first, sp2.second - sp2.first) + ",\n";
        rebuilt += "    " + pin + "\n  ]";
        std::string ns = s.substr(0, ao) + rebuilt + s.substr(ac + 1);
        writeWholeFile(path + L".catpp-bak", s);
        if (writeWholeFile(path, ns)) LOGF(L"  RustyFiles dock: CatPP pinned (dock-pins.json updated)");
        else LOGF(L"  RustyFiles dock: write failed, skipped");
    } else {
        if (!found) { LOGF(L"  RustyFiles dock: no CatPP pin found, skipped"); return; }
        const char* keys[2] = { "pins", "left" };
        for (int k = 0; k < 2; k++) {
            if (!findKeyArray(s, keys[k], ao, ac)) continue;
            auto spans = topObjectSpans(s, ao + 1, ac);
            bool removed = false;
            std::string rebuilt = "[";
            bool first = true;
            for (auto& sp2 : spans) {
                std::string item = s.substr(sp2.first, sp2.second - sp2.first);
                if (!removed && containsCIStr(item, needle)) { removed = true; continue; }
                rebuilt += first ? "\n    " : ",\n    ";
                rebuilt += item;
                first = false;
            }
            if (removed) {
                if (!first) rebuilt += "\n  ]"; else rebuilt += "]";
                std::string ns = s.substr(0, ao) + rebuilt + s.substr(ac + 1);
                writeWholeFile(path + L".catpp-bak", s);
                if (writeWholeFile(path, ns)) LOGF(L"  RustyFiles dock: CatPP pin removed");
                return;
            }
        }
        LOGF(L"  RustyFiles dock: pin entry not located, skipped");
    }
}

// ---------------------------------------------------------------------------
// install / uninstall sequences
// ---------------------------------------------------------------------------
static bool ensurePayload(int id, const std::wstring& dest, const wchar_t* label) {
    uint64_t want = resourceSize(id);
    int64_t have = fileSizeOf(dest);
    if (have >= 0 && (uint64_t)have == want) {
        LOGF(L"  %s: already installed, skipped", label);
        return true;
    }
    if (writeResourceToFile(id, dest)) {
        LOGF(L"  %s: installed", label);
        return true;
    }
    LOGF(L"  %s: FAILED to write (is CatPP running?)", label);
    return false;
}

static bool doInstall() {
    bool hardFail = false;
    std::wstring dir = installDir();
    std::wstring exe = appExeDest();
    LOGF(L"Installing CatPP %s to %s", APP_VERSION, dir.c_str());
    std::wstring prevVer;
    if (regReadString(HKEY_CURRENT_USER, L"Software\\CatPP", L"Version", prevVer))
        LOGF(L"Existing install found (version %s) - unchanged parts are skipped.", prevVer.c_str());

    PROG(5);
    ensureDir(dir);
    ensureDir(dir + L"\\compiler");
    // self-copy as uninstall.exe (unless we already ARE it)
    {
        std::wstring self = modulePath();
        std::wstring dst = uninstallExeDest();
        if (lowerStr(self) != lowerStr(dst)) {
            if (CopyFileW(self.c_str(), dst.c_str(), FALSE))
                LOGF(L"  uninstaller copy: installed");
            else
                LOGF(L"  uninstaller copy: skipped/failed");
        }
    }
    PROG(15);
    if (!ensurePayload(IDR_APP, exe, L"CatPP.exe")) hardFail = true;
    PROG(35);
    if (!ensurePayload(IDR_ZIP, zipDest(), L"compiler package")) hardFail = true;
    PROG(50);
    // compiler pre-extract via bundled busybox (same as app bootstrap)
    if (fileExists(gppPath())) {
        LOGF(L"  compiler: already extracted, skipped");
    } else {
        std::wstring bb = mingwBaseDir() + L"\\busybox.exe";
        ensureDir(mingwBaseDir() + L"\\mingw64");
        bool bbOk = fileExists(bb) || writeResourceToFile(IDR_BUSYBOX, bb);
        bool exOk = false;
        if (bbOk) {
            LOGF(L"  compiler: extracting (this may take a moment)...");
            std::wstring cmd = quote(bb) + L" unzip -o -q " + quote(zipDest()) + L" -d " + quote(mingwDir());
            exOk = runAndWait(cmd, mingwBaseDir(), 10 * 60 * 1000) && fileExists(gppPath());
        }
        if (exOk) LOGF(L"  compiler: extracted and ready");
        else LOGF(L"  compiler: will unpack itself on first run");
    }
    PROG(62);
    // shortcuts
    ensureDir(startMenuDir());
    createShortcut(startMenuDir() + L"\\CatPP.lnk", exe.c_str(), L"", L"CatPP");
    createShortcut(startMenuDir() + L"\\Uninstall CatPP.lnk", uninstallExeDest().c_str(), L"/uninstall", L"Uninstall CatPP");
    LOGF(L"  Start Menu shortcuts: done");
    createShortcut(taskbarDir() + L"\\CatPP.lnk", exe.c_str(), L"", L"CatPP");
    LOGF(L"  Taskbar pin: done (also feeds the RustyFiles Dock mirror)");
    PROG(72);
    registerVerbs(exe);
    LOGF(L"  Explorer \"Open with CatPP\" menu: done");
    registerAppCapability(exe);
    for (auto& e : EXTS) registerProgId(e, exe);
    LOGF(L"  File types registered (.cpp .h .hpp .glsl .hlsl)");
    PROG(86);
    bool rotated = hashVersionIsRotated();
    for (auto& e : EXTS) setDefaultForExt(e);
    if (rotated)
        LOGF(L"  Note: this Windows version may ask once to confirm CatPP on first double-click of a source file.");
    PROG(94);
    rustyFilesPin(true);
    // uninstall registration + version record
    {
        std::wstring uk = L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\CatPP";
        regWriteString(HKEY_CURRENT_USER, uk.c_str(), L"DisplayName", L"CatPP");
        regWriteString(HKEY_CURRENT_USER, uk.c_str(), L"DisplayVersion", APP_VERSION);
        regWriteString(HKEY_CURRENT_USER, uk.c_str(), L"Publisher", L"CatPP");
        regWriteString(HKEY_CURRENT_USER, uk.c_str(), L"InstallLocation", dir.c_str());
        regWriteString(HKEY_CURRENT_USER, uk.c_str(), L"DisplayIcon", (exe + L",0").c_str());
        regWriteString(HKEY_CURRENT_USER, uk.c_str(), L"UninstallString", (quote(uninstallExeDest()) + L" /uninstall").c_str());
        regWriteString(HKEY_CURRENT_USER, uk.c_str(), L"QuietUninstallString", (quote(uninstallExeDest()) + L" /uninstall /silent").c_str());
        regWriteDword(HKEY_CURRENT_USER, uk.c_str(), L"NoModify", 1);
        regWriteDword(HKEY_CURRENT_USER, uk.c_str(), L"NoRepair", 1);
        uint64_t estKb = (resourceSize(IDR_APP) + resourceSize(IDR_ZIP)) / 1024 + 1024;
        regWriteDword(HKEY_CURRENT_USER, uk.c_str(), L"EstimatedSize", (uint32_t)estKb);
    }
    regWriteString(HKEY_CURRENT_USER, L"Software\\CatPP", L"Version", APP_VERSION);
    regWriteString(HKEY_CURRENT_USER, L"Software\\CatPP", L"InstallDir", dir.c_str());
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, NULL, NULL);
    LOGF(L"Done. CatPP is installed and set as the default opener for C/C++ and shader files.");
    PROG(100);
    return !hardFail;
}

static void deleteTreeFiles(const std::wstring& path) {
    // recursive delete via SHFileOperation (no undo, silent)
    if (path.empty() || !fileExists(path)) return;
    std::vector<wchar_t> from(path.begin(), path.end());
    from.push_back(0); from.push_back(0);
    SHFILEOPSTRUCTW fo{};
    fo.hwnd = NULL;
    fo.wFunc = FO_DELETE;
    fo.pFrom = from.data();
    fo.fFlags = FOF_SILENT | FOF_NOCONFIRMATION | FOF_NOERRORUI;
    SHFileOperationW(&fo);
}

static bool doUninstall() {
    std::wstring dir = installDir();
    LOGF(L"Uninstalling CatPP from %s", dir.c_str());
    PROG(10);
    for (auto& e : EXTS) removeDefaultForExt(e);
    LOGF(L"  default file associations restored");
    PROG(35);
    removeVerbs();
    for (auto& e : EXTS) {
        std::wstring base = std::wstring(L"Software\\Classes\\") + e.progId;
        RegDeleteTreeW(HKEY_CURRENT_USER, base.c_str());
    }
    RegDeleteTreeW(HKEY_CURRENT_USER, L"Software\\Classes\\Applications\\CatPP.exe");
    LOGF(L"  Explorer menus and file types removed");
    PROG(55);
    rustyFilesPin(false);
    // shortcuts
    DeleteFileW((startMenuDir() + L"\\CatPP.lnk").c_str());
    DeleteFileW((startMenuDir() + L"\\Uninstall CatPP.lnk").c_str());
    RemoveDirectoryW(startMenuDir().c_str());
    DeleteFileW((taskbarDir() + L"\\CatPP.lnk").c_str());
    LOGF(L"  shortcuts removed");
    PROG(70);
    // files: payloads + compiler extraction (settings.ini kept on purpose)
    DeleteFileW(appExeDest().c_str());
    DeleteFileW(zipDest().c_str());
    RemoveDirectoryW((dir + L"\\compiler").c_str());
    deleteTreeFiles(mingwDir());
    DeleteFileW((mingwBaseDir() + L"\\busybox.exe").c_str());
    LOGF(L"  program files and compiler removed (your settings are kept)");
    PROG(85);
    RegDeleteTreeW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\CatPP");
    RegDeleteTreeW(HKEY_CURRENT_USER, L"Software\\CatPP");
    LOGF(L"  registration removed");
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, NULL, NULL);
    PROG(100);
    // delayed self-delete of the install dir (uninstall.exe is us, or its copy)
    {
        std::wstring cmd = L"cmd.exe /c timeout /t 2 /nobreak >nul & rmdir /s /q " + quote(dir);
        std::vector<wchar_t> buf(cmd.begin(), cmd.end());
        buf.push_back(0);
        STARTUPINFOW si{}; si.cb = sizeof(si);
        PROCESS_INFORMATION pi{};
        if (CreateProcessW(NULL, buf.data(), NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) {
            CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
        }
    }
    LOGF(L"Done. CatPP has been uninstalled; previous default apps were restored.");
    return true;
}

// ---------------------------------------------------------------------------
// GUI
// ---------------------------------------------------------------------------
#ifndef HASH_TEST_MAIN
static HWND g_hWnd = NULL, g_hHeader = NULL, g_hSub = NULL, g_hLog = NULL, g_hBar = NULL;
static HWND g_hClose = NULL, g_hLaunch = NULL;
static const UINT WM_APPENDLOG = WM_USER + 1;
static const UINT WM_SETPROG = WM_USER + 2;
static const UINT WM_WORKDONE = WM_USER + 3;
static volatile LONG g_installedOk = 0;

static HINSTANCE g_hInst = NULL;

static void uiLogPost(const wchar_t* line) {
    if (!g_hWnd) return;
    std::wstring* s = new std::wstring(line);
    PostMessageW(g_hWnd, WM_APPENDLOG, 0, (LPARAM)s);
}
static void uiProgPost(int pct) {
    if (g_hWnd) PostMessageW(g_hWnd, WM_SETPROG, (WPARAM)pct, 0);
}
static DWORD WINAPI workerThread(LPVOID p) {
    bool uninstall = (bool)(INT_PTR)p;
    g_logFn = uiLogPost;
    g_progFn = uiProgPost;
    HRESULT hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    bool ok = uninstall ? doUninstall() : doInstall();
    if (SUCCEEDED(hr)) CoUninitialize();
    g_installedOk = ok ? 1 : 0;
    g_logFn = NULL; g_progFn = NULL;
    if (g_hWnd) PostMessageW(g_hWnd, WM_WORKDONE, 0, 0);
    return 0;
}
static void appendLogLine(const wchar_t* line) {
    int len = GetWindowTextLengthW(g_hLog);
    SendMessageW(g_hLog, EM_SETSEL, len, len);
    SendMessageW(g_hLog, EM_REPLACESEL, FALSE, (LPARAM)line);
    SendMessageW(g_hLog, EM_REPLACESEL, FALSE, (LPARAM)L"\r\n");
    SendMessageW(g_hLog, EM_SCROLLCARET, 0, 0);
}

static int g_dpi = 96;
static inline int dpx(int px) { return MulDiv(px, g_dpi, 96); }
static int g_progPct = 0;
static HBRUSH g_hBgBrush = NULL;
static HBRUSH g_hCardBrush = NULL;
static const COLORREF COL_BG     = RGB(10, 10, 12);
static const COLORREF COL_CARD   = RGB(18, 18, 22);
static const COLORREF COL_BORDER = RGB(42, 44, 52);
static const COLORREF COL_TEXT   = RGB(236, 238, 244);
static const COLORREF COL_MUTED  = RGB(130, 136, 150);
static const COLORREF COL_ACCENT = RGB(74, 222, 128);

static WNDPROC g_origLogProc = NULL;
static void invalidateLogSb() {
    if (!g_hWnd) return;
    RECT rc; GetClientRect(g_hWnd, &rc);
    RECT sr = { rc.right - dpx(36), dpx(95), rc.right - dpx(23), dpx(329) };
    InvalidateRect(g_hWnd, &sr, FALSE);
}
static LRESULT CALLBACK LogSubProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    LRESULT r = CallWindowProcW(g_origLogProc, h, m, w, l);
    if (m == WM_MOUSEWHEEL || m == WM_VSCROLL || m == WM_KEYDOWN || m == EM_SCROLLCARET)
        invalidateLogSb();
    return r;
}

static LRESULT CALLBACK WndProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_APPENDLOG: {
        std::wstring* s = (std::wstring*)l;
        appendLogLine(s->c_str());
        delete s;
        invalidateLogSb();
        return 0;
    }
    case WM_SETPROG:
        g_progPct = (int)w;
        { RECT rc; GetClientRect(h, &rc); RECT pr = { dpx(24), dpx(72), rc.right - dpx(24), dpx(80) }; InvalidateRect(h, &pr, FALSE); }
        return 0;
    case WM_WORKDONE: {
        bool uninstall = (bool)(INT_PTR)GetWindowLongPtrW(h, GWLP_USERDATA);
        g_progPct = 100;
        InvalidateRect(h, NULL, FALSE);
        SetWindowTextW(g_hHeader, uninstall ? L"CatPP uninstalled"
                                            : (g_installedOk ? L"CatPP installed" : L"Finished with errors"));
        SetWindowTextW(g_hSub, uninstall ? L"Previous default apps were restored."
                                         : L"Your C++ and shader files now open in CatPP.");
        EnableWindow(g_hClose, TRUE);
        if (!uninstall && g_installedOk) EnableWindow(g_hLaunch, TRUE);
        InvalidateRect(g_hClose, NULL, TRUE);
        InvalidateRect(g_hLaunch, NULL, TRUE);
        return 0;
    }
    case WM_CTLCOLORSTATIC: {
        HDC dc = (HDC)w;
        HWND ctrl = (HWND)l;
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, (ctrl == g_hHeader) ? COL_TEXT : COL_MUTED);
        return (LRESULT)g_hBgBrush;
    }
    case WM_CTLCOLOREDIT: {
        HDC dc = (HDC)w;
        SetBkColor(dc, COL_CARD);
        SetTextColor(dc, COL_TEXT);
        return (LRESULT)g_hCardBrush;
    }
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(h, &ps);
        RECT rc;
        GetClientRect(h, &rc);
        FillRect(dc, &rc, g_hBgBrush);
        // Smooth flat progress bar track & fill
        RECT tr = { dpx(24), dpx(72), rc.right - dpx(24), dpx(78) };
        HBRUSH trBr = CreateSolidBrush(RGB(32, 34, 42));
        FillRect(dc, &tr, trBr);
        DeleteObject(trBr);
        int pct = g_progPct < 0 ? 0 : (g_progPct > 100 ? 100 : g_progPct);
        if (pct > 0) {
            RECT fr = { tr.left, tr.top, tr.left + (tr.right - tr.left) * pct / 100, tr.bottom };
            HBRUSH frBr = CreateSolidBrush(COL_ACCENT);
            FillRect(dc, &fr, frBr);
            DeleteObject(frBr);
        }
        // Subtle 1px border around the log card
        RECT lr = { dpx(23), dpx(95), rc.right - dpx(23), dpx(329) };
        HPEN pen = CreatePen(PS_SOLID, std::max(1, dpx(1)), COL_BORDER);
        HGDIOBJ oldP = SelectObject(dc, pen);
        HGDIOBJ oldB = SelectObject(dc, GetStockObject(NULL_BRUSH));
        Rectangle(dc, lr.left, lr.top, lr.right, lr.bottom);
        SelectObject(dc, oldP);
        SelectObject(dc, oldB);
        DeleteObject(pen);
        // Custom slim scrollbar matching the theme
        if (g_hLog) {
            int total = (int)SendMessageW(g_hLog, EM_GETLINECOUNT, 0, 0);
            int first = (int)SendMessageW(g_hLog, EM_GETFIRSTVISIBLELINE, 0, 0);
            RECT lrc; GetClientRect(g_hLog, &lrc);
            int vis = std::max(1, (int)(lrc.bottom - lrc.top) / std::max(1, dpx(16)));
            if (total > vis) {
                int sbW = std::max(4, dpx(5));
                int sbX = rc.right - dpx(24) - sbW - dpx(4);
                int sbT = dpx(102), sbB = dpx(322);
                int trackH = sbB - sbT;
                HBRUSH tkBr = CreateSolidBrush(RGB(26, 28, 34));
                RECT trk = { sbX, sbT, sbX + sbW, sbB };
                FillRect(dc, &trk, tkBr);
                DeleteObject(tkBr);
                int thumbH = std::max(dpx(24), trackH * vis / total);
                int maxFirst = std::max(1, total - vis);
                int thumbY = sbT + (trackH - thumbH) * std::min(first, maxFirst) / maxFirst;
                HBRUSH thBr = CreateSolidBrush(RGB(68, 72, 86));
                RECT thm = { sbX, thumbY, sbX + sbW, thumbY + thumbH };
                FillRect(dc, &thm, thBr);
                DeleteObject(thBr);
            }
        }
        EndPaint(h, &ps);
        return 0;
    }
    case WM_DRAWITEM: {
        LPDRAWITEMSTRUCT di = (LPDRAWITEMSTRUCT)l;
        if (di->CtlType != ODT_BUTTON) break;
        bool disabled = (di->itemState & ODS_DISABLED) != 0;
        bool isLaunch = (di->CtlID == 3);
        bool pressed  = (di->itemState & ODS_SELECTED) != 0;
        COLORREF bg = isLaunch
            ? (disabled ? RGB(28, 30, 36) : (pressed ? RGB(52, 180, 100) : COL_ACCENT))
            : (disabled ? RGB(20, 21, 26) : (pressed ? RGB(44, 46, 54) : RGB(28, 30, 36)));
        COLORREF fg = isLaunch
            ? (disabled ? COL_MUTED : RGB(10, 12, 14))
            : (disabled ? COL_MUTED : COL_TEXT);
        HBRUSH br = CreateSolidBrush(bg);
        FillRect(di->hDC, &di->rcItem, br);
        DeleteObject(br);
        if (!isLaunch || disabled) {
            HPEN pen = CreatePen(PS_SOLID, 1, COL_BORDER);
            HGDIOBJ oldP = SelectObject(di->hDC, pen);
            HGDIOBJ oldB = SelectObject(di->hDC, GetStockObject(NULL_BRUSH));
            Rectangle(di->hDC, di->rcItem.left, di->rcItem.top, di->rcItem.right, di->rcItem.bottom);
            SelectObject(di->hDC, oldP);
            SelectObject(di->hDC, oldB);
            DeleteObject(pen);
        }
        wchar_t txt[64] = {};
        GetWindowTextW(di->hwndItem, txt, 63);
        SetBkMode(di->hDC, TRANSPARENT);
        SetTextColor(di->hDC, fg);
        DrawTextW(di->hDC, txt, -1, &di->rcItem, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        return TRUE;
    }
    case WM_COMMAND:
        if (LOWORD(w) == 2) { // Close
            DestroyWindow(h);
        } else if (LOWORD(w) == 3) { // Launch
            ShellExecuteW(h, L"open", appExeDest().c_str(), NULL, installDir().c_str(), SW_SHOWNORMAL);
            DestroyWindow(h);
        }
        return 0;
    case WM_DESTROY:
        if (g_hBgBrush) { DeleteObject(g_hBgBrush); g_hBgBrush = NULL; }
        if (g_hCardBrush) { DeleteObject(g_hCardBrush); g_hCardBrush = NULL; }
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

int WINAPI wWinMain(HINSTANCE hi, HINSTANCE, LPWSTR, int) {
    g_hInst = hi;
    std::wstring cmd = GetCommandLineW() ? GetCommandLineW() : L"";
    bool uninstall = containsCI(cmd, L"/uninstall");
    bool silent = containsCI(cmd, L"/silent") || containsCI(cmd, L"/quiet") || containsCI(cmd, L" /s ") ||
                  cmd.size() > 2 && lowerStr(cmd.substr(cmd.size() - 2)) == L"/s";
    if (silent) {
        wchar_t tmp[MAX_PATH] = {};
        GetTempPathW(MAX_PATH, tmp);
        std::wstring lp = std::wstring(tmp) + L"CatPP-Setup.log";
        g_logFile = CreateFileW(lp.c_str(), GENERIC_WRITE, FILE_SHARE_READ, NULL,
                                CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        g_logFn = fileLog;
        HRESULT hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
        bool ok = uninstall ? doUninstall() : doInstall();
        if (SUCCEEDED(hr)) CoUninitialize();
        g_logFn = NULL;
        if (g_logFile != INVALID_HANDLE_VALUE) { CloseHandle(g_logFile); g_logFile = INVALID_HANDLE_VALUE; }
        return ok ? 0 : 1;
    }
    INITCOMMONCONTROLSEX icc{ sizeof(icc), ICC_PROGRESS_CLASS };
    InitCommonControlsEx(&icc);
    // Per-monitor DPI awareness (Windows 10+) with system DPI fallback
    {
        typedef BOOL (WINAPI *SetDpiCtxFn)(DPI_AWARENESS_CONTEXT);
        HMODULE u32 = GetModuleHandleW(L"user32.dll");
        SetDpiCtxFn fn = u32 ? (SetDpiCtxFn)GetProcAddress(u32, "SetProcessDpiAwarenessContext") : NULL;
        if (fn) fn((DPI_AWARENESS_CONTEXT)-4 /* PER_MONITOR_AWARE_V2 */);
        else SetProcessDPIAware();
        HDC sdc = GetDC(NULL);
        if (sdc) { g_dpi = GetDeviceCaps(sdc, LOGPIXELSX); ReleaseDC(NULL, sdc); }
        if (g_dpi < 96) g_dpi = 96;
    }
    // Load bundled Google Sans Code font from resource
    {
        HRSRC rs = FindResourceW(hi, MAKEINTRESOURCEW(IDR_FONT), RT_RCDATA);
        if (rs) {
            HGLOBAL hg = LoadResource(hi, rs);
            DWORD sz = SizeofResource(hi, rs);
            void* ptr = hg ? LockResource(hg) : NULL;
            if (ptr && sz > 0) {
                DWORD nFonts = 0;
                AddFontMemResourceEx(ptr, sz, NULL, &nFonts);
            }
        }
    }
    g_hBgBrush = CreateSolidBrush(COL_BG);
    g_hCardBrush = CreateSolidBrush(COL_CARD);
    WNDCLASSW wc{};
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hi;
    wc.hIcon = LoadIconW(hi, MAKEINTRESOURCEW(1));
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.hbrBackground = g_hBgBrush;
    wc.lpszClassName = L"CatPPSetup";
    RegisterClassW(&wc);
    RECT wr = { 0, 0, dpx(560), dpx(394) };
    AdjustWindowRectEx(&wr, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, FALSE, 0);
    HWND h = CreateWindowExW(0, L"CatPPSetup", L"CatPP Setup",
                             WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
                             CW_USEDEFAULT, CW_USEDEFAULT, wr.right - wr.left, wr.bottom - wr.top,
                             NULL, NULL, hi, NULL);
    if (!h) return 1;
    // Dark titlebar / border on Windows 11 (ignored on older Windows)
    {
        typedef HRESULT (WINAPI *DwmSetAttrFn)(HWND, DWORD, LPCVOID, DWORD);
        HMODULE dwm = LoadLibraryW(L"dwmapi.dll");
        if (dwm) {
            DwmSetAttrFn fn = (DwmSetAttrFn)GetProcAddress(dwm, "DwmSetWindowAttribute");
            if (fn) {
                BOOL dark = TRUE;
                fn(h, 20 /* DWMWA_USE_IMMERSIVE_DARK_MODE */, &dark, sizeof(dark));
                COLORREF cap = COL_BG, brd = COL_BORDER;
                fn(h, 35 /* DWMWA_CAPTION_COLOR */, &cap, sizeof(cap));
                fn(h, 34 /* DWMWA_BORDER_COLOR */, &brd, sizeof(brd));
            }
            FreeLibrary(dwm);
        }
    }
    g_hWnd = h;
    SetWindowLongPtrW(h, GWLP_USERDATA, (LONG_PTR)(uninstall ? 1 : 0));
    HFONT hf = CreateFontW(-dpx(17), 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                           OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                           DEFAULT_PITCH, L"Google Sans Code");
    HFONT hfLog = CreateFontW(-dpx(12), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                              OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                              FIXED_PITCH, L"Google Sans Code");
    HFONT hfSmall = CreateFontW(-dpx(12), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                DEFAULT_PITCH, L"Google Sans Code");
    g_hHeader = CreateWindowExW(0, L"STATIC", uninstall ? L"Uninstalling CatPP..." : L"Installing CatPP...",
                                WS_CHILD | WS_VISIBLE, dpx(24), dpx(18), dpx(512), dpx(24), h, NULL, hi, NULL);
    g_hSub = CreateWindowExW(0, L"STATIC", L"CatPP v1.2 — lightweight C++ editor & runner",
                             WS_CHILD | WS_VISIBLE, dpx(24), dpx(45), dpx(512), dpx(18), h, NULL, hi, NULL);
    g_hBar = NULL;
    g_hLog = CreateWindowExW(0, L"EDIT", L"",
                             WS_CHILD | WS_VISIBLE | ES_MULTILINE | ES_AUTOVSCROLL | ES_READONLY,
                             dpx(24), dpx(96), dpx(500), dpx(232), h, NULL, hi, NULL);
    g_origLogProc = (WNDPROC)SetWindowLongPtrW(g_hLog, GWLP_WNDPROC, (LONG_PTR)LogSubProc);
    g_hLaunch = CreateWindowExW(0, L"BUTTON", L"Launch CatPP",
                                WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, dpx(316), dpx(344), dpx(120), dpx(30), h, (HMENU)(INT_PTR)3, hi, NULL);
    g_hClose = CreateWindowExW(0, L"BUTTON", L"Close",
                               WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, dpx(446), dpx(344), dpx(90), dpx(30), h, (HMENU)(INT_PTR)2, hi, NULL);
    EnableWindow(g_hClose, FALSE);
    EnableWindow(g_hLaunch, FALSE);
    SendMessageW(g_hHeader, WM_SETFONT, (WPARAM)hf, TRUE);
    SendMessageW(g_hSub, WM_SETFONT, (WPARAM)hfSmall, TRUE);
    SendMessageW(g_hLog, WM_SETFONT, (WPARAM)hfLog, TRUE);
    SendMessageW(g_hLaunch, WM_SETFONT, (WPARAM)hfSmall, TRUE);
    SendMessageW(g_hClose, WM_SETFONT, (WPARAM)hfSmall, TRUE);
    ShowWindow(h, SW_SHOWNORMAL);
    UpdateWindow(h);
    HANDLE th = CreateThread(NULL, 0, workerThread, (LPVOID)(INT_PTR)(uninstall ? 1 : 0), 0, NULL);
    if (th) CloseHandle(th);
    MSG msg{};
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return 0;
}
#else // HASH_TEST_MAIN
int main() {
    // fixed vector shared with the Python reference port
    const wchar_t* sid = L"s-1-5-21-1111111111-2222222222-3333333333-1001";
    const wchar_t* exp = L"User Choice set via Windows User Experience {D18B6DD5-6124-4341-9318-804003BAFA0B}";
    const wchar_t* ht = L"01dc5a6bc0d34c80";
    struct V { const wchar_t* ext; const wchar_t* pid; };
    V vs[] = { { L".cpp", L"CatPP.cpp" }, { L".h", L"CatPP.h" }, { L".glsl", L"CatPP.glsl" } };
    FILE* f = fopen("hashout.txt", "w");
    for (auto& v : vs) {
        std::wstring base = std::wstring(v.ext) + sid + v.pid + ht + exp;
        std::wstring h = legacyHashFromBaseInfo(base);
        char buf[64];
        WideCharToMultiByte(CP_UTF8, 0, h.data(), -1, buf, sizeof(buf), NULL, NULL);
        printf("%s %s -> %s\n", v.ext, narrow(v.pid).c_str(), buf);
        if (f) { fprintf(f, "%s -> %s\n", narrow(v.ext).c_str(), buf); }
    }
    // also exercise the live components (smoke only; values depend on machine/time)
    std::wstring live = computeUserChoiceHash(L".cpp", L"CatPP.cpp");
    char buf[64];
    WideCharToMultiByte(CP_UTF8, 0, live.data(), -1, buf, sizeof(buf), NULL, NULL);
    printf("live .cpp -> %s\n", buf);
    if (f) { fprintf(f, "live .cpp -> %s\n", buf); fclose(f); }
    return 0;
}
#endif
