// The picture next to a set: the monster it is made from (the game's own monster names and icons; monsters other mods add come from the
// icon registry's list when there is one), or else its main material as the item box shows it.
typedef struct { u32 w[4]; u16 ui; u8 n, x; } Mon; static Mon g_mon[420]; static u32 g_mnn, g_mnt; static u8 g_itm[4096 * 2]; static u32 g_itmn;
static u32 tex_load(const char *path) { u32 g = U32(T + 0x1839450u, 0), m = g > T && g < T + 0x4000000u ? U32(g, 0) : 0; return ok(m) ? ((u32 (*)(u32, u32, const char *, u32))U32(U32(m, 0), 0x30))(m, T + 0x21255D0u, path, 1) : 0; }
static unsigned long long sheet(u32 s) {   // 0 items, 1 / 2 the game's monsters, 3.. pages of added ones
    static const u32 view[10] = {8, 0, 0, 0, 0, 0, 0x05040302}; if (s > 11) return 0; if (g_sh_[s].id) return g_sh_[s].id; if (g_sh_[s].wait) { g_sh_[s].wait--; return 0; } g_sh_[s].wait = 60; u32 r = g_sh_[s].res;
    if (!ok(r)) {
        if (s == 0) r = table("GUI\\99_texture\\HD_cmn_icon_GSM_NOMIP", 0x241F5DEBu, 0); else if (s < 3) r = table(s == 1 ? "GUI\\99_texture\\HD_cmn_micon00_BM_MQ_NOMIP" : "GUI\\99_texture\\HD_cmn_micon01_BM_MQ_NOMIP", 0x241F5DEBu, 0);
        else { char p[32], f[64]; if (s == 3) cat_(p, "mhgu_de\\micon_sd"); else if (s == 4) cat_(p, "iconreg\\micon_sd"); else { cat_(p, "iconreg\\micon_p0_sd"); p[15] = (char)('0' + s - 4); } char *o = cat_(f, "app:/nativeNX/"); for (const char *q = p; *q; q++) *o++ = *q == '\\' ? '/' : *q; cat_(o, ".tex"); u8 h[4]; r = file_at(f, 0, h, 4) ? tex_load(p) : 0; if (!r) g_sh_[s].wait = 60000; }
        g_sh_[s].res = r;
    }
    u32 t = ok(r) ? U32(r, 0xD0) : 0; if (!ok(t) || U32(t, 0x3C) != t + 0x40 || !(U32(t, 0x40) | U32(t, 0x44))) return 0; g_sh_[s].wait = 0; return g_sh_[s].id = forge_graphics_registerTexture(t + 0x40, (u32)view);
}
static void sheets_drop(void) { for (u32 i = 0; i < 12; i++) { if (g_sh_[i].id) forge_graphics_unregisterTexture(g_sh_[i].id); g_sh_[i].id = 0; g_sh_[i].wait = 0; } }   // (the pictures stay loaded)
static void sprite(u32 s, float x, float y, float w, float u0, float v0, float u1, float v1, u32 c) {
    MuiTexRef r = {0, 0, sheet(s)}; if (!r.id) return; ImDrawList_PushTexture(g_mui_dl, r); ImDrawList_PrimReserve(g_mui_dl, 6, 4);
    ImDrawList_PrimQuadUV(g_mui_dl, (V2){MX(x), MY(y)}, (V2){MX(x + w), MY(y)}, (V2){MX(x + w), MY(y + w)}, (V2){MX(x), MY(y + w)}, (V2){u0, v0}, (V2){u1, v0}, (V2){u1, v1}, (V2){u0, v1}, c); ImDrawList_PopTexture(g_mui_dl);
}
static void ui_mon(float x, float y, float w, u32 ui) {
    u32 s, c; float rows; if (ui < 196) { s = 1 + ui / 98; c = ui % 98; } else { s = 3 + (ui - 196) / 49; c = (ui - 196) % 49; }
    { sheet(s); u32 r = g_sh_[s < 12 ? s : 0].res, tw = ok(r) ? U32(r, 0xDC) : 0; rows = tw ? 512.0f * (float)U32(r, 0xE0) / (float)tw : 1024; }   // (the sheets differ in shape: the game's second one is half as tall as its first)
    float u = (float)(c % 7) * 72 / 512, v = (float)(c / 7) * 72 / rows; sprite(s, x, y, w, u, v, u + 72.0f / 512, v + 72 / rows, 0xFFFFFFFFu);
}
static void ui_item(float x, float y, float w, u32 item) {
    static const u32 PAL[17] = {0xF5F5F5, 0xE1505C, 0x69BF83, 0x9FBBFF, 0xF7CF65, 0xC3A3D1, 0x9BDFF0, 0xF79A65, 0xF8889D, 0xADD56D, 0xAAAAAA, 0xC1972E, 0x57EBC7, 0x55893B, 0x990000, 0x003399, 0x660066};
    if (item >= g_itmn) return; u32 c = g_itm[item * 2], k = g_itm[item * 2 + 1]; float u = (float)(c % 10) * 48 / 512, v = (418 + (float)(c / 10) * 48) / 1024; sprite(0, x, y, w, u, v, u + 47.0f / 512, v + 46.0f / 1024, im(PAL[k < 17 ? k : 0], 1));
}
static void mon_add(const char *s, u32 ui) { if (g_mnn == 420 || !s[0]) return; Mon *m = &g_mon[g_mnn]; m->n = 0; m->ui = (u16)ui; for (u32 l; m->n < 4;) { u32 h = word(&s, &l); if (!l) break; if (l > 1) m->w[m->n++] = h; } if (m->n) g_mnn++; }
static u32 hex_(const char **p) { u32 v = 0; for (;; (*p)++) { char c = **p; if (c >= '0' && c <= '9') v = v * 16 + (u32)(c - '0'); else if ((c | 32) >= 'a' && (c | 32) <= 'f') v = v * 16 + (u32)((c | 32) - 'a' + 10); else return v; } }
static void mons_read(void) {
    if (g_mnn) return; u32 t = g_mnt = table("GUI\\06_msg\\monsterName", TY_TEXT, 1); if (!ok(t)) return;
    for (u32 k = 0; k < 137; k++) { const char *s = str_of(t, k); if (s[0] != '-' && s[0] != '?') mon_add(s, U32(T + 0x162E7F8u, 4 * k)); } u32 own = g_mnn;
    memset(g_io, 0, 65536); u32 f; if (!_ZN2nn2fs8OpenFileEPNS0_10FileHandleEPKci(&f, "app:/nativeNX/iconreg/cells.txt", 1)) {
        long long sz = 0; _ZN2nn2fs11GetFileSizeEPxNS0_10FileHandleE(&sz, f); if (sz > 0 && sz < 65000) _ZN2nn2fs8ReadFileENS0_10FileHandleExPvj(f, 0, g_io, (u32)sz); _ZN2nn2fs9CloseFileENS0_10FileHandleE(f);
        for (const char *s = (const char *)g_io; *s;) {
            const char *l = s, *q; while (*s && *s != '\n') s++; const char *e = s; if (*s) s++; if (*l == '#') continue; u32 ui = 0, id = 0, col = 0;
            for (q = l; q < e; q++) if (*q == ' ') { col++; if (col == 3) for (q++; *q >= '0' && *q <= '9'; q++) ui = ui * 10 + (u32)(*q - '0'); if (q < e && q[1] == 'd' && q[2] == 'o' && q[6] == '=') { const char *z = q + 9; id = hex_(&z); } }
            if (ui < 196 || !id) continue; u32 k = GF(0x55BDA4u, 0, id); if (k > 136 && k < 4096) mon_add(str_of(t, k), ui);
        }
    }
    if (file_at("app:/nativeNX/table/itemData.itm", 0, g_io, 8)) { u32 n = r32(g_io + 4); if (n > 4096) n = 4096; if (n * 44 + 8 < sizeof g_io && file_at("app:/nativeNX/table/itemData.itm", 0, g_io, n * 44 + 8)) { for (u32 i = 0; i < n; i++) { g_itm[2 * i] = g_io[8 + 44 * i + 0x10]; g_itm[2 * i + 1] = g_io[8 + 44 * i + 0x11]; } g_itmn = n; } }
    forge_log(1, "[zonepaint] %u monsters of the game, %u added, %u items", own, g_mnn - own, g_itmn);
}
static u32 set_pic(u32 b) {   // 1 + monster's icon, or 0x8000 + item, 0xFFFF nothing
    static const char GEN[] = "great king queen silver gold black white red blue green crimson purple golden emerald azure savage lord rusted old young hyper crystal blood orange violet flame aurora magma "; static u32 gen[32], gn; if (!gn) { u32 l; for (const char *s = GEN; gn < 32;) { u32 h = word(&s, &l); if (!l) break; gen[gn++] = h; } }
    Box *x = &g_bx[b]; u32 wh[96], wc[96], wn = 0, shp[128], best = 0xFFFF, bc = 0; memset(shp, 0, sizeof shp);
    #define WADD(S, C) for (const char *s_ = (S);;) { u32 l_, h_ = word(&s_, &l_); if (!l_) break; if (l_ < 2) continue; u32 i_ = 0; while (i_ < wn && wh[i_] != h_) i_++; if (i_ == wn) { if (wn == 96) continue; wh[wn] = h_; wc[wn++] = 0; } wc[i_] += (C); }
    WADD(x->name, 8); for (u32 p = 0; p < 6; p++) {
        u32 r = p < 5 ? x->row[p] != 0xFFFF ? pc(p, x->row[p]) : 0 : 0; if (p == 5 && (x->wpn == 0xFFFF || (x->has & 31))) break;
        for (u32 v = 0; v < 4; v++) { u32 m = p == 5 ? g_w3[x->wpn].m[v] : r ? rv(r, 0x20, v) : 0; if (!m) continue; WADD(str_of(g_titm, m * 2), 1); if (m < g_itmn) { u32 s = g_itm[2 * m] & 127, w = s == 14 || s == 9 || s == 6 ? 3 : 1; shp[s] += w; if (shp[s] > bc) { bc = shp[s]; best = m; } } }
    }
    { const char *t = "golden gold"; u32 l, h0 = word(&t, &l), h1 = word(&t, &l); for (u32 i = 0; i < wn; i++) if (wh[i] == h0) { u32 c = wc[i], j = 0; while (j < wn && wh[j] != h1) j++; if (j < wn) wc[j] += c; else if (wn < 96) { wh[wn] = h1; wc[wn++] = c; } break; } }   // (the Golden set is Gold Rathian's)
    float bs = 0; u32 bm = 0; for (u32 k = 0; k < g_mnn; k++) {
        Mon *m = &g_mon[k]; float s = 0; u32 real = 0; for (u32 i = 0; i < m->n; i++) { u32 j = 0; while (j < wn && wh[j] != m->w[i]) j++; if (j == wn) { s -= 0.6f; continue; } u32 g = 0; for (u32 q = 0; q < gn; q++) g |= gen[q] == m->w[i]; if (!g) real = 1; s += (wc[j] > 8 ? 8.0f + (float)(wc[j] - 8) * 0.1f : (float)wc[j]) * (g ? 0.5f : 1.0f); }
        if (real && s > bs + 0.01f) { bs = s; bm = k + 1; }
    }
#ifdef ZP_TEST
    { char t[200], *o = t; for (const char *q = x->name; *q && o < t + 40; q++) *o++ = *q; o = cat_(o, " | "); if (bm) for (u32 k = 0; k < 137; k++) if (U32(T + 0x162E7F8u, 4 * k) == g_mon[bm - 1].ui) { o = cat_(o, str_of(g_mnt, k)); break; } o = cat_(o, " | "); if (best != 0xFFFF) for (const char *q = str_of(g_titm, best * 2); *q && o < t + 180; q++) *o++ = *q; *o = 0; forge_log(1, "[zp] PIC %s | %d ui %u", t, (int)(bs * 100), bm ? g_mon[bm - 1].ui : 0); }
#endif
    return bm && bs > 3.5f ? 1u + g_mon[bm - 1].ui : best != 0xFFFF && best < 0x7000 ? 0x8000u + best : 0xFFFFu;
}
