// The page in the look of the game's own menus. Nothing of the game's is shipped: the letters are drawn from the font the running game
// has in memory, their places read from its own font file; the windows are plain rectangles measured on the game's (a "dot" = 2 design px).
// Sizes and colours come from the Start menu, the Item Pouch and its help box (2026-12-28).
#define GC(r, g, b, a) MUI_RGBA(r, g, b, a)
#define G_HEAD GC(104, 48, 52, 250)
#define G_BODY GC(38, 21, 19, 226)
#define G_GOLD GC(188, 146, 18, 245)
#define G_TITLE GC(224, 198, 26, 255)
#define G_KEY GC(248, 226, 110, 255)
#define G_LINE GC(66, 64, 64, 255)
#define G_BLACK GC(0, 0, 0, 255)
static const MuiTheme GAME_THEME = {
    "Game", 0, G_BODY, G_BLACK, 0, 0, G_BODY, G_LINE, 0, G_HEAD, G_BLACK, G_TITLE, 0, 0,
    GC(250, 250, 250, 255), GC(150, 142, 140, 255), G_TITLE, 0, 0, GC(20, 10, 10, 120), G_GOLD, G_LINE, GC(20, 10, 10, 80), 0,
    GC(20, 10, 10, 200), G_LINE, G_KEY, 0, 2, G_LINE, G_BLACK, 0, GC(250, 250, 250, 255), GC(0, 0, 0, 150),
    GC(112, 196, 124, 255), GC(226, 96, 84, 255), GC(232, 170, 70, 255), GC(110, 170, 226, 255), -1, -1, -1, 0};

// ---- the game's font: font_festa.gfd (letters sorted by code, 20 bytes each) and its first sheet, where all of Latin is
static struct { float x, y, w, adv; } Gl[96]; static u32 g_glyphs; static unsigned long long g_fid; static u32 g_ftex;
#define G_CELL 24.0f
static void font_read(void) {
    static u32 tried; static u8 b[4096] __attribute__((aligned(4)));
    static const char *const P[] = {"app:/nativeNX/loc/GUI/02_common/font/font_festa.gfd", "app:/nativeNX/eng/GUI/02_common/font/font_festa.gfd", "app:/nativeNX/fre/GUI/02_common/font/font_festa.gfd",
        "app:/nativeNX/ger/GUI/02_common/font/font_festa.gfd", "app:/nativeNX/ita/GUI/02_common/font/font_festa.gfd", "app:/nativeNX/spa/GUI/02_common/font/font_festa.gfd"};
    if (tried) return; tried = 1;
    for (u32 i = 0; i < 6 && !g_glyphs; i++) {
        u32 f; if (_ZN2nn2fs8OpenFileEPNS0_10FileHandleEPKci(&f, P[i], 1)) continue;
        u32 e = _ZN2nn2fs8ReadFileENS0_10FileHandleExPvj(f, 0, b, sizeof b); _ZN2nn2fs9CloseFileENS0_10FileHandleE(f);
        u32 o = 0x49 + r32(b + 0x44); if (e || r32(b) != 0x00444647 || o > 256) continue;
        for (; o + 20 <= sizeof b; o += 20) {
            u32 c = r32(b + o), p = r32(b + o + 4), s = r32(b + o + 8), a = r32(b + o + 12); if (c < 32 || c > 126 || (p & 255)) continue;
            Gl[c - 32].x = (float)(p >> 8 & 0xFFF); Gl[c - 32].y = (float)(p >> 20); Gl[c - 32].w = (float)(s & 0xFFF); Gl[c - 32].adv = (float)(a & 0xFFF); g_glyphs++;
        }
    }
    if (Gl[0].adv < 1) Gl[0].adv = 6;   // (the space)
    forge_log(g_glyphs ? 1 : 2, "[zonepaint] the game's font: %u letters", g_glyphs);
}
static u32 res_find(u32 hash, u32 type) {   // a loaded resource by the hash of its path
    u32 g = U32(T + 0x1839450u, 0), mgr = g > T && g < T + 0x4000000u ? U32(g, 0) : 0;   // (the game's own data sits below ok()'s range)
    if (!ok(mgr)) return 0;
    return ((u32 (*)(u32, u32, u32, u32))U32(U32(mgr, 0), 0x38))(mgr, 0, hash, type);
}
static void font_open(void) {
    static const u32 view[10] = {8, 0, 0, 0, 0, 0, 0x05040302}; font_read(); if (g_fid || !g_glyphs) return;
    // GUI\02_common\font\font_festa_00_HQ: an rTexture has its picture at +0xD0 (then 1/width, 1/height, width, height); the picture its NVNtexture at +0x40
    u32 r = res_find(0xE4914D91u, 0x241F5DEBu), t = ok(r) ? U32(r, 0xD0) : 0, x = ok(t) && U32(t, 0x3C) == t + 0x40 && (U32(t, 0x40) | U32(t, 0x44)) && U32(r, 0xDC) == 1024 ? t + 0x40 : 0;
    if (!x) { static u32 n; if (n++ < 3) forge_log(2, "[zonepaint] the game's letters were not found (%08X), plain ones instead", r); return; }
    g_fid = forge_graphics_registerTexture(x, (u32)view); g_ftex = x;
}
static void font_close(void) { if (g_fid) forge_graphics_unregisterTexture(g_fid); g_fid = 0; }
#define G_SIZE 1.36f   /* a letter cell for mhui's text sizes, so its layouts fit */
static int g_text(float x, float y, float px, u32 c, const char *s, const char *e) {
    if (!g_fid) return 0;
    float k = px * G_SIZE / G_CELL; y -= px * 0.17f; x = (float)(int)(x + 0.5f); y = (float)(int)(y + 0.5f); u32 n = 0;
    for (const char *p = s; p < e; p++) if (*p > 32 && *p < 127) n++;
    if (!n) return 1;
    MuiTexRef r = {0, 0, g_fid}; ImDrawList_PushTexture(g_mui_dl, r); ImDrawList_PrimReserve(g_mui_dl, (int)n * 6, (int)n * 4);
    for (; s < e; s++) {
        u32 i = (u32)(u8)*s - 32; if (i > 94) { x += 6 * k; continue; }
        if (i) {
            float u0 = Gl[i].x / 1024, v0 = Gl[i].y / 1024, u1 = u0 + Gl[i].w / 1024, v1 = v0 + G_CELL / 1024, x1 = x + Gl[i].w * k, y1 = y + G_CELL * k;
            V2 a = {x, y}, b = {x1, y}, d = {x1, y1}, f = {x, y1}, ua = {u0, v0}, ub = {u1, v0}, ud = {u1, v1}, uf_ = {u0, v1};
            ImDrawList_PrimQuadUV(g_mui_dl, a, b, d, f, ua, ub, ud, uf_, c);   // (one call: each one costs about 2 us)
        }
        x += Gl[i].adv * k;
    }
    ImDrawList_PopTexture(g_mui_dl); return 1;
}
static float g_text_w(float px, const char *s, const char *e) {
    if (!g_fid) return -1;
    float w = 0; for (; s < e; s++) { u32 i = (u32)(u8)*s - 32; w += i > 94 ? 6 : Gl[i].adv; } return w * px * G_SIZE / G_CELL;
}

// ---- windows
static void g_box(float x, float y, float w, float h, u32 c) { mui_fill(mui_r(x, y, w, h), c, 0); }
static void g_corner(float x, float y, int fx, int fy, u32 c) {   // the key ornament, 5 x 5 dots with a black edge; fx / fy: mirrored
    static const u8 K[5] = {0x1F, 0x01, 0x1D, 0x11, 0x1F};
    g_box(x - 2, y, 14, 10, G_BLACK); g_box(x, y - 2, 10, 14, G_BLACK);
    for (int j = 0; j < 5; j++) for (int i = 0, n; i < 5; i += n + 1) {   // (dots side by side in one)
        for (n = 0; i + n < 5 && K[fy ? 4 - j : j] >> (fx ? 4 - i - n : i + n) & 1; n++) {}
        if (n) g_box(x + 2 * (float)i, y + 2 * (float)j, 2 * (float)n, 2, c);
    }
}
static float g_window(MuiRect r, const char *title) {   // returns the y under the title bar
    g_box(r.x + 4, r.y + 8, r.w - 8, r.h - 16, G_BODY); g_box(r.x, r.y, 4, r.h, G_BLACK); g_box(r.x + r.w - 4, r.y, 4, r.h, G_BLACK);
    const u32 red = GC(180, 36, 32, 255), gr = GC(84, 146, 18, 255); float b = r.y + r.h;
    g_box(r.x, r.y, r.w, 2, G_BLACK); g_box(r.x, r.y + 2, r.w, 4, red); g_box(r.x, r.y + 6, r.w, 2, gr);
    g_box(r.x, b - 2, r.w, 2, G_BLACK); g_box(r.x, b - 6, r.w, 4, red); g_box(r.x, b - 8, r.w, 2, gr);
    if (title) { g_box(r.x + 4, r.y + 10, r.w - 8, 34, G_HEAD); g_box(r.x + 4, r.y + 44, r.w - 8, 2, G_LINE); mui_text(r.x + 12, r.y + 18, 17, G_TITLE, MUI_LEFT, title); }
    g_corner(r.x - 4, r.y - 2, 0, 0, G_KEY); g_corner(r.x + r.w - 6, r.y - 2, 1, 0, G_KEY); g_corner(r.x - 4, b - 8, 0, 1, G_KEY); g_corner(r.x + r.w - 6, b - 8, 1, 1, G_KEY);
    return r.y + 46;
}
static float g_head(float x, float y, float w, const char *s) { g_box(x, y, w, 26, G_HEAD); g_box(x, y - 2, w, 2, G_LINE); g_box(x, y + 26, w, 2, G_LINE); mui_text(x + 8, y + 5, 15, G_TITLE, MUI_LEFT, s); return y + 34; }
static void g_tag(MuiRect r) {   // the black strip behind the button names
    const u32 br = GC(120, 88, 62, 255); mui_fill(r, G_BLACK, 0);
    for (int i = 0; i < 4; i++) { float x = i & 1 ? r.x + r.w - 2 : r.x, y = i & 2 ? r.y + r.h - 2 : r.y; g_box(i & 1 ? x - 6 : x, y, 8, 2, br); g_box(x, i & 2 ? y - 6 : y, 2, 8, br); }
}

// ---- button symbols: mhui's shapes, own ones for the two small middle buttons, key caps when keyboard and mouse were used last
static u32 g_kb; static int g_wheel;
static const char *key_cap(int g) {
    static const char *const K[MUI_BTN_N] = {"Click", "Bksp", "F", "R", "Ctrl C", "X", "Q", "E", "Wheel", "Wheel", "V", "C"};
    return !g_kb ? 0 : g < MUI_BTN_N ? K[g] : g == MUI_GLYPH_LSTICK ? "Mouse" : g == MUI_GLYPH_RSTICK ? "Right drag" : 0;
}
static float key_w(float h, int g) {
    const char *k = key_cap(g); if (k) { float w = mui_text_w(h * 0.58f, k) + h * 0.55f; return w < h ? h : w; }
    return g == MUI_BTN_PLUS || g == MUI_BTN_MINUS ? h : mui_glyph_w(h, g);
}
static float key(float x, float y, float h, int g) {
    const u32 bg = GC(20, 20, 22, 255), rim = GC(225, 225, 225, 255); const char *k = key_cap(g); float w = key_w(h, g), cx = x + w * 0.5f, cy = y + h * 0.5f, t = MS(1.6f);
    if (k) {
        be_rect_filled(MX(x), MY(y + 1), MX(x + w), MY(y + h - 1), bg, MS(4)); be_rect(MX(x), MY(y + 1), MX(x + w), MY(y + h - 1), rim, MS(4), MS(1.2f));
        mui_text(cx, cy - h * 0.33f, h * 0.58f, rim, MUI_CENTRE, k); return w;
    }
    if (g != MUI_BTN_PLUS && g != MUI_BTN_MINUS) return mui_glyph(x, y, h, g);
    be_circle_filled(MX(cx), MY(cy), MS(h * 0.5f), bg); be_circle(MX(cx), MY(cy), MS(h * 0.5f), rim, MS(1.2f)); float a = h * 0.22f;
    if (g_mui_glyphs == MUI_GLYPH_SWITCH) {
        be_line(MX(cx - a), MY(cy), MX(cx + a), MY(cy), rim, MS(2)); if (g == MUI_BTN_PLUS) be_line(MX(cx), MY(cy - a), MX(cx), MY(cy + a), rim, MS(2));
    } else if (g == MUI_BTN_PLUS) for (int i = -1; i < 2; i++) be_line(MX(cx - a), MY(cy + (float)i * h * 0.16f), MX(cx + a), MY(cy + (float)i * h * 0.16f), rim, t);   // Options / Menu: three lines
    else if (g_mui_glyphs == MUI_GLYPH_XBOX) {   // View: two windows
        be_rect(MX(cx - a), MY(cy - a), MX(cx + a * 0.4f), MY(cy + a * 0.4f), rim, 0, MS(1.3f)); be_rect_filled(MX(cx - a * 0.4f), MY(cy - a * 0.4f), MX(cx + a), MY(cy + a), bg, 0); be_rect(MX(cx - a * 0.4f), MY(cy - a * 0.4f), MX(cx + a), MY(cy + a), rim, 0, MS(1.3f));
    } else {   // Create: three rays
        be_line(MX(cx), MY(cy + a * 0.6f), MX(cx), MY(cy - a), rim, t);
        be_line(MX(cx - a * 0.7f), MY(cy + a * 0.6f), MX(cx - a * 1.3f), MY(cy - a * 0.7f), rim, t); be_line(MX(cx + a * 0.7f), MY(cy + a * 0.6f), MX(cx + a * 1.3f), MY(cy - a * 0.7f), rim, t);
    }
    return w;
}
