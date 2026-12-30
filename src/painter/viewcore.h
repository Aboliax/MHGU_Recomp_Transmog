// The painter's per-frame work on a detailed piece: place, sort, leave out what is hidden, put the rest in as few drawing steps as
// possible, write the vertices. Compiled twice from this text: in the plugin (mesh.h's arrays, plain pointers) and in the padtype engine
// module, which does the same on the same memory as native code, many times faster. VB = where the console's memory starts (0 in the plugin).
//
// Fewer steps: a picture change is a step for the port and the graphics card, and drawn strictly far to near a feathered piece changed
// picture thousands of times (an inverted zone twice a triangle). Order only matters where triangles cover each other, so each one gets a
// layer: the same as what lies under it if that has the same picture (their order stays), else one more. Layer by layer, picture by
// picture, gives the same image in a few dozen steps. An inverted triangle (its color, then the picture's light parts in black) never
// shares a layer with another one under it.
#ifndef VB
#define VB 0
#endif
#define VP(T, a) ((T *)(VB + (a)))
typedef struct { float p[3], n[3], uv[2]; } CV;                          // = PV
typedef struct { u16 v[3], isl; u8 mesh, mat; u8 two, by; u16 tw; } CT;   // = PT; two: only counts when it faces the viewer (s < 0)
typedef struct { float x, y, u, v; u32 c; } CD;                          // = ImDrawVert
typedef struct { float n[3], d; u16 in, kid[2], pad; } CN;             // a node of cuts.h's tree: its plane, its triangles, what is before and behind it
typedef struct { u16 a, b; float s; } CM;                              // a point made by a cut: that far from a to b
#define VC_VERSION 3u
enum { VC_VIEW, VC_HIT, VC_FILL, VC_SCAN };   // what the engine module is asked: mhgu_mesh_view(list, VC, op); VC_FILL fills what PrimReserve(list, 3n, 3n) just set aside
typedef struct {
    u32 ver, V, Tr, Sx, Sy, Sz, Sl, Ord, Ok, Ot, Zn, D, gw, gh;   // D: 2 * gw * gh words of room
    u32 nv, nt; float c[3], r, yaw, pitch, cx, cy, sc, x0, y0, x1, y1;
    u8 cut[64]; u32 tidy;   // cut: of each material, has holes (hides nothing); tidy: rounds of putting right what the sort got wrong
    u8 kind[12];            // of each zone: 0 the game's picture, 1 whiteout, 2 inverted, 3 no picture
    u32 nsee, nlay;         // out: how many of Ord are drawn, layers. Ok[t] = layer << 8 | kind << 6 | material
    float px, py, pr; int hit; u32 sum, full;   // sum: of the zones, to see a change; full: all of what the tool takes at `at` is in `zone`
    // for picking: the point, how far beside it still counts -> the triangle or -1
    // for vc_fill
    u32 k, n, pass, zone, tool, at, hl; float br, wu, wv; u32 pic, col[12], hcol[12];   // Ord[k .. k + n), colors by zone, under the tool; hl: there is something under it
    u32 Nd, Nx, Mk, nn, no;   // cuts.h: the tree, the next triangle of a node, the made points; nn nodes (0: no tree), no: the points before the made ones
} VC;
static float vc_min(float a, float b, float c) { a = a < b ? a : b; return a < c ? a : c; }
static float vc_max(float a, float b, float c) { a = a > b ? a : b; return a > c ? a : c; }
static float vc_sin(float a) { a *= 0.15915494f; a -= (float)(int)a; if (a < 0) a += 1; a = a > 0.5f ? a - 1 : a; float b = a < 0 ? -a : a, y = 8 * a - 16 * a * b; b = y < 0 ? -y : y; return 0.775f * y + 0.225f * y * b; }
static void vc_place(VC *q) {
    const CV *V = VP(const CV, q->V); const CT *Tr = VP(const CT, q->Tr); float *Sx = VP(float, q->Sx), *Sy = VP(float, q->Sy), *Sz = VP(float, q->Sz), *Sl = VP(float, q->Sl);
    float cw = vc_sin(q->yaw + 1.5707963f), sw = vc_sin(q->yaw), cp_ = vc_sin(q->pitch + 1.5707963f), sp = vc_sin(q->pitch), cx = q->cx, cy = q->cy, sc = q->sc;
    u32 no = q->nn ? q->no : q->nv;
    for (u32 i = 0; i < no; i++) {
        const CV *v = &V[i]; float x = v->p[0] - q->c[0], y = v->p[1] - q->c[1], z = v->p[2] - q->c[2], a = x * cw + z * sw, b = z * cw - x * sw;
        Sx[i] = cx + a * sc; Sy[i] = cy - (y * cp_ - b * sp) * sc; Sz[i] = b * cp_ + y * sp;
        float nb = v->n[2] * cw - v->n[0] * sw, nx = v->n[0] * cw + v->n[2] * sw, ny = v->n[1] * cp_ - nb * sp, nz = nb * cp_ + v->n[1] * sp;
        float l = (nz < 0 ? -nz : nz) * 0.72f + ny * 0.2f - nx * 0.12f; Sl[i] = l < 0 ? 0.34f : l > 1 ? 1.0f : 0.34f + 0.66f * l;
    }
    if (q->nn) {   // the tree gives the order, far to near
        const CM *K = VP(const CM, q->Mk); for (u32 i = no; i < q->nv; i++) { const CM *m = &K[i - no]; u32 a = m->a, b = m->b; float t = m->s; Sx[i] = Sx[a] + (Sx[b] - Sx[a]) * t; Sy[i] = Sy[a] + (Sy[b] - Sy[a]) * t; Sz[i] = Sz[a] + (Sz[b] - Sz[a]) * t; Sl[i] = Sl[a] + (Sl[b] - Sl[a]) * t; }
        const CN *N = VP(const CN, q->Nd); const u16 *Nx = VP(const u16, q->Nx); u16 *O = VP(u16, q->Ord), st[258]; u32 top = 0, n = 0; float dx = -sw * cp_, dy = sp, dz = cw * cp_;   // (towards the viewer)
        for (u32 at = 0; at != 0xFFFF || top;) {
            if (at != 0xFFFF) { u32 f = N[at].n[0] * dx + N[at].n[1] * dy + N[at].n[2] * dz >= 0; if (top > 256) break; st[top++] = (u16)at; at = N[at].kid[f]; continue; }   // what is behind this plane first
            at = st[--top]; for (u32 t = N[at].in; t != 0xFFFF; t = Nx[t]) O[n++] = (u16)t;
            u32 f = N[at].n[0] * dx + N[at].n[1] * dy + N[at].n[2] * dz >= 0; at = N[at].kid[!f];
        }
        q->nsee = n; return;
    }
    u16 *k = VP(u16, q->Ok), *tmp = VP(u16, q->Ot), *Ord = VP(u16, q->Ord); float s = 16000.0f / q->r; u32 nt = q->nt;   // two counting passes on a 16-bit depth
    for (u32 i = 0; i < nt; i++) { float z = (Sz[Tr[i].v[0]] + Sz[Tr[i].v[1]] + Sz[Tr[i].v[2]]) * (1.0f / 3); int d = (int)(z * s) + 32768; k[i] = (u16)(d < 0 ? 0 : d > 65535 ? 65535 : d); }
    for (int p = 0; p < 2; p++) {
        u32 cnt[256]; for (u32 i = 0; i < 256; i++) cnt[i] = 0;
        for (u32 i = 0; i < nt; i++) cnt[k[i] >> 8 * p & 255]++;
        for (u32 i = 0, a = 0; i < 256; i++) { u32 c = cnt[i]; cnt[i] = a; a += c; }
        for (u32 i = 0; i < nt; i++) { u32 t = p ? tmp[i] : i; (p ? Ord : tmp)[cnt[k[t] >> 8 * p & 255]++] = (u16)t; }
    }
}
typedef struct { float ax, ay, bx, by, cx, cy, z0, za, zb; int X0, X1, Y0, Y1; } Ras;   // a triangle on the coarse grid: the cells whose middle it covers
static int vc_ras(const VC *q, const CT *t, Ras *r) {
    const float *Sx = VP(const float, q->Sx), *Sy = VP(const float, q->Sy); float kx = (float)q->gw / (q->x1 - q->x0), ky = (float)q->gh / (q->y1 - q->y0); int W = (int)q->gw, H = (int)q->gh;
    r->ax = (Sx[t->v[0]] - q->x0) * kx - 0.5f; r->ay = (Sy[t->v[0]] - q->y0) * ky - 0.5f; r->bx = (Sx[t->v[1]] - q->x0) * kx - 0.5f; r->by = (Sy[t->v[1]] - q->y0) * ky - 0.5f; r->cx = (Sx[t->v[2]] - q->x0) * kx - 0.5f; r->cy = (Sy[t->v[2]] - q->y0) * ky - 0.5f;
    float lx = vc_min(r->ax, r->bx, r->cx), hx = vc_max(r->ax, r->bx, r->cx), ly = vc_min(r->ay, r->by, r->cy), hy = vc_max(r->ay, r->by, r->cy), s = (r->bx - r->ax) * (r->cy - r->ay) - (r->cx - r->ax) * (r->by - r->ay);
    if (!(hx >= 0 && hy >= 0 && lx <= (float)(W - 1) && ly <= (float)(H - 1)) || s == 0) return 0;
    if (s < 0) { float f = r->bx; r->bx = r->cx; r->cx = f; f = r->by; r->by = r->cy; r->cy = f; }
    const float *Sz = VP(const float, q->Sz); float A = Sz[t->v[0]], B = Sz[t->v[1]], C = Sz[t->v[2]], k = 1 / s; if (s < 0) { float f = B; B = C; C = f; k = -k; }   // its depth over the grid: z0 + za x + zb y
    r->za = ((B - A) * (r->cy - r->ay) - (C - A) * (r->by - r->ay)) * k; r->zb = ((C - A) * (r->bx - r->ax) - (B - A) * (r->cx - r->ax)) * k; r->z0 = A - r->za * r->ax - r->zb * r->ay;
    r->X0 = lx <= 0 ? 0 : (int)lx + ((float)(int)lx < lx); r->X1 = hx >= (float)(W - 1) ? W - 1 : (int)hx; r->Y0 = ly <= 0 ? 0 : (int)ly + ((float)(int)ly < ly); r->Y1 = hy >= (float)(H - 1) ? H - 1 : (int)hy;
    return 1;
}
#define RAS_CELLS(r, body) for (int y = (r).Y0; y <= (r).Y1; y++) { \
    float u_ = ((r).bx - (r).ax) * ((float)y - (r).ay) - ((r).by - (r).ay) * ((float)(r).X0 - (r).ax), v_ = ((r).cx - (r).bx) * ((float)y - (r).by) - ((r).cy - (r).by) * ((float)(r).X0 - (r).bx), w_ = ((r).ax - (r).cx) * ((float)y - (r).cy) - ((r).ay - (r).cy) * ((float)(r).X0 - (r).cx); \
    for (int x = (r).X0; x <= (r).X1; x++) { if (u_ >= 0 && v_ >= 0 && w_ >= 0) { u32 cell = (u32)y * q->gw + (u32)x; body } u_ -= (r).by - (r).ay; v_ -= (r).cy - (r).by; w_ -= (r).ay - (r).cy; } }
// every cell the triangle touches, its edges a little wider: what decides which one is drawn later must not miss a thin one
#define RAS_TOUCH(q, t, body) { const float *X_ = VP(const float, (q)->Sx), *Y_ = VP(const float, (q)->Sy); float kx_ = (float)(q)->gw / ((q)->x1 - (q)->x0), ky_ = (float)(q)->gh / ((q)->y1 - (q)->y0), px_[3], py_[3]; \
    for (int j = 0; j < 3; j++) { px_[j] = (X_[(t)->v[j]] - (q)->x0) * kx_; py_[j] = (Y_[(t)->v[j]] - (q)->y0) * ky_; } \
    float ylo_ = vc_min(py_[0], py_[1], py_[2]) - 0.05f, yhi_ = vc_max(py_[0], py_[1], py_[2]) + 0.05f; if (yhi_ >= 0 && ylo_ < (float)(q)->gh) { \
    int y0_ = ylo_ <= 0 ? 0 : (int)ylo_, y1_ = yhi_ >= (float)(q)->gh ? (int)(q)->gh - 1 : (int)yhi_; \
    for (int y = y0_; y <= y1_; y++) { float a_ = (float)y - 0.05f, b_ = (float)y + 1.05f, lo_ = 1e9f, hi_ = -1e9f; \
        for (int j = 0; j < 3; j++) { int k_ = j == 2 ? 0 : j + 1; float xa = px_[j], ya = py_[j], xb = px_[k_], yb = py_[k_]; if (ya > yb) { float f_ = xa; xa = xb; xb = f_; f_ = ya; ya = yb; yb = f_; } if (yb < a_ || ya > b_) continue; \
            float g_ = yb - ya > 1e-6f ? (xb - xa) / (yb - ya) : 0, u_ = ya < a_ ? xa + (a_ - ya) * g_ : xa, w_ = yb > b_ ? xa + (b_ - ya) * g_ : xb; if (u_ < lo_) lo_ = u_; if (u_ > hi_) hi_ = u_; if (w_ < lo_) lo_ = w_; if (w_ > hi_) hi_ = w_; } \
        lo_ -= 0.05f; hi_ += 0.05f; if (hi_ < 0 || lo_ >= (float)(q)->gw) continue; int x0__ = lo_ <= 0 ? 0 : (int)lo_, x1__ = hi_ >= (float)(q)->gw ? (int)(q)->gw - 1 : (int)hi_; \
        for (int x = x0__; x <= x1__; x++) { u32 cell = (u32)y * (q)->gw + (u32)x; body } } } }
#define RAS_Z(r) ((r).z0 + (r).za * (float)x + (r).zb * (float)y)
static void vc_see(VC *q) {   // to the front of Ord: not what is outside the window or turned away, nor what is too small to see or behind others
    const CT *Tr = VP(const CT, q->Tr); const float *Sx = VP(const float, q->Sx), *Sy = VP(const float, q->Sy), *Sz = VP(const float, q->Sz); u16 *Ord = VP(u16, q->Ord), *Ot = VP(u16, q->Ot); float *D = VP(float, q->D);
    int many = q->nt > 3000, W = (int)q->gw, H = (int)q->gh; u32 cells = q->gw * q->gh, n = 0; float kx = (float)W / (q->x1 - q->x0), ky = (float)H / (q->y1 - q->y0), mar = q->r * 0.012f; Ras r; u32 all = q->nn ? q->nsee : q->nt; if (q->nn) many = 0;
    for (u32 i = 0; i < all; i++) {
        u32 t = Ord[i], a = Tr[t].v[0], b = Tr[t].v[1], c = Tr[t].v[2]; float ax = Sx[a], ay = Sy[a], bx = Sx[b], by = Sy[b], cx = Sx[c], cy = Sy[c];
        float s = (bx - ax) * (cy - ay) - (cx - ax) * (by - ay); if ((many && s < 0.3f && s > -0.3f) || (Tr[t].two && s > 0)) continue;
        if (vc_max(ax, bx, cx) >= q->x0 && vc_min(ax, bx, cx) <= q->x1 && vc_max(ay, by, cy) >= q->y0 && vc_min(ay, by, cy) <= q->y1) Ord[n++] = (u16)t;
    }
    if (q->nn) { q->nsee = n; return; }   // (the order is right: what is hidden is drawn over)
    for (u32 i = 0; i < cells; i++) D[i] = -1e9f;
    for (u32 i = n; i-- > 0;) { const CT *t = &Tr[Ord[i]]; if (q->cut[t->mat & 63] || !vc_ras(q, t, &r)) continue; RAS_CELLS(r, float z = RAS_Z(r); if (z > D[cell]) D[cell] = z;) }
    q->nsee = 0;
    for (u32 i = 0; i < n; i++) {
        const CT *t = &Tr[Ord[i]]; int in = 0;
        for (int j = 0; j < 3 && !in; j++) {   // a corner in sight (what lies between the cells' middles counts too)
            int x = (int)((Sx[t->v[j]] - q->x0) * kx), y = (int)((Sy[t->v[j]] - q->y0) * ky); if (x >= 0 && y >= 0 && x < W && y < H) in = Sz[t->v[j]] + mar >= D[y * W + x];
        }
        if (!in && vc_ras(q, t, &r)) RAS_CELLS(r, if (RAS_Z(r) + mar * 0.5f >= D[cell]) { in = 1; y = r.Y1; break; })
        if (in) Ord[q->nsee++] = Ord[i];
    }
    // Sorted by their middles, two triangles can still be the wrong way round. Where the last one drawn in a cell is not the nearest, the nearest goes right after it.
    if (!q->tidy || !q->nsee) return;
    u16 *N = (u16 *)(D + cells), *I = N + cells; u32 *key = VP(u32, q->D); n = q->nsee; if (n > cells / 2) return;
    for (u32 i = 0; i < cells; i++) { D[i] = -1e9f; N[i] = 0xFFFF; }
    for (u32 i = n; i-- > 0;) if (vc_ras(q, &Tr[Ord[i]], &r)) RAS_CELLS(r, float z = RAS_Z(r); if (z > D[cell] + mar * 0.05f) { D[cell] = z; N[cell] = (u16)i; })
    // the depths are done with: their room holds the keys, place << 12 and a little more for what moves up
    for (u32 i = 0; i < n; i++) { key[i] = i << 12; Ot[i] = Ord[i]; }
    for (u32 round = 0; round < q->tidy; round++) {
        u32 moved = 0; for (u32 i = 0; i < cells; i++) I[i] = 0xFFFF;
        for (u32 i = 0; i < n; i++) if (vc_ras(q, &Tr[Ot[i]], &r)) RAS_CELLS(r, if (I[cell] == 0xFFFF || key[i] > key[I[cell]]) I[cell] = (u16)i;)
        for (u32 i = 0; i < cells; i++) if (N[i] != 0xFFFF && I[i] != N[i] && key[N[i]] <= key[I[i]]) { key[N[i]] = key[I[i]] + 1; moved++; }
        if (!moved) break;
    }
    u16 *o0 = I, *o1 = I + n; for (u32 i = 0; i < n; i++) o0[i] = (u16)i;
    for (int p = 0; p < 3; p++) {   // sorted again by the keys (28 bits: 10 + 10 + 8)
        u32 sh = (u32)p * 10; static u32 cnt[1024]; for (u32 i = 0; i < 1024; i++) cnt[i] = 0;
        for (u32 i = 0; i < n; i++) cnt[key[o0[i]] >> sh & 1023]++;
        for (u32 i = 0, a = 0; i < 1024; i++) { u32 c = cnt[i]; cnt[i] = a; a += c; }
        for (u32 i = 0; i < n; i++) o1[cnt[key[o0[i]] >> sh & 1023]++] = o0[i];
        u16 *f = o0; o0 = o1; o1 = f;
    }
    for (u32 i = 0; i < n; i++) Ord[i] = Ot[o0[i]];
}
static void vc_layers(VC *q) {
    const CT *Tr = VP(const CT, q->Tr); const u8 *Zn = VP(const u8, q->Zn); u16 *Ord = VP(u16, q->Ord), *Ok = VP(u16, q->Ok), *Ot = VP(u16, q->Ot); u32 *L = VP(u32, q->D), *L2 = L + q->gw * q->gh; Ras r; q->nlay = 0;
  for (u32 from_ = 0, to_ = q->nsee, i = 0; from_ < q->nsee; from_ = to_, to_ = q->nsee) {   // (all at once, or a new start where the layers run out)
    for (u32 c = 0; c < q->gw * q->gh * (q->nn ? 2 : 1); c++) L[c] = 0;   // the topmost code of each cell + 1
    for (i = from_; i < to_; i++) {
        u32 t = Ord[i], kd = q->kind[Zn[t]], key = kd == 3 ? 0xC0 : kd << 6 | (Tr[t].mat & 63), lay = 0, one = 0, in = !q->nn && vc_ras(q, &Tr[t], &r);
#define UNDER(e) { u32 o = (e); if (o) { o--; u32 n = (o >> 8) + ((o & 255) != key || kd == 2); if (n > lay) lay = n; } }
        if (in) { RAS_CELLS(r, one = 1; UNDER(L[cell])) }
        if (q->nn) {   // (inverted: its neighbour touches the same cells and may share the layer; what covers the same cells may not)
            RAS_TOUCH(q, &Tr[t], one = 1; u32 o = L[cell]; if (o) { o--; u32 n = (o >> 8) + ((o & 255) != key); if (n > lay) lay = n; })
            in = kd == 2 && vc_ras(q, &Tr[t], &r); if (in) { RAS_CELLS(r, UNDER(L2[cell])) }
        }
        u32 mid = 0; if (!one) {   // smaller than a cell: the one it is in
            const float *Sx = VP(const float, q->Sx), *Sy = VP(const float, q->Sy); int x = (int)((Sx[Tr[t].v[0]] - q->x0) * (float)q->gw / (q->x1 - q->x0)), y = (int)((Sy[Tr[t].v[0]] - q->y0) * (float)q->gh / (q->y1 - q->y0));
            if (x >= 0 && y >= 0 && x < (int)q->gw && y < (int)q->gh) { mid = (u32)y * q->gw + (u32)x + 1; UNDER(L[mid - 1]) }
        }
        if (lay > 254 && q->nn) { to_ = i; break; }
        if (lay > 254) lay = 254; if (lay + 1 > q->nlay) q->nlay = lay + 1;
        u32 code = lay << 8 | key; Ok[t] = (u16)code;
        if (q->nn) { RAS_TOUCH(q, &Tr[t], if (L[cell] < code + 1) L[cell] = code + 1;) if (in) { RAS_CELLS(r, if (L2[cell] < code + 1) L2[cell] = code + 1;) } }
        else if (one) { RAS_CELLS(r, if (L[cell] < code + 1) L[cell] = code + 1;) } else if (mid && L[mid - 1] < code + 1) L[mid - 1] = code + 1;
    }
    for (int p = 0; p < 2; p++) {   // by layer, then picture; far to near stays within one
        u16 *from = p ? Ot : Ord, *to = p ? Ord : Ot; u32 cnt[256]; for (u32 i = 0; i < 256; i++) cnt[i] = 0;
        for (u32 i = from_; i < to_; i++) cnt[Ok[from[i]] >> 8 * p & 255]++;
        for (u32 i = 0, a = from_; i < 256; i++) { u32 c = cnt[i]; cnt[i] = a; a += c; }
        for (u32 i = from_; i < to_; i++) { u32 t = from[i]; to[cnt[Ok[t] >> 8 * p & 255]++] = (u16)t; }
    }
  }
}
static void vc_view(VC *q) { vc_place(q); vc_see(q); vc_layers(q); }
static int vc_pick(const VC *q, float x, float y) {   // the nearest triangle under a point, -1 none
    const CT *Tr = VP(const CT, q->Tr); const float *Sx = VP(const float, q->Sx), *Sy = VP(const float, q->Sy), *Sz = VP(const float, q->Sz); int best = -1; float bz = -1e9f;
    for (u32 i = 0; i < q->nt; i++) {
        u32 a = Tr[i].v[0], b = Tr[i].v[1], c = Tr[i].v[2]; float ax = Sx[a] - x, ay = Sy[a] - y, bx = Sx[b] - x, by = Sy[b] - y, qx = Sx[c] - x, qy = Sy[c] - y;
        float u = bx * qy - by * qx, v = qx * ay - qy * ax, w = ax * by - ay * bx;
        if (!((u >= 0 && v >= 0 && w >= 0) || (u <= 0 && v <= 0 && w <= 0))) continue;
        float s = u + v + w; if (s == 0 || (Tr[i].two && s > 0)) continue;
        float z = (u * Sz[a] + v * Sz[b] + w * Sz[c]) / s; if (z > bz) { bz = z; best = (int)i; }
    }
    return best;
}
static int vc_near(const VC *q, float x, float y, float r) {   // nothing right under the point: the triangle whose edge is nearest, within r
    const CT *Tr = VP(const CT, q->Tr); const float *Sx = VP(const float, q->Sx), *Sy = VP(const float, q->Sy), *Sz = VP(const float, q->Sz); int best = -1; float bd = r * r, bz = -1e9f;
    for (u32 i = 0; i < q->nt; i++) for (u32 k = 0; k < 3; k++) {
        u32 a = Tr[i].v[k], b = Tr[i].v[k == 2 ? 0 : k + 1]; float ax = Sx[a] - x, ay = Sy[a] - y, dx = Sx[b] - Sx[a], dy = Sy[b] - Sy[a];
        if ((ax > r && ax + dx > r) || (ax < -r && ax + dx < -r) || (ay > r && ay + dy > r) || (ay < -r && ay + dy < -r)) continue;
        float l = dx * dx + dy * dy, t = l > 0 ? -(ax * dx + ay * dy) / l : 0; t = t < 0 ? 0 : t > 1 ? 1 : t; ax += t * dx; ay += t * dy;
        float d = ax * ax + ay * ay, z = Sz[a]; if (d < bd - 0.25f || (d < bd + 0.25f && z > bz && d <= r * r)) { bd = d; bz = z; best = (int)i; }
    }
    return best;
}
static u32 vc_shade(u32 c, float l) {   // 0xRRGGBB, darker by l -> ImGui's ABGR
    float r = (float)(c >> 16 & 255) * l, g = (float)(c >> 8 & 255) * l, b = (float)(c & 255) * l;
    return 0xFF000000u | (u32)(b > 255 ? 255 : b) << 16 | (u32)(g > 255 ? 255 : g) << 8 | (u32)(r > 255 ? 255 : r);
}
static int vc_in(const VC *q, const CT *t, const CT *at) { return q->tool == 1 ? t->tw == at->tw : q->tool == 0 ? t->isl == at->isl : t->mesh == at->mesh; }
static void vc_scan(VC *q) {
    const CT *Tr = VP(const CT, q->Tr), *at = q->hl ? &Tr[q->at] : 0; const u8 *Zn = VP(const u8, q->Zn); u32 h = 0, f = at && q->zone;
    for (u32 i = 0; i < q->nt; i++) { h = h * 31 + Zn[i]; if (f && Zn[i] != q->zone && vc_in(q, &Tr[i], at)) f = 0; }
    q->sum = h; q->full = f;
}
static void vc_hit(VC *q) { q->hit = vc_pick(q, q->px, q->py); if (q->hit < 0) q->hit = vc_near(q, q->px, q->py, q->pr); }
static float vc_inv(float a) { union { float f; u32 u; } x; x.f = a; x.u = 0x5F3759DFu - (x.u >> 1); return x.f * (1.5f - 0.5f * a * x.f * x.f); }   // 1 / square root
// Where a cut ends on the side of an uncut neighbour, the graphics card's rounding (1 / 256 pixel) leaves holes of a pixel: every edge goes out by VC_WIDE.
#ifndef VC_WIDE
#define VC_WIDE 0.02f
#endif
static void vc_wide(const float *Sx, const float *Sy, const CT *t, float *gx, float *gy) {
    float x[3], y[3], nx[3], ny[3]; for (int j = 0; j < 3; j++) { x[j] = Sx[t->v[j]]; y[j] = Sy[t->v[j]]; } float s = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]); if (s == 0) return; s = s < 0 ? -1 : 1;
    for (int j = 0; j < 3; j++) { int k = j == 2 ? 0 : j + 1; float ex = x[k] - x[j], ey = y[k] - y[j], l = ex * ex + ey * ey; if (l < 1e-9f) return; l = s * vc_inv(l); nx[j] = ey * l; ny[j] = -ex * l; }   // outwards from the edge j .. j + 1
    for (int j = 0; j < 3; j++) { int k = j ? j - 1 : 2; float d = 1 + nx[j] * nx[k] + ny[j] * ny[k]; d = VC_WIDE / (d < 0.02f ? 0.02f : d); gx[j] = (nx[j] + nx[k]) * d; gy[j] = (ny[j] + ny[k]) * d; }
}
static void vc_fill(const VC *q, CD *o) {   // three vertices each for Ord[k .. k + n)
    const CT *Tr = VP(const CT, q->Tr); const CV *V = VP(const CV, q->V); const u8 *Zn = VP(const u8, q->Zn); const u16 *Ord = VP(const u16, q->Ord);
    const float *Sx = VP(const float, q->Sx), *Sy = VP(const float, q->Sy), *Sl = VP(const float, q->Sl); const CT *at = q->hl ? &Tr[q->at] : 0;
    for (u32 i = q->k; i < q->k + q->n; i++) {
        const CT *t = &Tr[Ord[i]]; u32 z = Zn[Ord[i]], h = at && vc_in(q, t, at), c = h ? q->hcol[z] : q->col[z];
        float gx[3] = {0, 0, 0}, gy[3] = {0, 0, 0}; if (q->nn) vc_wide(Sx, Sy, t, gx, gy);
        for (int j = 0; j < 3; j++, o++) { u32 v = t->v[j]; o->x = Sx[v] + gx[j]; o->y = Sy[v] + gy[j]; o->u = q->pic ? V[v].uv[0] : q->wu; o->v = q->pic ? V[v].uv[1] : q->wv; o->c = q->pass ? 0xFF000000u : vc_shade(c, Sl[v] * q->br); }
    }
}
