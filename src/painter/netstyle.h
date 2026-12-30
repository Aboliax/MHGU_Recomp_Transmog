// The rest of a hunter's look online (0.27): painted zones with their colors and pigments, pigments and glow on skin, hair, features and clothing,
// the body's shape, added hair and faces. Same channel as netlook.h, other messages, which 0.26 passes over. Nothing big is pushed at anybody:
// each game tells what it has as eight items (0 the hunter himself, 1-7 his pieces) with a hash each, and the others ask for what they lack, eight
// small messages at a time, so a game that is busy loading is never flooded. An item is a row of blocks {u16 bytes, u8 tag, u8 0}; a tag
// that is not known is passed over. What the other game does not have (added hair, the shader module, a model of another mod) stays as the game has it.
#define NS_N 8u
#define NS_DATA 160u
#define NS_WIN 8u
#define NS_MAX 0x8000u
typedef struct { u32 magic; u8 ver, kind, slot, pad; u32 hash[NS_N]; u16 len[NS_N]; } NHave;                         // kind 2
typedef struct { u32 magic; u8 ver, kind, item, n; u32 hash, off; } NPart;                                            // kind 3 asks for n messages from off on; kind 4 has n bytes behind it
enum { T_BODY = 1, T_LIVE, T_LPIG, T_HAIR, T_FACE, T_NAME = 1, T_COL, T_PIG, T_ZONES, T_MATCH = 6 };                  // item 0; items 1-7 (match.h)
#define NS_Q 128u
static struct { u32 mem, len; u8 b[16 + NS_DATA]; } g_nq[NS_Q]; static volatile u32 g_nqw, g_nqr;                      // from the game's network thread to ours
static struct { u32 hash, at, len; } g_no[NS_N]; static u8 g_nob[0x10000] __attribute__((aligned(4))); static u32 g_non;   // ours, ready to go
static struct { u32 hash, item, off, end; } g_nsv[4];                                                                 // what is on its way to whom
static struct { u32 want[NS_N], len[NS_N], have[NS_N], item, off, win, t, bad, full, hash_, hash2, fresh; } g_ni[4]; static u8 g_nib[4][NS_MAX] __attribute__((aligned(4)));
static struct { u32 pl, hair, face, sig, fix, d; u8 h, f, c, s; } g_nd[4]; static u32 g_rhair[4], g_rface[4];
extern void aug_look_other(u32 pl, int hair, int face) __attribute__((weak));   // risehair.nro 0.5: added hair and face on another player's hunter

static void style_got(u32 m, const u8 *b, u32 len) {
    if (len < 16 || len > 16 + NS_DATA || r32(b) != NL_MAGIC || g_nqw - g_nqr >= NS_Q) return;
    u32 k = g_nqw % NS_Q; g_nq[k].mem = m; g_nq[k].len = len; cp(g_nq[k].b, b, len); __asm__ volatile("dmb ish" ::: "memory"); g_nqw++;
}
// ---- ours
static u8 *blk(u8 *o, const u8 *end, u32 tag, const void *p, u32 n) { if (!o || n > 0xFFFF || o + 4 + n > end) return 0; w16(o, n); o[2] = (u8)tag; o[3] = 0; cp(o + 4, p, n); return o + 4 + n; }
static u8 *blk_pig(u8 *o, const u8 *end, u32 tag, u32 at, const Pig *p) { u8 b[8 + sizeof p->s]; w32(b, at); w32(b + 4, p->n); cp(b + 8, (const u8 *)p->s, sizeof p->s); return blk(o, end, tag, b, sizeof b); }
static u32 slen(const char *s) { u32 n = 0; while (s[n]) n++; return n; }
static u32 item_make(u32 pl, u32 it, u8 *b, u32 cap) {   // -> bytes, 0 = nothing there
    u8 *o = b; const u8 *end = b + cap;
    if (!it) {
        u8 v[1 + 2 * BS_N]; v[0] = g_bon; for (u32 x = 0; x < 2; x++) for (u32 i = 0; i < BS_N; i++) v[1 + x * BS_N + i] = (u8)g_bv[x][i]; o = blk(o, end, T_BODY, v, sizeof v);
        if (g_cs3 >= 0) { Live *l = g_live[g_cs3]; u8 q[8]; for (u32 i = 0; i < 4; i++) { q[2 * i] = pig_on(l[i].pz) ? 0x80 : 0; q[2 * i + 1] = l[i].glow & 3; } o = blk(o, end, T_LIVE, q, 8); for (u32 i = 0; i < 4; i++) if (q[2 * i]) o = blk_pig(o, end, T_LPIG, i, &g_pig[(l[i].pz & 0x7F) - 1]); }
        int h = hair_on(pl), f = face_on(pl); if (h > 0) { const char *s = aug_hair_name(h); o = blk(o, end, T_HAIR, s, slen(s)); } if (f > 0) { const char *s = aug_face_name(f); o = blk(o, end, T_FACE, s, slen(s)); }
        return o ? (u32)(o - b) : 0;
    }
    char nm[32]; static u8 pk[NS_MAX]; for (u32 i = 0; i < 32; i++) nm[i] = 0; piece_name(pl, it < 6 ? it - 1 : it + 1, nm); if (!nm[0] || !lock()) return 0; u32 e = st_find(nm);
    if (e != ~0u) {
        u8 c[4 * NZ + NZ]; o = blk(o, end, T_NAME, nm, 32); for (u32 i = 0; i < NZ; i++) { w32(c + 4 * i, r32(g_st + e + 36 + 4 * i)); c[4 * NZ + i] = pig_on(g_st[e + EP + i]) ? 0x80 : 0; } o = blk(o, end, T_COL, c, sizeof c);
        for (u32 i = 0; i < NZ; i++) if (c[4 * NZ + i]) o = blk_pig(o, end, T_PIG, i, &g_pig[(g_st[e + EP + i] & 0x7F) - 1]);
        u32 mm = 0; for (u32 i = 0; i < NZ; i++) mm |= r32(g_st + e + EK + 12 * i); if (mm) o = blk(o, end, T_MATCH, g_st + e + EK, 12 * NZ);
        u32 n = r32(g_st + e + 32); if (n) { w32(pk, n); u32 k = rl_pack(g_st + e + EH, n, pk + 4, sizeof pk - 4); u8 *q = k ? blk(o, end, T_ZONES, pk, k + 4) : 0; if (q) o = q; else { static u32 said; if (!said++) forge_log(2, "[zonepaint] the zones of %s are too many to send, only its colors go", nm); } }
    }
    unlock(); return o ? (u32)(o - b) : 0;
}
static int own_calm(u32 pl) { for (u32 s = 7; s < 9; s++) { u32 p = U32(pl, PARTS + 4 * s); if (ok(p) && U32(p, PART_BUSY) > 1) return 0; } return parts_free(pl) && !g_step && !looks_busy(); }
static int own_step(u32 pl) {   // one item every few frames; it counts once it has stayed the same for a round. 1 = something new
    static u32 t, it, was[NS_N]; static u8 b[NS_MAX]; if (++t % 5 || g_cs3 < 0 || trying() || !own_calm(pl)) return 0; it = (it + 1) % NS_N;
    u32 n = item_make(pl, it, b, sizeof b), h = n ? fnv(0x811C9DC5u ^ n, b, n) | 1 : 0; if (h != was[it]) { was[it] = h; return 0; } if (h == g_no[it].hash) return 0;
    u32 a = g_no[it].at, l = (g_no[it].len + 3) & ~3u; if (l) { for (u32 i = a; i + l < g_non; i += 4) *(u32 *)(g_nob + i) = *(u32 *)(g_nob + i + l); g_non -= l; for (u32 i = 0; i < NS_N; i++) if (g_no[i].len && g_no[i].at > a) g_no[i].at -= l; }
    if (g_non + ((n + 3) & ~3u) > sizeof g_nob) n = h = 0; g_no[it].hash = h; g_no[it].len = n; g_no[it].at = g_non; cp(g_nob + g_non, b, n); g_non += (n + 3) & ~3u; return 1;
}
static void ns_send(const void *p, u32 n, u32 to) { if (g_ses) GF(0xB2BF40u, g_ses, (u32)p, n, to, 0x90, NL_CH); }
static void serve(void) {   // to each who asked one message a frame
    for (u32 m = 0; m < 4; m++) {
        if (!g_nsv[m].hash) continue; u32 i = g_nsv[m].item, off = g_nsv[m].off; if (!(g_here >> m & 1) || g_no[i].hash != g_nsv[m].hash || off >= g_nsv[m].end) { g_nsv[m].hash = 0; continue; }
        struct { NPart h; u8 d[NS_DATA]; } p; u32 n = g_no[i].len - off; if (n > NS_DATA) n = NS_DATA; p.h = (NPart){NL_MAGIC, 1, 4, (u8)i, (u8)n, g_nsv[m].hash, off}; cp(p.d, g_nob + g_no[i].at + off, n); ns_send(&p, 16 + n, m); g_nsv[m].off += n;
    }
}
// ---- theirs
static int all_calm(void) { if (g_step) return 0; for (u32 r = 0; r < 6; r++) { u32 pl = row_pl(r); for (u32 s = 0; pl && s < 9; s++) { u32 p = U32(pl, PARTS + 4 * s); if (ok(p) && U32(p, PART_BUSY) > 1) return 0; } } return 1; }
static int pig_in(const u8 *d, u32 n, Pig *p, u32 max) { if (n != 8 + sizeof p->s || r32(d) >= max) return -1; Pig q; memset(&q, 0, sizeof q); q.n = r32(d + 4); cp((u8 *)q.s, d + 8, sizeof q.s); if (!q.n || !pig_ok(&q)) return -1; cpw(&p[r32(d)], &q, sizeof q); return (int)r32(d); }
static int by_name(const u8 *d, u32 n, int face) {   // an added style's number here, 0 = not here
    if (face ? !face_n() : !hair_n()) return 0; int g, k, c = face ? 4096 : aug_hair_count();
    for (int i = 1; i <= c; i++) { if (face && !aug_face_find(i, &g, &k)) break; const char *s = face ? aug_face_name(i) : aug_hair_name(i); u32 j = 0; while (j < n && s[j] && (u8)s[j] == d[j]) j++; if (j == n && !s[j]) return i; }
    return 0;
}
static void him_put(u32 m, const u8 *b, u32 n) {
    int v[2][BS_N]; Live lv[4]; static Pig lp[4]; memset(lv, 0, sizeof lv); memset(lp, 0, sizeof lp); for (u32 x = 0; x < 2; x++) for (u32 i = 0; i < BS_N; i++) v[x][i] = PRE_GU[i]; u32 h = 0, f = 0, no = 0;
    for (u32 o = 0; o + 4 <= n;) {
        u32 l = r16(b + o), t = b[o + 2]; const u8 *d = b + o + 4; if (o + 4 + l > n) break; o += 4 + l;
        if (t == T_BODY && l == 1 + 2 * BS_N && d[0]) for (u32 x = 0; x < 2; x++) for (u32 i = 0; i < BS_N; i++) { int q = d[1 + x * BS_N + i]; v[x][i] = q < B_LO[i] ? B_LO[i] : q > B_HI[i] ? B_HI[i] : q; }
        if (t == T_LIVE && l == 8) for (u32 i = 0; i < 4; i++) { lv[i].glow = d[2 * i + 1] & 3; }
        if (t == T_LPIG) { int k = pig_in(d, l, lp, 4); if (k >= 0) lv[k].pz = 0x80; }
        if (t == T_HAIR && l < 32) no += !(h = (u32)by_name(d, l, 0)); if (t == T_FACE && l < 32) no += !(f = (u32)by_name(d, l, 1));
    }
    for (u32 x = 0; x < 2; x++) { int ch = 0; for (u32 i = 0; i < BS_N; i++) { ch |= g_bv[2 + 2 * m + x][i] != v[x][i]; g_bv[2 + 2 * m + x][i] = v[x][i]; } if (ch) reshape(2 + 2 * m + x); }
    if (!nsame(g_rlive[m], lv, sizeof lv)) g_nd[m].d |= 8; cp((u8 *)g_rlive[m], (u8 *)lv, sizeof lv); cpw(g_rlpig[m], lp, sizeof lp); g_rhair[m] = h; g_rface[m] = f;
    if (n) forge_log(1, "[zonepaint] member %u: figure women %d %d %d %d %d %d men %d %d %d %d %d, hair %u face %u, %u not here", m, v[1][0], v[1][1], v[1][2], v[1][3], v[1][4], v[1][5], v[0][1], v[0][2], v[0][3], v[0][4], v[0][5], h, f, no);
}
static int piece_put(u32 m, u32 k, const u8 *b, u32 n) {   // (k: 0-6) 0 = try again
    static RPiece p; static u8 z[ZCAP] __attribute__((aligned(4))); u32 zn = 0; memset(&p, 0, sizeof p);
    for (u32 o = 0; o + 4 <= n;) {
        u32 l = r16(b + o), t = b[o + 2]; const u8 *d = b + o + 4; if (o + 4 + l > n) break; o += 4 + l;
        if (t == T_NAME && l == 32) { cp((u8 *)p.nm, d, 32); p.nm[31] = 0; }
        if (t == T_COL && l == 5 * NZ) for (u32 i = 0; i < NZ; i++) p.col[i] = r32(d + 4 * i) & 0x3FFFFFFFu;
        if (t == T_PIG) { int i = pig_in(d, l, p.pig, NZ); if (i >= 0) p.pz[i] = 0x80; }
        if (t == T_MATCH && l == 12 * NZ) cp((u8 *)p.mk, d, sizeof p.mk);
        if (t == T_ZONES && l > 4) { u32 w = r32(d); zn = w <= ZCAP && !(w & 3) && rl_unpack(d + 4, l - 4, z, w) == w && zon_clean(z, w, NZ) ? w : 0; }
    }
    if (!lock()) return 0; RPiece *q = &g_rp[m][k];
    if (q->n) { u32 a = q->at, l = q->n; for (u32 i = a; i + l < g_rzn[m]; i += 4) *(u32 *)(g_rz[m] + i) = *(u32 *)(g_rz[m] + i + l); g_rzn[m] -= l; for (u32 i = 0; i < NRP; i++) if (g_rp[m][i].n && g_rp[m][i].at > a) g_rp[m][i].at -= l; }
    if (g_rzn[m] + zn > RZ_MAX) zn = 0; p.at = g_rzn[m]; p.n = zn; p.sig = zsig(z, zn, WO ? rp_glow(p.col) : 0); cpw(g_rz[m] + g_rzn[m], z, zn); g_rzn[m] += zn; cpw(q, &p, sizeof p); unlock();
    if (n) forge_log(1, "[zonepaint] member %u paint on %s: %u bytes of zones", m, p.nm, zn); return 1;
}
static void style_read(void) {
    while (g_nqr != g_nqw) {
        u32 k = g_nqr % NS_Q, m = g_nq[k].mem, len = g_nq[k].len; u8 *b = g_nq[k].b;
        if (b[4] == 1 && b[5] == 2 && len == sizeof(NHave)) { NHave h; cp((u8 *)&h, b, len); for (u32 i = 0; i < NS_N; i++) { if (g_ni[m].want[i] != h.hash[i]) { g_ni[m].bad = 0; g_ni[m].fresh = 1; } g_ni[m].want[i] = h.hash[i]; g_ni[m].len[i] = h.len[i]; } }
        else if (b[4] == 1 && (b[5] == 3 || b[5] == 4) && b[6] < NS_N) {
            NPart p; cp((u8 *)&p, b, 16);
            if (p.kind == 3) { if (p.hash && g_no[p.item].hash == p.hash && p.off < g_no[p.item].len && p.n <= NS_WIN) { g_nsv[m].hash = p.hash; g_nsv[m].item = p.item; g_nsv[m].off = p.off; g_nsv[m].end = p.off + p.n * NS_DATA; } }
            else if (g_ni[m].item == p.item + 1u && !g_ni[m].full && g_ni[m].want[p.item] == p.hash && p.off == g_ni[m].off && len == 16u + p.n && p.off + p.n <= g_ni[m].len[p.item]) { cp(g_nib[m] + p.off, b + 16, p.n); g_ni[m].off += p.n; g_ni[m].t = 0; g_ni[m].bad = 0; if (g_ni[m].off == g_ni[m].len[p.item]) { g_ni[m].full = 1; g_ni[m].hash_ = p.hash; } }
        }
        __asm__ volatile("dmb ish" ::: "memory"); g_nqr++;
    }
}
static void style_in(u32 m) {   // one item after the other: ask, wait, put it in its place
    if (!(g_here >> m & 1) || m == g_me) { for (u32 i = 0; i < NS_N; i++) g_ni[m].want[i] = 0; g_ni[m].item = 0; }
    if (!g_ni[m].item) {
        for (u32 i = 0; i < NS_N; i++) if (g_ni[m].want[i] != g_ni[m].have[i]) {
            if (!g_ni[m].want[i]) { if (!i) him_put(m, 0, 0); else if (!all_calm() || !piece_put(m, i - 1, 0, 0)) return; g_ni[m].have[i] = 0; return; }
            if (!g_ni[m].len[i] || g_ni[m].len[i] > NS_MAX) continue; if (g_ni[m].bad > 4) { if (++g_ni[m].t < 600) return; g_ni[m].bad = 3; }
            g_ni[m].item = i + 1; g_ni[m].off = g_ni[m].win = g_ni[m].full = 0; g_ni[m].t = 1000; break;
        }
        if (!g_ni[m].item) return;
    }
    u32 i = g_ni[m].item - 1;
    if (g_ni[m].want[i] != (g_ni[m].full ? g_ni[m].hash_ : g_ni[m].hash2)) { if (g_ni[m].full || g_ni[m].hash2) { g_ni[m].item = 0; g_ni[m].hash2 = 0; return; } g_ni[m].hash2 = g_ni[m].want[i]; }   // (changed on the way)
    if (g_ni[m].full) { if (!i) him_put(m, g_nib[m], g_ni[m].len[0]); else if (!all_calm() || !piece_put(m, i - 1, g_nib[m], g_ni[m].len[i])) return; g_ni[m].have[i] = g_ni[m].hash_; g_ni[m].item = 0; g_ni[m].hash2 = 0; return; }
    if (g_ni[m].off < g_ni[m].win && ++g_ni[m].t < 180) return; if (g_ni[m].off < g_ni[m].win && ++g_ni[m].bad > 4) { g_ni[m].item = 0; g_ni[m].hash2 = 0; g_ni[m].t = 0; return; }
    NPart p = {NL_MAGIC, 1, 3, (u8)i, NS_WIN, g_ni[m].want[i], g_ni[m].off}; ns_send(&p, sizeof p, m); g_ni[m].win = g_ni[m].off + NS_WIN * NS_DATA; if (g_ni[m].win > g_ni[m].len[i]) g_ni[m].win = g_ni[m].len[i]; g_ni[m].t = 0;
}
static void him_dress(u32 m, u32 pl) {   // hair, face, clothing and colors of another player as his data and his added ones say (the game itself only looks at the next loading screen)
    u32 in_ = U32(pl, 0x13C4), c = 0x811C9DC5u; if (!ok(in_)) return; u8 h = U8(in_, C_HAIR), f = U8(in_, C_FACE), l = U8(in_, C_CLOTH), s = U8(in_, C_SEX); for (u32 i = 0; i < 9; i++) c = (c ^ U32(in_, C_COL + 4 * i)) * 0x01000193u; c = (c ^ U8(in_, C_EYES) ^ (u32)U8(in_, C_FEAT) << 8) * 0x01000193u;
    if (aug_look_other) aug_look_other(pl, (int)g_rhair[m], (int)g_rface[m]);
    if (g_nd[m].pl != pl) { g_nd[m].pl = pl; g_nd[m].hair = g_nd[m].face = 0; g_nd[m].h = h; g_nd[m].f = f; g_nd[m].c = l; g_nd[m].s = s; g_nd[m].sig = c; g_nd[m].fix = 0; for (u32 i = 0; i < NRP; i++) g_rp[m][i].tried = 0; }
    if (h != g_nd[m].h || g_rhair[m] != g_nd[m].hair) g_nd[m].d |= 1; if (f != g_nd[m].f || g_rface[m] != g_nd[m].face) g_nd[m].d |= 2; if (l != g_nd[m].c) g_nd[m].d |= 4; if (s != g_nd[m].s) g_nd[m].d |= 7; if (c != g_nd[m].sig) g_nd[m].d |= 8;
    g_nd[m].h = h; g_nd[m].f = f; g_nd[m].c = l; g_nd[m].s = s; g_nd[m].sig = c; g_nd[m].hair = g_rhair[m]; g_nd[m].face = g_rface[m];
    if (g_step || !parts_free(pl)) return;
    if (g_nd[m].d & 8) { g_nd[m].d &= ~8u; g_nd[m].fix = 24; }
    if (g_nd[m].d & 1) { if (GF(OFF_REQ, pl, 5, h) & 1) g_nd[m].d &= ~1u; g_nd[m].fix = 48; return; }
    if (g_nd[m].d & 2) { if (GF(OFF_REQ, pl, 6, f) & 1) g_nd[m].d &= ~2u; g_nd[m].fix = 48; return; }
    if (g_nd[m].d & 4) { U32(pl, N_EQUIP) |= 0x3E; g_nd[m].d &= ~4u; g_nd[m].fix = 48; return; }
    if (g_nd[m].fix && !(--g_nd[m].fix % 12)) { GF(0x2886E4u, pl); GF(0x289AE0u, pl); }
}
static void him_paint(u32 m, u32 pl) {   // his pieces that were read without his zones: once more, all of them together when nothing new has come for a moment
    static u32 calm[4]; u32 in_ = 0; for (u32 i = 1; i < NS_N; i++) if (g_ni[m].want[i] != g_ni[m].have[i] && g_ni[m].bad < 3) in_ = 1; if (in_ || g_ni[m].fresh) { g_ni[m].fresh = 0; calm[m] = 0; return; }
    if (g_step || g_open || g_vw || g_rem[m].lkd || g_rem[m].lkw || !all_calm()) return; if (++calm[m] < 60) return; char nm[32]; u32 k = 0;
    for (u32 s = 0; s < 9; s++) {
        if (!paints(s)) continue; piece_name(pl, s, nm); RPiece *p = rp_find(m, nm); if (!p || !p->n || p->tried) continue;
        u32 a = 0; while (a < NAP && !streq(g_ap[a].nm, nm)) a++; if (a < NAP && g_ap[a].sig[m + 1] == p->sig) continue;
        p->tried = 1; k |= 1u << s;
    }
    if (k) { forge_log(1, "[zonepaint] member %u: pieces %X once more, with its zones", m, k); reload_mask(pl, k); }
}
static void style_step(u32 pl) {   // every frame, after net_step
    static u32 seen, t; if (!g_ses || g_noff) { seen = 0; for (u32 m = 0; m < 4; m++) g_nsv[m].hash = 0; } style_read();
    u32 oth = g_ses ? g_here & ~(1u << g_me) : 0;
    if (pl && oth) {
        int nw = own_step(pl); if (t) t--; if (nw || oth & ~seen || !t) { NHave h; memset(&h, 0, sizeof h); h.magic = NL_MAGIC; h.ver = 1; h.kind = 2; for (u32 i = 0; i < NS_N; i++) { h.hash[i] = g_no[i].hash; h.len[i] = (u16)g_no[i].len; } ns_send(&h, sizeof h, 0xC0); t = 600; }
        seen = oth; serve();
    }
    for (u32 m = 0; m < 4; m++) { style_in(m); u32 o = pl ? rem_pl(m) : 0; if (o) { him_dress(m, o); him_paint(m, o); } else g_nd[m].pl = 0; }
}
