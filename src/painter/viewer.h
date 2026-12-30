// The player viewer: the game's own hunter preview (the figure of the Smithy and the item box) in a window of our pages, on a plain
// backdrop. The hunter in town stays as he is; the figure wears the target set, the looks worn, or the clothing. One viewer lives as long
// as pages are open. alloc 0x4AB984, ctor 0x4AB9C0, init 0x4ABD14, state +0x3C (1 start, 2 runs, 3 stop, 0 done), update 0x4AD0E8 each
// frame, delete 0x4ABCE0; mode 0x11: over the game's interface, place = entry 2 of the table at 0x162B8D0.
#define VW_RECT 0x162B8D4u
#define VW_BACK 0u   // the viewer itself clears nothing: the see-through sheet behind the figure is a picture of the game's interface (back_draw)
#define VW_SMGR 0x1838D80u
static u32 g_vwend, g_vwn, g_vwcool, g_vwrun, g_voff, g_vlook, g_vfix; static short g_vrold[4]; static u32 g_vron;
static MuiRect g_vr, g_vrc;   // where it is on the page, set by the page that is up; the one the viewer was made with (the game reads it once)
static float g_vyaw = 0, g_vz = 1, g_vzw = 1, g_vh = 88, g_vhw = 88;
static int vtrying(void) { return g_open == 4 ? !g_view : g_view == 2; }
static void vw_place(int on) {
    short *r = (short *)(T + VW_RECT + 4); if (on && !g_vron) { for (u32 i = 0; i < 4; i++) g_vrold[i] = r[i]; g_vron = 1; }
    if (on) { r[0] = (short)g_vrc.x; r[1] = (short)g_vrc.y; r[2] = (short)g_vrc.w; r[3] = (short)g_vrc.h; } else if (g_vron) { for (u32 i = 0; i < 4; i++) r[i] = g_vrold[i]; g_vron = 0; }
    u32 g = U32(T + 0x184D750u, 0); if (ok(g)) U32(g, 6 * 0x1B0 + 0x4C) = on ? VW_BACK : 0;
}
static void vw_reset(void) { g_vyaw = 0; g_vz = g_vzw = 1; g_vh = g_vhw = 88; }
static void vw_turn(const MuiInput *in, float tx) {   // right stick: turn, up and down; L2 / R2 closer
    float rx = fabs_(in->rx) > 0.15f ? in->rx : 0, ry = fabs_(in->ry) > 0.15f ? in->ry : 0; g_vyaw += (rx * 2.6f * g_dt + tx * 0.012f) * 10430.378f; if (g_vyaw < 0) g_vyaw += 65536; if (g_vyaw >= 65536) g_vyaw -= 65536;
    if (in->held[MUI_BTN_R2]) g_vzw *= 1 - 1.2f * g_dt; if (in->held[MUI_BTN_L2]) g_vzw *= 1 + 1.2f * g_dt; if (g_wheel) g_vzw *= g_wheel > 0 ? 0.87f : 1.15f; if (g_vzw < 0.25f) g_vzw = 0.25f; if (g_vzw > 1.4f) g_vzw = 1.4f;
    g_vhw += ry * 90 * g_dt; if (g_vhw < 10) g_vhw = 10; if (g_vhw > 190) g_vhw = 190; if (in->pressed[MUI_BTN_R3]) vw_reset();
    float k = 6 * g_dt; if (k > 1) k = 1; g_vz += (g_vzw - g_vz) * k; g_vh += (g_vhw - g_vh) * k;
}
static void vw_camera(u32 v, u32 pv) {
    u32 c = U32(v, 4); if (!ok(c)) return; float px = F32(pv, 0x40), py = F32(pv, 0x44), pz = F32(pv, 0x48), d = 350 * g_vz;
    static u32 said; if (!said) { said = 1; forge_log(1, "[zonepaint] viewer camera fov %d eye %d %d %d target %d %d %d hunter %d %d %d", (int)F32(c, 0x3C), (int)F32(c, 0x40), (int)F32(c, 0x44), (int)F32(c, 0x48), (int)F32(c, 0x60), (int)F32(c, 0x64), (int)F32(c, 0x68), (int)px, (int)py, (int)pz); }
    F32(c, 0x3C) = 36; F32(c, 0x40) = px; F32(c, 0x44) = py + g_vh + 0.06f * d; F32(c, 0x48) = pz + d; F32(c, 0x60) = px; F32(c, 0x64) = py + g_vh; F32(c, 0x68) = pz;
    U32(pv, N_YAW) = U32(pv, N_YAW2) = U32(v, 0xA8) = (u32)g_vyaw & 0xFFFF;
}
static void vw_dress(u32 pl, u32 pv) {   // makes the figure look as wanted, one thing after the other
    u32 a = U32(pl, 0x13C4), b = U32(pv, 0x13C4), d = 0; static u32 n; if (!ok(a) || !ok(b) || !parts_free(pv)) return;
    if (g_vfix && !(--g_vfix % 12)) { GF(0x2886E4u, pv); GF(0x289AE0u, pv); }
    if (U8(a, C_HAIR) != U8(b, C_HAIR)) d |= 1; if (U8(a, C_FACE) != U8(b, C_FACE)) d |= 2; if (U8(a, C_CLOTH) != U8(b, C_CLOTH)) d |= 4; if (U8(a, C_SEX) != U8(b, C_SEX)) d |= 7;
    for (u32 o = 0x4D4; o < 0x514; o += 4) if (U32(a, o) != U32(b, o)) { U32(b, o) = U32(a, o); d |= 8; }
    if (d) { g_vlook |= d & 7; if (d & 7) g_vfix = 48; if (d & 4) { g_vd |= 0x1F; g_vs = 0; if (g_voff) g_voff = 2; } GF(0x2886E4u, pv); GF(0x289AE0u, pv); }
    if (g_vlook & 1) { if (GF(OFF_REQ, pv, 5, U8(b, C_HAIR)) & 1) g_vlook &= ~1u; return; }
    if (g_vlook & 2) { if (GF(OFF_REQ, pv, 6, U8(b, C_FACE)) & 1) g_vlook &= ~2u; return; }
    g_vlook = 0;
    if (g_coff && g_voff != 1) { GF(0x289FB0u, pv); g_voff = 1; g_vfix = 36; g_flp[1] = 0; return; }
    if (!g_coff && g_voff) { U8(pv, N_BARE) &= (u8)~0x1F; g_voff = 0; g_vd |= 0x1F; g_vs = 0; g_vfix = 36; }
    if (g_vd & 32) {
        for (u32 s = 7; s < 9; s++) { u32 part = U32(pv, PARTS + 4 * s), f, m = g_asked[s][2]; if (!ok(part) || !m) continue; if (look_req(pv, s, m, &f) != U32(part, PART_LOADED) && !(GF(OFF_REQ, pv, s, m) & 1)) return; }
        g_vd &= ~32u; return;
    }
    if (g_coff) { g_vd = 0; return; } if (!g_vd) return;
    if (!g_vs) { U32(pv, N_EQUIP) |= g_vd << 1; g_vs = 1; n = 4; return; }
    if (n) { n--; return; }
    for (u32 p = 0; p < 5; p++) if (g_vd >> p & 1) {   // the same model of the other gender: another one in between
        u32 s = P2S[p], part = U32(pv, PARTS + 4 * s), m = ok(part) ? U32(part, PART_LOADED) : ~0u;
        if (m < 0x1000 && flips(pv, s, m) != (g_flp[1] >> s & 1)) { if (req_plain(pv, s, m == 1 ? 2 : 1)) { U32(pv, N_EQUIP) |= 2u << p; n = 4; } return; }
        g_vd &= ~(1u << p);
    }
    g_vs = 0;
}
static void vw_step(u32 pl) {   // every frame
    int want = pl && (g_open == 3 || g_open == 4); if (g_vwcool) g_vwcool--; static u32 was; if (g_open != was) { was = g_open; g_vr.w = 0; } int moved = g_vw && g_vr.w > 0 && (g_vr.x != g_vrc.x || g_vr.w != g_vrc.w || g_vr.h != g_vrc.h); if (moved) want = 0;
    if (want && !g_vw && !g_vwcool && g_vr.w > 0) {
        u32 v = GF(0x4AB984u, 0x690, 0x10); if (v) v = GF(0x4AB9C0u, v); if (!ok(v)) { g_vwcool = 120; return; }
        g_vrc = g_vr; vw_place(1); U32(v, 0x24) = 0x11; U32(v, 0x48) = U32(v, 0x4C) = U32(v, 0x50) = U32(v, 0x54) = 0; U8(v, 0x35) = 1; GF(0x4ABD14u, v); U32(v, 0x3C) = 1;
        g_vw = v; g_vwend = g_vwn = g_vwrun = 0; g_vd = 0x3F; g_vs = 0; g_voff = 0; g_vlook = 0; g_vfix = 24; g_flp[1] = 0; forge_log(1, "[zonepaint] viewer %08X", v);
    }
    if (!g_vw) return;
    u32 st = U32(g_vw, 0x3C); g_vwn++;
    if (!want && !g_vwend && (st == 2 || g_vwn > 600)) { g_vwend = 1; g_vwn = 0; if (st == 2) U32(g_vw, 0x3C) = 3; }
    if (!g_vwend) { u32 mh = menu_hunter(); if (mh != g_pvh) { g_pvh = mh; if (mh) { u32 i = U32(mh, 0x13C4); forge_log(1, "[zonepaint] viewer hunter %08X info %08X", mh, i); } } vw_place(1); if (st == 2) { if (g_open == 3) U32(g_vw, 0x44) &= ~2u; else U32(g_vw, 0x44) |= 2; } }   // (bit 1: with the weapon)
    GF(0x4AD0E8u, g_vw); st = U32(g_vw, 0x3C);
    if (!g_vwend && st == 2) { u32 mh = menu_hunter(); g_pvh = mh; if (mh) { vw_camera(g_vw, mh); vw_dress(pl, mh); if (g_vwrun < 1000) g_vwrun++; } }
    if (g_vwend) { g_pvh = 0; if (st == 0 || g_vwn > 300) { GF(0x4ABCE0u, g_vw); g_vw = 0; g_vwcool = 12; vw_place(0); forge_log(1, "[zonepaint] viewer gone (%u)", st); } }
}
// The sheet behind the figure: ImGui draws over the figure, so this one goes through the game's interface, which is drawn before it. A picture
// object of our own (laid out like cGUIObjTexture) shows a white spot of the item icon sheet in our color at the window's place; it is drawn
// with the interface's own function (0xA4FC9C) in the place of the first layout of each frame; the layouts themselves are left out while a page is up.
static struct { unsigned long long id; u32 res, wait; } g_sh_[12];   // (monicon.h)
static unsigned long long sheet(u32 s); static void *g_olay;
static u32 g_bko[0x140 / 4], g_bkt[0x40 / 4], g_bks, g_bkf;
static void back_draw(u32 l, u32 c) {
    if (!g_bkf || !g_vw || g_vwend || g_vwrun < 8) return; u32 res = g_sh_[0].res, cx = U32(c, 4); if (!g_sh_[0].id || !ok(res) || !ok(cx)) return;
    u32 q = (u32)g_bko, t = (u32)g_bkt;
    if (!g_bks) { U32(q, 0xC0) = 0x07000000u; U32(q, 0xCC) = 1 << 4; g_bks = 1; forge_log(1, "[zonepaint] backdrop on layout %08X", l); }
    g_bkf = 0; float w = (float)(int)(U32(cx, 0xCC) - U32(cx, 0xC4)), h = (float)(int)(U32(cx, 0xD0) - U32(cx, 0xC8)); if (w < 1 || h < 1) return;
    u32 f = U32(cx, 0x54), e; U32(cx, 0x54) = f | 2; if (f & 0x80) { e = cx + 0x30CEC + U32(cx, 0x64) * 12; U32(e, 0) = 0x2D6; U32(e, 4) = U32(cx, 0x18B4); U32(e, 8) = U32(cx, 0x18B8); U32(cx, 0x64)++; }   // the screen set up as the layouts do it (0x919CFC), in dots
    u32 al = GF(0x86A438u, 2), m = (U32(cx, 0x14) + al - 1) & (0u - al), n = U32(U32(U32(cx, 8), 0xB58), 0x18) & 0xFFFF; n = (((al - 1 + n * 4) & (0u - al)) + 15) & ~15u; U32(cx, 0x14) = m;
    if (U32(cx, 0x18) < m + n) { GF(0x882674u, cx, n); m = U32(cx, 0x14); } U32(cx, 0x14) = m + n; U32(cx, 0x18B4) = m; U32(cx, 0x154) |= 1; if (!m) return; F32(m, 0) = 2 / w; F32(m, 4) = -2 / h; F32(m, 8) = -1; F32(m, 12) = 1; U32(cx, 0x54) &= ~2u;
    F32(c, 0xC0) = F32(c, 0xC4) = 0; F32(c, 0xC8) = 1; F32(c, 0xCC) = 1; U32(cx, 0x164) &= 0x1F;   // order: with the interface's front layouts; the numbers of the early ones are under the town
   
    for (u32 i = 0; i < 16; i++) F32(q, 0x10 + 4 * i) = i % 5 ? 0 : 1; F32(q, 0x40) = (g_vrc.x + g_vrc.w * 0.5f) / 1280 * w; F32(q, 0x44) = (g_vrc.y + g_vrc.h) / 720 * h; F32(q, 0x48) = 2072;   // (this deep, as the balloons over people; at 0 nothing shows)
    U32(q, 0x54) = 0x02000001;
    F32(q, 0xB4) = g_vrc.w / 1280 * w; F32(q, 0xB8) = g_vrc.h / 720 * h; U32(q, 0xA0) = 9;   // (placed by the middle of the lower edge)
    for (u32 i = 0; i < 4; i++) U32(q, 0xA4 + 4 * i) = G_BODY; U32(q, 0xC0) |= 0x07000000u;
    U32(t, 4) = 0; U32(t, 8) = 0; F32(t, 0x10) = F32(t, 0x14) = 0; F32(t, 0x18) = F32(t, 0x1C) = 1; F32(t, 0x20) = 1.0f / 512; F32(t, 0x24) = 1.0f / 1024; U32(t, 0x28) = res; U32(q, 0x104) = t; F32(q, 0x10C) = 44; F32(q, 0x110) = 46; F32(q, 0x114) = 52; F32(q, 0x118) = 54;   // (the sheet as the game counts it, 512 x 1024)
   
    U32(c, 0x10) = 0; GF(0xA4FC9Cu, q, c); U32(c, 0x10) = 0;
}
static void vw_frame(MuiRect r, const char *title) {   // the window the figure stands in; the game draws what is inside
    g_vr = mui_r(r.x + 4, r.y + 4, r.w - 8, r.h - 8); g_box(r.x, r.y, r.w, 4, G_LINE); g_box(r.x, r.y + r.h - 4, r.w, 4, G_LINE); g_box(r.x, r.y, 4, r.h, G_LINE); g_box(r.x + r.w - 4, r.y, 4, r.h, G_LINE);
    if (g_vwrun < 8 || !g_vw || g_vwend || g_vrc.x != g_vr.x || g_vrc.w != g_vr.w) { g_box(r.x + 4, r.y + 4, r.w - 8, r.h - 8, G_BODY); mui_text(r.x + r.w * 0.5f, r.y + r.h * 0.5f, 15, g_mui_th->text_dim, MUI_CENTRE, "One moment..."); }
    (void)title; sheet(0); g_bkf = 1;
}
