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
    bool doHalo = ((synth || (gSet.haloMode && !isLightEditor())) && gSet.haloCodePct > 0 && gw > 2 && gh > 2);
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
            float codeScale = (synth ? 0.65f : 0.50f) * (gSet.haloCodePct / 100.0f);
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

static void drawChevron(HDC dc, float cx, float cy, float r, bool down, COLORREF col, Graphics *pg = NULL)
{
    Graphics *gPtr = pg;
    Graphics *owned = NULL;
    if (!gPtr) { owned = new Graphics(dc); owned->SetSmoothingMode(SmoothingModeAntiAlias); gPtr = owned; }
    Pen pen(Color(255, GetRValue(col), GetGValue(col), GetBValue(col)), std::max(1.2f, (gDpi / 96.0f) * 1.2f));
    pen.SetStartCap(LineCapRound);
    pen.SetEndCap(LineCapRound);
    pen.SetLineJoin(LineJoinRound);
    PointF pts[3];
    if (down)
    {
        pts[0] = PointF(cx - r, cy - r * 0.55f);
        pts[1] = PointF(cx, cy + r * 0.55f);
        pts[2] = PointF(cx + r, cy - r * 0.55f);
    }
    else
    {
        pts[0] = PointF(cx - r * 0.55f, cy - r);
        pts[1] = PointF(cx + r * 0.55f, cy);
        pts[2] = PointF(cx - r * 0.55f, cy + r);
    }
    gPtr->DrawLines(&pen, pts, 3);
    delete owned;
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
        gInCaret.owner != 0 && inputCaretVisible() && !gSettingsOpen && !gShortcutsOpen && !gStartOpen && !gInst.open &&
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
        ed.fileSizeBytes, gEdVer, gFoldVer, gSet.wordWrap, gSet.lineHl, gSet.indentGuides, gSet.bracketMatch,
        gSet.haloMode, gSet.haloNoise, ed.isBinary, ed.isImage, gFlcSource, docPreviewMode, gFindOpen,
        (void *)gPreviewImg.get(),
        isSvgDoc() ? (int)lroundf(gSvgPanX) : (int)lroundf(gFlcPanX),
        isSvgDoc() ? (int)lroundf(gSvgPanY) : (int)lroundf(gFlcPanY),
        isSvgDoc() ? (int)lroundf(gSvgZoom * 1000.0f) : (int)lroundf(gFlcZoom * 1000.0f),
        (int)lround(gMdScrollAnim), gSet.haloCodePct,
        ed.path, gFindOpen ? gFindQuery : std::wstring()
    };
    bool edCacheHit = (ecW > 0 && ecH > 0 && gEdCacheValid && gEdCacheW == ecW && gEdCacheH == ecH && gEdCacheKey == ck);

    // Caret-only dirty-rect fast path (~1.5 KB BitBlt instead of 4-8 MB full-window redraw when idle!)
    // IMPORTANT: returns BEFORE resetting gEdSbTrack/gEdSbThumb/gFlcToggleRc so scrollbar stays grabbable!
    if (dirtyRc && edCacheHit && !ed.isBinary && !flcCanvasMode && !docPreviewMode && gSecFocus == 0 &&
        !gPickOpen && !gSettingsOpen && !gShortcutsOpen && !gProjSetOpen && !gStartOpen && !gInst.open && !gModal.active && gMenuOpen < 0 && gCtxOpen == 0 &&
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
                         !ed.isBinary && !flcCanvasMode && !docPreviewMode && !gSet.haloMode && !isSynthwaveTheme() &&
                         gEdCacheKey.sameExceptScrollY(ck) && scrollDy != 0 && abs(scrollDy) < ecH - dpx(32));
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
            if (usesCBlockComments(ed.lang) || ed.lang == LANG_JSON) ensureLexCache();

            Pos selA, selB;
            bool sel = hasSel();
            if (sel) selRange(selA, selB);
            Pos bmA{-1, -1}, bmB{-1, -1};
            bool hasBM = (usesCBlockComments(ed.lang) || ed.lang == LANG_JSON) && gSet.bracketMatch && findMatchingBracket(ed.cur, bmA, bmB);
            if (!gRowClipRgn) gRowClipRgn = CreateRectRgn(0, 0, 1, 1);
            COLORREF guideCol = blendRgb(edT.bgEditor, edT.muted, isLightEditor() ? 0.24f : 0.30f);
            COLORREF activeGuideRgb = blendRgb(edT.bgEditor, edT.text, isLightEditor() ? 0.62f : 0.70f);
            HGDIOBJ guideOld = SelectObject(dc, GetStockObject(DC_PEN));
            int prevIndent = -1;
            int lastGuideLine = -1, lastLeadCols = 0;
            // Find the innermost enclosing {...} block for the cursor (cached by version/cursor/tabSize)
            int activeOpenRow = -1, activeCloseRow = -1, activeGuideCol = -1;
            if (gSet.indentGuides && foldSupportedLang() && !ed.lines.empty())
            {
                static uint64_t sAgVer = 0;
                static int sAgRow = -1, sAgCol = -1, sAgTs = -1, sAgLang = -1;
                static bool sAgBM = false;
                static std::wstring sAgPath;
                static int sAgOpen = -1, sAgClose = -1, sAgGuide = -1;
                int tsAg = std::max(1, gSet.tabSize);
                if (sAgVer != gEdVer || sAgRow != ed.cur.row || sAgCol != ed.cur.col || sAgTs != tsAg ||
                    sAgBM != gSet.bracketMatch || sAgLang != (int)ed.lang || sAgPath != ed.path)
                {
                    sAgVer = gEdVer; sAgRow = ed.cur.row; sAgCol = ed.cur.col; sAgTs = tsAg;
                    sAgBM = gSet.bracketMatch; sAgLang = (int)ed.lang; sAgPath = ed.path;
                    sAgOpen = sAgClose = sAgGuide = -1;
                    int loLim = std::max(0, ed.cur.row - 600);
                    auto lineIndentCols = [&](int rowIdx) {
                        int ic = 0;
                        for (wchar_t ch : ed.lines[rowIdx])
                        {
                            if (ch == L' ') ic++;
                            else if (ch == L'\t') ic = (ic / tsAg + 1) * tsAg;
                            else break;
                        }
                        return (ic / tsAg) * tsAg;
                    };
                    // If cursor sits on a matching multiline (), [], or {} bracket, highlight that block itself
                    if (hasBM && bmA.row != bmB.row)
                    {
                        int loR = std::min(bmA.row, bmB.row), hiR = std::max(bmA.row, bmB.row);
                        sAgOpen = loR; sAgClose = hiR; sAgGuide = lineIndentCols(loR);
                    }
                    else
                    {
                        // Start at ed.cur.row so cursor on opening `{` or closing `}` highlights itself, not parent
                        for (int rr = ed.cur.row; rr >= loLim; rr--)
                        {
                            if (ed.lines[rr].find(L'{') == std::wstring::npos) continue;
                            int fe = foldEndLine(rr);
                            if (fe >= ed.cur.row)
                            {
                                sAgOpen = rr; sAgClose = fe; sAgGuide = lineIndentCols(rr);
                                break;
                            }
                        }
                    }
                }
                activeOpenRow = sAgOpen; activeCloseRow = sAgClose; activeGuideCol = sAgGuide;
            }
            std::unique_ptr<Graphics> foldG;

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

                if (gSet.indentGuides)
                {
                    int ts = std::max(1, gSet.tabSize);
                    auto indentCols = [&](const std::wstring &s) {
                        int c = 0;
                        for (wchar_t ch : s)
                        {
                            if (ch == L' ') c++;
                            else if (ch == L'\t') c = (c / ts + 1) * ts;
                            else break;
                        }
                        return c;
                    };
                    if (r != lastGuideLine)
                    {
                        lastGuideLine = r;
                        int leadCols = indentCols(ln);
                        size_t nonWs = ln.find_first_not_of(L" \t");
                        if (nonWs == std::wstring::npos)
                        {
                            if (prevIndent < 0)
                            {
                                for (int rr = r - 1; rr >= 0 && rr >= r - 200; rr--)
                                {
                                    if (ed.lines[rr].find_first_not_of(L" \t") == std::wstring::npos) continue;
                                    prevIndent = indentCols(ed.lines[rr]);
                                    break;
                                }
                            }
                            int nextIndent = -1;
                            for (size_t rr = (size_t)r + 1; rr < ed.lines.size() && rr <= (size_t)r + 200; rr++)
                            {
                                if (ed.lines[rr].find_first_not_of(L" \t") == std::wstring::npos) continue;
                                nextIndent = indentCols(ed.lines[rr]);
                                break;
                            }
                            leadCols = (prevIndent >= 0 && nextIndent >= 0) ? std::min(prevIndent, nextIndent) : 0;
                        }
                        else prevIndent = leadCols;
                        lastLeadCols = leadCols;
                    }
                    SelectObject(dc, GetStockObject(DC_PEN));
                    bool inActiveBlock = (activeOpenRow >= 0 && r > activeOpenRow && r < activeCloseRow);
                    for (int col = 0; col + ts <= lastLeadCols; col += ts)
                    {
                        int gx = codeX + col * gCharW - ck.scrollX;
                        if (gx < codeX) continue;
                        SetDCPenColor(dc, (inActiveBlock && col == activeGuideCol) ? activeGuideRgb : guideCol);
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

                RECT rowSelRc{};
                bool hasRowSel = false;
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
                        rowSelRc = {std::max(codeX, sx0), rowTop + 1, std::min((int)er.right, sx1), rowTop + gLineH - 1};
                        if (rowSelRc.right > rowSelRc.left) { hasRowSel = true; roundFill(dc, rowSelRc, dpx(3), edT.selBg); }
                    }
                }

                bool isFoldedRow = false;
                if (vr.col0 == 0)
                {
                    wchar_t nb[32];
                    wsprintfW(nb, L"%d.", r + 1);
                    SelectObject(dc, active ? gFontBold : gFontCode);
                    SetTextColor(dc, active ? edT.text : edT.muted);
                    SetTextAlign(dc, TA_RIGHT | TA_TOP);
                    TextOutW(dc, codeX - dpx(24), textY, nb, (int)wcslen(nb));
                    int fe = foldEndLine(r);
                    if (fe > r)
                    {
                        isFoldedRow = (gFoldedLines.count(r) > 0);
                        if (!foldG)
                        {
                            foldG.reset(new Graphics(dc));
                            foldG->SetSmoothingMode(SmoothingModeAntiAlias);
                            foldG->SetClip(Rect(er.left, er.top, std::max(0, gutW), std::max(0, (int)(er.bottom - er.top))));
                        }
                        drawChevron(dc, (float)(codeX - dpx(13)), (float)(rowTop + gLineH / 2), (float)dpx(3) + 0.5f,
                                    !isFoldedRow, isFoldedRow ? edT.accent : edT.muted, foldG.get());
                    }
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
                    drawHighlightedLine(dc, ln, drawX0, textY, edT, inBlock, codeX, rowRight, ed.lang, &rst, r, rowTop, hasRowSel ? &rowSelRc : NULL);
                }
                else
                {
                    int bd = (ed.lang == LANG_JSON && r < (int)ed.lexAt.size()) ? (int)ed.lexAt[r].braceDepth : -1;
                    drawScriptLine(dc, ln, drawX0, textY, edT, codeX, rowRight, ed.lang, bd);
                }
                if (isFoldedRow)
                {
                    int bx = drawX0 + (int)ln.size() * gCharW + dpx(6);
                    int bw = dpx(30);
                    if (bx + bw < er.right - dpx(8))
                    {
                        SetRectRgn(gRowClipRgn, codeX, clipT, er.right - dpx(8), clipB);
                        SelectClipRgn(dc, gRowClipRgn);
                        RECT pill{bx, rowTop + dpx(2), bx + bw, rowTop + gLineH - dpx(2)};
                        roundFill(dc, pill, dpx(4), edT.lineHl, edT.border);
                        SelectObject(dc, gFontTiny); SetTextColor(dc, edT.muted);
                        SetTextAlign(dc, TA_LEFT | TA_TOP);
                        DrawTextW(dc, L"...", -1, &pill, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                    }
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
            if (gEdSbAlpha > 0.01f)
            {
                Graphics sbg(dc); sbg.SetSmoothingMode(SmoothingModeAntiAlias);
                GraphicsPath gp; addRoundRectPath(gp, (float)sbX, (float)thY, (float)sbW, (float)thH, (float)(sbW / 2.0f));
                SolidBrush sb(sbThumbColor(gSbHover == 1 || gEdSbDrag, isLightEditor(), gEdSbAlpha));
                sbg.FillPath(&sb, &gp);
            }
        }
    }

    // Built-in Hyprland / Neovide elastic smear caret (drawn in the EXACT same canvas pass!)
    if (!ed.isBinary && !flcCanvasMode && !docPreviewMode && gSecFocus == 0 && GetFocus() == hMain && !anyTextInputActive() && !gInst.open)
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
    if (dirtyRc && !gPickOpen && !gSettingsOpen && !gShortcutsOpen && !gQuickOpen && !gStartOpen && !gInst.open && !gModal.active &&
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

    // Minimal file tab bar above editor
    gFileTabHits.clear(); gFileTabCloseHits.clear();
    if (gTabBarRc.right > gTabBarRc.left && gTabBarRc.bottom > gTabBarRc.top)
    {
        fillRectFast(dc, gTabBarRc, t.bgWindow);
        auto tabs = collectFileTabs();
        int tx = gTabBarRc.left - gFileTabScrollX;
        int tbW = gTabBarRc.right - gTabBarRc.left;
        int totalW = 0;
        std::vector<int> tabW(tabs.size());
        SelectObject(dc, gFontUI);
        for (size_t i = 0; i < tabs.size(); i++)
        {
            SIZE sz{}; GetTextExtentPoint32W(dc, tabs[i].label.c_str(), (int)tabs[i].label.size(), &sz);
            tabW[i] = std::clamp((int)sz.cx + dpx(54), dpx(90), dpx(210));
            totalW += tabW[i];
        }
        gFileTabScrollX = std::clamp(gFileTabScrollX, 0, std::max(0, totalW - tbW));
        tx = gTabBarRc.left - gFileTabScrollX;
        if (!gRowClipRgn) gRowClipRgn = CreateRectRgn(0, 0, 1, 1);
        SetRectRgn(gRowClipRgn, gTabBarRc.left, gTabBarRc.top, gTabBarRc.right, gTabBarRc.bottom);
        SelectClipRgn(dc, gRowClipRgn);
        Graphics tbg(dc); tbg.SetSmoothingMode(SmoothingModeAntiAlias);
        HGDIOBJ opT = SelectObject(dc, GetStockObject(DC_PEN));
        HGDIOBJ obT = SelectObject(dc, GetStockObject(DC_BRUSH));
        for (size_t i = 0; i < tabs.size(); i++)
        {
            RECT tr{tx, gTabBarRc.top, tx + tabW[i], gTabBarRc.bottom};
            tx += tabW[i];
            if (tr.right < gTabBarRc.left || tr.left > gTabBarRc.right) continue;
            bool act = tabs[i].active, hov = ((int)i == gFileTabHover);
            fillRectFast(dc, tr, act ? edT.bgEditor : (hov ? t.lineHl : t.bgWindow));
            if (act)
            {
                RECT topAcc{tr.left, tr.top, tr.right, tr.top + dpx(2)};
                fillRectFast(dc, topAcc, t.accent);
            }
            SetDCPenColor(dc, t.border);
            MoveToEx(dc, tr.right - 1, tr.top, NULL); LineTo(dc, tr.right - 1, tr.bottom);
            int isz = dpx(14);
            drawFileIcon(dc, tabs[i].path.empty() ? L"main.cpp" : tabs[i].label, false, false,
                         tr.left + dpx(9), tr.top + (tabBarH() - isz) / 2, isz, t, false, &tbg);
            RECT closeRc{tr.right - dpx(22), tr.top + (tabBarH() - dpx(16)) / 2, tr.right - dpx(6), tr.top + (tabBarH() + dpx(16)) / 2};
            SelectObject(dc, gFontUI);
            SetTextColor(dc, act ? edT.text : (hov ? t.text : t.muted));
            RECT lr{tr.left + dpx(28), tr.top, closeRc.left - dpx(2), tr.bottom};
            DrawTextW(dc, tabs[i].label.c_str(), -1, &lr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
            bool showX = (act || hov || !tabs[i].dirty);
            if (tabs[i].dirty && (int)i != gFileTabCloseHover && !(hov && (int)i == gFileTabHover))
            {
                int cx = (closeRc.left + closeRc.right) / 2, cy = (closeRc.top + closeRc.bottom) / 2, r = dpx(3);
                SetDCBrushColor(dc, t.accent); SetDCPenColor(dc, t.accent);
                Ellipse(dc, cx - r, cy - r, cx + r, cy + r);
            }
            else if (showX && (act || hov))
            {
                if ((int)i == gFileTabCloseHover) roundFill(dc, closeRc, dpx(4), t.border);
                int cx = (closeRc.left + closeRc.right) / 2, cy = (closeRc.top + closeRc.bottom) / 2, r = dpx(3);
                SetDCPenColor(dc, ((int)i == gFileTabCloseHover) ? t.text : t.muted);
                MoveToEx(dc, cx - r, cy - r, NULL); LineTo(dc, cx + r + 1, cy + r + 1);
                MoveToEx(dc, cx + r, cy - r, NULL); LineTo(dc, cx - r - 1, cy + r + 1);
            }
            RECT hit{}, cHit{};
            if (IntersectRect(&hit, &tr, &gTabBarRc)) gFileTabHits.push_back({hit, tabs[i].path});
            if (IntersectRect(&cHit, &closeRc, &gTabBarRc)) gFileTabCloseHits.push_back({cHit, tabs[i].path});
        }
        SetDCPenColor(dc, t.border);
        MoveToEx(dc, gTabBarRc.left, gTabBarRc.bottom - 1, NULL); LineTo(dc, gTabBarRc.right, gTabBarRc.bottom - 1);
        SelectObject(dc, obT); SelectObject(dc, opT);
        SelectClipRgn(dc, NULL);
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
                    drawChevron(dc, (float)ix, (float)cy, (float)dpx(3) + 0.5f, en.open, t.muted, &expG);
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
            if (gExpSbAlpha > 0.01f)
            {
                Graphics sbg(dc); sbg.SetSmoothingMode(SmoothingModeAntiAlias);
                GraphicsPath gp; addRoundRectPath(gp, (float)sbX, (float)thY, (float)sbW, (float)thH, (float)(sbW / 2.0f));
                SolidBrush sb(sbThumbColor(gSbHover == 2 || gExpSbDrag, isLightTheme(), gExpSbAlpha));
                sbg.FillPath(&sb, &gp);
            }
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
        SelectObject(dc, gFontTerm ? gFontTerm : gFontCode);
        static int sAdvFontPt = -1, sAdvDpi = -1;
        static std::wstring sAdvTermFont;
        static double sAdvVal = 8.0;
        if (sAdvFontPt != gFontPt || sAdvDpi != gDpi || sAdvTermFont != gSet.termFont)
        {
            SIZE sw{};
            GetTextExtentPoint32W(dc, L"MMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMM", 64, &sw);
            sAdvVal = (sw.cx > 8) ? (sw.cx / 64.0) : (double)std::max(1, gCharW);
            sAdvFontPt = gFontPt; sAdvDpi = gDpi; sAdvTermFont = gSet.termFont;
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
        int topLim = topBarH() + dpx(8), botLim = std::max(topLim + dpx(120), h - dpx(8));
        int pw = std::min(dpx(660), w - dpx(40)), ph = std::min(dpx(430), botLim - topLim);
        int px = (w - pw) / 2, py = std::clamp((h - ph) / 2, topLim, std::max(topLim, botLim - ph));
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

    // Built-in Project Settings modal (project-specific mode & C++ standard)
    gProjSetHits.clear();
    if (gProjSetOpen)
    {
        int topLim = topBarH() + dpx(8), botLim = std::max(topLim + dpx(180), h - dpx(8));
        int pw = std::min(dpx(580), w - dpx(32)), ph = std::min(dpx(286), botLim - topLim);
        int px = (w - pw) / 2, py = std::clamp((h - ph) / 2, topLim, std::max(topLim, botLim - ph));
        gProjSetRc = {px, py, px + pw, py + ph};
        drawShadow(dc, gProjSetRc, dpx(12));
        roundFill(dc, gProjSetRc, dpx(12), t.bgPanel, t.border);
        int pad = dpx(22), innerW = pw - pad * 2, gap = dpx(8);
        COLORREF surf = t.bgEditor, onAcc = isLightTheme() ? RGB(255, 255, 255) : t.bgEditor;

        SelectObject(dc, gFontBold); SetTextColor(dc, t.text);
        RECT hr{px + pad, py + dpx(14), px + pw - pad, py + dpx(38)};
        DrawTextW(dc, L"Project Settings", -1, &hr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

        SelectObject(dc, gFontUI); SetTextColor(dc, t.muted);
        RECT sub{px + pad, py + dpx(38), px + pw - pad, py + dpx(56)};
        DrawTextW(dc, gExpRoot.c_str(), -1, &sub, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_PATH_ELLIPSIS | DT_NOPREFIX);

        int yy = py + dpx(66);
        SetTextColor(dc, t.muted);
        RECT lbM{px + pad, yy, px + pw - pad, yy + dpx(18)};
        DrawTextW(dc, L"Project Mode", -1, &lbM, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        yy += dpx(22);
        static const wchar_t *mNames[6] = {L"C++ (Normal)", L"C++ (CMake)", L"OpenGL (Manual)", L"OpenGL (CMake)", L"OpenGL (VS Light)", L"OpenGL (MS VS)"};
        int cw = (innerW - gap * 2) / 3;
        for (int i = 0; i < 6; i++)
        {
            int col = i % 3, row = i / 3;
            RECT br{px + pad + col * (cw + gap), yy + row * dpx(38), px + pad + col * (cw + gap) + cw, yy + row * dpx(38) + dpx(32)};
            bool sel = (gProjSetMode == i), hov = (gProjSetHover == 10 + i);
            roundFill(dc, br, dpx(6), sel ? t.accent : (hov ? t.lineHl : surf), sel ? t.accent : t.border);
            SetTextColor(dc, sel ? onAcc : t.text);
            DrawTextW(dc, mNames[i], -1, &br, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            gProjSetHits.push_back({br, 10 + i});
        }
        yy += dpx(84);
        SetTextColor(dc, t.muted);
        RECT lbS{px + pad, yy, px + pw - pad, yy + dpx(18)};
        DrawTextW(dc, L"C++ Standard", -1, &lbS, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        yy += dpx(22);
        static const int stds[3] = {17, 20, 23};
        static const wchar_t *sNames[3] = {L"C++17", L"C++20", L"C++23"};
        for (int i = 0; i < 3; i++)
        {
            RECT br{px + pad + i * (cw + gap), yy, px + pad + i * (cw + gap) + cw, yy + dpx(32)};
            bool sel = (gProjSetStd == stds[i]), hov = (gProjSetHover == 20 + i);
            roundFill(dc, br, dpx(6), sel ? t.accent : (hov ? t.lineHl : surf), sel ? t.accent : t.border);
            SetTextColor(dc, sel ? onAcc : t.text);
            DrawTextW(dc, sNames[i], -1, &br, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            gProjSetHits.push_back({br, 20 + i});
        }
        int btnY = py + ph - dpx(46), btnH = dpx(32);
        RECT applyRc{px + pw - pad - dpx(126), btnY, px + pw - pad, btnY + btnH};
        RECT cancelRc{applyRc.left - dpx(88), btnY, applyRc.left - dpx(8), btnY + btnH};
        roundFill(dc, cancelRc, dpx(6), gProjSetHover == 2 ? t.lineHl : surf, t.border);
        SetTextColor(dc, t.text);
        DrawTextW(dc, L"Cancel", -1, &cancelRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        roundFill(dc, applyRc, dpx(6), gProjSetHover == 1 ? accentHoverCol() : t.accent, t.accent);
        SetTextColor(dc, onAcc);
        DrawTextW(dc, L"Apply & Sync", -1, &applyRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        gProjSetHits.push_back({applyRc, 1});
        gProjSetHits.push_back({cancelRc, 2});
        applyNoiseRect(gProjSetRc, dpx(12));
    }

    // Built-in rounded Settings panel (Ctrl+,)
    gSetHits.clear(); gSetDropHits.clear(); gThemeSubHits.clear();
    for (int i = 0; i < 5; i++) gSetDropBtnRc[i] = {};
    gSetDropRc = gThemeSubRc = {};
    if (gSettingsOpen)
    {
        int topLim = topBarH() + dpx(8), botLim = std::max(topLim + dpx(160), h - dpx(8));
        int availH = botLim - topLim;
        int pw = std::min(dpx(640), w - dpx(40));
        int ph = std::min(dpx(724), availH);
        int px = (w - pw) / 2, py = std::clamp((h - ph) / 2, topLim, std::max(topLim, botLim - ph));
        gSetPanelRc = {px, py, px + pw, py + ph};
        drawShadow(dc, gSetPanelRc, dpx(10));
        roundFill(dc, gSetPanelRc, dpx(10), t.bgPanel, t.border);

        int hdrH = std::clamp(ph / 16, dpx(28), dpx(38));
        SelectObject(dc, gFontBold);
        SetTextColor(dc, t.text);
        RECT hr{px + dpx(20), py + dpx(8), px + pw - dpx(20), py + hdrH};
        DrawTextW(dc, L"Settings  (Ctrl+,)", -1, &hr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

        SelectObject(dc, gFontUI);
        int rh = std::clamp((ph - hdrH - dpx(108)) / 19, dpx(20), dpx(30));
        int ry = py + hdrH + dpx(4);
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
            drawChevron(dc, (float)(br.right - dpx(13)), (float)((br.top + br.bottom) / 2), (float)dpx(3) + 0.5f, true, open ? t.text : t.muted);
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
        drawRow(L"Theme Layout", gSet.themeLayout ? L"On" : L"Off", 16, gSet.themeLayout);
        drawDropBtn(L"Keymap", KM().name, 41, 1);
        drawDropBtn(L"UI Font", gSet.uiFont, 42, 2);
        drawDropBtn(L"Code Font", gSet.codeFont, 43, 3);
        drawDropBtn(L"Terminal Font", gSet.termFont, 44, 4);
        drawStepper(L"Font Size", std::to_wstring(gFontPt) + L" pt", 2, 3);
        drawRow(L"Tab Size", gSet.tabSize == 2 ? L"2 spaces" : L"4 spaces", 4, false);
        drawStepper(L"Line Height", std::to_wstring(gSet.lineHeightPct) + L"%", 9, 11);
        static const wchar_t *cNames[3] = {L"Smooth", L"Classic", L"Solid"};
        drawRow(L"Caret Style", cNames[gSet.caretStyle], 10, true);
        drawRow(L"Word Wrap", gSet.wordWrap ? L"On" : L"Off", 13, gSet.wordWrap);
        drawRow(L"Halo Glow", isSynthwaveTheme() ? L"Built-in" : (gSet.haloMode ? L"On" : L"Off"), 14, gSet.haloMode && !isSynthwaveTheme(), isSynthwaveTheme());
        drawSlider(L"UI Glow", gSet.haloUiPct, 0, 200, L"%", 31, 0);
        drawSlider(L"Code Glow", gSet.haloCodePct, 0, 200, L"%", 33, 1);
        drawRow(L"Film Noise", gSet.haloNoise ? L"On" : L"Off", 15, gSet.haloNoise);
        drawRow(L"Auto-Close Pairs", gSet.autoClose ? L"On" : L"Off", 5, gSet.autoClose);
        drawRow(L"Line Highlight", gSet.lineHl ? L"On" : L"Off", 6, gSet.lineHl);
        drawRow(L"Indent Guides", gSet.indentGuides ? L"On" : L"Off", 7, gSet.indentGuides);
        drawRow(L"Bracket Match", gSet.bracketMatch ? L"On" : L"Off", 8, gSet.bracketMatch);

        // Editable Compiler path & flags rows with notched floating labels (fit dynamically in ph)
        int inH = std::clamp((ph - (ry - py) - dpx(24)) / 2, dpx(26), dpx(34));
        int inGap = std::clamp((ph - (ry - py) - 2 * inH - dpx(8)) / 2, dpx(8), dpx(14));
        ry += std::max(dpx(6), inGap - dpx(2));
        RECT cb{px + dpx(20), ry, px + pw - dpx(20), ry + inH};
        std::wstring showC = gCompEditing ? gCompEditBuf : (gSet.compiler.empty() ? gCompilerPath : gSet.compiler);
        drawNotchedInput(dc, cb, L"Compiler (auto / g++.exe)", showC, gCompEditing, t.bgPanel, t, 4);
        gSetHits.push_back({cb, 12});
        ry += inH + inGap;
        RECT fb{px + dpx(20), ry, px + pw - dpx(20), ry + inH};
        std::wstring showF = gFlagsEditing ? gFlagsEditBuf : (gSet.compFlags.empty() ? L"-O2" : gSet.compFlags);
        drawNotchedInput(dc, fb, L"Compiler flags (default: -O2)", showF, gFlagsEditing, t.bgPanel, t, 9);
        gSetHits.push_back({fb, 32});
        applyNoiseRect(gSetPanelRc, dpx(10));

        // Theme / Keymap / Font floating dropdowns (+ side variant submenu for theme groups)
        if (gSetDrop >= 1 && gSetDrop <= 5)
        {
            bool isTheme = (gSetDrop == 1);
            bool isKeymap = (gSetDrop == 2);
            const auto &fontList = (gSetDrop == 3) ? gUiFonts : gCodeFonts;
            const RECT &anchor = gSetDropBtnRc[gSetDrop - 1];
            int cnt = isTheme ? kNumThemeGroups : (isKeymap ? kNumKeymaps : (int)fontList.size());
            int drh = dpx(24), dw = anchor.right - anchor.left, maxDh = std::max(dpx(60), h - topBarH() - dpx(16));
            int dh = std::min(maxDh, cnt * drh + dpx(8));
            int dx = anchor.left, dy = anchor.bottom + dpx(4);
            if (dy + dh > h - dpx(8)) dy = std::max(topBarH() + dpx(4), (int)anchor.top - dh - dpx(4));
            gSetDropRc = {dx, dy, dx + dw, dy + dh};
            drawShadow(dc, gSetDropRc, dpx(7));
            roundFill(dc, gSetDropRc, dpx(7), t.bgPanel, t.border);
            if (!gRowClipRgn) gRowClipRgn = CreateRectRgn(0, 0, 1, 1);
            SetRectRgn(gRowClipRgn, dx + 1, dy + 1, dx + dw - 1, dy + dh - 1);
            SelectClipRgn(dc, gRowClipRgn);
            SelectObject(dc, gFontUI);
            int curGrp = themeGroupOf(gThemeIdx);
            int subAnchorY = dy;
            const std::wstring &curFont = (gSetDrop == 3) ? gSet.uiFont : ((gSetDrop == 4) ? gSet.codeFont : gSet.termFont);
            for (int i = 0; i < cnt; i++)
            {
                RECT ir{dx + dpx(4), dy + dpx(4) + i * drh, dx + dw - dpx(4), dy + dpx(4) + (i + 1) * drh};
                bool hov = (gSetDropHover == i) || (isTheme && gThemeSubGroup == i);
                bool sel = isTheme ? (curGrp == i) : (isKeymap ? (gSet.keymap == i) : (_wcsicmp(curFont.c_str(), fontList[i].c_str()) == 0));
                if (hov) roundFill(dc, ir, dpx(4), t.selBg);
                else if (sel) roundFill(dc, ir, dpx(4), t.lineHl);
                RECT itr{ir.left + dpx(8), ir.top, ir.right - dpx(20), ir.bottom};
                SetTextColor(dc, hov ? selTextCol() : (sel ? t.accent : t.text));
                const wchar_t *lbl = isTheme ? THEME_GROUPS[i].label : (isKeymap ? KEYMAPS[i].name : fontList[i].c_str());
                DrawTextW(dc, lbl, -1, &itr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
                if (isTheme && THEME_GROUPS[i].count > 1)
                {
                    drawChevron(dc, (float)(ir.right - dpx(9)), (float)((ir.top + ir.bottom) / 2), (float)dpx(3) + 0.5f, false, hov ? selMutedCol() : t.muted);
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
            SelectClipRgn(dc, NULL);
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
        if (isJetBrainsTheme())
        {
            // Floating animated acrylic liquid color orbs (subtle cobalt / teal / violet wash)
            Graphics jg(dc);
            jg.SetSmoothingMode(SmoothingModeAntiAlias);
            jg.SetClip(Rect(0, 0, w, th));
            double tm = nowSec();
            bool lt = isLightTheme();
            BYTE aMax = lt ? 54 : 68;
            auto drawOrb = [&](float cx, float cy, float rx, float ry, BYTE cr, BYTE cg, BYTE cb) {
                GraphicsPath gp;
                gp.AddEllipse(cx - rx, cy - ry, rx * 2.0f, ry * 2.0f);
                PathGradientBrush pgb(&gp);
                pgb.SetCenterColor(Color(aMax, cr, cg, cb));
                Color sur[1] = {Color(0, cr, cg, cb)};
                int cnt = 1;
                pgb.SetSurroundColors(sur, &cnt);
                jg.FillPath(&pgb, &gp);
            };
            float p1 = (float)(0.5 + 0.5 * sin(tm * 0.38));
            float p2 = (float)(0.5 + 0.5 * cos(tm * 0.27));
            drawOrb((float)(w * (0.18 + 0.14 * sin(tm * 0.23))), (float)(th * (0.5 + 0.25 * cos(tm * 0.31))), (float)dpx(220), (float)(th * 2.2f),
                    (BYTE)(53 + (int)(28 * p1)), (BYTE)(116 + (int)(54 * p2)), 240);
            drawOrb((float)(w * (0.56 + 0.18 * cos(tm * 0.19))), (float)(th * (0.4 + 0.28 * sin(tm * 0.29))), (float)dpx(250), (float)(th * 2.3f),
                    (BYTE)(42 + (int)(44 * p2)), (BYTE)(172 + (int)(32 * p1)), (BYTE)(184 + (int)(48 * p1)));
            drawOrb((float)(w * (0.86 + 0.10 * sin(tm * 0.31))), (float)(th * (0.6 - 0.25 * cos(tm * 0.21))), (float)dpx(200), (float)(th * 2.0f),
                    (BYTE)(132 + (int)(48 * p1)), (BYTE)(96 + (int)(36 * p2)), 244);
        }
        if (gSet.themeLayout && isWinGlassTheme())
        {
            Graphics gg(dc);
            if (isWin7Theme())
            {
                // Authentic bright icy-blue Windows 7 Aero Glass with diagonal specular streaks
                LinearGradientBrush base(Point(0, 0), Point(0, th),
                                         Color(165, 224, 240, 255),
                                         Color(80, 170, 206, 240));
                gg.FillRectangle(&base, 0, 0, w, th);
                LinearGradientBrush sheen(Point(0, 0), Point(0, th / 2 + 2),
                                          Color(135, 255, 255, 255),
                                          Color(25, 255, 255, 255));
                gg.FillRectangle(&sheen, 0, 0, w, th / 2 + 1);
                // Soft diagonal Aero glass reflection bands
                SolidBrush streak(Color(38, 255, 255, 255));
                for (int sx = w / 6; sx < w; sx += dpx(220))
                {
                    PointF poly[4] = {
                        PointF((float)sx, 0.0f),
                        PointF((float)(sx + dpx(46)), 0.0f),
                        PointF((float)(sx + dpx(20)), (float)th),
                        PointF((float)(sx - dpx(26)), (float)th)
                    };
                    gg.FillPolygon(&streak, poly, 4);
                }
                Pen rim(Color(180, 255, 255, 255), 1.0f);
                gg.DrawLine(&rim, 0.0f, 0.5f, (float)w, 0.5f);
                Pen botRim(Color(140, 110, 152, 196), 1.0f);
                gg.DrawLine(&botRim, 0.0f, (float)th - 0.5f, (float)w, (float)th - 0.5f);
            }
            else
            {
                // Darker Vista glass sheen
                LinearGradientBrush sheen(Point(0, 0), Point(0, th),
                                          Color(48, 210, 232, 255),
                                          Color(8, 90, 130, 180));
                gg.FillRectangle(&sheen, 0, 0, w, th / 2 + 1);
                Pen hi(Color(60, 255, 255, 255), 1.0f);
                gg.DrawLine(&hi, 0.0f, 0.5f, (float)w, 0.5f);
            }
        }
        else if (gSet.themeLayout && isWin98Theme())
        {
            HPEN pW = CreatePen(PS_SOLID, 1, RGB(255, 255, 255));
            HGDIOBJ op = SelectObject(dc, pW);
            MoveToEx(dc, 0, 0, NULL); LineTo(dc, w, 0);
            SelectObject(dc, op); DeleteObject(pW);
        }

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

        // Centered file title + dirty dot (+ subtle clickable Debug|x64 pill when a solution is active)
        std::wstring title = docName() + (ed.dirty ? L"  \u2022" : L"");
        if (gRecoveredNotice) title += ed.dirty ? L"  Recovered" : L"  \u00B7 Recovered";
        gSlnPillRc = {};
        int titleRight = gTopBtns[4].left - dpx(12);
        if (gSln.active)
        {
            SelectObject(dc, gFontUI);
            std::wstring plbl = gSln.config + L" \u00B7 " + gSln.platform;
            SIZE psz{}; GetTextExtentPoint32W(dc, plbl.c_str(), (int)plbl.size(), &psz);
            int pw = psz.cx + dpx(18), ph = dpx(22);
            int px1 = gTopBtns[4].left - dpx(10), px0 = px1 - pw;
            int py0 = (th - ph) / 2;
            if (px0 > dpx(210))
            {
                gSlnPillRc = {px0, py0, px1, py0 + ph};
                roundFill(dc, gSlnPillRc, dpx(5), gSlnPillHover ? t.lineHl : t.bgPanel, t.border);
                SetTextColor(dc, gSlnPillHover ? t.text : t.muted);
                DrawTextW(dc, plbl.c_str(), -1, &gSlnPillRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                titleRight = px0 - dpx(10);
            }
        }
        SetTextColor(dc, t.muted);
        RECT trc{dpx(200), 0, titleRight, th};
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
            const MItem fItems[] = {{L"New", L"Ctrl+N"}, {L"New Session", L""}, {L"Open File", L"Ctrl+O"}, {L"Open Folder", L"Ctrl+Shift+O"}, {L"Quick Switch", km.quickOpen.label}, {L"Save", L"Ctrl+S"}, {L"Setup OpenGL...", L""}, {L"Sync CMakeLists.txt", L""}, {L"Generate Solution...", L""}, {L"Build Solution", L"Ctrl+Shift+B"}, {L"New Project...", L""}, {L"Project Settings...", L""}, {L"Tools & Dependencies...", L""}, {L"Settings...", km.settings.label}, {L"Exit", L""}};
            const MItem eItems[] = {{L"Undo", L"Ctrl+Z"}, {L"Redo", L"Ctrl+Y"}, {L"Find", km.find.label}, {L"Replace", km.replace.label}, {L"Go to Line", km.gotoLine.label}, {L"Comment", km.comment.label}};
            const MItem vItems[] = {{L"Explorer", km.explorer.label}, {L"Secondary Panel", km.panel.label}, {L"Run", km.run.label}, {L"Shortcuts", L"Ctrl+K"}, {L"Cycle Theme", L"Ctrl+T"}, {L"Zoom In", L"Ctrl++"}, {L"Zoom Out", L"Ctrl+-"}, {L"Reset Zoom", L"Ctrl+0"}};
            const MItem *items = (gMenuOpen == 0) ? fItems : (gMenuOpen == 1 ? eItems : vItems);
            int cnt = (gMenuOpen == 0) ? 15 : (gMenuOpen == 1 ? 6 : 8);
            int mx = gTopBtns[5 + gMenuOpen].left, my = th + dpx(2);
            int availH = std::max(dpx(120), h - my - dpx(8));
            int mw = std::min(dpx(268), std::max(dpx(160), w - mx - dpx(8)));
            int rh = std::max(dpx(18), std::min(dpx(28), (availH - dpx(8)) / std::max(1, cnt)));
            int mh = cnt * rh + dpx(8);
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
                DrawTextW(dc, items[i].label, -1, &itr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
                if (items[i].key[0])
                {
                    SetTextColor(dc, gMenuHover == i ? selMutedCol() : t.muted);
                    DrawTextW(dc, items[i].key, -1, &itr, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
                }
                if (gMenuHover == i) applyInkHalo(itr, t.selBg, dpx(10), 1.35f);
                gMenuHits.push_back({ir, gMenuOpen * 100 + i});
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
        int topLim = topBarH() + dpx(8), botLim = std::max(topLim + dpx(160), h - dpx(8));
        int pw = std::min(dpx(660), w - dpx(48)), ph = std::min(dpx(476), botLim - topLim);
        int px = (w - pw) / 2, py = std::clamp((h - ph) / 2, topLim, std::max(topLim, botLim - ph));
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
            bool isDragged = (gPickPinDragging && gPickPinDragIdx == (id - 100));
            COLORREF pillFill = act ? t.selBg : ((gPickBtnHover == id && !gPickPinDragging) ? t.lineHl : t.bgEditor);
            COLORREF pillTxt = isDragged ? t.muted : ((act || gPickBtnHover == id) ? t.text : t.muted);
            roundFill(dc, qr, dpx(6), pillFill, isDragged ? t.accent : t.border);
            SetTextColor(dc, pillTxt);
            DrawTextW(dc, lbl.c_str(), -1, &qr, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
            gPickHits.push_back({qr, id});
            gPickQuickPaths.push_back(target);
            qx += qw + dpx(6);
        }
        if (gPickPinDragging && gPickPinDropIdx >= 0 && !gPickQuickPaths.empty())
        {
            int nPills = (int)gPickQuickPaths.size();
            int barX = px + dpx(20) - dpx(3);
            for (const auto &pht : gPickHits)
            {
                if (pht.second == 100 + gPickPinDropIdx) { barX = pht.first.left - dpx(4); break; }
                if (pht.second == 100 + nPills - 1 && gPickPinDropIdx >= nPills) barX = pht.first.right + dpx(2);
            }
            fillRectFast(dc, {barX, qy + dpx(2), barX + std::max(2, dpx(2)), qy + qh - dpx(2)}, t.accent);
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
            SolidBrush sb(sbThumbColor(false, isLightTheme())); sbg.FillPath(&sb, &gp);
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
        int topLim = topBarH() + dpx(8), botLim = std::max(topLim + dpx(140), h - dpx(8));
        int pw = std::min(dpx(560), w - dpx(48)), ph = std::min(dpx(380), botLim - topLim);
        int px = (w - pw) / 2, py = std::clamp((h - ph) / 3, topLim, std::max(topLim, botLim - ph));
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

    if (gStartOpen)
    {
        gStartHits.clear(); gStartDropHits.clear();
        gStartNameRc = {}; gStartDirRc = {}; gStartListRc = {}; gStartGlVerRc = {}; gStartDropRc = {};
        COLORREF surf = t.bgWindow;
        COLORREF onAcc = isLightTheme() ? RGB(255, 255, 255) : RGB(18, 18, 22);
        std::wstring cmakeInfoSnap;
        if (gInstCSInit) { EnterCriticalSection(&gInstCS); cmakeInfoSnap = gStartCmakeInfo; LeaveCriticalSection(&gInstCS); }
        else cmakeInfoSnap = gStartCmakeInfo;
        Graphics dimG(dc);
        SolidBrush dimBr(Color(isLightTheme() ? 64 : 148, 0, 0, 0));
        dimG.FillRectangle(&dimBr, 0, 0, w, h);

        int pw = std::min(dpx(640), std::max(dpx(200), w - dpx(16)));
        int topLimit = topBarH() + dpx(10);
        int botLimit = std::max(topLimit + dpx(160), h - dpx(10));
        int ph = std::min(dpx(516), botLimit - topLimit);
        int px = (w - pw) / 2;
        int py = std::clamp((h - ph) / 2, topLimit, std::max(topLimit, botLimit - ph));
        gStartRc = {px, py, px + pw, py + ph};
        drawShadow(dc, gStartRc, dpx(12));
        roundFill(dc, gStartRc, dpx(12), t.bgPanel, t.border);

        int pad = dpx(24);
        SelectObject(dc, gFontBold);
        SetTextColor(dc, t.text);
        RECT hdrRc{px + pad, py + dpx(18), px + pw - dpx(48), py + dpx(44)};
        DrawTextW(dc, L"CatPP", -1, &hdrRc, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

        RECT closeRc{px + pw - dpx(40), py + dpx(18), px + pw - dpx(16), py + dpx(42)};
        if (gStartHover == 3) roundFill(dc, closeRc, dpx(5), t.lineHl);
        SetDCPenColor(dc, gStartHover == 3 ? t.accent : t.muted);
        HGDIOBJ oxOld = SelectObject(dc, GetStockObject(DC_PEN));
        int cxx = (closeRc.left + closeRc.right) / 2, cyy = (closeRc.top + closeRc.bottom) / 2, cr = dpx(4);
        MoveToEx(dc, cxx - cr, cyy - cr, NULL); LineTo(dc, cxx + cr + 1, cyy + cr + 1);
        MoveToEx(dc, cxx + cr, cyy - cr, NULL); LineTo(dc, cxx - cr - 1, cyy + cr + 1);
        SelectObject(dc, oxOld);
        gStartHits.push_back({closeRc, 3});

        // Two-page segmented switcher: Create New Project | Open a Project
        RECT tabBar{px + pad, py + dpx(54), px + pw - pad, py + dpx(88)};
        roundFill(dc, tabBar, dpx(7), surf, t.border);
        int midX = (tabBar.left + tabBar.right) / 2;
        RECT t0{tabBar.left + dpx(3), tabBar.top + dpx(3), midX - dpx(2), tabBar.bottom - dpx(3)};
        RECT t1{midX + dpx(2), tabBar.top + dpx(3), tabBar.right - dpx(3), tabBar.bottom - dpx(3)};
        roundFill(dc, gStartPage == 0 ? t0 : t1, dpx(5), t.accent);
        SelectObject(dc, gFontUI);
        SetTextColor(dc, gStartPage == 0 ? onAcc : (gStartHover == 1 ? t.text : t.muted));
        DrawTextW(dc, L"Create New Project", -1, &t0, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        SetTextColor(dc, gStartPage == 1 ? onAcc : (gStartHover == 2 ? t.text : t.muted));
        DrawTextW(dc, L"Open a Project", -1, &t1, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        gStartHits.push_back({t0, 1});
        gStartHits.push_back({t1, 2});

        if (gStartPage == 0)
        {
            int innerW = pw - pad * 2;
            int viewTop = tabBar.bottom;
            int viewBot = std::max(viewTop + 1, py + ph - dpx(62));
            int contentTotal = (gStartType == 2) ? dpx(350)
                              : ((gStartType == 1) ? ((gStartCppMode == 1 && !cmakeInfoSnap.empty()) ? dpx(278) : dpx(250)) : dpx(176));
            gStartFormMaxScroll = std::max(0, contentTotal - std::max(1, viewBot - viewTop));
            gStartFormScroll = std::clamp(gStartFormScroll, 0, gStartFormMaxScroll);
            RECT viewClip{px + 1, viewTop, px + pw - 1, viewBot};
            auto addFormHit = [&](const RECT &r, int id) {
                RECT hr{};
                if (IntersectRect(&hr, &r, &viewClip)) gStartHits.push_back({hr, id});
            };
            if (!gRowClipRgn) gRowClipRgn = CreateRectRgn(0, 0, 1, 1);
            SetRectRgn(gRowClipRgn, viewClip.left, viewClip.top, viewClip.right, viewClip.bottom);
            SelectClipRgn(dc, gRowClipRgn);
            int yy = tabBar.bottom + dpx(20) - gStartFormScroll;
            SelectObject(dc, gFontUI);
            SetTextColor(dc, t.muted);
            RECT lb1{px + pad, yy, px + pad + innerW, yy + dpx(18)};
            DrawTextW(dc, L"Project Type", -1, &lb1, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            yy += dpx(22);

            static const wchar_t *types[3] = {L"Python", L"C++", L"OpenGL"};
            int gap = dpx(8), tw = (innerW - gap * 2) / 3;
            for (int i = 0; i < 3; i++)
            {
                RECT br{px + pad + i * (tw + gap), yy, px + pad + i * (tw + gap) + tw, yy + dpx(34)};
                bool sel = (gStartType == i), hov = (gStartHover == 10 + i);
                roundFill(dc, br, dpx(6), sel ? t.accent : (hov ? t.lineHl : surf), sel ? t.accent : t.border);
                SetTextColor(dc, sel ? onAcc : t.text);
                DrawTextW(dc, types[i], -1, &br, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                addFormHit(br, 10 + i);
            }
            yy += dpx(48);

            RECT nameBox{px + pad, yy, px + pw - pad, yy + dpx(36)};
            drawNotchedInput(dc, nameBox, L"Project Name", gStartName, gStartEditField == 12, t.bgPanel, t, 12);
            IntersectRect(&gStartNameRc, &nameBox, &viewClip);
            addFormHit(nameBox, 30);
            yy += dpx(50);

            int brwW = dpx(92);
            RECT dirBox{px + pad, yy, px + pw - pad - brwW - dpx(8), yy + dpx(36)};
            drawNotchedInput(dc, dirBox, L"Project Directory", gStartDir, gStartEditField == 13, t.bgPanel, t, 13);
            IntersectRect(&gStartDirRc, &dirBox, &viewClip);
            addFormHit(dirBox, 31);
            RECT brwRc{dirBox.right + dpx(8), yy + dpx(2), px + pw - pad, yy + dpx(34)};
            roundFill(dc, brwRc, dpx(6), gStartHover == 32 ? t.lineHl : surf, t.border);
            SetTextColor(dc, t.text);
            DrawTextW(dc, L"Browse...", -1, &brwRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            addFormHit(brwRc, 32);
            yy += dpx(48);

            if (gStartType == 1)
            {
                SetTextColor(dc, t.muted);
                RECT lb2{px + pad, yy, px + pad + innerW, yy + dpx(18)};
                DrawTextW(dc, L"C++ Setup Mode", -1, &lb2, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
                yy += dpx(22);
                int cw2 = (innerW - gap) / 2;
                static const wchar_t *cppModes[2] = {L"Normal", L"CMake"};
                for (int i = 0; i < 2; i++)
                {
                    RECT br{px + pad + i * (cw2 + gap), yy, px + pad + i * (cw2 + gap) + cw2, yy + dpx(32)};
                    bool sel = (gStartCppMode == i), hov = (gStartHover == 25 + i);
                    roundFill(dc, br, dpx(6), sel ? t.accent : (hov ? t.lineHl : surf), sel ? t.accent : t.border);
                    SetTextColor(dc, sel ? onAcc : t.text);
                    DrawTextW(dc, cppModes[i], -1, &br, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                    addFormHit(br, 25 + i);
                }
                yy += dpx(40);
                if (gStartCppMode == 1 && !cmakeInfoSnap.empty())
                {
                    SelectObject(dc, gFontUI);
                    SetTextColor(dc, t.muted);
                    RECT cmRc{px + pad, yy, px + pw - pad, yy + dpx(22)};
                    DrawTextW(dc, cmakeInfoSnap.c_str(), -1, &cmRc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
                }
            }
            if (gStartType == 2)
            {
                SetTextColor(dc, t.muted);
                RECT lb2{px + pad, yy, px + pad + innerW, yy + dpx(18)};
                DrawTextW(dc, L"OpenGL Setup Mode", -1, &lb2, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
                yy += dpx(22);
                static const wchar_t *glModes[3] = {L"CMake C++", L"VS C++", L"Manual"};
                for (int i = 0; i < 3; i++)
                {
                    RECT br{px + pad + i * (tw + gap), yy, px + pad + i * (tw + gap) + tw, yy + dpx(32)};
                    bool sel = (gStartGlMode == i), hov = (gStartHover == 20 + i);
                    roundFill(dc, br, dpx(6), sel ? t.accent : (hov ? t.lineHl : surf), sel ? t.accent : t.border);
                    SetTextColor(dc, sel ? onAcc : t.text);
                    DrawTextW(dc, glModes[i], -1, &br, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                    addFormHit(br, 20 + i);
                }
                yy += dpx(42);

                int halfW = (innerW - gap) / 2;
                SelectObject(dc, gFontUI);
                SetTextColor(dc, t.muted);
                RECT vlb{px + pad, yy, px + pad + halfW, yy + dpx(16)};
                DrawTextW(dc, L"OpenGL Version (GLAD)", -1, &vlb, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
                gStartGlVerRc = {px + pad, yy + dpx(18), px + pad + halfW, yy + dpx(50)};
                roundFill(dc, gStartGlVerRc, dpx(6), gStartGlVerDrop || gStartHover == 60 ? t.lineHl : surf, gStartGlVerDrop ? t.accent : t.border);
                SelectObject(dc, gFontUI);
                SetTextColor(dc, t.text);
                RECT vtr{gStartGlVerRc.left + dpx(10), gStartGlVerRc.top, gStartGlVerRc.right - dpx(24), gStartGlVerRc.bottom};
                DrawTextW(dc, kGlVers[std::clamp(gStartGlVer, 0, kNumGlVers - 1)].label, -1, &vtr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
                drawChevron(dc, (float)(gStartGlVerRc.right - dpx(14)), (float)((gStartGlVerRc.top + gStartGlVerRc.bottom) / 2),
                            (float)dpx(4), true, t.muted);
                addFormHit(gStartGlVerRc, 60);

                if (gStartGlMode == 1)
                {
                    bool hasMs = gMsBuildReady.load() && !gMsBuildInfo.exe.empty();
                    SelectObject(dc, gFontUI);
                    SetTextColor(dc, t.muted);
                    RECT tlb{px + pad + halfW + gap, yy, px + pw - pad, yy + dpx(16)};
                    DrawTextW(dc, L"VS C++ Toolchain", -1, &tlb, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
                    int tx0 = px + pad + halfW + gap, ttw = px + pw - pad - tx0;
                    if (hasMs)
                    {
                        int hw2 = (ttw - dpx(6)) / 2;
                        RECT lwRc{tx0, yy + dpx(18), tx0 + hw2, yy + dpx(50)};
                        RECT msRc{lwRc.right + dpx(6), yy + dpx(18), px + pw - pad, yy + dpx(50)};
                        roundFill(dc, lwRc, dpx(6), gStartUseLightweight ? t.accent : (gStartHover == 61 ? t.lineHl : surf), gStartUseLightweight ? t.accent : t.border);
                        SetTextColor(dc, gStartUseLightweight ? onAcc : t.text);
                        DrawTextW(dc, L"Lightweight", -1, &lwRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                        roundFill(dc, msRc, dpx(6), !gStartUseLightweight ? t.accent : (gStartHover == 62 ? t.lineHl : surf), !gStartUseLightweight ? t.accent : t.border);
                        SetTextColor(dc, !gStartUseLightweight ? onAcc : t.text);
                        DrawTextW(dc, L"VS MSBuild", -1, &msRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                        addFormHit(lwRc, 61);
                        addFormHit(msRc, 62);
                    }
                    else
                    {
                        RECT lwOnly{tx0, yy + dpx(18), px + pw - pad, yy + dpx(50)};
                        roundFill(dc, lwOnly, dpx(6), surf, t.border);
                        SetTextColor(dc, t.muted);
                        DrawTextW(dc, gMsBuildReady.load() ? L"Lightweight (no VS needed)" : L"Lightweight (probing VS...)", -1, &lwOnly, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
                    }
                }
                yy += dpx(58);
                SelectObject(dc, gFontUI);
                SetTextColor(dc, t.muted);
                RECT noteRc{px + pad, yy, px + pw - pad, yy + dpx(20)};
                DrawTextW(dc, L"Both automated in CatPP [You do not need to open any other program]", -1, &noteRc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
                if (!cmakeInfoSnap.empty())
                {
                    SelectObject(dc, gFontUI);
                    SetTextColor(dc, t.muted);
                    RECT cmRc{px + pad, yy + dpx(20), px + pw - pad, yy + dpx(40)};
                    DrawTextW(dc, cmakeInfoSnap.c_str(), -1, &cmRc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
                }
            }

            SelectClipRgn(dc, NULL);
            SelectObject(dc, gFontUI);
            int btnY = py + ph - dpx(54), btnH = dpx(34);
            RECT createRc{px + pw - pad - dpx(148), btnY, px + pw - pad, btnY + btnH};
            RECT skipRc{createRc.left - dpx(10) - dpx(128), btnY, createRc.left - dpx(10), btnY + btnH};
            roundFill(dc, skipRc, dpx(6), gStartHover == 4 ? t.lineHl : surf, t.border);
            SetTextColor(dc, t.muted);
            DrawTextW(dc, L"Skip to Editor", -1, &skipRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            roundFill(dc, createRc, dpx(6), t.accent);
            SetTextColor(dc, onAcc);
            DrawTextW(dc, L"Create Project", -1, &createRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            gStartHits.push_back({skipRc, 4});
            gStartHits.push_back({createRc, 40});
        }
        else
        {
            int lTop = tabBar.bottom + dpx(16);
            int lBot = std::max(lTop + dpx(24), py + ph - dpx(68));
            gStartListRc = {px + pad, lTop, px + pw - pad, lBot};
            roundFill(dc, gStartListRc, dpx(7), surf, t.border);
            int rowH = dpx(48);
            int vis = std::max(1, (int)((gStartListRc.bottom - gStartListRc.top - dpx(8)) / rowH));
            int maxS = std::max(0, (int)gRecentProjects.size() - vis);
            gStartScroll = std::clamp(gStartScroll, 0, maxS);
            gStartScrollAnim = std::clamp(gStartScrollAnim, 0.0, (double)maxS);
            int sBase = (int)floor(gStartScrollAnim);
            int sOff = (int)lround((gStartScrollAnim - sBase) * rowH);
            if (!gRowClipRgn) gRowClipRgn = CreateRectRgn(0, 0, 1, 1);
            SetRectRgn(gRowClipRgn, gStartListRc.left + 1, gStartListRc.top + 1, gStartListRc.right - 1, gStartListRc.bottom - 1);
            SelectClipRgn(dc, gRowClipRgn);
            Graphics pg(dc); pg.SetSmoothingMode(SmoothingModeAntiAlias);
            for (int i = 0; i < vis + 2 && sBase + i < (int)gRecentProjects.size(); i++)
            {
                int idx = sBase + i;
                const auto &rp = gRecentProjects[idx];
                int ry = gStartListRc.top + dpx(4) + i * rowH - sOff;
                RECT rr{gStartListRc.left + dpx(4), ry, gStartListRc.right - dpx(4), ry + rowH - dpx(2)};
                bool sel = (idx == gStartSelProj), hov = (gStartHover == 100 + idx);
                if (sel || hov) roundFill(dc, rr, dpx(5), sel ? t.selBg : t.lineHl);
                int isz = dpx(18);
                drawFileIcon(dc, iconFileForLabel(rp.label), false, false, rr.left + dpx(10), ry + (rowH - isz) / 2, isz, t, sel, &pg);
                SelectObject(dc, gFontTiny);
                SIZE lsz{}; GetTextExtentPoint32W(dc, rp.label.c_str(), (int)rp.label.size(), &lsz);
                int bdgW = lsz.cx + dpx(16), bdgH = dpx(20);
                RECT bdg{rr.right - dpx(10) - bdgW, ry + (rowH - bdgH) / 2, rr.right - dpx(10), ry + (rowH + bdgH) / 2};
                roundFill(dc, bdg, dpx(5), sel ? surf : t.bgPanel, t.border);
                SetTextColor(dc, sel ? t.text : t.muted);
                DrawTextW(dc, rp.label.c_str(), -1, &bdg, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
                int txEnd = bdg.left - dpx(10);
                SelectObject(dc, gFontBold);
                SetTextColor(dc, sel ? selTextCol() : t.text);
                RECT nr{rr.left + dpx(38), ry + dpx(5), txEnd, ry + dpx(24)};
                DrawTextW(dc, rp.name.c_str(), -1, &nr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
                SelectObject(dc, gFontUI);
                SetTextColor(dc, sel ? selMutedCol() : t.muted);
                RECT pr{rr.left + dpx(38), ry + dpx(23), txEnd, ry + dpx(42)};
                DrawTextW(dc, rp.path.c_str(), -1, &pr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_PATH_ELLIPSIS | DT_NOPREFIX);
                RECT hitRc{};
                if (IntersectRect(&hitRc, &rr, &gStartListRc)) gStartHits.push_back({hitRc, 100 + idx});
            }
            SelectClipRgn(dc, NULL);
            if (gRecentProjects.empty())
            {
                SelectObject(dc, gFontUI);
                SetTextColor(dc, t.muted);
                DrawTextW(dc, L"No projects yet — create one or browse a folder.", -1, &gStartListRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            }
            SelectObject(dc, gFontUI);
            int btnY = py + ph - dpx(54), btnH = dpx(34);
            RECT brwRc{px + pad, btnY, px + pad + dpx(142), btnY + btnH};
            RECT openRc{px + pw - pad - dpx(142), btnY, px + pw - pad, btnY + btnH};
            roundFill(dc, brwRc, dpx(6), gStartHover == 51 ? t.lineHl : surf, t.border);
            SetTextColor(dc, t.text);
            DrawTextW(dc, L"Browse Folder...", -1, &brwRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            roundFill(dc, openRc, dpx(6), gRecentProjects.empty() ? t.lineHl : t.accent);
            SetTextColor(dc, gRecentProjects.empty() ? t.muted : onAcc);
            DrawTextW(dc, L"Open Selected", -1, &openRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            gStartHits.push_back({brwRc, 51});
            if (!gRecentProjects.empty()) gStartHits.push_back({openRc, 50});
        }
        applyNoiseRect(gStartRc, dpx(12));
        if (gStartPage == 0 && gStartType == 2 && gStartGlVerDrop && gStartGlVerRc.right > gStartGlVerRc.left)
        {
            int spaceBelow = (h - dpx(10)) - (gStartGlVerRc.bottom + dpx(4));
            int spaceAbove = (gStartGlVerRc.top - dpx(4)) - (topBarH() + dpx(6));
            bool openUp = (spaceBelow < kNumGlVers * dpx(26) + dpx(8)) && (spaceAbove > spaceBelow);
            int availH = std::max(dpx(120), openUp ? spaceAbove : spaceBelow);
            int itemH = std::max(dpx(16), std::min(dpx(26), (availH - dpx(8)) / kNumGlVers));
            int dropH = kNumGlVers * itemH + dpx(8);
            int dy = openUp ? std::max(topBarH() + dpx(6), (int)gStartGlVerRc.top - dropH - dpx(4)) : (gStartGlVerRc.bottom + dpx(4));
            gStartDropRc = {gStartGlVerRc.left, dy, gStartGlVerRc.right, dy + dropH};
            drawShadow(dc, gStartDropRc, dpx(8));
            roundFill(dc, gStartDropRc, dpx(8), t.bgPanel, t.border);
            SelectObject(dc, gFontUI);
            for (int i = 0; i < kNumGlVers; i++)
            {
                RECT ir{gStartDropRc.left + dpx(4), gStartDropRc.top + dpx(4) + i * itemH, gStartDropRc.right - dpx(4), gStartDropRc.top + dpx(4) + (i + 1) * itemH};
                bool sel = (i == gStartGlVer), hov = (i == gStartGlVerHover);
                if (sel || hov) roundFill(dc, ir, dpx(5), sel ? t.selBg : t.lineHl);
                SetTextColor(dc, sel ? selTextCol() : t.text);
                RECT itr{ir.left + dpx(10), ir.top, ir.right - dpx(8), ir.bottom};
                DrawTextW(dc, kGlVers[i].label, -1, &itr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
                gStartDropHits.push_back({ir, i});
            }
        }
    }

    // Separate Download & Install Tools Panel (checks CMake, Ninja, MinGW, latest GLFW, GLAD)
    if (gInst.open)
    {
        bool sProbing = false, sAsking = false, sRunning = false, sDone = false, sFailed = false, sCancelled = false;
        double sSpeed = 0.0;
        std::wstring sTitle, sSub;
        std::vector<InstallItem> sItems;
        if (gInstCSInit)
        {
            EnterCriticalSection(&gInstCS);
            sProbing = gInst.probing; sAsking = gInst.asking; sRunning = gInst.running;
            sDone = gInst.done; sFailed = gInst.failed; sCancelled = gInst.cancelled;
            sSpeed = gInst.speedBps; sTitle = gInst.title; sSub = gInst.subtitle; sItems = gInst.items;
            LeaveCriticalSection(&gInstCS);
        }
        else
        {
            sProbing = gInst.probing; sAsking = gInst.asking; sRunning = gInst.running;
            sDone = gInst.done; sFailed = gInst.failed; sCancelled = gInst.cancelled;
            sSpeed = gInst.speedBps; sTitle = gInst.title; sSub = gInst.subtitle; sItems = gInst.items;
        }
        COLORREF surf = t.bgWindow;
        COLORREF onAcc = isLightTheme() ? RGB(255, 255, 255) : RGB(18, 18, 22);
        gInst.hits.clear();
        Graphics ig(dc);
        SolidBrush dimBr(Color(isLightTheme() ? 80 : 168, 0, 0, 0));
        ig.FillRectangle(&dimBr, 0, 0, w, h);

        int pw = std::min(dpx(620), std::max(dpx(220), w - dpx(16)));
        int rowH = dpx(54);
        int rowsN = std::max(1, (int)sItems.size());
        int topLim = topBarH() + dpx(12);
        int maxPh = std::max(dpx(180), h - topLim - dpx(16));
        int listH = std::max(dpx(54), std::min({dpx(320), rowsN * rowH + dpx(10), maxPh - dpx(178)}));
        int ph = std::min(maxPh, dpx(178) + listH);
        int px = (w - pw) / 2, py = std::max(topLim, (h - ph) / 2);
        gInst.rc = {px, py, px + pw, py + ph};
        drawShadow(dc, gInst.rc, dpx(12));
        roundFill(dc, gInst.rc, dpx(12), t.bgPanel, t.border);

        int pad = dpx(22);
        SelectObject(dc, gFontBold);
        SetTextColor(dc, t.text);
        RECT hr{px + pad, py + dpx(16), px + pw - dpx(46), py + dpx(40)};
        DrawTextW(dc, sTitle.c_str(), -1, &hr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
        SelectObject(dc, gFontUI);
        SetTextColor(dc, t.muted);
        RECT sr{px + pad, py + dpx(40), px + pw - pad, py + dpx(60)};
        DrawTextW(dc, sSub.c_str(), -1, &sr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);

        int lBot = std::min(py + dpx(68) + listH, py + ph - dpx(78));
        RECT listRc{px + pad, py + dpx(68), px + pw - pad, std::max(py + dpx(68) + dpx(24), lBot)};
        roundFill(dc, listRc, dpx(8), surf, t.border);
        long long totalDl = 0, totalDisk = 0, doneDl = 0;
        for (const auto &it : sItems)
        {
            if (it.status == 1 || it.status == 3 || it.status == 4)
            {
                totalDl += it.dlBytes;
                totalDisk += (it.actualDiskBytes > 0) ? it.actualDiskBytes : it.estDiskBytes;
                doneDl += (it.status == 4) ? it.dlBytes : it.dlDone;
            }
            else if (it.status == 5)
            {
                totalDl += it.dlBytes;
                doneDl += it.dlBytes;
                totalDisk += (it.actualDiskBytes > 0) ? it.actualDiskBytes : it.estDiskBytes;
            }
        }
        if (sItems.empty())
        {
            SetTextColor(dc, t.muted);
            DrawTextW(dc, sProbing ? L"Checking installed tools and latest releases..." : L"No tools to display.", -1, &listRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }
        HGDIOBJ obD = SelectObject(dc, GetStockObject(DC_BRUSH));
        HGDIOBJ opD2 = SelectObject(dc, GetStockObject(DC_PEN));
        for (size_t i = 0; i < sItems.size(); i++)
        {
            const auto &it = sItems[i];
            int ry = listRc.top + dpx(5) + (int)i * rowH;
            if (ry + rowH > listRc.bottom + dpx(2)) break;
            RECT rr{listRc.left + dpx(6), ry, listRc.right - dpx(6), ry + rowH - dpx(4)};
            COLORREF dotCol = (it.status == 0 || it.status == 5) ? RGB(105, 195, 125) :
                              (it.status == 6) ? RGB(225, 95, 95) :
                              (it.status == 1 || it.status == 3 || it.status == 4) ? t.accent : t.muted;
            SetDCBrushColor(dc, dotCol); SetDCPenColor(dc, dotCol);
            Ellipse(dc, rr.left + dpx(8), ry + dpx(13), rr.left + dpx(16), ry + dpx(21));

            std::wstring szTxt;
            if (it.status == 0) szTxt = (it.actualDiskBytes > 0) ? (L"On disk: " + fmtBytes(it.actualDiskBytes)) : ((it.version == L"not installed") ? L"Optional" : L"Installed");
            else if (it.status == 1) szTxt = L"DL " + fmtBytes(it.dlBytes) + L" \u00B7 Disk ~" + fmtBytes(it.estDiskBytes);
            else if (it.status == 3) szTxt = fmtBytes(it.dlDone) + L" / " + fmtBytes(it.dlBytes);
            else if (it.status == 4) szTxt = L"Extracting...";
            else if (it.status == 5) szTxt = L"On disk: " + fmtBytes(it.actualDiskBytes);
            else if (it.status == 6) szTxt = L"Failed";
            else if (it.status == 7) szTxt = L"Cancelled";
            SelectObject(dc, gFontTiny);
            SIZE ssz{}; GetTextExtentPoint32W(dc, szTxt.c_str(), (int)szTxt.size(), &ssz);
            RECT szRc{rr.right - ssz.cx - dpx(14), ry + dpx(6), rr.right - dpx(8), ry + dpx(24)};
            SetTextColor(dc, (it.status == 6) ? RGB(225, 95, 95) : ((it.status == 1 || it.status == 3 || it.status == 4) ? t.text : t.muted));
            DrawTextW(dc, szTxt.c_str(), -1, &szRc, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

            std::wstring head = it.name + (it.version.empty() ? L"" : (L"  " + it.version));
            SelectObject(dc, gFontBold);
            SetTextColor(dc, (it.status == 0) ? t.muted : t.text);
            RECT nr{rr.left + dpx(24), ry + dpx(4), szRc.left - dpx(8), ry + dpx(24)};
            DrawTextW(dc, head.c_str(), -1, &nr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
            SelectObject(dc, gFontTiny);
            SetTextColor(dc, t.muted);
            RECT dr{rr.left + dpx(24), ry + dpx(23), rr.right - dpx(8), ry + dpx(39)};
            DrawTextW(dc, (it.status >= 3 && !it.stage.empty() ? it.stage + L" \u00B7 " + it.note : it.note).c_str(), -1, &dr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_PATH_ELLIPSIS | DT_NOPREFIX);

            if (it.status == 3 || it.status == 4)
            {
                RECT barBg{rr.left + dpx(24), ry + dpx(43), rr.right - dpx(10), ry + dpx(47)};
                fillRectFast(dc, barBg, t.border);
                double frac = (it.status == 4) ? 1.0 : (it.dlBytes > 0 ? std::clamp((double)it.dlDone / (double)it.dlBytes, 0.0, 1.0) : 0.0);
                RECT barFg{barBg.left, barBg.top, barBg.left + (int)lround((barBg.right - barBg.left) * frac), barBg.bottom};
                if (barFg.right > barFg.left) fillRectFast(dc, barFg, t.accent);
            }
        }
        SelectObject(dc, opD2); SelectObject(dc, obD);

        int footY = listRc.bottom + dpx(14);
        std::wstring sumLine;
        if (totalDl > 0)
        {
            sumLine = L"Total download: " + fmtBytes(totalDl) + L"  \u00B7  " +
                      (sDone && !sFailed && !sCancelled ? L"Size on disk: " : L"Est. size on disk: ~") +
                      fmtBytes(totalDisk);
            if (sRunning && sSpeed > 1024.0) sumLine += L"  \u00B7  " + fmtBytes((long long)sSpeed) + L"/s";
        }
        else if (!sProbing) sumLine = L"Nothing to download \u2014 all tools are ready.";
        SelectObject(dc, gFontUI);
        SetTextColor(dc, t.muted);
        RECT sumRc{px + pad, footY, px + pw - pad, footY + dpx(22)};
        DrawTextW(dc, sumLine.c_str(), -1, &sumRc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
        if (sRunning && totalDl > 0)
        {
            RECT ovBg{px + pad, footY + dpx(26), px + pw - pad, footY + dpx(31)};
            fillRectFast(dc, ovBg, t.border);
            double frac = std::clamp((double)doneDl / (double)totalDl, 0.0, 1.0);
            RECT ovFg{ovBg.left, ovBg.top, ovBg.left + (int)lround((ovBg.right - ovBg.left) * frac), ovBg.bottom};
            if (ovFg.right > ovFg.left) fillRectFast(dc, ovFg, t.accent);
        }

        int btnY = py + ph - dpx(50), btnH = dpx(34);
        if (sAsking)
        {
            RECT goRc{px + pw - pad - dpx(164), btnY, px + pw - pad, btnY + btnH};
            RECT cnRc{goRc.left - dpx(10) - dpx(104), btnY, goRc.left - dpx(10), btnY + btnH};
            roundFill(dc, cnRc, dpx(6), gInst.hover == 2 ? t.lineHl : surf, t.border);
            SetTextColor(dc, t.text);
            DrawTextW(dc, L"Cancel", -1, &cnRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            roundFill(dc, goRc, dpx(6), t.accent);
            SetTextColor(dc, onAcc);
            DrawTextW(dc, L"Download & Install", -1, &goRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
            gInst.hits.push_back({cnRc, 2});
            gInst.hits.push_back({goRc, 1});
        }
        else if (sRunning || sProbing)
        {
            RECT cnRc{px + pw - pad - dpx(104), btnY, px + pw - pad, btnY + btnH};
            roundFill(dc, cnRc, dpx(6), gInst.hover == 2 ? t.lineHl : surf, t.border);
            SetTextColor(dc, t.text);
            DrawTextW(dc, L"Cancel", -1, &cnRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            gInst.hits.push_back({cnRc, 2});
        }
        else
        {
            RECT clRc{px + pw - pad - dpx(104), btnY, px + pw - pad, btnY + btnH};
            roundFill(dc, clRc, dpx(6), t.accent);
            SetTextColor(dc, onAcc);
            DrawTextW(dc, L"Close", -1, &clRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            gInst.hits.push_back({clRc, 3});
        }
        applyNoiseRect(gInst.rc, dpx(12));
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
            else roundFill(dc, br, dpx(6), hov ? t.lineHl : t.bgWindow, t.border);
            SetTextColor(dc, primary ? (isLightTheme() ? RGB(255, 255, 255) : RGB(18, 18, 22)) : t.text);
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

