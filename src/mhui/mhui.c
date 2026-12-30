// mhui implementation. #include this file once per plugin (see mhui.h). Build for the game: as is. Build on a PC for
// screenshots: -DMUI_HOST and link host/mui_host.c (records draw calls; host/render.py turns them into a PNG).
// A plugin that includes mhui must not declare the ImGui / Forge functions below itself (mhui declares them).
#include "mhui.h"

typedef struct { float x, y; } MuiV2;

// ============================================================================ backend
#ifndef MUI_HOST
typedef struct { mu32 target, detour, original, ctx, ctxcell; mu8 has_ctx, pad[3]; } MuiHook;
extern MuiHook forge_hook_create(void *target, void *detour, void **original);
extern mu32 forge_mem_getMainTextAddr(void);
extern void forge_log(int level, const char *fmt, ...);
extern mu8 forge_input_isDown(mu32 bit);
extern mu8 forge_input_isPressed(mu32 bit);
extern mu8 forge_input_isKeyDown(mu32 sc);
extern mu8 forge_input_isKeyPressed(mu32 sc);
extern void forge_input_getStickL(float *x, float *y);
extern void forge_input_getStickR(float *x, float *y);
extern void forge_input_setMouseFree(mu8 free_);
extern void *igGetForegroundDrawList_Nil(void);
extern mu32 igGetMainViewport(void);
extern float igGetFontSize(void);
extern void *igGetFont(void);
extern void igCalcTextSize(MuiV2 *out, const char *s, const char *e, int hide, float wrap);
extern void ImDrawList_AddRectFilled(void *dl, MuiV2 a, MuiV2 b, mu32 col, float rounding, int flags);
// ImGui 1.92.8 (the recomp 0.18.0's overlay) swapped AddRect's last two arguments: thickness before flags. The old order
// puts the thickness float into flags; scaled thicknesses (e.g. 1.8) have low bits set and trip ImGui's assert (a crash).
extern void ImDrawList_AddRect(void *dl, MuiV2 a, MuiV2 b, mu32 col, float rounding, float th, int flags);
extern void ImDrawList_AddLine(void *dl, MuiV2 a, MuiV2 b, mu32 col, float th);
extern void ImDrawList_AddCircleFilled(void *dl, MuiV2 c, float r, mu32 col, int segs);
extern void ImDrawList_AddCircle(void *dl, MuiV2 c, float r, mu32 col, int segs, float th);
extern void ImDrawList_AddTriangleFilled(void *dl, MuiV2 a, MuiV2 b, MuiV2 c, mu32 col);
extern void ImDrawList_AddText_FontPtr(void *dl, void *font, float size, MuiV2 pos, mu32 col, const char *s, const char *e, float wrap, void *clip);
extern void ImDrawList_PushClipRect(void *dl, MuiV2 a, MuiV2 b, mu8 intersect);
extern void ImDrawList_PopClipRect(void *dl);
typedef struct { mu32 tex, pad; unsigned long long id; } MuiTexRef;   // 8-byte aligned (a u64): passed in r2-r3 + stack
extern void ImDrawList_AddImage(void *dl, MuiTexRef t, MuiV2 p0, MuiV2 p1, MuiV2 uv0, MuiV2 uv1, mu32 col);
extern mu32 ImTextureData_ImTextureData(void);
extern void ImTextureData_Create(mu32 t, int fmt, int w, int h);
extern mu32 ImTextureData_GetPixels(mu32 t);
extern void igRegisterUserTexture(mu32 t);
extern mu32 _ZN2nn2fs8OpenFileEPNS0_10FileHandleEPKci(mu32 *handle, const char *path, int mode);
extern mu32 _ZN2nn2fs8ReadFileENS0_10FileHandleExPvj(mu32 handle, long long offset, void *buf, mu32 size);
extern void _ZN2nn2fs9CloseFileENS0_10FileHandleE(mu32 handle);
static void *g_mui_dl;
#define MUI_V(x, y) ((MuiV2){(x), (y)})
static void be_rect_filled(float x0, float y0, float x1, float y1, mu32 c, float rd) { ImDrawList_AddRectFilled(g_mui_dl, MUI_V(x0, y0), MUI_V(x1, y1), c, rd, 0); }
static void be_rect(float x0, float y0, float x1, float y1, mu32 c, float rd, float th) { ImDrawList_AddRect(g_mui_dl, MUI_V(x0, y0), MUI_V(x1, y1), c, rd, th, 0); }
static void be_line(float x0, float y0, float x1, float y1, mu32 c, float th) { ImDrawList_AddLine(g_mui_dl, MUI_V(x0, y0), MUI_V(x1, y1), c, th); }
static void be_circle_filled(float x, float y, float r, mu32 c) { ImDrawList_AddCircleFilled(g_mui_dl, MUI_V(x, y), r, c, 24); }
static void be_circle(float x, float y, float r, mu32 c, float th) { ImDrawList_AddCircle(g_mui_dl, MUI_V(x, y), r, c, 24, th); }
static void be_tri(float ax, float ay, float bx, float by, float cx, float cy, mu32 c) { ImDrawList_AddTriangleFilled(g_mui_dl, MUI_V(ax, ay), MUI_V(bx, by), MUI_V(cx, cy), c); }
#ifdef MUI_OWN_TEXT   // the plugin draws the letters itself; 0 / below 0 = not now, ImGui's font
static int g_text(float x, float y, float px, mu32 c, const char *s, const char *e); static float g_text_w(float px, const char *s, const char *e);
#else
#define g_text(...) 0
#define g_text_w(...) -1
#endif
static void be_text(float x, float y, float px, mu32 c, const char *s, const char *e) { if (g_text(x, y, px, c, s, e)) return; ImDrawList_AddText_FontPtr(g_mui_dl, igGetFont(), px, MUI_V(x, y), c, s, e, 0, 0); }
static float be_text_w(float px, const char *s, const char *e) { float own = g_text_w(px, s, e); if (own >= 0) return own; MuiV2 v = {0, 0}; float fs = igGetFontSize(); igCalcTextSize(&v, s, e, 0, -1.0f); return fs > 0 ? v.x * px / fs : 0; }
static void be_clip_push(float x0, float y0, float x1, float y1) { ImDrawList_PushClipRect(g_mui_dl, MUI_V(x0, y0), MUI_V(x1, y1), 1); }
static void be_clip_pop(void) { ImDrawList_PopClipRect(g_mui_dl); }
static mu32 g_mui_tex;   // the atlas texture, when loaded and old enough to draw with
static void be_image(float x0, float y0, float x1, float y1, float u0, float v0, float u1, float v1, mu32 c) {
    MuiTexRef r = {g_mui_tex, 0, 0}; ImDrawList_AddImage(g_mui_dl, r, MUI_V(x0, y0), MUI_V(x1, y1), MUI_V(u0, v0), MUI_V(u1, v1), c);
}
#else
#include "host/mui_host.h"
static mu32 g_mui_tex;
#endif

// ============================================================================ state
static float g_mui_k = 1, g_mui_ox, g_mui_oy, g_mui_W = MUI_DW, g_mui_H = MUI_DH;
static MuiInput g_mui_in;
static const MuiTheme *g_mui_th;
static int g_mui_glyphs = MUI_GLYPH_PS;
static int g_mui_open, g_mui_block_on;
static float g_mui_rep_x, g_mui_rep_y; static int g_mui_rep_dx, g_mui_rep_dy;
#define MUI_REP_FIRST 0.32f
#define MUI_REP_NEXT  0.055f

#define MX(x) (g_mui_ox + (x) * g_mui_k)
#define MY(y) (g_mui_oy + (y) * g_mui_k)
#define MS(v) ((v) * g_mui_k)

static int mui_strlen(const char *s) { int n = 0; while (s && s[n]) n++; return n; }
// small int -> text into buf (no libc); returns buf
static char *mui_itoa(char *buf, int v) {
    char t[12]; int n = 0, neg = v < 0; unsigned u = neg ? (unsigned)-v : (unsigned)v;
    do { t[n++] = (char)('0' + u % 10); u /= 10; } while (u);
    int o = 0; if (neg) buf[o++] = '-';
    while (n) buf[o++] = t[--n];
    buf[o] = 0; return buf;
}
// concatenate up to 4 strings into buf (cap bytes)
static char *mui_cat(char *buf, int cap, const char *a, const char *b, const char *c, const char *d) {
    const char *p[4] = {a, b, c, d}; int o = 0;
    for (int i = 0; i < 4; i++) for (const char *s = p[i]; s && *s && o < cap - 1; s++) buf[o++] = *s;
    buf[o] = 0; return buf;
}

// ============================================================================ themes
// Slate: a modern dark look (Rise/World-like menus): translucent charcoal panels, thin gold accents.
static const MuiTheme MUI_THEME_SLATE = {
    "Slate",
    MUI_RGBA(6, 8, 12, 140),
    MUI_RGBA(18, 22, 29, 238), MUI_RGBA(64, 74, 90, 255), MUI_RGBA(201, 164, 92, 255), 6,
    MUI_RGBA(26, 31, 40, 230), MUI_RGBA(52, 60, 74, 255), 4,
    MUI_RGBA(30, 36, 46, 255), MUI_RGBA(70, 80, 96, 255), MUI_RGBA(236, 226, 204, 255), MUI_RGBA(201, 164, 92, 255), 3,
    MUI_RGBA(226, 230, 236, 255), MUI_RGBA(138, 148, 162, 255), MUI_RGBA(234, 198, 122, 255), MUI_RGBA(0, 0, 0, 170), 0,
    MUI_RGBA(34, 40, 51, 235), MUI_RGBA(54, 64, 82, 255), MUI_RGBA(60, 70, 86, 255), MUI_RGBA(28, 32, 40, 200), 4,
    MUI_RGBA(12, 15, 20, 255), MUI_RGBA(58, 66, 80, 255),
    MUI_RGBA(234, 198, 122, 255), MUI_RGBA(255, 236, 190, 180), 2.0f,
    MUI_RGBA(60, 68, 82, 255),
    MUI_RGBA(12, 15, 20, 255), MUI_RGBA(10, 12, 16, 200), MUI_RGBA(214, 218, 226, 255),
    MUI_RGBA(0, 0, 0, 150),
    MUI_RGBA(112, 196, 124, 255), MUI_RGBA(226, 96, 84, 255), MUI_RGBA(232, 170, 70, 255), MUI_RGBA(110, 170, 226, 255),
    -1, -1, -1, 0
};
// Parchment: the Wardrobe's throwback look (the game's own parchment and wood when an atlas is loaded, else flat).
static const MuiTheme MUI_THEME_PARCHMENT = {
    "Parchment",
    0,
    MUI_RGBA(240, 228, 200, 255), MUI_RGBA(60, 42, 28, 255), MUI_RGBA(160, 128, 84, 255), 2,
    MUI_RGBA(226, 210, 176, 235), MUI_RGBA(160, 128, 84, 255), 3,
    MUI_RGBA(122, 86, 52, 255), MUI_RGBA(40, 24, 10, 255), MUI_RGBA(250, 238, 205, 255), MUI_RGBA(245, 190, 40, 255), 3,
    MUI_RGBA(58, 36, 18, 255), MUI_RGBA(120, 90, 55, 255), MUI_RGBA(150, 40, 20, 255), MUI_RGBA(250, 240, 215, 160), 1,
    MUI_RGBA(226, 206, 168, 255), MUI_RGBA(232, 190, 90, 255), MUI_RGBA(120, 90, 55, 255), MUI_RGBA(205, 190, 160, 200), 5,
    MUI_RGBA(70, 48, 30, 255), MUI_RGBA(40, 24, 10, 255),
    MUI_RGBA(155, 50, 20, 255), MUI_RGBA(245, 190, 40, 255), 2.5f,
    MUI_RGBA(160, 128, 84, 255),
    MUI_RGBA(90, 70, 50, 255), MUI_RGBA(40, 24, 10, 220), MUI_RGBA(250, 238, 205, 255),
    MUI_RGBA(40, 24, 10, 120),
    MUI_RGBA(46, 120, 40, 255), MUI_RGBA(170, 40, 30, 255), MUI_RGBA(200, 120, 20, 255), MUI_RGBA(40, 90, 170, 255),
    -1, -1, -1, 0
};
static void mui_set_theme(const MuiTheme *t) { g_mui_th = t; }
static void mui_set_glyphs(int style) { g_mui_glyphs = style; }

// ============================================================================ optional texture atlas
// File: 'TMUI', u16 w, h, n, n x {x, y, w, h u16}, padding to 4, RGBA8 pixels.
#define MUI_SPR_MAX 64
static mu16 g_mui_spr[MUI_SPR_MAX][4]; static int g_mui_nspr; static mu32 g_mui_tw, g_mui_tht;
#ifndef MUI_HOST
static mu32 g_mui_tex_made, g_mui_tex_age; static int g_mui_tex_tried;
static const char *g_mui_atlas_path;
static void mui_atlas_load(const char *path) { g_mui_atlas_path = path; }   // made inside the next ImGui frame
static void mui_atlas_tick(void) {   // (frame): make the texture once; draw with it from 3 frames later (same-frame use crashed)
    if (g_mui_tex_made && !g_mui_tex && ++g_mui_tex_age >= 3) g_mui_tex = g_mui_tex_made;
    if (!g_mui_atlas_path || g_mui_tex_tried) return;
    g_mui_tex_tried = 1;
    mu32 h = 0; mu8 hd[8 + 8 * MUI_SPR_MAX + 4];
    if (_ZN2nn2fs8OpenFileEPNS0_10FileHandleEPKci(&h, g_mui_atlas_path, 1)) { forge_log(2, "[mhui] atlas %s not opened: flat look", g_mui_atlas_path); return; }
    if (_ZN2nn2fs8ReadFileENS0_10FileHandleExPvj(h, 0, hd, 10) || hd[0] != 'T' || hd[1] != 'M') { _ZN2nn2fs9CloseFileENS0_10FileHandleE(h); return; }
    g_mui_tw = *(mu16 *)(hd + 4); g_mui_tht = *(mu16 *)(hd + 6); int n = *(mu16 *)(hd + 8);
    if (n > MUI_SPR_MAX) n = MUI_SPR_MAX;
    mu32 hdr = 10 + 8 * (mu32)n; hdr += (4 - hdr % 4) % 4;
    if (_ZN2nn2fs8ReadFileENS0_10FileHandleExPvj(h, 10, hd + 10, 8 * (mu32)n)) { _ZN2nn2fs9CloseFileENS0_10FileHandleE(h); return; }
    for (int i = 0; i < n; i++) for (int k = 0; k < 4; k++) g_mui_spr[i][k] = *(mu16 *)(hd + 10 + 8 * i + 2 * k);
    mu32 t = ImTextureData_ImTextureData();
    if (!t) { _ZN2nn2fs9CloseFileENS0_10FileHandleE(h); return; }
    ImTextureData_Create(t, 0, (int)g_mui_tw, (int)g_mui_tht);
    mu32 px = ImTextureData_GetPixels(t);
    if (!px || _ZN2nn2fs8ReadFileENS0_10FileHandleExPvj(h, hdr, (void *)px, g_mui_tw * g_mui_tht * 4)) { _ZN2nn2fs9CloseFileENS0_10FileHandleE(h); return; }
    _ZN2nn2fs9CloseFileENS0_10FileHandleE(h);
    igRegisterUserTexture(t);
    g_mui_tex_made = t; g_mui_nspr = n;
    forge_log(1, "[mhui] atlas %ux%u, %d sprites", g_mui_tw, g_mui_tht, n);
}
#else
static void mui_atlas_tick(void) {}
#endif
static int mui_has_spr(int id) { return g_mui_tex && id >= 0 && id < g_mui_nspr; }
// a sprite tiled over a box at its own aspect (tile = design px per sprite width); edge tiles cut, 1 px overlap
static void mui_spr_tile(int id, MuiRect r, float tile, mu32 col) {
    if (!mui_has_spr(id)) return;
    float sw = g_mui_spr[id][2], sh = g_mui_spr[id][3];
    float tw = MS(tile), th = tw * sh / sw, x0 = MX(r.x), y0 = MY(r.y), x1 = MX(r.x + r.w), y1 = MY(r.y + r.h);
    float u0 = g_mui_spr[id][0] / (float)g_mui_tw, v0 = g_mui_spr[id][1] / (float)g_mui_tht, us = sw / g_mui_tw, vs = sh / g_mui_tht;
    float hu = 0.5f / g_mui_tw, hv = 0.5f / g_mui_tht;
    for (float y = y0; y < y1 - 0.5f; y += th)
        for (float x = x0; x < x1 - 0.5f; x += tw) {
            float w = x + tw > x1 ? x1 - x : tw, h = y + th > y1 ? y1 - y : th;
            float ox = x + w < x1 - 0.5f ? 1.0f : 0, oy = y + h < y1 - 0.5f ? 1.0f : 0;
            be_image(x, y, x + w + ox, y + h + oy, u0 + hu, v0 + hv, u0 + us * w / tw - hu, v0 + vs * h / th - hv, col);
        }
}
static void mui_spr(int id, MuiRect r, mu32 col) {
    if (!mui_has_spr(id)) return;
    float u0 = g_mui_spr[id][0] / (float)g_mui_tw, v0 = g_mui_spr[id][1] / (float)g_mui_tht;
    float u1 = (g_mui_spr[id][0] + g_mui_spr[id][2]) / (float)g_mui_tw, v1 = (g_mui_spr[id][1] + g_mui_spr[id][3]) / (float)g_mui_tht;
    be_image(MX(r.x), MY(r.y), MX(r.x + r.w), MY(r.y + r.h), u0, v0, u1, v1, col);
}

// ============================================================================ input
#ifndef MUI_HOST
// Forge's bits (Nintendo order) and keyboard scancodes
#define MUI_FB_A 0
#define MUI_FB_B 1
#define MUI_FB_X 2
#define MUI_FB_Y 3
#define MUI_FB_LS 4
#define MUI_FB_RS 5
#define MUI_FB_L 6
#define MUI_FB_R 7
#define MUI_FB_ZL 8
#define MUI_FB_ZR 9
#define MUI_FB_PLUS 10
#define MUI_FB_MINUS 11
#define MUI_FB_LEFT 12
#define MUI_FB_UP 13
#define MUI_FB_RIGHT 14
#define MUI_FB_DOWN 15
#define MUI_FB_SL_LEFT 16
#define MUI_FB_SL_UP 17
#define MUI_FB_SL_RIGHT 18
#define MUI_FB_SL_DOWN 19
#define MUI_SC_ENTER 40
#define MUI_SC_ESC 41
#define MUI_SC_BACKSPACE 42
#define MUI_SC_SPACE 44
#define MUI_SC_RIGHT 79
#define MUI_SC_LEFT 80
#define MUI_SC_DOWN 81
#define MUI_SC_UP 82
#define MUI_SC_PGUP 75
#define MUI_SC_PGDN 78
#define MUI_SC_Q 20
#define MUI_SC_E 8
#define MUI_SC_F 9
#define MUI_SC_R 21
static const mu8 MUI_BTN_BIT[MUI_BTN_N] = {MUI_FB_B, MUI_FB_A, MUI_FB_X, MUI_FB_Y, MUI_FB_LS, MUI_FB_RS, MUI_FB_L, MUI_FB_R, MUI_FB_ZL, MUI_FB_ZR, MUI_FB_PLUS, MUI_FB_MINUS};
static const mu8 MUI_BTN_KEY[MUI_BTN_N] = {MUI_SC_ENTER, MUI_SC_ESC, MUI_SC_F, MUI_SC_R, 0, 0, MUI_SC_Q, MUI_SC_E, MUI_SC_PGUP, MUI_SC_PGDN, 0, 0};
static int mui_axis_step(int want, int *last, float *t, float dt) {   // -1/0/+1 held -> one step, then repeats
    if (!want) { *last = 0; return 0; }
    if (want != *last) { *last = want; *t = MUI_REP_FIRST; return want; }
    *t -= dt; if (*t > 0) return 0;
    *t += MUI_REP_NEXT; if (*t < 0) *t = MUI_REP_NEXT;
    return want;
}
static void mui_input_poll(float dt) {
    MuiInput *in = &g_mui_in;
    float lx = 0, ly = 0; forge_input_getStickL(&lx, &ly);
    int up = forge_input_isDown(MUI_FB_UP) || forge_input_isKeyDown(MUI_SC_UP) || ly > 0.55f;
    int dn = forge_input_isDown(MUI_FB_DOWN) || forge_input_isKeyDown(MUI_SC_DOWN) || ly < -0.55f;
    int lf = forge_input_isDown(MUI_FB_LEFT) || forge_input_isKeyDown(MUI_SC_LEFT) || lx < -0.55f;
    int rt = forge_input_isDown(MUI_FB_RIGHT) || forge_input_isKeyDown(MUI_SC_RIGHT) || lx > 0.55f;
    in->dy = mui_axis_step(up && !dn ? -1 : dn && !up ? 1 : 0, &g_mui_rep_dy, &g_mui_rep_y, dt);
    in->dx = mui_axis_step(lf && !rt ? -1 : rt && !lf ? 1 : 0, &g_mui_rep_dx, &g_mui_rep_x, dt);
    in->any_held = up || dn || lf || rt;
    for (int b = 0; b < MUI_BTN_N; b++) {
        int k = MUI_BTN_KEY[b];
        in->held[b] = forge_input_isDown(MUI_BTN_BIT[b]) || (k && forge_input_isKeyDown((mu32)k)) || (b == MUI_BTN_CANCEL && forge_input_isKeyDown(MUI_SC_BACKSPACE));
        in->pressed[b] = forge_input_isPressed(MUI_BTN_BIT[b]) || (k && forge_input_isKeyPressed((mu32)k)) || (b == MUI_BTN_CANCEL && forge_input_isKeyPressed(MUI_SC_BACKSPACE));
        if (in->held[b]) in->any_held = 1;
    }
    forge_input_getStickR(&in->rx, &in->ry);
}
#else
static void mui_input_poll(float dt) { (void)dt; }   // the host fills g_mui_in itself
#endif

// ============================================================================ blocking the game's input while open
// Proven in the Wardrobe (transmog.c v119): the npad state the game reads (FullKey / Handheld / JoyDual stubs) has its
// buttons and left stick cleared after the read; the button objects the recomp rebuilds from its own actions
// (ManageMenus) are cleared after their update; the town avatar's shortcut word is skipped. Held after closing until
// every button is let go, so the press that closed the screen doesn't reach the game.
// Screens that read sPad words directly (e.g. uUICoordinate +0x6BFC/+0x6BF4/+0x6C34): zero them around that screen's
// own update with mui_spad_zero() from the plugin's hook.
#ifndef MUI_HOST
#define MUI_OFF_NPAD_FULLKEY  0x13F0AF0u
#define MUI_OFF_NPAD_HANDHELD 0x13F0AFCu
#define MUI_OFF_NPAD_JOYDUAL  0x13F0B20u
#define MUI_OFF_MB_UPDATE     0x3DE064u
#define MUI_OFF_TOWN_PAD      0x792728u
#define MUI_GOT_SPAD          0x183931Cu
static mu32 g_mui_main;
#define MUI_GAME(off) (g_mui_main + (off))
#define MUI_R32(a) (*(volatile mu32 *)(a))
static void *g_mui_orig_np[3], *g_mui_orig_mb, *g_mui_orig_town;
typedef void (*MuiFnNp)(mu32, mu32);
static int mui_ptr_ok(mu32 p) { return p >= 0x1000 && !(p & 3); }
#ifdef MUI_BLOCK_RSTICK
static void mui_np_clear(mu32 st) { if (g_mui_block_on && mui_ptr_ok(st)) { MUI_R32(st + 8) = 0; MUI_R32(st + 12) = 0; MUI_R32(st + 0x10) = 0; MUI_R32(st + 0x14) = 0; MUI_R32(st + 0x18) = 0; MUI_R32(st + 0x1C) = 0; } }   // (the right stick too: a page that turns something with it)
#else
static void mui_np_clear(mu32 st) { if (g_mui_block_on && mui_ptr_ok(st)) { MUI_R32(st + 8) = 0; MUI_R32(st + 12) = 0; MUI_R32(st + 0x10) = 0; MUI_R32(st + 0x14) = 0; } }
#endif
static void mui_np0(mu32 st, mu32 id) { ((MuiFnNp)g_mui_orig_np[0])(st, id); mui_np_clear(st); }
static void mui_np1(mu32 st, mu32 id) { ((MuiFnNp)g_mui_orig_np[1])(st, id); mui_np_clear(st); }
static void mui_np2(mu32 st, mu32 id) { ((MuiFnNp)g_mui_orig_np[2])(st, id); mui_np_clear(st); }
static mu32 mui_mb(mu32 obj, mu32 a1, mu32 a2, mu32 a3) {
    mu32 r = ((mu32 (*)(mu32, mu32, mu32, mu32))g_mui_orig_mb)(obj, a1, a2, a3);
    if (g_mui_block_on && mui_ptr_ok(obj)) for (mu32 k = 1; k <= 4; k++) MUI_R32(obj + 4 * k) = 0;
    return r;
}
static mu32 mui_town(mu32 a0, mu32 a1, mu32 a2, mu32 a3) {
    if (g_mui_block_on) return 0;
    return ((mu32 (*)(mu32, mu32, mu32, mu32))g_mui_orig_town)(a0, a1, a2, a3);
}
static void mui_block_install(void) {
    g_mui_main = forge_mem_getMainTextAddr();
    forge_hook_create((void *)MUI_GAME(MUI_OFF_NPAD_FULLKEY), (void *)mui_np0, &g_mui_orig_np[0]);
    forge_hook_create((void *)MUI_GAME(MUI_OFF_NPAD_HANDHELD), (void *)mui_np1, &g_mui_orig_np[1]);
    forge_hook_create((void *)MUI_GAME(MUI_OFF_NPAD_JOYDUAL), (void *)mui_np2, &g_mui_orig_np[2]);
    forge_hook_create((void *)MUI_GAME(MUI_OFF_MB_UPDATE), (void *)mui_mb, &g_mui_orig_mb);
    forge_hook_create((void *)MUI_GAME(MUI_OFF_TOWN_PAD), (void *)mui_town, &g_mui_orig_town);
    forge_log(1, "[mhui] input block hooks installed");
}
static void mui_spad_zero(void) {   // new presses, held, repeats of the menu word (call around a screen's own update)
    mu32 got = MUI_GAME(MUI_GOT_SPAD); if (!mui_ptr_ok(got)) return;
    mu32 sp = MUI_R32(MUI_R32(got)); if (!mui_ptr_ok(sp)) return;
    MUI_R32(sp + 0x6BFC) = 0; MUI_R32(sp + 0x6BF4) = 0; MUI_R32(sp + 0x6C34) = 0;
}
#else
static void mui_block_install(void) {}
#endif
static void mui_open(void) {
    g_mui_open = 1; g_mui_block_on = 1;
    g_mui_rep_dx = g_mui_rep_dy = 1;   // a direction already held when opening doesn't step at once
#ifndef MUI_HOST
    forge_input_setMouseFree(1);
#endif
}
static void mui_close(void) {
    g_mui_open = 0;   // block stays on until every button is let go (mui_frame_begin)
#ifndef MUI_HOST
    forge_input_setMouseFree(0);
#endif
}
static int mui_is_open(void) { return g_mui_open; }
static int mui_is_blocking(void) { return g_mui_block_on; }

// ============================================================================ frame
static int mui_frame_begin(float dt) {   // returns 0 when there's nothing to draw on (no viewport)
    if (!g_mui_th) g_mui_th = &MUI_THEME_SLATE;
    if (dt <= 0 || dt > 0.2f) dt = 0.016f;
#ifndef MUI_HOST
    g_mui_dl = igGetForegroundDrawList_Nil();
    mu32 vp = igGetMainViewport();
    if (!g_mui_dl || !vp) return 0;
    g_mui_W = *(float *)(vp + 0x10); g_mui_H = *(float *)(vp + 0x14);
    mui_atlas_tick();
#endif
    if (g_mui_W < 64 || g_mui_H < 64) return 0;
    float kx = g_mui_W / MUI_DW, ky = g_mui_H / MUI_DH;
    g_mui_k = kx < ky ? kx : ky;
    g_mui_ox = (g_mui_W - MUI_DW * g_mui_k) * 0.5f; g_mui_oy = (g_mui_H - MUI_DH * g_mui_k) * 0.5f;
    mui_input_poll(dt);
    if (!g_mui_open && g_mui_block_on && !g_mui_in.any_held) g_mui_block_on = 0;
    return 1;
}

// ============================================================================ drawing
static float mui_text_w(float size, const char *s) { return s && *s ? be_text_w(MS(size), s, s + mui_strlen(s)) / g_mui_k : 0; }
enum { MUI_LEFT = 0, MUI_CENTRE = 1, MUI_RIGHT = 2 };
// text at (x, y) = top-left (or top-centre / top-right with align), in the theme's style
static void mui_text_ex(float x, float y, float size, mu32 col, int align, const char *s, int shadow) {
    if (!s || !*s) return;
    const char *e = s + mui_strlen(s);
    if (align) { float w = mui_text_w(size, s); x -= align == MUI_CENTRE ? w * 0.5f : w; }
    if (shadow) {
        if (g_mui_th->text_engrave) be_text(MX(x), MY(y) + MS(1.0f), MS(size), g_mui_th->text_shadow, s, e);
        else be_text(MX(x) + MS(1.0f), MY(y) + MS(1.5f), MS(size), g_mui_th->text_shadow, s, e);
    }
    be_text(MX(x), MY(y), MS(size), col, s, e);
}
static void mui_text(float x, float y, float size, mu32 col, int align, const char *s) { mui_text_ex(x, y, size, col, align, s, 1); }
// text cut with "..." to fit w
static void mui_text_fit(float x, float y, float size, mu32 col, float w, const char *s) {
    if (mui_text_w(size, s) <= w) { mui_text(x, y, size, col, MUI_LEFT, s); return; }
    char buf[128]; int n = mui_strlen(s); if (n > 120) n = 120;
    float dots = mui_text_w(size, "...");
    while (n > 0) {
        for (int i = 0; i < n; i++) buf[i] = s[i];
        buf[n] = 0;
        if (mui_text_w(size, buf) + dots <= w) break;
        n--;
    }
    buf[n] = '.'; buf[n + 1] = '.'; buf[n + 2] = '.'; buf[n + 3] = 0;
    mui_text(x, y, size, col, MUI_LEFT, buf);
}
static void mui_fill(MuiRect r, mu32 col, float round) { be_rect_filled(MX(r.x), MY(r.y), MX(r.x + r.w), MY(r.y + r.h), col, MS(round)); }
static void mui_edge(MuiRect r, mu32 col, float round, float th) { be_rect(MX(r.x), MY(r.y), MX(r.x + r.w), MY(r.y + r.h), col, MS(round), MS(th)); }
static void mui_hline(float x0, float x1, float y, mu32 col, float th) { be_line(MX(x0), MY(y), MX(x1), MY(y), col, MS(th)); }
static void mui_vline(float x, float y0, float y1, mu32 col, float th) { be_line(MX(x), MY(y0), MX(x), MY(y1), col, MS(th)); }
static void mui_clip_push(MuiRect r) { be_clip_push(MX(r.x), MY(r.y), MX(r.x + r.w), MY(r.y + r.h)); }
static void mui_clip_pop(void) { be_clip_pop(); }

// the outer frame of a screen
static void mui_frame(MuiRect r) {
    const MuiTheme *t = g_mui_th;
    if (t->backdrop) be_rect_filled(0, 0, g_mui_W, g_mui_H, t->backdrop, 0);
    if (mui_has_spr(t->spr_frame)) mui_spr_tile(t->spr_frame, r, t->spr_tile, 0xFFFFFFFFu);
    else mui_fill(r, t->frame, t->frame_round);
    mui_edge(r, t->frame_edge, t->frame_round, 1.5f);
    if (t->frame_accent) {   // a thin accent line just inside the top and bottom
        mui_hline(r.x + 12, r.x + r.w - 12, r.y + 3, t->frame_accent, 1.0f);
        mui_hline(r.x + 12, r.x + r.w - 12, r.y + r.h - 3, t->frame_accent, 1.0f);
    }
}
// the frame with a see-through hole (for a game viewer drawn under the UI, e.g. a 3D preview): backdrop and frame drawn
// around `h`, square inner corners, a thin edge round the hole
static void mui_frame_hole(MuiRect r, MuiRect h) {
    const MuiTheme *t = g_mui_th;
    float hx0 = MX(h.x), hy0 = MY(h.y), hx1 = MX(h.x + h.w), hy1 = MY(h.y + h.h);
    if (t->backdrop) {
        be_rect_filled(0, 0, g_mui_W, hy0, t->backdrop, 0); be_rect_filled(0, hy1, g_mui_W, g_mui_H, t->backdrop, 0);
        be_rect_filled(0, hy0, hx0, hy1, t->backdrop, 0); be_rect_filled(hx1, hy0, g_mui_W, hy1, t->backdrop, 0);
    }
    mui_fill(mui_r(r.x, r.y, r.w, h.y - r.y), t->frame, 0);
    mui_fill(mui_r(r.x, h.y + h.h, r.w, r.y + r.h - h.y - h.h), t->frame, 0);
    mui_fill(mui_r(r.x, h.y, h.x - r.x, h.h), t->frame, 0);
    mui_fill(mui_r(h.x + h.w, h.y, r.x + r.w - h.x - h.w, h.h), t->frame, 0);
    mui_edge(r, t->frame_edge, 0, 1.5f);
    mui_edge(h, t->panel_edge, 0, 1.0f);
    if (t->frame_accent) {
        mui_hline(r.x + 12, r.x + r.w - 12, r.y + 3, t->frame_accent, 1.0f);
        mui_hline(r.x + 12, r.x + r.w - 12, r.y + r.h - 3, t->frame_accent, 1.0f);
    }
}
static void mui_panel(MuiRect r) {
    const MuiTheme *t = g_mui_th;
    if (mui_has_spr(t->spr_panel)) mui_spr_tile(t->spr_panel, r, t->spr_tile, 0xFFFFFFFFu);
    else mui_fill(r, t->panel, t->panel_round);
    mui_edge(r, t->panel_edge, t->panel_round, 1.0f);
}
// a title banner (34 design px tall looks right); text centred
static void mui_banner(MuiRect r, const char *title) {
    const MuiTheme *t = g_mui_th;
    if (mui_has_spr(t->spr_banner)) mui_spr(t->spr_banner, r, 0xFFFFFFFFu);
    else mui_fill(r, t->banner, t->banner_round);
    mui_edge(r, t->banner_edge, t->banner_round, 1.0f);
    if (t->banner_accent) mui_hline(r.x + 6, r.x + r.w - 6, r.y + r.h - 2, t->banner_accent, 1.5f);
    float sz = r.h * 0.52f;
    mui_text_ex(r.x + r.w * 0.5f, r.y + (r.h - sz) * 0.5f - 1, sz, t->banner_text, MUI_CENTRE, title, 1);
}
static void mui_divider(float x, float y0, float y1) { mui_vline(x, y0, y1, g_mui_th->divider, 2.0f); }
enum { MUI_ROW_SEL = 1, MUI_ROW_DIM = 2, MUI_ROW_CUR = 4 };
static void mui_row(MuiRect r, int flags) {
    const MuiTheme *t = g_mui_th;
    mu32 c = flags & MUI_ROW_DIM ? t->row_dim : flags & MUI_ROW_SEL ? t->row_sel : t->row;
    mui_fill(r, c, t->row_round);
    mui_edge(r, t->row_edge, t->row_round, 1.0f);
}
static void mui_well(MuiRect r) { mui_fill(r, g_mui_th->well, 2); mui_edge(r, g_mui_th->well_edge, 2, 1.0f); }
static void mui_cursor(MuiRect r) {
    const MuiTheme *t = g_mui_th;
    MuiRect o = mui_r(r.x - 2, r.y - 2, r.w + 4, r.h + 4);
    mui_edge(o, t->cursor, t->row_round + 2, t->cursor_th);
    if (t->cursor_inner) mui_edge(mui_r(r.x + 1, r.y + 1, r.w - 2, r.h - 2), t->cursor_inner, t->row_round, 1.0f);
}
static void mui_bar(MuiRect r, float frac, mu32 col) {
    if (frac < 0) frac = 0;
    if (frac > 1) frac = 1;
    mui_fill(r, g_mui_th->bar_back, 2);
    if (frac > 0) mui_fill(mui_r(r.x, r.y, r.w * frac, r.h), col, 2);
}
// a section label with a rule under it, e.g. "Skills"; returns the y below it
static float mui_section(float x, float y, float w, const char *label) {
    mui_text(x, y, 14, g_mui_th->text_hi, MUI_LEFT, label);
    mui_hline(x, x + w, y + 19, g_mui_th->divider, 1.0f);
    return y + 26;
}
// label on the left, value right-aligned at x + w
static void mui_kv(float x, float y, float w, const char *k, const char *v, mu32 vcol) {
    mui_text(x, y, 14, g_mui_th->text_dim, MUI_LEFT, k);
    mui_text(x + w, y, 14, vcol ? vcol : g_mui_th->text, MUI_RIGHT, v);
}
// 0..max rating pips (e.g. weakness stars)
static void mui_pips(float x, float y, int n, int max, float size) {
    for (int i = 0; i < max; i++) {
        float cx = x + i * (size + 3) + size * 0.5f, cy = y + size * 0.5f;
        if (i < n) be_circle_filled(MX(cx), MY(cy), MS(size * 0.42f), g_mui_th->text_hi);
        else be_circle(MX(cx), MY(cy), MS(size * 0.38f), g_mui_th->text_dim, MS(1.2f));
    }
}
// modal overlay: dims everything drawn before it, then a framed panel with a banner; returns the content rect
static MuiRect mui_modal(MuiRect r, const char *title) {
    be_rect_filled(0, 0, g_mui_W, g_mui_H, g_mui_th->modal_dim, 0);
    mui_frame(r);
    mui_banner(mui_r(r.x + 14, r.y + 12, r.w - 28, 30), title);
    return mui_r(r.x + 16, r.y + 52, r.w - 32, r.h - 64);
}
// scroll marks for a list: a thin track with a thumb
static void mui_scrollbar(MuiRect track, int top, int vis, int n) {
    if (n <= vis || n <= 0) return;
    mui_fill(track, g_mui_th->bar_back, 2);
    float h = track.h * vis / n, y = track.y + (track.h - h) * top / (float)(n - vis);
    mui_fill(mui_r(track.x, y, track.w, h), g_mui_th->text_dim, 2);
}

// ============================================================================ glyphs and the prompt bar
static const char *mui_glyph_pill(int g) {   // the name drawn in a pill for the shoulder/stick/system buttons (0: a round glyph)
    static const char *const PS[] = {"L3", "R3", "L1", "R1", "L2", "R2", "Options", "Create"};
    static const char *const XB[] = {"LS", "RS", "LB", "RB", "LT", "RT", "Menu", "View"};
    static const char *const SW[] = {"L3", "R3", "L", "R", "ZL", "ZR", "+", "-"};
    if (g == MUI_GLYPH_L1R1) return g_mui_glyphs == MUI_GLYPH_PS ? "L1/R1" : g_mui_glyphs == MUI_GLYPH_XBOX ? "LB/RB" : "L/R";
    if (g >= MUI_BTN_L3 && g <= MUI_BTN_MINUS) return (g_mui_glyphs == MUI_GLYPH_PS ? PS : g_mui_glyphs == MUI_GLYPH_XBOX ? XB : SW)[g - MUI_BTN_L3];
    return 0;
}
static float mui_glyph_w(float h, int g) { const char *L = mui_glyph_pill(g); return L ? mui_text_w(h * 0.5f, L) + h * 0.6f : h; }
// draws a glyph with its top-left at (x, y), height h; returns its width (design px)
static float mui_glyph(float x, float y, float h, int g) {
    float r = h * 0.5f, cx = x + r, cy = y + r;
    mu32 bg = MUI_RGBA(20, 20, 22, 255), rim = MUI_RGBA(225, 225, 225, 255), ink = MUI_RGBA(236, 236, 236, 255);
    if (g <= MUI_BTN_WEST) {   // face buttons: a disc with the pad's mark
        be_circle_filled(MX(cx), MY(cy), MS(r), bg);
        be_circle(MX(cx), MY(cy), MS(r), rim, MS(1.2f));
        float k = r * 0.48f;
        if (g_mui_glyphs == MUI_GLYPH_PS) {
            if (g == MUI_BTN_CONFIRM) {   // cross
                mu32 c = MUI_RGBA(124, 178, 232, 255);
                be_line(MX(cx - k), MY(cy - k), MX(cx + k), MY(cy + k), c, MS(2.0f));
                be_line(MX(cx - k), MY(cy + k), MX(cx + k), MY(cy - k), c, MS(2.0f));
            } else if (g == MUI_BTN_CANCEL) be_circle(MX(cx), MY(cy), MS(k * 1.02f), MUI_RGBA(236, 102, 108, 255), MS(2.0f));
            else if (g == MUI_BTN_NORTH) {   // triangle
                mu32 c = MUI_RGBA(96, 210, 160, 255);
                float ax = cx, ay = cy - k * 1.05f, bx = cx + k * 1.05f, by = cy + k * 0.72f, qx = cx - k * 1.05f;
                be_line(MX(ax), MY(ay), MX(bx), MY(by), c, MS(2.0f)); be_line(MX(bx), MY(by), MX(qx), MY(by), c, MS(2.0f)); be_line(MX(qx), MY(by), MX(ax), MY(ay), c, MS(2.0f));
            } else be_rect(MX(cx - k * 0.85f), MY(cy - k * 0.85f), MX(cx + k * 0.85f), MY(cy + k * 0.85f), MUI_RGBA(222, 150, 214, 255), 0, MS(2.0f));
        } else {   // letters: Xbox A/B/Y/X coloured, Switch B/A/X/Y white
            static const char *const XB[4] = {"A", "B", "Y", "X"}, *const SW[4] = {"B", "A", "X", "Y"};
            static const mu32 XC[4] = {MUI_RGBA(110, 200, 90, 255), MUI_RGBA(230, 80, 70, 255), MUI_RGBA(240, 200, 60, 255), MUI_RGBA(80, 140, 230, 255)};
            const char *L = (g_mui_glyphs == MUI_GLYPH_XBOX ? XB : SW)[g];
            float s = h * 0.62f;
            mui_text_ex(cx, cy - s * 0.55f, s, g_mui_glyphs == MUI_GLYPH_XBOX ? XC[g] : ink, MUI_CENTRE, L, 0);
        }
        return h;
    }
    if (g == MUI_GLYPH_DPAD || g == MUI_GLYPH_UPDOWN) {   // a small d-pad cross (up/down: only those arms lit)
        float a = h * 0.17f, b = h * 0.48f;
        mu32 lit = ink, dim = MUI_RGBA(110, 110, 110, 255);
        be_rect_filled(MX(cx - a), MY(cy - b), MX(cx + a), MY(cy + b), lit, MS(1));
        be_rect_filled(MX(cx - b), MY(cy - a), MX(cx + b), MY(cy + a), g == MUI_GLYPH_UPDOWN ? dim : lit, MS(1));
        be_rect_filled(MX(cx - a), MY(cy - a), MX(cx + a), MY(cy + a), lit, 0);
        return h;
    }
    if (g == MUI_GLYPH_LSTICK || g == MUI_GLYPH_RSTICK) {
        be_circle_filled(MX(cx), MY(cy), MS(r), bg); be_circle(MX(cx), MY(cy), MS(r), rim, MS(1.2f));
        be_circle(MX(cx), MY(cy), MS(r * 0.55f), rim, MS(1.0f));
        float s = h * 0.46f;
        mui_text_ex(cx, cy - s * 0.55f, s, ink, MUI_CENTRE, g == MUI_GLYPH_LSTICK ? "L" : "R", 0);
        return h;
    }
    const char *L = mui_glyph_pill(g);
    if (!L) return 0;
    float s = h * 0.5f, w = mui_text_w(s, L) + h * 0.6f;   // a pill with the name
    be_rect_filled(MX(x), MY(y + h * 0.08f), MX(x + w), MY(y + h * 0.92f), bg, MS(h * 0.42f));
    be_rect(MX(x), MY(y + h * 0.08f), MX(x + w), MY(y + h * 0.92f), rim, MS(h * 0.42f), MS(1.2f));
    mui_text_ex(x + w * 0.5f, cy - s * 0.58f, s, ink, MUI_CENTRE, L, 0);
    return w;
}
#ifndef MUI_PROMPT_MAX
#define MUI_PROMPT_MAX 10
#endif
static struct { int g; const char *label; } g_mui_pr[MUI_PROMPT_MAX]; static int g_mui_npr;
static void mui_prompt(int glyph, const char *label) { if (g_mui_npr < MUI_PROMPT_MAX) { g_mui_pr[g_mui_npr].g = glyph; g_mui_pr[g_mui_npr].label = label; g_mui_npr++; } }
// draws the prompts added this frame along a bar; align MUI_LEFT from x, MUI_RIGHT ending at x + w; clears the list
static void mui_prompt_bar(MuiRect bar, int align) {
    const MuiTheme *t = g_mui_th;
    if (t->prompt_back) mui_fill(bar, t->prompt_back, bar.h * 0.5f);
    float h = bar.h * 0.62f, fs = bar.h * 0.46f, gap = 22, total = 0;
    for (int i = 0; i < g_mui_npr; i++) total += mui_glyph_w(h, g_mui_pr[i].g) + 6 + mui_text_w(fs, g_mui_pr[i].label) + (i ? gap : 0);
    float x = align == MUI_RIGHT ? bar.x + bar.w - 14 - total : bar.x + 14, y = bar.y + (bar.h - h) * 0.5f;
    for (int i = 0; i < g_mui_npr; i++) {
        if (i) x += gap;
        x += mui_glyph(x, y, h, g_mui_pr[i].g) + 6;
        mui_text_ex(x, bar.y + (bar.h - fs) * 0.5f - 1, fs, t->prompt_text, MUI_LEFT, g_mui_pr[i].label, 0);
        x += mui_text_w(fs, g_mui_pr[i].label);
    }
    g_mui_npr = 0;
}

// ============================================================================ widgets
// moves the list cursor by dy (wraps at the ends), keeps it on screen; returns 1 if it moved
static int mui_list_nav(MuiList *l, int dy) {
    if (l->n <= 0) { l->cur = l->top = 0; return 0; }
    int old = l->cur;
    if (dy) { l->cur += dy; if (l->cur < 0) l->cur = l->n - 1; else if (l->cur >= l->n) l->cur = 0; }
    if (l->cur >= l->n) l->cur = l->n - 1;
    if (l->cur < l->top) l->top = l->cur;
    if (l->vis > 0 && l->cur >= l->top + l->vis) l->top = l->cur - l->vis + 1;
    if (l->top > l->n - l->vis) l->top = l->n - l->vis > 0 ? l->n - l->vis : 0;
    return l->cur != old;
}
// page the list by its visible count (L1/R1)
static int mui_list_page(MuiList *l, int dir) {
    if (l->n <= 0 || l->vis <= 0) return 0;
    int old = l->cur;
    l->cur += dir * l->vis;
    if (l->cur < 0) l->cur = 0;
    if (l->cur >= l->n) l->cur = l->n - 1;
    l->top += dir * l->vis;
    if (l->top < 0) l->top = 0;
    mui_list_nav(l, 0);
    return l->cur != old;
}
static int mui_grid_nav(MuiGrid *g, int dx, int dy) {
    if (g->n <= 0 || g->cols <= 0) { g->cur = g->top_row = 0; return 0; }
    int old = g->cur, rows = (g->n + g->cols - 1) / g->cols, r = g->cur / g->cols, c = g->cur % g->cols;
    if (dx) { c += dx; if (c < 0) c = g->cols - 1; if (c >= g->cols) c = 0; }
    if (dy) { r += dy; if (r < 0) r = rows - 1; if (r >= rows) r = 0; }
    g->cur = r * g->cols + c;
    if (g->cur >= g->n) g->cur = dx ? (r * g->cols) : g->n - 1;   // the short last row
    r = g->cur / g->cols;
    if (r < g->top_row) g->top_row = r;
    if (g->vis_rows > 0 && r >= g->top_row + g->vis_rows) g->top_row = r - g->vis_rows + 1;
    return g->cur != old;
}
