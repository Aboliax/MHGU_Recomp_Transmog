// warp.h: the body reshape itself, free of game addresses.
// A hunter model in its bind pose (cm, pelvis at the origin, y up, z forward). Each vertex is scaled sideways and in
// depth around the body's own axis (torso) or the leg's axis, by a factor that depends on its height; arms, neck and head
// stay. The Online table is GU's bare female body -> Monster Hunter Online's.
typedef signed short s16;
#ifndef BS_API
#define BS_API static
#endif
enum { BS_BLEND, BS_BUST, BS_WAIST, BS_HIPS, BS_THIGHS, BS_CALVES, BS_N };   // percent; BLEND 0 = GU .. 100 = Online, the rest 100 = as the blend has it
static const u8 SC_T[29] = {98,98,97,96,96,97,96,96,97,97,96,93,89,85,81,78,76,76,77,80,83,86,88,90,92,93,93,93,93};   // y -20..36 step 2
static const u8 SC_L[33] = {85,84,82,80,79,79,80,81,83,86,89,92,95,95,93,89,86,83,81,79,78,77,76,76,76,77,78,78,78,78,79,79,80};   // y -90..-26 step 2
typedef struct { float tx[29], tf[29], tb[29], l[33], hipx, hipb; } Shape;   // torso: sideways, front half's depth, back half's depth
#define BUST_SIDE 0.75f   // bust grows in front, 75 % of that sideways, nothing at the back;
#define HIPS_SIDE 0.5f    // hips grow at the back, 50 % of that sideways, nothing in front (the waist slider: all round)
static float bs_ease(float f) { return f * f * (3.0f - 2.0f * f); }
static float bs_knots(float y, const float *ky, const float *kv, int n) {   // ky rising, eased between knots
    if (y <= ky[0]) return kv[0];
    for (int i = 1; i < n; i++) if (y < ky[i]) return kv[i - 1] + (kv[i] - kv[i - 1]) * bs_ease((y - ky[i - 1]) / (ky[i] - ky[i - 1]));
    return kv[n - 1];
}
static void bs_shape(Shape *s, const int *v) {
    float bl = (float)v[BS_BLEND] * 0.01f, bu = (float)v[BS_BUST] * 0.01f, wa = (float)v[BS_WAIST] * 0.01f, hi = (float)v[BS_HIPS] * 0.01f, th = (float)v[BS_THIGHS] * 0.01f, ca = (float)v[BS_CALVES] * 0.01f;
    const float ty[5] = {-6.0f, 10.0f, 21.0f, 25.0f, 36.0f}, bx = 1.0f + BUST_SIDE * (bu - 1.0f), hx = 1.0f + HIPS_SIDE * (hi - 1.0f);
    const float vx[5] = {hx, wa, bx, bx, 1.0f}, vf[5] = {1.0f, wa, bu, bu, 1.0f}, vb[5] = {hi, wa, 1.0f, 1.0f, 1.0f};
    const float ly[6] = {-94.0f, -84.0f, -74.0f, -60.0f, -48.0f, -30.0f}, lv[6] = {1.0f, ca, ca, 1.0f, th, th};
    for (int i = 0; i < 29; i++) {
        float o = 1.0f + bl * ((float)SC_T[i] * 0.01f - 1.0f), y = -20.0f + 2.0f * (float)i;
        s->tx[i] = o * bs_knots(y, ty, vx, 5) - 1.0f; s->tf[i] = o * bs_knots(y, ty, vf, 5) - 1.0f; s->tb[i] = o * bs_knots(y, ty, vb, 5) - 1.0f;
    }
    for (int i = 0; i < 33; i++) s->l[i] = (1.0f + bl * ((float)SC_L[i] * 0.01f - 1.0f)) * bs_knots(-90.0f + 2.0f * (float)i, ly, lv, 6) - 1.0f;
    s->hipx = hx - 1.0f; s->hipb = hi - 1.0f;
}
// The male hunter has the same skeleton (feet 105 below the pelvis, legs 10 from the middle), measured 2026-12-29 on set 001. No Online table;
// the chest reaches higher than the bust (widest at 21 .. 28) and grows in front, sideways and, half as much, at the back.
static void bs_shape_m(Shape *s, const int *v) {
    int f[BS_N]; for (int i = 0; i < BS_N; i++) f[i] = v[i];
    f[BS_BLEND] = 0; f[BS_BUST] = 100; bs_shape(s, f);
    const float cy[5] = {-6.0f, 10.0f, 21.0f, 28.0f, 36.0f}; float c = (float)v[BS_BUST] * 0.01f, cb = 1.0f + 0.5f * (c - 1.0f);
    const float cv[5] = {1.0f, 1.0f, c, c, 1.0f}, bv[5] = {1.0f, 1.0f, cb, cb, 1.0f};
    for (int i = 0; i < 29; i++) {
        float y = -20.0f + 2.0f * (float)i, k = bs_knots(y, cy, cv, 5), b = bs_knots(y, cy, bv, 5);
        s->tx[i] = (1.0f + s->tx[i]) * k - 1.0f; s->tf[i] = (1.0f + s->tf[i]) * k - 1.0f; s->tb[i] = (1.0f + s->tb[i]) * b - 1.0f;
    }
}
static float bs_at(const float *t, int n, float y0, float y) {
    float f = (y - y0) * 0.5f;
    if (f <= 0.0f) return t[0];
    if (f >= (float)(n - 1)) return t[n - 1];
    int i = (int)f;
    return t[i] + (t[i + 1] - t[i]) * (f - (float)i);
}
// wl / wr = the vertex's weight on the left / right leg bones, wt = on the pelvis / spine / chest
static void bs_point(const Shape *s, float *p, float wl, float wr, float wt) {
    float x = p[0], y = p[1], z = p[2], dx = 0.0f, dz = 0.0f;
    if (wt > 0.0f) { dx += wt * bs_at(s->tx, 29, -20.0f, y) * x; dz += wt * bs_at(z > 1.0f ? s->tf : s->tb, 29, -20.0f, y) * (z - 1.0f); }
    if (wl + wr > 0.0f) {
        float b = bs_at(s->l, 33, -90.0f, y), h = 0.0f;
        if (y > -24.0f) { float f = y < -10.0f ? (y + 24.0f) / 14.0f : 1.0f; b *= 1.0f - f; h = f; }   // the leg's top hands over to the hips
        dx += b * (wl * (x - 10.0f) + wr * (x + 10.0f)) + h * s->hipx * (wl + wr) * x;
        dz += b * (wl + wr) * z; if (z < 1.0f) dz += h * s->hipb * (wl + wr) * (z - 1.0f);
    }
    p[0] = x + dx; p[2] = z + dz;
}

// ---- vertex layouts (viewer/src/mhgu_mod.py; the four shadow layouts read from the armor files 2026-12-28)
enum { K_U8, K_U8X8, K_HALF2, K_RIGID, K_SH4, K_SH2, K_SH1 };
typedef struct { u32 fmt; u8 stride, kind, bo, wt; } Lay;
static const Lay LAY[] = {
    {0x64593, 40, K_U8, 16, 24}, {0x14D40, 28, K_U8, 16, 24}, {0xCC510, 44, K_U8, 16, 24}, {0xDA55A, 32, K_U8, 16, 24}, {0x77D87, 32, K_U8, 16, 24},
    {0xBB424, 36, K_U8X8, 16, 12}, {0xB3921, 36, K_HALF2, 16, 0}, {0x1B9A2, 40, K_HALF2, 16, 0}, {0xC31F2, 24, K_HALF2, 20, 0}, {0x0D9E8, 28, K_HALF2, 20, 0},
    {0xA0135, 28, K_HALF2, 20, 0}, {0xD8778, 32, K_RIGID, 6, 0}, {0xA8FAB, 20, K_RIGID, 6, 0}, {0x667B1, 24, K_RIGID, 6, 0}, {0x707FB, 36, K_RIGID, 6, 0},
    {0xCBF6C, 24, K_RIGID, 6, 0}, {0x0CB68, 20, K_SH4, 8, 12}, {0xDB7DA, 16, K_SH2, 12, 0}, {0xB0983, 12, K_SH1, 6, 0} };
static const Lay *bs_lay(u32 fmt, u32 stride) { for (u32 i = 0; i < sizeof LAY / sizeof LAY[0]; i++) if (LAY[i].fmt == fmt >> 12 && LAY[i].stride == stride) return &LAY[i]; return 0; }   // (the loader replaces the low 12 bits)
static u32 rd16(const u8 *p) { return p[0] | (u32)p[1] << 8; }
static float bs_half(u32 h) {
    int e = (int)(h >> 10 & 31); float m = (float)(h & 1023) / 1024.0f;
    if (!e) return 0.0f;
    m += 1.0f;
    for (; e > 15; e--) m *= 2.0f;
    for (; e < 15; e++) m *= 0.5f;
    return h & 0x8000 ? -m : m;
}
typedef struct { const u8 *mesh; u32 nmesh; u8 *vb; u32 vbsize; const u8 *bones; u32 nb; float s, t[3]; } Mdl;   // position = q / 32767 * s + t

typedef struct { u32 at, n, stride; const Lay *l; u32 nw; } MRange;
static int bs_mesh(const Mdl *m, u32 i, MRange *r) {   // -> 0 = a layout we don't know (left alone)
    const u8 *e = m->mesh + i * 0x30;
    u32 stride = e[0xA], voff = rd16(e + 0x10) | rd16(e + 0x12) << 16, fmt = rd16(e + 0x14) | rd16(e + 0x16) << 16, a = rd16(e + 0x28), b = rd16(e + 0x2A);
    r->n = 0; r->l = bs_lay(fmt, stride); r->stride = stride; r->nw = e[8] >> 3;
    if (!r->l || b < a) return 0;
    r->at = voff + a * stride; r->n = b - a + 1;
    if (r->at > m->vbsize || r->n * stride > m->vbsize - r->at) { r->n = 0; return 0; }
    return 1;
}
static u32 bs_count(const Mdl *m, u32 *unknown) {
    u32 n = 0, u = 0; MRange r;
    for (u32 i = 0; i < m->nmesh; i++) if (bs_mesh(m, i, &r)) n += r.n; else u++;
    if (unknown) *unknown = u;
    return n;
}
static void bs_weights(const Mdl *m, const MRange *r, const u8 *v, float *wl, float *wr, float *wt) {
    float w[8]; u32 b[8], n = 1; const Lay *l = r->l;
    float w0 = (float)(s16)rd16(v + 6) / 32767.0f;
    switch (l->kind) {
    case K_U8: {
        n = r->nw < 1 ? 1 : r->nw > 4 ? 4 : r->nw; w[0] = w0;
        for (u32 i = 0; i < n; i++) b[i] = v[l->bo + i];
        if (n > 1) w[1] = bs_half(rd16(v + l->wt));
        if (n > 2) w[2] = bs_half(rd16(v + l->wt + 2));
        if (n > 3) { w[3] = 1.0f - w[0] - w[1] - w[2]; if (w[3] < 0.0f) w[3] = 0.0f; }
        break; }
    case K_U8X8: n = r->nw < 1 ? 1 : r->nw > 5 ? 5 : r->nw; w[0] = w0; b[0] = v[l->bo]; for (u32 i = 1; i < n; i++) { b[i] = v[l->bo + i]; w[i] = (float)v[l->wt + i - 1] / 255.0f; } break;
    case K_HALF2: n = 2; w[0] = w0; w[1] = 1.0f - w0; for (u32 i = 0; i < 2; i++) b[i] = (u32)(bs_half(rd16(v + l->bo + 2 * i)) + 0.5f); break;
    case K_SH4: n = 4; for (u32 i = 0; i < 4; i++) { b[i] = v[8 + i]; w[i] = (float)v[12 + i] / 255.0f; } break;
    case K_SH2: n = 2; w[0] = w0; w[1] = 1.0f - w0; b[0] = rd16(v + 12); b[1] = rd16(v + 14); break;
    default: w[0] = 1.0f; b[0] = rd16(v + 6);
    }
    float L = 0.0f, R = 0.0f, A = 0.0f, S = 0.0f;
    for (u32 i = 0; i < n; i++) {
        u32 f = b[i] < m->nb ? m->bones[b[i] * 24] : 0;
        S += w[i];
        if (f >= 14 && f <= 16) L += w[i]; else if (f >= 17 && f <= 19) R += w[i]; else if (f == 3 || f == 4 || (f >= 6 && f <= 8) || (f >= 10 && f <= 12)) A += w[i];
    }
    if (S < 0.01f) { *wl = *wr = *wt = 0.0f; return; }
    *wl = L / S; *wr = R / S; A = 1.0f - (L + R + A) / S; *wt = A < 0.0f ? 0.0f : A;
}
static s16 bs_q(float p, float s, float t) { float q = (p - t) / s * 32767.0f; q += q < 0.0f ? -0.5f : 0.5f; return q > 32767.0f ? 32767 : q < -32767.0f ? -32767 : (s16)(int)q; }
// writes every position into m from src, the untouched points of the same file (never from what is there now: nothing adds up); s = 0 copies them
BS_API u32 bs_apply(const Mdl *m, const u8 *src, const Shape *s) {
    MRange r; u32 ch = 0;
    for (u32 i = 0; i < m->nmesh; i++) {
        if (!bs_mesh(m, i, &r)) continue;
        for (u32 k = 0; k < r.n; k++) {
            u8 *v = m->vb + r.at + k * r.stride; const u8 *o = src + r.at + k * r.stride; s16 org[3] = {(s16)rd16(o), (s16)rd16(o + 2), (s16)rd16(o + 4)}, q[3] = {org[0], org[1], org[2]};
            if (s) {
                float p[3], wl, wr, wt;
                bs_weights(m, &r, v, &wl, &wr, &wt);
                if (wl + wr + wt > 0.0f) {
                    for (int j = 0; j < 3; j++) p[j] = (float)org[j] / 32767.0f * m->s + m->t[j];
                    bs_point(s, p, wl, wr, wt);
                    q[0] = bs_q(p[0], m->s, m->t[0]); q[2] = bs_q(p[2], m->s, m->t[2]);
                }
            }
            for (int j = 0; j < 3; j += 2) if ((s16)rd16(v + 2 * j) != q[j]) { *(volatile s16 *)(v + 2 * j) = q[j]; ch++; }
        }
    }
    return ch;
}
