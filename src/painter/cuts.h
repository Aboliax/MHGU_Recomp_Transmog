// An exact far to near order for a piece, from any side: its triangles are cut once, where the plane of one runs through another, and put
// in a tree by those planes (a BSP). Walking the tree with the view's direction gives the order. Without it a long blade's triangles,
// sorted by their middles, showed parts that lie behind (Tomb Saber). Made when a piece is read; a piece that needs too many cuts has none.
// Included after mesh.h and viewcore.h. The view, the pick and the picture then work on these lists; Par tells the piece's own triangle.
#ifndef CU_T
#define CU_T 24576
#define CU_V 20480   // 97 of 100 of the game's weapons and 99 of its armor fit
#endif
// The others get room for this many, from the game's heap when the first one is shown (cu_big): then all of the game's own
// armor fits (the largest needs 35,271 and 23,842) but four, which no number a u16 can count is enough for, and all but 15 of its weapons; more
// would make those turn at half the speed. Without a tree such a piece flickered while it turned (the women's Dreadking Mail).
#define CU_TB 40960
#define CU_VB 28672
static CV Cv_[CU_V], *Cv = Cv_; static CT Ct_[CU_T], *Ct = Ct_; static CM Cmk_[CU_V], *Cmk = Cmk_; static CN Cnd_[CU_T], *Cnd = Cnd_; static u16 Par_[CU_T], Cnx_[CU_T], *Par = Par_, *Cnx = Cnx_; static u8 Czn_[CU_T], *Czn = Czn_;
static float Cs_[4][CU_V], *Cs[4] = {Cs_[0], Cs_[1], Cs_[2], Cs_[3]}; static u16 Co_[3][CU_T], *Co[3] = {Co_[0], Co_[1], Co_[2]};   // (Cs, Co: the view's room, like mesh.h's Sx.. and Ord..)
static u32 Cut = CU_T, Cuv = CU_V;   // how many there is room for
#define CU_BIG (CU_VB * (sizeof(CV) + sizeof(CM) + 16) + CU_TB * (sizeof(CT) + sizeof(CN) + 11) + 64)
static void cu_big(u8 *p) {   // CU_BIG bytes, at a multiple of 16
    Cv = (CV *)p; p += CU_VB * sizeof(CV); Cnd = (CN *)p; p += CU_TB * sizeof(CN); Cmk = (CM *)p; p += CU_VB * sizeof(CM); for (u32 i = 0; i < 4; i++) { Cs[i] = (float *)p; p += CU_VB * 4; }
    Ct = (CT *)p; p += CU_TB * sizeof(CT); for (u32 i = 0; i < 3; i++) { Co[i] = (u16 *)p; p += CU_TB * 2; } Par = (u16 *)p; p += CU_TB * 2; Cnx = (u16 *)p; p += CU_TB * 2; Czn = p; Cut = CU_TB; Cuv = CU_VB;
}
static u32 Cnv, Cnt, Cnn, Cno;   // points, triangles, tree nodes; Cno: the points that are the piece's own
static float cu_d(const CN *n, const float *p) { return n->n[0] * p[0] + n->n[1] * p[1] + n->n[2] * p[2] - n->d; }
static int cu_plane(u32 t, CN *n) {
    const float *a = Cv[Ct[t].v[0]].p, *b = Cv[Ct[t].v[1]].p, *c = Cv[Ct[t].v[2]].p; float e[3], f[3]; for (int k = 0; k < 3; k++) { e[k] = b[k] - a[k]; f[k] = c[k] - a[k]; }
    n->n[0] = e[1] * f[2] - e[2] * f[1]; n->n[1] = e[2] * f[0] - e[0] * f[2]; n->n[2] = e[0] * f[1] - e[1] * f[0]; float l = n->n[0] * n->n[0] + n->n[1] * n->n[1] + n->n[2] * n->n[2];
    if (l < 1e-12f) return 0; l = 1.0f / __builtin_sqrtf(l); for (int k = 0; k < 3; k++) n->n[k] *= l; n->d = n->n[0] * a[0] + n->n[1] * a[1] + n->n[2] * a[2]; return 1;
}
static u32 cu_mid(u32 a, u32 b, float da, float db) {   // the point of an edge that lies on the plane; the same for both sides of the edge
    if (a > b) { u32 x = a; a = b; b = x; float f = da; da = db; db = f; } float s = da / (da - db); if (Cnv >= Cuv) return 0xFFFF;
    CV *o = &Cv[Cnv]; for (int k = 0; k < 3; k++) { o->p[k] = Cv[a].p[k] + (Cv[b].p[k] - Cv[a].p[k]) * s; o->n[k] = 0; } for (int k = 0; k < 2; k++) o->uv[k] = Cv[a].uv[k] + (Cv[b].uv[k] - Cv[a].uv[k]) * s;
    Cmk[Cnv].a = (u16)a; Cmk[Cnv].b = (u16)b; Cmk[Cnv].s = s; return Cnv++;
}
static int cu_add(u32 from, u32 a, u32 b, u32 c, u16 *list) { if (Cnt >= Cut || a == 0xFFFF || b == 0xFFFF || c == 0xFFFF) return 0; Ct[Cnt] = Ct[from]; Ct[Cnt].v[0] = (u16)a; Ct[Cnt].v[1] = (u16)b; Ct[Cnt].v[2] = (u16)c; Par[Cnt] = Par[from]; Cnx[Cnt] = *list; *list = (u16)Cnt++; return 1; }
static int cu_make(void) {   // from the piece that is loaded: 1 when there is a tree
    static struct { u16 list, up; u8 side; } st[256]; u32 sp = 0; float eps = M.r * 1.2e-4f; Cnv = Cno = M.nv; Cnt = M.nt; Cnn = 0; if (M.nt > Cut || M.nv > Cuv) return Cnn = 0;
    for (u32 i = 0; i < M.nv; i++) memcpy(&Cv[i], &V[i], sizeof(CV)); u16 all = 0xFFFF; for (u32 i = M.nt; i-- > 0;) { memcpy(&Ct[i], &Tr[i], sizeof(CT)); Par[i] = (u16)i; CN x; if (!cu_plane(i, &x)) continue; Cnx[i] = all; all = (u16)i; }
    if (all == 0xFFFF) return 0; st[sp].list = all; st[sp].up = 0xFFFF; st[sp++].side = 0;
    while (sp) {
        sp--; u16 list = st[sp].list; u32 up = st[sp].up, side = st[sp].side, n = 0; for (u16 t = list; t != 0xFFFF; t = Cnx[t]) n++;
        // the plane that cuts least: some of them tried on some of the others
        u32 step = n / 24 + 1, on = n / 200 + 1, i = 0; float best = 1e9f; CN b, x; int have = 0;
        for (u16 t = list; t != 0xFFFF; t = Cnx[t], i++) {
            if (i % step || !cu_plane(t, &x)) continue; int cut = 0, f = 0, k = 0; u32 j = 0;
            for (u16 o = list; o != 0xFFFF; o = Cnx[o], j++) { if (j % on) continue; int p = 0, m = 0; for (int q = 0; q < 3; q++) { float d = cu_d(&x, Cv[Ct[o].v[q]].p); p |= d > eps; m |= d < -eps; } if (p && m) cut++; else if (p) f++; else if (m) k++; }
            float w = 4.0f * (float)cut + (float)(f > k ? f - k : k - f); if (w < best) { best = w; b = x; have = 1; if (n < 2) break; }
        }
        if (!have) { b.n[0] = b.n[1] = 0; b.n[2] = 1; b.d = 1e9f; }   // (only slivers: any order does)
        if (Cnn >= Cut) return Cnn = 0; u32 me = Cnn++; b.in = b.kid[0] = b.kid[1] = 0xFFFF; u16 half[2] = {0xFFFF, 0xFFFF}, last = 0xFFFF;
        for (u16 t = list, nx; t != 0xFFFF; t = nx) {
            nx = Cnx[t]; float d[3]; int p = 0, m = 0; const u16 *v = Ct[t].v; for (int q = 0; q < 3; q++) { d[q] = cu_d(&b, Cv[v[q]].p); if (d[q] > eps) p++; else if (d[q] < -eps) m++; else d[q] = 0; }
            if (!have || (!p && !m)) { Cnx[t] = 0xFFFF; if (last == 0xFFFF) b.in = t; else Cnx[last] = t; last = t; continue; }   // in the plane: they stay in the game's order
            if (!p || !m) { u32 s = !p; Cnx[t] = half[s]; half[s] = t; continue; }
            u32 q = 0; if (p + m == 2) { while (d[q] != 0) q++; }   // through a corner: that one first
            else { while (!(p == 1 ? d[q] > 0 : d[q] < 0)) q++; }   // the corner that is alone on its side
            u32 A = v[q], B = v[(q + 1) % 3], C = v[(q + 2) % 3]; float dA = d[q], dB = d[(q + 1) % 3], dC = d[(q + 2) % 3];
            if (p + m == 2) { u32 e = cu_mid(B, C, dB, dC); u32 s = dB < 0; if (!cu_add(t, A, B, e, &half[s]) || !cu_add(t, A, e, C, &half[!s])) return Cnn = 0; }
            else { u32 e = cu_mid(A, B, dA, dB), g = cu_mid(A, C, dA, dC); u32 s = dA < 0; if (!cu_add(t, A, e, g, &half[s]) || !cu_add(t, e, B, C, &half[!s]) || !cu_add(t, e, C, g, &half[!s])) return Cnn = 0; }
        }
        Cnd[me] = b; if (up != 0xFFFF) Cnd[up].kid[side] = (u16)me;
        for (u32 s = 0; s < 2; s++) if (half[s] != 0xFFFF) { if (sp >= 256) return Cnn = 0; st[sp].list = half[s]; st[sp].up = (u16)me; st[sp++].side = (u8)s; }
    }
    return 1;
}
