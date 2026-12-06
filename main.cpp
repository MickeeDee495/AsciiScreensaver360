#include <xtl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <vector>
#include <string>
#include "AtgConsole.h"

namespace ATG { D3DDevice* g_pd3dDevice = NULL; }

static ATG::Console g_con;

static const int NUM_STYLES   = 46;
static const int NUM_COLORS   = 22;
static const int NUM_SIZES    = 6;
static const int NUM_SPEEDS   = 5;
static const int NUM_DENSITY  = 5;
static const int NUM_FADES    = 5;
static const int NUM_CHARSETS = 8;
static const int NUM_IDLES    = 5;
static const int NUM_RENDERS  = 4;

struct SaverConfig
{
    int style;    // 0..24
    int color;    // 0..21 (5 multi-color palettes + 17 vivid static colors)
    int fontSize; // 0=Random, 1=Tiny, 2=Small, 3=Normal, 4=Large, 5=Huge
    int speed;    // 0=Very Slow .. 4=Hyper
    int density;  // 0=Sparse .. 4=Storm
    int fade;     // 0=Short .. 4=Ultra Long
    int charset;  // 0=Full Mix, 1=Binary, 2=Hex, 3=Symbols, 4=Alphanumeric
    int idleMode; // 0=Off, 1=15s, 2=30s, 3=1m, 4=2m
    int renderMode; // 0=ASCII, 1=Pixel Art (Solid), 2=Pixel Art (CRT/LED), 3=Hybrid (Pixel+ASCII)
};

static SaverConfig g_cfg = { 0, 0, 0, 2, 2, 2, 0, 2, 0 };

static void ResetDefaultConfig()
{
    g_cfg.style      = 0; // Color Rain (Glass Matrix)
    g_cfg.color      = 0; // Rainbow (Full 360 Spectrum)
    g_cfg.fontSize   = 0; // Random
    g_cfg.speed      = 2; // Normal
    g_cfg.density    = 2; // Normal
    g_cfg.fade       = 2; // Normal
    g_cfg.charset    = 0; // Full ASCII Mix
    g_cfg.idleMode   = 2; // 30s
    g_cfg.renderMode = 0; // ASCII
}

static int ClampInt(int v, int lo, int hi)
{
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static void LoadSaverSettings()
{
    ResetDefaultConfig();
    FILE *f = fopen("game:\\screensaver.ini", "r");
    if (!f) return;
    int s = 0, c = 0, fs = 0, sp = 2, dn = 2, fd = 2, cs = 0, id = 2, rm = 0;
    int n = fscanf(f, "%d %d %d %d %d %d %d %d %d", &s, &c, &fs, &sp, &dn, &fd, &cs, &id, &rm);
    fclose(f);
    if (n >= 2)
    {
        g_cfg.style = ClampInt(s, 0, NUM_STYLES - 1);
        g_cfg.color = ClampInt(c, 0, NUM_COLORS - 1);
    }
    if (n >= 8)
    {
        g_cfg.fontSize = ClampInt(fs, 0, NUM_SIZES - 1);
        g_cfg.speed    = ClampInt(sp, 0, NUM_SPEEDS - 1);
        g_cfg.density  = ClampInt(dn, 0, NUM_DENSITY - 1);
        g_cfg.fade     = ClampInt(fd, 0, NUM_FADES - 1);
        g_cfg.charset  = ClampInt(cs, 0, NUM_CHARSETS - 1);
        g_cfg.idleMode = ClampInt(id, 0, NUM_IDLES - 1);
    }
    if (n >= 9)
    {
        g_cfg.renderMode = ClampInt(rm, 0, NUM_RENDERS - 1);
    }
}

static void SaveSaverSettings()
{
    FILE *f = fopen("game:\\screensaver.ini", "w");
    if (!f) return;
    fprintf(f, "%d %d %d %d %d %d %d %d %d\n",
            g_cfg.style, g_cfg.color, g_cfg.fontSize, g_cfg.speed,
            g_cfg.density, g_cfg.fade, g_cfg.charset, g_cfg.idleMode, g_cfg.renderMode);
    fclose(f);
}

static void WaitButtonRelease()
{
    XINPUT_STATE st;
    for (;;)
    {
        ZeroMemory(&st, sizeof(st));
        if (XInputGetState(0, &st) != ERROR_SUCCESS || st.Gamepad.wButtons == 0)
            break;
        Sleep(25);
    }
}

static void InitConsoleWithEmbeddedFont()
{
    PVOID pFontData = NULL;
    DWORD cbFontData = 0;
    if (XGetModuleSection(GetModuleHandle(NULL), "font", &pFontData, &cbFontData) && pFontData && cbFontData > 0)
    {
        HANDLE hf = CreateFileA("game:\\font.xpr", GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        if (hf != INVALID_HANDLE_VALUE)
        {
            DWORD written = 0;
            WriteFile(hf, pFontData, cbFontData, &written, NULL);
            CloseHandle(hf);
        }
    }
    g_con.Create("game:\\font.xpr", 0xFF000000, 0xFFFFFFFF);
}

static DWORD NextRand(DWORD &seed)
{
    seed = seed * 1664525U + 1013904223U;
    return seed;
}

static void HsvToRgb(float h, float s, float v, unsigned char &outR, unsigned char &outG, unsigned char &outB)
{
    while (h < 0.0f) h += 360.0f;
    while (h >= 360.0f) h -= 360.0f;
    float c = v * s;
    float x = c * (1.0f - fabsf(fmodf(h / 60.0f, 2.0f) - 1.0f));
    float m = v - c;
    float rf = 0.0f, gf = 0.0f, bf = 0.0f;
    if (h < 60.0f)       { rf = c; gf = x; bf = 0.0f; }
    else if (h < 120.0f) { rf = x; gf = c; bf = 0.0f; }
    else if (h < 180.0f) { rf = 0.0f; gf = c; bf = x; }
    else if (h < 240.0f) { rf = 0.0f; gf = x; bf = c; }
    else if (h < 300.0f) { rf = x; gf = 0.0f; bf = c; }
    else                 { rf = c; gf = 0.0f; bf = x; }
    int ri = ClampInt((int)((rf + m) * 255.0f + 0.5f), 0, 255);
    int gi = ClampInt((int)((gf + m) * 255.0f + 0.5f), 0, 255);
    int bi = ClampInt((int)((bf + m) * 255.0f + 0.5f), 0, 255);
    outR = (unsigned char)ri;
    outG = (unsigned char)gi;
    outB = (unsigned char)bi;
}

static void PickTrailColor(int colorTheme, DWORD &seed, unsigned char &r, unsigned char &g, unsigned char &b)
{
    if (colorTheme == 0)
    {
        // Full 360-degree rainbow spectrum — totally random per trail!
        float hue = (float)(NextRand(seed) % 3600U) * 0.1f;
        float sat = 0.80f + (float)(NextRand(seed) % 21U) * 0.01f;
        HsvToRgb(hue, sat, 1.0f, r, g, b);
        return;
    }
    if (colorTheme == 1)
    {
        // Neon Cyber: Cyan (175..210) -> Purple/Violet (265..310) -> Hot Pink (315..345)
        unsigned int pick = NextRand(seed) % 3U;
        float hue = (pick == 0) ? (175.0f + (float)(NextRand(seed) % 36U))
                  : (pick == 1) ? (265.0f + (float)(NextRand(seed) % 46U))
                                : (315.0f + (float)(NextRand(seed) % 32U));
        HsvToRgb(hue, 0.95f, 1.0f, r, g, b);
        return;
    }
    if (colorTheme == 2)
    {
        // Fire & Ember: Crimson Red -> Blaze Orange -> Solar Gold (0..54 deg)
        float hue = (float)(NextRand(seed) % 550U) * 0.1f;
        HsvToRgb(hue, 0.96f, 1.0f, r, g, b);
        return;
    }
    if (colorTheme == 3)
    {
        // Ocean Aurora: Emerald Green -> Aqua -> Electric Blue (115..228 deg)
        float hue = 115.0f + (float)(NextRand(seed) % 1140U) * 0.1f;
        HsvToRgb(hue, 0.88f, 1.0f, r, g, b);
        return;
    }
    if (colorTheme == 4)
    {
        // Pastel Prism: Full 360 deg with soft luminous pastel saturation
        float hue = (float)(NextRand(seed) % 3600U) * 0.1f;
        float sat = 0.42f + (float)(NextRand(seed) % 22U) * 0.01f;
        HsvToRgb(hue, sat, 1.0f, r, g, b);
        return;
    }

    // 17 Vivid Static Color Themes (every one fades identically: almost-white head -> rich color -> pure black)
    static const unsigned char kStaticRgb[17][3] = {
        { 0x39, 0xFF, 0x14 }, // 5:  Matrix Green
        { 0x00, 0xE6, 0x76 }, // 6:  Emerald Green
        { 0xB2, 0xFF, 0x00 }, // 7:  Acid Lime
        { 0x00, 0xF5, 0xFF }, // 8:  Cyber Cyan
        { 0x66, 0xFF, 0xFF }, // 9:  Ice Aqua
        { 0x2E, 0xA8, 0xFF }, // 10: Electric Blue
        { 0x3B, 0x6E, 0xFF }, // 11: Deep Cobalt
        { 0x6C, 0x4D, 0xFF }, // 12: Indigo Glow
        { 0xB8, 0x4D, 0xFF }, // 13: Royal Purple
        { 0xDF, 0x29, 0xFF }, // 14: Ultraviolet
        { 0xFF, 0x4D, 0xA6 }, // 15: Neon Pink
        { 0xFF, 0x00, 0x88 }, // 16: Hot Magenta
        { 0xFF, 0x24, 0x24 }, // 17: Crimson Red
        { 0xFF, 0x6A, 0x00 }, // 18: Blaze Orange
        { 0xFF, 0xB8, 0x00 }, // 19: Solar Gold
        { 0xFF, 0x95, 0x00 }, // 20: Warm Amber
        { 0xE8, 0xEE, 0xFF }, // 21: Pure White
    };
    int idx = ClampInt(colorTheme - 5, 0, 16);
    r = kStaticRgb[idx][0];
    g = kStaticRgb[idx][1];
    b = kStaticRgb[idx][2];
}

static D3DCOLOR MakeLitColor(unsigned char baseR, unsigned char baseG, unsigned char baseB, float brightness, bool isHead)
{
    int cr, cg, cb;
    if (isHead)
    {
        // Brightest almost-white grade of this color (78% blend toward pure white)
        cr = (int)baseR + ((255 - (int)baseR) * 78) / 100;
        cg = (int)baseG + ((255 - (int)baseG) * 78) / 100;
        cb = (int)baseB + ((255 - (int)baseB) * 78) / 100;
    }
    else
    {
        cr = (int)((float)baseR * brightness);
        cg = (int)((float)baseG * brightness);
        cb = (int)((float)baseB * brightness);
    }
    cr = ClampInt(cr, 0, 255);
    cg = ClampInt(cg, 0, 255);
    cb = ClampInt(cb, 0, 255);
    return 0xFF000000U | ((DWORD)cr << 16) | ((DWORD)cg << 8) | (DWORD)cb;
}

static const char *GetCharsetString(int charsetMode)
{
    if (charsetMode == 1) return "01";
    if (charsetMode == 2) return "0123456789ABCDEF";
    if (charsetMode == 3) return "!@#$%^&*+=:<>?/~|[]{}()\\_-";
    if (charsetMode == 4) return "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ";
    if (charsetMode == 5) return "[]{}()<>^v#=@%O*+-/\\|";
    if (charsetMode == 6) return "|-+/\\=_[]<>{}#*:;~";
    if (charsetMode == 7) return ".*+oO@#%^~:;";
    return "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz!@#$%^&*+=:<>?/~|[]{}()\\";
}

static float PickFontScale(int fontSizeMode, DWORD &seed)
{
    if (fontSizeMode == 1) return 0.60f;
    if (fontSizeMode == 2) return 0.80f;
    if (fontSizeMode == 3) return 1.00f;
    if (fontSizeMode == 4) return 1.25f;
    if (fontSizeMode == 5) return 1.55f;
    // 0 = Random (0.55x .. 1.55x)
    return 0.55f + (float)(NextRand(seed) % 101U) * 0.01f;
}

static DWORD GetFrameSleepMs(int speedMode, int style)
{
    static const DWORD kRainSleep[5]    = { 110, 80, 55, 35, 18 };
    static const DWORD kClassicSleep[5] = { 160, 120, 85, 55, 30 };
    int idx = ClampInt(speedMode, 0, 4);
    return (style == 0) ? kRainSleep[idx] : kClassicSleep[idx];
}

static float PickFadeFactor(int fadeMode, DWORD &seed)
{
    // Higher fadeFactor = slower darkening = longer glowing trails
    static const float kMinFade[5] = { 0.66f, 0.75f, 0.82f, 0.88f, 0.93f };
    static const float kSpan[5]    = { 0.08f, 0.08f, 0.09f, 0.06f, 0.04f };
    int idx = ClampInt(fadeMode, 0, 4);
    return kMinFade[idx] + (float)(NextRand(seed) % 100U) * 0.01f * kSpan[idx];
}

static int PickSpawnCooldown(int densityMode, DWORD &seed)
{
    // Lower cooldown = more simultaneous falling trails
    static const int kMinWait[5] = { 30, 16, 6,  2, 0 };
    static const int kMaxWait[5] = { 95, 65, 45, 22, 10 };
    int idx = ClampInt(densityMode, 0, 4);
    int span = kMaxWait[idx] - kMinWait[idx] + 1;
    return kMinWait[idx] + (int)(NextRand(seed) % (DWORD)span);
}

static int GetInitialSpawnPct(int densityMode)
{
    static const int kPct[5] = { 14, 24, 38, 58, 82 };
    return kPct[ClampInt(densityMode, 0, 4)];
}

struct GlassTrailGlyph
{
    char ch;
    float y;
    float scale;
    unsigned char baseR;
    unsigned char baseG;
    unsigned char baseB;
    float brightness;
    float fadeFactor;
    bool isHead;
};

struct GlassColumn
{
    float x;
    float scale;
    float rowStep;
    bool active;
    float curY;
    int speedTicks;
    int tickAccum;
    int waitTicks;
    unsigned char r, g, b;
    float fadeFactor;
    std::vector<GlassTrailGlyph> trail;
};

static void InitGlassRain(int W, float screenW, float screenH, float baseCellH, DWORD &seed,
                          std::vector<GlassColumn> &cols)
{
    cols.clear();
    cols.resize((size_t)W);
    float colW = screenW / (float)W;
    int initPct = GetInitialSpawnPct(g_cfg.density);

    for (int c = 0; c < W; ++c)
    {
        GlassColumn &col = cols[c];
        col.scale = PickFontScale(g_cfg.fontSize, seed);
        col.rowStep = baseCellH * col.scale;
        if (col.rowStep < 12.0f) col.rowStep = 12.0f;

        float jitter = ((float)(NextRand(seed) % 100U) * 0.01f - 0.5f) * (colW * 0.45f);
        col.x = colW * (float)c + jitter;
        if (col.x < 0.0f) col.x = 0.0f;
        if (col.x > screenW - 12.0f) col.x = screenW - 12.0f;

        col.active = ((int)(NextRand(seed) % 100U) < initPct);
        col.curY = col.active ? (float)(NextRand(seed) % (DWORD)(screenH * 0.50f + 1.0f)) : 0.0f;
        col.speedTicks = 1 + (int)(NextRand(seed) % 3U);
        col.tickAccum = (int)(NextRand(seed) % (DWORD)col.speedTicks);
        col.waitTicks = col.active ? 0 : PickSpawnCooldown(g_cfg.density, seed);
        col.fadeFactor = PickFadeFactor(g_cfg.fade, seed);
        PickTrailColor(g_cfg.color, seed, col.r, col.g, col.b);
        col.trail.reserve(32);
    }
}

struct Particle
{
    float x, y, vx, vy, scale;
    unsigned char r, g, b;
    char ch;
    int life;
};

static void InitParticles(int count, float screenW, float screenH, DWORD &seed, std::vector<Particle> &pts)
{
    const char *cGlyphs = "*+o.#~*@";
    pts.resize((size_t)count);
    for (size_t i = 0; i < pts.size(); ++i)
    {
        pts[i].x = (float)(NextRand(seed) % (DWORD)screenW);
        pts[i].y = (float)(NextRand(seed) % (DWORD)screenH);
        pts[i].vx = ((int)(NextRand(seed) % 3U) - 1) * 10.0f;
        pts[i].vy = 14.0f + (float)(NextRand(seed) % 14U);
        pts[i].scale = PickFontScale(g_cfg.fontSize, seed);
        PickTrailColor(g_cfg.color, seed, pts[i].r, pts[i].g, pts[i].b);
        pts[i].ch = cGlyphs[NextRand(seed) % 8U];
        pts[i].life = 14 + (int)(NextRand(seed) % 24U);
    }
}

static int GetDefaultColorForStyle(int style)
{
    static const int kDefaults[NUM_STYLES] = {
        0, 5, 0, 21, 1, 3, 2, 0, 8, 19, 1, 1, 6, 0, 0, 2, 0, 0, 3, 2, 19, 19, 18, 0,
        1, 3, 0, 18, 8, 19, 5, 0, 19, 3, 10, 4, 8, 0, 2, 0, 9, 21, 19, 0, 2, 0
    };
    return kDefaults[ClampInt(style, 0, NUM_STYLES - 1)];
}

static const char *kStyleNames[NUM_STYLES] = {
    "Color Rain (Glass Matrix)",
    "Matrix Digital Rain (Classic)",
    "Confetti Bursts",
    "Starfield Warp",
    "Neon Skyline & Phasing Moon",
    "Aurora Borealis Pine Forest",
    "Ocean Sunset (Setting Sun Cycle)",
    "Generative Plasma Art",
    "Digital Clock (Bouncing)",
    "Analog Clock (Live Dial)",
    "AI Pong (Left Stick = Play!)",
    "Space Shooter Demo",
    "Auto-Runner Platformer",
    "Fireworks Show",
    "3D Spinning ASCII Donut",
    "ASCII Fireplace",
    "Bouncing Xbox 360 Logo",
    "3D Hypnotic Vortex Tunnel",
    "Alpine Snow Peaks (360 Pan)",
    "Golden Mountain Lake (360 Pan)",
    "Misty Autumn Lake (360 Pan)",
    "Gold Concept Hypercar",
    "Desert Canyon & Phasing Moon",
    "OutRun 3D Car Racing (L-Stick!)",
    "Cosmic Nebula Cloud",
    "Rotating Spiral Galaxy",
    "3D Space Wormhole",
    "Stargate SG-1 (Milky Way)",
    "Stargate Atlantis (Pegasus)",
    "Legend of Zelda (Triforce)",
    "Conway's Game of Life",
    "Mandelbrot Fractal Zoom",
    "Chladni Figures (Shifting Sands)",
    "Tropical Aquarium",
    "Prank Error & Update Screens",
    "Floating Soap Bubbles",
    "Underwater Rising Bubbles",
    "Rolling Glass Marbles",
    "Retro Lava Lamp (Metaballs)",
    "Shifting Rainbows",
    "Snowflake Generator",
    "Deep Space Voyage",
    "Retro News Reel Ticker",
    "Nyan Cat (Rainbow Trail)",
    "Ocean Sunset (Classic Waves)",
    "Slideshow (Auto-Cycle All)"
};

static const char *kRenderNames[NUM_RENDERS] = {
    "ASCII Text",
    "Pixel Art (Solid Blocks)",
    "Pixel Art (CRT / LED Grid)",
    "Hybrid (Pixel + ASCII)"
};

#include "extra_styles.h"
#include "bonus_styles.h"

static void RunScreensaver()
{
    WaitButtonRelease();
    UINT fw = 88, fh = 28;
    g_con.GetFullScreenGridSize(&fw, &fh);
    const int W = (fw >= 40 && fw <= 160) ? (int)fw : 88;
    const int H = (fh >= 16 && fh <= 64) ? (int)fh : 28;
    UINT bbW = 1280, bbH = 720;
    g_con.GetBackBufferSize(&bbW, &bbH);
    const float screenW = (float)bbW;
    const float screenH = (float)bbH;
    const float baseCellW = screenW / (float)W;
    const float baseCellH = screenH / (float)H;

    DWORD seed = GetTickCount();
    int burst = 0;
    float animTime = 0.0f;
    float shootX = -100.0f, shootY = 0.0f, shootVx = 0.0f, shootVy = 0.0f;
    int shootLife = 0;

    ExtraStylesState exState;
    exState.Init(screenW, screenH, W, H, g_cfg.color, seed);
    BonusStylesState bsState;
    bsState.Init(screenW, screenH, W, H, g_cfg.color, seed);

    int slideIdx = 0;
    DWORD lastSlideTick = GetTickCount();
    char toastText[64] = {0};
    DWORD toastUntil = 0;

    // Style 0: Color Rain (Glass Matrix)
    std::vector<GlassColumn> glassCols;
    InitGlassRain(W, screenW, screenH, baseCellH, seed, glassCols);

    // Style 1: Classic Matrix
    std::vector<int> hy(W, 0), tl(W, 6), sp(W, 1), tk(W, 0);
    std::vector<unsigned char> colR(W, 0x39), colG(W, 0xFF), colB(W, 0x14);
    std::vector<float> colScale(W, 1.0f);
    for (int c = 0; c < W; ++c)
    {
        hy[c] = (int)(NextRand(seed) % (DWORD)H);
        tl[c] = 4 + (int)(NextRand(seed) % 10U);
        sp[c] = 1 + (int)(NextRand(seed) % 2U);
        colScale[c] = PickFontScale(g_cfg.fontSize, seed);
        PickTrailColor(g_cfg.color, seed, colR[c], colG[c], colB[c]);
    }

    // Style 2 & 3: Confetti / Starfield particles
    int pCount = 48 + g_cfg.density * 36;
    std::vector<Particle> pts;
    InitParticles(pCount, screenW, screenH, seed, pts);

    std::vector<ATG::Console::ScreenGlyph> frameGlyphs;
    std::vector<ATG::Console::ScreenGlyph> sortedGlyphs;
    frameGlyphs.reserve(2048);
    sortedGlyphs.reserve(2048);

    WORD prevBtn = 0;
    bool prevLT = false, prevRT = false;
    XINPUT_STATE st;

    for (;;)
    {
        ZeroMemory(&st, sizeof(st));
        SHORT leftStickX = 0, leftStickY = 0;
        if (XInputGetState(0, &st) == ERROR_SUCCESS)
        {
            leftStickX = st.Gamepad.sThumbLX;
            leftStickY = st.Gamepad.sThumbLY;
            WORD btn = st.Gamepad.wButtons;
            WORD prs = btn & ~prevBtn;
            prevBtn = btn;

            bool curLT = (st.Gamepad.bLeftTrigger > 128);
            bool curRT = (st.Gamepad.bRightTrigger > 128);
            bool prsLT = curLT && !prevLT;
            bool prsRT = curRT && !prevRT;
            prevLT = curLT;
            prevRT = curRT;

            if (prs & (XINPUT_GAMEPAD_B | XINPUT_GAMEPAD_BACK | XINPUT_GAMEPAD_START))
            {
                WaitButtonRelease();
                return;
            }
            if (prs & XINPUT_GAMEPAD_A)
            {
                SaveSaverSettings();
                strncpy(toastText, "SETTINGS SAVED", sizeof(toastText) - 1);
                toastUntil = GetTickCount() + 1400U;
            }
            bool needReinit = false;
            if (prs & XINPUT_GAMEPAD_LEFT_SHOULDER)
            {
                g_cfg.style = (g_cfg.style + NUM_STYLES - 1) % NUM_STYLES;
                g_cfg.color = GetDefaultColorForStyle(g_cfg.style == 45 ? slideIdx : g_cfg.style);
                needReinit = true;
                strncpy(toastText, kStyleNames[g_cfg.style], sizeof(toastText) - 1);
                toastUntil = GetTickCount() + 1600U;
            }
            if (prs & XINPUT_GAMEPAD_RIGHT_SHOULDER)
            {
                g_cfg.style = (g_cfg.style + 1) % NUM_STYLES;
                g_cfg.color = GetDefaultColorForStyle(g_cfg.style == 45 ? slideIdx : g_cfg.style);
                needReinit = true;
                strncpy(toastText, kStyleNames[g_cfg.style], sizeof(toastText) - 1);
                toastUntil = GetTickCount() + 1600U;
            }
            if (prs & XINPUT_GAMEPAD_Y)
            {
                g_cfg.color = (g_cfg.color + 1) % NUM_COLORS;
                needReinit = true;
            }
            if (prs & XINPUT_GAMEPAD_X)
            {
                g_cfg.speed = (g_cfg.speed + 1) % NUM_SPEEDS;
            }
            if (prs & XINPUT_GAMEPAD_LEFT_THUMB)
            {
                g_cfg.charset = (g_cfg.charset + 1) % NUM_CHARSETS;
            }
            if (prs & XINPUT_GAMEPAD_RIGHT_THUMB)
            {
                g_cfg.renderMode = (g_cfg.renderMode + 1) % NUM_RENDERS;
                strncpy(toastText, kRenderNames[g_cfg.renderMode], sizeof(toastText) - 1);
                toastUntil = GetTickCount() + 1500U;
            }
            if (prs & XINPUT_GAMEPAD_DPAD_LEFT)
            {
                g_cfg.density = (g_cfg.density + NUM_DENSITY - 1) % NUM_DENSITY;
                needReinit = true;
            }
            if (prs & XINPUT_GAMEPAD_DPAD_RIGHT)
            {
                g_cfg.density = (g_cfg.density + 1) % NUM_DENSITY;
                needReinit = true;
            }
            if (prs & XINPUT_GAMEPAD_DPAD_UP)
            {
                g_cfg.fade = (g_cfg.fade + 1) % NUM_FADES;
            }
            if (prs & XINPUT_GAMEPAD_DPAD_DOWN)
            {
                g_cfg.fade = (g_cfg.fade + NUM_FADES - 1) % NUM_FADES;
            }
            if (prsLT)
            {
                g_cfg.fontSize = (g_cfg.fontSize + NUM_SIZES - 1) % NUM_SIZES;
                needReinit = true;
            }
            if (prsRT)
            {
                g_cfg.fontSize = (g_cfg.fontSize + 1) % NUM_SIZES;
                needReinit = true;
            }

            if (needReinit)
            {
                InitGlassRain(W, screenW, screenH, baseCellH, seed, glassCols);
                for (int c = 0; c < W; ++c)
                {
                    colScale[c] = PickFontScale(g_cfg.fontSize, seed);
                    PickTrailColor(g_cfg.color, seed, colR[c], colG[c], colB[c]);
                }
                InitParticles(48 + g_cfg.density * 36, screenW, screenH, seed, pts);
                exState.Init(screenW, screenH, W, H, g_cfg.color, seed);
                bsState.Init(screenW, screenH, W, H, g_cfg.color, seed);
                lastSlideTick = GetTickCount();
            }
        }

        // Resolve active style (handle Slideshow auto-cycle every 30s)
        int activeStyle = g_cfg.style;
        if (activeStyle == 45)
        {
            if ((GetTickCount() - lastSlideTick) >= 30000U)
            {
                lastSlideTick = GetTickCount();
                slideIdx = (slideIdx + 1) % 45;
                g_cfg.color = GetDefaultColorForStyle(slideIdx);
                InitGlassRain(W, screenW, screenH, baseCellH, seed, glassCols);
                exState.Init(screenW, screenH, W, H, g_cfg.color, seed);
                bsState.Init(screenW, screenH, W, H, g_cfg.color, seed);
                strncpy(toastText, kStyleNames[slideIdx], sizeof(toastText) - 1);
                toastUntil = GetTickCount() + 1800U;
            }
            activeStyle = slideIdx;
        }

        const char *glyphSet = GetCharsetString(g_cfg.charset);
        const DWORD numGlyphs = (DWORD)strlen(glyphSet);
        frameGlyphs.clear();

        if (activeStyle == 0)
        {
            // === STYLE 0: COLOR RAIN (GLASS MATRIX) ===
            for (int c = 0; c < W; ++c)
            {
                GlassColumn &col = glassCols[c];

                // 1. Darken every existing trail glyph smoothly toward black WITHOUT changing its symbol
                for (size_t t = 0; t < col.trail.size(); )
                {
                    GlassTrailGlyph &g = col.trail[t];
                    if (g.isHead)
                    {
                        g.isHead = false;
                        g.brightness = 0.96f;
                    }
                    else
                    {
                        g.brightness *= g.fadeFactor;
                    }
                    if (g.brightness < 0.04f)
                    {
                        col.trail.erase(col.trail.begin() + t);
                        continue;
                    }
                    ++t;
                }

                // 2. Spawn or advance this column's raindrop (each new trail gets its OWN random color & font size!)
                if (!col.active)
                {
                    if (--col.waitTicks <= 0)
                    {
                        col.active = true;
                        col.curY = 0.0f;
                        col.scale = PickFontScale(g_cfg.fontSize, seed);
                        col.rowStep = baseCellH * col.scale;
                        if (col.rowStep < 12.0f) col.rowStep = 12.0f;
                        col.speedTicks = 1 + (int)(NextRand(seed) % 3U);
                        col.tickAccum = 0;
                        col.fadeFactor = PickFadeFactor(g_cfg.fade, seed);
                        // Brand-new random color for this trail (existing fading trail keeps its own baseR/G/B!)
                        PickTrailColor(g_cfg.color, seed, col.r, col.g, col.b);
                    }
                }
                else if (++col.tickAccum >= col.speedTicks)
                {
                    col.tickAccum = 0;
                    if (col.curY < screenH)
                    {
                        GlassTrailGlyph ng;
                        ng.ch = glyphSet[NextRand(seed) % numGlyphs];
                        ng.y = col.curY;
                        ng.scale = col.scale;
                        ng.baseR = col.r;
                        ng.baseG = col.g;
                        ng.baseB = col.b;
                        ng.brightness = 1.0f;
                        ng.fadeFactor = col.fadeFactor;
                        ng.isHead = true;
                        col.trail.push_back(ng);
                    }
                    col.curY += col.rowStep;
                    if (col.curY >= screenH)
                    {
                        col.active = false;
                        col.waitTicks = PickSpawnCooldown(g_cfg.density, seed);
                    }
                }

                // 3. Emit glyphs (almost-white head -> rich color -> smooth fade to black)
                for (size_t t = 0; t < col.trail.size(); ++t)
                {
                    const GlassTrailGlyph &g = col.trail[t];
                    ATG::Console::ScreenGlyph sg;
                    sg.x = col.x;
                    sg.y = g.y;
                    sg.scale = g.scale;
                    sg.color = MakeLitColor(g.baseR, g.baseG, g.baseB, g.brightness, g.isHead);
                    sg.ch = g.ch;
                    frameGlyphs.push_back(sg);
                }
            }
        }
        else if (activeStyle == 1)
        {
            // === STYLE 1: MATRIX DIGITAL RAIN (CLASSIC — WITH FULL 24-BIT FADE & FONT SIZES) ===
            int trailBoost = 3 + g_cfg.fade * 3;
            for (int c = 0; c < W; ++c)
            {
                int len = tl[c] + trailBoost;
                for (int r = 0; r < H; ++r)
                {
                    int d = hy[c] - r;
                    if (d < 0) d += H;
                    if (d < len)
                    {
                        ATG::Console::ScreenGlyph sg;
                        sg.x = baseCellW * (float)c;
                        sg.y = baseCellH * (float)r;
                        sg.scale = colScale[c];
                        if (d == 0)
                        {
                            sg.ch = glyphSet[NextRand(seed) % numGlyphs];
                            sg.color = MakeLitColor(colR[c], colG[c], colB[c], 1.0f, true);
                        }
                        else
                        {
                            float br = 1.0f - ((float)d / (float)len);
                            sg.ch = glyphSet[(DWORD)(c * 7 + r * 13 + hy[c]) % numGlyphs];
                            sg.color = MakeLitColor(colR[c], colG[c], colB[c], br * br, false);
                        }
                        frameGlyphs.push_back(sg);
                    }
                }
                if (++tk[c] >= sp[c])
                {
                    tk[c] = 0;
                    hy[c] = (hy[c] + 1) % H;
                    if (hy[c] == 0)
                    {
                        colScale[c] = PickFontScale(g_cfg.fontSize, seed);
                        PickTrailColor(g_cfg.color, seed, colR[c], colG[c], colB[c]);
                    }
                }
            }
        }
        else if (activeStyle == 2)
        {
            // === STYLE 2: CONFETTI BURSTS ===
            const char *cGlyphs = "*+o.#~*@";
            if (++burst % 10 == 0 && pts.size() >= 8)
            {
                float bx = 80.0f + (float)(NextRand(seed) % (DWORD)(screenW - 160.0f));
                float by = 60.0f + (float)(NextRand(seed) % (DWORD)(screenH - 120.0f));
                float dx[] = { -20, 0, 20, -20, 20, -14, 0, 14 };
                float dy[] = { -16, -18, -16, 0, 0, 16, 18, 16 };
                for (int k = 0; k < 8; ++k)
                {
                    size_t idx = (size_t)((burst + k) % pts.size());
                    pts[idx].x = bx; pts[idx].y = by;
                    pts[idx].vx = dx[k]; pts[idx].vy = dy[k];
                    pts[idx].scale = PickFontScale(g_cfg.fontSize, seed);
                    PickTrailColor(g_cfg.color, seed, pts[idx].r, pts[idx].g, pts[idx].b);
                    pts[idx].ch = cGlyphs[k % 8];
                    pts[idx].life = 14 + g_cfg.fade * 4;
                }
            }
            for (size_t i = 0; i < pts.size(); ++i)
            {
                if (pts[i].y >= 0.0f && pts[i].y < screenH && pts[i].x >= 0.0f && pts[i].x < screenW)
                {
                    float br = (float)pts[i].life / (float)(16 + g_cfg.fade * 4);
                    if (br > 1.0f) br = 1.0f;
                    ATG::Console::ScreenGlyph sg;
                    sg.x = pts[i].x;
                    sg.y = pts[i].y;
                    sg.scale = pts[i].scale;
                    sg.color = MakeLitColor(pts[i].r, pts[i].g, pts[i].b, br, pts[i].life >= 14);
                    sg.ch = pts[i].ch;
                    frameGlyphs.push_back(sg);
                }
                pts[i].x += pts[i].vx;
                pts[i].y += pts[i].vy;
                if (pts[i].x < 0.0f) pts[i].x += screenW;
                if (pts[i].x >= screenW) pts[i].x -= screenW;
                if (--pts[i].life <= 0 || pts[i].y >= screenH || pts[i].y < 0.0f)
                {
                    pts[i].x = (float)(NextRand(seed) % (DWORD)screenW);
                    pts[i].y = 0.0f;
                    pts[i].vx = ((int)(NextRand(seed) % 3U) - 1) * 10.0f;
                    pts[i].vy = 14.0f + (float)(NextRand(seed) % 14U);
                    pts[i].scale = PickFontScale(g_cfg.fontSize, seed);
                    PickTrailColor(g_cfg.color, seed, pts[i].r, pts[i].g, pts[i].b);
                    pts[i].life = 20 + g_cfg.fade * 6;
                }
            }
        }
        else if (activeStyle == 3)
        {
            // === STYLE 3: STARFIELD WARP ===
            float cx = screenW * 0.5f, cy = screenH * 0.5f;
            for (size_t i = 0; i < pts.size(); ++i)
            {
                float dx = pts[i].x - cx, dy = pts[i].y - cy;
                if (fabsf(dx) < 2.0f && fabsf(dy) < 2.0f) dx = 6.0f;
                float dist = sqrtf(dx * dx + dy * dy);
                float mult = 1.06f + (float)g_cfg.speed * 0.03f;
                pts[i].x = cx + dx * mult;
                pts[i].y = cy + dy * mult;
                if (pts[i].x < 0.0f || pts[i].x >= screenW || pts[i].y < 0.0f || pts[i].y >= screenH)
                {
                    pts[i].x = cx + ((float)(NextRand(seed) % 160U) - 80.0f);
                    pts[i].y = cy + ((float)(NextRand(seed) % 90U) - 45.0f);
                    pts[i].scale = PickFontScale(g_cfg.fontSize, seed);
                    PickTrailColor(g_cfg.color, seed, pts[i].r, pts[i].g, pts[i].b);
                }
                float br = dist / (screenW * 0.45f);
                if (br > 1.0f) br = 1.0f;
                if (br < 0.25f) br = 0.25f;
                ATG::Console::ScreenGlyph sg;
                sg.x = pts[i].x;
                sg.y = pts[i].y;
                sg.scale = (g_cfg.fontSize == 0) ? (0.55f + br * 0.95f) : pts[i].scale;
                sg.color = MakeLitColor(pts[i].r, pts[i].g, pts[i].b, br, br > 0.85f);
                sg.ch = (dist > screenW * 0.24f) ? '*' : '.';
                frameGlyphs.push_back(sg);
            }
        }
        else if (activeStyle == 4)
        {
            // === STYLE 4: NEON SKYLINE & MOUNTAINS (SCROLLING PARALLAX LANDSCAPE) ===
            float speedMul = 0.4f + (float)g_cfg.speed * 0.35f;
            animTime += 0.045f * speedMul;

            // 1. Relocating twinkling stars + drifting/phasing moon (anti-burn-in!)
            RenderRelocatingStars(bsState, screenW, screenH * 0.44f, 35 + g_cfg.density * 14, speedMul, seed, frameGlyphs);
            float moonX = fmodf(screenW * 0.72f + animTime * 14.0f, screenW + 160.0f) - 80.0f;
            float moonY = screenH * 0.19f + sinf(animTime * 0.25f) * 32.0f;
            float phaseOff = sinf(animTime * 0.26f) * 5.2f;
            for (int dy = -2; dy <= 2; ++dy)
            {
                for (int dx = -4; dx <= 4; ++dx)
                {
                    float d2 = ((float)dx * dx) / 16.0f + ((float)dy * dy) / 4.5f;
                    if (d2 > 1.0f) continue;
                    float sdx = (float)dx - phaseOff;
                    if ((sdx * sdx) / 14.0f + ((float)dy * dy) / 4.2f < 0.85f) continue;
                    float px = moonX + (float)dx * 13.0f;
                    if (px < 0.0f || px >= screenW) continue;
                    ATG::Console::ScreenGlyph mg;
                    mg.x = px; mg.y = moonY + (float)dy * 19.0f; mg.scale = 0.88f;
                    mg.ch = (d2 < 0.65f) ? '@' : 'O';
                    mg.color = MakeLitColor(225, 235, 255, 0.92f - d2 * 0.2f, d2 < 0.4f);
                    frameGlyphs.push_back(mg);
                }
            }
            // Occasional shooting star
            if (shootLife <= 0 && (NextRand(seed) % 90U) == 0)
            {
                shootX = screenW * 0.15f + (float)(NextRand(seed) % (DWORD)(screenW * 0.65f));
                shootY = screenH * 0.05f + (float)(NextRand(seed) % (DWORD)(screenH * 0.22f));
                shootVx = 18.0f + (float)(NextRand(seed) % 10U);
                shootVy = 5.0f + (float)(NextRand(seed) % 5U);
                shootLife = 16;
            }
            if (shootLife > 0)
            {
                for (int t = 0; t < 6; ++t)
                {
                    float br = 1.0f - (float)t * 0.16f;
                    ATG::Console::ScreenGlyph sg;
                    sg.x = shootX - shootVx * (float)t * 0.6f;
                    sg.y = shootY - shootVy * (float)t * 0.6f;
                    sg.scale = 0.78f;
                    sg.ch = (t == 0) ? '*' : ((t < 3) ? '-' : '.');
                    sg.color = MakeLitColor(190, 240, 255, br, t == 0);
                    frameGlyphs.push_back(sg);
                }
                shootX += shootVx; shootY += shootVy;
                shootLife--;
            }

            // 2. Distant scrolling mountain ridge (mid-back layer, scale 0.82)
            const float horizonY = screenH * 0.68f;
            for (int c = 0; c < W; ++c)
            {
                float worldX = (float)c + animTime * 1.4f;
                float mh = 2.5f + 2.4f * sinf(worldX * 0.09f) + 1.6f * sinf(worldX * 0.23f + 1.2f) + 0.9f * cosf(worldX * 0.41f);
                int peakRows = (int)mh;
                if (peakRows < 1) peakRows = 1;
                for (int r = 0; r < peakRows; ++r)
                {
                    float py = horizonY - (float)(r + 1) * baseCellH * 0.85f;
                    float frac = (float)r / (float)peakRows;
                    unsigned char mr = 55, mg = 45, mb = 115;
                    if (g_cfg.color >= 5) { DWORD ds = 0; PickTrailColor(g_cfg.color, ds, mr, mg, mb); }
                    ATG::Console::ScreenGlyph sg;
                    sg.x = baseCellW * (float)c;
                    sg.y = py;
                    sg.scale = 0.82f;
                    sg.ch = (r == peakRows - 1) ? '^' : ((c % 2 == 0) ? '/' : '\\');
                    sg.color = MakeLitColor(mr, mg, mb, 0.22f + frac * 0.35f, false);
                    frameGlyphs.push_back(sg);
                }
            }

            // 3. Scrolling Neon City Skyline + Water Reflections (mid & foreground layers)
            const int bldStep = 4;
            float cityScroll = animTime * 3.8f;
            int firstBld = (int)floorf(cityScroll / (float)bldStep);
            for (int b = firstBld - 1; b <= firstBld + (W / bldStep) + 2; ++b)
            {
                DWORD bh = (DWORD)(b * 73856093U ^ 0x9E3779B9U);
                int bw = 2 + (int)(bh % 3U); // 2..4 cols wide
                int bHeight = 3 + (int)((bh >> 4) % 9U); // 3..11 rows tall
                float screenCol = (float)(b * bldStep) - cityScroll;

                unsigned char wr, wg, wb;
                DWORD colorSeed = bh ^ 0x12345U;
                PickTrailColor(g_cfg.color, colorSeed, wr, wg, wb);

                for (int bx = 0; bx < bw; ++bx)
                {
                    float px = (screenCol + (float)bx) * baseCellW;
                    if (px < -baseCellW || px >= screenW) continue;

                    // Blinking rooftop beacon on tall towers
                    if (bHeight >= 9 && bx == bw / 2 && ((int)(animTime * 4.0f + (float)b) % 2 == 0))
                    {
                        ATG::Console::ScreenGlyph bg;
                        bg.x = px; bg.y = horizonY - (float)(bHeight + 1) * baseCellH;
                        bg.scale = 0.95f; bg.ch = '*'; bg.color = 0xFFFF2424;
                        frameGlyphs.push_back(bg);
                    }

                    for (int by = 0; by < bHeight; ++by)
                    {
                        float py = horizonY - (float)(by + 1) * baseCellH;
                        DWORD wh = (DWORD)((b * 31 + bx * 17 + by * 13) * 2654435761U);
                        bool lit = ((wh % 100U) < (DWORD)(35 + g_cfg.density * 10));
                        ATG::Console::ScreenGlyph sg;
                        sg.x = px; sg.y = py; sg.scale = 0.96f;
                        if (by == bHeight - 1)
                        {
                            sg.ch = '_';
                            sg.color = MakeLitColor(wr, wg, wb, 0.55f, false);
                        }
                        else if (lit)
                        {
                            sg.ch = ((wh >> 8) % 2 == 0) ? '#' : '=';
                            sg.color = MakeLitColor(wr, wg, wb, 0.85f, ((wh >> 12) % 9 == 0));
                        }
                        else
                        {
                            sg.ch = '|';
                            sg.color = 0xFF181C2C;
                        }
                        frameGlyphs.push_back(sg);
                    }

                    // Shimmering neon water reflection below horizon!
                    int reflRows = (bHeight / 2) + 2;
                    for (int ry = 0; ry < reflRows; ++ry)
                    {
                        float py = horizonY + (float)(ry + 1) * baseCellH * 0.92f;
                        if (py >= screenH - 8.0f) break;
                        float wave = sinf(animTime * 4.5f + (float)ry * 1.3f + (float)b * 0.7f);
                        float br = (1.0f - (float)ry / (float)(reflRows + 1)) * (0.45f + 0.35f * (0.5f + 0.5f * wave));
                        ATG::Console::ScreenGlyph rg;
                        rg.x = px + wave * 6.0f;
                        rg.y = py;
                        rg.scale = 1.24f;
                        rg.ch = (wave > 0.25f) ? '~' : '-';
                        rg.color = MakeLitColor(wr, wg, wb, br, false);
                        frameGlyphs.push_back(rg);
                    }
                }
            }
        }
        else if (activeStyle == 5)
        {
            // === STYLE 5: AURORA BOREALIS OVER PINE FOREST ===
            float speedMul = 0.45f + (float)g_cfg.speed * 0.35f;
            animTime += 0.055f * speedMul;

            // 1. Relocating twinkling stars in upper night sky (anti-burn-in!)
            RenderRelocatingStars(bsState, screenW, screenH * 0.62f, 30 + g_cfg.density * 12, speedMul, seed, frameGlyphs);

            // 2. Flowing Aurora Borealis curtains (mid layer)
            int auroraRows = (int)(H * 0.68f);
            const char *aRamp = " .:-~=|*#";
            for (int c = 0; c < W; c += 1)
            {
                float nx = (float)c / (float)W;
                float curtainBase = 0.28f + 0.16f * sinf(nx * 5.2f + animTime * 0.8f)
                                          + 0.10f * cosf(nx * 11.0f - animTime * 1.3f);
                float curtainH = 0.24f + 0.08f * sinf(nx * 7.5f + animTime * 1.1f);
                for (int r = 1; r < auroraRows; ++r)
                {
                    float ny = (float)r / (float)H;
                    float dist = curtainBase - ny;
                    if (dist < -0.05f || dist > curtainH) continue;
                    float norm = 1.0f - fabsf(dist) / (curtainH + 0.01f);
                    float shimmer = 0.55f + 0.45f * sinf(nx * 18.0f + ny * 9.0f + animTime * 2.4f);
                    float intensity = norm * shimmer;
                    if (intensity < 0.16f) continue;

                    unsigned char ar, ag, ab;
                    if (g_cfg.color == 0)
                    {
                        float hue = fmodf(nx * 360.0f + (1.0f - norm) * 120.0f + animTime * 45.0f, 360.0f);
                        HsvToRgb(hue, 0.95f, 1.0f, ar, ag, ab);
                    }
                    else if (g_cfg.color == 3)
                    {
                        // Classic Northern Lights: emerald green bottom -> cyan mid -> violet/magenta top
                        float hue = 128.0f + (1.0f - norm) * 165.0f + 22.0f * sinf(animTime * 0.5f + nx * 3.0f);
                        HsvToRgb(hue, 0.90f, 1.0f, ar, ag, ab);
                    }
                    else
                    {
                        DWORD cs = (DWORD)(c * 19 + r * 7);
                        PickTrailColor(g_cfg.color, cs, ar, ag, ab);
                    }
                    int rIdx = ClampInt((int)(intensity * 8.0f), 1, 8);
                    ATG::Console::ScreenGlyph sg;
                    sg.x = baseCellW * (float)c;
                    sg.y = baseCellH * (float)r;
                    sg.scale = 0.94f;
                    sg.ch = aRamp[rIdx];
                    sg.color = MakeLitColor(ar, ag, ab, intensity, intensity > 0.90f);
                    frameGlyphs.push_back(sg);
                }
            }

            // 3. Scrolling Pine Forest Silhouette along the bottom (foreground layer)
            float treeScroll = animTime * 2.2f;
            int firstTree = (int)floorf(treeScroll / 3.0f);
            for (int t = firstTree - 1; t <= firstTree + (W / 3) + 2; ++t)
            {
                DWORD th = (DWORD)(t * 48271U ^ 0x55AA55AAU);
                int treeH = 3 + (int)(th % 5U); // 3..7 rows tall
                float px = ((float)(t * 3) - treeScroll) * baseCellW;
                if (px < -30.0f || px >= screenW + 10.0f) continue;
                for (int r = 0; r < treeH; ++r)
                {
                    float py = screenH - (float)(treeH - r) * baseCellH * 0.85f;
                    ATG::Console::ScreenGlyph tg;
                    tg.x = px; tg.y = py; tg.scale = 1.28f;
                    tg.ch = (r == 0) ? '^' : ((r == treeH - 1) ? '|' : 'A');
                    tg.color = (r == 0) ? 0xFF1D4D32 : 0xFF0E2B1C;
                    frameGlyphs.push_back(tg);
                }
            }
        }
        else if (activeStyle == 6)
        {
            // === STYLE 6: ASCII OCEAN SUNSET & WAVES (SETTING/RISING SUN CYCLE + NIGHT STARS) ===
            float speedMul = 0.45f + (float)g_cfg.speed * 0.35f;
            animTime += 0.055f * speedMul;

            const float horizonY = screenH * 0.54f;
            float cycle = sinf(animTime * 0.22f); // +1 = high sunset, 0 = horizon, -1 = below horizon (starry night)
            const float sunCx = screenW * 0.50f + sinf(animTime * 0.11f) * (screenW * 0.22f);
            const float sunCy = horizonY - cycle * 175.0f;
            float sunVis = (cycle + 0.35f) / 1.35f;
            if (sunVis < 0.0f) sunVis = 0.0f; if (sunVis > 1.0f) sunVis = 1.0f;
            const float sunRx = 148.0f;
            const float sunRy = 112.0f;

            // Relocating stars fade in as the sun sets below the horizon!
            if (cycle < 0.15f)
            {
                int starN = (int)((0.15f - cycle) * 42.0f);
                if (starN > 45) starN = 45;
                RenderRelocatingStars(bsState, screenW, horizonY - 24.0f, starN, speedMul, seed, frameGlyphs);
            }

            // 1. Drifting sunset clouds (back layer)
            for (int cl = 0; cl < 5 + g_cfg.density; ++cl)
            {
                DWORD ch = (DWORD)(cl * 2654435761U);
                float cx = fmodf((float)(ch % (DWORD)screenW) + animTime * (12.0f + (float)(cl % 3) * 5.0f), screenW + 160.0f) - 80.0f;
                float cy = screenH * 0.07f + (float)((ch >> 8) % (DWORD)(screenH * 0.28f));
                const char *cloudStr = " .--==--.. ";
                for (int k = 0; cloudStr[k]; ++k)
                {
                    if (cloudStr[k] == ' ') continue;
                    ATG::Console::ScreenGlyph sg;
                    sg.x = cx + (float)k * 13.0f; sg.y = cy; sg.scale = 0.78f;
                    sg.ch = cloudStr[k];
                    sg.color = MakeLitColor(125, 68, 108, 0.35f + 0.65f * sunVis, false);
                    frameGlyphs.push_back(sg);
                }
            }

            // 2. Setting/Rising Striped Retro Sun (mid layer)
            if (sunVis > 0.01f)
            {
                for (int r = 0; r < H; ++r)
                {
                    float py = baseCellH * (float)r;
                    if (py > horizonY) break;
                    for (int c = 0; c < W; ++c)
                    {
                        float px = baseCellW * (float)c;
                        float dx = (px - sunCx) / sunRx;
                        float dy = (py - sunCy) / sunRy;
                        float d2 = dx * dx + dy * dy;
                        if (d2 <= 1.0f)
                        {
                            if (dy > 0.15f && ((r + (int)(animTime * 1.5f)) % 3 == 0)) continue;
                            float t = (dy + 1.0f) * 0.5f;
                            unsigned char sr, sgC, sb;
                            if (g_cfg.color == 0)
                            {
                                float hue = fmodf(t * 180.0f + animTime * 45.0f, 360.0f);
                                HsvToRgb(hue, 0.95f, 1.0f, sr, sgC, sb);
                            }
                            else if (g_cfg.color == 2)
                            {
                                float hue = 52.0f * sunVis - t * 48.0f;
                                HsvToRgb(hue, 0.95f, 1.0f, sr, sgC, sb);
                            }
                            else
                            {
                                DWORD cs = (DWORD)r;
                                PickTrailColor(g_cfg.color, cs, sr, sgC, sb);
                            }
                            ATG::Console::ScreenGlyph sg;
                            sg.x = px; sg.y = py; sg.scale = 1.00f;
                            sg.ch = (d2 < 0.72f) ? '#' : ((d2 < 0.90f) ? '=' : ':');
                            sg.color = MakeLitColor(sr, sgC, sb, (1.0f - t * 0.15f) * sunVis, t < 0.22f && sunVis > 0.6f);
                            frameGlyphs.push_back(sg);
                        }
                    }
                }
            }

            // 3. Rolling perspective ocean waves + dancing sun reflection (foreground layer)
            int startRow = (int)(horizonY / baseCellH);
            for (int r = startRow; r < H; ++r)
            {
                float py = baseCellH * (float)r;
                float depth = (float)(r - startRow + 1) / (float)(H - startRow + 1);
                float glintHalfW = (24.0f + (1.0f - depth) * 120.0f) * sunVis;
                for (int c = 0; c < W; ++c)
                {
                    float px = baseCellW * (float)c;
                    float wave = sinf((float)c * (0.28f - depth * 0.12f) + animTime * (2.0f + depth * 3.0f) + (float)r * 0.9f);
                    float distFromCenter = fabsf(px - sunCx + wave * 18.0f);
                    bool inGlint = (glintHalfW > 4.0f && distFromCenter < glintHalfW);
                    if (!inGlint && ((c + r) % 2 != 0)) continue;

                    unsigned char wr, wg, wb;
                    float br;
                    char ch;
                    if (inGlint)
                    {
                        float gf = 1.0f - (distFromCenter / glintHalfW);
                        if (g_cfg.color == 0)
                            HsvToRgb(fmodf(depth * 180.0f + animTime * 45.0f, 360.0f), 0.92f, 1.0f, wr, wg, wb);
                        else if (g_cfg.color == 2)
                            HsvToRgb(48.0f * sunVis - depth * 32.0f, 0.92f, 1.0f, wr, wg, wb);
                        else
                        {
                            DWORD cs = (DWORD)r;
                            PickTrailColor(g_cfg.color, cs, wr, wg, wb);
                        }
                        br = (0.45f + gf * 0.55f) * sunVis;
                        ch = (gf > 0.7f && wave > 0.3f) ? '*' : ((wave > 0.0f) ? '=' : '~');
                    }
                    else
                    {
                        wr = 18; wg = 70; wb = 175;
                        br = 0.22f + 0.32f * (0.5f + 0.5f * wave) + depth * 0.22f;
                        ch = (wave > 0.25f) ? '~' : '-';
                    }
                    ATG::Console::ScreenGlyph sg;
                    sg.x = px; sg.y = py;
                    sg.scale = 0.92f + depth * 0.42f;
                    sg.ch = ch;
                    sg.color = MakeLitColor(wr, wg, wb, br, inGlint && br > 0.85f);
                    frameGlyphs.push_back(sg);
                }
            }
        }
        else if (activeStyle == 7)
        {
            // === STYLE 7: GENERATIVE 24-BIT PLASMA & KALEIDOSCOPE ART ===
            float speedMul = 0.45f + (float)g_cfg.speed * 0.35f;
            animTime += 0.06f * speedMul;
            const char *pRamp = " .:-=+*#%@";
            int stepC = (g_cfg.density <= 1) ? 2 : 1;
            float sc = (g_cfg.fontSize == 0) ? 1.00f : PickFontScale(g_cfg.fontSize, seed);
            for (int r = 0; r < H; ++r)
            {
                float ny = (float)r / (float)H - 0.5f;
                for (int c = 0; c < W; c += stepC)
                {
                    float nx = (float)c / (float)W - 0.5f;
                    float dist = sqrtf(nx * nx * 2.2f + ny * ny * 2.2f);
                    float v = sinf(nx * 10.0f + animTime)
                            + sinf(ny * 8.0f - animTime * 0.8f)
                            + sinf((nx + ny) * 8.0f + animTime * 0.6f)
                            + sinf(dist * 14.0f - animTime * 1.5f);
                    float norm = (v + 4.0f) * 0.125f; // 0..1
                    if (norm < 0.14f) continue;

                    unsigned char pr, pg, pb;
                    if (g_cfg.color == 0)
                    {
                        float hue = fmodf(norm * 360.0f + animTime * 35.0f, 360.0f);
                        HsvToRgb(hue, 0.92f, 1.0f, pr, pg, pb);
                    }
                    else
                    {
                        DWORD cs = (DWORD)(norm * 255.0f);
                        PickTrailColor(g_cfg.color, cs, pr, pg, pb);
                    }
                    int rIdx = ClampInt((int)(norm * 9.0f), 1, 9);
                    ATG::Console::ScreenGlyph sg;
                    sg.x = baseCellW * (float)c;
                    sg.y = baseCellH * (float)r;
                    sg.scale = sc;
                    sg.ch = pRamp[rIdx];
                    sg.color = MakeLitColor(pr, pg, pb, norm, norm > 0.88f);
                    frameGlyphs.push_back(sg);
                }
            }
        }
        else if (activeStyle == 8)
        {
            animTime += 0.05f;
            RenderDigitalClock(exState, screenW, screenH, animTime, g_cfg.color, g_cfg.speed, seed, frameGlyphs);
        }
        else if (activeStyle == 9)
        {
            animTime += 0.05f;
            RenderAnalogClock(exState, screenW, screenH, animTime, g_cfg.color, g_cfg.speed, seed, frameGlyphs);
        }
        else if (activeStyle == 10)
        {
            RenderAiPong(exState, screenW, screenH, g_cfg.color, g_cfg.speed, g_cfg.fade, leftStickY, seed, frameGlyphs);
        }
        else if (activeStyle == 11)
        {
            animTime += 0.04f;
            RenderSpaceShooterDemo(exState, screenW, screenH, animTime, g_cfg.color, g_cfg.speed, g_cfg.density, seed, frameGlyphs);
        }
        else if (activeStyle == 12)
        {
            RenderAutoRunnerDemo(exState, screenW, screenH, g_cfg.color, g_cfg.speed, seed, frameGlyphs);
        }
        else if (activeStyle == 13)
        {
            RenderFireworksShow(exState, screenW, screenH, g_cfg.color, g_cfg.speed, g_cfg.density, g_cfg.fade, seed, frameGlyphs);
        }
        else if (activeStyle == 14)
        {
            animTime += 0.05f;
            RenderSpinningDonut(exState, screenW, screenH, animTime, g_cfg.color, g_cfg.speed, frameGlyphs);
        }
        else if (activeStyle == 15)
        {
            RenderAsciiFireplace(exState, screenW, screenH, g_cfg.color, g_cfg.density, g_cfg.fade, seed, frameGlyphs);
        }
        else if (activeStyle == 16)
        {
            RenderBouncingXboxLogo(exState, screenW, screenH, g_cfg.color, g_cfg.speed, seed, frameGlyphs);
        }
        else if (activeStyle == 17)
        {
            animTime += 0.04f * (0.5f + (float)g_cfg.speed * 0.35f);
            RenderHypnoticTunnel(screenW, screenH, animTime, g_cfg.color, g_cfg.density, frameGlyphs);
        }
        else if (activeStyle >= 18 && activeStyle <= 21)
        {
            animTime += 0.05f * (0.5f + (float)g_cfg.speed * 0.35f);
            RenderAnimatedArtScene(activeStyle - 18, screenW, screenH, animTime, g_cfg.density, seed, frameGlyphs);
        }
        else if (activeStyle == 22)
        {
            animTime += 0.05f * (0.45f + (float)g_cfg.speed * 0.35f);
            RenderDesertCanyon(screenW, screenH, animTime, g_cfg.density, frameGlyphs);
        }
        else if (activeStyle == 23)
        {
            RenderCarRacingSim(exState, screenW, screenH, g_cfg.color, g_cfg.speed, g_cfg.density, leftStickX, seed, frameGlyphs);
        }
        else if (activeStyle == 24) { animTime += 0.05f * (0.45f + (float)g_cfg.speed * 0.35f); RenderNebula(bsState, screenW, screenH, animTime, g_cfg.color, g_cfg.density, seed, frameGlyphs); }
        else if (activeStyle == 25) { animTime += 0.05f * (0.45f + (float)g_cfg.speed * 0.35f); RenderSpiralGalaxy(bsState, screenW, screenH, animTime, g_cfg.color, g_cfg.density, seed, frameGlyphs); }
        else if (activeStyle == 26) { animTime += 0.05f * (0.45f + (float)g_cfg.speed * 0.35f); RenderWormhole(screenW, screenH, animTime, g_cfg.color, g_cfg.density, frameGlyphs); }
        else if (activeStyle == 27) { animTime += 0.05f * (0.45f + (float)g_cfg.speed * 0.35f); RenderStargate(bsState, screenW, screenH, animTime, g_cfg.speed, false, seed, frameGlyphs); }
        else if (activeStyle == 28) { animTime += 0.05f * (0.45f + (float)g_cfg.speed * 0.35f); RenderStargate(bsState, screenW, screenH, animTime, g_cfg.speed, true, seed, frameGlyphs); }
        else if (activeStyle == 29) { animTime += 0.05f * (0.45f + (float)g_cfg.speed * 0.35f); RenderZeldaTriforce(bsState, screenW, screenH, animTime, seed, frameGlyphs); }
        else if (activeStyle == 30) { RenderGameOfLife(bsState, screenW, screenH, g_cfg.color, seed, frameGlyphs); }
        else if (activeStyle == 31) { animTime += 0.05f * (0.45f + (float)g_cfg.speed * 0.35f); RenderMandelbrotZoom(bsState, screenW, screenH, animTime, g_cfg.color, g_cfg.speed, frameGlyphs); }
        else if (activeStyle == 32) { animTime += 0.05f * (0.45f + (float)g_cfg.speed * 0.35f); RenderChladniSands(screenW, screenH, animTime, g_cfg.color, frameGlyphs); }
        else if (activeStyle == 33) { animTime += 0.05f * (0.45f + (float)g_cfg.speed * 0.35f); RenderAquarium(bsState, screenW, screenH, animTime, g_cfg.speed, seed, frameGlyphs); }
        else if (activeStyle == 34) { animTime += 0.05f * (0.45f + (float)g_cfg.speed * 0.35f); RenderPrankScreens(screenW, screenH, animTime, frameGlyphs); }
        else if (activeStyle == 35) { animTime += 0.05f * (0.45f + (float)g_cfg.speed * 0.35f); RenderBubblesScene(bsState, screenW, screenH, animTime, g_cfg.speed, false, seed, frameGlyphs); }
        else if (activeStyle == 36) { animTime += 0.05f * (0.45f + (float)g_cfg.speed * 0.35f); RenderBubblesScene(bsState, screenW, screenH, animTime, g_cfg.speed, true, seed, frameGlyphs); }
        else if (activeStyle == 37) { RenderRollingMarbles(bsState, screenW, screenH, g_cfg.speed, frameGlyphs); }
        else if (activeStyle == 38) { RenderLavaLamp(bsState, screenW, screenH, g_cfg.color, g_cfg.speed, frameGlyphs); }
        else if (activeStyle == 39) { animTime += 0.05f * (0.45f + (float)g_cfg.speed * 0.35f); RenderShiftingRainbows(bsState, screenW, screenH, animTime, seed, frameGlyphs); }
        else if (activeStyle == 40) { RenderSnowflakes(bsState, screenW, screenH, g_cfg.speed, seed, frameGlyphs); }
        else if (activeStyle == 41) { animTime += 0.05f * (0.45f + (float)g_cfg.speed * 0.35f); RenderSpaceVoyage(bsState, screenW, screenH, animTime, g_cfg.speed, seed, frameGlyphs); }
        else if (activeStyle == 42) { animTime += 0.05f * (0.45f + (float)g_cfg.speed * 0.35f); RenderNewsReel(bsState, screenW, screenH, animTime, g_cfg.speed, frameGlyphs); }
        else if (activeStyle == 43) { animTime += 0.05f * (0.45f + (float)g_cfg.speed * 0.35f); RenderNyanCat(bsState, screenW, screenH, animTime, g_cfg.speed, seed, frameGlyphs); }
        else
        {
            // === STYLE 44: OCEAN SUNSET (CLASSIC WAVES — RESTORED ORIGINAL) ===
            float speedMul = 0.45f + (float)g_cfg.speed * 0.35f;
            animTime += 0.055f * speedMul;
            const float horizonY = screenH * 0.54f;
            const float sunCx = screenW * 0.50f;
            const float sunCy = horizonY - 22.0f;
            for (int cl = 0; cl < 5 + g_cfg.density; ++cl)
            {
                DWORD ch = (DWORD)(cl * 2654435761U);
                float cx = fmodf((float)(ch % (DWORD)screenW) + animTime * (12.0f + (float)(cl % 3) * 5.0f), screenW + 160.0f) - 80.0f;
                float cy = screenH * 0.07f + (float)((ch >> 8) % (DWORD)(screenH * 0.28f));
                const char *cloudStr = " .--==--.. ";
                for (int k = 0; cloudStr[k]; ++k)
                {
                    if (cloudStr[k] == ' ') continue;
                    ATG::Console::ScreenGlyph sg = { cx + (float)k * 13.0f, cy, 0.78f, 0xFF6B3A5E, cloudStr[k], 0 };
                    frameGlyphs.push_back(sg);
                }
            }
            for (int r = 0; r < H; ++r)
            {
                float py = baseCellH * (float)r; if (py > horizonY) break;
                for (int c = 0; c < W; ++c)
                {
                    float px = baseCellW * (float)c;
                    float dx = (px - sunCx) / 148.0f, dy = (py - sunCy) / 112.0f, d2 = dx * dx + dy * dy;
                    if (d2 <= 1.0f)
                    {
                        if (dy > 0.15f && ((r + (int)(animTime * 1.5f)) % 3 == 0)) continue;
                        float t = (dy + 1.0f) * 0.5f;
                        unsigned char sr, sgC, sb;
                        if (g_cfg.color == 0) HsvToRgb(fmodf(t * 180.0f + animTime * 45.0f, 360.0f), 0.95f, 1.0f, sr, sgC, sb);
                        else if (g_cfg.color == 2) HsvToRgb(52.0f - t * 62.0f, 0.95f, 1.0f, sr, sgC, sb);
                        else { DWORD cs = (DWORD)r; PickTrailColor(g_cfg.color, cs, sr, sgC, sb); }
                        ATG::Console::ScreenGlyph sg = { px, py, 1.00f, MakeLitColor(sr, sgC, sb, 1.0f - t * 0.15f, t < 0.22f), (d2 < 0.72f) ? '#' : ((d2 < 0.90f) ? '=' : ':'), 0 };
                        frameGlyphs.push_back(sg);
                    }
                }
            }
            int sRow = (int)(horizonY / baseCellH);
            for (int r = sRow; r < H; ++r)
            {
                float py = baseCellH * (float)r, depth = (float)(r - sRow + 1) / (float)(H - sRow + 1);
                float gW = 24.0f + (1.0f - depth) * 120.0f;
                for (int c = 0; c < W; ++c)
                {
                    float px = baseCellW * (float)c, wv = sinf((float)c * (0.28f - depth * 0.12f) + animTime * (2.0f + depth * 3.0f) + (float)r * 0.9f);
                    float dC = fabsf(px - sunCx + wv * 18.0f); bool inG = (dC < gW);
                    if (!inG && ((c + r) % 2 != 0)) continue;
                    unsigned char wr = 24, wg = 90, wb = 195; float br = 0.25f + 0.35f * (0.5f + 0.5f * wv) + depth * 0.25f;
                    char ch = (wv > 0.25f) ? '~' : '-';
                    if (inG)
                    {
                        float gf = 1.0f - (dC / gW);
                        if (g_cfg.color == 0) HsvToRgb(fmodf(depth * 180.0f + animTime * 45.0f, 360.0f), 0.92f, 1.0f, wr, wg, wb);
                        else if (g_cfg.color == 2) HsvToRgb(48.0f - depth * 38.0f, 0.92f, 1.0f, wr, wg, wb);
                        else { DWORD cs = (DWORD)r; PickTrailColor(g_cfg.color, cs, wr, wg, wb); }
                        br = 0.45f + gf * 0.55f;
                        ch = (gf > 0.7f && wv > 0.3f) ? '*' : ((wv > 0.0f) ? '=' : '~');
                    }
                    ATG::Console::ScreenGlyph sg = { px, py, 0.92f + depth * 0.42f, MakeLitColor(wr, wg, wb, br, inG && br > 0.92f), ch, 0 };
                    frameGlyphs.push_back(sg);
                }
            }
        }

        // Depth-layered render: small distant glyphs first, medium next, large foreground last
        for (size_t i = 0; i < frameGlyphs.size(); ++i)
            frameGlyphs[i].isOverlay = 0;
        sortedGlyphs.clear();
        for (size_t i = 0; i < frameGlyphs.size(); ++i)
            if (frameGlyphs[i].scale < 0.88f) sortedGlyphs.push_back(frameGlyphs[i]);
        for (size_t i = 0; i < frameGlyphs.size(); ++i)
            if (frameGlyphs[i].scale >= 0.88f && frameGlyphs[i].scale < 1.22f) sortedGlyphs.push_back(frameGlyphs[i]);
        for (size_t i = 0; i < frameGlyphs.size(); ++i)
            if (frameGlyphs[i].scale >= 1.22f) sortedGlyphs.push_back(frameGlyphs[i]);

        if (toastUntil != 0 && GetTickCount() < toastUntil && toastText[0])
        {
            size_t tStart = sortedGlyphs.size();
            EmitAsciiString(sortedGlyphs, 24.0f, 18.0f, 14.0f, 0.90f, 0xFF39FF14, toastText);
            for (size_t k = tStart; k < sortedGlyphs.size(); ++k)
                sortedGlyphs[k].isOverlay = 1;
        }

        g_con.DisplayScreenGlyphs(sortedGlyphs.empty() ? NULL : &sortedGlyphs.front(), (UINT)sortedGlyphs.size(), g_cfg.renderMode);
        Sleep(GetFrameSleepMs(g_cfg.speed, activeStyle));
    }
}

int main()
{
    InitConsoleWithEmbeddedFont();
    LoadSaverSettings();

    const char *cNames[NUM_COLORS] = {
        "\x8D" "R\x82" "a\x90" "i\x81" "n\x83" "b\x8F" "o\x84" "w \x85" "(Full 360 Spectrum)\x9D",
        "\x83" "Neon Cyber \x85" "(Cyan/Purple/Pink)\x9D",
        "\x8D" "Fire & Ember \x90" "(Red/Orange/Gold)\x9D",
        "\x81" "Ocean Aurora \x8F" "(Green/Aqua/Blue)\x9D",
        "\x85" "Pastel Prism \x83" "(Soft Multi-Color)\x9D",
        "\x81" "Matrix Green\x9D",
        "\x81" "Emerald Green\x9D",
        "\x81" "Acid Lime\x9D",
        "\x83" "Cyber Cyan\x9D",
        "\x83" "Ice Aqua\x9D",
        "\x8F" "Electric Blue\x9D",
        "\x8F" "Deep Cobalt\x9D",
        "\x84" "Indigo Glow\x9D",
        "\x84" "Royal Purple\x9D",
        "\x84" "Ultraviolet\x9D",
        "\x85" "Neon Pink\x9D",
        "\x85" "Hot Magenta\x9D",
        "\x8D" "Crimson Red\x9D",
        "\x82" "Blaze Orange\x9D",
        "\x90" "Solar Gold\x9D",
        "\x82" "Warm Amber\x9D",
        "\x9D" "Pure White\x9D"
    };
    const char *szNames[NUM_SIZES] = {
        "Random (0.55x - 1.55x)", "Tiny (0.60x)", "Small (0.80x)",
        "Normal (1.00x)", "Large (1.25x)", "Huge (1.55x)"
    };
    const char *spNames[NUM_SPEEDS]   = { "Very Slow", "Slow", "Normal", "Fast", "Hyper" };
    const char *dnNames[NUM_DENSITY]  = { "Sparse", "Light", "Normal", "Heavy", "Storm" };
    const char *fdNames[NUM_FADES]    = { "Short (Fast Fade)", "Medium-Short", "Normal", "Long (Slow Fade)", "Ultra Long" };
    const char *csNames[NUM_CHARSETS] = {
        "Full ASCII Mix", "Binary (0 & 1)", "Hexadecimal (0-9 A-F)",
        "Symbols & Punctuation", "Alphanumeric (0-9 A-Z)",
        "Geometric Shapes", "Circuit / Tech Grid", "Stars & Sparkles"
    };
    const char *idNames[NUM_IDLES]    = { "Off", "15 Seconds", "30 Seconds", "1 Minute", "2 Minutes" };
    static const DWORD kIdleMs[NUM_IDLES] = { 0, 15000U, 30000U, 60000U, 120000U };

    const int NUM_MENU_ROWS = 9;
    int selRow = 0;

    WaitButtonRelease();
    WORD prev = 0;
    XINPUT_STATE st;
    DWORD lastInputTick = GetTickCount();
    bool dirty = true;

    for (;;)
    {
        if (dirty)
        {
            const char *rowLabels[NUM_MENU_ROWS] = {
                "Style     ", "Render    ", "Color     ", "Font Size ", "Speed     ",
                "Density   ", "Trail Fade", "Characters", "Auto-Start"
            };
            const char *rowVals[NUM_MENU_ROWS] = {
                kStyleNames[g_cfg.style],
                kRenderNames[g_cfg.renderMode],
                cNames[g_cfg.color],
                szNames[g_cfg.fontSize],
                spNames[g_cfg.speed],
                dnNames[g_cfg.density],
                fdNames[g_cfg.fade],
                csNames[g_cfg.charset],
                idNames[g_cfg.idleMode]
            };

            std::string scr = "\x83" "AsciiScreensaver360\x9D\n";
            scr += "======================================================\n\n";
            for (int r = 0; r < NUM_MENU_ROWS; ++r)
            {
                char line[256];
                if (r == selRow)
                {
                    _snprintf(line, sizeof(line), "  \x81> %s:\x9D  < %s >\n", rowLabels[r], rowVals[r]);
                }
                else
                {
                    _snprintf(line, sizeof(line), "    \x90%s:\x9D    %s\n", rowLabels[r], rowVals[r]);
                }
                scr += line;
            }
            scr += "\n------------------------------------------------------\n";
            scr += "  \x81[A / X]\x9D Start Screensaver   \x90[Up/Down]\x9D Select Row\n";
            scr += "  \x90[Left/Right / LB/RB]\x9D Change Value\n";
            scr += "  \x8F[Y]\x9D Reset Defaults   \x8F[START]\x9D Save   \x8D[B]\x9D Exit\n\n";
            scr += "  While Running:\n";
            scr += "    \x90" "LB/RB\x9D Style | \x90" "R3\x9D ASCII/Pixel | \x90" "Y\x9D Color | \x90" "X\x9D Speed | \x90" "L3\x9D Chars | \x81" "A\x9D Save\n";
            scr += "    \x90" "L/R\x9D Density | \x90" "U/D\x9D Fade | \x90" "LT/RT\x9D Font Size | \x8D" "B\x9D Menu\n";

            g_con.ClearNoRender();
            g_con.Display(scr.c_str());
            dirty = false;
        }

        ZeroMemory(&st, sizeof(st));
        WORD btn = (XInputGetState(0, &st) == ERROR_SUCCESS) ? st.Gamepad.wButtons : 0;
        WORD prs = btn & ~prev;
        prev = btn;

        if (prs != 0) lastInputTick = GetTickCount();

        if (prs & XINPUT_GAMEPAD_DPAD_UP)   { selRow = (selRow + NUM_MENU_ROWS - 1) % NUM_MENU_ROWS; dirty = true; }
        if (prs & XINPUT_GAMEPAD_DPAD_DOWN) { selRow = (selRow + 1) % NUM_MENU_ROWS; dirty = true; }

        int delta = 0;
        if (prs & (XINPUT_GAMEPAD_DPAD_LEFT | XINPUT_GAMEPAD_LEFT_SHOULDER))  delta = -1;
        if (prs & (XINPUT_GAMEPAD_DPAD_RIGHT | XINPUT_GAMEPAD_RIGHT_SHOULDER)) delta = +1;
        if (delta != 0)
        {
            if (selRow == 0)
            {
                g_cfg.style = (g_cfg.style + NUM_STYLES + delta) % NUM_STYLES;
                g_cfg.color = GetDefaultColorForStyle(g_cfg.style);
            }
            if (selRow == 1) g_cfg.renderMode = (g_cfg.renderMode + NUM_RENDERS  + delta) % NUM_RENDERS;
            if (selRow == 2) g_cfg.color      = (g_cfg.color      + NUM_COLORS   + delta) % NUM_COLORS;
            if (selRow == 3) g_cfg.fontSize   = (g_cfg.fontSize   + NUM_SIZES    + delta) % NUM_SIZES;
            if (selRow == 4) g_cfg.speed      = (g_cfg.speed      + NUM_SPEEDS   + delta) % NUM_SPEEDS;
            if (selRow == 5) g_cfg.density    = (g_cfg.density    + NUM_DENSITY  + delta) % NUM_DENSITY;
            if (selRow == 6) g_cfg.fade       = (g_cfg.fade       + NUM_FADES    + delta) % NUM_FADES;
            if (selRow == 7) g_cfg.charset    = (g_cfg.charset    + NUM_CHARSETS + delta) % NUM_CHARSETS;
            if (selRow == 8) g_cfg.idleMode   = (g_cfg.idleMode   + NUM_IDLES    + delta) % NUM_IDLES;
            dirty = true;
        }

        if (prs & XINPUT_GAMEPAD_Y)
        {
            ResetDefaultConfig();
            SaveSaverSettings();
            dirty = true;
        }
        if (prs & XINPUT_GAMEPAD_START)
        {
            SaveSaverSettings();
            dirty = true;
        }
        if (prs & (XINPUT_GAMEPAD_A | XINPUT_GAMEPAD_X))
        {
            SaveSaverSettings();
            RunScreensaver();
            SaveSaverSettings();
            prev = 0;
            lastInputTick = GetTickCount();
            dirty = true;
        }
        if (prs & XINPUT_GAMEPAD_B)
        {
            SaveSaverSettings();
            return 0;
        }

        DWORD idleLimit = kIdleMs[g_cfg.idleMode];
        if (idleLimit > 0 && (GetTickCount() - lastInputTick) >= idleLimit)
        {
            RunScreensaver();
            SaveSaverSettings();
            prev = 0;
            lastInputTick = GetTickCount();
            dirty = true;
        }

        Sleep(40);
    }
}
