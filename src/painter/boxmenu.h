// The game's own "Change Appearance" list at an equipment box opens our pages: its first four rows (clothing, hairstyle, features, eye color: all of it
// is on the Customization page) carry our names, the fifth (Change Armor Pigment) is taken out: a zone's color replaces it. No file is needed: the game's own list is used.
// uUIItemBox (UI manager +0x160): +0x40 3 = inside a row, +0x74 that row (4 = this list), +0x60 1 = the list is up, +0x94 its row, +0x354 the help text it asked for last.
static void *g_o_bxlm, *g_o_bxlist, *g_o_bxhelp, *g_o_bxupd; static u32 g_bxrow = ~0u;
static const char *const BX_N[4] = {"Transmog", "Gear Painting", "Pigments", "Customization"};
static const char *const BX_H[4] = {"Give your gear the look of\nother armor and weapons.", "Paint every part of your armor\nand weapon in its own color.", "Mix colors that change over\ntime, to paint your gear with.", "Change your name, face, hair,\nvoice, colors and body."};
static const u8 BX_ASK[4] = {4, 1, 2, 3};
static u32 bx_box(void) { u32 m = U32(T, 0x1899458u), b = ok(m) ? U32(m, 0x160) : 0; return ok(b) ? b : 0; }
static int bx_mine(void) { return g_loaded && hunter() != 0; }   // without the pages' own data the list stays the game's
void bxlm_hook(u32 lm) {
    ((void (*)(u32))g_o_bxlm)(lm); u32 b = bx_box();
    if (!b || U32(lm, 0x9C) != 5 || U32(b, 0x40) != 3 || U32(b, 0x74) != 4 || ((u32 (*)(u32, u32))(T + 0x65CB3Cu))(b, 0) != lm || !bx_mine()) return;
    for (u32 i = 0; i < 4; i++) ((void (*)(u32, u32, u32, const char *))(T + 0x56EA08u))(lm, 18 + i, 1, BX_N[i]);
    ((void (*)(u32, u32, u32, u32))(T + 0x56E530u))(lm, 29, 1, 0);   // the fifth row's text off
}
u32 bxlist_hook(u32 b) {
    if (g_open || g_ask) return 1;
    if (U32(b, 0x60) == 1 && U32(b, 0x94) < 4 && bx_mine()) {
        u32 sp = U32(U32(T, 0x183931Cu), 0);
        if (ok(sp) && (U32(sp, 0x6BFC) & 0x2000)) { mui_spad_zero(); g_ask = BX_ASK[U32(b, 0x94)]; ((void (*)(u32, u32))(T + 0x54F260u))(0, 6); return 1; }   // stay in the list: it is there again when the page closes
    }
    return ((u32 (*)(u32))g_o_bxlist)(b);
}
void bxhelp_hook(u32 b, u32 sub) {
    ((void (*)(u32, u32))g_o_bxhelp)(b, sub); u32 r = sub && U32(b, 0x74) == 4 && U32(b, 0x94) < 4 && bx_mine() ? U32(b, 0x94) : ~0u;
    if (r != ~0u && r != g_bxrow) {   // the game writes its own text once when the cursor comes to a row, ours goes over it
        u32 w = ((u32 (*)(void))(T + 0x65E580u))(); if (ok(w)) { ((void (*)(u32, u32, u32))U32(U32(w, 0), 0x60))(w, 4, 0); ((void (*)(u32, const char *, u32))U32(U32(w, 0), 0x64))(w, BX_H[r], 0); *(volatile u16 *)(w + 0x5A) = 0; }
    }
    g_bxrow = r;
}
void bxupd_hook(u32 b) {
    if (g_open || g_ask || mui_is_blocking()) mui_spad_zero();   // the box waits while a page is up
    ((void (*)(u32))g_o_bxupd)(b);
    if (!ok(b) || b != bx_box() || U32(b, 0x40) != 3 || U32(b, 0x74) != 4 || U32(b, 0x60) != 1 || *(volatile u16 *)(b + 0x164) != 5 || !bx_mine()) return;
    *(volatile u16 *)(b + 0x164) = 4; U8(b, 0x15E) = 4; if (U8(b, 0x15D) > 3) U8(b, 0x15D) = 3;   // the list was just opened with five rows: the cursor (+0x150) and the window get four
    u32 lm = ((u32 (*)(u32, u32))(T + 0x65CB3Cu))(b, 0), sw = ok(lm) ? U32(lm, 0xB4) : 0; if (ok(sw) && U32(sw, 0x64) == 5) ((void (*)(u32, u32))(T + 0x5C5500u))(sw, 4);
}
