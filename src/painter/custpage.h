// The Customization page: everything the game's own character creator asks for, any time, on the hunter who stands there. What a hunter
// looks like is in its save data itself (pl+0x13C4), so a change is part of the next save. Every part goes on with the game's own calls
// (the room's appearance menu 0x71DB38 and the creator 0x4AE714 do the same).
#define C_VOICE 0x4D5
#define C_EYES  0x4D6
#define C_CLOTH 0x4D7
#define C_SEX   0x4D8
#define C_HAIR  0x4DA
#define C_FACE  0x4DB
#define C_FEAT  0x4DC
#define C_COL   0x4E0   // RGBA each: 0-4 armor, 5 skin, 6 hair, 7 features, 8 clothing
#define C_NAME  0x514   // 0x20 bytes, and once more behind it
#define N_BARE  0x2460   // (hunter) a bit for each armor slot that shows the clothing
#define N_EQUIP 0x2480   // (hunter) a bit for each piece of equipment to put on again; armor is 1-5
#pragma clang diagnostic ignored "-Wdeprecated-non-prototype"
#define N_YAW 0xFECu     // the way he faces, and the way he is turning to
#define N_YAW2 0x14A0u
enum { S_NAME, S_SEX, S_FACE, S_SKIN, S_EYES, S_FEAT, S_VOICE, S_HAIR, S_CLOTH, S_BODY, S_N };
static u32 g_view;   // what the pages show on the hunter: 0 the armor, 2 the target set (looks.h); on the Transmog page 1 = without the target set
static u32 g_cs, g_cpl, g_cedit, g_cvoice, g_cvn, g_cfix, g_cparts; static u8 g_snap[0x80], g_snapl[8]; static u32 g_coff;   // g_coff: the viewer's figure without armor
static char g_cnm[24];
// added hairstyles (another plugin, risehair.nro): there only with that mod. 0 = one of the game's own
extern int aug_hair_count(void) __attribute__((weak)); extern const char *aug_hair_name(int i) __attribute__((weak)); extern int aug_hair_get(u32 pl) __attribute__((weak)); extern int aug_hair_set(u32 pl, int id) __attribute__((weak));
extern int aug_hair_games(void) __attribute__((weak)); extern const char *aug_hair_game(int g, int *styles) __attribute__((weak)); extern int aug_hair_style(int g, int k, int *versions) __attribute__((weak)); extern int aug_hair_find(int id, int *g, int *k) __attribute__((weak));
static int g_hpage;   // the page of the list that is shown
static u32 g_vlook, g_vfix; static int g_snaph;   // (viewer.h)
// added faces (risehair.nro 0.3), listed for one gender
extern int aug_face_games(void) __attribute__((weak)); extern const char *aug_face_game(int g, int sex, int *n) __attribute__((weak)); extern int aug_face_at(int g, int sex, int k) __attribute__((weak)); extern int aug_face_find(int id, int *g, int *k) __attribute__((weak));
extern const char *aug_face_name(int id) __attribute__((weak)); extern int aug_face_get(u32 pl) __attribute__((weak)); extern int aug_face_set(u32 pl, int id) __attribute__((weak));
static int g_fpage, g_snapf;
static int face_n(void) { return aug_face_games && aug_face_game && aug_face_at && aug_face_find && aug_face_name && aug_face_get && aug_face_set ? aug_face_games() : 0; }
static int face_on(u32 pl) { return face_n() ? aug_face_get(pl) : 0; }
static void face_put(u32 pl, int id) { if (face_n()) aug_face_set(pl, id); g_cparts |= 2; g_vlook |= 2; g_vfix = 48; }
static int hair_n(void) { return aug_hair_games && aug_hair_game && aug_hair_style && aug_hair_find && aug_hair_count && aug_hair_get && aug_hair_set && aug_hair_name ? aug_hair_count() : 0; }
static int hair_on(u32 pl) { return hair_n() ? aug_hair_get(pl) : 0; }
static void hair_put(u32 pl, int id) { if (hair_n()) aug_hair_set(pl, id); g_cparts |= 1; g_vlook |= 1; g_vfix = 48; }
typedef struct { u8 pz, glow; } Live; static Live g_live[3][4]; static u32 g_livesave; static int g_cs3;   // (livecol.h)

// ---- putting it on
static u32 vmgr(void) { u32 g = U32(T + 0x1838BE0u, 0), m = g > T && g < T + 0x4000000u ? U32(g, 0) : 0; return ok(m) ? m : 0; }   // the voice samples
static int parts_free(u32 pl) { for (u32 s = 0; s < 7; s++) { u32 p = U32(pl, PARTS + 4 * s); if (ok(p) && U32(p, PART_BUSY) > 1) return 0; } return 1; }
static void cust_changed(void) {   // online the others are told, as the room's menu does
    u32 a = U32(U32(0x71E490u + T, 0) + T + 0x71E08Cu, 0), b = U32(U32(0x71E494u + T, 0) + T + 0x71E0A4u, 0); g_cfix = 90;
    if (a > T && a < T + 0x4000000u && b > T && b < T + 0x4000000u && ok(U32(a, 0)) && ok(U32(b, 0)) && GF(0x227BA8u, U32(a, 0)) == 1) GF(0x22E474u, U32(b, 0));
}
static void cust_step(u32 pl) {   // what had to wait for a part that was still loading
    u32 in_ = U32(pl, 0x13C4); if (!ok(in_)) return;
    if (g_cfix && !(--g_cfix % 15) && parts_free(pl)) { GF(0x2886E4u, pl); GF(0x289AE0u, pl); }
    if (g_step || !parts_free(pl)) return;
    if (g_cparts & 1) { if (GF(OFF_REQ, pl, 5, U8(in_, C_HAIR)) & 1) g_cparts &= ~1u; g_cfix = 90; }
    if (g_cparts & 2) { if (GF(OFF_REQ, pl, 6, U8(in_, C_FACE)) & 1) g_cparts &= ~2u; g_cfix = 90; }
    if (g_cparts & 4) { U32(pl, N_EQUIP) |= 0x3E; g_cparts &= ~4u; g_cfix = 90; }
}
static void voice_end(void) { if (g_cvoice) { u32 m = vmgr(); if (m) GF(0x4EE810u, m); g_cvoice = 0; } }
static void cust_open(u32 pl) {
    u32 in_ = U32(pl, 0x13C4); g_open = 3; vw_reset(); g_cs = S_NAME; g_cpl = pl; g_typing = 0; g_drag = 0; g_cedit = ~0u; g_coff = g_cparts = g_cfix = 0;
    if (ok(in_)) for (u32 i = 0; i < sizeof g_snap; i++) g_snap[i] = U8(in_, 0x4D4 + i);
    if (g_cs3 >= 0) cp(g_snapl, (u8 *)g_live[g_cs3], 8); g_snaph = hair_on(pl); g_snapf = face_on(pl);
}
static void cust_end(u32 pl) { (void)pl; voice_end(); g_typing = 0; if (g_bsave > 1) g_bsave = 1; g_coff = 0; }
static void hair_tab(u32 pl); static void face_tab(u32 pl);
static void cust_section(u32 s) {
    if (s == S_HAIR && g_cs != S_HAIR) hair_tab(g_cpl); if (s == S_FACE && g_cs != S_FACE) face_tab(g_cpl);
    if (s == g_cs) return; voice_end(); g_cs = s; g_cedit = ~0u; g_drag = 0; g_msg = "";
    int face = s == S_FACE || s == S_EYES || s == S_FEAT || s == S_HAIR || s == S_SKIN; g_vzw = face ? 0.42f : 1; g_vhw = face ? 156 : 88;
    if ((face || s == S_CLOTH) && !g_coff) { g_coff = 1; g_msg = "Armor is off so you can see it. It comes back on when you leave."; }
}
static u32 cget(u32 in_, u32 c) { u32 v = U32(in_, C_COL + 4 * c); return (v & 255) << 16 | (v & 0xFF00) | (v >> 16 & 255); }
static void cust_col(u32 pl, u32 in_, u32 c, u32 rgb) { u32 v = (rgb >> 16 & 255) | (rgb & 0xFF00) | (rgb & 255) << 16 | 0xFF000000u; GF(0x26F5B0u, in_, c, &v); GF(0x289AE0u, pl); cust_changed(); }
static void pig_open(int from); static int pig_pick(float x, float y, float w, u32 pz);
static void cust_color(u32 pl, u32 in_, u32 c, float y, const char *head) {   // the colour field for one of them, or a pigment; and glow
    static const char *const GN[4] = {"Off", "Soft", "Medium", "Strong"}; static Live none; y = g_head(884, y, 372, head); const float x = 892, w = 356; if (g_cedit != c) { g_cedit = c; to_hsv(cget(in_, c)); } Live *l = g_cs3 >= 0 ? &g_live[g_cs3][c - 5] : &none;
    int up = (l->pz & 0x80) != 0;
    if (row(mui_r(884, y - 6, 186, 30), "Use pigment", up, "On: a pigment from your list. Off: one plain color.")) { l->pz ^= 0x80; up ^= 1; if (up && !pig_on(l->pz)) { l->pz = 0x80; for (u32 i = 0; i < NPIG; i++) if (g_pig[i].n) { l->pz = (u8)(0x81 + i); break; } } g_livesave = 60; }
    if (!WO) row_off(mui_r(1072, y - 6, 184, 30), "Glow");
    else if (row_v(mui_r(1072, y - 6, 184, 30), "Glow", GN[l->glow & 3], "Light in this color on top of it.")) { l->glow = (l->glow + 1) & 3; g_livesave = 60; }
    y += 30;
    if (up) { int r = pig_pick(x, y, w, l->pz); if (r < 0) { u32 off = g_coff; float a = g_vz, b = g_vzw, d = g_vh, e = g_vhw; pig_open(3); g_coff = off; g_vz = a; g_vzw = b; g_vh = d; g_vhw = e; return; } if (r) { l->pz = (u8)(0x80 + r); g_livesave = 60; } return; }
    if (picker(x, y, w)) cust_col(pl, in_, c, hsv(g_h, g_s, g_v));
    if (row(mui_r(884, y + 138, 372, 30), "Default color", (int)(GF(0x26F3E0u, in_, c) & 1), "The game's own color for this choice.")) { if (GF(0x26F3E0u, in_, c) & 1) cust_col(pl, in_, c, cget(in_, c)); else { GF(0x26F4DCu, in_, c); GF(0x289AE0u, pl); cust_changed(); } g_cedit = ~0u; }
}
static int cust_grid(float y, u32 n, u32 sel, u32 none, const char *help) {   // numbered choices, six a line -> the pressed one or -1
    int r = -1; for (u32 i = 0; i < n; i++) { char t[8]; mui_itoa(t, (int)i + 1); if (button(mui_r(892 + 59.6f * (float)(i % 6), y + 38 * (float)(i / 6), 57, 35), i == none ? "None" : t, sel == i, help)) r = (int)i; }
    return r;
}
static int slider_i(float y, const char *s, int *v, int lo, int hi, int id, const char *help) {
    MuiRect b = mui_r(1010, y + 9, 180, 10), a = mui_r(1000, y, 200, 28); mui_text(892, y + 5, 15, 0xFFFFFFFFu, MUI_LEFT, s); if (press(a, help)) g_drag = (u32)id;
    int ch = 0; if (g_drag == (u32)id) { float u = (g_px - b.x) / b.w; u = u < 0 ? 0 : u > 1 ? 1 : u; int n = lo + (int)(u * (float)(hi - lo) + 0.5f); if (n != *v) { *v = n; ch = 1; } }
    float f = (float)(*v - lo) / (float)(hi - lo) * b.w; char t[12], *o = mui_itoa(t, *v); while (*o) o++; o[0] = '%'; o[1] = 0;
    g_box(b.x - 2, b.y - 2, b.w + 4, b.h + 4, G_LINE); g_box(b.x, b.y, b.w, b.h, G_BLACK); g_box(b.x, b.y, f, b.h, hot(a) || g_drag == (u32)id ? G_KEY : G_GOLD); g_box(b.x + f - 3, b.y - 4, 6, b.h + 8, 0xFFFFFFFFu);
    mui_text(1252, y + 5, 15, G_TITLE, MUI_RIGHT, t); return ch;
}
#define HPAGE 40
// Hairstyles and faces are one numbered list (no groups, just more numbers and pages): the game's own first, then the added ones
// in the order they are registered. The number is only a place in the list; what is kept is the style's own id (kept by that plugin), so it may shift.
static int hair_total(void) { int t = 30, n; if (hair_n()) for (int g = 0; g < aug_hair_games(); g++) { aug_hair_game(g, &n); t += n; } return t; }
static int hair_id(int i) { int n, v; i -= 30; for (int g = 0; g < aug_hair_games(); g++) { aug_hair_game(g, &n); if (i < n) return aug_hair_style(g, i, &v); i -= n; } return 0; }
static int hair_place(u32 pl, u32 in_) {   // the place of the one that is on
    int id = hair_on(pl), g, k, n, t = 30; if (!id || !aug_hair_find(id, &g, &k)) return U8(in_, C_HAIR); for (int i = 0; i < g; i++) { aug_hair_game(i, &n); t += n; } return t + k;
}
static int face_total(int sx) { int t = 18, n; if (face_n()) for (int g = 0; g < aug_face_games(); g++) { aug_face_game(g, sx, &n); t += n; } return t; }
static int face_id(int sx, int i) { int n; i -= 18; for (int g = 0; g < aug_face_games(); g++) { aug_face_game(g, sx, &n); if (i < n) return aug_face_at(g, sx, i); i -= n; } return 0; }
static int face_place(u32 pl, u32 in_) {
    int id = face_on(pl), sx = U8(in_, C_SEX) == 1, g, k, n, t = 18; if (!id || !aug_face_find(id, &g, &k)) return U8(in_, C_FACE); for (int i = 0; i < g; i++) { aug_face_game(i, sx, &n); t += n; } return t + k;
}
static void hair_tab(u32 pl) { g_hpage = hair_place(pl, U32(pl, 0x13C4)) / HPAGE; }   // to the one that is on
static void face_tab(u32 pl) { g_fpage = face_place(pl, U32(pl, 0x13C4)) / HPAGE; }
static int num_grid(int total, int sel, int own, int *page, const char *help, const char *help2) {   // eight a line, 40 a page -> the pressed place or -1
    int r = -1, np = (total + HPAGE - 1) / HPAGE; if (*page >= np) *page = 0;
    for (int i = 0; i < HPAGE && *page * HPAGE + i < total; i++) { int k = *page * HPAGE + i; char t[8]; mui_itoa(t, k + 1); if (button(mui_r(892 + 44.7f * (float)(i % 8), 80 + 33 * (float)(i / 8), 42.5f, 31), t, sel == k, k < own ? help : help2)) r = k; }
    if (np > 1) { char t[16], *o = mui_itoa(t, *page + 1); while (*o) o++; *o++ = ' '; *o++ = '/'; *o++ = ' '; mui_itoa(o, np); int d = 0;
        if (button(mui_r(892, 248, 42.5f, 30), "<", 0, "The page before.")) d = np - 1; if (button(mui_r(1026, 248, 42.5f, 30), ">", 0, "The next page.")) d = 1; mui_text(980, 255, 15, 0xFFFFFFFFu, MUI_CENTRE, t); *page = (*page + d) % np; }
    return r;
}
static void face_section(u32 pl, u32 in_) {
    int sx = U8(in_, C_SEX) == 1, p = num_grid(face_total(sx), face_place(pl, in_), 18, &g_fpage, "Puts this face on.", "Puts this face on. Others online see a face of the game."); if (p < 0) return;
    if (p < 18) { U8(in_, C_FACE) = (u8)p; face_put(pl, 0); } else face_put(pl, face_id(sx, p)); cust_changed();
}
static void hair_section(u32 pl, u32 in_) {
    int p = num_grid(hair_total(), hair_place(pl, in_), 30, &g_hpage, "Puts this hair on.", "Puts this hair on. Others online see a hairstyle of the game."), on, g, k, v;
    if (p >= 0) { if (p < 30) { U8(in_, C_HAIR) = (u8)p; hair_put(pl, 0); } else hair_put(pl, hair_id(p)); cust_changed(); }
    if ((on = hair_on(pl)) && aug_hair_find(on, &g, &k)) { int f = aug_hair_style(g, k, &v); if (v > 1) { char t[16], *o = mui_itoa(t, on - f + 1); while (*o) o++; *o++ = ' '; *o++ = '/'; *o++ = ' '; mui_itoa(o, v); if (row_v(mui_r(1080, 248, 176, 30), "Trim", t, "The color of the ribbon, band or hat that belongs to this hair.")) { hair_put(pl, f + (on - f + 1) % v); cust_changed(); } } }
    cust_color(pl, in_, 6, 290, "Color");
}
static void body_changed(u32 x) { reshape(x); g_bsave = 60; }
static void cust_page(u32 pl) {
    static const char *const SN_[S_N] = {"Name", "Gender", "Face", "Skin color", "Eye color", "Features", "Voice", "Hairstyle", "Clothing", "Body shape"};
    static const char *const SH_[S_N] = {"What the hunter is called.", "Female or male.", "The face.", "The color of the skin.", "The color of the eyes.", "Paint and marks on the face.", "The voice.", "The hair and its color.", "What is worn under the armor.", "Sliders for the hunter's figure. They work with armor on too."};
    u32 in_ = U32(pl, 0x13C4); const MuiInput *in = keys(); float tx, ty; pointer(in, &tx, &ty); (void)ty; if (!g_holdb) g_drag = 0;
    if (!ok(in_) || pl != g_cpl) { cust_end(0); page_close(); return; }
    u32 x = U8(in_, C_SEX) == 1; char num[8]; static char v[24];
    if (g_typing) {
        int r = name_page(in, g_cnm, 10);
        int hs = r & 1 ? hair_on(pl) : 0, fs = r & 1 ? face_on(pl) : 0; if (fs) aug_face_set(pl, 0); if (hs) aug_hair_set(pl, 0);   // (kept by the name)
        if (r & 1) for (u32 k = 0; k < 2; k++) for (u32 i = 0; i < 0x20 && g_cnm[0]; i++) U8(in_, C_NAME + 0x20 * k + i) = i < sizeof g_cnm ? (u8)g_cnm[i] : 0;
        if (hs) aug_hair_set(pl, hs); if (fs) aug_face_set(pl, fs);
        if (r & 2) { g_typing = 0; if (g_cnm[0]) cust_changed(); else g_msg = "The name was empty, so the old one stays."; } pointer_draw(0xFFFFFFFFu); return;
    }
    vw_turn(in, tx); vw_frame(mui_r(362, 24, 506, 652), 0);
    // what there is
    g_window(mui_r(20, 24, 330, 652), "Customization");
    for (u32 i = 0; i < S_N; i++) {
        const char *t = num; u32 q = i == S_FACE ? (u32)face_place(pl, in_) + 1u : i == S_EYES ? U8(in_, C_EYES) + 1u : i == S_VOICE ? U8(in_, C_VOICE) : i == S_HAIR ? (u32)hair_place(pl, in_) + 1u : i == S_CLOTH ? U8(in_, C_CLOTH) + 1u : i == S_FEAT ? U8(in_, C_FEAT) + 1u : 0;
        mui_itoa(num, (int)q); if (i == S_NAME) { for (u32 k = 0; k < 23; k++) v[k] = (char)U8(in_, C_NAME + k); v[23] = 0; t = v; } else if (i == S_SEX) t = x ? "Female" : "Male"; else if (i == S_FEAT && q == 15) t = "None"; else if (i == S_BODY || i == S_SKIN) t = "";
        MuiRect r = mui_r(24, 72 + 45 * (float)i, 322, 45); int h = hot(r); g_box(r.x, r.y, r.w, r.h - 2, h ? G_GOLD : g_cs == i ? G_HEAD : 0); g_box(r.x, r.y + r.h - 2, r.w, 2, G_LINE);
        mui_text(r.x + 10, r.y + 14, 15, g_cs == i && !h ? G_TITLE : 0xFFFFFFFFu, MUI_LEFT, SN_[i]); if (i == S_SKIN) { g_box(r.x + 270, r.y + 10, 42, 25, G_BLACK); g_box(r.x + 272, r.y + 12, 38, 21, im(cget(in_, 5), 1)); } else mui_text(r.x + r.w - 12, r.y + 14, 15, h ? 0xFFFFFFFFu : G_TITLE, MUI_RIGHT, t);
        if (press(r, SH_[i])) cust_section(i);
    }
    if (in->pressed[MUI_BTN_L1]) cust_section(g_cs ? g_cs - 1 : S_N - 1); if (in->pressed[MUI_BTN_R1]) cust_section((g_cs + 1) % S_N);
    static const char *const AV[3] = {"On", "Off", "Target set"}; u32 av = g_coff ? 1 : g_view == 2 ? 2 : 0; float ak = key(32, 536, 22, MUI_BTN_NORTH);
    if (row_v(mui_r(28 + ak, 532, 318 - ak, 32), "Armor", AV[av], "On, off, or the target set you put together under Transmog.") || in->pressed[MUI_BTN_NORTH]) { av = (av + 1) % 3; g_coff = av == 1; g_view = av == 2 ? 2 : 0; g_msg = ""; }
    if (button(mui_r(28, 584, 314, 34), "Put everything back", 0, "Your hunter as it was when you came in. The figure stays.")) {
        for (u32 i = 0; i < sizeof g_snap; i++) if (i && (i < 9 || (i >= 0x20 && i < 0x34) || i >= 0x40)) U8(in_, 0x4D4 + i) = g_snap[i];   // (looks, own colors, names; not the armor's colors)
        if (g_cs3 >= 0) { cp((u8 *)g_live[g_cs3], g_snapl, 8); g_livesave = 60; }
        if (hair_n()) { if (g_snaph) hair_put(pl, g_snaph); else if (hair_on(pl)) hair_put(pl, 0); } if (face_n()) { if (g_snapf) face_put(pl, g_snapf); else if (face_on(pl)) face_put(pl, 0); } g_cparts |= 7; g_cedit = ~0u; g_msg = "Everything is as it was."; cust_changed();
    }
    int close = button_k(mui_r(28, 630, 314, 34), "Close", MUI_BTN_CANCEL, "Everything is kept. It is saved with the game's next save.") || in->pressed[MUI_BTN_CANCEL];
    // the chosen one
    g_window(mui_r(880, 24, 380, 652), SN_[g_cs]); int p;
    switch (g_cs) {
    case S_NAME: if (row_v(mui_r(884, 78, 372, 32), "Name", v, "Press to type a name, up to 10 letters.")) { u32 k = 0; for (; k < 10 && v[k] > 31 && v[k] < 127; k++) g_cnm[k] = v[k]; g_cnm[k] = 0; g_typing = 1; } break;
    case S_SEX: for (u32 i = 0; i < 2; i++) if (button(mui_r(892 + 180 * (float)i, 80, 176, 40), i ? "Male" : "Female", x != i, "Armor, hair and face change with it.") && x == i) {
            U8(in_, C_SEX) = (u8)!i; GF(0x26F660u, in_); g_cparts |= 7; cust_changed(); break; }
        break;
    case S_FACE: face_section(pl, in_); break;
    case S_SKIN: cust_color(pl, in_, 5, 78, "Color"); {
            static const u32 TN[12] = {0xFFE9DC, 0xF8DCC8, 0xEFD5BE, 0xE6C0A0, 0xD8A988, 0xC89470, 0xB07C58, 0x966444, 0x7C5038, 0x623E2C, 0x4A2E22, 0x36221A}; float y = g_head(884, 326, 372, "Skin tones");
            for (u32 i = 0; i < 12; i++) { MuiRect r = mui_r(892 + 59.6f * (float)(i % 6), y + 40 * (float)(i / 6), 56, 36); g_box(r.x - 1, r.y - 1, r.w + 2, r.h + 2, hot(r) ? G_KEY : G_BLACK); g_box(r.x + 2, r.y + 2, r.w - 4, r.h - 4, im(TN[i], 1)); if (press(r, "Puts this tone on.")) { if (g_cs3 >= 0) { g_live[g_cs3][0].pz &= 0x7F; g_livesave = 60; } cust_col(pl, in_, 5, TN[i]); g_cedit = ~0u; } }
        } break;
    case S_EYES: if ((p = cust_grid(80, 10, U8(in_, C_EYES), 99, "Puts this eye color on.")) >= 0) { U8(in_, C_EYES) = (u8)p; GF(0x2886E4u, pl); cust_changed(); } break;
    case S_FEAT: if ((p = cust_grid(80, 15, U8(in_, C_FEAT), 14, "Puts this on the face.")) >= 0) {
            int def = GF(0x26F3E0u, in_, 7) & 1; U8(in_, C_FEAT) = (u8)p; if (p < 14 && def) { u32 c; GF(0x26F228u, &c, in_, 7); GF(0x26F958u, in_, 7, &c, 1, 0); g_cedit = ~0u; } GF(0x2886E4u, pl); GF(0x289AE0u, pl); cust_changed(); }
        if (U8(in_, C_FEAT) < 14) cust_color(pl, in_, 7, 206, "Color"); break;
    case S_VOICE: { u32 m = vmgr(); if (m && !g_cvoice) { GF(0x4EE444u, m); g_cvoice = 1; }
        if ((p = cust_grid(80, 20, U8(in_, C_VOICE) - 1u, 99, "Takes this voice and plays it. Press again to hear another sound.")) >= 0) { if (U8(in_, C_VOICE) != p + 1) { U8(in_, C_VOICE) = (u8)(p + 1); g_cvn = 0; cust_changed(); } if (m) GF(0x4EE8ACu, m, g_cvn++ % 7); }
        if (m) GF(0x4EE55Cu, m, U8(in_, C_VOICE), x); } break;
    case S_HAIR: hair_section(pl, in_); break;
    case S_CLOTH: if ((p = cust_grid(80, 7, U8(in_, C_CLOTH), 99, "Puts these clothes on.")) >= 0) {
            int def = GF(0x26F3E0u, in_, 8) & 1; U8(in_, C_CLOTH) = (u8)p; if (def) { u32 c; GF(0x26F228u, &c, in_, 8); GF(0x26F958u, in_, 8, &c, 1, 0); g_cedit = ~0u; } g_coff = 1; g_cparts |= 4; cust_changed(); }
        cust_color(pl, in_, 8, 168, "Color"); break;
    case S_BODY: {
        static const char *const L[2][BS_N] = {{0, "Chest", "Waist", "Hips", "Thighs", "Calves"}, {"Online figure", "Bust", "Waist", "Hips", "Thighs", "Calves"}}; float y = 80; int *b = g_bv[x];
        if (row(mui_r(884, y, 372, 32), "Use this figure", g_bon, "Off: everyone has the game's own figure. The sliders are kept.")) { g_bon ^= 1; reshape(0); body_changed(1); }
        y += 40; if (button(mui_r(892, y, x ? 177 : 356, 30), x ? "Game's figure" : "Back to the game's figure", 0, "Puts every slider back.")) { for (int i = 0; i < BS_N; i++) b[i] = PRE_GU[i]; body_changed(x); }
        if (x && button(mui_r(1071, y, 177, 30), "Online figure", 0, "The proportions of Monster Hunter Online.")) { for (int i = 0; i < BS_N; i++) b[i] = PRE_ON[i]; g_bon = 1; body_changed(x); }
        y += 42; for (int i = 0; i < BS_N; i++) if (L[x][i]) { if (slider_i(y, L[x][i], &b[i], B_LO[i], B_HI[i], 11 + i, "Body and armor change together.")) { g_bon = 1; body_changed(x); } y += 34; }
        } break;
    }
    if (close) { cust_end(pl); page_close(); return; }
    static const Hint HK[4] = {{MUI_GLYPH_RSTICK, -1, "Turn, up and down"}, {MUI_BTN_L2, MUI_BTN_R2, "Zoom"}, {MUI_BTN_L1, MUI_BTN_R1, "Section"}, {MUI_BTN_CONFIRM, -1, "Choose"}}; strip(HK, 4, 0);
    pointer_draw(0xFFFFFFFFu);
}
