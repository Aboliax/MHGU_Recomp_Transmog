// Looks: what the hunter seems to wear. Nothing in the save changes: the game asks which piece a worn record looks like (0x13F060, the
// place its own fused armor goes through) and gets the look's piece; the weapon's look goes in at the model request. A piece can be the
// other gender's: the hunter's sex is answered the other way round only while that one part is asked for and loaded. The looks of
// other players come in through netlook.h. Per character: what is worn, and the target set that is only tried on.
#define F_LOOKS ":/looks.bin"
typedef struct { u16 id; u8 sex, on; u32 nh; } Look;   // on: 0 nothing chosen, 1 the look; sex 0 male, 1 female; nh: its name, to find it again
typedef struct { Look a[2][5], w[2][16]; char name[24]; } Chr;   // [0] worn, [1] target set; armor helm, body, arms, waist, legs; a weapon for each class
static Chr g_ch3[3]; static int g_cs3 = -1; static int g_cslast = -1; static u32 g_vw, g_pvh, g_vd, g_vs, g_lsave, g_lkd, g_lkw, g_lpl, g_pvi, g_pvs, g_flp[2]; static void *g_o_piece, *g_o_sexq, *g_o_part, *g_o_prev;
static char g_sname[3][24];   // the names in the save
static const u8 P2S[5] = {4, 0, 1, 2, 3}; static const char *const PF[5] = {"helm", "body", "arm", "wst", "leg"};
static u32 got(u32 o) { u32 g = U32(T + o, 0), m = g > T && g < T + 0x4000000u ? U32(g, 0) : g; return ok(m) ? m : 0; }   // (a global, or the pointer to one)
static u32 vc_(u32 o, u32 v) { return ((u32 (*)(u32))U32(U32(o, 0), v))(o); }
static u32 gear(u32 type, u32 id) { u32 m = got(0x1838BCCu), o = m && id ? GF(0x13C208u, m, type, id) : 0; return ok(o) && U32(o, 0) - T < 0x4000000u ? o : 0; }
static int trying(void) { return g_open == 1 && g_view == 2; }   // is the target set on the hunter in town: only for the painter, which paints what he wears
static int vtrying(void);
static Look *look_of(Chr *c, u32 p, u32 cl, int tr) {   // p 0-4 armor, 5 weapon of class cl
    Look *t = p < 5 ? &c->a[1][p] : &c->w[1][cl & 15], *w = p < 5 ? &c->a[0][p] : &c->w[0][cl & 15]; return tr && t->on ? t : w;
}
static Look *rem_look(u32 pl, u32 p); static u32 rem_piece(u32 rec); static void rem_flip(u32 pl, u32 slot, u32 y);   // netlook.h
// After a loading screen the hunter is a new object, and the game asks for its pieces before looks_step has seen it: the character is known
// by then (the one from before the loading, else the one Character Select showed last), so the look goes on at once and the real gear never shows.
static int g_cskeep = -1; static u32 g_adopted;
static void adopt(void) {
    if (g_lpl) return; u32 pl = hunter(), in_ = pl ? U32(pl, 0x13C4) : 0; if (!ok(in_) || !U8(in_, C_NAME)) return;
    int c = g_cskeep >= 0 ? g_cskeep : g_cslast; if (c < 0) return; const char *nm = g_cskeep >= 0 ? g_ch3[c].name : g_sname[c]; if (!nm[0]) return;
    for (u32 i = 0; i < 23; i++) { if ((u8)nm[i] != U8(in_, C_NAME + i)) return; if (!nm[i]) break; }
    g_flp[0] = 0; g_cs3 = c; g_adopted = pl; g_lpl = pl;
#ifdef ZP_TEST
    forge_log(1, "[zonepaint] TEST adopted %d", c);
#endif
}
static Look *look_for(u32 pl, u32 p) {   // of the hunter here, of the one on Character Select, or of another player's
    if (!ok(pl)) return 0; adopt();
    if (pl == g_lpl) return g_cs3 < 0 ? 0 : look_of(&g_ch3[g_cs3], p, wclass(pl), trying());
    if (g_pvh && pl == g_pvh) return g_cs3 < 0 ? 0 : look_of(&g_ch3[g_cs3], p, wclass(pl), vtrying());
    if (!g_lpl && g_pvi && U32(pl, 0x13C4) == g_pvi) return look_of(&g_ch3[g_pvs], p, wclass(pl), 0);
    return rem_look(pl, p);
}
static u32 look_model(Look *l, u32 p, u32 cl) { u32 o = l && l->on == 1 ? gear(p < 5 ? p + 1 : 7 + cl, l->id) : 0; return o ? vc_(o, 0x30) : 0; }
static u32 real_sex(u32 pl) { u32 i = U32(pl, 0x13C4); return ok(i) ? U8(i, C_SEX) == 1 : 0; }
static int has_file(u32 fem, u32 model, u32 p) {   // is there such a piece for that gender
    static u32 c[128]; if (!model) return 0; if (model >= 748) return 1; u32 k = 1u << 31 | fem << 20 | p << 16 | model, h = (model * 5 + p + fem * 67) & 127; if ((c[h] & ~(1u << 30)) == k) return c[h] >> 30 & 1;
    char b[64], *o = b; for (const char *s = "app:/nativeNX/arc/player/com/"; *s;) *o++ = *s++; *o++ = fem ? 'f' : 'm'; *o++ = '/'; *o++ = (char)('0' + model / 100); *o++ = (char)('0' + model / 10 % 10); *o++ = (char)('0' + model % 10); *o++ = '/';
    for (const char *s = PF[p]; *s;) *o++ = *s++; for (const char *s = ".arc"; (*o++ = *s++);) {}
    u32 f, y = !_ZN2nn2fs8OpenFileEPNS0_10FileHandleEPKci(&f, b, 1); if (y) _ZN2nn2fs9CloseFileENS0_10FileHandleE(f); c[h] = k | y << 30; return (int)y;
}
static u32 flips(u32 pl, u32 slot, u32 model) {   // does this part come from the other gender
    for (u32 p = 0; p < 5; p++) if (P2S[p] == slot) { Look *l = look_for(pl, p); return l && l->on == 1 && l->sex != real_sex(pl) && look_model(l, p, 0) == model && has_file(l->sex, model, p); }
    return 0;
}
// The color a piece has by itself goes into the hunter's data, and that is what other players get: there the real gear answers (dcol_hook), and
// only what is put on the surfaces here is the look's (put_hook, while paint_look is under way for this part).
static void *g_o_dcol, *g_o_put; static volatile u32 g_real, g_pcsp, g_pcpart, g_pccol;   // (stack places tell our own calls from another thread's)
static int under(u32 sp, u32 n) { volatile u32 here = 0; u32 d = sp - (u32)&here; (void)here; return sp && d < n; }
u32 dcol_hook(u32 out, u32 in_, u32 i, u32 d) { volatile u32 here = 0; u32 was = g_real; g_real = (u32)&here; u32 r = ((u32 (*)(u32, u32, u32, u32))g_o_dcol)(out, in_, i, d); g_real = was; return r; }
// The surfaces colour() holds at white (whiteout: the picked color alone, no armor pigment under it), as the places of their 0x16D values.
static u32 held(u32 part, u32 *o, u32 *q) {   // q: where a matching one (match.h) has its own words, 0 the others: slot * 64 + material + 1
    u32 n = 0; for (u32 w = 0; w < 6; w++) { u32 any = 0; for (u32 s = 0; s < 5; s++) { any |= g_ovra[9 * w + s][0] | g_ovra[9 * w + s][1]; for (u32 i = 0; !any && i < 64; i++) any |= g_packa[9 * w + s][i][0]; } u32 pl = any ? row_pl(w) : 0; if (pl) for (u32 s = 0; s < 5; s++) if (U32(pl, PARTS + 4 * s) == part && U32(part, PART_BUSY) <= 1) for (u32 i = 0; i < 64; i++) if ((g_ovra[9 * w + s][i >> 5] >> (i & 31) & 1) || g_packa[9 * w + s][i][0]) { u32 m = mat_at(part, i), v = m ? param(m, 0x16D) : 0; if (v && n < 64) { q[n] = g_packa[9 * w + s][i][0] ? (9 * w + s) * 64 + i + 1 : 0; o[n++] = v; } } }
    return n;
}
static void unpig(const u32 *v, const u32 *q, u32 n) {
    for (u32 i = 0; i < n; i++) if (q[i]) { u32 s = (q[i] - 1) / 64, m = (q[i] - 1) % 64; if (F32(v[i], 4) <= 1.0f) for (u32 k = 0; k < 3; k++) g_capa[s][m][k] = F32(v[i], 4 + 4 * k); for (u32 k = 0; k < 4; k++) U32(v[i], 4 * k) = g_packa[s][m][k]; } else for (u32 k = 1; k < 4; k++) F32(v[i], 4 * k) = 1.0f;
}
static void *g_o_pupd;
static int sm_orphan(u32 w);
void pupd_hook(u32 part) {   // uPlParts' own update, every frame: here the game puts a pulsing pigment (from the EX deviants) on anew, with a light of its own (+0xC0)
    if (sm_orphan(part)) return;
    u32 v[64], q[64], n = ok(part) ? held(part, v, q) : 0; float was[64][3];
    for (u32 i = 0; i < n; i++) for (u32 k = 0; k < 3; k++) { was[i][k] = F32(v[i], 0xC0 + 4 * k); F32(v[i], 0xC0 + 4 * k) = -1.0f; }
    ((void (*)(u32))g_o_pupd)(part);
    for (u32 i = 0; i < n; i++) for (u32 k = 0; k < 3; k++) F32(v[i], 0xC0 + 4 * k) = F32(v[i], 0xC0 + 4 * k) == -1.0f ? was[i][k] : 0.0f;   // (untouched: the surface's own light stays)
    unpig(v, q, n);
}
u32 put_hook(u32 part, u32 rgba, u32 kind, u32 d) {
    u32 c = g_pccol; if (kind == 3 && part == g_pcpart && under(g_pcsp, 0x400)) rgba = (u32)&c; u32 r = ((u32 (*)(u32, u32, u32, u32))g_o_put)(part, rgba, kind, d); if (kind == 3 && ok(part)) { u32 v[64], q[64], n = held(part, v, q); unpig(v, q, n); }
    return r;
}
static void paint_look(u32 pl, u32 s, void *orig) {
    u32 in_ = ok(pl) ? U32(pl, 0x13C4) : 0, c = 0; volatile u32 here = 0;
    if (s < 5 && ok(in_) && look_for(pl, s < 4 ? s + 1 : 0) && U8(in_, 0x4D4) != 15 && !(U8(pl, N_BARE) >> s & 1) && U32(in_, 0x504) >> (16 + s) & 1) {
        ((u32 (*)(u32, u32, u32))g_o_dcol)((u32)&c, in_, s); g_pccol = c; g_pcpart = U32(pl, PARTS + 4 * s); g_pcsp = (u32)&here;
    }
    ((void (*)(u32, u32))orig)(pl, s); if (g_pcsp == (u32)&here) g_pcsp = 0;
}
u32 piece_hook(u32 eq, u32 rec) {
    u32 (*orig)(u32, u32) = (u32 (*)(u32, u32))g_o_piece; if (under(g_real, 0x400)) return orig(eq, rec); adopt(); u32 in_ = g_lpl && ok(g_lpl) ? U32(g_lpl, 0x13C4) : g_pvi;
    int vw = 0; if (g_pvh) { u32 a = U32(g_pvh, 0x13C4), b = g_vw + 0x124; if (ok(a) && rec - a < 0x200) { in_ = a; vw = 1; } else if (rec - b < 0x200) { in_ = b; vw = 1; } }
    if (ok(in_)) { u32 d = rec - (in_ + 0x18), i = d / 0x2C; if (d < 7 * 0x2C && i * 0x2C == d && i > 0 && i < 6) { Chr *c = g_lpl ? g_cs3 < 0 ? 0 : &g_ch3[g_cs3] : &g_ch3[g_pvs]; Look *l = c ? look_of(c, i - 1, 0, vw ? vtrying() : g_lpl && trying()) : 0; u32 o = l && l->on == 1 ? gear(i, l->id) : 0; if (o) return o; } }
    u32 o = rem_piece(rec); return o ? o : orig(eq, rec);
}
u32 sexq_hook(u32 pl) { u32 s = ((u32 (*)(u32))g_o_sexq)(pl); return g_fnow == pl ? s ^ 1 : s; }
void part_hook(u32 pl, u32 slot, u32 part) {
    void (*orig)(u32, u32, u32) = (void (*)(u32, u32, u32))g_o_part; u32 w = pl == g_lpl ? 0 : 1, m = ok(part) ? U32(part, 0x137C) : ~0u, y = slot < 5 && m < 0x1000 && flips(pl, slot, m);
    if (slot < 5 && m != ~0u && (!w || !g_lpl || pl == g_pvh)) { if (y) g_flp[w] |= 1u << slot; else g_flp[w] &= ~(1u << slot); }
    if (w && m != ~0u) rem_flip(pl, slot, y);
    if (!y) { orig(pl, slot, part); return; }
    g_fnow = pl; orig(pl, slot, part); g_fnow = 0;
}
u32 prev_hook(u32 mgr, u32 slot, u32 info) {   // Character Select takes a character's figure out of the save
    if (slot < 3) { g_cslast = (int)slot; g_cskeep = -1; u32 mh = menu_hunter(); g_pvi = mh ? U32(mh, 0x13C4) : 0; g_pvs = slot; u32 img = ok(mgr) ? U32(mgr, 0x28) : 0; for (u32 k = 0; ok(img) && k < 3; k++) { u32 a = img + U32(img, 0x10 + 4 * k); for (u32 i = 0; i < 24; i++) g_sname[k][i] = U8(img, 4 + k) ? (char)U8(a, i) : 0; } } return ((u32 (*)(u32, u32, u32))g_o_prev)(mgr, slot, info);
}
static u32 look_req(u32 pl, u32 slot, u32 model, u32 *flip) {   // (from req_hook) the model that goes on
    *flip = slot < 5 && flips(pl, slot, model); if (slot < 7) return model;
    u32 cl = wclass(pl); if (cl > 14 || (slot == 8 && cl == 13)) return model; Look *l = look_for(pl, 5); u32 m = look_model(l, 5, cl); return m ? m : model;
}

// ---- names: the texts the game has loaded, any language
#define TY_TEXT 0x242BB29Au
static u32 table(const char *name, u32 type, int text) {
    static const char *const L[] = {"eng\\", "fre\\", "ger\\", "ita\\", "spa\\", "", "loc\\", "jpn\\"}, *const S[] = {"_eng", "_fre", "_ger", "_ita", "_spa", "", "_jpn"};
    for (u32 i = 0; i < 8; i++) for (u32 j = text ? 0 : 5; j < (text ? 7u : 6u); j++) { char b[80], *o = b; for (const char *s = L[i]; *s;) *o++ = *s++; for (const char *s = name; *s;) *o++ = *s++; for (const char *s = S[j]; *s;) *o++ = *s++; *o = 0; u32 r = res_find(jam(b), type); if (ok(r)) { forge_log(1, "[zonepaint] %s", b); return r; } }
    return 0;
}
static const char *str_of(u32 t, u32 i) { u32 n = ok(t) ? U32(t, 0x88) : 0, a = n ? U32(t, 0x98) : 0; if (i >= n || !ok(a)) return ""; u32 s = U32(a, 4 * i); return s >= 0x03000000u ? (const char *)s : ""; }
static u32 g_tser, g_titm, g_twpn, g_twcl = 99;
static void names_get(u32 cl) {
    if (!ok(g_tser)) g_tser = table("table\\armorSeriesData", TY_TEXT, 1); if (!ok(g_titm)) g_titm = table("table\\itemData", TY_TEXT, 1);
    if (cl != g_twcl || !ok(g_twpn)) { char b[32] = "table\\weapon00MsgData"; b[12] = (char)('0' + cl / 10); b[13] = (char)('0' + cl % 10); g_twpn = table(b, TY_TEXT, 1); g_twcl = cl; }
}
static const char *gear_name(u32 p, u32 id) { const char *s = p < 5 ? str_of(g_tser, id * 10 + p) : str_of(g_twpn, id * 6); return s[0] == '(' || s[0] == '-' || streq(s, "DUMMY") ? "" : s; }
static u32 nhash(const char *s) { u32 h = 5381; for (; *s; s++) h = h * 33 + (u8)*s; return h; }

// ---- the save file: "ZLK1" and the three characters
static int save_looks(void) { if (!io_begin(F_LOOKS)) return 0; w32(g_io, 0x314B4C5A); cpw(g_io + 4, g_ch3, sizeof g_ch3); u32 e = io_write(4 + sizeof g_ch3); forge_fs_unmountSaveData(); forge_log(e ? 2 : 1, "[zonepaint] looks saved: %X", e); return !e; }
static void load_looks(void) { if (!io_begin(F_LOOKS)) return; u32 n = io_read(); forge_fs_unmountSaveData(); if (n == 4 + sizeof g_ch3 && r32(g_io) == 0x314B4C5A) cpw(g_ch3, g_io + 4, sizeof g_ch3); for (u32 i = 0; i < 3; i++) { g_ch3[i].name[23] = 0; for (u32 k = 0; k < 5; k++) if (g_ch3[i].a[1][k].on > 1) g_ch3[i].a[1][k].on = 0; for (u32 k = 0; k < 16; k++) if (g_ch3[i].w[1][k].on > 1) g_ch3[i].w[1][k].on = 0; }   // (2 was "own gear" until 0.15)
    forge_log(1, "[zonepaint] looks: %u bytes", n); }
static void look_refind(Look *l, u32 p) {   // added gear can get another number when a mod changes: the name decides
    if (l->on != 1 || !l->nh || nhash(gear_name(p, l->id)) == l->nh) return;
    u32 n = U32(p < 5 ? g_tser : g_twpn, 0x88) / (p < 5 ? 10 : 6); for (u32 i = 1; i < n; i++) if (nhash(gear_name(p, i)) == l->nh) { forge_log(1, "[zonepaint] look %u moved to %u", l->id, i); l->id = (u16)i; return; }
    forge_log(2, "[zonepaint] look %u is gone", l->id); l->on = 0;
}
static void who_is(u32 pl) {   // which of the three characters this is: by the name in the save image, else the one Character Select showed last
    u32 in_ = U32(pl, 0x13C4), hit = 0; if (!ok(in_) || !U8(in_, C_NAME)) return; g_cs3 = -1;
    for (u32 k = 0; k < 3; k++) { u32 i = 0; if (!g_sname[k][0]) continue; while (i < 24 && (u8)g_sname[k][i] == U8(in_, C_NAME + i) && g_sname[k][i]) i++; if (i == 24 || (!g_sname[k][i] && !U8(in_, C_NAME + i))) hit |= 1u << k; }
    g_cs3 = g_cslast >= 0 && (!hit || hit >> g_cslast & 1) ? g_cslast : hit & 1 ? 0 : hit & 2 ? 1 : hit & 4 ? 2 : -1;
    forge_log(1, "[zonepaint] this is character %d (names %X, shown last %d)", g_cs3 + 1, hit, g_cslast + 1); if (g_cs3 < 0) return;
    Chr *c = &g_ch3[g_cs3]; if (!hit) { memset(c, 0, sizeof *c); memset(g_live[g_cs3], 0, 8); g_livesave = 60; forge_log(1, "[zonepaint] a new character: no looks"); }
    for (u32 i = 0; i < 23; i++) c->name[i] = (char)U8(in_, C_NAME + i);
    names_get(wclass(pl)); if (ok(g_tser)) for (u32 s = 0; s < 2; s++) for (u32 p = 0; p < 5; p++) look_refind(&c->a[s][p], p);
    if (ok(g_twpn)) for (u32 s = 0; s < 2; s++) look_refind(&c->w[s][wclass(pl) & 15], 5);
    g_lkd = 0x1F; g_lkw = 1;
}
static int looks_busy(void) { return g_lkd || g_lkw || g_step; }
static u32 g_lks;
static void looks_changed(void) { g_lks = 0; g_lkd = 0x1F; g_lkw = 1; g_vd = 0x3F; g_vs = 0; }
static void looks_step(u32 pl) {   // every frame: puts on what is not on yet, one thing after the other
    static u32 was, wt, wcl; if (!pl) { if (g_cs3 >= 0) g_cskeep = g_cs3; g_lpl = g_adopted = 0; g_cs3 = -1; g_flp[0] = 0; was = 0; return; }
    if (pl != g_lpl) { adopt(); if (pl != g_lpl) { if (g_lpl) g_flp[0] = 0; g_lpl = pl; } }
    if (pl != was) { was = pl; g_lkd = 0x1F; g_lkw = 1; if (g_adopted != pl) g_flp[0] = 0; else if (g_cskeep < 0) g_cs3 = -1; }   // (a character's first time: who_is also looks up its gear by name)
    if (g_cs3 < 0) { static u32 w; if (w) { w--; return; } who_is(pl); if (g_cs3 < 0) { w = 60; return; } g_cskeep = g_cs3; }
    u32 t = (u32)trying(), cl = wclass(pl); if (t != wt || cl != wcl) { wt = t; if (cl != wcl) { wcl = cl; g_lkw = 1; if (g_lkw && ok(g_tser)) { names_get(cl); Chr *c = &g_ch3[g_cs3]; for (u32 s = 0; ok(g_twpn) && cl < 15 && s < 2; s++) look_refind(&c->w[s][cl], 5); } } else looks_changed(); }
    if (!g_lkd && !g_lkw) return; if (g_step || !parts_free(pl)) return;
    static u32 n; Chr *c = &g_ch3[g_cs3];
    if (g_lkw) {
        for (u32 s = 7; s < 9; s++) { u32 part = U32(pl, PARTS + 4 * s), f; if (g_asked[s][0] != pl || !ok(part)) continue; u32 m = g_asked[s][1]; if (look_req(pl, s, m, &f) != U32(part, PART_LOADED) && !(GF(OFF_REQ, pl, s, m) & 1)) return; }
        g_lkw = 0; return;
    }
    if (!g_lks) { U32(pl, N_EQUIP) |= g_lkd << 1; g_lks = 1; n = 12; return; }
    if (n) { n--; return; }
    for (u32 p = 0; p < 5; p++) if (g_lkd >> p & 1) {   // the same model of the other gender: the game sees nothing to do, so it is taken off and put on
        u32 s = P2S[p], part = U32(pl, PARTS + 4 * s); g_lkd &= ~(1u << p); if (!ok(part)) continue; u32 m = U32(part, PART_LOADED); Look *l = look_of(c, p, cl, (int)t); (void)l;
        if (m < 0x1000 && flips(pl, s, m) != (g_flp[0] >> s & 1)) { reload(s); return; }
    }
    g_lks = 0;
}
