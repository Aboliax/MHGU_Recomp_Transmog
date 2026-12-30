// The Pigments page: 100 numbered places on the left, the chosen one's name and colours on the right (pigment.h has what a pigment is).
static u32 g_back, g_psel, g_pst, g_pg, g_pdel;   // the page to go back to, 0 none; the chosen place, its step, the shown twenty; asked once to delete
static u32 g_edit = ~0u;   // the step the colour field shows
static void pig_changed(void) { g_psave = 60; }
static void pig_open(int from) { g_back = (u32)from; g_open = 2; g_coff = 0; g_edit = ~0u; g_typing = g_pdel = 0; g_drag = 0; g_msg = ""; }
static void pig_close(void) { g_typing = 0; g_drag = 0; if (g_psave > 1) g_psave = 1; if (g_back) { g_open = g_back; g_back = 0; g_msg = ""; } else page_close(); }
static void pig_forget(u32 i) {   // a deleted pigment comes off every zone: its place may get another one
    live_forget(i); if (!lock()) return;
    u32 any = 0; for (u32 o = 0; o + EH <= g_stn; o += EH + r32(g_st + o + 32)) for (u32 z = 0; z < NZ; z++) if ((g_st[o + EP + z] & 0x7F) == i + 1) { g_st[o + EP + z] = 0; any = 1; }
    unlock(); for (u32 z = 0; z < NZ; z++) if ((g_pz[z] & 0x7F) == i + 1) g_pz[z] = 0; for (u32 u = 0; u < UNDO; u++) for (u32 z = 0; z < NZ; z++) if ((g_unp[u][z] & 0x7F) == i + 1) g_unp[u][z] = 0;
    if (any) g_save = 60;
}
static char *num1(char *o, u32 h) { u32 v = (h + 5) / 10; if (v > 99) *o++ = (char)('0' + v / 100); *o++ = (char)('0' + v / 10 % 10); *o++ = '.'; *o++ = (char)('0' + v % 10); *o = 0; return o; }   // hundredths as 1.5
static int slider(float y, const char *s, u16 *v, u32 max, u32 step, int id, int pct, const char *help) {
    MuiRect b = mui_r(810, y + 9, 350, 10); char t[12]; mui_text(660, y + 5, 15, 0xFFFFFFFFu, MUI_LEFT, s);
    if (press(mui_r(800, y, 370, 28), help)) g_drag = (u32)id;
    int ch = 0; if (g_drag == (u32)id) { float u = (g_px - b.x) / b.w; u = u < 0 ? 0 : u > 1 ? 1 : u; u32 n = (u32)(u * (float)max / (float)step + 0.5f) * step; if (n != *v) { *v = (u16)n; ch = 1; } }
    float f = (float)*v / (float)max * b.w; g_box(b.x - 2, b.y - 2, b.w + 4, b.h + 4, G_LINE); g_box(b.x, b.y, b.w, b.h, G_BLACK); g_box(b.x, b.y, f, b.h, hot(mui_r(800, y, 370, 28)) || g_drag == (u32)id ? G_KEY : G_GOLD); g_box(b.x + f - 3, b.y - 4, 6, b.h + 8, 0xFFFFFFFFu);
    if (pct) { char *o = mui_itoa(t, *v); while (*o) o++; o[0] = '%'; o[1] = 0; } else { char *o = num1(t, *v); o[0] = ' '; o[1] = 's'; o[2] = 0; }
    mui_text(1248, y + 5, 15, G_TITLE, MUI_RIGHT, t); return ch;
}
// the list in the painter, where the colour field is otherwise: eight a page. The number of the pressed one, -1: the pigments page is wanted
static int pig_pick(float x, float y, float w, u32 pz) {
    static u32 pg; u32 n = 0, sel = pz & 0x7F; int got_ = 0; for (u32 i = 0; i < NPIG; i++) n += g_pig[i].n != 0;
    u32 pages = n ? (n + 7) / 8 : 1; if (pg >= pages) pg = pages - 1;
    if (!n) mui_text(x + w * 0.5f, y + 40, 15, 0xFFFFFFFFu, MUI_CENTRE, "No pigments yet.");
    for (u32 i = 0, k = 0; i < NPIG; i++) {
        if (!g_pig[i].n) continue; u32 at = k++; if (at / 8 != pg) continue; at &= 7;
        MuiRect r = mui_r(x + (float)(at & 1) * (w * 0.5f), y + 26 * (float)(at >> 1), w * 0.5f - 2, 24); int h = hot(r);
        g_box(r.x, r.y, r.w, r.h, h ? G_GOLD : sel == i + 1 ? G_HEAD : GC(24, 13, 12, 255)); g_box(r.x + 3, r.y + 3, 24, 18, G_BLACK); g_box(r.x + 5, r.y + 5, 20, 14, im(pig_see(&g_pig[i]), 1));
        mui_text_fit(r.x + 33, r.y + 4, 14, sel == i + 1 && !h ? G_TITLE : 0xFFFFFFFFu, r.w - 38, g_pig[i].name);
        if (press(r, "Uses this pigment here.")) got_ = (int)i + 1;
    }
    char t[12], *o = mui_itoa(t, (int)pg + 1); while (*o) o++; *o++ = ' '; *o++ = '/'; *o++ = ' '; mui_itoa(o, (int)pages);
    if (button(mui_r(x, y + 106, 40, 24), "<", 0, "The pigments before.")) pg = pg ? pg - 1 : pages - 1; mui_text(x + 72, y + 110, 14, 0xFFFFFFFFu, MUI_CENTRE, t);
    if (button(mui_r(x + 104, y + 106, 40, 24), ">", 0, "The next pigments.")) pg = (pg + 1) % pages;
    return button(mui_r(x + 178, y + 106, w - 178, 24), "Edit pigments", 0, "Opens the list of pigments. Closing it brings you back here.") ? -1 : got_;
}
// typing a name: a keyboard to point at, or a real one
static int name_key(MuiRect r, const char *s, int g, const char *help) { return g_kb ? button(r, s, 0, help) : button_k(r, s, g, help); }   // (on a keyboard the letters type)
static const char *g_nt = "Name";
static int name_page(const MuiInput *in, char *name, u32 max) {   // -> bit 0 changed, bit 1 done
    static const char *const R[4] = {"1234567890", "qwertyuiop", "asdfghjkl'", "zxcvbnm-.&"}; static u32 up = 1; const float ox = g_open == 4 ? 176 : g_open == 2 ? 40 : 0;   // (beside the player viewer)
    u32 n = 0; int ch = 0; while (name[n]) n++;
    char add = 0; int del = 0, done = 0; MuiRect win = mui_r(330 + ox, 150, 540, 330); g_window(win, g_nt);
    g_box(348 + ox, 206, 504, 34, G_BLACK); g_box(350 + ox, 208, 500, 30, GC(24, 13, 12, 255)); mui_text(360 + ox, 215, 18, 0xFFFFFFFFu, MUI_LEFT, name);
    if ((u32)(g_t * 2) & 1) g_box(362 + ox + mui_text_w(18, name), 213, 2, 20, G_KEY);
    for (u32 j = 0; j < 4; j++) for (u32 i = 0; i < 10; i++) { char c = R[j][i], t[2] = {c, 0}; if (up && c >= 'a' && c <= 'z') t[0] = (char)(c - 32); if (button(mui_r(348 + ox + 50.6f * (float)i, 252 + 38 * (float)j, 48, 35), t, 0, "")) add = t[0]; }
    if (name_key(mui_r(348 + ox, 410, 112, 34), "Shift", MUI_BTN_WEST, "") || (!g_kb && in->pressed[MUI_BTN_WEST])) up ^= 1;
    if (name_key(mui_r(462 + ox, 410, 146, 34), "Space", MUI_BTN_NORTH, "") || (!g_kb && in->pressed[MUI_BTN_NORTH])) add = ' ';
    if (name_key(mui_r(610 + ox, 410, 120, 34), "Delete", MUI_BTN_CANCEL, "") || (!g_kb && in->pressed[MUI_BTN_CANCEL])) del = 1;
    if (name_key(mui_r(732 + ox, 410, 120, 34), "Done", MUI_BTN_PLUS, "") || (!g_kb && in->pressed[MUI_BTN_PLUS])) done = 1;
    int sh = forge_input_isKeyDown(225) || forge_input_isKeyDown(229);
    for (u32 k = 4; k < 30; k++) if (forge_input_isKeyPressed(k)) add = (char)((sh ? 'A' : 'a') + k - 4);
    for (u32 k = 30; k < 40; k++) if (forge_input_isKeyPressed(k)) add = R[0][k - 30];
    if (forge_input_isKeyPressed(44)) add = ' '; if (forge_input_isKeyPressed(45)) add = '-'; if (forge_input_isKeyPressed(42)) del = 1; if (forge_input_isKeyPressed(40) || forge_input_isKeyPressed(41)) done = 1;
    if (add && n < max) { name[n] = add; name[n + 1] = 0; up = add == ' '; ch = 1; }
    if (del && n) { name[n - 1] = 0; if (n == 1) up = 1; ch = 1; }
    if (done) { n = 0; while (name[n]) n++; while (n && name[n - 1] == ' ') name[--n] = 0; up = 1; ch = 3; }
    return ch;
}
static void pig_page(void) {
    const MuiInput *in = keys(); float tx, ty; pointer(in, &tx, &ty); if (!g_holdb) g_drag = 0; u32 was = g_typing;
    if (was) { if (g_psel < NPIG) { Pig *p = &g_pig[g_psel]; int r = name_page(in, p->name, 20); if (r & 1) pig_changed(); if (r & 2) { if (!p->name[0]) pig_name(p->name, g_psel); g_typing = 0; } } pointer_draw(0xFFFFFFFFu); return; }
    // the places
    static const char *const PT[5] = {"1 - 20", "21 - 40", "41 - 60", "61 - 80", "81 - 100"};
    g_window(mui_r(20, 24, 616, 652), "Pigments");
    for (u32 i = 0; i < 5; i++) if (button(mui_r(28 + 120.4f * (float)i, 74, 118.4f, 28), PT[i], g_pg == i, "Shows these places.")) g_pg = i;
    for (u32 k = 0; k < 20; k++) {
        u32 i = g_pg * 20 + k; Pig *p = &g_pig[i]; MuiRect r = mui_r(28 + 301 * (float)(k / 10), 112 + 39 * (float)(k % 10), 299, 37); int h = hot(r); char t[6];
        g_box(r.x, r.y, r.w, r.h, h ? G_GOLD : g_psel == i ? G_HEAD : GC(24, 13, 12, 255)); mui_itoa(t, (int)i + 1); mui_text(r.x + 32, r.y + 10, 14, g_mui_th->text_dim, MUI_RIGHT, t);
        if (p->n) { g_box(r.x + 38, r.y + 6, 34, 25, G_BLACK); g_box(r.x + 40, r.y + 8, 30, 21, im(pig_see(p), 1)); mui_text_fit(r.x + 80, r.y + 10, 14, g_psel == i && !h ? G_TITLE : 0xFFFFFFFFu, r.w - 82, p->name); }
        else mui_text(r.x + 80, r.y + 10, 14, h ? 0xFFFFFFFFu : g_mui_th->text_dim, MUI_LEFT, "Empty");
        if (press(r, p->n ? "Choose this pigment to change it." : "Makes a new pigment here.")) {
            if (!p->n) { memset(p, 0, sizeof *p); pig_name(p->name, i); p->n = 2; p->s[0] = (PStep){0xE03C3C, 100, 50, 100, 0}; p->s[1] = (PStep){0x3C78E0, 100, 50, 100, 0}; pig_changed(); }
            g_psel = i; g_pst = 0; g_edit = ~0u; g_pdel = 0;
        }
    }
    Pig *p = &g_pig[g_psel]; u32 len = p->n ? pig_len(p) : 0;
    // one round of it from left to right, and where it is now
    g_box(28, 510, 600, 84, G_BLACK);
    if (p->n) {
        for (u32 i = 0; i < 63; i++) { float o[3]; pig_at(p, len * i / 63, o); g_box(32 + 8.3f * (float)i, 514, 8.4f, 76, im(pig_rgb(o), 1)); }
        if (len && p->n > 1) g_box(32 + 520 * (float)(g_ms / 10 % len) / (float)len, 514, 3, 76, 0xFFFFFFFFu);
        g_box(560, 514, 64, 76, im(pig_see(p), 1));
        if (button(mui_r(28, 604, 299, 32), "Copy", 0, "Puts a copy into the next empty place.")) {
            u32 i = 0; while (i < NPIG && g_pig[i].n) i++;
            if (i == NPIG) g_msg = "All 100 places are taken."; else { cp((u8 *)&g_pig[i], (u8 *)p, sizeof *p); g_psel = i; g_pg = i / 20; g_edit = ~0u; g_pdel = 0; g_msg = "Copied."; pig_changed(); }
        }
        if (button(mui_r(329, 604, 299, 32), g_pdel ? "Really delete?" : "Delete", (int)g_pdel, "Takes the pigment off the list and off every zone that uses it.")) { if (g_pdel) { p->n = 0; pig_forget(g_psel); g_pdel = 0; g_msg = "Deleted."; pig_changed(); } else g_pdel = 1; }
        else if (g_click) g_pdel = 0;
    }
    p = &g_pig[g_psel];
    // the chosen one
    g_window(mui_r(648, 24, 612, 652), "Pigment"); const float x = 660, w = 588; float y;
    if (p->n) {
        if (g_pst >= p->n) g_pst = p->n - 1;
        if (row_v(mui_r(652, 74, 604, 30), "Name", p->name, "Press to type a name.")) { char d[24]; pig_name(d, g_psel); if (streq(d, p->name)) p->name[0] = 0; g_typing = 1; }   // (its first name goes away by itself)
        y = g_head(652, 112, 604, "Colors, one after the other");
        for (u32 i = 0; i < NSTEP; i++) {
            MuiRect r = mui_r(x + 34 + 65 * (float)i, y, 63, 30); int h = hot(r), on = i < p->n; char d[2] = {on ? (char)('1' + i) : '+', 0};
            if (i > p->n) { g_box(r.x + 1, r.y + 1, r.w - 2, r.h - 2, G_LINE); g_box(r.x + 3, r.y + 3, r.w - 6, r.h - 6, GC(24, 13, 12, 255)); continue; }
            g_box(r.x - 1, r.y - 1, r.w + 2, r.h + 2, on && g_pst == i ? G_KEY : h ? 0xFFFFFFFFu : G_BLACK); g_box(r.x + 1, r.y + 1, r.w - 2, r.h - 2, on ? im(p->s[i].rgb, 1) : GC(24, 13, 12, 255));
            if (on) mui_text(r.x + 32.5f, r.y + 8, 14, G_BLACK, MUI_CENTRE, d); mui_text(r.x + 31.5f, r.y + 7, 14, 0xFFFFFFFFu, MUI_CENTRE, d);
            if (press(r, on ? "Choose this color to change it." : "Adds another color, up to eight.")) { if (!on) { p->s[i] = p->s[i - 1]; p->n++; pig_changed(); } g_pst = i; }
        }
        key(x, y + 4, 22, MUI_BTN_L1); key(x + w - key_w(22, MUI_BTN_R1), y + 4, 22, MUI_BTN_R1);
        if (in->pressed[MUI_BTN_L1]) g_pst = g_pst ? g_pst - 1 : p->n - 1; if (in->pressed[MUI_BTN_R1]) g_pst = (g_pst + 1) % p->n;
        if (button(mui_r(x, y + 38, w, 26), "Remove this color", 0, "A pigment keeps at least one color.")) { if (p->n > 1) { for (u32 i = g_pst; i + 1 < p->n; i++) p->s[i] = p->s[i + 1]; p->n--; if (g_pst >= p->n) g_pst = p->n - 1; g_edit = ~0u; pig_changed(); } }
        y = g_head(652, 220, 604, "This color"); PStep *s = &p->s[g_pst];
        if (g_edit != (g_psel << 8 | g_pst)) { g_edit = g_psel << 8 | g_pst; to_hsv(s->rgb); }
        if (picker(x, y, w)) { s->rgb = hsv(g_h, g_s, g_v); pig_changed(); }
        y += 140;
        if (slider(y, "Strength", &s->str, 300, 5, 5, 1, "100% is the color itself. More makes it brighter, less makes it darker.")) pig_changed();
        if (slider(y + 32, "Hold", &s->hold, 1000, 10, 6, 0, "How long this color stays.")) pig_changed();
        if (slider(y + 64, "Fade to next", &s->fade, 1000, 10, 7, 0, "How long it takes to turn into the next color.")) pig_changed();
    } else { mui_text(954, 280, 15, 0xFFFFFFFFu, MUI_CENTRE, "This place is empty."); mui_text(954, 304, 15, 0xFFFFFFFFu, MUI_CENTRE, "Press it on the left to make a pigment."); }
    if (button_k(mui_r(x, 632, w, 32), g_back == 3 ? "Back to Customization" : g_back ? "Back to the painter" : "Close", MUI_BTN_CANCEL, "Everything is kept.") || in->pressed[MUI_BTN_CANCEL]) { pig_close(); return; }
    static const Hint HK[2] = {{MUI_BTN_CONFIRM, -1, "Choose"}, {MUI_BTN_L1, MUI_BTN_R1, "Color"}}; strip(HK, 2, 0);
    pointer_draw(0xFFFFFFFFu);
}
