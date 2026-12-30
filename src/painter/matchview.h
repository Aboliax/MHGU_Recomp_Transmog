// ---- the piece's pictures as pixels, and what the painter shows of them: a texture of ours for each zone and material that matches, as large
// as the picture (at most MXD) and with its smaller levels, as the game's own have. The room comes from the game's heap, 8 MB at a time
// when it is needed first, at most 32 MB; without room a texture has the small size (128).
#define MXP 8u         // pictures of one piece
#define MXT 16u        // textures of ours
#define MXM 48u        // they go into the view as materials from this number on
#define MXC 4u         // cut copies for the painter, and IVC for each item viewer behind them
#define MXN (MXT + MXC + 2 * IVC)
#define MXD 512u
#define MXH 4u         // pieces of room, each of 128 pages
#define MXG 0x10000u   // a page
#ifndef MXW
#define MXW 2048u      // 4 x 4 blocks painted a frame: 3 to 4 ms, and 8 frames for the largest picture
#endif
typedef struct { u32 w, h, sw, sh, bp, rawn; u8 *raw, *sm; } MPic;   // raw: the picture as it was in the file, 0 when it is small; sm: its pixels at the small size, RGBA8
typedef struct { u32 w, h, lev, k, n, pic; u8 *p; unsigned long long id[2]; u32 user, quick, full, cur, pos, still, w4[4], lin, cut; u8 z, m, on; } MTex;   // k: the level of the small size; id: all of it, the small levels alone
static struct { u8 *p; u32 map[4]; } g_mxh[MXH]; static u32 g_mxno, g_mxl;   // g_mxl: blocks left this frame
static struct { u32 gen, st, cur, off[MXP], cs[MXP], sz[MXP], done, lin[64], ref[64]; u8 pic[64]; char path[64]; MPic p[MXP]; } g_mxs;   // st: 0 not asked for, 1 reading, 2 there; pic: 1 + the picture of each material; cur: the one being read
static MTex g_mxt[MXN]; static u32 g_mxu, g_mxr;   // the painter's, its cut copies, the viewers'; g_mxu: there are some; g_mxr: whose turn it is
static unsigned long long g_nvn[(0x100 + (MXH + MXN) * 0x100) / 8];
#define MX_NVN(i) ((u32)g_nvn + 0x100 + (MXH + (i)) * 0x100)
#define NV(name) ((u32 (*)())g_gpa(g_dev, "nvn" name))
static int mx_chunk(u32 c) {
    if (g_mxh[c].p) return 1; if ((g_mxno >> c & 1) || !g_gpa || !g_dev) return 0; g_mxno |= 1u << c;
    u32 n = 128 * MXG, p = ((u32 (*)(u32))(T + 0x7AF3A0u))(n + 4096); if (!p) { forge_log(2, "[zonepaint] no more room to show matched colors (%u MB taken)", 8 * c); return 0; } p = (p + 4095) & ~4095u;
    u32 pb = (u32)g_nvn, po = pb + 0x100 + c * 0x100; u32 (*f[5])() = {NV("MemoryPoolBuilderSetDevice"), NV("MemoryPoolBuilderSetDefaults"), NV("MemoryPoolBuilderSetFlags"), NV("MemoryPoolBuilderSetStorage"), NV("MemoryPoolInitialize")};
    for (u32 i = 0; i < 5; i++) if (!f[i]) return 0;
    memset((void *)p, 0, n); f[0](pb, g_dev); f[1](pb); f[2](pb, 0x22u); f[3](pb, p, n); if (!(f[4](po, pb) & 1)) return 0;
    g_mxh[c].p = (u8 *)p; g_mxno &= ~(1u << c); forge_log(1, "[zonepaint] room for matched colors: %u MB", 8 * (c + 1)); return 1;
}
static int mx_room(void) { return mx_chunk(0); }
static u8 *mx_get(u32 n) {
    n = (n + MXG - 1) / MXG; if (!n || n > 128) return 0;
    for (u32 c = 0; c < MXH && mx_chunk(c); c++) for (u32 i = 0, k = 0; i < 128; i++) {
        k = g_mxh[c].map[i / 32] >> i % 32 & 1 ? 0 : k + 1; if (k == n) { for (u32 j = i + 1 - n; j <= i; j++) g_mxh[c].map[j / 32] |= 1u << j % 32; return g_mxh[c].p + (i + 1 - n) * MXG; }
    }
    return 0;
}
static void mx_put(u8 *p, u32 n) { for (u32 c = 0; p && c < MXH; c++) if (g_mxh[c].p && p >= g_mxh[c].p && p < g_mxh[c].p + 128 * MXG) for (u32 j = (u32)(p - g_mxh[c].p) / MXG, e = j + (n + MXG - 1) / MXG; j < e; j++) g_mxh[c].map[j / 32] &= ~(1u << j % 32); }
static void mp_free(MPic *s) { mx_put(s->raw, s->rawn); mx_put(s->sm, s->sw * s->sh * 4); memset(s, 0, sizeof *s); }
// the console's order of a picture: byte xb of line y (4 x 4 blocks: line of blocks), gw 64 byte columns wide, 8 << bh lines a block
static u32 gob(u32 xb, u32 y, u32 gw, u32 bh) { u32 g = y >> 3; return (((g >> bh) * gw + (xb >> 6)) << (9 + bh)) + ((g & ((1u << bh) - 1)) << 9) + (xb >> 5 & 1) * 256 + (y >> 1 & 3) * 64 + (xb >> 4 & 1) * 32 + (y & 1) * 16 + (xb & 15); }
static u32 gob_h(u32 h) { u32 b = 0; while (b < 4 && 8u << b < h) b++; return b; }
static u32 mt_size(u32 w, u32 h) { u32 g = (w * 4 + 63) / 64, b = gob_h(h), r = 8u << b; return g * 64 * r * ((h + r - 1) / r); }
static u32 mt_at(const MTex *t, u32 l) { u32 o = 0; for (u32 i = 0; i < l; i++) o += mt_size(t->w >> i ? t->w >> i : 1, t->h >> i ? t->h >> i : 1); return o; }
static void mt_free(MTex *t) { u32 i = (u32)(t - g_mxt); for (u32 j = 0; j < 2; j++) if (t->id[j]) forge_graphics_unregisterTexture(t->id[j]); if (t->p) { NV("TextureFinalize")(MX_NVN(i)); mx_put(t->p, t->n); } memset(t, 0, sizeof *t); }
static int mt_make(MTex *t, const MPic *s) {
    u32 tb = (u32)g_nvn + 0x80, tx = MX_NVN((u32)(t - g_mxt)); mt_free(t); static const char *const F[9] = {"nvnTextureBuilderSetDevice", "nvnTextureBuilderSetDefaults", "nvnTextureBuilderSetFlags", "nvnTextureBuilderSetSize2D", "nvnTextureBuilderSetFormat", "nvnTextureBuilderSetLevels", "nvnTextureBuilderSetStorage", "nvnTextureInitialize", "nvnTextureFinalize"}; u32 (*f[9])();
    for (u32 i = 0; i < 9; i++) if (!(f[i] = (u32 (*)())g_gpa(g_dev, F[i]))) return 0;
    for (u32 small = !s->raw; small < 2; small++) {
        t->w = small ? s->sw : s->w; t->h = small ? s->sh : s->h; t->k = 0; while (!small && t->w >> t->k > s->sw) t->k++; while (!small && t->h >> t->k > s->sh) t->k++; t->lev = 1; while (t->w >> t->lev || t->h >> t->lev) t->lev++; t->n = mt_at(t, t->lev); if ((t->p = mx_get(t->n))) break;
    }
    if (!t->p) return 0; u32 c = 0; while (c + 1 < MXH && !(g_mxh[c].p && t->p >= g_mxh[c].p && t->p < g_mxh[c].p + 128 * MXG)) c++;
    f[0](tb, g_dev); f[1](tb); f[2](tb, 0u); f[3](tb, t->w, t->h); f[4](tb, 0x25u); f[5](tb, t->lev); f[6](tb, (u32)g_nvn + 0x100 + c * 0x100, (u32)(t->p - g_mxh[c].p)); if (f[7](tx, tb) & 1) return 1;
    mx_put(t->p, t->n); memset(t, 0, sizeof *t); return 0;
}
static void mx_drop(void) { for (u32 i = 0; i < MXT; i++) mt_free(&g_mxt[i]); g_mxu = 0; }
static u32 mx_mat(u32 m) { return m >= MXM && m - MXM < MXT && g_mxt[m - MXM].on ? g_mxt[m - MXM].m : m; }
static unsigned long long mx_id(u32 m) { if (m < MXM || m - MXM >= MXT) return 0; MTex *t = &g_mxt[m - MXM]; return !t->on ? 0 : t->full || !t->k ? t->id[0] : t->id[1]; }
static u32 mx_rd(u32 off, u8 *b, u32 n) { return (u32)file_at(g_mxs.path, off, b, n); }
// a block of a picture: its four colors as 0xBBGGRR, the 16 numbers of them, the 16 alphas when a is given
static u32 mp_block(const u8 *b, u32 bp, u32 *v, u8 *a) {
    const u8 *c = b + bp - 8; u32 e0 = r16(c), e1 = r16(c + 2), ix = r32(c + 4), p[3], q[3]; p[0] = e0 >> 11; p[1] = e0 >> 5 & 63; p[2] = e0 & 31; q[0] = e1 >> 11; q[1] = e1 >> 5 & 63; q[2] = e1 & 31; int four = bp == 16 || e0 > e1;
    for (u32 j = 0; j < 3; j++) { p[j] = j == 1 ? p[j] << 2 | p[j] >> 4 : p[j] << 3 | p[j] >> 2; q[j] = j == 1 ? q[j] << 2 | q[j] >> 4 : q[j] << 3 | q[j] >> 2; }
    v[0] = p[0] | p[1] << 8 | p[2] << 16; v[1] = q[0] | q[1] << 8 | q[2] << 16; v[2] = v[3] = 0; for (u32 j = 0; j < 3; j++) { v[2] |= (four ? (2 * p[j] + q[j]) / 3 : (p[j] + q[j]) / 2) << 8 * j; if (four) v[3] |= (p[j] + 2 * q[j]) / 3 << 8 * j; }
    if (!a) return ix; if (bp == 8) { for (u32 i = 0; i < 16; i++) a[i] = !four && (ix >> 2 * i & 3) == 3 ? 0 : 255; return ix; }
    u32 x = b[0], y = b[1]; u8 l[8] = {(u8)x, (u8)y}; for (u32 z = 2; z < 8; z++) l[z] = (u8)(x > y ? ((8 - z) * x + (z - 1) * y) / 7 : z < 6 ? ((6 - z) * x + (z - 1) * y) / 5 : z == 6 ? 0 : 255);
    for (u32 h = 0; h < 2; h++) { u32 n = (u32)b[2 + 3 * h] | (u32)b[3 + 3 * h] << 8 | (u32)b[4 + 3 * h] << 16; for (u32 i = 0; i < 8; i++) a[8 * h + i] = l[n >> 3 * i & 7]; }
    return ix;
}
static u32 mp_texel(const u8 *raw, u32 bp, u32 w, u32 h, u32 x, u32 y) { u32 v[4]; u8 a[16]; u32 i = (y & 3) * 4 + (x & 3), ix = mp_block(raw + gob(x / 4 * bp, y / 4, ((w + 3) / 4 * bp + 63) / 64, gob_h((h + 3) / 4)), bp, v, a); return v[ix >> 2 * i & 3] | (u32)a[i] << 24; }
static int mp_take(MPic *s) {   // what suggest.h has just read
    SgT *t = &Sgt; s->w = s->sw = t->w; s->h = s->sh = t->h; s->bp = t->fmt == 0x13 ? 8 : 16; s->raw = t->o == Sgcap ? 0 : t->o; s->rawn = t->capn; while (s->sw > 128 || s->sh > 128) { s->sw /= 2; s->sh /= 2; } if (!s->sw) s->sw = 1; if (!s->sh) s->sh = 1;
    s->sm = mx_get(s->sw * s->sh * 4); if (!s->sm) { mp_free(s); return 0; }
    for (u32 y = 0; y < s->sh; y++) for (u32 x = 0; x < s->sw; x++) ((u32 *)s->sm)[y * s->sw + x] = mp_texel(t->o, s->bp, s->w, s->h, x * s->w / s->sw, y * s->h / s->sh);
    return 1;
}
static u8 *mp_room(u32 n) { return mx_get(n); }
static void mp_open(u32 (*rd)(u32, u8 *, u32), u32 off, u32 cs, u32 sz) { sg_open(rd, off, cs, sz); Sgroom = mp_room; Sgt.dim = MXD; }
static void mp_lost(void) { if (Sgt.o && Sgt.o != Sgcap) mx_put(Sgt.o, Sgt.capn); Sgt.o = Sgcap; }   // what was being read is not wanted any more
// painting: the picture's colors -> ours (w: match.h's request, 0: as they are); cut: 0 solid, 1 + the alpha the game leaves pixels out below, 999: blended
// How much of a pixel matches only depends on the picked color and the reaches, so that is kept (k, v: the same colors come again and
// again); the rest is whole numbers, as the target or the armor pigment can change every frame.
static struct { MForm f; float tab[256]; u32 on, w[4], lin, cut, lum[3][256], a[3][256], g[3], t[3], sk, k[4096]; u16 v[4096]; } g_mpt;   // lum, sk: 16 bits after the point; a: the rest's color, g: gray instead, t: the target, 8 after the point
static void pt_set(const u32 *w, u32 lin, u32 cut) {
    u32 on = w ? 1 : 2, fresh = g_mpt.on != 1 || g_mpt.lin != lin; g_mpt.cut = cut; g_mpt.on = on; if (!w) return; if (!fresh && g_mpt.w[0] == w[0] && g_mpt.w[1] == w[1] && g_mpt.w[2] == w[2] && g_mpt.w[3] == w[3]) return;
    MForm *f = &g_mpt.f; float k0 = f->kl, h0 = f->hr, b0 = f->hb, l0 = f->rl, c0 = f->rc, s0 = f->soft; u32 x0 = f->swap; mk_open(w, f); g_mpt.lin = lin; for (u32 i = 0; i < 4; i++) g_mpt.w[i] = w[i];
    if (fresh || k0 != f->kl || h0 != f->hr || b0 != f->hb || l0 != f->rl || c0 != f->rc || s0 != f->soft || x0 != f->swap) for (u32 i = 0; i < 4096; i++) g_mpt.k[i] = ~0u;
    static const float L[3] = {0.299f * 65536, 0.587f * 65536, 0.114f * 65536}; g_mpt.sk = (u32)(65536 / (f->kl > 0.05f ? f->kl : 0.05f));
    for (u32 i = 0; i < 256; i++) { if (fresh) { g_mpt.tab[i] = texel(i, (int)lin); for (u32 j = 0; j < 3; j++) g_mpt.lum[j][i] = (u32)(g_mpt.tab[i] * L[j] + 0.5f); } for (u32 j = 0; j < 3; j++) g_mpt.a[j][i] = (u32)(g_mpt.tab[i] * f->oth[j] * 65280 + 0.5f); }
    for (u32 j = 0; j < 3; j++) { g_mpt.g[j] = (u32)(f->oth[j] * 256 * 255 / 256 + 0.5f); g_mpt.t[j] = (u32)(f->tgt[j] * 65280 + 0.5f); }
}
static u32 pt_match(u32 c) {   // 0..1024
    u32 h = c * 2654435761u >> 20; if (g_mpt.k[h] == c) return g_mpt.v[h]; const MForm *f = &g_mpt.f; float t0 = g_mpt.tab[c & 255], t2 = g_mpt.tab[c >> 16 & 255], l = t0 * 0.299f + g_mpt.tab[c >> 8 & 255] * 0.587f + t2 * 0.114f, m = mk_edge(f->rl, f->soft, fabs_(l - f->kl));
    if (m > 0) { float q = 1 / (l + 0.05f), a = (t0 - l) * q - f->hr, b = (t2 - l) * q - f->hb; m *= mk_edge(f->rc, f->soft, __builtin_sqrtf(a * a + b * b)); } if (f->swap) m = 1 - m; g_mpt.k[h] = c; return g_mpt.v[h] = (u16)(m * 1024 + 0.5f);
}
static u32 pt_color(u32 c) {
    if (g_mpt.on == 2) return c; u32 m = pt_match(c), l = g_mpt.lum[0][c & 255] + g_mpt.lum[1][c >> 8 & 255] + g_mpt.lum[2][c >> 16 & 255], o = 0; if (!m && !g_mpt.f.grey) { for (u32 j = 0; j < 3; j++) o |= (g_mpt.a[j][c >> 8 * j & 255] + 128) >> 8 << 8 * j; return o; }
    u32 s = (u32)((unsigned long long)l * g_mpt.sk >> 22), g = l * 13 / 10; if (s > 1638) s = 1638; if (g > 65536) g = 65536; s = s * m >> 10;   // s: how light it is next to the picked color, times what matches, of 1024
    for (u32 j = 0; j < 3; j++) { u32 n = g_mpt.f.grey ? g * g_mpt.g[j] >> 8 : g_mpt.a[j][c >> 8 * j & 255], v = (n * (1024 - m) + g_mpt.t[j] * s + 0x20000) >> 18; o |= (v > 255 ? 255 : v) << 8 * j; }
    return o;
}
static u32 pt_alpha(u32 a) { u32 c = g_mpt.cut; return c == 999 ? a << 24 : c && a + 1 < c ? 0 : 0xFF000000u; }
static u32 mean4(u32 a, u32 b, u32 c, u32 d) { u32 m = 0xFF00FF; return (((a & m) + (b & m) + (c & m) + (d & m) + 0x20002) >> 2 & m) | (((a >> 8 & m) + (b >> 8 & m) + (c >> 8 & m) + (d >> 8 & m) + 0x20002) >> 2 & m) << 8; }
static void mt_level(MTex *t, u32 l) {   // level l out of the one above it
    u32 w = t->w >> l, h = t->h >> l, a = t->w >> (l - 1), b = t->h >> (l - 1); if (!w) w = 1; if (!h) h = 1; if (!a) a = 1; if (!b) b = 1; const u8 *s = t->p + mt_at(t, l - 1); u8 *d = t->p + mt_at(t, l); u32 sg = (a * 4 + 63) / 64, sb = gob_h(b), dg = (w * 4 + 63) / 64, db = gob_h(h);
    for (u32 y = 0; y < h; y++) { u32 y1 = b > 1 ? 1 : 0; for (u32 x = 0; x < w; x += 2) {   // (two at a time: four neighbours of a line lie together)
        const u32 *p = (const u32 *)(s + gob(x * 8, y * 2 * y1, sg, sb)), *q = (const u32 *)(s + gob(x * 8, y * 2 * y1 + y1, sg, sb)); u32 *o = (u32 *)(d + gob(x * 4, y, dg, db)); u32 r = a > 1 ? 1 : 0; o[0] = mean4(p[0], p[r], q[0], q[r]); if (w > 1) o[1] = mean4(p[2], p[3], q[2], q[3]); } }
}
static void mt_small(MTex *t, const MPic *s) {   // the small levels from the small pixels
    u8 *d = t->p + mt_at(t, t->k); u32 g = (s->sw * 4 + 63) / 64, b = gob_h(s->sh); const u32 *p = (const u32 *)s->sm;
    for (u32 y = 0; y < s->sh; y++) for (u32 x = 0; x < s->sw; x++) { u32 v = *p++; *(u32 *)(d + gob(x * 4, y, g, b)) = pt_color(v & 0xFFFFFF) | pt_alpha(v >> 24); }
    for (u32 l = t->k + 1; l < t->lev; l++) mt_level(t, l);
}
static int mt_blocks(MTex *t, const MPic *s) {   // some more of the large levels, from t->pos on, as many as this frame allows; 1: all done
    u32 wb = t->w / 4, n = wb * (t->h / 4), gw = (wb * s->bp + 63) / 64, gb = gob_h(t->h / 4), d0 = (t->w * 4 + 63) / 64, b0 = gob_h(t->h), d1 = (t->w * 2 + 63) / 64, b1 = gob_h(t->h / 2); u8 *l1 = t->p + mt_size(t->w, t->h);
    for (; t->pos < n && g_mxl; t->pos++, g_mxl--) {
        u32 bx = t->pos % wb, by = t->pos / wb, v[4], c[4], o[16]; u8 a[16]; u32 ix = mp_block(s->raw + gob(bx * s->bp, by, gw, gb), s->bp, v, g_mpt.cut ? a : 0); for (u32 i = 0; i < 4; i++) c[i] = pt_color(v[i]);
        for (u32 i = 0; i < 16; i++, ix >>= 2) o[i] = c[ix & 3] | (g_mpt.cut ? pt_alpha(a[i]) : 0xFF000000u);
        u32 *q = (u32 *)(t->p + gob(bx * 16, by * 4, d0, b0)); static const u8 R[4] = {0, 4, 16, 20}; for (u32 y = 0; y < 4; y++) { u32 *d = q + R[y]; d[0] = o[4 * y]; d[1] = o[4 * y + 1]; d[2] = o[4 * y + 2]; d[3] = o[4 * y + 3]; }   // (four lines of a block lie at fixed places)
        q = (u32 *)(l1 + gob(bx * 8, by * 2, d1, b1)); for (u32 y = 0; y < 2; y++) { u32 *d = q + 4 * y, *e = o + 8 * y; d[0] = mean4(e[0], e[1], e[4], e[5]); d[1] = mean4(e[2], e[3], e[6], e[7]); }
    }
    if (t->pos < n) return 0; for (u32 l = 2; l < t->lev; l++) mt_level(t, l); return 1;
}
static int mt_plain(MTex *t, const MPic *s, u32 cut) { pt_set(0, 0, cut); if (!s->raw || !t->k) { mt_small(t, s); return 1; } return mt_blocks(t, s); }   // the picture with its holes; 1: there
static void mx_forget(void) { mx_drop(); for (u32 i = MXT; i < MXT + MXC; i++) mt_free(&g_mxt[i]); if (g_mxs.st == 1 && g_mxs.cur != ~0u) mp_lost(); for (u32 i = 0; i < MXP; i++) mp_free(&g_mxs.p[i]); memset(&g_mxs, 0, sizeof g_mxs); }
static void mx_load(void) {   // a bit every frame, once this piece's pixels are needed
    if (g_mxs.gen != g_gen) { mx_forget(); g_mxs.gen = g_gen; g_mxs.cur = ~0u; }
    if (g_mxs.st == 2 || g_sg.st || g_state != 2 || !mx_room()) return;
    if (!g_mxs.st) {
        memset(&g_sg, 0, sizeof g_sg); int f = sg_file(); g_mxs.st = 1; cat_(g_mxs.path, g_sg.path); u32 n = 0; if (!f) forge_log(2, "[zonepaint] match: no pictures for %s (%s)", g_nm, g_sg.path);
        for (u32 i = 0; f && i < 24 && n < MXP; i++) if (g_sg.sz[i]) { g_mxs.off[n] = g_sg.off[i]; g_mxs.cs[n] = g_sg.cs[i]; g_mxs.sz[n] = g_sg.sz[i]; n++; for (u32 m = 0; m < 64; m++) if (g_sg.mats[i][m]) g_mxs.pic[m] = (u8)n; }
        memset(&g_sg, 0, sizeof g_sg); return;
    }
    if (g_mxs.cur != ~0u) {
        if (sg_more(0x28000)) return; u32 i = g_mxs.cur; g_mxs.cur = ~0u; g_mxs.done |= 1u << i;
        if (Sgt.err || !Sgt.w || !mp_take(&g_mxs.p[i])) { forge_log(2, "[zonepaint] match: picture %u of %s not read (%u)", i, g_nm, Sgt.err); mp_lost(); return; }
        forge_log(1, "[zonepaint] picture %u of %s: %u x %u", i, g_nm, g_mxs.p[i].w, g_mxs.p[i].h); return;
    }
    for (u32 i = 0; i < MXP; i++) if (g_mxs.sz[i] && !(g_mxs.done >> i & 1)) { mp_open(mx_rd, g_mxs.off[i], g_mxs.cs[i], g_mxs.sz[i]); g_mxs.cur = i; return; }
    g_mxs.st = 2;
}
static const MPic *mx_pic(u32 m) { u32 p = m < 64 ? g_mxs.pic[m] : 0; return p && g_mxs.p[p - 1].sm ? &g_mxs.p[p - 1] : 0; }
static u32 mx_cut(u32 m, u32 ref) {   // the picture of material m with holes where its alpha is below ref -> NVNtexture; 0 not there (yet)
    const MPic *s = ref && g_mxs.gen == g_gen && g_mxs.st == 2 ? mx_pic(m) : 0; if (!s) return 0; u32 key = (u32)g_mxs.pic[m] << 8 | ref;
    for (u32 i = MXT; i < MXT + MXC; i++) { MTex *t = &g_mxt[i]; if (t->pic && t->pic != key) continue; if (!t->pic) { if (!mt_make(t, s)) return 0; t->pic = key; } if (!t->full) t->full = (u32)mt_plain(t, s, 1 + ref); return t->full ? MX_NVN(i) : 0; }
    return 0;
}
// The item viewers read theirs the same way, one picture after the other (not while the painter is open: both use suggest.h's reader).
static const char *g_ivp; static u32 g_ivr, g_ivrc; static MPic g_ivs;   // the viewer and copy being read: 1 + viewer * IVC + copy; that viewer's piece; the picture once it is read
static u32 iv_rd(u32 off, u8 *b, u32 n) { return (u32)file_at(g_ivp, off, b, n); }
static void iv_pics(Iv *o) {   // right after iv_model has read the piece: where its pictures are
    o->wait = 0; memset(o->pic, 0, sizeof o->pic); memset(o->ck, 0, sizeof o->ck); memset(o->cd, 0, sizeof o->cd); u32 any = 0, n = 0; for (u32 i = 0; i < M.nmat && i < 64; i++) any |= (u32)cut_out(M.mname[i]);
    if (Weap || !any || !mx_room()) return; memset(&g_sg, 0, sizeof g_sg);
    if (sg_file()) for (u32 i = 0; i < 24 && n < MXP; i++) if (g_sg.sz[i]) { o->po[n] = g_sg.off[i]; o->pc[n] = g_sg.cs[i]; o->ps[n] = g_sg.sz[i]; n++; for (u32 m = 0; m < 64; m++) if (g_sg.mats[i][m]) o->pic[m] = (u8)n; }
    memset(&g_sg, 0, sizeof g_sg);
}
static u32 iv_cut(Iv *o, u32 m, u32 ref) {   // as mx_cut; o->wait: it is still coming
    if (!ref || !o->pic[m]) return 0; u32 key = (u32)o->pic[m] << 8 | ref;
    for (u32 i = 0; i < IVC; i++) { if (o->ck[i] && o->ck[i] != key) continue; o->ck[i] = key; if (!o->cd[i]) o->wait = 1; return o->cd[i] == 1 ? MX_NVN(MXT + MXC + (u32)(o - g_iv) * IVC + i) : 0; }
    return 0;
}
static void iv_read(void) {   // a bit every frame
    if (g_ivr) {
        u32 k = g_ivr - 1, i = k % IVC; Iv *o = &g_iv[k / IVC]; MTex *t = &g_mxt[MXT + MXC + k]; if (o->st != 4 || o->cur != g_ivrc) { if (g_ivs.sm) mp_free(&g_ivs); else mp_lost(); g_ivr = 0; return; }
        if (!g_ivs.sm) { if (sg_more(0x28000)) return; if (Sgt.err || !Sgt.w || !mp_take(&g_ivs) || !mt_make(t, &g_ivs)) { forge_log(2, "[zonepaint] picture of %s not read (%u)", o->nm, Sgt.err); if (g_ivs.sm) mp_free(&g_ivs); else mp_lost(); o->cd[i] = 2; g_ivr = 0; } return; }
        g_mxl = MXW; if (!mt_plain(t, &g_ivs, 1 + (o->ck[i] & 255))) return; mp_free(&g_ivs); o->cd[i] = 1; g_ivr = 0; return;
    }
    for (u32 k = 0; k < 2 * IVC; k++) { Iv *o = &g_iv[k / IVC]; u32 i = k % IVC, p = o->ck[i] >> 8; if (o->st != 4 || !p || o->cd[i]) continue; if (g_mxs.st == 1) mx_forget(); g_ivp = o->path; g_ivrc = o->cur; g_ivr = k + 1; mp_open(iv_rd, o->po[p - 1], o->pc[p - 1], o->ps[p - 1]); return; }
}
static int mx_busy(void) { return g_mxs.gen == g_gen && g_mxs.st == 1; }
static u32 mx_target(u32 z, float *o) { u32 c = g_sh[z]; for (u32 i = 0; i < 3; i++) o[i] = (float)(c >> (16 - 8 * i) & 255) * (1.0f / 255); return c; }
// Texture t shows words w. What the user changes is there at once in the small levels, and in all of them a moment after it rests; a color
// that runs by itself (a pigment) goes into the large ones right away, a part every frame.
static void mx_show(MTex *t, const u32 *w, u32 lin, u32 cut, u32 user) {
    const MPic *s = mx_pic(t->m); u32 sum = 7 + lin + 2 * cut; for (u32 i = 0; i < 4; i++) sum = sum * 16777619u ^ w[i]; if (!sum) sum = 1; if (!user) user = 1;
    if (!t->k) { if (t->full != sum) { pt_set(w, lin, cut); mt_small(t, s); t->full = sum; } return; }
    if (t->user != user) { t->user = user; t->full = t->cur = t->still = 0; }
    if (!t->full && t->quick != sum) { pt_set(w, lin, cut); mt_small(t, s); t->quick = sum; }
    if (!t->cur) { if (t->full == sum || (!t->full && ++t->still < 4)) return; t->cur = sum; t->pos = 0; t->lin = lin; t->cut = cut; for (u32 i = 0; i < 4; i++) t->w4[i] = w[i]; }
    if (!g_mxl) return; pt_set(t->w4, t->lin, t->cut); if (mt_blocks(t, s)) { t->full = t->cur; t->cur = 0; g_mxr = (u32)(t - g_mxt) + 1; }
}
// The game multiplies an armor pigment into surfaces of kind 3: the red of the gem on the Dreadking Helm, whose picture is white. The page shows
// it too, and matching goes by the picture without it, as the shader does. While whiteout holds a surface at white it is what it was before.
static u32 g_dye[64], g_pxm;   // of each material, 0xRRGGBB; the material mx_pixel found
static struct { u32 key, m, nm; } g_seen[NZ];   // what was picked in this session: the picked color is shown as it looks on the piece
static u32 nm_sum(const char *s) { u32 h = 5381; while (*s) h = h * 33 + (u8)*s++; return h; }
static u32 dyed(u32 c, u32 m) { u32 d = g_dye[m & 63], o = c & 0xFF000000u; for (int s = 0; s < 24; s += 8) o |= ((c >> s & 255) * (d >> s & 255) + 127) / 255 << s; return o; }
static u32 key_seen(u32 z) { u32 k = g_mk[z].key & 0xFFFFFF; return g_seen[z].nm && g_seen[z].key == k && g_seen[z].nm == nm_sum(g_nm) ? dyed(k, g_seen[z].m) : k; }
static void dye_frame(u32 pl) {
    static struct { u32 nm, age, c[64]; } old[8]; static u32 age; u32 part = U32(pl, PARTS + 4 * g_slot), info = U32(pl, 0x13C4), h = nm_sum(g_nm), at = 0; char nm[32];
    for (u32 i = 0; i < 8; i++) if (old[i].nm == h) { at = i; break; } else if (old[i].age < old[at].age) at = i;
    if (old[at].nm != h) { old[at].nm = h; for (u32 i = 0; i < 64; i++) old[at].c[i] = 0; } old[at].age = ++age;
    if (g_slot < 5 && !g_step && ok(part) && U32(part, PART_BUSY) <= 1) { piece_name(pl, g_slot, nm); if (streq(nm, g_nm)) for (u32 i = 0; i < M.nmat && i < 64; i++) {
        u32 m = mat_at(part, i), w = m && (U32(m, 0x18) >> 22 & 0xFF) == 3 ? param(m, 0x16D) : 0; if (!w) continue; const float *f = F32(w, 4) <= 1.0f ? (g_ovra[g_slot][i >> 5] >> (i & 31) & 1 ? 0 : (const float *)(w + 4)) : g_packa[g_slot][i][0] ? g_capa[g_slot][i] : 0;
        if (f) old[at].c[i] = 0x1000000u | q8(f[0], 255) << 16 | q8(f[1], 255) << 8 | q8(f[2], 255);
        else if (!old[at].c[i] && ok(info)) { u32 c = U32(info, 0x4E0 + 4 * g_slot); old[at].c[i] = 0x1000000u | (c & 255) << 16 | (c & 0xFF00) | (c >> 16 & 255); }   // (never seen: the hunter's own setting)
    } }
    for (u32 i = 0; i < 64; i++) g_dye[i] = old[at].c[i] ? old[at].c[i] & 0xFFFFFF : 0xFFFFFF;
}
static u32 mx_frame(u32 pl) {   // which zones and materials match, their textures; returns a number that changes with the list
    g_mxl = MXW; u32 any = g_pick; for (u32 z = 0; z < NZ; z++) any |= (u32)mk_on(g_col[z], &g_mk[z]);
    { u32 q = U32(pl, PARTS + 4 * g_slot); if (!any && !Weap && g_state == 2 && ok(q) && U32(q, PART_BUSY) <= 1) for (u32 m = 0; m < M.nmat && !any; m++) if (cut_out(M.mname[m])) { u32 a = mat_at(q, m); any = a && cut_solid(a) && cut_ref(a); } }
    if (!any) { if (g_mxu) mx_drop(); return 0; }
    mx_load(); if (g_mxs.gen != g_gen || g_mxs.st != 2 || M.nmat > MXM) return 0;
    static u8 has[NZ][MXM]; memset(has, 0, sizeof has); for (u32 t = 0; t < M.nt; t++) has[Zn[t]][mx_mat(Tr[t].mat & 63) % MXM] = 1;
    u32 n = 0, h = 1, part = U32(pl, PARTS + 4 * g_slot), first = g_mxr; int here_ = ok(part) && U32(part, PART_BUSY) <= 1;
#define MX_ON(z, m) (!g_flat && (z) < NZ && mk_on(g_col[z], &g_mk[z]) && has[z][m] && mx_pic(m))
    for (u32 i = 0; i < MXT; i++) { MTex *t = &g_mxt[i]; if (t->on && !MX_ON(t->z, t->m)) mt_free(t); }
    for (u32 z = 0; z < NZ; z++) for (u32 m = 0; m < M.nmat; m++) if (MX_ON(z, m)) {
        u32 i = 0, e = MXT; for (; i < MXT; i++) { if (g_mxt[i].on && g_mxt[i].z == z && g_mxt[i].m == m) break; if (!g_mxt[i].on && e == MXT) e = i; }
        if (i == MXT) { if (e == MXT || !mt_make(&g_mxt[e], mx_pic(m))) continue; g_mxt[e].z = (u8)z; g_mxt[e].m = (u8)m; g_mxt[e].on = 1; } n++;
    }
    for (u32 q = 0; q < MXT; q++) {
        MTex *t = &g_mxt[(first + q) % MXT]; if (!t->on) continue; u32 z = t->z, m = t->m;
        float o[3], pig[3]; for (u32 k = 0; k < 3; k++) pig[k] = (float)(g_dye[m] >> (16 - 8 * k) & 255) * (1.0f / 255); mx_target(z, o); if (here_) { g_mxs.lin[m] = (u32)tex_lin(mat_at(part, m)); u32 a = !Weap && cut_out(M.mname[m]) ? mat_at(part, m) : 0; if (a) g_mxs.ref[m] = cut_soft(a) ? 999 : cut_ref(a) + 1; }
        u32 w[4], us = g_mk[z].key; mk_pack(&g_mk[z], o, pig, (int)g_mxs.lin[m], w); us = (((us * 31 + g_mk[z].rest) * 31 + g_mk[z].lim) * 31 + g_col[z]) * 31 + g_pz[z]; us = (us * 31 + g_mxs.lin[m]) * 31 + g_mxs.ref[m]; mx_show(t, w, g_mxs.lin[m], g_mxs.ref[m], us);
        for (u32 j = 0; j < 2; j++) if (!t->id[j] && (!j || t->k)) { u32 view[10] = {8, 0, 0, 0, 0, 0, 0x05040302}; if (j) { view[0] = 9; view[1] = t->k | (t->lev - t->k) << 16; } t->id[j] = forge_graphics_registerTexture(MX_NVN((u32)(t - g_mxt)), (u32)view); }
    }
    for (u32 i = 0; i < MXT; i++) if (g_mxt[i].on) h = h * 31 + i * 4096 + g_mxt[i].z * 64 + g_mxt[i].m; g_mxu = n; return n ? h : 0;
}
static void mx_patch(int on) {   // the triangles of those zones carry their texture's number while the view is worked on and drawn
    static int is; static PT *t; static u32 nt; if (is) { for (u32 i = 0; i < nt; i++) if (t[i].mat >= MXM) t[i].mat = (u8)mx_mat(t[i].mat); is = 0; } if (!on || !g_mxu) return;
    static u8 to[NZ][64]; memset(to, 0, sizeof to); for (u32 i = 0; i < MXT; i++) if (g_mxt[i].on) to[g_mxt[i].z][g_mxt[i].m] = (u8)(MXM + i);
    t = (PT *)Q.Tr; nt = Q.nt; const u8 *zn = (const u8 *)Q.Zn; is = 1; for (u32 i = 0; i < nt; i++) { u32 k = to[zn[i]][t[i].mat & 63]; if (k) t[i].mat = (u8)k; }
}
// the pixel under the pointer on triangle `at` of the view: 0xRRGGBB | 1 << 24, 0 not read yet, 1 the material has no picture
static u32 mx_pixel(int at, float x, float y) {
    if (g_mxs.st != 2) return g_mxno & 1 ? 1 : 0; const PT *t = (const PT *)Q.Tr + at; const MPic *s = mx_pic(g_pxm = mx_mat(t->mat & 63)); if (!s) return 1;
    const float *X = (const float *)Q.Sx, *Y = (const float *)Q.Sy; const PV *P = (const PV *)Q.V; u32 a = t->v[0], b = t->v[1], c = t->v[2]; float d = (X[b] - X[a]) * (Y[c] - Y[a]) - (X[c] - X[a]) * (Y[b] - Y[a]); if (d == 0) return 1;
    float q = ((x - X[a]) * (Y[c] - Y[a]) - (X[c] - X[a]) * (y - Y[a])) / d, r = ((X[b] - X[a]) * (y - Y[a]) - (x - X[a]) * (Y[b] - Y[a])) / d; q = q < 0 ? 0 : q > 1 ? 1 : q; r = r < 0 ? 0 : r > 1 - q ? 1 - q : r;
    float u = P[a].uv[0] + (P[b].uv[0] - P[a].uv[0]) * q + (P[c].uv[0] - P[a].uv[0]) * r, v = P[a].uv[1] + (P[b].uv[1] - P[a].uv[1]) * q + (P[c].uv[1] - P[a].uv[1]) * r;
    u32 w = s->raw ? s->w : s->sw, h = s->raw ? s->h : s->sh, px = (u32)(int)((u + 512) * (float)w) & (w - 1), py = (u32)(int)((v + 512) * (float)h) & (h - 1), t_ = s->raw ? mp_texel(s->raw, s->bp, w, h, px, py) : ((const u32 *)s->sm)[py * w + px]; return 0x1000000u | (t_ & 255) << 16 | (t_ & 0xFF00) | (t_ >> 16 & 255);
}
