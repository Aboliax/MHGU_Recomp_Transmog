// ---- the piece's pictures as pixels, and what the painter shows of them: a texture of ours for each zone and material that matches.
// The room (1.5 MB) is taken from the game's heap when it is needed first.
#define MXP 8u         // pictures of one piece
#define MXT 16u        // textures of ours
#define MXM 48u        // they go into the view as materials from this number on
#define MXB (128 * 128 * 4)
#define MXC 4u         // cut copies for the painter, and IVC for each item viewer behind them
#define MXA (MXP + MXT + MXC + 2 * IVC)
static u8 *g_mxr; static u32 g_mxno;
static struct { u32 gen, st, cur, w[MXP], h[MXP], off[MXP], cs[MXP], sz[MXP], done, lin[64], ref[64]; u8 pic[64]; char path[64]; } g_mxs;   // st: 0 not asked for, 1 reading, 2 there; pic: 1 + the picture of each material; cur: the one being read
static struct { u8 z, m; u32 sum; unsigned long long id; } g_mxt[MXT]; static u32 g_mxn, g_mxu;
static unsigned long long g_nvn[(0x200 + (MXA - MXP) * 0x100) / 8];
#define MX_NVN(i) ((u32)g_nvn + 0x200 + (i) * 0x100)   // i: MXT textures, then the cut copies
static int mx_room(void) {
    if (g_mxr) return 1; if (g_mxno || !g_gpa || !g_dev) return 0; g_mxno = 1;
    u32 n = MXA * MXB, p = ((u32 (*)(u32))(T + 0x7AF3A0u))(n + 4096); if (!p) { forge_log(2, "[zonepaint] no room to show matched colors"); return 0; } p = (p + 4095) & ~4095u;
#define NV(name) ((u32 (*)())g_gpa(g_dev, "nvn" name))
    u32 pb = (u32)g_nvn, po = pb + 0x80, tb = pb + 0x100; u32 (*f[13])() = {NV("MemoryPoolBuilderSetDevice"), NV("MemoryPoolBuilderSetDefaults"), NV("MemoryPoolBuilderSetFlags"), NV("MemoryPoolBuilderSetStorage"), NV("MemoryPoolInitialize"), NV("TextureBuilderSetDevice"), NV("TextureBuilderSetDefaults"), NV("TextureBuilderSetFlags"), NV("TextureBuilderSetSize2D"), NV("TextureBuilderSetFormat"), NV("TextureBuilderSetStride"), NV("TextureBuilderSetStorage"), NV("TextureInitialize")};
    for (u32 i = 0; i < 13; i++) if (!f[i]) { forge_log(2, "[zonepaint] matched colors: function %u is missing", i); return 0; }
    memset((void *)p, 0, n); f[0](pb, g_dev); f[1](pb); f[2](pb, 0x22u); f[3](pb, p, n); if (!(f[4](po, pb) & 1)) return 0;
    for (u32 i = 0; i < MXA - MXP; i++) { f[5](tb, g_dev); f[6](tb); f[7](tb, 0x10u); f[8](tb, 128, 128); f[9](tb, 0x25u); f[10](tb, 512); f[11](tb, po, (MXP + i) * MXB); if (!(f[12]((u32)g_nvn + 0x200 + i * 0x100, tb) & 1)) return 0; }   // (lines one after the other, RGBA8)
    g_mxr = (u8 *)p; forge_log(1, "[zonepaint] room for matched colors: %u KB", n >> 10); return 1;
}
static void mx_free(u32 i) { if (g_mxt[i].id) forge_graphics_unregisterTexture(g_mxt[i].id); g_mxt[i].id = 0; g_mxt[i].sum = 0; }
static void mx_drop(void) { for (u32 i = 0; i < MXT; i++) mx_free(i); g_mxn = g_mxu = 0; }
static u32 mx_mat(u32 m) { return m >= MXM && m - MXM < g_mxn ? g_mxt[m - MXM].m : m; }
static unsigned long long mx_id(u32 m) { return m >= MXM && m - MXM < g_mxn ? g_mxt[m - MXM].id : 0; }
static u32 mx_rd(u32 off, u8 *b, u32 n) { return (u32)file_at(g_mxs.path, off, b, n); }
static void mx_picture(u8 *o, int k) {   // the picture suggest.h kept -> pixels, enlarged to 128 x 128 lines of 512 bytes; the alpha of a cut-out one is its cover
    SgT *t = &Sgt; u32 bp = t->fmt == 0x13 ? 8 : 16, wb = (t->w + 3) / 4, hb = (t->h + 3) / 4, bh = 16, gw = (wb * bp + 63) / 64; while (bh > 1 && hb <= bh / 2 * 8) bh /= 2; (void)k;
    for (u32 y = 0; y < 128; y++) for (u32 x = 0; x < 128; x++) {
        u32 px = x * t->w / 128, py = y * t->h / 128, by = py / 4, xb = px / 4 * bp, at = by / (8 * bh) * 512 * bh * gw + xb / 64 * 512 * bh + by % (8 * bh) / 8 * 512 + xb % 64 / 32 * 256 + by % 8 / 2 * 64 + xb % 32 / 16 * 32 + by % 2 * 16 + xb % 16; if (at + bp > t->capn) continue;
        const u8 *b = Sgcap + at, *c = b + bp - 8; u32 s = (py & 3) * 4 + (px & 3), i = r32(c + 4) >> 2 * s & 3, e[2] = {r16(c), r16(c + 2)}, v[2][3], a = 255; for (int j = 0; j < 2; j++) { u32 r = e[j] >> 11, g = e[j] >> 5 & 63, q = e[j] & 31; v[j][0] = r << 3 | r >> 2; v[j][1] = g << 2 | g >> 4; v[j][2] = q << 3 | q >> 2; }
        u8 *d = o + (y * 128 + x) * 4; for (int j = 0; j < 3; j++) { u32 p = v[0][j], q = v[1][j]; d[j] = (u8)(i < 2 ? v[i][j] : bp == 16 || e[0] > e[1] ? i == 2 ? (2 * p + q) / 3 : (p + 2 * q) / 3 : i == 2 ? (p + q) / 2 : 0); }
        if (bp == 8 && i == 3 && e[0] <= e[1]) a = 0;
        if (bp == 16) { u32 n = 3 * s, w = 2 + n / 8, z = (b[w] | (w < 7 ? (u32)b[w + 1] << 8 : 0)) >> n % 8 & 7, p = b[0], q = b[1]; a = z < 2 ? b[z] : p > q ? ((8 - z) * p + (z - 1) * q) / 7 : z < 6 ? ((6 - z) * p + (z - 1) * q) / 5 : z == 6 ? 0 : 255; }
        d[3] = (u8)a;
    }
}
static void mx_load(void) {   // a bit every frame, once this piece's pixels are needed
    if (g_mxs.gen != g_gen) { mx_drop(); memset(&g_mxs, 0, sizeof g_mxs); g_mxs.gen = g_gen; g_mxs.cur = ~0u; }
    if (g_mxs.st == 2 || g_sg.st || g_state != 2 || !mx_room()) return;
    if (!g_mxs.st) {
        memset(&g_sg, 0, sizeof g_sg); int f = sg_file(); g_mxs.st = 1; cat_(g_mxs.path, g_sg.path); u32 n = 0; if (!f) forge_log(2, "[zonepaint] match: no pictures for %s (%s)", g_nm, g_sg.path);
        for (u32 i = 0; f && i < 24 && n < MXP; i++) if (g_sg.sz[i]) { g_mxs.off[n] = g_sg.off[i]; g_mxs.cs[n] = g_sg.cs[i]; g_mxs.sz[n] = g_sg.sz[i]; n++; for (u32 m = 0; m < 64; m++) if (g_sg.mats[i][m]) g_mxs.pic[m] = (u8)n; }
        memset(&g_sg, 0, sizeof g_sg); return;
    }
    if (g_mxs.cur != ~0u) {
        if (sg_more(0x28000)) return; u32 i = g_mxs.cur; g_mxs.cur = ~0u; g_mxs.done |= 1u << i;
        if (Sgt.err || !Sgt.w) { forge_log(2, "[zonepaint] match: picture %u of %s not read (%u)", i, g_nm, Sgt.err); return; }
        mx_picture(g_mxr + i * MXB, 0); g_mxs.w[i] = Sgt.w; g_mxs.h[i] = Sgt.h; return;
    }
    for (u32 i = 0; i < MXP; i++) if (g_mxs.sz[i] && !(g_mxs.done >> i & 1)) { sg_open(mx_rd, g_mxs.off[i], g_mxs.cs[i], g_mxs.sz[i]); g_mxs.cur = i; return; }
    g_mxs.st = 2;
}
static struct { u32 gen, key; } g_mxc[MXC];
static void mx_hole(u8 *d, const u8 *s, u32 ref) { for (u32 k = 0; k < 128 * 128; k++) { u32 v = r32(s + 4 * k); ((u32 *)d)[k] = (v & 0xFFFFFF) | (v >> 24 < ref ? 0 : 0xFF000000u); } }
static const u8 *mx_pic(u32 m);
static u32 mx_cut(u32 m, u32 ref) {   // the picture of material m with holes where its alpha is below ref -> NVNtexture; 0 not there (yet)
    const u8 *s = ref && g_mxs.gen == g_gen && g_mxs.st == 2 ? mx_pic(m) : 0; if (!s) return 0; u32 key = (u32)g_mxs.pic[m] << 8 | ref;
    for (u32 i = 0; i < MXC; i++) { if (g_mxc[i].gen == g_gen && g_mxc[i].key != key) continue; if (g_mxc[i].gen != g_gen) { mx_hole(g_mxr + (MXP + MXT + i) * MXB, s, ref); g_mxc[i].gen = g_gen; g_mxc[i].key = key; } return MX_NVN(MXT + i); }
    return 0;
}
// The item viewers read theirs the same way, one picture after the other (not while the painter is open: both use suggest.h's reader).
static const char *g_ivp; static u32 g_ivr, g_ivrc;   // the viewer and copy being read: 1 + viewer * IVC + copy; that viewer's piece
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
        u32 k = g_ivr - 1, i = k % IVC; Iv *o = &g_iv[k / IVC]; if (o->st != 4 || o->cur != g_ivrc) { g_ivr = 0; return; } if (sg_more(0x28000)) return; g_ivr = 0;
        if (Sgt.err || !Sgt.w) { forge_log(2, "[zonepaint] picture of %s not read (%u)", o->nm, Sgt.err); o->cd[i] = 2; return; }
        u8 *d = g_mxr + (MXP + MXT + MXC + k) * MXB; mx_picture(d, 0); mx_hole(d, d, o->ck[i] & 255); o->cd[i] = 1; return;
    }
    for (u32 k = 0; k < 2 * IVC; k++) { Iv *o = &g_iv[k / IVC]; u32 i = k % IVC, p = o->ck[i] >> 8; if (o->st != 4 || !p || o->cd[i]) continue; if (g_mxs.st == 1) g_mxs.gen = ~g_gen; g_ivp = o->path; g_ivrc = o->cur; g_ivr = k + 1; sg_open(iv_rd, o->po[p - 1], o->pc[p - 1], o->ps[p - 1]); return; }
}
static int mx_busy(void) { return g_mxs.gen == g_gen && g_mxs.st == 1; }
static const u8 *mx_pic(u32 m) { u32 p = m < 64 ? g_mxs.pic[m] : 0; return p && g_mxs.w[p - 1] ? g_mxr + (p - 1) * MXB : 0; }
static u32 mx_target(u32 z, float *o) { u32 c = g_sh[z]; for (u32 i = 0; i < 3; i++) o[i] = (float)(c >> (16 - 8 * i) & 255) * (1.0f / 255); return c; }
static void mx_paint(u32 i, const u32 *w, int lin, u32 cut) {   // texture i anew; cut: 0, or 1 + the alpha the game leaves pixels out below, 999: blended
    MForm f; mk_open(w, &f); const u8 *s = mx_pic(g_mxt[i].m); u8 *d = g_mxr + (MXP + i) * MXB; float tab[256]; for (u32 k = 0; k < 256; k++) tab[k] = texel(k, lin);
    u32 was = ~0u, out = 0; for (u32 k = 0; k < 128 * 128; k++, s += 4) {   // (neighbours are often the same)
        u32 v = r32(s), c = v & 0xFFFFFF; if (c != was) { was = c; float t[3] = {tab[s[0]], tab[s[1]], tab[s[2]]}, o[3]; mk_pixel(&f, t, o); out = q8(o[0], 255) | q8(o[1], 255) << 8 | q8(o[2], 255) << 16; }
        ((u32 *)d)[k] = out | (cut == 999 ? v & 0xFF000000u : cut && (v >> 24) + 1 < cut ? 0 : 0xFF000000u);
    }
}
static u32 mx_frame(u32 pl) {   // which zones and materials match, their textures; returns a number that changes with the list
    u32 any = g_pick; for (u32 z = 0; z < NZ; z++) any |= (u32)mk_on(g_col[z], &g_mk[z]);
    { u32 q = U32(pl, PARTS + 4 * g_slot); if (!any && !Weap && g_state == 2 && ok(q) && U32(q, PART_BUSY) <= 1) for (u32 m = 0; m < M.nmat && !any; m++) if (cut_out(M.mname[m])) { u32 a = mat_at(q, m); any = a && cut_solid(a) && cut_ref(a); } }
    if (!any) { if (g_mxu) mx_drop(); return 0; }
    mx_load(); if (g_mxs.gen != g_gen || g_mxs.st != 2 || M.nmat > MXM) return 0;
    static u8 has[NZ][MXM]; memset(has, 0, sizeof has); for (u32 t = 0; t < M.nt; t++) has[Zn[t]][mx_mat(Tr[t].mat & 63) % MXM] = 1;
    u32 n = 0, h = 1, left = 2, part = U32(pl, PARTS + 4 * g_slot);
    for (u32 z = 0; z < NZ; z++) if (!g_flat && mk_on(g_col[z], &g_mk[z])) for (u32 m = 0; m < M.nmat && n < MXT; m++) {
        if (!has[z][m] || !mx_pic(m)) continue; if (g_mxt[n].z != z || g_mxt[n].m != m) { mx_free(n); g_mxt[n].z = (u8)z; g_mxt[n].m = (u8)m; }
        float o[3], one[3] = {1, 1, 1}; mx_target(z, o); int lin = ok(part) && U32(part, PART_BUSY) <= 1 ? tex_lin(mat_at(part, m)) : (int)g_mxs.lin[m]; g_mxs.lin[m] = (u32)lin; if (ok(part) && U32(part, PART_BUSY) <= 1 && !Weap && cut_out(M.mname[m])) { u32 q = mat_at(part, m); if (q) g_mxs.ref[m] = cut_soft(q) ? 999 : cut_ref(q) + 1; } u32 w[4]; mk_pack(&g_mk[z], o, one, lin, w); u32 s = 7 + (u32)lin + 2 * g_mxs.ref[m]; for (u32 i = 0; i < 4; i++) s = s * 16777619u ^ w[i]; if (!s) s = 1;
        if (g_mxt[n].sum != s && (left || !g_mxt[n].sum)) { if (left) left--; g_mxt[n].sum = s; mx_paint(n, w, lin, g_mxs.ref[m]); }
        if (!g_mxt[n].id) { static const u32 view[10] = {8, 0, 0, 0, 0, 0, 0x05040302}; g_mxt[n].id = forge_graphics_registerTexture((u32)g_nvn + 0x200 + n * 0x100, (u32)view); }
        h = h * 31 + z * 64 + m; n++;
    }
    for (u32 i = n; i < g_mxu; i++) mx_free(i); g_mxn = g_mxu = n; return n ? h : 0;
}
static void mx_patch(int on) {   // the triangles of those zones carry their texture's number while the view is worked on and drawn
    static int is; static PT *t; static u32 nt; if (is) { for (u32 i = 0; i < nt; i++) if (t[i].mat >= MXM) t[i].mat = (u8)mx_mat(t[i].mat); is = 0; } if (!on || !g_mxn) return;
    static u8 to[NZ][64]; memset(to, 0, sizeof to); for (u32 i = 0; i < g_mxn; i++) to[g_mxt[i].z][g_mxt[i].m] = (u8)(MXM + i);
    t = (PT *)Q.Tr; nt = Q.nt; const u8 *zn = (const u8 *)Q.Zn; is = 1; for (u32 i = 0; i < nt; i++) { u32 k = to[zn[i]][t[i].mat & 63]; if (k) t[i].mat = (u8)k; }
}
// the pixel under the pointer on triangle `at` of the view: 0xRRGGBB | 1 << 24, 0 not read yet, 1 the material has no picture
static u32 mx_pixel(int at, float x, float y) {
    if (g_mxs.st != 2) return g_mxno && !g_mxr ? 1 : 0; const PT *t = (const PT *)Q.Tr + at; const u8 *s = mx_pic(mx_mat(t->mat & 63)); if (!s) return 1;
    const float *X = (const float *)Q.Sx, *Y = (const float *)Q.Sy; const PV *P = (const PV *)Q.V; u32 a = t->v[0], b = t->v[1], c = t->v[2]; float d = (X[b] - X[a]) * (Y[c] - Y[a]) - (X[c] - X[a]) * (Y[b] - Y[a]); if (d == 0) return 1;
    float q = ((x - X[a]) * (Y[c] - Y[a]) - (X[c] - X[a]) * (y - Y[a])) / d, r = ((X[b] - X[a]) * (y - Y[a]) - (x - X[a]) * (Y[b] - Y[a])) / d; q = q < 0 ? 0 : q > 1 ? 1 : q; r = r < 0 ? 0 : r > 1 - q ? 1 - q : r;
    float u = P[a].uv[0] + (P[b].uv[0] - P[a].uv[0]) * q + (P[c].uv[0] - P[a].uv[0]) * r, v = P[a].uv[1] + (P[b].uv[1] - P[a].uv[1]) * q + (P[c].uv[1] - P[a].uv[1]) * r;
    const u8 *p = s + (((u32)(int)((v + 512) * 128) & 127) * 128 + ((u32)(int)((u + 512) * 128) & 127)) * 4; return 0x1000000u | (u32)p[0] << 16 | (u32)p[1] << 8 | p[2];
}
