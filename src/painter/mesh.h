// The painter's picture of a piece, game-free: reads a MOD, finds its islands, projects and sorts
// its triangles, tells which triangle is under the pointer, applies the tools and writes the zone list for split.h.
#include "../zones/split.h"
#ifndef PM_V
#define PM_V 16384   // the game's own armor and weapons fit in this
#define PM_T 10240
#endif
#define PM_VB 40960  // armor brought over from newer games (at most 35,363 points and 53,441 triangles): mesh_grow
#define PM_TB 57344
#define PM_M ZMAXMESH
typedef struct { float p[3], n[3], uv[2]; } PV;
typedef struct { u16 v[3], isl; u8 mesh, mat; u8 two, by; u16 tw; } PT;   // two: 1 = only seen from its front: another one lies in the same place facing the other way, or (zonepaint.c) its material says so; by: free
typedef struct {
    u32 nv, nt, nm, nmat, nisl;
    struct { u32 t0, nt; u16 mat; } m[PM_M];   // t0 / nt: this mesh's triangles, in split.h's order (0: not paintable)
    char mname[64][124];
    float c[3], r;
} Mesh;
static Mesh M; static PV V_[PM_V], *V = V_; static PT Tr_[PM_T], *Tr = Tr_; static u32 Mv = PM_V, Mt = PM_T;   // (the room there is)
static u8 Zn_[PM_T], *Zn = Zn_;                            // the zone of each triangle, 0 = as the game has it
static float S_[4][PM_V], *Sx = S_[0], *Sy = S_[1], *Sz = S_[2], *Sl = S_[3];
static u16 O_[3][PM_T], *Ord = O_[0], *Ok = O_[1], *Ot = O_[2]; static float Cn_[PM_T][3], (*Cn)[3] = Cn_;
static int s16at(const u8 *p) { return (short)(p[0] | p[1] << 8); }
static float f32at(const u8 *p) { union { u32 u; float f; } x; x.u = r32(p); return x.f; }
static float halfat(const u8 *p) {
    u32 h = r16(p), e = h >> 10 & 31, m = h & 1023; union { u32 u; float f; } x;
    if (!e) return (h >> 15 ? -1.0f : 1.0f) * (float)m * 5.9604645e-8f;
    x.u = (h >> 15) << 31 | (e + 112) << 23 | m << 13; return x.f;
}
// paintable vertex layouts: format, stride, where the texture coordinates are
static const struct { u32 f; u8 st, uv; } PVF[] = {
    {0x64593025, 40, 20}, {0x14D40022, 28, 20}, {0xCC510026, 44, 20}, {0xDA55A023, 32, 20}, {0x77D87024, 32, 20}, {0xBB424027, 36, 24}, {0xB3921020, 36, 20}, {0x1B9A2021, 40, 20},
    {0xC31F201D, 24, 16}, {0x0D9E801E, 28, 16}, {0xA013501F, 28, 16}, {0xD877801B, 32, 16}, {0xA8FAB018, 20, 16}, {0x667B1019, 24, 16}, {0x707FB01C, 36, 16}, {0xCBF6C01A, 24, 16}};
static float fabs_(float a) { return a < 0 ? -a : a; }
static float sin_(float a) {   // any a, error below 0.001
    a *= 0.15915494f; a -= (float)(int)a; if (a < 0) a += 1; a = a > 0.5f ? a - 1 : a;   // turns, -0.5..0.5
    float y = 8 * a - 16 * a * fabs_(a); return 0.775f * y + 0.225f * y * fabs_(y);
}
static float cos_(float a) { return sin_(a + 1.5707963f); }
static u16 Uf_[PM_V], *Uf = Uf_;
static u32 uf(u32 a) { while (Uf[a] != a) { Uf[a] = Uf[Uf[a]]; a = Uf[a]; } return a; }
// room for the large pieces: MESH_BIG bytes from the caller, for good
#define MESH_BIG (PM_VB * (sizeof(PV) + 18) + PM_TB * (sizeof(PT) + 19) + 64)
static void mesh_grow(u8 *p) {
    V = (PV *)p; p += PM_VB * sizeof(PV); Cn = (float (*)[3])p; p += PM_TB * 12;
    Sx = (float *)p; p += PM_VB * 4; Sy = (float *)p; p += PM_VB * 4; Sz = (float *)p; p += PM_VB * 4; Sl = (float *)p; p += PM_VB * 4;
    Tr = (PT *)p; p += PM_TB * sizeof(PT); Ord = (u16 *)p; p += PM_TB * 2; Ok = (u16 *)p; p += PM_TB * 2; Ot = (u16 *)p; p += PM_TB * 2; Uf = (u16 *)p; p += PM_VB * 2; Zn = p;
    Mv = PM_VB; Mt = PM_TB; M.nt = M.nv = 0;
}
static int Weap;   // a weapon: its groups 20 / 21 are the hull that flashes over the blade (demon mode, finished charge), not part of the look
// Triangles in the very same place, whatever way they face (armor from other games has each feather and cloth twice, a copy for each
// side): tw = the first of them. They are painted together and their parts count as one.
static int same_p(u32 a, u32 b) { const float *p = V[a].p, *q = V[b].p; return p[0] == q[0] && p[1] == q[1] && p[2] == q[2]; }
static int has_p(const PT *t, u32 v) { return same_p(t->v[0], v) ? 1 : same_p(t->v[1], v) ? 2 : same_p(t->v[2], v) ? 3 : 0; }
static void twins(void) {
    for (u32 i = 0; i < M.nt; i++) Ok[i] = 0xFFFF;
    for (u32 i = 0; i < M.nt; i++) {
        PT *t = &Tr[i]; u32 h = 0; t->tw = (u16)i;
        for (u32 k = 0; k < 3; k++) { const u8 *b = (const u8 *)V[t->v[k]].p; u32 g = r32(b) * 0x9E3779B1u ^ r32(b + 4) * 0x85EBCA77u ^ r32(b + 8) * 0xC2B2AE3Du; h += g ^ g >> 15; }
        h %= M.nt;
        for (u32 j = Ok[h]; j != 0xFFFF; j = Ot[j]) if (has_p(t, Tr[j].v[0]) && has_p(t, Tr[j].v[1]) && has_p(t, Tr[j].v[2])) { t->tw = (u16)j; break; }
        if (t->tw == i) { Ot[i] = Ok[h]; Ok[h] = (u16)i; } else { u32 a = uf(Tr[t->tw].v[0]), b = uf(t->v[0]); Uf[b] = (u16)a; }
    }
}
// 0 = fine, else why not
static const char *mesh_load(const u8 *d, u32 n) {
    M.nv = M.nt = M.nm = 0;
    if (n < 0x84 || r32(d) != 0x00444F4D) return "This piece can't be read.";
    u32 nb = r16(d + 6), nm = r16(d + 8), nmat = r16(d + 10), boff = r32(d + 0x24), matoff = r32(d + 0x2C), mo = r32(d + 0x30), vb = r32(d + 0x34), ib = r32(d + 0x38);
    if (nm > PM_M || nmat > 64 || !nb || mo + nm * 0x30 > n || matoff + nmat * 128 > n || ib + 2 * r32(d + 0x10) > n || boff + nb * 88 + 64 > n) return "This piece has a layout the painter doesn't know.";
    float D[4][4]; const u8 *lo = d + boff + nb * 24, *iq = lo + nb * 64;
    for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) { float s = 0; for (int k = 0; k < 4; k++) s += f32at(iq + 4 * (4 * i + k)) * f32at(lo + 4 * (4 * k + j)); D[i][j] = s; }
    for (u32 i = 0; i < nmat; i++) for (u32 k = 0; k < 124; k++) M.mname[i][k] = (char)d[matoff + i * 128 + k];
    M.nm = nm; M.nmat = nmat;
    float lo3[3] = {1e9f, 1e9f, 1e9f}, hi3[3] = {-1e9f, -1e9f, -1e9f};
    for (u32 i = 0; i < nm; i++) {
        const u8 *e = d + mo + i * 0x30; u32 bf = r32(e + 4), fmt = r32(e + 0x14), st = e[10], uv = 0, s0 = r32(e + 0x18), cnt = r32(e + 0x1C), mat = bf >> 12 & 0xFFF, lov = 0xFFFF, hiv = 0;
        M.m[i].t0 = M.nt; M.m[i].nt = 0; M.m[i].mat = (u16)mat;
        for (u32 k = 0; k < sizeof PVF / sizeof *PVF; k++) if (PVF[k].f == fmt && PVF[k].st == st) uv = PVF[k].uv;
        if (r16(e) == 0x20 || !uv || (bf & 0xFFF) >= 100 || (Weap && ((bf & 0xFFF) == 20 || (bf & 0xFFF) == 21)) || mat >= nmat || s0 + cnt > r32(d + 0x10)) continue;
        const u8 *ix = d + ib + 2 * s0;
        for (u32 k = 0; k < cnt; k++) { u32 v = r16(ix + 2 * k); if (v == 0xFFFF) continue; if (v < lov) lov = v; if (v > hiv) hiv = v; }
        if (lov > hiv) continue;
        const u8 *vp = d + vb + r32(e + 0x10); if ((u32)(vp - d) + (hiv + 1) * st > n) return "This piece can't be read.";
        if (M.nv + hiv - lov + 1 > Mv) return "This piece has too many points for the painter.";
        for (u32 v = lov; v <= hiv; v++) {
            const u8 *q = vp + v * st; PV *o = &V[M.nv + v - lov]; float a[3];
            for (int k = 0; k < 3; k++) a[k] = (float)s16at(q + 2 * k) * (1.0f / 32767.0f);
            for (int k = 0; k < 3; k++) { o->p[k] = a[0] * D[0][k] + a[1] * D[1][k] + a[2] * D[2][k] + D[3][k]; o->n[k] = 0; }
            o->uv[0] = halfat(q + uv); o->uv[1] = halfat(q + uv + 2); Uf[M.nv + v - lov] = (u16)(M.nv + v - lov);
        }
        u32 k = 0, a = 0, b = 0;
        for (u32 j = 0; j < cnt; j++) {   // (the order of split.h's pick)
            u32 c = r16(ix + 2 * j);
            if (c == 0xFFFF) { k = 0; continue; }
            if (k >= 2 && a != b && b != c && a != c) {
                if (M.nt >= Mt) return "This piece has too many triangles for the painter.";
                PT *t = &Tr[M.nt++]; int odd = (k - 2) & 1; u32 base = M.nv - lov;
                t->v[0] = (u16)(base + (odd ? b : a)); t->v[1] = (u16)(base + (odd ? a : b)); t->v[2] = (u16)(base + c); t->mesh = (u8)i; t->mat = (u8)mat; M.m[i].nt++;
            }
            a = b; b = c; k++;
        }
        M.nv += hiv - lov + 1;
    }
    if (!M.nt) return "There is nothing to paint on this piece.";
    for (u32 i = 0; i < M.nt; i++) {
        PV *a = &V[Tr[i].v[0]], *b = &V[Tr[i].v[1]], *c = &V[Tr[i].v[2]]; float e[3], f[3], x[3];
        for (int k = 0; k < 3; k++) { e[k] = b->p[k] - a->p[k]; f[k] = c->p[k] - a->p[k]; Cn[i][k] = (a->p[k] + b->p[k] + c->p[k]) / 3;
            for (int j = 0; j < 3; j++) { float w = V[Tr[i].v[j]].p[k]; if (w < lo3[k]) lo3[k] = w; if (w > hi3[k]) hi3[k] = w; } }
        x[0] = e[1] * f[2] - e[2] * f[1]; x[1] = e[2] * f[0] - e[0] * f[2]; x[2] = e[0] * f[1] - e[1] * f[0];
        for (int k = 0; k < 3; k++) { a->n[k] += x[k]; b->n[k] += x[k]; c->n[k] += x[k]; }
        u32 r = uf(Tr[i].v[0]); Uf[uf(Tr[i].v[1])] = (u16)r; Uf[uf(Tr[i].v[2])] = (u16)uf(r);
    }
    for (u32 i = 0; i < M.nv; i++) { float *q = V[i].n, l = q[0] * q[0] + q[1] * q[1] + q[2] * q[2]; if (l > 1e-12f) { l = 1.0f / __builtin_sqrtf(l); q[0] *= l; q[1] *= l; q[2] *= l; } }
    twins();
    M.nisl = 0; for (u32 i = 0; i < M.nt; i++) { Tr[i].isl = (u16)uf(Tr[i].v[0]); Zn[i] = 0; }
    for (u32 i = 0; i < M.nv; i++) Sl[i] = 0;
    for (u32 i = 0; i < M.nt; i++) if (Sl[Tr[i].isl] == 0) { Sl[Tr[i].isl] = 1; M.nisl++; }
    // cloth and feathers often lie there twice, one for each side with a picture of its own: the game shows the one that faces the viewer
    for (u32 i = 0; i < M.nt; i++) Tr[i].two = 0;
    for (u32 i = 0; i < M.nt; i++) if (Tr[i].tw != i) {
        PT *p = &Tr[i], *q = &Tr[p->tw]; u32 k = has_p(q, p->v[0]) - 1, l = has_p(q, p->v[1]) - 1; if (l != (k + 1) % 3) p->two = q->two = 1;
    }
    M.r = 0; for (int k = 0; k < 3; k++) { M.c[k] = (lo3[k] + hi3[k]) * 0.5f; float h = (hi3[k] - lo3[k]) * 0.5f; M.r += h * h; }
    M.r = __builtin_sqrtf(M.r); if (M.r < 0.01f) M.r = 0.01f;
    return 0;
}
// screen places for a view: yaw / pitch in radians, (cx, cy) the middle, sc = pixels per unit. Nearer = larger Sz. Sorted far to near in Ord.
static void mesh_view(float yaw, float pitch, float cx, float cy, float sc) {
    float cw = cos_(yaw), sw = sin_(yaw), cp_ = cos_(pitch), sp = sin_(pitch);
    for (u32 i = 0; i < M.nv; i++) {
        const PV *v = &V[i]; float x = v->p[0] - M.c[0], y = v->p[1] - M.c[1], z = v->p[2] - M.c[2], a = x * cw + z * sw, b = z * cw - x * sw;
        Sx[i] = cx + a * sc; Sy[i] = cy - (y * cp_ - b * sp) * sc; Sz[i] = b * cp_ + y * sp;
        float nb = v->n[2] * cw - v->n[0] * sw, nx = v->n[0] * cw + v->n[2] * sw, ny = v->n[1] * cp_ - nb * sp, nz = nb * cp_ + v->n[1] * sp;
        float l = fabs_(nz) * 0.72f + ny * 0.2f - nx * 0.12f; Sl[i] = l < 0 ? 0.34f : l > 1 ? 1.0f : 0.34f + 0.66f * l;
    }
    u16 *k = Ok, *tmp = Ot; float s = 16000.0f / M.r;   // two counting passes on a 16-bit depth
    for (u32 i = 0; i < M.nt; i++) { float z = (Sz[Tr[i].v[0]] + Sz[Tr[i].v[1]] + Sz[Tr[i].v[2]]) / 3; int q = (int)(z * s) + 32768; k[i] = (u16)(q < 0 ? 0 : q > 65535 ? 65535 : q); }
    for (int p = 0; p < 2; p++) {
        u32 cnt[256]; for (u32 i = 0; i < 256; i++) cnt[i] = 0;
        for (u32 i = 0; i < M.nt; i++) cnt[k[i] >> 8 * p & 255]++;
        for (u32 i = 0, a = 0; i < 256; i++) { u32 c = cnt[i]; cnt[i] = a; a += c; }
        for (u32 i = 0; i < M.nt; i++) { u32 t = p ? tmp[i] : i; (p ? Ord : tmp)[cnt[k[t] >> 8 * p & 255]++] = (u16)t; }
    }
}
static int mesh_pick(float x, float y) {   // the nearest triangle under a point of the last view, -1 none
    int best = -1; float bz = -1e9f;
    for (u32 i = 0; i < M.nt; i++) {
        u32 a = Tr[i].v[0], b = Tr[i].v[1], c = Tr[i].v[2]; float ax = Sx[a] - x, ay = Sy[a] - y, bx = Sx[b] - x, by = Sy[b] - y, qx = Sx[c] - x, qy = Sy[c] - y;
        float u = bx * qy - by * qx, v = qx * ay - qy * ax, w = ax * by - ay * bx;
        if (!((u >= 0 && v >= 0 && w >= 0) || (u <= 0 && v <= 0 && w <= 0))) continue;
        float s = u + v + w; if (s == 0) continue;
        float z = (u * Sz[a] + v * Sz[b] + w * Sz[c]) / s; if (z > bz) { bz = z; best = (int)i; }
    }
    return best;
}
static int mesh_near(float x, float y, float r) {   // nothing right under the point: the triangle whose edge is nearest, within r
    int best = -1; float bd = r * r, bz = -1e9f;
    for (u32 i = 0; i < M.nt; i++) for (u32 k = 0; k < 3; k++) {
        u32 a = Tr[i].v[k], b = Tr[i].v[(k + 1) % 3]; float ax = Sx[a] - x, ay = Sy[a] - y, dx = Sx[b] - Sx[a], dy = Sy[b] - Sy[a];
        if ((ax > r && ax + dx > r) || (ax < -r && ax + dx < -r) || (ay > r && ay + dy > r) || (ay < -r && ay + dy < -r)) continue;
        float l = dx * dx + dy * dy, t = l > 0 ? -(ax * dx + ay * dy) / l : 0; t = t < 0 ? 0 : t > 1 ? 1 : t; ax += t * dx; ay += t * dy;
        float d = ax * ax + ay * ay, z = Sz[a]; if (d < bd - 0.25f || (d < bd + 0.25f && z > bz && d <= r * r)) { bd = d; bz = z; best = (int)i; }
    }
    return best;
}
static int mesh_mirror(u32 t) {   // the triangle on the other side of the body, -1 none within 2 units
    int best = -1; float bd = 4;
    for (u32 i = 0; i < M.nt; i++) { float x = Cn[i][0] + Cn[t][0], y = Cn[i][1] - Cn[t][1], z = Cn[i][2] - Cn[t][2], q = x * x + y * y + z * z; if (q < bd) { bd = q; best = (int)i; } }
    return best;
}
#define NZ 11u   // zone 0 (the unpainted rest) and ten more
enum { TOOL_ISLAND, TOOL_TRI, TOOL_MAT };
static int in_tool(u32 tool, u32 at, u32 i) { return tool == TOOL_TRI ? Tr[i].tw == Tr[at].tw : tool == TOOL_ISLAND ? Tr[i].isl == Tr[at].isl : Tr[i].mesh == Tr[at].mesh; }
static u32 mesh_apply(u32 tool, u32 at, u32 zone) { u32 n = 0; for (u32 i = 0; i < M.nt; i++) if (in_tool(tool, at, i) && Zn[i] != zone) { Zn[i] = (u8)zone; n++; }
    for (u32 i = 0; i < M.nt; i++) if (in_tool(tool, at, i)) Zn[Tr[i].tw] = (u8)zone;   // (a twin in another model part)
    for (u32 i = 0; i < M.nt; i++) if (in_tool(tool, at, Tr[i].tw)) Zn[i] = (u8)zone;
    return n; }
// the zone list for what is painted; returns its bytes, 0 = nothing painted, ~0 = no room
static u32 mesh_zon(const u8 *mod, u8 *o, u32 cap) {
    u32 na = 0, nm = 0, len = 16;
    w32(o, 0x314E4F5A); w32(o + 4, r32(mod + 0x10)); w32(o + 8, r32(mod + 0x18));
    for (u32 z = 1; z < 32; z++) for (u32 i = 0; i < M.nm; i++) {
        u32 has = 0; for (u32 t = 0; t < M.m[i].nt && !has; t++) has = Zn[M.m[i].t0 + t] == z;
        for (u32 a = 0; has && a < na; a++) if (r32(o + 16 + 128 * a + 124) == z && same(o + 16 + 128 * a, (const u8 *)M.mname[M.m[i].mat])) has = 0;
        if (!has) continue;
        if (na == 64 || len + 128 > cap) return ~0u;
        u8 *a = o + 16 + 128 * na++; u32 k = 0; const char *s = M.mname[M.m[i].mat]; for (; k < 124; k++) a[k] = 0; for (k = 0; k < 123 && s[k]; k++) a[k] = (u8)s[k];
        w32(a + 124, z); len += 128;
    }
    if (!na) return 0;
    for (u32 i = 0; i < M.nm; i++) {
        u32 n = M.m[i].nt, has = 0; for (u32 t = 0; t < n && !has; t++) has = Zn[M.m[i].t0 + t];
        if (!has) continue;
        if (len + 8 + n > cap || n > 65535) return ~0u;
        w16(o + len, i); w16(o + len + 2, n); len += 4; for (u32 t = 0; t < n; t++) o[len++] = Zn[M.m[i].t0 + t]; while (len & 3) o[len++] = 0; nm++;
    }
    w16(o + 12, na); w16(o + 14, nm); return len;
}
static int mesh_zones_from(const Zon *z) {   // 1: a side left out by an older version was added   // a saved list back onto the triangles
    const u8 *q = z->mesh; for (u32 t = 0; t < M.nt; t++) Zn[t] = 0;
    for (u32 i = 0; i < z->nmesh; i++) { u32 mi = r16(q), n = r16(q + 2); if (mi < M.nm && M.m[mi].nt == n) for (u32 t = 0; t < n; t++) Zn[M.m[mi].t0 + t] = q[4 + t] < NZ ? q[4 + t] : 0; q += 4 + ((n + 3) & ~3u); }
    int fix = 0;
    for (u32 t = 0; t < M.nt; t++) { u32 w = Tr[t].tw; if (Zn[t] && !Zn[w]) { Zn[w] = Zn[t]; fix = 1; } }
    for (u32 t = 0; t < M.nt; t++) { u32 w = Tr[t].tw; if (Zn[w] && !Zn[t]) { Zn[t] = Zn[w]; fix = 1; } }
    return fix;
}
