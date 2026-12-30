// Pigments and glow for the hunter's own colors: skin, hair, features, clothing. The save keeps the game's plain colors; what is on top
// of them is kept here, for each of the three characters (custom.bin). The game puts its colors on the surfaces of a kind when
// something changes (0x53AE0C(part, rgba, kind)); the pigment's color of this moment goes on the same way every frame. Glow: the surface stays as it is
// and gives off light on top; whiteout.c 0.5 reads the color and the strength out of 0x16D's first value.
#define F_LIVE ":/custom.bin"
// Live (custpage.h): pz as a zone's (bit 7 in use, number from 1), glow 0-3
// g_live: skin, hair, features, clothing
static const u8 LKIND[4] = {2, 1, 4, 3};
static Live *live_of(u32 pl) { int c = pl == g_lpl || (g_pvh && pl == g_pvh) ? g_cs3 : !g_lpl && g_pvi && U32(pl, 0x13C4) == g_pvi ? (int)g_pvs : -1; return c < 0 ? 0 : g_live[c]; }
static Live g_rlive[4][4]; static Pig g_rlpig[4][4];   // the others' (netstyle.h), each with its own pigment
static void live_paint(u32 pl, u32 s) {   // after the game colored slot s
    if (s > 6 || !ok(pl)) return; Live *l = live_of(pl); int rm = l ? -1 : rem_of(pl); if (rm >= 0) l = g_rlive[rm]; u32 in_ = l ? U32(pl, 0x13C4) : 0, part = l ? U32(pl, PARTS + 4 * s) : 0; if (!ok(in_) || !ok(part) || U32(part, PART_BUSY) > 1) return;
    static u8 was[7][7]; u32 who = rm >= 0 ? 3 + (u32)rm : pl == g_lpl ? 0 : pl == g_pvh ? 1 : 2, any = 0, bare = s < 5 && (U8(pl, N_BARE) >> s & 1);
    for (u32 i = 0; i < 4; i++) {
        if ((i == 0 && s == 5) || (i == 1 && s != 5) || (i == 2 && s != 6) || (i == 3 && !bare)) continue;
        u32 c = U32(in_, C_COL + 4 * (5 + i)); const Pig *pig = rm >= 0 ? l[i].pz & 0x80 ? &g_rlpig[rm][i] : 0 : pig_on(l[i].pz) ? &g_pig[(l[i].pz & 0x7F) - 1] : 0; if (pig) { u32 r = pig_see(pig); c = (r >> 16 & 255) | (r & 0xFF00) | (r & 255) << 16 | 0xFF000000u; GF(0x53AE0Cu, part, &c, LKIND[i]); }
        if (!i) c = (c >> 1 & 0x7F7F7F) | 0xFF000000u;   // (skin is pale: at full light it would be a white shape)
        u32 g = WO ? l[i].glow & 3 : 0; if (!g && !(was[who][s] >> i & 1)) continue; any |= (u32)(g != 0) << i;
        u32 n = U32(part, 0xFC), v = g ? 0x42000000u | (c >> 1 & 0x7F) << 16 | (c >> 9 & 0x7F) << 9 | (c >> 17 & 0x7F) << 2 | g : 0;
        for (u32 k = 0; k < n && n < 65; k++) { u32 m = mat_at(part, k); if (!m || (U32(m, 0x18) >> 22 & 0xFF) != LKIND[i]) continue; u32 w = param(m, 0x16D); if (w) U32(w, 0) = v;
#ifdef ZP_TEST
            static u32 said; if (!(said >> (4 * (s == 5) + i) & 1)) { said |= 1u << (4 * (s == 5) + i); u32 q = param(m, 0x214); forge_log(1, "[zonepaint] TEST slot %u kind %u: 16D %08X 214 %08X, %d %d %d / %d %d %d", s, LKIND[i], w, q, w ? (int)(F32(w, 4) * 100) : -1, w ? (int)(F32(w, 8) * 100) : -1, w ? (int)(F32(w, 12) * 100) : -1, q ? (int)(F32(q, 0) * 100) : -1, q ? (int)(F32(q, 4) * 100) : -1, q ? (int)(F32(q, 8) * 100) : -1); }
#endif
        }
    }
    was[who][s] = (u8)any;
}
static int same_live(Live w[3][4]) { for (u32 i = 0; i < 24; i++) if (((u8 *)w)[i] != ((u8 *)g_live)[i]) return 0; return 1; }
static void live_step(u32 pl) {   // every frame, for whoever is on show
    static Live was[3][4]; static u32 back; if (!same_live(was)) { cp((u8 *)was, (u8 *)g_live, sizeof was); back = 2; } u32 mh = g_pvh ? g_pvh : pl ? 0 : menu_hunter();
    if (back && !--back) { if (pl && parts_free(pl)) GF(0x289AE0u, pl); if (mh && ok(U32(mh, 0x13C4)) && parts_free(mh)) GF(0x289AE0u, mh); }   // (a pigment taken off: the plain color again)
    for (u32 s = 0; s < 7; s++) { if (pl) live_paint(pl, s); if (mh) live_paint(mh, s); for (u32 i = 0; pl && i < 4; i++) { u32 o = rem_pl(i); if (o) live_paint(o, s); } }
}
static int save_live(void) { if (!io_begin(F_LIVE)) return 0; w32(g_io, 0x31435A5Au); cp(g_io + 4, (u8 *)g_live, sizeof g_live); u32 e = io_write(4 + sizeof g_live); forge_fs_unmountSaveData(); forge_log(e ? 2 : 1, "[zonepaint] custom colors saved: %X", e); return !e; }
static void load_live(void) { if (!io_begin(F_LIVE)) return; u32 n = io_read(); forge_fs_unmountSaveData(); if (n == 4 + sizeof g_live && r32(g_io) == 0x31435A5Au) cp((u8 *)g_live, g_io + 4, sizeof g_live); }
static void live_forget(u32 i) { for (u32 c = 0; c < 3; c++) for (u32 k = 0; k < 4; k++) if ((g_live[c][k].pz & 0x7F) == i + 1) { g_live[c][k].pz = 0; g_livesave = 60; } }
