// Suggest zones, game-free: a first guess at a piece's zones. The parts are the islands; a left and
// a right one that mirror each other count as one. Parts are put together by how alike they are: color (mean of the piece's picture, in
// Lab), size, material, place, where on the picture they lie, how mixed the color is. The two most alike (the mean of all their pairs)
// go together again and again, so one run gives the zones for every number of them. The weights come from pieces zoned by hand.
#define SG_I 4096u    // islands looked at; more than any piece needs
#define SG_G 256u     // the largest ones are compared with each other, the rest follow the one they are most like
typedef struct { float a, lab[3], l2, c[3], uv[2], la, sd; u32 n; u16 mat, id; } SgP;
static SgP Sp_[SG_I]; static u32 Sgn, Sgg, Sgm; static u16 Sgr[PM_VB], Sgo[SG_I], Sgw[SG_I]; static float Sgd[SG_G][SG_G]; static u16 Sgma[SG_G][2];
static float sg_cbrt(float x) { union { float f; u32 u; } v; if (x < 1e-9f) return 0; v.f = x; v.u = v.u / 3 + 0x2A5137A0u; float y = v.f; y = (2 * y + x / (y * y)) / 3; y = (2 * y + x / (y * y)) / 3; return y; }
static float sg_ln(float x) { union { float f; u32 u; } v; v.f = x; int e = (int)(v.u >> 23) - 127; v.u = (v.u & 0x7FFFFF) | 0x3F800000; float t = (v.f - 1) / (v.f + 1), q = t * t; return (float)e * 0.6931472f + 2 * t * (1 + q * (0.3333333f + q * (0.2f + q * 0.1428571f))); }
static float sg_lin(u32 b) { float c = (float)b * (1.0f / 255); return c * (c * (c * 0.305306011f + 0.682171111f) + 0.012522878f); }
static void sg_lab(u32 r8, u32 g8, u32 b8, float *o) {
    float r = sg_lin(r8), g = sg_lin(g8), b = sg_lin(b8), t[3] = {(0.4124f * r + 0.3576f * g + 0.1805f * b) / 0.9505f, 0.2126f * r + 0.7152f * g + 0.0722f * b, (0.0193f * r + 0.1192f * g + 0.9505f * b) / 1.089f};
    for (int i = 0; i < 3; i++) t[i] = t[i] > 0.008856f ? sg_cbrt(t[i]) : 7.787f * t[i] + 16.0f / 116; o[0] = 116 * t[1] - 16; o[1] = 500 * (t[0] - t[1]); o[2] = 200 * (t[1] - t[2]);
}
static float sg_area(const PT *t) { const float *a = V[t->v[0]].p, *b = V[t->v[1]].p, *c = V[t->v[2]].p; float e[3], f[3]; for (int k = 0; k < 3; k++) { e[k] = b[k] - a[k]; f[k] = c[k] - a[k]; }
    float x = e[1] * f[2] - e[2] * f[1], y = e[2] * f[0] - e[0] * f[2], z = e[0] * f[1] - e[1] * f[0]; return __builtin_sqrtf(x * x + y * y + z * z) * 0.5f + 1e-6f; }
static int sg_skin(const char *p) { for (; *p; p++) if (p[0] == '_' && p[1] == 's' && p[2] == 'k' && p[3] == 'i' && p[4] == 'n' && p[5] == '_') return 1; return 0; }   // the hunter's bare skin: ...\f_skin_BM
static void sg_begin(const u8 *skip) {   // skip: materials that get no zone
    for (u32 i = 0; i < M.nv; i++) Sgr[i] = 0xFFFF; Sgn = Sgg = Sgm = 0;
    for (u32 i = 0; i < M.nt; i++) { u32 s = Tr[i].isl; if (skip[Tr[i].mat & 63]) continue; if (Sgr[s] == 0xFFFF && Sgn < SG_I) { SgP *p = &Sp_[Sgn]; for (u32 k = 0; k < sizeof *p; k++) ((u8 *)p)[k] = 0; p->mat = Tr[i].mat; p->id = (u16)s; p->n = 1; Sgr[s] = (u16)Sgn++; } }
}
// lab: the picture of these triangles' material (bit in mats), w x h (powers of two), 0 = none: a middle gray
static void sg_colors(const u8 *mats, const float (*lab)[3], u32 w, u32 h) {
    int few = M.nt > 12000; u32 n = few ? 3 : 10;
    for (u32 i = 0; i < M.nt; i++) {
        const PT *t = &Tr[i]; if (!mats[t->mat & 63]) continue; u32 r = Sgr[t->isl]; if (r == 0xFFFF) continue; SgP *p = &Sp_[r]; float m[3] = {54, 0, 0}, a = sg_area(t); const float *u[3] = {V[t->v[0]].uv, V[t->v[1]].uv, V[t->v[2]].uv};
        if (lab) {
            m[0] = m[1] = m[2] = 0; u32 x = 0, y = 0;
            for (u32 k = 0; k < n; k++) {
                float a0, a1; if (few) { a0 = k == 0 ? 0.6f : 0.2f; a1 = k == 1 ? 0.6f : 0.2f; } else { a0 = ((float)x + 1.0f / 3) / 4; a1 = ((float)y + 1.0f / 3) / 4; if (x + ++y > 3) { x++; y = 0; } } float a2 = 1 - a0 - a1;
                float s = (a0 * u[0][0] + a1 * u[1][0] + a2 * u[2][0]) * (float)w + 65536.0f, q = (a0 * u[0][1] + a1 * u[1][1] + a2 * u[2][1]) * (float)h + 65536.0f;
                const float *c = lab[((u32)(int)q & (h - 1)) * w + ((u32)(int)s & (w - 1))]; for (int j = 0; j < 3; j++) m[j] += c[j];
            }
            for (int j = 0; j < 3; j++) m[j] /= (float)n;
        }
        p->a += a; for (int j = 0; j < 3; j++) { p->lab[j] += a * m[j]; p->l2 += a * m[j] * m[j]; p->c[j] += a * Cn[i][j]; } for (int j = 0; j < 2; j++) p->uv[j] += a * (u[0][j] + u[1][j] + u[2][j]) / 3;
    }
}
static float sg_dist(const SgP *p, const SgP *q) {
    float l = (p->lab[0] - q->lab[0]) * 0.02f, a = (p->lab[1] - q->lab[1]) * 0.1f, b = (p->lab[2] - q->lab[2]) * 0.1f, u = p->uv[0] - q->uv[0], v = p->uv[1] - q->uv[1], c = 0;
    for (int k = 0; k < 3; k++) { float d = p->c[k] - q->c[k]; c += d * d; } u = __builtin_sqrtf(u * u + v * v);
    return __builtin_sqrtf(l * l + a * a + b * b) + 0.2f * fabs_(p->la - q->la) + (p->mat != q->mat ? 0.5f : 0) + 2 * __builtin_sqrtf(c) / M.r + (u < 1 ? u : 1) + 0.03f * fabs_(p->sd - q->sd);
}
static void sg_finish(void) {
    for (u32 i = 0; i < Sgn; i++) { SgP *p = &Sp_[i]; float f = p->a > 0 ? 1 / p->a : 0, l = 0; for (int k = 0; k < 3; k++) { p->lab[k] *= f; p->c[k] *= f; l += p->lab[k] * p->lab[k]; } p->uv[0] *= f; p->uv[1] *= f; l = p->l2 * f - l; p->sd = l > 0 ? __builtin_sqrtf(l) : 0; Sgo[i] = (u16)i; }
    for (u32 g = Sgn / 2; g; g /= 2) for (u32 i = g; i < Sgn; i++) { u16 t = Sgo[i]; u32 j = i; for (; j >= g && Sp_[Sgo[j - g]].a < Sp_[t].a; j -= g) Sgo[j] = Sgo[j - g]; Sgo[j] = t; }
    // the large ones, a mirrored pair as one. Sgw: island -> its place among them
    static SgP G[SG_G]; u32 top = Sgn < SG_G ? Sgn : SG_G; static u16 own[SG_G]; Sgg = 0;
    for (u32 i = 0; i < top; i++) {
        SgP *p = &Sp_[Sgo[i]]; u32 at = Sgg;
        for (u32 j = i; j-- > 0 && at == Sgg;) { SgP *q = &Sp_[Sgo[j]]; if (q->a > p->a / 0.9f) break; float x = p->c[0] + q->c[0], y = p->c[1] - q->c[1], z = p->c[2] - q->c[2], r = 0.03f * M.r; if (x * x + y * y + z * z < r * r) at = own[j]; }
        own[i] = Sgw[Sgo[i]] = (u16)at; SgP *g = &G[at]; if (at == Sgg) { *g = *p; g->c[0] = fabs_(g->c[0]); Sgg++; continue; }
        float s = g->a + p->a, f = p->a / s, d = 0; for (int k = 0; k < 3; k++) { float e = p->lab[k] - g->lab[k]; d += e * e; g->lab[k] += e * f; g->c[k] += ((k ? p->c[k] : fabs_(p->c[0])) - g->c[k]) * f; } g->uv[0] += (p->uv[0] - g->uv[0]) * f; g->uv[1] += (p->uv[1] - g->uv[1]) * f;
        g->sd = __builtin_sqrtf(g->sd * g->sd * (1 - f) + p->sd * p->sd * f + d * f * (1 - f)); g->a = s; g->n++;
    }
    for (u32 i = 0; i < Sgg; i++) G[i].la = sg_ln(G[i].a / (float)G[i].n);
    for (u32 i = top; i < Sgn; i++) { SgP *p = &Sp_[Sgo[i]]; p->la = sg_ln(p->a > 1e-9f ? p->a : 1e-9f); p->c[0] = fabs_(p->c[0]); u32 b = 0; float bd = 1e9f; for (u32 j = 0; j < Sgg; j++) { float d = sg_dist(p, &G[j]); if (d < bd) { bd = d; b = j; } } Sgw[Sgo[i]] = (u16)b; }
    static u16 cnt[SG_G]; for (u32 i = 0; i < Sgg; i++) { cnt[i] = 1; for (u32 j = 0; j < i; j++) Sgd[i][j] = Sgd[j][i] = sg_dist(&G[i], &G[j]); }
    static u16 nn[SG_G]; for (u32 i = 0; i < Sgg; i++) nn[i] = 0xFFFF;
    for (Sgm = 0; Sgm + 1 < Sgg; Sgm++) {   // nn: the nearest one with a higher number, looked for again only when it changed
        u32 a = 0, b = 0; float bd = 1e30f;
        for (u32 i = 0; i < Sgg; i++) { if (!cnt[i]) continue; if (nn[i] == 0xFFFF || !cnt[nn[i]]) { float d = 1e30f; nn[i] = 0xFFFF; for (u32 j = i + 1; j < Sgg; j++) if (cnt[j] && Sgd[i][j] < d) { d = Sgd[i][j]; nn[i] = (u16)j; } if (nn[i] == 0xFFFF) continue; } float d = Sgd[i][nn[i]]; if (d < bd) { bd = d; a = i; b = nn[i]; } }
        Sgma[Sgm][0] = (u16)a; Sgma[Sgm][1] = (u16)b; float x = cnt[a], y = cnt[b];
        for (u32 j = 0; j < Sgg; j++) if (cnt[j] && j != a && j != b) Sgd[a][j] = Sgd[j][a] = (Sgd[a][j] * x + Sgd[b][j] * y) / (x + y);
        cnt[a] = (u16)(cnt[a] + cnt[b]); cnt[b] = 0; for (u32 j = 0; j < Sgg; j++) if (nn[j] == a || nn[j] == b || j == a) nn[j] = 0xFFFF; for (u32 j = 0; j < a; j++) if (cnt[j] && nn[j] != 0xFFFF && Sgd[j][a] < Sgd[j][nn[j]]) nn[j] = (u16)a;
    }
}
static u32 sg_cut(u32 k) {   // the zones for k of them, largest first, into Zn; returns how many there are
    static u16 r[SG_G]; static float ar[SG_G]; static u8 z[SG_G]; if (k > Sgg) k = Sgg;
    for (u32 i = 0; i < Sgg; i++) { r[i] = (u16)i; ar[i] = 0; z[i] = 0; }
    for (u32 m = 0; m + k < Sgg; m++) for (u32 i = 0; i < Sgg; i++) if (r[i] == Sgma[m][1]) r[i] = Sgma[m][0];
    for (u32 i = 0; i < Sgn; i++) ar[r[Sgw[i]]] += Sp_[i].a;
    for (u32 q = 1; q <= k; q++) { u32 b = 0; float m = -1; for (u32 i = 0; i < Sgg; i++) if (r[i] == i && !z[i] && ar[i] > m) { m = ar[i]; b = i; } z[b] = (u8)q; }
    for (u32 i = 0; i < M.nt; i++) { u32 s = Sgr[Tr[i].isl]; Zn[i] = s == 0xFFFF ? 0 : z[r[Sgw[s]]]; } for (u32 i = 0; i < M.nt; i++) if (Tr[i].tw < i) Zn[i] = Zn[Tr[i].tw];   // (both sides of one face)
    return k;
}

// ---- the pictures: one level of at most 128 x 128 out of a texture file, unpacked in small steps. An added game's picture has up to 5 MB,
// and only the end of it is wanted: what is unpacked goes through a 32 KB ring and the wanted bytes are kept on the way.
typedef struct { u32 (*rd)(u32 off, u8 *b, u32 n); u32 off, left, raw, size, pos, bb, bn, ip, in, st, last, err, cap0, capn, w, h, fmt, lev, dim; u8 *o; } SgT;   // st: 0 a block's head, 1 stored, 2 packed, 3 done. dim: the largest level wanted; above 128 it is kept in Sgroom's memory (o)
static u8 *(*Sgroom)(u32 n); static SgT Sgt; static u8 Sgin[16384], Sgring[32768], Sgcap[16384 + 512]; static u32 Sgst; static u16 Sgl[1024], Sgq[512]; static InfHuff Sgh, Sgk; static float Sglab[128 * 128][3];
static u32 sg_byte(void) { SgT *t = &Sgt; if (t->ip == t->in) { u32 n = t->left < sizeof Sgin ? t->left : sizeof Sgin; if (!n || !t->rd(t->off, Sgin, n)) { t->err = 1; return 0; } t->off += n; t->left -= n; t->ip = 0; t->in = n; } return Sgin[t->ip++]; }
static void sg_need(u32 n) { while (Sgt.bn < n) { if (Sgt.ip == Sgt.in && !Sgt.left) { Sgt.bn += 8; if (Sgt.bn > 64 + n) Sgt.err = 1; continue; } Sgt.bb |= sg_byte() << Sgt.bn; Sgt.bn += 8; if (Sgt.err) return; } }   // (at the very end zeros follow)
static u32 sg_bits(u32 n) { if (!n) return 0; sg_need(n); u32 v = Sgt.bb & ((1u << n) - 1); Sgt.bb >>= n; Sgt.bn -= n; return v; }
static void sg_lut(InfHuff *h, const u8 *len, u32 n, u16 *l, u32 bits) {   // codes up to `bits` long by one look: symbol << 4 | length
    inf_huff_build(h, len, (int)n); for (u32 i = 0; i < 1u << bits; i++) l[i] = 0;
    u32 code = 0, next[16]; for (u32 i = 1; i < 16; i++) { code = (code + (i > 1 ? h->count[i - 1] : 0)) << 1; next[i] = code; }
    for (u32 s = 0; s < n; s++) { u32 k = len[s]; if (!k) continue; u32 c = next[k]++, r = 0; if (k > bits) continue; for (u32 i = 0; i < k; i++) r |= (c >> i & 1) << (k - 1 - i); for (; r < 1u << bits; r += 1u << k) l[r] = (u16)(s << 4 | k); }
}
static u32 sg_sym(const InfHuff *h, const u16 *l, u32 bits) {
    sg_need(15); u32 e = l[Sgt.bb & ((1u << bits) - 1)]; if (e) { Sgt.bb >>= e & 15; Sgt.bn -= e & 15; return e >> 4; }
    int code = 0, first = 0, index = 0; for (int k = 1; k < 16; k++) { code |= (int)(Sgt.bb & 1); Sgt.bb >>= 1; Sgt.bn--; int c = h->count[k]; if (code - c < first) return h->sym[index + (code - first)]; index += c; first += c; first <<= 1; code <<= 1; }
    Sgt.err = 2; return 256;
}
static void sg_head(void) {   // the file's head is here: which part to keep (it can begin within these 128 bytes)
    SgT *t = &Sgt; const u8 *b = Sgcap; u32 q = r32(b + 8), f = r32(b + 12) >> 8 & 255, mips = q & 63, w = q >> 6 & 0x1FFF, h = q >> 19, l = 0, tot = r32(b + 16);
    if (r32(b) != 0x00584554 || !mips || mips > 16 || (f != 0x13 && f != 0x17) || tot > t->size) { t->err = 3; return; }
    while (l + 1 < mips && ((w >> l) > t->dim || (h >> l) > t->dim)) l++;
    if ((w >> l) > 128 || (h >> l) > 128) { u32 n = (l + 1 < mips ? r32(b + 0x14 + 4 * l + 4) : tot) - r32(b + 0x14 + 4 * l); u8 *o = Sgroom && n <= t->size ? Sgroom(n) : 0; if (o) { for (u32 k = 0; k < 128; k++) o[k] = Sgcap[k]; t->o = o; } else while (l + 1 < mips && ((w >> l) > 128 || (h >> l) > 128)) l++; }
    u32 top = t->o == Sgcap ? 128 : t->dim; w >>= l; h >>= l; if (!w) w = 1; if (!h) h = 1; if (w > top || h > top || (w & (w - 1)) || (h & (h - 1))) { t->err = 4; return; }
    t->w = w; t->h = h; t->fmt = f; u32 end = l + 1 < mips ? r32(b + 0x14 + 4 * l + 4) : tot; t->cap0 = t->size - tot + r32(b + 0x14 + 4 * l); t->capn = t->size - tot + end - t->cap0; if (t->o == Sgcap && t->capn > 16384) t->capn = 16384; t->lev = l; for (u32 k = t->cap0; k < 128; k++) t->o[k - t->cap0] = t->o[k];
}
static inline void sg_out(u32 c) { SgT *t = &Sgt; Sgring[t->pos & 32767] = (u8)c; u32 k = t->pos++ - t->cap0; if (k < t->capn) { t->o[k] = (u8)c; if (!t->w && k == 127) sg_head(); } }
static void sg_open(u32 (*rd)(u32, u8 *, u32), u32 off, u32 cs, u32 size) {
    SgT z = {0}; Sgt = z; Sgt.rd = rd; Sgt.off = off; Sgt.left = cs; Sgt.size = size; Sgt.raw = cs == size; Sgt.capn = Sgt.dim = 128; Sgt.o = Sgcap; if (!Sgt.raw) { sg_byte(); sg_byte(); }
}
static int sg_more(u32 budget) {   // 1: not yet, 0: the picture is there (or err)
    SgT *t = &Sgt; u32 stop = t->pos + budget;
    while (!t->err && t->pos < stop) {
        if (t->w && t->pos >= t->cap0 + t->capn) return 0;
        if (t->raw) { sg_out(sg_byte()); continue; }
        if (t->st == 0) {
            if (t->last) { t->err = 6; break; } t->last = sg_bits(1); u32 y = sg_bits(2);
            if (y == 0) { sg_bits(t->bn & 7); Sgst = sg_bits(16); sg_bits(16); t->st = 1; continue; }
            static u8 len[320]; u32 nl = 288, nd = 32;
            if (y == 1) { for (u32 i = 0; i < 288; i++) len[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8; for (u32 i = 0; i < 32; i++) len[288 + i] = 5; }
            else if (y == 2) {
                static const u8 O[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15}; nl = sg_bits(5) + 257; nd = sg_bits(5) + 1; u32 nc = sg_bits(4) + 4, i = 0; for (u32 k = 0; k < 19; k++) len[k] = 0; for (u32 k = 0; k < nc; k++) len[O[k]] = (u8)sg_bits(3);
                sg_lut(&Sgh, len, 19, Sgl, 10); if (nl > 286 || nd > 30) { t->err = 7; break; }
                while (i < nl + nd && !t->err) { u32 s = sg_sym(&Sgh, Sgl, 10), r = 1, v = 0; if (s < 16) v = s; else if (s == 16) { if (!i) { t->err = 8; break; } v = len[i - 1]; r = 3 + sg_bits(2); } else if (s == 17) r = 3 + sg_bits(3); else r = 11 + sg_bits(7); if (i + r > nl + nd) { t->err = 8; break; } while (r--) len[i++] = (u8)v; }
            } else { t->err = 9; break; }
            static u8 dl[32]; for (u32 i = 0; i < nd; i++) dl[i] = len[nl + i]; sg_lut(&Sgk, dl, nd, Sgq, 9); sg_lut(&Sgh, len, nl, Sgl, 10); t->st = 2; continue;
        }
        if (t->st == 1) { if (!Sgst) { t->st = 0; continue; } Sgst--; sg_out(sg_bits(8)); continue; }
        u32 s = sg_sym(&Sgh, Sgl, 10); if (s < 256) { sg_out(s); continue; } if (s == 256) { t->st = 0; continue; }
        s -= 257; if (s >= 29) { t->err = 10; break; } u32 n = INF_LBASE[s] + sg_bits(INF_LEXT[s]), k = sg_sym(&Sgk, Sgq, 9); if (k >= 30) { t->err = 11; break; } u32 d = INF_DBASE[k] + sg_bits(INF_DEXT[k]); if (d > t->pos || d > 32768) { t->err = 12; break; }
        while (n--) sg_out(Sgring[(t->pos - d) & 32767]);
    }
    return t->err ? 0 : 1;
}
static int sg_picture(void) {   // the kept level (4 x 4 blocks, in the console's order) -> Sglab
    SgT *t = &Sgt; if (t->err || !t->w) return 0; u32 bp = t->fmt == 0x13 ? 8 : 16, wb = (t->w + 3) / 4, hb = (t->h + 3) / 4, bh = 16, gw = (wb * bp + 63) / 64; while (bh > 1 && hb <= bh / 2 * 8) bh /= 2;
    for (u32 y = 0; y < hb; y++) for (u32 x = 0; x < wb; x++) {
        u32 xb = x * bp, at = y / (8 * bh) * 512 * bh * gw + xb / 64 * 512 * bh + y % (8 * bh) / 8 * 512 + xb % 64 / 32 * 256 + y % 8 / 2 * 64 + xb % 32 / 16 * 32 + y % 2 * 16 + xb % 16; if (at + bp > t->capn) continue;
        const u8 *b = Sgcap + at + bp - 8; u32 c0 = r16(b), c1 = r16(b + 2), ix = r32(b + 4), c[4][3]; float l[4][3];
        for (int k = 0; k < 2; k++) { u32 v = k ? c1 : c0, r = v >> 11, g = v >> 5 & 63, q = v & 31; c[k][0] = r << 3 | r >> 2; c[k][1] = g << 2 | g >> 4; c[k][2] = q << 3 | q >> 2; }
        for (int k = 0; k < 3; k++) if (bp == 16 || c0 > c1) { c[2][k] = (2 * c[0][k] + c[1][k]) / 3; c[3][k] = (c[0][k] + 2 * c[1][k]) / 3; } else { c[2][k] = (c[0][k] + c[1][k]) / 2; c[3][k] = 0; }
        for (int k = 0; k < 4; k++) sg_lab(c[k][0], c[k][1], c[k][2], l[k]);
        for (u32 k = 0; k < 16; k++) { u32 px = 4 * x + (k & 3), py = 4 * y + k / 4; if (px < t->w && py < t->h) for (int j = 0; j < 3; j++) Sglab[py * t->w + px][j] = l[ix >> 2 * k & 3][j]; }
    }
    return 1;
}
// a surface file's base pictures: for material i of the piece (by the hash of its name) the path, 0 = none
static const char *sg_base(const u8 *d, u32 n, u32 hash) {
    if (n < 0x20 || r32(d) != 0x004C524D) return 0; u32 nm = r32(d + 8), nt = r32(d + 12), to = r32(d + 0x14), mo = r32(d + 0x18); if (nm > 256 || nt > 256 || to + nt * 0x4C > n || mo + nm * 0x3C > n) return 0;
    for (u32 i = 0; i < nm; i++) { const u8 *r = d + mo + i * 0x3C; if (r32(r + 4) != hash) continue; u32 c = r32(r + 0x34), e = c + r32(r + 8); if (e > n) e = n;
        for (; c + 12 <= e; c += 12) { u32 f = r32(d + c), v = r32(d + c + 4); if ((f >> 4 & 0xFFF) != 0xCDC) break; if ((f & 15) == 3 && v && v <= nt && r32(d + c + 8) == 0xCD06F371u) return (const char *)d + to + (v - 1) * 0x4C + 12; } return 0; }
    return 0;
}
