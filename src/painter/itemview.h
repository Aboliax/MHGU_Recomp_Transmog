// The item viewers: a piece alone, standing still, drawn with the painter's own picture code; two of them, for the male and the female
// version. The game loads the piece's file for its pictures (0x1529A8 with the kinds the hunter's parts use); the model comes from what the
// loading showed (zonepaint.c, g_c) or, when the game had it already, out of the file itself. The painter has room for one model, so what
// is seen of each piece is kept apart (Snap) and drawn from there.
#include "inflate.h"
#define IVT 12000u
#define IVC 3u   // cut copies of pictures for each viewer (matchview.h)
typedef struct { CV v[IVT]; CT t[IVT]; float x[IVT], y[IVT], l[IVT]; u16 ord[IVT], ok[IVT]; u8 zn[IVT]; } Snap;
typedef struct { u32 want, last, still, cur, st, h, t, old, oldm, oldt, mrl, dye, off, cs, sz, n; float ms, mx; MuiRect r; char path[64], mod[72], nm[32]; const char *title; unsigned long long tex[64], inv[64]; u32 texp[64], nmat, wait, ck[IVC], cd[IVC], po[8], pc[8], ps[8]; u8 pic[64]; char mn[64][32]; } Iv;   // st: 1 loading, 2 loaded, 4 ready, 5 cannot
static Iv g_iv[2]; static Snap g_sn[2]; static u8 g_ivdir[80 * 24];
static void iv_pics(Iv *o); static u32 iv_cut(Iv *o, u32 m, u32 ref); static void iv_read(void);
static char *cat_(char *o, const char *s) { while (*s) *o++ = *s++; *o = 0; return o; }
static char *num3(char *o, u32 m) { if (m > 999) *o++ = (char)('0' + m / 1000); *o++ = (char)('0' + m / 100 % 10); *o++ = (char)('0' + m / 10 % 10); *o++ = (char)('0' + m % 10); *o = 0; return o; }
static int file_at(const char *path, u32 off, void *b, u32 n) { u32 f; if (_ZN2nn2fs8OpenFileEPNS0_10FileHandleEPKci(&f, path, 1)) return 0; u32 e = _ZN2nn2fs8ReadFileENS0_10FileHandleExPvj(f, off, b, n); _ZN2nn2fs9CloseFileENS0_10FileHandleE(f); return !e; }
static void iv_drop(Iv *o) {   // the pictures go first, the file a few frames later
    for (u32 i = 0; i < 64; i++) { if (o->texp[i]) { forge_graphics_unregisterTexture(o->tex[i]); if (o->inv[i]) forge_graphics_unregisterTexture(o->inv[i]); } o->texp[i] = 0; o->tex[i] = o->inv[i] = 0; }
    if (o->h) { o->old = o->h; o->oldm = o->mrl; o->oldt = 8; o->h = 0; } o->mrl = 0; o->st = 0; o->cur = 0;
}
static void iv_old(Iv *o) { if (o->old && !--o->oldt) {
    // Looking a file up counts as using it (+0x48): given back, or the game never reads it again and a painted piece keeps its old materials.
    u32 rm = got(0x1839450u); if (rm && ok(o->oldm)) { GF(0xBC8414u, rm, o->oldm);
#ifdef ZP_TEST
        forge_log(1, "[zonepaint] TEST material file given back, %u uses left", U32(o->oldm, 0x48));
#endif
    } o->oldm = 0;
    u32 ld = got(0x18571E8u); if (ld && g_ivtown) GF(0x152F6Cu, ld, o->old, g_ivtown); o->old = 0; } }
static void iv_want(u32 i, u32 p, u32 id, u32 sex, const char *name) { g_iv[i].want = id ? 1u << 31 | p << 20 | sex << 19 | id : 0; g_iv[i].title = name; }
static void iv_none(void) { iv_want(0, 0, 0, 0, ""); iv_want(1, 0, 0, 0, ""); }
static void arms_near(void) {   // gloves lie far apart, as on outstretched arms: turned to hang down, side by side
    float lo = 1e9f; for (u32 i = 0; i < M.nv; i++) { float a = fabs_(V[i].p[0]); if (a < lo) lo = a; } if (lo < 4) return; float a3[3] = {1e9f, 1e9f, 1e9f}, b3[3] = {-1e9f, -1e9f, -1e9f}, hi = 0, y0 = 0; for (u32 i = 0; i < M.nv; i++) { float a = fabs_(V[i].p[0]); if (a > hi) hi = a; y0 += V[i].p[1] / (float)M.nv; }
    for (u32 i = 0; i < M.nv; i++) { float *p = V[i].p, s = p[0] < 0 ? -1.0f : 1.0f, x = fabs_(p[0]) - lo, y = p[1] - y0; p[0] = s * ((hi - lo) * 0.32f + y); p[1] = -x; for (int k = 0; k < 3; k++) { if (p[k] < a3[k]) a3[k] = p[k]; if (p[k] > b3[k]) b3[k] = p[k]; } }
    M.r = 0; for (int k = 0; k < 3; k++) { M.c[k] = (a3[k] + b3[k]) * 0.5f; float h = (b3[k] - a3[k]) * 0.5f; M.r += h * h; } M.r = __builtin_sqrtf(M.r); if (M.r < 0.01f) M.r = 0.01f;
}
static int iv_model(Iv *o, Snap *s) {   // the painter's room gets the model, then what is seen of it goes into s
    int f = -1; u32 n = 0;
    if (lock()) { for (u32 i = 0; i < NC + NCB; i++) if (g_c[i].n && streq(g_c[i].nm, o->nm)) f = (int)i; if (f >= 0) { n = g_c[f].n; if (n > CMAX) g_org = g_borg; else g_org = g_org_; g_orgn = n; cpw(g_org, g_c[f].d, n); } unlock(); }
    if (f < 0) {
        n = o->sz; if (!n || n > CBIG || o->cs > sizeof g_io) return 0; if (n > CMAX) { int r = 0; if (lock()) { r = big_room(); unlock(); } if (!r) return 0; g_org = g_borg; } else g_org = g_org_;
        if (!file_at(o->path, o->off, o->cs == n ? g_org : g_io, o->cs)) return 0; if (o->cs != n && inf_inflate(g_io, o->cs, g_org, n) != (int)n) return 0; g_orgn = n;
    }
    g_state = 0; int w = o->mod[0] == 'w'; if (mesh_setup(o->nm, w)) return 0; if ((o->cur >> 20 & 7) == 2) arms_near();
    MuiRect v = mui_r(o->r.x + 6, o->r.y + 28, o->r.w - 12, o->r.h - 52); for (u32 i = 0; i < NZ; i++) { g_col[i] = 0; g_pz[i] = 0; Q.kind[i] = 0; } show_now(); scan(-1);
    float sc = (v.w < v.h * 1.9f ? v.w < v.h ? v.w : v.h : v.h * 1.9f) * (w ? 0.56f : 0.5f), nv[5] = {g_yaw0 + (w ? 0 : 0.45f), g_pitch0 + (w ? 0 : 0.08f), MX(v.x + v.w * 0.5f), MY(v.y + v.h * 0.5f), MS(sc) / M.r}; view_new(nv, v, 1); if (Cnn && Q.nsee > IVT) { Cnn = 0; view_new(nv, v, 1); }
    const CT *Tr = (const CT *)Q.Tr; const CV *V = (const CV *)Q.V; const u16 *Ord = (const u16 *)Q.Ord, *Ok = (const u16 *)Q.Ok; const float *Sx = (const float *)Q.Sx, *Sy = (const float *)Q.Sy, *Sl = (const float *)Q.Sl;
    static u16 to[PM_VB]; for (u32 i = 0; i < Q.nv; i++) to[i] = 0xFFFF; u32 vn = 0, tn = 0;
    for (u32 k = Q.nsee > IVT ? Q.nsee - IVT : 0; k < Q.nsee; k++) {   // (drawn in order: when there are too many, the ones farthest away stay out)
        const CT *a = &Tr[Ord[k]]; u32 nw = 0; for (int j = 0; j < 3; j++) nw += to[a->v[j]] == 0xFFFF; if (vn + nw > IVT) continue; CT *b = &s->t[tn]; memcpy(b, a, sizeof *b);
        for (int j = 0; j < 3; j++) { u32 x = a->v[j]; if (to[x] == 0xFFFF) { memcpy(&s->v[vn], &V[x], sizeof(CV)); s->x[vn] = Sx[x]; s->y[vn] = Sy[x]; s->l[vn] = Sl[x]; to[x] = (u16)vn++; } b->v[j] = to[x]; }
        s->ord[tn] = (u16)tn; s->ok[tn] = Ok[Ord[k]]; s->zn[tn++] = 0;
    }
    o->n = tn; o->nmat = M.nmat < 64 ? M.nmat : 64; for (u32 i = 0; i < o->nmat; i++) { u32 k = 0; for (; k < 31 && M.mname[i][k]; k++) o->mn[i][k] = M.mname[i][k]; o->mn[i][k] = 0; } iv_pics(o); return 1;
}
static void iv_one(Iv *o, Snap *s, u32 pl, u32 cl) {
    if (o->old) { iv_old(o); return; } if (o->want != o->last) { o->last = o->want; o->still = 0; } else o->still++;
    if (o->st && (o->want != o->cur || (o->st == 4 && (o->ms != MS(1) || o->mx != MX(0))))) { iv_drop(o); return; }
    if (!o->st) {
        if (!o->want || o->still < 6) return; o->cur = o->want; u32 p = o->cur >> 20 & 7, sex = o->cur >> 19 & 1, id = o->cur & 0x1FFF, g = gear(p < 5 ? p + 1 : 7 + cl, id), m = g ? vc_(g, 0x30) & 0xFFFF : 0, ld = got(0x18571E8u); char *q = o->path; o->st = 5; if (!m || !ld) return;
        o->dye = 0; if (p < 5) { u32 c = 0; ((void (*)(u32 *, u32))U32(U32(g, 0), sex ? 0x60 : 0x5C))(&c, g); o->dye = 1u << 24 | (c & 255) << 16 | (c & 0xFF00) | (c >> 16 & 255); }
        q = cat_(q, "app:/nativeNX/arc/"); if (p < 5) { q = cat_(q, sex ? "player/com/f/" : "player/com/m/"); q = num3(q, m); *q++ = '/'; q = cat_(q, PF[p]); } else { q = cat_(q, "weapon/w"); *q++ = (char)('0' + cl / 10); *q++ = (char)('0' + cl % 10); *q++ = '/'; q = num3(q, m); } cat_(q, ".arc");
        u8 h[12]; if (!file_at(o->path, 0, h, 12) || h[0] != 'A' || h[2] != 'C') { forge_log(2, "[zonepaint] no file %s", o->path); return; }
        u32 n = h[6] | h[7] << 8; if (n > 24) n = 24; if (!file_at(o->path, 12, g_ivdir, n * 80)) return; o->mod[0] = 0;
        for (u32 i = 0; i < n; i++) { const u8 *e = g_ivdir + 80 * i; const char *b = (const char *)e; for (const char *c = b; *c; c++) if (*c == '\\') b = c + 1; if (b[0] == 's' && ((b[1] == 'l' && b[2] == 'd') || (b[1] == 'a' && b[2] == 'y'))) continue;   // (the shield, the sheath)
            if (r32(e + 64) == 0x58A15856u && !o->mod[0]) { cat_(o->mod, (const char *)e); o->cs = r32(e + 68); o->sz = r32(e + 72) & 0x1FFFFFFFu; o->off = r32(e + 76); } }
        if (!o->mod[0]) return;
        { const char *b = o->mod; char *t = o->nm; for (const char *c = b; *c; c++) if (*c == '\\') b = c + 1; if (p == 5) { t[0] = 'w'; t[1] = o->mod[8]; t[2] = o->mod[9]; t[3] = '_'; t += 4; } u32 k = 0; while (b[k] && k < 26) { t[k] = b[k]; k++; } t[k] = 0; }
        g_ivtown = pl; o->h = p < 5 ? GF(0x1529A8u, ld, sex ? 0x2C : 0x2A, P2S[p], m, pl) : GF(0x1529A8u, ld, 0x22, cl, m, pl); o->st = o->h ? 1 : 5; o->t = 0; return;
    }
    if (o->st == 1) { if (!(U8(o->h, 0x50) & 0x11)) { if (++o->t > 600) o->st = 5; return; } o->st = 2; o->t = 0; return; }
    if (o->st == 2) { if (!o->mrl) o->mrl = res_find(jam(o->mod), 0x2749C8A8u);
        if (!ok(o->mrl) && ++o->t < 30) return; o->ms = MS(1); o->mx = MX(0); if (!iv_model(o, s)) { forge_log(2, "[zonepaint] %s cannot be shown", o->nm); o->st = 5; return; } o->st = 4; }
}
static void iv_step(u32 pl, u32 cl) { for (u32 i = 0; i < 2; i++) iv_one(&g_iv[i], &g_sn[i], pl, cl); iv_read(); }   // once a frame while the page is up
static void iv_draw(u32 i, MuiRect r, const char *what) {
    Iv *o = &g_iv[i]; Snap *s = &g_sn[i]; if (o->r.w != r.w) { if (o->st == 4) iv_drop(o); o->r = r; } o->r = r; int weap = (o->cur >> 20 & 7) == 5;
    g_box(r.x, r.y, r.w, r.h, G_LINE); g_box(r.x + 3, r.y + 3, r.w - 6, r.h - 6, G_BODY); if (o->want && o->title) mui_text_fit(r.x + 10, r.y + 8, 13, o->want ? G_TITLE : g_mui_th->text_dim, r.w - 20, o->title); if (what) mui_text(r.x + 10, r.y + r.h - 22, 13, g_mui_th->text_dim, MUI_LEFT, what);
    if (!o->want) return; if (o->st < 4 || o->cur != o->want) { mui_text(r.x + r.w * 0.5f, r.y + r.h * 0.5f, 14, g_mui_th->text_dim, MUI_CENTRE, "..."); return; } if (o->st == 5) { mui_text(r.x + r.w * 0.5f, r.y + r.h * 0.5f, 14, g_mui_th->text_dim, MUI_CENTRE, "No picture"); return; }
    u32 mr = o->mrl, d = ok(mr) ? U32(mr, 0x64) : 0, ar = ok(mr) ? U32(mr, 0x68) : 0, nm = ok(d) ? U32(d, 8) : 0, tb = ok(d) ? U32(d, 0x18) : 0;
    u32 wait = o->wait; o->wait = 0;
    for (u32 k = 0; k < o->nmat && nm < 128 && ok(tb) && ok(ar); k++) {
        if (o->texp[k] && !wait) continue; u32 h = jam(o->mn[k]), m = 0, cut = cut_out(o->mn[k]); for (u32 j = 0; j < nm; j++) if (U32(tb, 60 * j + 4) == h) m = U32(ar, 4 * j); u32 t = ok(m) ? base_tex(m) : 0; if (!t) continue; u32 t0 = t, own = 0; if (cut && !weap && cut_solid(m)) { cut = 0; own = iv_cut(o, k, cut_ref(m)); if (own) t = own; }
        if (o->texp[k] == t) continue; if (o->texp[k]) { forge_graphics_unregisterTexture(o->tex[k]); if (o->inv[k]) forge_graphics_unregisterTexture(o->inv[k]); o->texp[k] = 0; o->inv[k] = 0; }
        o->tex[k] = forge_graphics_registerTexture(t, (u32)VIEW[(!weap && cut) || own][0]); if (!o->tex[k]) continue; o->texp[k] = t; u32 kind = U32(m, 0x18) >> 22 & 0xFF; if (o->dye && !cut && kind == 3) o->inv[k] = forge_graphics_registerTexture(t0, (u32)VIEW[1][0]);   // (the game colors the materials of this kind only)
#ifdef ZP_TEST
        forge_log(1, "[zonepaint] TEST %s %s kind %u dye %06X", o->nm, o->mn[k], kind, o->dye & 0xFFFFFF);
#endif
    }
    static VC keep; memcpy(&keep, &Q, sizeof Q); V2 w; igGetFontTexUvWhitePixel(&w); Q.wu = w.x; Q.wv = w.y; Q.V = (u32)s->v; Q.Tr = (u32)s->t; Q.Sx = (u32)s->x; Q.Sy = (u32)s->y; Q.Sl = (u32)s->l; Q.Ord = (u32)s->ord; Q.Ok = (u32)s->ok; Q.Zn = (u32)s->zn; Q.nsee = o->n; Q.nn = 1; Q.hl = 0; Q.at = 0; mui_clip_push(mui_r(r.x + 3, r.y + 3, r.w - 6, r.h - 6));
    for (u32 k = 0; k < o->n;) {
        u32 m = s->ok[k] & 63, e = k + 1; while (e < o->n && (s->ok[e] & 63) == m) e++; for (u32 q = 0; q < NZ; q++) Q.col[q] = Q.hcol[q] = o->tex[m] ? 0xFFFFFF : 0xB4AFA5; draw_run(k, e - k, o->tex[m], 0, 1.4f);
        if (o->inv[m]) { for (u32 q = 0; q < NZ; q++) Q.col[q] = o->dye & 0xFFFFFF; draw_run(k, e - k, o->inv[m], 0, 1.4f); } k = e;
    }
    mui_clip_pop(); memcpy(&Q, &keep, sizeof Q);
}
static void iv_close(void) { for (u32 i = 0; i < 2; i++) { if (g_iv[i].st) iv_drop(&g_iv[i]); g_iv[i].want = 0; } }
