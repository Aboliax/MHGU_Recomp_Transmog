// The painted pieces of the other hunters in the hub (they come in through netstyle.h), beside the own ones in g_st. In memory only.
// Read by the loader threads under lock(); changed only while no piece is loading, so a model and its material file see the same lists.
#include "zmerge.h"
typedef struct { u32 key, rest, lim; } MKey;   // key: 0xRRGGBB as in the picture, K_ (match.h); rest: the others' color, C_SET, C_WHITE, C_KEEP; lim: how near, color | light << 8 | soft << 16, each 0-127 (soft 0-63)
#define NRP 7u          // pieces a hunter: five of armor, the two halves of a weapon
#define RZ_MAX 0x14000u // room for one hunter's zone lists
typedef struct { char nm[32]; u32 col[NZ]; u8 pz[NZ], tried; Pig pig[NZ]; MKey mk[NZ]; u32 at, n, sig; } RPiece;   // pz 0x80: this zone has the pigment beside it; at, n: its list in g_rz; sig: of what is split
static RPiece g_rp[4][NRP]; static u8 g_rz[4][RZ_MAX] __attribute__((aligned(4))); static u32 g_rzn[4];
static u32 fnv(u32 h, const u8 *p, u32 n) { while (n--) h = (h ^ *p++) * 0x01000193u; return h; }
static u32 zsig(const u8 *l, u32 n, u32 glow) { if (!n) return 0; u32 h = fnv(0x811C9DC5u ^ glow, l, n); return h ? h : 1; }
static RPiece *rp_find(u32 m, const char *nm) { if (m < 4 && nm[0]) for (u32 i = 0; i < NRP; i++) if (g_rp[m][i].nm[0] && streq(g_rp[m][i].nm, nm)) return &g_rp[m][i]; return 0; }
static u32 rp_glow(const u32 *c) { u32 m = 0; for (u32 i = 1; i < NZ; i++) if (c[i] >> 28 & 3) m |= 1u << i; return m; }   // (without the shader module it stays dark, but the split is the same)
static int rp_any(const char *nm) { for (u32 m = 0; m < 4; m++) { RPiece *r = rp_find(m, nm); if (r && r->n) return 1; } return 0; }
// (under lock()) the zone list a model is split by, for everybody who has painted it: the own one first, then as many of the others as go in
static u32 zones_of(const char *nm, const u8 *own, u32 on, u32 og, u8 *o, u32 cap, u32 *glow, u8 cm[NCOMB][NOWN], u32 sig[NOWN]) {
    const u8 *l[NOWN]; u32 n[NOWN], who[NOWN], g[NOWN], k = 0, r = 0; for (u32 i = 0; i < NOWN; i++) sig[i] = 0; *glow = 0;
    if (on) { l[0] = own; n[0] = on; who[0] = 0; g[0] = og; k = 1; if (on > cap) return 0; cpw(o, own, on); r = on; memset(cm, 0, NCOMB * NOWN); for (u32 z = 0; z < NZ; z++) cm[z][0] = (u8)z; *glow = og; sig[0] = zsig(own, on, og); }
    for (u32 m = 0; m < 4; m++) {
        RPiece *p = rp_find(m, nm); if (!p || !p->n) continue;
        l[k] = g_rz[m] + p->at; n[k] = p->n; who[k] = m + 1; g[k] = WO ? rp_glow(p->col) : 0;
        static u8 try_[ZCAP] __attribute__((aligned(4))); u8 c[NCOMB][NOWN]; u32 t = zmerge(l, n, who, k + 1, NZ, try_, sizeof try_ < cap ? sizeof try_ : cap, c);
        if (!t) { forge_log(2, "[zonepaint] %s: the zones of member %u don't go with the others'", nm, m); sig[m + 1] = zsig(l[k], n[k], g[k]); continue; }
        cpw(o, try_, t); cpw(cm, c, sizeof c); r = t; sig[m + 1] = zsig(l[k], n[k], g[k]); k++;
        *glow = 0; for (u32 z = 1; z < NCOMB; z++) for (u32 i = 0; i < k; i++) if (cm[z][who[i]] && g[i] >> cm[z][who[i]] & 1) *glow |= 1u << z;
    }
    return r;
}
