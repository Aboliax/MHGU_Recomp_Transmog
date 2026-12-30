// The Transmog page. A box is one set of the Smithy's own recipe lists: a line there names the Blademaster, Gunner, male and female versions
// of a piece together, and pieces of different kinds that share a number belong together. The weapon in a box is the one whose materials come
// from the same monster. What can be tried on is what the Smithy lists (its own check, 0x6FA928, on a stand-in for its window) or what is
// owned; to wear a look one of the piece has to be in the box. All of it is read from the running game, so added gear is in it too.
#define TB 1400u
#define TW 420u
#define PER 10u
typedef struct { u16 row[5], wpn, pic; u8 unl, own, has, u6; char name[30]; } Box;   // rows of the five lists; wpn an index in g_w3; bits by part, 5 the weapon
typedef struct { u16 id, row, m[5], used; u8 unl, own; } Wpn;
typedef struct { u16 t[12]; u8 c[12], n; } Toks;
static Box g_bx[TB]; static Wpn g_w3[TW]; static Toks g_bt[TB], g_wt3[TW]; static u16 g_idb[8192], g_vis[TB]; static u32 g_bn, g_wn, g_vn, g_tms, g_tmp, g_tmcl, g_tmsex, g_tpg, g_tlock, g_tref, g_tmh[2], g_tmo; static char g_find[24];
static u32 g_sm[0x3400 / 4], g_own[22][256];
typedef struct { u32 h; u16 part, df; } Tok; static Tok g_tok[4096]; static u16 g_itok[8192]; static u32 g_itn;

// ---- reading it
static u32 pc(u32 p, u32 k) { return GF(0x6F9658u, (u32)g_sm, p + 1, k); }
static u32 rv(u32 r, u32 v, u32 n) { return ((u32 (*)(u32, u32))U32(U32(r, 0), v))(r, n) & 0xFFFF; }
static u32 fits(u32 p, u32 id, u32 sex, u32 gun) { u32 o = gear(p + 1, id); return !o ? 0 : ((vc_(o, sex ? 0xEC : 0xE8) & 255) != 0) * 2 + ((vc_(o, gun ? 0xF4 : 0xF0) & 255) != 0); }
static u32 pick_id(u32 p, u32 k, u32 sex, u32 gun) {   // of a recipe line the version for that gender and weapon
    u32 r = pc(p, k), best = 0, b = 0; if (!r) return 0; for (u32 v = 0; v < 4; v++) { u32 id = rv(r, 0x18, v), f; if (!id || id > 8191 || !gear_name(p, id)[0]) continue; f = 1 + fits(p, id, sex, gun); if (f > b) { b = f; best = id; } } return best;
}
static int is_gun(u32 cl) { return cl == 4 || cl == 6 || cl == 10; }
static int owned(u32 ty, u32 id) { return id < 8192 && ty < 22 && (g_own[ty][id >> 5] >> (id & 31) & 1); }
static int own_like(u32 p, u32 k, u32 id) {   // this piece or any other version of it: male, female, Blademaster, Gunner
    if (owned(p + 1, id)) return 1; u32 r = pc(p, k); if (!r) return 0; for (u32 v = 0; v < 4; v++) { u32 i = rv(r, 0x18, v); if (i && owned(p + 1, i)) return 1; } return 0;
}
static void own_scan(u32 pl) {
    memset(g_own, 0, sizeof g_own); u32 bx = (u32)forge_singleton_getInstanceByName("sEquipBox"), in_ = U32(pl, 0x13C4), n = 0;
    for (u32 i = 0; i < 2007; i++) { u32 r = i < 7 ? ok(in_) ? in_ + 0x18 + 0x2C * i : 0 : ok(bx) ? bx + 0x1C + 0x2C * (i - 7) : 0; if (!r) continue; u32 t = U32(r, 4), id = t >> 16; t &= 31; if (t && t < 22 && id && id < 8192) { g_own[t][id >> 5] |= 1u << (id & 31); n++; } }
    forge_log(1, "[zonepaint] %u pieces owned", n);
}
static u32 low(char c) { return (u32)(c >= 'A' && c <= 'Z' ? c + 32 : c); }
static int letter(char c) { return (low(c) >= 'a' && low(c) <= 'z') || c == '\'' || (u8)c > 127; }
static u32 word(const char **s, u32 *len) { while (**s && !letter(**s)) (*s)++; u32 h = 5381, n = 0; for (; letter(**s); (*s)++, n++) h = h * 33 + low(**s); *len = n; return h; }
static u32 tok(u32 h, int add) { for (u32 i = h & 4095, k = 0; k < 4096; k++, i = (i + 1) & 4095) { if (g_tok[i].h == h && i) return i; if (!g_tok[i].h && i) { if (!add) return 0; g_tok[i].h = h; return i; } } return 0; }
static void items_read(void) {   // a word that begins the names of several body parts (scale, claw..) is a monster
    static const char PW[] = "scale shell claw fang hide pelt tail wing carapace cortex plate feather horn webbing fin mantle ruby gem jaw crest beak talon shard fur wingtalon tailspike frill spine brace hardhorn hardclaw hardfang fellwing scalp plume mane tusk beard ";
    static const char NO[] = "monster hyper high pure rare fine massive large lrg med sm small quality bird wyvern bone heavy tough sturdy sharp prized shiny premium glorious immaculate old black blue red green gold silver white dark deadly great king queen carbalite dragonite firecell fucium eltalite machalite novacrystal pearl earth stoutbone purecrystal iron warm avian mystery dragon coal ice lightcrystal ancient monstrous unknown mnstrtoughbone commendation carpenterbug arena accolade ticket privilege book ";
    u32 ph[64], pn = 0, nh[96], nn = 0, l; for (const char *s = PW; *s && pn < 64;) { u32 h = word(&s, &l); if (l) ph[pn++] = h; else break; } for (const char *s = NO; *s && nn < 96;) { u32 h = word(&s, &l); if (l) nh[nn++] = h; else break; }
    memset(g_tok, 0, sizeof g_tok); g_itn = U32(g_titm, 0x88) / 2; if (g_itn > 8192) g_itn = 8192;
    for (u32 i = 0; i < g_itn; i++) {
        const char *s = str_of(g_titm, i * 2); u32 h = word(&s, &l), no = 0; g_itok[i] = 0; if (!l) continue; for (u32 k = 0; k < nn; k++) if (nh[k] == h) no = 1; if (no) continue;
        u32 part = 0; for (;;) { const char *q = s; u32 l2, h2 = word(&s, &l2); if (!l2) break; for (u32 k = 0; k < pn; k++) if (ph[k] == h2 || ph[k] * 33 + 's' == h2) part = 1; (void)q; }
        if (l < 4 && !part) continue; u32 t = tok(h, 1); g_itok[i] = (u16)t; if (part && t) g_tok[t].part++;
    }
}
static void tadd(Toks *t, u32 k, u32 c) { if (!k) return; for (u32 i = 0; i < t->n; i++) if (t->t[i] == k) { t->c[i] = (u8)(t->c[i] + c); return; } if (t->n < 12) { t->t[t->n] = (u16)k; t->c[t->n++] = (u8)c; } }
static float ln_(float x) { u32 b; memcpy(&b, &x, 4); float e = (float)((int)(b >> 23) - 127); b = (b & 0x7FFFFF) | 0x3F800000; float m; memcpy(&m, &b, 4); return e * 0.6931f + (-1.7417939f + (2.8212026f + (-1.4699568f + 0.44717955f * m) * m) * m); }
static float tval(u32 k, u32 c) { float v = ln_((float)g_bn / ((float)g_tok[k].df + 0.5f)) - 1.6f; if (v < 0.3f) v = 0.3f; if (g_tok[k].part < 2) v *= 0.55f; return v * (float)(c > 4 ? 4 : c); }
static float alike(const Toks *a, const Toks *b) {
    float A = 0.01f, B = 0.01f, S = 0.01f, r = 0; for (u32 i = 0; i < a->n; i++) { float v = tval(a->t[i], a->c[i]); if (v > A) A = v; } for (u32 i = 0; i < b->n; i++) { float v = tval(b->t[i], b->c[i]); if (v > B) B = v; S += v; }
    for (u32 i = 0; i < a->n; i++) for (u32 j = 0; j < b->n; j++) if (a->t[i] == b->t[j]) { float x = tval(b->t[j], b->c[j]); r += tval(a->t[i], a->c[i]) / A * (x / B) * (0.5f + 0.5f * x / S); } return r;
}
static void box_name(u32 b, u32 sex, u32 gun) {   // the words the pieces' names share, else the first piece's name
    Box *x = &g_bx[b]; const char *n[5]; u32 k = 0; static const u8 O[5] = {1, 0, 4, 2, 3}; char *o = x->name; o[0] = 0;
    for (u32 i = 0; i < 5; i++) { u32 p = O[i]; if (x->row[p] != 0xFFFF) { u32 id = pick_id(p, x->row[p], sex, gun); if (id) n[k++] = gear_name(p, id); } }
    if (!k) { if (x->wpn != 0xFFFF) { const char *s = gear_name(5, g_w3[x->wpn].id); for (u32 i = 0; i < 29 && s[i]; i++) { o[i] = s[i]; o[i + 1] = 0; } } return; }
    u32 w = 0, big = 0; if (k > 1) for (const char *s = n[0]; *s;) {
        while (*s == ' ') s++; u32 l = 0; while (s[l] && s[l] != ' ') l++; if (!l) break; u32 c = 0;
        for (u32 i = 1; i < k; i++) for (const char *q = n[i]; *q;) { while (*q == ' ') q++; u32 m = 0; while (q[m] && q[m] != ' ') m++; u32 e = m == l; for (u32 j = 0; e && j < l; j++) e = q[j] == s[j]; q += m; if (e) { c++; break; } }
        if (c * 2 >= k - 1 && c && w + l < 28) { if (w) o[w++] = ' '; for (u32 j = 0; j < l; j++) o[w++] = s[j]; o[w] = 0; if (l > 2) big = 1; } s += l;
    }
    if (!big) for (w = 0; w < 29 && n[0][w]; w++) { o[w] = n[0][w]; o[w + 1] = 0; }
}
static int has_text(const char *s, const char *f) { for (; *s; s++) { u32 i = 0; while (f[i] && low(s[i]) == low(f[i])) i++; if (!f[i]) return 1; } return !f[0]; }
static int box_find(u32 b, const char *f) {   // in the names of the set, its pieces, its weapon and everything it is made from
    Box *x = &g_bx[b]; if (has_text(x->name, f)) return 1;
    for (u32 p = 0; p < 5; p++) if (x->row[p] != 0xFFFF) { u32 r = pc(p, x->row[p]); if (!r) continue; for (u32 v = 0; v < 4; v++) { u32 id = rv(r, 0x18, v), m = rv(r, 0x20, v); if (id && has_text(gear_name(p, id), f)) return 1; if (m && has_text(str_of(g_titm, m * 2), f)) return 1; } }
    if (x->wpn != 0xFFFF) { Wpn *w = &g_w3[x->wpn]; if (has_text(gear_name(5, w->id), f)) return 1; for (u32 i = 0; i < 5; i++) if (w->m[i] && has_text(str_of(g_titm, w->m[i] * 2), f)) return 1; } return 0;
}
static void filter(void) {
    g_vn = 0; for (u32 pass = 0; pass < 2 && !g_vn; pass++) {
        char w[24]; u32 n = 0; if (pass) { const char *s = g_find, *q; u32 l, best = 0; for (; *s;) { q = s; while (*q == ' ') q++; for (l = 0; q[l] && q[l] != ' '; l++) {} if (l >= 4 && !best) { best = l; for (n = 0; n < l; n++) w[n] = q[n]; } s = q + l; } if (!best) break; } else for (; g_find[n]; n++) w[n] = g_find[n];
        w[n] = 0; for (u32 k = 0; k < (n ? 2u : 1u); k++) for (u32 b = 0; b < g_bn; b++) if (g_bx[b].name[0] && (g_tlock == 1 || (g_tlock ? g_bx[b].own : g_bx[b].unl)) && (!n || (k ? !has_text(g_bx[b].name, w) && box_find(b, w) : has_text(g_bx[b].name, w)))) g_vis[g_vn++] = (u16)b;   // (the ones called that first, then what is made from it)
    }
    if (g_tpg * PER >= g_vn) g_tpg = 0;
}
static void rows_own(void) {
    for (u32 b = 0; b < g_bn; b++) { Box *x = &g_bx[b]; x->own = 0; for (u32 p = 0; p < 5; p++) if (x->row[p] != 0xFFFF) { u32 id = pick_id(p, x->row[p], g_tmsex, (u32)is_gun(g_tmcl)); if (id && own_like(p, x->row[p], id)) { x->own |= 1u << p; x->unl |= 1u << p; } }
        if (x->wpn != 0xFFFF && g_w3[x->wpn].own) x->own |= 32; }
}
static const u8 WSM[15] = {0, 1, 2, 3, 4, 99, 5, 6, 7, 8, 9, 10, 11, 12, 13};   // where the Smithy keeps each class's list, from +0x1ECC on
static void tm_step(u32 pl) {   // reading goes over several frames
    u32 ld = got(0x18571E8u), cl = wclass(pl); if (!ld) return; if (!g_tmo) g_tmo = got(0x18979F0u) ? got(0x18979F0u) : pl;
    if (g_tms > 1 && (cl != g_tmcl || real_sex(pl) != g_tmsex)) { g_tms = 1; }
    if (g_tms == 0) { for (u32 i = 0; i < 2; i++) if (!g_tmh[i]) g_tmh[i] = GF(0x1529A8u, ld, 12 + i, 0, 0, g_tmo); g_tms = 1; return; }
    if (g_tms == 1) {
        if (GF(0x153030u, ld) & 1) return; if (cl > 14 || cl == 5) return; char a[32] = "table\\armorCreateA00", w[32] = "table\\weaponCreateW00"; names_get(cl); g_tmcl = cl; g_tmsex = real_sex(pl);
        u32 miss = !ok(g_tser) || !ok(g_titm) || !ok(g_twpn); for (u32 p = 0; p < 5; p++) { a[19] = (char)('0' + p); u32 r = res_find(jam(a), 0x7522DD13u); if (!ok(r)) miss = 1; g_sm[0x1F04 / 4 + p] = r; }
        w[19] = (char)('0' + cl / 10); w[20] = (char)('0' + cl % 10); u32 r = res_find(jam(w), 0x42354DC6u); if (!ok(r)) miss = 1; g_sm[0x1ECC / 4 + WSM[cl]] = r;
        if (miss) { static u32 n; if (n++ % 120 == 0) forge_log(2, "[zonepaint] the Smithy's lists are not there yet: %X %X %X, %X, %X", g_tser, g_titm, g_twpn, g_sm[0x1F04 / 4], r); return; }
        if (!g_itn) items_read(); own_scan(pl); memset(g_idb, 0xFF, sizeof g_idb); g_bn = g_wn = g_vn = 0; memset(g_bt, 0, sizeof g_bt); g_tms = 2; g_tmp = 0; return;
    }
    if (g_tms == 2) {   // one kind of armor a frame
        u32 p = g_tmp, n = U32(g_sm[0x1F04 / 4 + p], 0x64); *(u16 *)((u8 *)g_sm + 0x5C) = (u16)(p + 1);
        for (u32 k = 0; k < n && k < 4000; k++) {
            u32 r = pc(p, k), b = ~0u, any = 0, id[4]; if (!r) continue; for (u32 v = 0; v < 4; v++) { id[v] = rv(r, 0x18, v); if (id[v] > 8191) id[v] = 0; any |= id[v]; } if (!any) continue;
            for (u32 v = 0; v < 4 && b == ~0u; v++) if (id[v] && g_idb[id[v]] != 0xFFFF && g_bx[g_idb[id[v]]].row[p] == 0xFFFF) b = g_idb[id[v]];
            if (b == ~0u) { if (g_bn == TB) break; b = g_bn++; memset(&g_bx[b], 0, sizeof(Box)); for (u32 i = 0; i < 5; i++) g_bx[b].row[i] = 0xFFFF; g_bx[b].wpn = 0xFFFF; }
            g_bx[b].row[p] = (u16)k; for (u32 v = 0; v < 4; v++) if (id[v]) { if (g_idb[id[v]] == 0xFFFF) g_idb[id[v]] = (u16)b; if (!(g_bx[b].unl >> p & 1) && !(GF(0x6FA928u, (u32)g_sm, r, k, v, 1) & 0x10)) g_bx[b].unl |= 1u << p; if (gear_name(p, id[v])[0]) g_bx[b].has |= 1u << p; }
            for (u32 i = 0; i < 4; i++) { u32 m = rv(r, 0x20, i); if (m && m < g_itn) tadd(&g_bt[b], g_itok[m], 1); }
        }
        if (++g_tmp == 5) { g_tms = 3; g_tmp = 0; } return;
    }
    if (g_tms == 3) {   // names, a piece of the list a frame
        for (u32 i = 0; i < 100 && g_tmp < g_bn; i++, g_tmp++) {
            box_name(g_tmp, g_tmsex, (u32)is_gun(cl)); const char *s = g_bx[g_tmp].name; for (;;) { u32 l, h = word(&s, &l); if (!l) break; if (l >= 4) tadd(&g_bt[g_tmp], tok(h, 0), 4); }
            for (u32 k = 0; k < g_bt[g_tmp].n; k++) g_tok[g_bt[g_tmp].t[k]].df++;
        }
        if (g_tmp < g_bn) return; g_tms = 4; g_tmp = 0;
        u32 c = cl + 7, rs = g_sm[0x1ECC / 4 + WSM[cl]], n = U32(rs, 0x64), last = U32(g_twpn, 0x88) / 6; *(u16 *)((u8 *)g_sm + 0x5C) = (u16)c; memset(g_wt3, 0, sizeof g_wt3); static u8 in[1024]; memset(in, 0, sizeof in); if (n > 1000) n = 0;
        for (u32 k = 0; k < n + last && g_wn < TW; k++) {   // the ones it makes, then the ones that only come from another weapon
            u32 r = k < n ? GF(0x6F9658u, (u32)g_sm, c, k) : 0, id = k < n ? r ? rv(r, 0x18, 0) : 0 : k - n; if (!id || id > 8191 || in[id >> 3] >> (id & 7) & 1 || !gear_name(5, id)[0] || !gear(c, id)) continue;
            Wpn *w = &g_w3[g_wn]; memset(w, 0, sizeof *w); in[id >> 3] |= 1u << (id & 7); w->id = (u16)id; w->own = owned(c, id); w->unl = w->own || (r && !(GF(0x6FA928u, (u32)g_sm, r, k, 0, 1) & 0x10));
            for (u32 i = 0; r && i < 5; i++) { u32 m = rv(r, 0x20, i); if (m && m < g_itn) { w->m[i] = (u16)m; tadd(&g_wt3[g_wn], g_itok[m], 1); } }
            const char *s = gear_name(5, id); for (;;) { u32 l, h = word(&s, &l); if (!l) break; if (l >= 4) tadd(&g_wt3[g_wn], tok(h, 0), 4); } g_wn++;
        }
        g_tmo = g_tmo; return;
    }
    if (g_tms == 4) {   // the weapon of each set
        u32 n = 0; for (; n < 24 && g_tmp < g_bn; n++, g_tmp++) { if (!g_bx[g_tmp].name[0]) continue; float b = 0.25f; u32 w = 0xFFFF; for (u32 i = 0; i < g_wn; i++) { float a = alike(&g_bt[g_tmp], &g_wt3[i]); if (a > b) { b = a; w = i; } } if (w != 0xFFFF) { g_bx[g_tmp].wpn = (u16)w; g_w3[w].used = 1; } }
        if (g_tmp < g_bn) return;
        for (u32 i = 0; i < g_wn && g_bn < TB; i++) if (!g_w3[i].used) { Box *x = &g_bx[g_bn]; memset(x, 0, sizeof *x); for (u32 k = 0; k < 5; k++) x->row[k] = 0xFFFF; x->wpn = (u16)i; box_name(g_bn++, 0, 0); }
        for (u32 b = 0; b < g_bn; b++) if (g_bx[b].wpn != 0xFFFF) { g_bx[b].has |= 32; if (g_w3[g_bx[b].wpn].unl) g_bx[b].unl |= 32; }
        rows_own(); filter(); g_tms = 5; g_tref++; u32 u = 0, o = 0, wb = 0; for (u32 b = 0; b < g_bn; b++) { u += g_bx[b].unl != 0; o += g_bx[b].own != 0; wb += g_bx[b].wpn != 0xFFFF; } forge_log(1, "[zonepaint] %u boxes, %u unlocked, %u with something owned, %u with a weapon (%u weapons)", g_bn, u, o, wb, g_wn);
    }
}
#include "monicon.h"
static void tm_close(void) {
    iv_close();
    u32 ld = got(0x18571E8u); for (u32 i = 0; i < 2; i++) { if (g_tmh[i] && ld) GF(0x152F6Cu, ld, g_tmh[i], g_tmo); g_tmh[i] = 0; } g_tmo = 0; g_tms = 0; g_typing = 0; g_nt = "Name"; sheets_drop();
}
static void tm_open(u32 pl) { cust_open(pl); g_vz = g_vzw = 1.05f; g_open = 4; g_view = 0; g_tms = 0; g_itn = 0; }

// ---- the page
static void icon(float x, float y, float s, u32 col, u32 row_, u32 c) { float u = (float)(col * 48) / 512, v = (float)row_ / 1024; sprite(0, x, y, s, u, v, u + 48.0f / 512, v + 48.0f / 1024, c); }   // a square of the game's own icon sheet, 512 x 1024
static void part_icon(float x, float y, float s, u32 p, u32 cl, u32 c) {   // 0-4 armor, 5 the weapon, 6 the whole set
    static const u8 A[7] = {0, 1, 3, 2, 4, 0, 9}, WX[15] = {5, 7, 9, 1, 5, 0, 3, 6, 7, 2, 6, 8, 0, 8, 9}, WY[15] = {0, 0, 0, 1, 1, 0, 1, 0, 1, 1, 1, 0, 1, 1, 1};
    if (p == 5) icon(x, y, s, WX[cl], WY[cl] ? 704 : 656, c); else icon(x, y, s, A[p], 752, c);
}
static void put(Look *l, u32 p, u32 id, u32 sex) { l->id = (u16)id; l->sex = (u8)sex; l->on = 1; l->nh = nhash(gear_name(p, id)); g_lsave = 60; g_tref++; g_vd |= 1u << p; g_vs = 0; }
static u32 row_of(u32 p, u32 id) {   // the recipe line a piece is from
    static u32 k_[5], r_[5]; if (k_[p] == (g_bn << 16 | id) && r_[p]) return r_[p] - 1; u32 n = ok(g_sm[0x1F04 / 4 + p]) ? U32(g_sm[0x1F04 / 4 + p], 0x64) : 0;
    for (u32 k = 0; k < n; k++) { u32 r = pc(p, k); for (u32 v = 0; r && v < 4; v++) if (rv(r, 0x18, v) == id) { k_[p] = g_bn << 16 | id; r_[p] = k + 1; return k; } } return 0xFFFF;
}
static char *add_s(char *o, char *e, const char *s) { while (*s && o < e) *o++ = *s++; *o = 0; return o; }
static void looks_show(void) { g_vd = 0x3F; g_vs = 0; g_tref++; g_lsave = 60; }   // the target set changed: the figure in the viewer
static void icon_bit(MuiTexRef r, float x, float y, float h, u32 col, u32 row_, float a, float b, float t, float d, float ua, float ub) {   // dots a..b, t..d of an icon whose corner is at x, y; the picture comes from its columns ua..ub
    float k = h / 48, u0 = ((float)(col * 48) + ua) / 512, u1 = ((float)(col * 48) + ub) / 512, v0 = ((float)row_ + t) / 1024, v1 = ((float)row_ + d) / 1024, x0 = MX(x + a * k), x1 = MX(x + b * k), y0 = MY(y + t * k), y1 = MY(y + d * k);
    ImDrawList_PushTexture(g_mui_dl, r); ImDrawList_PrimReserve(g_mui_dl, 6, 4); ImDrawList_PrimQuadUV(g_mui_dl, (V2){x0, y0}, (V2){x1, y0}, (V2){x1, y1}, (V2){x0, y1}, (V2){u0, v0}, (V2){u1, v0}, (V2){u1, v1}, (V2){u0, v1}, 0xFFFFFFFFu); ImDrawList_PopTexture(g_mui_dl);
}
static void tab_icon(float cx, float y, float h, int shield) {   // the sword of the Sword & Shield icon, the shield of the Gunlance icon
    MuiTexRef r = {0, 0, sheet(0)}; if (!r.id) return; float k = h / 48;
    if (!shield) { float x = cx - 11 * k; icon_bit(r, x, y, h, 7, 656, 0.5f, 21.5f, 0, 48, 0.5f, 21.5f); icon_bit(r, x, y, h, 7, 656, 14, 16.5f, 31.5f, 36.5f, 5, 6); return; }   // (an HD icon pack has a black line across the guard: covered with a piece of the guard itself, the same in the game's own icon)
    float x = cx - 33 * k; icon_bit(r, x, y, h, 2, 704, 20.25f, 47, 0, 20, 20.25f, 47); icon_bit(r, x, y, h, 2, 704, 22.25f, 47, 20, 22, 22.25f, 47); icon_bit(r, x, y, h, 2, 704, 24, 47, 22, 48, 24, 47);   // (in steps along the gunlance beside it)
}
static void see_piece(u32 p, u32 k, u32 id, u32 gun) {   // the item viewers: the male and the female version side by side; a weapon alone
    if (p == 5) { iv_want(0, 5, id, 0, gear_name(5, id)); iv_want(1, 5, 0, 0, ""); return; }
    for (u32 s = 0; s < 2; s++) { u32 d = k == 0xFFFF ? id : pick_id(p, k, s, gun), o = d ? gear(p + 1, d) : 0, m = o ? vc_(o, 0x30) & 0xFFFF : 0, y = m && (fits(p, d, s, gun) & 2) && has_file(s, m, p); iv_want(s, p, y ? d : 0, s, y ? gear_name(p, d) : s ? "No female version" : "No male version"); }
}
static void tm_page(u32 pl) {
    const MuiInput *in = keys(); float tx, ty; pointer(in, &tx, &ty); (void)ty; if (!g_holdb) g_drag = 0; u32 in_ = U32(pl, 0x13C4), cl = wclass(pl), sex = real_sex(pl), gun = (u32)is_gun(cl);
    if (!ok(in_) || pl != g_cpl) { cust_end(0); tm_close(); page_close(); return; }
    vw_turn(in, tx); vw_frame(mui_r(20, 24, 442, 444), 0);
    if (g_typing) { g_nt = "Search: monster, item or gear"; int r = name_page(in, g_find, 20); if (r & 2) { g_typing = 0; g_nt = "Name"; g_tpg = 0; if (g_tms == 5) filter(); } pointer_draw(0xFFFFFFFFu); return; }
    int ready = g_tms == 5 && g_cs3 >= 0; static const char *const PNM[6] = {"Head", "Chest", "Arms", "Waist", "Legs", "Weapon"}; char num[40], *o; const u32 GRAY = GC(104, 98, 96, 255), DARK = GC(58, 54, 53, 255);
    if (ready) mons_read();
#ifdef ZP_TEST
    { static u32 k; for (u32 i = 0; ready && i < 40 && k < g_bn; i++, k++) g_bx[k].pic = (u16)set_pic(k); }
#endif
    // the sets
    g_window(mui_r(474, 24, 482, 652), "Transmog"); float k_ = key(484, 78, 22, MUI_BTN_WEST);
    if (button(mui_r(492 + k_, 74, g_find[0] ? 172 : 232, 30), g_find[0] ? g_find : "Search monster, item or gear", g_find[0] != 0, "Finds sets by their name, by a monster, or by an item they are made from.") || in->pressed[MUI_BTN_WEST]) g_typing = 1;
    if (g_find[0] && button(mui_r(666 + k_, 74, 58, 30), "Clear", 0, "Shows every set again.")) { g_find[0] = 0; g_tpg = 0; if (ready) filter(); }
    static const char *const SW[3] = {"Unlocked", "All", "Owned"};
    if (row_v(mui_r(758, 74, 190, 30), "Show", SW[g_tlock], "")) { g_tlock = (g_tlock + 1) % 3; g_tpg = 0; if (ready) filter(); }
    Chr *c = ready ? &g_ch3[g_cs3] : 0; u32 pages = (g_vn + PER - 1) / PER, pics = 0; if (!pages) pages = 1;
    if (!ready) mui_text(715, 300, 16, 0xFFFFFFFFu, MUI_CENTRE, "Reading the Smithy's lists..."); else if (!g_vn) mui_text(715, 300, 16, 0xFFFFFFFFu, MUI_CENTRE, "Nothing found.");
    for (u32 q = 0; ready && q < PER && g_tpg * PER + q < g_vn; q++) {
        u32 b = g_vis[g_tpg * PER + q]; Box *x = &g_bx[b]; const float bx = 482, by = 110 + 51.5f * (float)q; g_box(bx, by, 466, 49.5f, G_LINE); g_box(bx + 2, by + 2, 462, 45.5f, GC(24, 13, 12, 255));
        if (!x->pic && pics < 3) { x->pic = (u16)set_pic(b); pics++; } if (x->pic >= 0x8000 && x->pic != 0xFFFF) ui_item(bx + 6, by + 5, 38, x->pic - 0x8000u); else if (x->pic && x->pic != 0xFFFF) ui_mon(bx + 5, by + 4, 40, x->pic - 1u);
        mui_text_fit(bx + 54, by + 3, 13, x->unl ? G_TITLE : g_mui_th->text_dim, 406, x->name); u32 sels = 0;
        for (u32 p = 0; p < 6; p++) { Look *l = p < 5 ? &c->a[1][p] : &c->w[1][cl]; if ((x->has >> p & 1) && l->on == 1 && (p == 5 ? l->id == g_w3[x->wpn].id : row_of(p, l->id) == x->row[p])) sels |= 1u << p; }
        for (u32 j = 0; j < 7; j++) {   // the whole set, its five pieces, the weapon
            u32 p = j ? j - 1 : 6; MuiRect r = mui_r(bx + 52 + 58.5f * (float)j, by + 18, 56, 28); int all = p == 6; if (all ? !(x->has & 31) : !(x->has >> p & 1)) { g_box(r.x + 24, r.y + 13, 8, 2, G_LINE); continue; }
            u32 av = x->has & x->unl & 31, can = all ? av : x->unl >> p & 1, own = all ? (x->own & 31) == (x->has & 31) : x->own >> p & 1; int h = hot(r), sel = all ? av && (sels & av) == av : sels >> p & 1;
            if (h || sel) g_box(r.x, r.y, r.w, r.h, h ? G_GOLD : G_HEAD); if (sel) { g_box(r.x, r.y, r.w, 2, G_KEY); g_box(r.x, r.y + r.h - 2, r.w, 2, G_KEY); } part_icon(r.x + 14, r.y, 28, p, cl, !can ? DARK : own ? 0xFFFFFFFFu : GRAY);
            if (h) { if (all) iv_none(); else see_piece(p, p < 5 ? x->row[p] : 0, p == 5 ? g_w3[x->wpn].id : 0, gun); }
            if (press(r, "")) {
                if (!can) g_msg = "The Smithy does not show this yet, so it cannot be tried on."; else { g_view = 0; g_msg = "";
                    if (sel) { for (u32 i = 0; i < 6; i++) if ((all && i < 5 && (sels >> i & 1)) || i == p) { Look *l = i < 5 ? &c->a[1][i] : &c->w[1][cl]; l->on = 0; } looks_show(); }
                    else if (p == 5) put(&c->w[1][cl], 5, g_w3[x->wpn].id, 0); else for (u32 i = 0; i < 5; i++) if ((all || i == p) && x->row[i] != 0xFFFF && x->unl >> i & 1) { u32 d = pick_id(i, x->row[i], sex, gun); if (d) put(&c->a[1][i], i, d, fits(i, d, sex, gun) & 2 ? sex : !sex); } }
            }
        }
    }
    o = mui_itoa(num, (int)g_tpg + 1); while (*o) o++; o = add_s(o, num + 38, " / "); mui_itoa(o, (int)pages);
    int pv = button_k(mui_r(482, 632, 150, 28), "Page back", MUI_BTN_L1, "The sets before."), nx = button_k(mui_r(798, 632, 150, 28), "Next page", MUI_BTN_R1, "The next sets."); mui_text(715, 638, 15, G_TITLE, MUI_CENTRE, num);
    if (pv || in->pressed[MUI_BTN_L1]) g_tpg = g_tpg ? g_tpg - 1 : pages - 1; if (nx || in->pressed[MUI_BTN_R1]) g_tpg = (g_tpg + 1) % pages;
    // the target set
    g_window(mui_r(970, 24, 290, 652), g_view ? "What you wear" : "Target"); static struct { char s[2][8]; u32 id, own; const char *n; } pi[6]; static u32 ref; if (ready && ref != g_tref * 2 + g_view) {
        ref = g_tref * 2 + g_view; for (u32 p = 0; p < 6; p++) { Look *l = p < 5 ? &c->a[1][p] : &c->w[1][cl], *w = p < 5 ? &c->a[0][p] : &c->w[0][cl]; Look *s = l->on == 1 && !g_view ? l : w; u32 rr = U32(in_, 0x18 + 0x2C * (p < 5 ? p + 1 : 0) + 4) >> 16; pi[p].id = s->on == 1 ? s->id : rr; pi[p].n = gear_name(p, pi[p].id); pi[p].own = s->on != 1 || (p < 5 ? own_like(p, row_of(p, s->id), s->id) : owned(7 + cl, s->id)); }
    }
    for (u32 p = 0; ready && p < 6; p++) {
        Look *l = p < 5 ? &c->a[1][p] : &c->w[1][cl], *w = p < 5 ? &c->a[0][p] : &c->w[0][cl]; float y = 74 + 62 * (float)p; int chosen = l->on == 1 && !g_view; MuiRect r = mui_r(974, y, 282, 27); int h = hot(mui_r(974, y, 282, 60));
        (void)r; g_box(974, y + 60, 282, 2, G_LINE); u32 ink = pi[p].own ? 0xFFFFFFFFu : GRAY; part_icon(978, y + 13, 34, p, cl, ink);
        mui_text_fit(1018, y + 6, 15, ink, chosen ? 208 : 234, pi[p].n && pi[p].n[0] ? pi[p].n : PNM[p]);
        if (h && pi[p].id) { u32 id = pi[p].id, g = p == 5 ? 0 : !(fits(p, id, 0, 1) & 1) ? 0 : !(fits(p, id, 0, 0) & 1) ? 1 : gun; see_piece(p, p < 5 ? row_of(p, id) : 0, id, g); }
        if (chosen) {   // a red X takes this piece off the target
            MuiRect q = mui_r(1230, y + 4, 22, 22); int hq = hot(q); if (hq) g_box(q.x, q.y, q.w, q.h, G_GOLD); const u32 red = GC(226, 44, 38, 255); for (int s = 0; s < 2; s++) { u32 c_ = s ? hq ? 0xFFFFFFFFu : red : G_BLACK; float lw = MS(s ? 3 : 6), a = q.x + 6, b_ = q.x + 16, u = q.y + 6, v = q.y + 16; be_line(MX(a), MY(u), MX(b_), MY(v), c_, lw); be_line(MX(a), MY(v), MX(b_), MY(u), c_, lw); }
            if (press(q, "")) { l->on = 0; g_msg = ""; looks_show(); continue; }
        }
        if (g_view) { mui_text(1018, y + 32, 13, g_mui_th->text_dim, MUI_LEFT, w->on == 1 ? w->sex != sex && p < 5 ? w->sex ? "A look, female version" : "A look, male version" : "A look" : "Your own gear"); continue; }
        if (!chosen) { mui_text(1018, y + 32, 13, g_mui_th->text_dim, MUI_LEFT, w->on == 1 ? "As you wear it (a look)" : "As you wear it"); continue; }
        if (p < 5) {
            u32 fg = fits(p, l->id, 0, 1) & 1, fb = fits(p, l->id, 0, 0) & 1, g = fg && !fb, k = 0xFFFF;
            if (button(mui_r(1018, y + 30, 84, 26), l->sex ? "Female" : "Male", l->sex != sex, "Male or female version of this piece alone.")) {
                k = row_of(p, l->id); u32 id = k == 0xFFFF ? l->id : pick_id(p, k, !l->sex, g); u32 ob = gear(p + 1, id), m = ob ? vc_(ob, 0x30) : 0; if (!has_file(!l->sex, m, p)) g_msg = l->sex ? "There is no male version of this piece." : "There is no female version of this piece."; else { put(l, p, id, !l->sex); g_msg = ""; } }
            if (button(mui_r(1106, y + 30, 146, 26), fg && fb ? "Both types" : g ? "Gunner" : "Blademaster", !(fg && fb) && g != gun, "Blademaster or Gunner version of this piece alone.")) {
                k = row_of(p, l->id); u32 id = k == 0xFFFF ? l->id : pick_id(p, k, l->sex, !g); if (id == l->id || !(fits(p, id, 0, !g) & 1)) g_msg = "This piece is the same for both."; else { put(l, p, id, l->sex); g_msg = ""; } }
        }
    }
    if (button_k(mui_r(982, 454, 266, 32), "Wear these looks", MUI_BTN_NORTH, "Puts the target on for good. You need one of each piece in your box, in any version. Your real gear and its skills stay.") || (ready && in->pressed[MUI_BTN_NORTH])) if (ready) {
        u32 n = 0, no = 0; for (u32 p = 0; p < 6; p++) { Look *l = p < 5 ? &c->a[1][p] : &c->w[1][cl], *w = p < 5 ? &c->a[0][p] : &c->w[0][cl]; if (l->on == 1) { if (!(p < 5 ? own_like(p, row_of(p, l->id), l->id) : owned(7 + cl, l->id))) no++; else { *w = *l; n++; } } }
        g_msg = no && n ? "Worn, except for the gray pieces: you do not own those." : no ? "You do not own the gray pieces yet." : n ? "You wear these looks now. Others online see them too, if they have this mod." : "The target is empty."; if (n) { g_lsave = 1; g_tref++; looks_changed(); }
    }
    { float k2 = key(980, 496, 22, MUI_BTN_PLUS); if (row_v(mui_r(984 + k2, 492, 272 - k2, 30), "Show", g_view ? "What you wear" : "Target", "") || in->pressed[MUI_BTN_PLUS]) { g_view = !g_view; g_vd = 0x3F; g_vs = 0; } }
    if (button(mui_r(982, 532, 266, 30), "Empty the target", 0, "Every part goes back to what you wear.") && ready) { for (u32 p = 0; p < 5; p++) c->a[1][p].on = 0; c->w[1][cl].on = 0; looks_show(); }
    if (button(mui_r(982, 566, 266, 30), "Take every look off", 0, "Your hunter shows the real gear again. The target stays.") && ready) { for (u32 p = 0; p < 5; p++) c->a[0][p].on = 0; c->w[0][cl].on = 0; g_lsave = 60; g_tref++; g_view = 1; looks_changed(); g_msg = "Your real gear shows again."; }
    if (button_k(mui_r(982, 632, 266, 32), "Close", MUI_BTN_CANCEL, "The target is kept. You leave with the looks you wear.") || in->pressed[MUI_BTN_CANCEL]) { cust_end(pl); tm_close(); if (g_lsave > 1) g_lsave = 1; page_close(); return; }
#ifdef ZP_TEST   // left on the d-pad: the item pictures of the next look of the list; right: with the cut-out rule of 0.26 or ours
    { static u32 k, id, wl, wr; if (in->dx > 0 && !wr) { g_told ^= 1; for (u32 i = 0; i < 2; i++) iv_drop(&g_iv[i]); }
      if (in->dx < 0 && !wl) { const u32 i = k++ % (sizeof TL / sizeof *TL); id = 0; for (u32 q = 1; q < 4096 && !id; q++) { u32 o = gear(TL[i].p + 1u, q); if (o && vc_(o, 0x30) == TL[i].m) id = q; } forge_log(1, "[zonepaint] TEST item %u gear %u", TL[i].m, id); }
      if (in->dy > 0) g_topen = 0; wl = in->dx < 0; wr = in->dx > 0; if (id) for (u32 i = 0; i < 2; i++) iv_want(i, 1, id, i, "TEST"); }
#endif
    iv_step(pl, cl); if (g_iv[0].want >> 20 == (1u << 11 | 5)) iv_draw(0, mui_r(20, 478, 442, 198), 0); else { iv_draw(0, mui_r(20, 478, 216, 198), "Male"); iv_draw(1, mui_r(246, 478, 216, 198), "Female"); }
    static const Hint HK[5] = {{MUI_GLYPH_RSTICK, -1, "Turn, up and down"}, {MUI_BTN_L2, MUI_BTN_R2, "Zoom"}, {MUI_BTN_R3, -1, "Reset view"}, {MUI_BTN_CONFIRM, -1, "On / off"}, {MUI_BTN_WEST, -1, "Search"}}; strip(HK, 5, 0);
    pointer_draw(0xFFFFFFFFu);
}
