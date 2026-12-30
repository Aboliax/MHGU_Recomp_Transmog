// The hunter's proportions, live (from the Body Shape plugin, 2026-12-28). GU keeps a loaded armor
// piece's points in a buffer the CPU can write (rModel +0xA4 -> object, +0x18 its memory, +0x14 its size). A loaded model is shared by everybody
// who wears that piece, so the hunter who plays here gets a copy of it with points of its own (warp.h, always from the untouched originals);
// other players keep the game's. Women and men have their own values. Save folder: bodyshape.ini.
#include "warp.h"
#define F_BODY ":/bodyshape.ini"
#define VT_RMODEL 0x1792F34u
#define BIGBUF 65536u
#define KEEP 16u     // the host moves buffers of 64 KB and up out of the game's memory, unless they are asked for with a few bytes more
static const int PRE_GU[BS_N] = {0, 100, 100, 100, 100, 100}, PRE_ON[BS_N] = {100, 100, 100, 100, 100, 100}, B_LO[BS_N] = {0, 70, 70, 70, 70, 70}, B_HI[BS_N] = {100, 130, 130, 130, 130, 130};
#define NBODY 10u
static int g_bv[NBODY][BS_N] = {[0 ... NBODY - 1] = {0, 100, 100, 100, 100, 100}};   // [0] men, [1] women; from 2 on the same for the other players, by their number in the session (netstyle.h)
static u8 g_bon = 1; static u32 g_bsave;
static struct { Shape s; u32 plain, gen; } g_b[NBODY] = {[0 ... NBODY - 1] = {.plain = 1, .gen = 1}};
static void reshape(u32 x) {
    g_b[x].plain = 1; if (g_bon || x > 1) for (int i = 0; i < BS_N; i++) if (g_bv[x][i] != PRE_GU[i]) g_b[x].plain = 0;
    if (x & 1) bs_shape(&g_b[x].s, g_bv[x]); else bs_shape_m(&g_b[x].s, g_bv[x]);
    g_b[x].gen++;
}
static u32 g_blog; static u32 rem_pl(u32 i);   // netlook.h
static int bok(u32 a, u32 n) { return a >= 0x08000000u && a < 0xA8000000u && n <= 0xA8000000u - a; }
static int bokv(u32 a, u32 n) { return a >= 0x08000000u && a < 0xFFFF0000u && n <= 0xFFFF0000u - a; }   // (the GPU's heap is mapped high)
static const char *bpath(u32 r) {   // player\mod\<f|m>\pl..: +11 the sex, +15 the number
    static const char w[] = "player\\mod\\?\\pl";
    for (u32 o = 4; o < 0x20; o++) { const char *s = (const char *)(r + o); u32 k = 0; while (w[k] && (s[k] == w[k] || (k == 11 && (s[k] == 'f' || s[k] == 'm')))) k++; if (!w[k]) return s; }
    return 0;
}
static int bmodel(u32 r, Mdl *m) {
    u32 vbo = U32(r, 0xA4), nb = U32(r, 0x68), local = U32(r, 0x6C), ibq = U32(r, 0x70);
    if (!bok(vbo, 0x20) || !nb || nb > 255 || !bok(local, 64) || !bok(ibq, 64) || !bok(U32(r, 0x74), 0x30) || !bok(U32(r, 0x64), nb * 24)) return 0;
    m->mesh = (const u8 *)U32(r, 0x74); m->nmesh = U32(r, 0x78); m->bones = (const u8 *)U32(r, 0x64); m->nb = nb; m->vb = (u8 *)U32(vbo, 0x18); m->vbsize = U32(r, 0x9C);
    if (m->nmesh > 512 || !bokv((u32)m->vb, m->vbsize) || (U32(vbo, 0x14) != m->vbsize && U32(vbo, 0x14) != m->vbsize + KEEP)) return 0;
    if (m->vbsize >= BIGBUF && U32(vbo, 0x14) != m->vbsize + KEEP) return 0;   // on the host: not ours to write
    float d[4][4];   // the point scale: inverse bind (with it baked in) x bind of the root bone
    for (u32 i = 0; i < 4; i++) for (u32 j = 0; j < 4; j++) { float s = 0; for (u32 k = 0; k < 4; k++) s += F32(ibq, 16 * i + 4 * k) * F32(local, 16 * k + 4 * j); d[i][j] = s; }
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) { float e = d[i][j] - (i == j ? d[0][0] : 0.0f); if (e > 0.02f || e < -0.02f) return 0; }
    if (!(d[0][0] > 1.0f && d[0][0] < 5000.0f)) return 0;
    m->s = d[0][0]; for (int i = 0; i < 3; i++) m->t[i] = d[3][i];
    return 1;
}
// ---- copies: an rModel of our own whose points are ours; bones, surfaces, faces and materials stay the original's, which is held as long as the copy lives
#define GF(off, ...) ((u32 (*)())(T + (off)))(__VA_ARGS__)
#define MODEL_SZ 0x230u
#define RES_REF 0x48u        // cResource: how many hold it
#define PART_RMODEL 0xF0u
#define PART_BSPH 0x498u     // the part keeps a pointer to its model's +0x110
#define NCOPY 56u
static u8 g_cm[NCOPY][MODEL_SZ] __attribute__((aligned(16)));
static struct { u32 org, gen, idle, x; } g_cp_[NCOPY];   // x: whose figure (g_b)
static void *g_o_cr; static u32 g_block, g_bfail;
static int copy_of(u32 m) { u32 d = m - (u32)g_cm; return d < sizeof g_cm ? (int)(d / MODEL_SZ) : -1; }
static int bshape_of(u32 org) {   // whose sliders a piece follows: 1 women, 0 men; -1 it stays as it is
    const char *p = bpath(org); if (!p) return -1; const char *f = p + 15; u32 no = 0; while (*f >= '0' && *f <= '9') no = no * 10 + (u32)(*f++ - '0');
    return (no >= 771 && no <= 774) || *f != '\\' ? -1 : p[11] == 'f';   // (Online's own armor has that figure already)
}
static int copy_make(u32 org, u32 x) {
    Mdl m; u32 k = 0; if (g_bfail) return -1; while (k < NCOPY && g_cp_[k].org) k++;
    if (k == NCOPY || !bmodel(org, &m)) { if (g_blog++ < 30) forge_log(2, "[zonepaint] figure: %s can't be copied, left alone", bpath(org)); g_bfail = 300; return -1; }
    u32 size = m.vbsize + (m.vbsize >= BIGBUF ? KEEP : 0), vbo = GF(0xB0B26Cu, 0x78, 0x10); if (!bok(vbo, 0x20)) { g_bfail = 600; return -1; }
    ((u32 (*)(u32, u32, u32, u32))g_o_cr)(vbo, size, 0, 0); u32 d = U32(vbo, 0x18);   // (without contents: a full heap gives 0 here and no crash)
    if (!bokv(d, m.vbsize)) { ((void (*)(u32))U32(U32(vbo, 0), 0x18))(vbo); if (g_blog++ < 30) forge_log(2, "[zonepaint] figure: no room for a copy of %s", bpath(org)); g_bfail = 600; return -1; }
    cpw((void *)d, m.vb, m.vbsize & ~3u); cpw(g_cm[k], (void *)org, MODEL_SZ);
    u32 c = (u32)g_cm[k]; U32(c, 0xA4) = vbo; U32(c, RES_REF) = 1; GF(0x887648u, org); g_cp_[k].org = org; g_cp_[k].x = x; g_cp_[k].gen = g_cp_[k].idle = 0; return (int)k;
}
static void copy_fit(int k, int x) {
    if (g_cp_[k].gen == g_b[x].gen) return; Mdl m, o; if (!bmodel((u32)g_cm[k], &m) || !bmodel(g_cp_[k].org, &o)) return;
    bs_apply(&m, o.vb, g_b[x].plain ? 0 : &g_b[x].s); g_cp_[k].gen = g_b[x].gen;
}
static void part_model(u32 part, u32 to) {   // everything the part keeps from its model is the same in both
    u32 was = U32(part, PART_RMODEL); GF(0x887648u, to); if (U32(part, PART_BSPH) == was + 0x110) U32(part, PART_BSPH) = to + 0x110; U32(part, PART_RMODEL) = to; GF(0x887660u, was);
}
static void body_part(u32 part, int base) {
    if (!bok(part, 0x1388)) return; u32 m = U32(part, PART_RMODEL); int k = copy_of(m); if (k < 0 && (!bok(m, MODEL_SZ) || U32(m, 0) != T + VT_RMODEL)) return;
    u32 org = k < 0 ? m : g_cp_[k].org; int x = bshape_of(org); if (x >= 0) x += base; if (k >= 0 && x >= 0 && g_cp_[k].x != (u32)x) k = -1; if (x < 0 || (k < 0 && g_b[x].plain)) return;
    if (g_b[x].plain) { part_model(part, org); return; }
    if (k < 0) { for (u32 i = 0; i < NCOPY; i++) if (g_cp_[i].org == org && g_cp_[i].x == (u32)x) k = (int)i; if (k < 0 && (k = copy_make(org, (u32)x)) < 0) return; copy_fit(k, x); part_model(part, (u32)g_cm[k]); return; }
    copy_fit(k, x);
}
static void body_own(u32 pl, int base) {   // the hunter here, or the menu's figure of him (base 0); another player's
    if (!ok(pl) || __atomic_exchange_n(&g_block, 1u, __ATOMIC_ACQUIRE)) return;
    for (u32 s = 0; s < 5; s++) body_part(U32(pl, PARTS + 4 * s), base);
    __atomic_store_n(&g_block, 0u, __ATOMIC_RELEASE);
}
static void body_all(u32 pl, u32 pv) {   // every frame
    if (g_bfail) g_bfail--; body_own(pl, 0); for (u32 i = 0; pl && i < 4; i++) { u32 o = rem_pl(i); if (o) body_own(o, 2 + 2 * (int)i); }
    if (pv) { u32 a = pl ? U32(pl, 0x13C4) : 0, b = U32(pv, 0x13C4), same = 1; if (ok(a) && ok(b)) for (u32 i = 0; i < 24 && U8(a, 0x514 + i); i++) if (U8(a, 0x514 + i) != U8(b, 0x514 + i)) same = 0; if (same) body_own(pv, 0); }
    if (__atomic_exchange_n(&g_block, 1u, __ATOMIC_ACQUIRE)) return;
    for (u32 k = 0; k < NCOPY; k++) {   // nobody wears it any more: the original has to go too before a piece can be read again
        if (!g_cp_[k].org) continue; u32 c = (u32)g_cm[k]; if (U32(c, RES_REF) > 1) { g_cp_[k].idle = 0; continue; } if (++g_cp_[k].idle < 3) continue;
        u32 vbo = U32(c, 0xA4), org = g_cp_[k].org; ((void (*)(u32))U32(U32(vbo, 0), 0x18))(vbo); g_cp_[k].org = 0; GF(0x887660u, org);
    }
    __atomic_store_n(&g_block, 0u, __ATOMIC_RELEASE);
}
static volatile u32 g_sp[8];   // stacks of the loaders at work on an armor model
static int body_in(u32 res, u32 sp) { if (bok(res, 0x230) && bpath(res)) for (int i = 0; i < 8; i++) { u32 z = 0; if (__atomic_compare_exchange_n(&g_sp[i], &z, sp, 0, __ATOMIC_ACQ_REL, __ATOMIC_RELAXED)) return i; } return -1; }
static void body_out(int k) { if (k >= 0) g_sp[k] = 0; }
u32 creator_hook(u32 obj, u32 size, u32 kind, u32 src) {
    volatile u32 here = 0; u32 sp = (u32)&here;
    if (size >= BIGBUF) for (int i = 0; i < 8; i++) { u32 s = g_sp[i]; if (s && s > sp && s - sp < 0x1000u) { size += KEEP; break; } }
    return ((u32 (*)(u32, u32, u32, u32))g_o_cr)(obj, size, kind, src);
}
static const char *const B_KEY[2][BS_N] = {{0, "mbust=", "mwaist=", "mhips=", "mthighs=", "mcalves="}, {"online=", "bust=", "waist=", "hips=", "thighs=", "calves="}};
static int bnum(const char *b, const char *key, int def) {
    for (const char *p = b; *p; p++) { const char *k = key, *q = p; while (*k && *q == *k) { q++; k++; } if (!*k && (p == b || p[-1] == '\n')) { int v = 0; while (*q >= '0' && *q <= '9') v = v * 10 + (*q++ - '0'); return v; } }
    return def;
}
static void load_body(void) {
    if (!io_begin(F_BODY)) return;
    u32 n = io_read(); forge_fs_unmountSaveData(); if (n > 1000) n = 0; g_io[n] = 0; const char *b = (const char *)g_io;
    if (n) g_bon = bnum(b, "on=", 1) != 0;
    for (u32 x = 0; x < 2; x++) { for (int i = 0; n && i < BS_N; i++) if (B_KEY[x][i]) { int v = bnum(b, B_KEY[x][i], g_bv[x][i]); g_bv[x][i] = v < B_LO[i] ? B_LO[i] : v > B_HI[i] ? B_HI[i] : v; } reshape(x); }
    forge_log(1, "[zonepaint] figure: on %d, women %d %d %d %d %d %d, men %d %d %d %d %d", g_bon, g_bv[1][0], g_bv[1][1], g_bv[1][2], g_bv[1][3], g_bv[1][4], g_bv[1][5], g_bv[0][1], g_bv[0][2], g_bv[0][3], g_bv[0][4], g_bv[0][5]);
}
static int save_body(void) {
    char *o = (char *)g_io; if (!io_begin(F_BODY)) return 0;
    for (const char *s = "on="; *s;) *o++ = *s++; *o++ = (char)('0' + g_bon);
    for (int x = 1; x >= 0; x--) for (int i = 0; i < BS_N; i++) if (B_KEY[x][i]) { *o++ = '\n'; for (const char *s = B_KEY[x][i]; *s;) *o++ = *s++; o = mui_itoa(o, g_bv[x][i]); while (*o) o++; }
    *o++ = '\n'; u32 e = io_write((u32)(o - (char *)g_io)); forge_fs_unmountSaveData(); forge_log(e ? 2 : 1, "[zonepaint] figure saved: %X", e); return !e;
}
