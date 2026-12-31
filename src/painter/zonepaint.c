// Zone Painter: a Forge plugin for MHGU Recomp (MHGU 1.4.0). Pick parts of the armor and weapon you wear with a pointer the left stick moves and
// give each its own colour. Stands alone: needs no other mod (the Whiteout engine module makes the colours clean, without it they tint).
//
// How: zones are materials of their own. rModel::vf11 0xB490CC and rMaterial::vf11 0xB4570C (res, stream) read a model and its
// materials; the hook reads the file through the game's stream, adds the zones (split.h) and hands the game a stream over the result.
// So only the player's own zone lists are kept (save folder, zonepaint.bin), never a model. Every armor model read is also remembered
// for the painter's picture of it (mesh.h). Colours: material parameter 0x214 after the game's own paint, whiteout by 0x16D x.
#include "mesh.h"
#define MUI_BLOCK_RSTICK
#define MUI_PROMPT_MAX 12
#define MUI_OWN_TEXT
#include "../mhui/mhui.c"
typedef MuiV2 V2;
#define EXPORT __attribute__((visibility("default")))
extern void *forge_singleton_getInstanceByName(const char *name);
extern u8 forge_fs_mountSaveData(void);
extern void forge_fs_unmountSaveData(void);
extern const char *forge_fs_getSaveDataMountPoint(void);
extern u32 _ZN2nn2fs11GetFileSizeEPxNS0_10FileHandleE(long long *size, u32 handle);
extern u32 _ZN2nn2fs10CreateFileEPKcx(const char *path, long long size);
extern u32 _ZN2nn2fs11SetFileSizeENS0_10FileHandleEx(u32 handle, long long size);
extern u32 _ZN2nn2fs9WriteFileENS0_10FileHandleExPKvjRKNS0_11WriteOptionE(u32 handle, long long offset, const void *buf, u32 size, const int *option);
extern u8 forge_graphics_isMenuOpen(void);
extern u8 forge_input_getMouse(float *x, float *y, u32 *buttons);
extern u8 forge_input_getKeyPressed(char *out, u32 size);
extern void igGetFontTexUvWhitePixel(V2 *out);
extern void ImDrawList_PrimReserve(void *dl, int idx, int vtx);
extern void ImDrawList_PrimVtx(void *dl, V2 pos, V2 uv, u32 col);
extern void ImDrawList_PrimQuadUV(void *dl, V2 a, V2 b, V2 c, V2 d, V2 ua, V2 ub, V2 uc, V2 ud, u32 col);
extern void ImDrawList_AddRectFilledMultiColor(void *dl, V2 a, V2 b, u32 ul, u32 ur, u32 br, u32 bl);
extern void ImDrawList_PushTexture(void *dl, MuiTexRef t);
extern void ImDrawList_PopTexture(void *dl);
extern unsigned long long forge_graphics_registerTexture(u32 tex, u32 view);
extern void forge_graphics_unregisterTexture(unsigned long long id);
#define VERSION "0.29.1"
#define U32(p, o) (*(volatile u32 *)((p) + (o)))
#define U8(p, o) (*(volatile u8 *)((p) + (o)))
#define F32(p, o) (*(volatile float *)((p) + (o)))
#define OFF_MOD 0xB490CCu
#define OFF_MRL 0xB4570Cu
#define OFF_REQ 0x2899FCu    // (hunter, slot, model): 1 asked, 0 busy
#define OFF_PAINT 0x28799Cu  // (hunter, slot): the game colours a loaded part, every frame
#define OFF_LITE 0x283BB8u   // the same for the light hunter
#define PARTS 0x2384u
#define PART_BUSY 0x1378u
#define PART_LOADED 0x1380u
void *memcpy(void *d, const void *s, u32 n) { u8 *a = d; const u8 *b = s; while (n--) *(volatile u8 *)a++ = *b++; return d; }
void *memset(void *d, int c, u32 n) { u8 *a = d; while (n--) *(volatile u8 *)a++ = (u8)c; return d; }
static void cpw(void *d, const void *s, u32 n) { u32 *a = d; const u32 *b = s; for (n = (n + 3) / 4; n--;) *a++ = *b++; }   // both 4-aligned
static u32 T;
static int ok(u32 a) { return a >= 0x03000000u && a < 0xFFFF0000u && !(a & 3); }
static int streq(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }

#include "gameui.h"
#include "pigment.h"

// ---- what the loader threads and the menu share, under one lock (held for a copy only)
static volatile u32 g_lk;
static int lock(void) { for (u32 i = 0; i < 4000000; i++) if (!__atomic_exchange_n(&g_lk, 1u, __ATOMIC_ACQUIRE)) return 1; return 0; }
static void unlock(void) { __atomic_store_n(&g_lk, 0u, __ATOMIC_RELEASE); }
// zone lists: char name[32] (e.g. m_wst666), u32 size, u32 colour[NZ] (zone 0 = the rest; bit 24 on, bit 25 whiteout, bit 26 chosen), u8 pigment[NZ] padded to 12, MKey[NZ] (match.h), the list (split.h; size 0: colours only)
#define EP (36u + 4 * NZ)   // name, size, colors, then a pigment byte a zone (pigment.h)
#define EK (EP + 12u)       // what a zone matches: 12 bytes a zone
#define EH (EK + 12 * NZ)
#define C_SET 0x1000000u
#define C_WHITE 0x2000000u
extern volatile u32 mhgu_whiteout;   // (below) without the shader module whiteout, invert and glow count as off everywhere; the zones keep their switches
#define WO (mhgu_whiteout != 0)
#define WHITE(c) (WO && ((c) & (C_SET | C_WHITE)) == (C_SET | C_WHITE))
#define C_INV 0x8000000u    // whiteout with light and dark swapped (only counts with C_WHITE)
#define INV(c) (WHITE(c) && ((c) & C_INV))
#define C_KEEP 0x4000000u   // a colour was chosen (it stays when it is switched off)
#define C_GLOW 0x30000000u   // the zone gives off light: 1 soft, 2 medium, 3 strong (split.h draws it a second time)
#define GLOW(c) ((c) >> 28 & 3)
#define ZCAP 0x12000u   // (a byte a triangle, and the names)
static u8 g_st[1 << 20] __attribute__((aligned(4))); static u32 g_stn;
static u32 st_find(const char *nm) {
    for (u32 o = 0; o + EH <= g_stn; o += EH + r32(g_st + o + 32)) if (streq((const char *)g_st + o, nm)) return o;
    return ~0u;
}
// the models read lately, as the game has them
#define CMAX 0x40000u
#define CBIG 0x180000u   // the largest piece of armor brought over from a newer game has 1.4 MB
#define NC 14u
#define NCB 6u
static u8 g_cd[NC][CMAX] __attribute__((aligned(8)));
static struct { char nm[32]; u32 n, age; u8 *d; } g_c[NC + NCB]; static u32 g_age;
// how each model was last split: which zone each added material is
#define NAP 128u
static struct { char nm[32]; u32 nadd; u8 z[64], cm[32][5]; u32 sig[5]; } g_ap[NAP];   // cm: which zone a number of the split is for whom (zmerge.h: 0 the own hunter, 1 + n the others); sig: whose zones are in it

// ---- a stream over memory, with the calls the two loaders make
typedef struct Mem { const u32 *vt; const u8 *p; u32 n, at; } Mem;
static u32 st_tell(Mem *m) { return m->at; }
static u32 st_read(Mem *m, u8 *o, u32 n) { if (n > m->n - m->at) n = m->n - m->at; cp(o, m->p + m->at, n); m->at += n; return n; }
static u32 st_len(Mem *m) { return m->n; }
static u32 st_seek(Mem *m, int by, u32 from) { int a = (from == 0 ? 0 : from == 1 ? (int)m->at : (int)m->n) + by; m->at = a < 0 ? 0 : (u32)a > m->n ? m->n : (u32)a; return m->at; }
static u32 st_other(void) { static u32 n; if (n++ < 8) forge_log(2, "[zonepaint] the game used a stream call we don't have"); return 0; }
static u32 g_vt[40];
#define NW 4u
#define NWB 2u
static struct { u8 in[CMAX], out[CMAX * 2]; } g_wd[NW] __attribute__((aligned(16)));
typedef struct { u8 *in, *out; u32 cap, busy; u8 zon[ZCAP]; } Work;   // cap: of out
static Work g_w[NW + NWB] __attribute__((aligned(16)));
// Large pieces need 29 MB more. It is taken from the game's heap when the painter first meets one, so a game without added gear never
// gives it up, and the plugin stays small enough for the port's plugin space.
static u8 *g_big, *g_btest, *g_borg, *g_bun, *g_bmesh; static float *g_bdep;
#define DW 512   // a coarse picture of the view, to leave out what is behind something and to put the rest in layers; half as fine while it turns
#define DH 448
static void *g_o[2]; static volatile u32 g_reads; static u32 g_open;
#define UNDO 24
static int big_room(void) {   // under lock()
    static u32 tried; if (g_big || tried) return g_big != 0;
    tried = 1; u32 n = NWB * CBIG * 3 + NCB * CBIG + CBIG * 3 + MESH_BIG + UNDO * PM_TB + DW * DH * 8 + 16;
    u8 *p = (u8 *)((u32 (*)(u32))(T + 0x7AF3A0u))(n);
    forge_log(p ? 1 : 2, "[zonepaint] %u KB for large pieces: %s", n >> 10, p ? "taken" : "the game has no room"); if (!p) return 0;
    g_big = p;
    for (u32 i = 0; i < NWB; i++) { g_w[NW + i].in = p; g_w[NW + i].out = p + CBIG; g_w[NW + i].cap = CBIG * 2; p += CBIG * 3; }
    for (u32 i = 0; i < NCB; i++) { g_c[NC + i].d = p; p += CBIG; }
    g_borg = p; p += CBIG; g_btest = p; p += CBIG * 2; g_bun = p; p += UNDO * PM_TB; g_bdep = (float *)p; p += DW * DH * 8; g_bmesh = p;
    return 1;
}
// the resource's path is a string inside its head: player\mod\<m|f>\plNNN\<name>, weapon\<wNN|bug>\<set>\<name> (kept as wNN_<name>:
// four classes have an sld001)
static int res_name(u32 r, char *out) {
    for (u32 o = 4; o < 0x20; o++) {
        const char *s = (const char *)(r + o), *w = "player\\mod\\", *g = "weapon\\"; u32 k = 0, n = 0; while (w[k] && s[k] == w[k]) k++;
        int arm = !w[k] && (s[11] == 'm' || s[11] == 'f') && s[12] == '\\'; for (k = 0; g[k] && s[k] == g[k];) k++;
        if (!arm && (g[k] || s[10] != '\\')) continue;
        if (!arm) { while (n < 3) { out[n] = s[7 + n]; n++; } out[n++] = '_'; }
        const char *b = s; for (; *s; s++) if (*s == '\\') b = s + 1;
        if (n + (u32)(s - b) > 31) return 0;
        while (b < s) out[n++] = *b++; out[n] = 0; return 1;
    }
    out[0] = 0; return 0;
}
static u32 cut_out(const char *s) { return s[0] && s[1] && s[2] && s[3] == 'A'; }
// The game leaves out a cut-out material's pixels below this alpha. Where it is low, the alpha above it is shine (Dreadking Mail's cape: 10 of 255):
// drawn as cover the piece would be a ghost.
static u32 cut_ref(u32 mat) { return U32(mat, 0x14) >> 14 & 255; }
static u32 cut_soft(u32 mat) { return U32(mat, 0x30) != 0x62B2D186u; }   // blended into what is behind it: there the alpha is how much
#ifdef ZP_TEST
static u32 g_told, g_topen;   // the cut-out rule of 0.26; the page both sticks open, 0 the painter
#ifndef ZP_LOOKS
#define ZP_LOOKS {684, 1, 0}, {684, 1, 1}
#endif
static const struct { u16 m; u8 p, sex; } TL[] = {ZP_LOOKS};
#else
#define g_told 0
#endif
// Below 64 the alpha is mostly shine, so blending with it leaves a ghost: those get a copy of the picture cut where the game cuts it
// (matchview.h: mx_cut, iv_cut) and are drawn solid until it is there.
static int cut_solid(u32 mat) { return !g_told && !cut_soft(mat) && cut_ref(mat) < 64; }
static u32 glow_mask(const u32 *c) { u32 m = 0; if (!WO) return 0; for (u32 i = 1; i < NZ; i++) if (GLOW(c[i])) m |= 1u << i; return m; }
#ifdef ZP_TEST
#define ZP_ANY 1
#ifndef ZP_DYE
#define ZP_DYE 0
#endif
#else
#define ZP_ANY 0
#endif
#ifndef ZP_OPEN
#define ZP_OPEN 1   // test builds: the page both sticks open
#endif
#include "remote.h"
static char g_want[32]; static u32 g_wantn;   // the piece being loaded again, and how often it was read
static u32 g_mr[4096];   // the models seen loading, by address
#define MR(r) (((r) >> 4 ^ (r) >> 16) & 4095)
// The game leaves out what faces away from the camera, except on materials with the rasterizer state RSMeshCN (1 in 60 or so): their names'
// hashes, per piece, as its material file loads. The painter goes by the same rule, or linings show through the outside.
static struct { char nm[32]; u32 n, h[8]; } g_cn[128]; static u32 g_cna;
static void note_cn(const char *nm, const u8 *m, u32 len) {   // under lock()
    if (len < 32 || r32(m) != 0x004C524D) return;
    u32 k = r32(m + 8), o = r32(m + 24), b = 128; if (k > 64 || o > len || k * 60 > len - o) return;
    for (u32 i = 0; i < 128; i++) if (streq(g_cn[i].nm, nm)) b = i;
    if (b == 128) b = g_cna++ & 127;
    u32 j = 0; for (; nm[j]; j++) g_cn[b].nm[j] = nm[j]; g_cn[b].nm[j] = 0; g_cn[b].n = 0;
    for (u32 i = 0; i < k; i++) if (r32(m + o + 60 * i + 20) >> 12 == 0x92333 && g_cn[b].n < 8) g_cn[b].h[g_cn[b].n++] = r32(m + o + 60 * i + 4);
}
static u32 run(int k, u32 res, u32 stream, u32 c, u32 d) {
    u32 (*orig)(u32, u32, u32, u32) = (u32 (*)(u32, u32, u32, u32))g_o[k];
    char nm[32]; Work *w = 0; static Zon zs[NW + NWB]; u32 wi = 0, sig[NOWN] = {0}; u8 cm[NCOMB][NOWN];
    if (!ok(res) || !ok(stream) || !res_name(res, nm)) return orig(res, stream, c, d);
    if (!k) { g_mr[MR(res)] = res; if (streq(nm, g_want)) g_wantn++; }
    u32 vt = U32(stream, 0), len = ((u32 (*)(u32))U32(vt, 0x4C))(stream), n = 0, gm = 0;
    int big = len > CMAX, go = !big;
    if (big && len <= CBIG && lock()) { if (g_open || st_find(nm) != ~0u || rp_any(nm)) go = big_room(); unlock(); }   // (a large piece is only read when it is painted or being painted)
    if (!go) return orig(res, stream, c, d);
    u32 w0 = big ? NW : 0, w1 = big ? NW + NWB : NW, c0 = big ? NC : 0, c1 = big ? NC + NCB : NC;
    for (u32 t = 0; t < 2000000 && !w; t++) for (wi = w0; wi < w1; wi++) if (!g_w[wi].busy && !__atomic_exchange_n(&g_w[wi].busy, 1u, __ATOMIC_ACQUIRE)) { w = &g_w[wi]; break; }
    if (!w) { forge_log(2, "[zonepaint] %s: no room, left alone", nm); return orig(res, stream, c, d); }
    u32 got = ((u32 (*)(u32, void *, u32))U32(vt, 0x34))(stream, w->in, len), zn = 0;
    if (lock()) {
        u32 e = st_find(nm);
        if (e == ~0u || (zn = r32(g_st + e + 32)) > ZCAP) zn = 0;
        zn = zones_of(nm, g_st + e + EH, zn, zn ? glow_mask((const u32 *)(g_st + e + 36)) : 0, w->zon, ZCAP, &gm, cm, sig);
        if (k && got == len) note_cn(nm, w->in, len);
        if (!k && got == len) {   // remember the original
            u32 b = c0; for (u32 i = c0; i < c1; i++) { if (streq(g_c[i].nm, nm)) { b = i; break; } if (g_c[i].age < g_c[b].age) b = i; }
            u32 j = 0; for (; nm[j]; j++) g_c[b].nm[j] = nm[j]; g_c[b].nm[j] = 0; g_c[b].n = len; g_c[b].age = ++g_age; cpw(g_c[b].d, w->in, len);
        }
        unlock();
    }
    Zon *z = &zs[wi];
    if (got == len && zn && zon_open(z, w->zon, zn) && (z->glow = gm, 1)) n = k ? split_mrl(w->in, len, z, w->out, w->cap) : split_mod(w->in, len, z, w->out, w->cap);
    if (zn) forge_log(n ? 1 : 2, "[zonepaint] %s %s: %u bytes -> %u%s", nm, k ? "materials" : "model", len, n, n ? "" : " (the zones don't fit this file, left as it is)");
    if (!k && lock()) {
        u32 b = NAP; for (u32 i = 0; i < NAP; i++) { if (streq(g_ap[i].nm, nm)) { b = i; break; } if (b == NAP && !g_ap[i].nm[0]) b = i; } if (b == NAP && n) for (u32 i = 0; i < NAP; i++) if (!g_ap[i].nadd) { b = i; break; }
        if (b < NAP) { cpw(g_ap[b].cm, cm, sizeof cm); cpw(g_ap[b].sig, sig, sizeof sig); u32 j = 0; for (; nm[j]; j++) g_ap[b].nm[j] = nm[j]; g_ap[b].nm[j] = 0; u32 na = n ? z->nadd : 0; for (j = 0; j < na; j++) g_ap[b].z[j] = (u8)r32(z->add + 128 * j + 124); for (j = 0; n && j < z->nadd && na < 64; j++) if (zglow(z, j)) g_ap[b].z[na++] = g_ap[b].z[j] | 0x80 | (nm[0] != 'w' && cut_out((const char *)z->add + 128 * j) ? 0x40 : 0); g_ap[b].nadd = na; }
        unlock();
    }
    Mem m = {g_vt, n ? w->out : w->in, n ? n : got, 0};
    u32 r = orig(res, (u32)&m, c, d);
    __atomic_store_n(&w->busy, 0u, __ATOMIC_RELEASE);
    if (!k) g_reads++;
    return r;
}
static int body_in(u32 res, u32 sp); static void body_out(int k);
u32 mod_hook(u32 a, u32 b, u32 c, u32 d) { volatile u32 here = 0; int k = body_in(a, (u32)&here); u32 r = run(0, a, b, c, d); body_out(k); return r; }
u32 mrl_hook(u32 a, u32 b, u32 c, u32 d) { return run(1, a, b, c, d); }

// ---- the save file: "ZPT4", u32 the pad whose buttons are shown, and the lists ("ZPT3" until 0.26: no matched colors; "ZPT2" until 0.8: no pigments; "ZPT1" until 0.6: no pad, 9 colours a list)
static u32 g_loaded, g_wait, g_save; static char g_path[64]; static u32 g_pad;   // 0 automatic, 1 PlayStation, 2 Xbox, 3 Switch
EXPORT volatile u32 mhgu_whiteout;   // written by the whiteout engine module (0.6 on) once this plugin is loaded: its version; 0 = no shader
EXPORT volatile u32 mhgu_pad_type;   // written by the padtype engine module: the controller used last, numbered as g_pad; 0 = no module
static u8 g_io[sizeof g_st + 8] __attribute__((aligned(4)));
static int io_begin(const char *file) {
    if (!(forge_fs_mountSaveData() & 1)) return 0;
    char *o = g_path; for (const char *s = forge_fs_getSaveDataMountPoint(); *s;) *o++ = *s++;
    for (const char *s = file; (*o++ = *s++);) {}
    return 1;
}
#define F_ZON ":/zonepaint.bin"
#define F_PIG ":/pigments.bin"
static u32 io_read(void) {   // all of g_path into g_io
    u32 f = 0, n = 0; long long sz = 0;
    if (!_ZN2nn2fs8OpenFileEPNS0_10FileHandleEPKci(&f, g_path, 1)) {
        _ZN2nn2fs11GetFileSizeEPxNS0_10FileHandleE(&sz, f); n = sz < 4 || sz > (long long)sizeof g_io ? 0 : (u32)sz;
        if (n && _ZN2nn2fs8ReadFileENS0_10FileHandleExPvj(f, 0, g_io, n)) n = 0;
        _ZN2nn2fs9CloseFileENS0_10FileHandleE(f);
    }
    return n;
}
static u32 io_write(u32 n) {   // g_io into g_path
    u32 f = 0, e = _ZN2nn2fs8OpenFileEPNS0_10FileHandleEPKci(&f, g_path, 6); static const int flush = 1;
    if ((e & 0x3FFFFF) == 0x202) { e = _ZN2nn2fs10CreateFileEPKcx(g_path, n); if (!e) e = _ZN2nn2fs8OpenFileEPNS0_10FileHandleEPKci(&f, g_path, 6); }
    if (!e) { e = _ZN2nn2fs11SetFileSizeENS0_10FileHandleEx(f, n); if (!e) e = _ZN2nn2fs9WriteFileENS0_10FileHandleExPKvjRKNS0_11WriteOptionE(f, 0, g_io, n, &flush); _ZN2nn2fs9CloseFileENS0_10FileHandleE(f); }
    return e;
}
static void load_pig(void) {
    if (!io_begin(F_PIG)) return;
    u32 n = io_read(), c = 0; forge_fs_unmountSaveData();
    if (n == 4 + sizeof g_pig && r32(g_io) == 0x3147505A) { cpw(g_pig, g_io + 4, sizeof g_pig); for (u32 i = 0; i < NPIG; i++) { if (!pig_ok(&g_pig[i])) g_pig[i].n = 0; c += g_pig[i].n != 0; } }
    else { pig_first(); c = 1; }
    forge_log(1, "[zonepaint] %u pigments", c);
}
static void load_body(void); static void load_looks(void); static void load_live(void); static void live_forget(u32 i);
static int save_pig(void) {
    if (!io_begin(F_PIG)) return 0;
    w32(g_io, 0x3147505A); cpw(g_io + 4, g_pig, sizeof g_pig); u32 e = io_write(4 + sizeof g_pig); forge_fs_unmountSaveData();
    forge_log(e ? 2 : 1, "[zonepaint] pigments saved: %X", e); return !e;
}
static void load(void) {
    if (g_wait) { g_wait--; return; }
    if (!io_begin(F_ZON)) { g_wait = 30; return; }
    u32 n = io_read(), id = n ? r32(g_io) : 0; if (id != 0x3154505A && id != 0x3254505A && id != 0x3354505A && id != 0x3454505A) n = 0;
    forge_fs_unmountSaveData();
    int v1 = n && id == 0x3154505A; u32 o = v1 ? 4 : 8, c = 0, eh = v1 ? 72 : id == 0x3254505A ? EP : id == 0x3354505A ? EK : EH, w = 0;
    if (!lock()) return;
    if (n >= 8 && !v1) { g_pad = r32(g_io + 4); if (g_pad < 3) g_pad = g_pad ? g_pad + 1 : 0; else g_pad &= 3; }   // (0.7 kept 0 PlayStation, 1 Xbox, 2 Switch)
    while (n && o + eh <= n) {   // only whole entries
        u32 s = r32(g_io + o + 32); if ((s & 3) || s > n - o - eh || g_io[o + 31] || w + EH + s > sizeof g_st) break;
        cpw(g_st + w, g_io + o, eh); for (u32 i = eh; i < EH; i += 4) w32(g_st + w + i, 0);
        cpw(g_st + w + EH, g_io + o + eh, s); o += eh + s; w += EH + s; c++;
    }
    g_stn = w; unlock();
    load_pig(); load_body(); load_looks(); load_live(); g_loaded = 1; forge_log(1, "[zonepaint] %u pieces with zones or colours", c);
}
static int save(void) {
    if (!lock()) return 0;
    u32 n = g_stn + 8; w32(g_io, 0x3454505A); w32(g_io + 4, g_pad | 0x100); cpw(g_io + 8, g_st, g_stn); unlock();
    if (!io_begin(F_ZON)) return 0;
    u32 e = io_write(n);
    forge_fs_unmountSaveData();
    forge_log(e ? 2 : 1, "[zonepaint] saved %u bytes: %X", n, e);
    return !e;
}

#include "match.h"
#include "body.h"
// ---- the hunter
static u32 hunter(void) {
    u32 sp = (u32)forge_singleton_getInstanceByName("sPlayer"), pl = ok(sp) ? ((u32 (*)(u32))(T + 0x276278u))(sp) : 0;
    return ok(pl) && (((u32 (*)(u32))(T + 0x27BCD0u))(pl) & 1) ? pl : 0;
}
static const char *const PART[5] = {"body", "arm", "wst", "leg", "helm"};
static u32 weapon_model(u32 part) {   // the rModel a part draws: the one of its pointers that is a model we saw loading
    static u32 at; char t[32];
    for (u32 o = at ? at : 0x40; o < (at ? at + 4 : 0x400u); o += 4) {
        u32 r = U32(part, o); if (!ok(r) || g_mr[MR(r)] != r || !res_name(r, t)) continue;
        if (!at) { at = o; forge_log(1, "[zonepaint] a part keeps its model at +%X", at); }
        return r;
    }
    return 0;
}
static u32 other_sex(u32 pl, u32 slot);   // looks.h: this loaded part is the other gender's
static void piece_name(u32 pl, u32 slot, char *o) {   // the model file of a worn part, e.g. m_wst666; "" none
    u32 part = U32(pl, PARTS + 4 * slot); o[0] = 0;
    if (!ok(part)) return;
    if (slot > 6) { u32 r = weapon_model(part); if (r) res_name(r, o); return; }
    u32 m = U32(part, PART_LOADED); if (m > 0xFFF) return;
    *o++ = (((u32 (*)(u32))U32(U32(pl, 0), 0x164))(pl) != 0) ^ other_sex(pl, slot) ? 'f' : 'm'; *o++ = '_'; for (const char *s = PART[slot]; *s;) *o++ = *s++;
    if (m > 999) *o++ = (char)('0' + m / 1000); *o++ = (char)('0' + m / 100 % 10); *o++ = (char)('0' + m / 10 % 10); *o++ = (char)('0' + m % 10); *o = 0;
}
static u32 mat_at(u32 part, u32 i) { u32 c = U32(part, 0xFC), a = U32(part, 0xF8); if (i >= c || c > 256 || !ok(a)) return 0; u32 m = U32(a, 4 * i); return ok(m) ? m : 0; }
static u32 param(u32 mat, u32 tag) {   // where a material keeps a shader value
    u32 n = U32(mat, 0x94), ix = U32(mat, 0x84), tb = U32(mat, 0x34);
    if (!ok(ix) || !ok(tb) || n > 64) return 0;
    for (u32 k = 0; k < n; k++) { u32 e = tb + 12 * U32(ix, 4 * k); if (U32(e, 0) >> 20 == tag) { u32 v = U32(e, 4) & ~0xFu; return ok(v) ? v : 0; } }
    return 0;
}
#define INVX 24.0f   // what whiteout.c (0.2) reads as inverted
static const float GLOWV[4] = {0, 0.3f, 0.6f, 1.0f};
#define NROW 54u   // rows of nine slots: 0 the hunter who plays here, 9 the menu's, 18 + 9 k the one at place k of sPlayer
static u32 g_ovra[NROW][2], g_unpig;   // surfaces whose armor pigment (the game's own color, 0x16D y z w) we hold at white; hunters who get it back (a bit a row / 9)
static u32 g_wasa[NROW][2];   // materials we have coloured, by slot (the preview hunter's from 9)
static u32 g_packa[NROW][64][4]; static float g_capa[NROW][64][3];   // the surfaces that match colors: what we wrote (match.h), and the game's own pigment there
static void colour(u32 pl, u32 slot, u32 who, u32 mem) {   // mem: the other player's number, 4 = none (he only gets the light on shared surfaces put out)
    u32 part = U32(pl, PARTS + 4 * slot); char nm[32]; u32 col[NZ], nadd = 0; u8 pz[NZ]; const Pig *pg[NZ]; MKey mk[NZ]; static u8 zz_[NROW][64]; static char last_[NROW][32]; u8 (*zz)[64] = zz_ + who; char (*last)[32] = last_ + who; u32 (*g_was)[2] = g_wasa + who, (*ovr)[2] = g_ovra + who;
    if (!ok(part) || U32(part, PART_BUSY) > 1) return;
    piece_name(pl, slot, nm); if (!nm[0] || !lock()) return;
    if (!streq(nm, last[slot])) { cp((u8 *)last[slot], (u8 *)nm, 32); g_was[slot][0] = g_was[slot][1] = ovr[slot][0] = ovr[slot][1] = 0; memset(g_packa[who + slot], 0, sizeof g_packa[0]); memset(g_capa[who + slot], 0, sizeof g_capa[0]); }
    int rem = who > 9; u32 e = rem ? ~0u : st_find(nm); RPiece *rp = rem ? rp_find(mem, nm) : 0; u8 zm[32]; u32 own = rem ? mem + 1 : 0;
    for (u32 i = 0; i < NZ; i++) { col[i] = rp ? rp->col[i] : e == ~0u ? 0 : r32(g_st + e + 36 + 4 * i); pz[i] = rp ? rp->pz[i] : e == ~0u ? 0 : g_st[e + EP + i]; pg[i] = rp ? pz[i] & 0x80 ? &rp->pig[i] : 0 : pig_on(pz[i]) ? &g_pig[(pz[i] & 0x7F) - 1] : 0; }
    if (rp) cpw(mk, rp->mk, sizeof mk); else if (e != ~0u) cpw(mk, g_st + e + EK, sizeof mk); else memset(mk, 0, sizeof mk);
    if (!rem) for (u32 i = 0; i < NC + NCB; i++) if (g_c[i].n && streq(g_c[i].nm, nm)) { g_c[i].age = ++g_age; break; }   // (what is worn stays readable, however many others walk by)
    for (u32 i = 0; i < NAP; i++) if (streq(g_ap[i].nm, nm)) { nadd = g_ap[i].nadd; cp(zz[slot], g_ap[i].z, nadd); for (u32 k = 0; k < 32; k++) zm[k] = own < NOWN ? g_ap[i].cm[k][own] : 0; break; }
    unlock();
    u32 n = U32(part, 0xFC); if (n > 64 || n < nadd) return;
#ifdef ZP_TEST
    if (slot > 6 && nadd && streq(nm, "w07_ken182")) { static u32 k; if (++k % 240 == 30 && k < 1500) for (u32 i = 0; i < n; i++) { u32 m = mat_at(part, i); if (!m) continue; char b[520]; char *o = b; for (u32 j = 0; j < 48; j++) { u32 x = U32(m, 4 * j); for (int q = 28; q >= 0; q -= 4) *o++ = "0123456789ABCDEF"[x >> q & 15]; *o++ = ' '; } *o = 0; forge_log(1, "[zonepaint] TEST mat %u/%u %08X: %s", i, n, m, b);
        u32 ix = U32(m, 0x84), tb = U32(m, 0x34), c_ = U32(m, 0x94); for (u32 j = 0; j < c_ && j < 24; j++) { u32 e = tb + 12 * U32(ix, 4 * j), v = U32(e, 4) & ~0xFu; if (ok(v)) forge_log(1, "[zonepaint] TEST   %u %08X %d %d %d %d  %d %d %d %d", i, U32(e, 0), (int)(F32(v, 0) * 1000), (int)(F32(v, 4) * 1000), (int)(F32(v, 8) * 1000), (int)(F32(v, 12) * 1000), (int)(F32(v, 16) * 1000), (int)(F32(v, 20) * 1000), (int)(F32(v, 24) * 1000), (int)(F32(v, 28) * 1000)); } } }
#endif
    for (u32 i = 0; i < n; i++) {
        u32 z = i < n - nadd ? 0 : zz[slot][i - (n - nadd)], gz = z & 0xC0; z = z & 0x3F ? zm[z & 31] : 0; if (z >= NZ) z = 0; u32 c = col[z], bit = 1u << (i & 31), mat = mat_at(part, i);
        if (mat && gz) {   // the light on top: the zone's color as it is right now, whatever the surface shows
            u32 v = param(mat, 0x214), w = param(mat, 0x16D); float o[3], s = z ? GLOWV[GLOW(c)] : 0;
            if (pg[z]) pig_now(pg[z], o); else for (u32 k = 0; k < 3; k++) o[k] = (float)(c >> (16 - 8 * k) & 255) * (1.0f / 255.0f);
            if (v) for (u32 k = 0; k < 3; k++) F32(v, 4 * k) = 1.0f;
            if (w) { for (u32 k = 0; k < 3; k++) F32(w, 4 + 4 * k) = o[k] * o[k] * s;   // (squared: added light washes a pale color out)
                F32(w, 0) = gz & 0x40 ? 30.0f : 28.0f; }   // (whiteout.c 0.4: a light of its own; without it a lit second skin)
            continue;
        }
        if (!mat || (!(c & C_SET) && !(g_was[slot][i >> 5] & bit))) continue;
        u32 grp = U32(mat, 0x18) >> 22 & 0xFF, v = param(mat, 0x214), w = param(mat, 0x16D);
        if (!z && slot < 5 && (grp == 1 || grp == 2)) continue;   // (hair and skin keep the game's colour unless painted)
        if (w && z < NZ && grp != 1 && mk_on(c, &mk[z])) {   // only the pixels near the picked color: the shader does it all, the tint stays out of it
            float o[3], pc[3], *cap = g_capa[who + slot][i]; u32 *p = g_packa[who + slot][i]; if (pg[z]) pig_now(pg[z], o); else for (u32 k = 0; k < 3; k++) o[k] = (float)(c >> (16 - 8 * k) & 255) * (1.0f / 255.0f);
            if (slot < 5 && grp == 3 && !p[0] && (F32(w, 4) > 1.0f || (ovr[slot][i >> 5] & bit))) { g_unpig |= 1u << who / 9; ovr[slot][i >> 5] &= ~bit; cap[0] = cap[1] = cap[2] = 1; if (F32(w, 4) <= 1.0f) for (u32 k = 1; k < 4; k++) F32(w, 4 * k) = 1.0f; }   // (held at white until now: the game is asked for its pigment again)
            else if (!p[0] && F32(w, 4) > 1.0f) cap[0] = cap[1] = cap[2] = 1;
            if (F32(w, 4) <= 1.0f) for (u32 k = 0; k < 3; k++) cap[k] = F32(w, 4 + 4 * k);
            for (u32 k = 0; k < 3; k++) pc[k] = cap[k]; if (v) for (u32 k = 0; k < 3; k++) F32(v, 4 * k) = 1.0f;
            mk_pack(&mk[z], o, pc, tex_lin(mat), p); for (u32 k = 0; k < 4; k++) U32(w, 4 * k) = p[k]; g_was[slot][i >> 5] |= bit; continue;
        }
        if (g_packa[who + slot][i][0]) { g_packa[who + slot][i][0] = 0; if (w && F32(w, 4) > 1.0f) for (u32 k = 0; k < 3; k++) F32(w, 4 + 4 * k) = g_capa[who + slot][i][k]; }   // matching no longer: the pigment comes back
        if (v && (c & C_SET) && pg[z]) { float o[3]; pig_now(pg[z], o); for (u32 k = 0; k < 3; k++) F32(v, 4 * k) = o[k]; }
        else if (v) for (u32 k = 0; k < 3; k++) F32(v, 4 * k) = c & C_SET ? (float)(c >> (16 - 8 * k) & 255) * (1.0f / 255.0f) : 1.0f;
        if (w && grp != 1) F32(w, 0) = INV(c) ? INVX : WHITE(c) ? 16.0f : 0.0f;
        if (w && slot < 5 && grp == 3) {   // whiteout: the picked color alone. The game would multiply its armor pigment into it (red over a blue pigment: black)
            if (WHITE(c)) { for (u32 k = 1; k < 4; k++) F32(w, 4 * k) = 1.0f; ovr[slot][i >> 5] |= bit; }
            else if (ovr[slot][i >> 5] & bit) { ovr[slot][i >> 5] &= ~bit; g_unpig |= 1u << who / 9; }
        }
        if (c & C_SET) g_was[slot][i >> 5] |= bit; else g_was[slot][i >> 5] &= ~bit;
    }
}
static int paints(u32 s) { return s < 5 || s == 7 || s == 8; }
static void *g_op[2];
static u32 menu_hunter(void) {   // the one the game shows in menus: Character Select, the Smithy
    u32 sp = (u32)forge_singleton_getInstanceByName("sPlayer"), pl = ok(sp) ? U32(sp, 0x2C) : 0; if (!ok(pl) || U32(pl, 0) - T >= 0x4000000u || (((u32 (*)(u32))(T + 0x27BCD0u))(pl) & 1)) return 0;
    static u32 said; if (!said) { said = 1; forge_log(1, "[zonepaint] the menu's hunter is painted too"); }
    return pl;
}
static void live_paint(u32 pl, u32 s);
static u32 g_nsp, g_lpl; static int rem_of(u32 pl);   // netlook.h
static u32 row_pl(u32 r) { if (r < 2) return r ? menu_hunter() : hunter(); u32 p = ok(g_nsp) ? U32(g_nsp, 0x1C + 4 * (r - 2)) : 0; return ok(p) && p != g_lpl ? p : 0; }   // whose row it is
static void colour_other(u32 pl, u32 s) { for (u32 k = 0; ok(g_nsp) && k < 4; k++) if (U32(g_nsp, 0x1C + 4 * k) == pl && pl != g_lpl) { int m = rem_of(pl); colour(pl, s, 18 + 9 * k, m < 0 ? 4 : (u32)m); return; } }
static void paint_one(u32 pl, u32 s) {
    live_paint(pl, s);
    if (!paints(s) || !ok(pl)) return;
    if (((u32 (*)(u32))(T + 0x27BCD0u))(pl) & 1) colour(pl, s, 0, 0); else if (menu_hunter() == pl) colour(pl, s, 9, 0); else colour_other(pl, s);
}
static void paint_look(u32 pl, u32 s, void *orig);
void paint_hook(u32 pl, u32 s) { paint_look(pl, s, g_op[0]); paint_one(pl, s); }
void lite_hook(u32 pl, u32 s) { ((void (*)(u32, u32))g_op[1])(pl, s); paint_one(pl, s); }

// ---- load a worn piece again: another real model for a moment (an empty slot reads no file, so the old one would stay), then the
// piece. While it is off, whoever else asks for the slot (the Wardrobe puts its look back at once) gets the other model too.
static u32 wclass(u32 pl) { u32 w = U32(pl, 0x13C4); return ok(w) ? U8(w, 0x4D4) : 99; }   // the w%02d folder
// A weapon's two halves come from one file, which is only read again once nobody uses it: both go off and come back together.
#ifndef NODROP
#define NODROP 0
#endif
#ifndef WAIT
#define WAIT 6   // frames between letting go of the piece's textures and swapping it out: the pages already on their way to the screen still draw with them
#endif
#define NRL 45u
static void *g_oreq; static u32 g_rpl, g_hold, g_rmask, g_step, g_rw, g_rt, g_rn; static struct { u32 slot, model, bare, done, pl; } g_r[NRL];
// The game's request as it is without anyone's hook: a transmog mod between us and it would turn the other model back into its look.
static u32 req_plain(u32 pl, u32 slot, u32 model) {
    if (slot == 8) { u32 k = wclass(pl) - 1; if (k > 13 || !(0x3745u >> k & 1)) return 1; }
    u32 p = U32(pl, PARTS + 4 * slot); if (!p) return 1;
    if (U32(p, PART_BUSY) > 1) return 0;
    U32(p, 0x137C) = model; ((void (*)(u32, u32))(T + 0x306E98u))(p, 2); U32(pl, 0x2500) &= 0xFFFFFDFFu;
    ((void (*)(u32, u32, u32))(T + (((u32 (*)(u32))(T + 0x27B918u))(pl) ? 0x2837FCu : 0x2875C0u)))(pl, slot, model); return 1;
}
static u32 look_req(u32 pl, u32 slot, u32 model, u32 *flip); static void rem_asked(u32 pl, u32 slot, u32 model); static u32 g_pvh;   // (the figure in our viewer)
static u32 g_fnow;   // the hunter whose sex is answered the other way round just now (looks.h)
static u32 g_asked[9][3];   // what the game itself asked for last, before any transmog: the piece comes back by the same number (hunter, model; [2] the viewer's figure)
u32 req_hook(u32 a, u32 b, u32 c, u32 d) {
    if (b < 9 && ok(a) && (((u32 (*)(u32))(T + 0x27BCD0u))(a) & 1)) { g_asked[b][0] = a; g_asked[b][1] = c; }
    if (b < 9 && a == g_pvh && a) g_asked[b][2] = c;
    rem_asked(a, b, c);
    if (g_hold) for (u32 i = 0; i < g_rn; i++) if (a == g_r[i].pl && b == g_r[i].slot) return req_plain(a, b, g_r[i].bare);
    if (b > 8 || !ok(a)) return ((u32 (*)(u32, u32, u32, u32))g_oreq)(a, b, c, d);
    u32 f, m = look_req(a, b, c, &f); if (f) g_fnow = a; m = ((u32 (*)(u32, u32, u32, u32))g_oreq)(a, b, m, d); if (f) g_fnow = 0; return m;
}
static u32 g_held;   // the piece came back without being read: someone else here has the same file in use
static u32 g_nask[4][9][2];   // (netlook.h) the same for the others, by their place
static int two(u32 pl) { return wclass(pl) == 4 || wclass(pl) == 10; }
static int here(u32 pl) { if (pl == hunter()) return 1; for (u32 k = 0; ok(g_nsp) && k < 4; k++) if (pl && U32(g_nsp, 0x1C + 4 * k) == pl) return 1; return 0; }
static void reload_mask(u32 pl, u32 mask) { if (g_step || !pl || !mask) return; if (mask >> 7) mask |= 0x180; g_held = g_wantn = 0; g_want[0] = 0; u32 f = 0; while (!(mask >> f & 1)) f++; piece_name(pl, f, g_want); g_rmask = mask; g_rpl = pl; g_step = 1; g_rt = g_rw = g_rn = 0; }   // several pieces at once: the game hides a hunter while a piece loads
static void reload(u32 slot) { reload_mask(hunter(), 1u << slot); }
static int reload_take(u32 pl, u32 s0, u32 s1) {   // this hunter's part of it; 0 = something is still loading
    for (u32 s = s0; s <= s1 && g_rn < NRL; s++) {
        u32 part = U32(pl, PARTS + 4 * s), now, k = 0; if (!ok(part) || (s == 8 && !weapon_model(part))) continue;
        if (U32(part, PART_BUSY) > 1) return 0;
        now = U32(part, PART_LOADED); if (now > 0xFFF) continue; u32 *q = pl == hunter() ? g_asked[s] : 0; while (!q && k < 4) { if (g_nask[k][s][0] == pl) q = g_nask[k][s]; k++; }
        g_r[g_rn].pl = pl; g_r[g_rn].slot = s; g_r[g_rn].model = q && q[0] == pl ? q[1] : now; g_r[g_rn].done = 0; g_r[g_rn].bare = now == 1 ? (s > 6 && two(pl) ? 3 : 2) : 1; g_rn++;
    }
    return 1;
}
static void reload_step(void) {   // everybody here who wears the piece puts it off for a moment, or its file is not read again
    if (!g_step) return;
    u32 (*req)(u32, u32, u32) = (u32 (*)(u32, u32, u32))(T + OFF_REQ); g_rt++;
    if (!here(g_rpl) || g_rt > 900) { forge_log(2, "[zonepaint] loading again given up at step %u", g_step); g_step = g_hold = 0; return; }
    if (g_step == 1) {   // what is worn now
        if (g_rt < WAIT) return; g_rn = 0;
        for (u32 r = 0; r < 7; r++) {   // his first, then the others' that are the same file
            u32 pl = r ? r == 2 ? 0 : row_pl(r - 1) : g_rpl; char a[32], b[32]; if (!pl || (r && pl == g_rpl) || !U32(pl, 0x13C4)) continue;
            for (u32 s = 0; s < 9; s++) {
                if (!(g_rmask >> s & 1)) continue; if (r) { if (s > 6 && wclass(pl) != wclass(g_rpl)) continue; piece_name(g_rpl, s, a); piece_name(pl, s, b); if (!a[0] || !streq(a, b)) continue; }
                if (!reload_take(pl, s > 6 ? 7 : s, s > 6 ? 8 : s)) { g_rn = 0; return; } if (s == 7) s = 8;
            }
        }
        if (!g_rn) { g_step = 0; return; }
        g_hold = 1; g_step = 2;
    }
    for (u32 i = 0; i < g_rn; i++) if (!here(g_r[i].pl)) g_r[i--] = g_r[--g_rn];   // (left in between)
    u32 all = 1; for (u32 i = 0; i < g_rn; i++) { u32 p = U32(g_r[i].pl, PARTS + 4 * g_r[i].slot); if (!ok(p) || U32(p, PART_BUSY) > 1) all = 0; }
    if (!all) return;
    if (g_step == 2 || g_step == 4) {
        if (g_step == 4) g_hold = 0;
        for (u32 i = 0; i < g_rn; i++) if (!g_r[i].done) { if (g_step == 2 ? req_plain(g_r[i].pl, g_r[i].slot, g_r[i].bare) : req(g_r[i].pl, g_r[i].slot, g_r[i].model)) g_r[i].done = 1; else all = 0; }
        if (all) { g_step++; g_rw = 0; }
    } else if (++g_rw >= 10) { for (u32 i = 0; i < g_rn; i++) g_r[i].done = 0; if (g_step == 3) g_step = 4; else { g_step = 0; g_held = g_want[0] && !g_wantn; if (g_held) forge_log(1, "[zonepaint] %s is in use elsewhere, not read again", g_want); } }
}

// ============================================================================ the page
static u32 g_open, g_slot = 0, g_state, g_tool, g_zone = 1, g_mirror, g_dirty, g_stroke, g_drag, g_colw; static float g_dt = 0.016f, g_t;   // g_state: 0 to load, 1 reading it from the game, 2 ready, 3 can't
static u32 g_lockv;   // zoomed in, the picture stays where it is
static void changed(void);
static const char *g_msg = "", *g_why = ""; static char g_nm[32]; static u8 g_org_[CMAX] __attribute__((aligned(4))), *g_org = g_org_; static u32 g_orgn;
static u32 g_col[NZ], g_sh[NZ]; static u8 g_pz[NZ]; static float g_h, g_s, g_v;   // this piece's colours; the picked one as hue, saturation, brightness
static float g_px = 250, g_py = 360, g_mx, g_my, g_yaw, g_yaw0, g_pitch0, g_pitch, g_zoom = 1, g_oy, g_apply;
static u32 g_sgk = 6, g_sgl;   // Suggest zones: how many; the piece (g_gen) whose last action it was
static u32 g_gen;   // counts the pieces loaded
static u8 g_un_[UNDO][PM_T], *g_un = g_un_[0]; static u32 g_uns = PM_T; static u32 g_unc[UNDO][NZ]; static u8 g_unp[UNDO][NZ]; static u32 g_una, g_unn, g_act, g_put;   // the piece before each action: zones and colors; an action is open; what the held button puts on
static const u32 DEF[NZ] = {0xFFFFFF, 0xE03C3C, 0x3C78E0, 0x46B450, 0xE6BE32, 0x9650D2, 0xE67828, 0x32BEBE, 0xE678B4, 0x8C5A32, 0xB4E678};
static u32 hsv(float h, float s, float v) {
    float r, g, b, f; h *= 6; int i = (int)h; f = h - (float)i; float p = v * (1 - s), q = v * (1 - s * f), t = v * (1 - s * (1 - f));
    switch (i % 6) { case 0: r = v; g = t; b = p; break; case 1: r = q; g = v; b = p; break; case 2: r = p; g = v; b = t; break; case 3: r = p; g = q; b = v; break; case 4: r = t; g = p; b = v; break; default: r = v; g = p; b = q; }
    return (u32)(r * 255 + 0.5f) << 16 | (u32)(g * 255 + 0.5f) << 8 | (u32)(b * 255 + 0.5f);
}
static void to_hsv(u32 c) {
    float r = (float)(c >> 16 & 255) / 255, g = (float)(c >> 8 & 255) / 255, b = (float)(c & 255) / 255, mx = r > g ? r : g, mn = r < g ? r : g; if (b > mx) mx = b; if (b < mn) mn = b;
    float d = mx - mn; g_v = mx; g_s = mx > 0 ? d / mx : 0;
    if (d > 0) { float h = mx == r ? (g - b) / d : mx == g ? 2 + (b - r) / d : 4 + (r - g) / d; h /= 6; g_h = h < 0 ? h + 1 : h; }
}
static u32 im(u32 c, float l) {
    u32 r = (u32)((float)(c >> 16 & 255) * l), g = (u32)((float)(c >> 8 & 255) * l), b = (u32)((float)(c & 255) * l);
    return MUI_RGBA(r > 255 ? 255 : r, g > 255 ? 255 : g, b > 255 ? 255 : b, 255);
}

// the piece's own pictures, so the painter shows the armor as it is: material (of the unsplit model) -> the game's texture. They belong
// to the worn piece: looked up again every frame, let go before it is loaded again (the port looks at every registered picture each frame: one the game has
// freed meanwhile is a crash in overlay_user_textures_prepare).
static unsigned long long g_tex[64], g_grey[64], g_inv[64]; static u32 g_texp[64];
static void tex_drop(void) { for (u32 i = 0; i < 64; i++) { if (g_texp[i]) { forge_graphics_unregisterTexture(g_tex[i]); if (g_grey[i]) forge_graphics_unregisterTexture(g_grey[i]); if (g_inv[i]) forge_graphics_unregisterTexture(g_inv[i]); } g_tex[i] = g_grey[i] = g_inv[i] = 0; g_texp[i] = 0; } }
static u32 base_tex(u32 mat) {   // the material's base picture (parameter 0x371, kind 3) -> its NVNtexture
    u32 tb = U32(mat, 0x34); if (!ok(tb)) return 0;
    for (u32 k = 0; k < 64 && (U32(tb, 12 * k) >> 4 & 0xFFF) == 0xCDC; k++) if ((U32(tb, 12 * k) >> 20) == 0x371 && (U32(tb, 12 * k) & 15) == 3) { u32 t = U32(tb, 12 * k + 4), x = ok(t) ? U32(t, 0x3C) : 0; return ok(x) && x == t + 0x40 && U32(x, 0) && U32(x, 4) ? x : 0; }
    return 0;
}
// the port's view of a texture with only the swizzle set (1 one, 2..5 r g b a): [cut out][grey]. Grey is the whiteout look. The alpha of
// an armor picture is cover only on the cut-out materials (XfBA..), elsewhere it says where the game's pigment goes.
static const u32 VIEW[2][2][10] = {{{8, 0, 0, 0, 0, 0, 0x01040302}, {8, 0, 0, 0, 0, 0, 0x01030303}}, {{8, 0, 0, 0, 0, 0, 0x05040302}, {8, 0, 0, 0, 0, 0, 0x05030303}}};
static const u32 VINV[10] = {8, 0, 0, 0, 0, 0, 0x03010101};   // white, as solid as the picture is light: in black over the plain color it gives the inverted look
static u32 mx_cut(u32 m, u32 ref);
static void tex_frame(u32 pl) {
    u32 part = U32(pl, PARTS + 4 * g_slot), good = 0; char nm[32];
    if (!g_step && ok(part) && U32(part, PART_BUSY) <= 1) { piece_name(pl, g_slot, nm); good = streq(nm, g_nm); }
    if (!good) { tex_drop(); return; }
    for (u32 i = 0; i < M.nmat; i++) {
        u32 m = mat_at(part, i), t = m ? base_tex(m) : 0, k = !Weap && cut_out(M.mname[i]) && m, c = k && t && cut_solid(m) ? mx_cut(i, cut_ref(m)) : 0;   // (on weapons the alpha is mostly shine: solid)
        if (c) t = c; else if (k && cut_solid(m)) k = 0;
        if (t == g_texp[i]) continue;
        if (g_texp[i]) { forge_graphics_unregisterTexture(g_tex[i]); if (g_grey[i]) forge_graphics_unregisterTexture(g_grey[i]); if (g_inv[i]) forge_graphics_unregisterTexture(g_inv[i]); }
        g_texp[i] = 0; g_grey[i] = g_inv[i] = 0; g_tex[i] = t ? forge_graphics_registerTexture(t, (u32)VIEW[k][0]) : 0;
        if (g_tex[i]) { g_texp[i] = t; g_grey[i] = forge_graphics_registerTexture(t, (u32)VIEW[k][1]); g_inv[i] = forge_graphics_registerTexture(t, (u32)VINV); }
    }
}

// this piece's entry in the store: written from the triangles and colours. 0 = no room
static u8 g_zb[ZCAP] __attribute__((aligned(4)));
static int store(int zones) {
    static u8 test_[CMAX * 2]; u8 *test = g_org == g_org_ ? test_ : g_btest; u32 tcap = g_org == g_org_ ? sizeof test_ : CBIG * 2, n = 0, any = 0, e;
    if (zones) {
        n = mesh_zon(g_org, g_zb, sizeof g_zb); Zon z;
        if (n == ~0u || (n && (!zon_open(&z, g_zb, n) || (z.glow = glow_mask(g_col), 0) || !split_mod(g_org, g_orgn, &z, test, tcap)))) return 0;
    }
    if (!lock()) return 0;
    e = st_find(g_nm);
    if (!zones && e != ~0u) { n = r32(g_st + e + 32); if (n > ZCAP) n = 0; cpw(g_zb, g_st + e + EH, n); }
    if (e != ~0u) { u32 s = EH + r32(g_st + e + 32); for (u32 i = e; i + s < g_stn; i += 4) *(u32 *)(g_st + i) = *(u32 *)(g_st + i + s); g_stn -= s; }
    for (u32 i = 0; i < NZ; i++) any |= g_col[i] | g_pz[i] | g_mk[i].key;
    if (n || any) {
        if (g_stn + EH + n > sizeof g_st) { unlock(); return 0; }
        u8 *o = g_st + g_stn; for (u32 i = 0; i < 32; i++) o[i] = 0; for (u32 i = 0; g_nm[i] && i < 31; i++) o[i] = (u8)g_nm[i];
        w32(o + 32, n); for (u32 i = 0; i < NZ; i++) { w32(o + 36 + 4 * i, g_col[i]); o[EP + i] = g_pz[i]; } o[EP + NZ] = 0; cpw(o + EK, g_mk, sizeof g_mk); cpw(o + EH, g_zb, n); g_stn += EH + n;
    }
    unlock(); g_save = 60; return 1;
}
static u32 cval(u32 z) { return g_col[z] ? g_col[z] : DEF[z] | C_WHITE; }   // a zone's colour, on or off
static u32 sval(u32 z) { return g_col[z] ? g_sh[z] : cval(z); }   // the same as it looks right now (a pigment changes)
static void show_now(void) { for (u32 z = 0; z < NZ; z++) g_sh[z] = pig_on(g_pz[z]) ? (g_col[z] & 0xFF000000u) | pig_see(&g_pig[(g_pz[z] & 0x7F) - 1]) : g_col[z]; }
static void pick_zone(u32 z) { g_zone = z; g_side = g_pick = 0; to_hsv(cval(z)); }
static void lists_new(void);
static const char *mesh_setup(const char *nm, int weap) {   // g_org into the painter's lists; 0 or why not
    cp((u8 *)g_nm, (const u8 *)nm, 32); Weap = weap; if (g_big && Mt < PM_TB) { mesh_grow(g_bmesh); g_un = g_bun; g_uns = PM_TB; } g_why = mesh_load(g_org, g_orgn); g_gen++; lists_new(); g_una = g_unn = g_act = 0; tex_drop();
    if (g_why) return g_why;
    if (lock()) {
        u32 b = 0; while (b < 128 && !streq(g_cn[b].nm, g_nm)) b++;
        u8 cn[64]; for (u32 i = 0; i < 64; i++) { cn[i] = 0; if (b < 128 && i < M.nmat) for (u32 j = 0; j < g_cn[b].n; j++) if (g_cn[b].h[j] == jam(M.mname[i])) cn[i] = 1; }
        for (u32 t = 0; t < M.nt; t++) if (!cn[Tr[t].mat & 63]) Tr[t].two = 1;
        unlock();
    }
    g_yaw0 = 0; g_pitch0 = 0.1f;   // a weapon lies along the depth: from its widest side, so it is seen whole
    if (weap) { float lo[3] = {1e9f, 1e9f, 1e9f}, hi[3] = {-1e9f, -1e9f, -1e9f}; for (u32 i = 0; i < M.nv; i++) for (int k = 0; k < 3; k++) { float a = V[i].p[k]; if (a < lo[k]) lo[k] = a; if (a > hi[k]) hi[k] = a; } float ex = hi[0] - lo[0], ey = hi[1] - lo[1], ez = hi[2] - lo[2]; if (ez > 1.2f * ex) { g_yaw0 = 1.5707963f; if (ex > 1.2f * ey) g_pitch0 = 1.4f; } }
    return 0;
}
static void page_piece(u32 pl) {   // make the slot's worn piece the one painted
    static u32 reads; char nm[32];
    if (g_state == 1 && g_step) return;
    piece_name(pl, g_slot, nm);
    int f = -1;
    if (nm[0] && lock()) { for (u32 i = 0; i < NC + NCB; i++) if (g_c[i].n && streq(g_c[i].nm, nm)) f = (int)i; if (f >= 0) { if (g_c[f].n > CMAX) g_org = g_borg; g_orgn = g_c[f].n; cpw(g_org, g_c[f].d, g_orgn); } unlock(); }
    if (f < 0) {
        if (!nm[0] || (g_state == 1 && !g_step)) { g_state = 3; g_why = nm[0] ? "This piece cannot be read." : g_slot == 8 ? "This weapon has no second part." : "Nothing is worn here."; return; }
        g_state = 1; reads = g_reads; (void)reads; reload(g_slot); return;
    }
    if (mesh_setup(nm, g_slot > 6)) { g_state = 3; return; }
    int fix = 0;
    for (u32 i = 0; i < NZ; i++) g_col[i] = g_pz[i] = 0; memset(g_mk, 0, sizeof g_mk);
    if (lock()) {
        u32 e = st_find(g_nm); Zon z;
        if (e != ~0u) { for (u32 i = 0; i < NZ; i++) { g_col[i] = r32(g_st + e + 36 + 4 * i); g_pz[i] = g_st[e + EP + i]; } cpw(g_mk, g_st + e + EK, sizeof g_mk); u32 n = r32(g_st + e + 32);
            if (n && zon_open(&z, g_st + e + EH, n) && r32(z.b + 4) == r32(g_org + 0x10) && r32(z.b + 8) == r32(g_org + 0x18)) fix = mesh_zones_from(&z); }
        unlock();
    }
    g_state = 2; g_lockv = 0; g_yaw = g_yaw0; g_pitch = g_pitch0; g_zoom = 1; g_oy = 0; pick_zone(g_zone ? g_zone : 1);
    forge_log(1, "[zonepaint] painting %s: %u points, %u triangles, %u islands%s", g_nm, M.nv, M.nt, M.nisl, fix ? ", the other sides painted too" : ""); if (fix) changed();
}
static void act_begin(void) { cp(g_un + g_una * g_uns, Zn, M.nt); for (u32 i = 0; i < NZ; i++) { g_unc[g_una][i] = g_col[i]; g_unp[g_una][i] = g_pz[i]; g_unk[g_una][i] = g_mk[i]; } g_una = (g_una + 1) % UNDO; if (g_unn < UNDO) g_unn++; g_act = 1; g_sgl = 0; }
static int un_top(u32 *z, u32 *c) { u32 k = (g_una + UNDO - 1) % UNDO; *z = *c = 0; for (u32 i = 0; i < M.nt; i++) if (Zn[i] != g_un[k * g_uns + i]) { *z = 1; break; } for (u32 i = 0; i < NZ; i++) if (g_col[i] != g_unc[k][i] || g_pz[i] != g_unp[k][i] || !mk_same(&g_mk[i], &g_unk[k][i])) *c = 1; return *z || *c; }
static void act_end(void) { u32 z, c; if (g_act && g_unn && !un_top(&z, &c)) { g_una = (g_una + UNDO - 1) % UNDO; g_unn--; } g_act = 0; }   // the button is up: an action that changed nothing is none
static void changed(void) { g_dirty = 1; g_apply = 0.7f; }
static void undo(void) {   // the last action of any kind on this piece
    u32 z, c, gm = glow_mask(g_col); g_sgl = 0; act_end(); g_stroke = g_drag = 0; if (!g_unn) { g_msg = "Nothing to undo."; return; }
    un_top(&z, &c); g_una = (g_una + UNDO - 1) % UNDO; g_unn--; cp(Zn, g_un + g_una * g_uns, M.nt); for (u32 i = 0; i < NZ; i++) { g_col[i] = g_unc[g_una][i]; g_pz[i] = g_unp[g_una][i]; g_mk[i] = g_unk[g_una][i]; }
    pick_zone(g_zone); g_msg = z ? "Undone: the last painting." : "Undone: the last color change."; if (z || gm != glow_mask(g_col)) changed(); if (c) g_colw = 1;
}
// A piece's zone settings (colors, pigments, switches, matches; not what is painted) to carry over to another piece
static struct { u32 on, col[NZ]; u8 pz[NZ]; MKey mk[NZ]; } g_clip;
static void zones_copy(void) {
    u32 any = 0; if (g_state != 2) return; for (u32 i = 0; i < NZ; i++) any |= g_col[i] | g_pz[i] | g_mk[i].key; if (!any) { g_msg = "This piece has no zone settings to copy yet."; return; }
    for (u32 i = 0; i < NZ; i++) { g_clip.col[i] = g_col[i]; g_clip.pz[i] = g_pz[i]; g_clip.mk[i] = g_mk[i]; } g_clip.on = 1; g_msg = "Copied the settings of all zones. Go to another piece and paste them.";
}
static void zones_paste(void) {
    if (g_state != 2) return; if (!g_clip.on) { g_msg = "Nothing copied yet."; return; }
    u32 gm = glow_mask(g_col); act_begin(); for (u32 i = 0; i < NZ; i++) { g_col[i] = g_clip.col[i]; g_pz[i] = g_clip.pz[i]; g_mk[i] = g_clip.mk[i]; }
    pick_zone(g_zone); g_colw = 1; if (gm != glow_mask(g_col)) changed(); g_msg = "Pasted the settings of all zones. Undo takes them back.";
}
static void apply_now(void) {   // the zones onto the worn piece
    if (!g_dirty || g_state != 2 || g_step) return;
    if (!store(1)) { u32 z = 0, c; while (g_unn && !z) { un_top(&z, &c); undo(); } if (!z) g_dirty = 0; g_msg = "Too many zones on this piece: that change was taken back."; return; }
    g_dirty = 0; tex_drop(); reload(g_slot);
}
static void go_slot(u32 s) { if (g_step || s == g_slot) return; apply_now(); tex_drop(); g_slot = s; g_state = 0; g_msg = ""; }
static void sheets_drop(void); static void mx_drop(void);
static void page_close(void) { apply_now(); g_open = 0; sheets_drop(); font_close(); mui_close(); tex_drop(); mx_drop(); if (g_save > 1) g_save = 1; if (g_psave > 1) g_psave = 1; }

static int hot(MuiRect r) { return g_px >= r.x && g_px < r.x + r.w && g_py >= r.y && g_py < r.y + r.h; }
static int g_click, g_holdb; static const char *g_help;
static int press(MuiRect r, const char *help) { if (!hot(r)) return 0; g_help = help; return g_click; }
static int button(MuiRect r, const char *s, int on, const char *help) {   // gold under the pointer, dark red with yellow letters when chosen
    int h = hot(r); g_box(r.x, r.y, r.w, r.h, G_LINE); g_box(r.x + 2, r.y + 2, r.w - 4, r.h - 4, h ? G_GOLD : on ? G_HEAD : GC(24, 13, 12, 255));
    mui_text(r.x + r.w * 0.5f, r.y + r.h * 0.5f - 8, 14, on && !h ? G_TITLE : 0xFFFFFFFFu, MUI_CENTRE, s);
    return press(r, help);
}
static int button_k(MuiRect r, const char *s, int g, const char *help) { int c = button(r, s, 0, help); float t = mui_text_w(14, s), k = key_w(20, g); key(r.x + (r.w - t) * 0.5f - k - 7, r.y + 4, 20, g); return c; }
static void chevrons(float l, float e, float y, int h) { for (int i = 0; i < 2; i++) for (int k = 0; k < 5; k++) { float d = 2 * (float)(k < 3 ? 2 - k : k - 2); g_box(i ? e - d : l + d, y + 2 * (float)k, 3, 2, h ? 0xFFFFFFFFu : G_KEY); } }
static int row_v(MuiRect r, const char *s, const char *v, const char *help) {   // a line with a value to step through
    int h = hot(r); if (h) g_box(r.x, r.y, r.w, r.h - 2, G_GOLD); g_box(r.x, r.y + r.h - 2, r.w, 2, G_LINE);
    mui_text(r.x + 8, r.y + 6, 15, 0xFFFFFFFFu, MUI_LEFT, s); float e = r.x + r.w - 10;
    mui_text(e - 14, r.y + 6, 15, h ? 0xFFFFFFFFu : G_TITLE, MUI_RIGHT, v); chevrons(e - 30 - mui_text_w(15, v), e, r.y + 9, h);
    return press(r, help);
}
static int row(MuiRect r, const char *s, int on, const char *help) {   // a line of a game list with < On > at its end
    int h = hot(r); if (h) g_box(r.x, r.y, r.w, r.h - 2, G_GOLD); g_box(r.x, r.y + r.h - 2, r.w, 2, G_LINE);
    mui_text(r.x + 8, r.y + 6, 15, 0xFFFFFFFFu, MUI_LEFT, s); mui_text(r.x + r.w - 38, r.y + 6, 15, h ? 0xFFFFFFFFu : on ? G_TITLE : g_mui_th->text_dim, MUI_CENTRE, on ? "On" : "Off");
    chevrons(r.x + r.w - 68, r.x + r.w - 10, r.y + 9, h);
    return press(r, help);
}
static void row_off(MuiRect r, const char *s) {   // a line that needs the shader module, without it: gray, and a press says why
    g_box(r.x, r.y + r.h - 2, r.w, 2, G_LINE); mui_text(r.x + 8, r.y + 6, 15, g_mui_th->text_dim, MUI_LEFT, s); mui_text(r.x + r.w - 10, r.y + 6, 15, g_mui_th->text_dim, MUI_RIGHT, "No shader");
    if (press(r, "")) g_msg = "This needs the Whiteout shader, which is not installed. The mod's README tells how to add it.";
}
static int reach(MuiRect r, u32 id, const char *s, u32 v, const char *help) {   // a line with a bar to pull, 0-127
    int h = hot(r); if (press(r, help)) g_drag = id; if (h || g_drag == id) g_box(r.x, r.y, r.w, r.h - 2, G_GOLD); g_box(r.x, r.y + r.h - 2, r.w, 2, G_LINE); mui_text(r.x + 8, r.y + 6, 15, 0xFFFFFFFFu, MUI_LEFT, s);
    float bx = r.x + 112, bw = r.w - 122; if (g_drag == id) { float u = (g_px - bx) / bw; v = u <= 0 ? 0 : u >= 1 ? 127 : (u32)(u * 127 + 0.5f); }
    float f = bw * (float)v / 127; g_box(bx - 2, r.y + 8, bw + 4, 12, G_BLACK); g_box(bx, r.y + 10, f, 8, G_KEY); g_box(bx + f - 3, r.y + 6, 6, 16, 0xFFFFFFFFu); return (int)v;
}
static int row_k(MuiRect r, const char *s, int on, int g, const char *help) { int c = row(r, "", on, help); float k = key(r.x + 8, r.y + 3, 22, g); mui_text(r.x + 16 + (k < 26 ? 26 : k), r.y + 6, 15, 0xFFFFFFFFu, MUI_LEFT, s); return c; }
static u32 g_flat;   // colours only: no pictures, so every zone stands out
// The heavy part of the view (placing, sorting, hiding, putting in layers, picking, writing the vertices) is viewcore.h. The padtype engine
// module puts a function of its own here that does it as native code; without it the plugin does the same itself, slower, and every
// triangle is a call through the port's ImGui bridge, 2 us each.
#include "viewcore.h"
#include "cuts.h"
EXPORT u32 (*volatile mhgu_mesh_view)(void *dl, VC *q, u32 op);   // 0 = it could not
static VC Q;
static u32 g_logsee;
static u32 vc_run(u32 op) {
    if (mhgu_mesh_view) { if (mhgu_mesh_view(g_mui_dl, &Q, op)) return 1; if (op == VC_FILL) mhgu_mesh_view = 0; }
    if (op == VC_VIEW) vc_view(&Q); else if (op == VC_HIT) vc_hit(&Q); else if (op == VC_SCAN) vc_scan(&Q); else return 0;
    return 1;
}
static u32 zkind(u32 c) { return g_flat ? 3 : INV(c) ? 2 : WHITE(c) ? 1 : 0; }
#ifndef ZP_NOCUT
#define ZP_NOCUT 0
#endif
#ifndef ZP_MODEL
#define ZP_MODEL 182   // (a test build's first weapon)
#endif
static int g_cutw;   // 1: a new piece, not cut yet
static void lists_new(void) { g_cutw = 1; Cnn = 0; }
static int cut_make(void) {   // cuts.h, with more room when the piece needs it
    static u32 tried; if (cu_make()) return 1; if (Cut == CU_TB) return 0; if (!tried) { tried = 1; u32 p = ((u32 (*)(u32))(T + 0x7AF3A0u))(CU_BIG + 16); forge_log(p ? 1 : 2, "[zonepaint] %u KB to cut detailed pieces: %s", CU_BIG >> 10, p ? "taken" : "the game has no room"); if (p) { cu_big((u8 *)((p + 15) & ~15u)); return cu_make(); } }
    return 0;
}
static void lists(void) {   // what the view works on: the piece cut for an exact order (cuts.h), or as it is
    if (g_cutw) { g_cutw = 0; if (!ZP_NOCUT && mhgu_mesh_view) cut_make(); else if (!ZP_NOCUT) cu_make(); }
    if (Cnn && !mhgu_mesh_view && Cnt > 6000) Cnn = 0;   // (drawn the slow way that is too many)
    Q.ver = VC_VERSION; Q.nn = Cnn; if (Cnn) { for (u32 i = 0; i < Cnt; i++) Czn[i] = Zn[Par[i]]; }
#define LS(a, b) (Cnn ? (u32)(a) : (u32)(b))
    Q.V = LS(Cv, V); Q.Tr = LS(Ct, Tr); Q.Zn = LS(Czn, Zn); Q.nv = LS(Cnv, M.nv); Q.nt = LS(Cnt, M.nt); Q.Sx = LS(Cs[0], Sx); Q.Sy = LS(Cs[1], Sy); Q.Sz = LS(Cs[2], Sz); Q.Sl = LS(Cs[3], Sl);
    Q.Ord = LS(Co[0], Ord); Q.Ok = LS(Co[1], Ok); Q.Ot = LS(Co[2], Ot); Q.no = Cno; Q.Nd = (u32)Cnd; Q.Nx = (u32)Cnx; Q.Mk = (u32)(Cmk + Cno);
}
static u32 own_t(int at) { return Cnn ? Par[at] : (u32)at; }   // the piece's own triangle
static void scan(int at) { lists(); if (!Q.gw) Q.gw = Q.gh = 1; Q.hl = at >= 0; Q.at = at >= 0 ? (u32)at : 0; Q.tool = g_tool; Q.zone = g_zone; vc_run(VC_SCAN); }
static int full_tool(u32 at) { return !g_pick && Q.hl && Q.at == at && Q.full; }   // (as of this frame's scan) a click there would unpaint
static u32 g_small[256 * 224 * 2];   // the grid for pieces that fit without the large room
static u32 mx_mat(u32 m), dyed(u32 c, u32 m), g_dye[64]; static unsigned long long mx_id(u32 m);
static int view_new(const float *nv, MuiRect r, u32 fine) {   // yaw, pitch, middle, size; fine = 0 while it moves
    u32 w = 256, h = 224; if (g_bdep && fine) { w = DW; h = DH; }
    Q.tidy = fine ? 4 : mhgu_mesh_view ? 2 : 1; for (u32 i = 0; i < 64; i++) { u32 m = mx_mat(i); Q.cut[i] = m < M.nmat && !Weap && cut_out(M.mname[m]); }
    lists(); Q.D = g_bdep ? (u32)g_bdep : (u32)g_small; Q.gw = w; Q.gh = h;
    for (int i = 0; i < 3; i++) Q.c[i] = M.c[i]; Q.r = M.r; Q.yaw = nv[0]; Q.pitch = nv[1]; Q.cx = nv[2]; Q.cy = nv[3]; Q.sc = nv[4]; Q.x0 = MX(r.x); Q.y0 = MY(r.y); Q.x1 = MX(r.x + r.w); Q.y1 = MY(r.y + r.h);
    return (int)vc_run(VC_VIEW);
}
static void draw_run(u32 k, u32 n, unsigned long long pic, u32 pass, float br) {
    void *dl = g_mui_dl; Q.pass = pass; Q.br = br; Q.pic = pic != 0;
    if (pic) { MuiTexRef r = {0, 0, pic}; ImDrawList_PushTexture(dl, r); }
    for (u32 e = k + n; k < e; k += Q.n) {   // (16-bit indices: not everything in one go)
        Q.k = k; Q.n = e - k > 4000 ? 4000 : e - k;
        if (mhgu_mesh_view) { ImDrawList_PrimReserve(dl, (int)Q.n * 3, (int)Q.n * 3); if (vc_run(VC_FILL)) continue; for (u32 i = 0; i < Q.n * 3; i++) ImDrawList_PrimVtx(dl, (V2){0, 0}, (V2){0, 0}, 0); }   // (what is set aside has to be filled)
        ImDrawList_PrimReserve(dl, (int)Q.n * 6, (int)Q.n * 4); u32 k0 = Q.k, n0 = Q.n; Q.n = 1;
        for (u32 i = 0; i < n0; i++) { CD v[3]; Q.k = k0 + i; vc_fill(&Q, v); ImDrawList_PrimQuadUV(dl, (V2){v[0].x, v[0].y}, (V2){v[1].x, v[1].y}, (V2){v[2].x, v[2].y}, (V2){v[2].x, v[2].y}, (V2){v[0].u, v[0].v}, (V2){v[1].u, v[1].v}, (V2){v[2].u, v[2].v}, (V2){v[2].u, v[2].v}, v[0].c); }   // one call a triangle: a shade for all of it
        Q.n = n0;
    }
    if (pic) ImDrawList_PopTexture(dl);
}
static void draw_mesh(int at) {
    V2 w; igGetFontTexUvWhitePixel(&w); Q.wu = w.x; Q.wv = w.y; float pulse = 0.35f + 0.2f * sin_(g_t * 6); int off = at >= 0 && full_tool((u32)at); u32 q = g_zone && !off ? sval(g_zone) : 0xFFFFFF, steps = 0;
    Q.hl = at >= 0; Q.at = at >= 0 ? (u32)at : 0; Q.tool = g_tool; const u16 *Ord = (const u16 *)Q.Ord, *Ok = (const u16 *)Q.Ok;
    for (u32 k = 0; k < Q.nsee;) {   // runs with the same picture; an inverted one twice: its color, then the picture's light parts in black
        u32 c0 = Ok[Ord[k]], kd = c0 >> 6 & 3, m = c0 & 63, e = k + 1; while (e < Q.nsee && (kd == 2 ? Ok[Ord[e]] == c0 : (Ok[Ord[e]] & 255) == (c0 & 255))) e++;
        unsigned long long id = kd == 3 ? 0 : (kd == 2 ? g_inv : kd == 1 ? g_grey : g_tex)[mx_mat(m)]; if (kd == 0 && m != mx_mat(m)) id = mx_id(m); u32 dye = kd == 0 && id && m == mx_mat(m) ? g_dye[m] : 0xFFFFFF;   // (a texture of ours has it in it)
        for (u32 z = 0; z < NZ; z++) { u32 c = g_sh[z] & C_SET ? g_sh[z] & 0xFFFFFF : id ? 0xFFFFFF : z ? sval(z) : 0xB4AFA5, o = 0; if (id && mk_on(g_col[z], &g_mk[z])) c = 0xFFFFFF; if (dye != 0xFFFFFF) c = dyed(c, m); for (int s = 0; s < 24; s += 8) o |= (u32)((float)(c >> s & 255) * (1 - pulse) + ((float)(q >> s & 255) * 0.7f + 76) * pulse) << s; Q.col[z] = c; Q.hcol[z] = o; }
        if (kd == 2 && id) { draw_run(k, e - k, 0, 0, 1); draw_run(k, e - k, id, 1, 1); steps += 2; } else { draw_run(k, e - k, id, 0, kd == 1 && id ? 1.3f : 1); steps++; }
        k = e;
    }
    if (g_logsee) { g_logsee = 0; forge_log(1, "[zonepaint] %u of %u triangles in sight, %u layers, %u steps, %s", Q.nsee, Q.nt, Q.nlay, steps, mhgu_mesh_view ? "native" : "slow"); }
}
static void lock_view(void) { if (g_state != 2) return; if (g_zoom <= 1) g_msg = "Zoom in first."; else { g_lockv ^= 1; g_msg = ""; } }
// what was used last, a controller or keyboard and mouse: its buttons are shown, and its alone count (the game's own keys would press two things)
static MuiInput g_in;
static void device(void) {
    char k[24] = {0}; static u32 wait; u32 any = 0; for (u32 i = 0; i < 16; i++) any |= forge_input_isPressed(i);
    if (forge_input_getKeyPressed(k, sizeof k)) { g_kb = 1; wait = 4; g_wheel = k[0] == 'W' && k[1] == 'h' ? k[6] == 'U' ? 1 : -1 : 0; } else { g_wheel = 0; if (wait) wait--; else if (any) g_kb = 0; }
}
static const MuiInput *keys(void) {
    static const u8 K[MUI_BTN_N][2] = {{40, 44}, {42, 41}, {9, 9}, {21, 21}, {0, 0}, {27, 27}, {20, 20}, {8, 8}, {75, 43}, {78, 23}, {25, 25}, {6, 6}};   // scancodes, in the order of MUI_BTN_
    g_in = g_mui_in; if (!g_kb) return &g_in;
    u32 ctrl = forge_input_isKeyDown(224) || forge_input_isKeyDown(228);
    for (u32 b = 0; b < MUI_BTN_N; b++) { g_in.held[b] = g_in.pressed[b] = 0; if (ctrl && (b == MUI_BTN_PLUS || b == MUI_BTN_MINUS)) continue;   // (Ctrl + C and V copy and paste)
        for (u32 i = 0; i < 2; i++) if (K[b][i]) { g_in.held[b] |= forge_input_isKeyDown(K[b][i]); g_in.pressed[b] |= forge_input_isKeyPressed(K[b][i]); } }
    return &g_in;
}
static u32 g_typing;   // a name is being typed: keys are letters
static void pointer(const MuiInput *in, float *tx, float *ty) {
    // the pointer: left stick or arrow keys, slow near the middle of the stick; or the mouse
    float lx = 0, ly = 0, mx, my; u32 mb = 0; static u32 mbw; forge_input_getStickL(&lx, &ly);
    if (forge_input_isKeyDown(MUI_SC_LEFT)) lx = -0.6f; if (forge_input_isKeyDown(MUI_SC_RIGHT)) lx = 0.6f; if (forge_input_isKeyDown(MUI_SC_UP)) ly = 0.6f; if (forge_input_isKeyDown(MUI_SC_DOWN)) ly = -0.6f;
    float len = __builtin_sqrtf(lx * lx + ly * ly); if (len > 1) len = 1;
    if (len > 0.12f) { float f = (len - 0.12f) / 0.88f, sp = (50 + 500 * f * f) * g_dt / len; g_px += lx * sp; g_py -= ly * sp; }
    int mouse = forge_input_getMouse(&mx, &my, &mb); if (!mouse) mb = 0; *tx = *ty = 0; if (mouse && (mb & 4) && (mbw & 4)) { *tx = mx - g_mx; *ty = my - g_my; }   // (the right button held turns the piece)
    if (mouse && (mx != g_mx || my != g_my)) { g_px = g_mx = mx; g_py = g_my = my; }
    if (g_px < 2) g_px = 2; if (g_px > 1276) g_px = 1276; if (g_py < 2) g_py = 2; if (g_py > 716) g_py = 716;
    g_click = (in->pressed[MUI_BTN_CONFIRM] && !(g_typing && g_kb)) || ((mb & 1) && !(mbw & 1)); g_holdb = in->held[MUI_BTN_CONFIRM] || (mb & 1); mbw = mb; g_help = 0;
}
static void pointer_draw(u32 c) {
    float a = MX(g_px), b = MY(g_py), k = MS(1);
    be_tri(a - k, b - 2 * k, a - k, b + 21 * k, a + 16 * k, b + 15 * k, 0xFF000000u); be_tri(a + k, b + 2 * k, a + k, b + 17 * k, a + 12 * k, b + 13 * k, c);
}
// the colour field and the hue bar under it (w x 104 and 16): 1 while the button moves in them
static int picker_h(float x, float y, float w, float h) {
    MuiRect sq = mui_r(x, y, w, h), hu = mui_r(x, y + h + 8, w, 16);
    if (press(sq, "Pick a color. It is put on right away.")) g_drag = 1; if (press(hu, "Pick a color. It is put on right away.")) g_drag = 2;
    if (g_drag == 1 || g_drag == 2) { float u = (g_px - x) / w, v = (g_py - sq.y) / sq.h; u = u < 0 ? 0 : u > 1 ? 1 : u; v = v < 0 ? 0 : v > 1 ? 1 : v; if (g_drag == 1) { g_s = u; g_v = 1 - v; } else g_h = u > 0.999f ? 0.999f : u; }
    u32 full = im(hsv(g_h, 1, 1), 1), wh = 0xFFFFFFFFu, bk = 0xFF000000u; g_box(sq.x - 2, sq.y - 2, sq.w + 4, sq.h + 4, G_BLACK); g_box(hu.x - 2, hu.y - 2, hu.w + 4, hu.h + 4, G_BLACK);
    ImDrawList_AddRectFilledMultiColor(g_mui_dl, (V2){MX(sq.x), MY(sq.y)}, (V2){MX(sq.x + sq.w), MY(sq.y + sq.h)}, wh, full, full, wh);
    ImDrawList_AddRectFilledMultiColor(g_mui_dl, (V2){MX(sq.x), MY(sq.y)}, (V2){MX(sq.x + sq.w), MY(sq.y + sq.h)}, 0, 0, bk, bk);
    for (int i = 0; i < 6; i++) { u32 a = im(hsv((float)i / 6, 1, 1), 1), b = im(hsv(i == 5 ? 0 : (float)(i + 1) / 6, 1, 1), 1); float s = hu.w / 6; ImDrawList_AddRectFilledMultiColor(g_mui_dl, (V2){MX(hu.x + s * (float)i), MY(hu.y)}, (V2){MX(hu.x + s * (float)(i + 1)), MY(hu.y + hu.h)}, a, b, b, a); }
    be_circle(MX(sq.x + g_s * sq.w), MY(sq.y + (1 - g_v) * sq.h), MS(6), bk, MS(3)); be_circle(MX(sq.x + g_s * sq.w), MY(sq.y + (1 - g_v) * sq.h), MS(6), wh, MS(1.5f));
    mui_edge(mui_r(hu.x + g_h * hu.w - 3, hu.y - 2, 6, hu.h + 4), wh, 0, 2);
    return g_drag == 1 || g_drag == 2;
}
static int picker(float x, float y, float w) { return picker_h(x, y, w, 104); }
static void vw_reset(void); static void vw_turn(const MuiInput *in, float tx); static void vw_frame(MuiRect r, const char *title); static float g_vz, g_vh, g_vzw, g_vhw; static u32 g_coff;
// the strip at the bottom of every page: what the buttons do, or for a moment what just happened
typedef struct { int g, g2; const char *s; } Hint;
static void strip(const Hint *h, u32 n, const char *busy) {
    static const char *mw; static float mt; if (g_msg != mw) { mw = g_msg; mt = 4.5f; } if (mt > 0) mt -= g_dt; g_tag(mui_r(20, 684, 1240, 28));
    if (busy || (g_msg[0] && mt > 0)) { mui_text(640, 690, 15, G_TITLE, MUI_CENTRE, busy ? busy : g_msg); return; }
    float k = 34; for (u32 i = 0; i < n; i++) { k += key(k, 687, 22, h[i].g) + 6; if (h[i].g2 >= 0 && !(g_kb && h[i].g == MUI_BTN_L2)) k += key(k, 687, 22, h[i].g2) + 6; mui_text(k, 690, 15, 0xFFFFFFFFu, MUI_LEFT, h[i].s); k += mui_text_w(15, h[i].s) + 26; }
}
#include "pigpage.h"
#include "custpage.h"
#include "looks.h"
#include "netlook.h"
#include "livecol.h"
#include "viewer.h"
#include "netstyle.h"
static u32 g_ivtown;
#include "itemview.h"
#include "sugpage.h"
#include "matchview.h"
#include "transmog.h"
static u32 other_sex(u32 pl, u32 slot) { if (slot > 4) return 0; if (pl == g_lpl || pl == g_pvh || !g_lpl) return g_flp[pl != g_lpl] >> slot & 1; int i = rem_of(pl); return i < 0 ? 0 : g_rem[i].flp >> slot & 1; }
#ifdef TIMING
typedef unsigned long long u64; static u64 g_tl, g_ts[12]; static u32 g_tn; static void tk(int i) { u64 t = ((u64 (*)(void))(T + 0x83EC90u))(); if (i) g_ts[i] += t - g_tl; g_tl = t; }
#define TK(i) tk(i)
static void mxlog(void) { static u64 l; static u32 n, mx, sum, bl; if (g_ts[10] < l) l = 0; u32 d = (u32)(g_ts[10] - l) * 10 / 192; l = g_ts[10]; if (g_mxl == MXW) return; n++; sum += d; bl += MXW - g_mxl; if (d > mx) mx = d; if (n == 20) { forge_log(1, "[zonepaint] TEST 20 frames painting: mean %u us, most %u us, %u blocks a frame", sum / 20, mx, bl / 20); n = mx = sum = bl = 0; } }
#define MXLOG mxlog()
#else
#define TK(i)
#define MXLOG
#endif
static void draw_page(u32 pl) {
    const MuiInput *in = keys(); const float vx = 419, vy = 394; float x, y;
    MuiRect left = mui_r(20, 24, 798, 652), side = mui_r(830, 24, 430, 652), view = mui_r(24, 120, 790, 548);
    float tx, ty; pointer(in, &tx, &ty);
    if (!g_holdb) { act_end(); g_drag = 0; g_stroke = 0; } show_now();
    // the piece
    static const u8 ORD[7] = {4, 0, 1, 2, 3, 7, 8};     u32 wc = wclass(pl); int second = wc == 1 || wc == 3 || wc == 7 || wc == 9 || wc == 10 || wc == 11 || wc == 13 || wc == 14; float ntab = second ? 7 : 6;
    if (g_slot == 8 && !second) go_slot(7);
    g_window(left, "Gear Painting");
    for (u32 i = 0; i < (u32)ntab; i++) {   // the pieces by their icons
        MuiRect r = mui_r(28 + 782 / ntab * (float)i, 74, 782 / ntab - 4, 42); u32 on = g_slot == ORD[i]; if (button(r, "", (int)on, "")) go_slot(ORD[i]); float cx = r.x + r.w * 0.5f;
        if (i < 5) part_icon(cx - 18, r.y + 3, 36, i, wc, 0xFFFFFFFFu); else if (i == 5) tab_icon(cx, r.y + 3, 36, 0); else tab_icon(cx, r.y + 3, 36, 1);
        if (on) { g_box(r.x, r.y, r.w, 2, G_KEY); g_box(r.x, r.y + r.h - 2, r.w, 2, G_KEY); }
    }
    if (g_state < 2 && !looks_busy()) page_piece(pl);
    int at = -1; u32 pxs = 0;
    if (g_state == 2) {
        float rx = fabs_(in->rx) > 0.15f ? in->rx : 0, ry = fabs_(in->ry) > 0.15f ? in->ry : 0;
        float zw = g_zoom;
        g_yaw += rx * 2.6f * g_dt; g_pitch -= ry * 1.8f * g_dt; g_yaw += tx * 0.012f; g_pitch += ty * 0.009f; if (g_wheel) g_zoom *= g_wheel > 0 ? 1.15f : 0.87f; if (g_pitch > 1.5f) g_pitch = 1.5f; if (g_pitch < -1.5f) g_pitch = -1.5f;
        if (in->held[MUI_BTN_R2]) g_zoom *= 1 + 1.4f * g_dt; if (in->held[MUI_BTN_L2]) g_zoom *= 1 - 1.4f * g_dt; if (g_zoom < 0.6f) g_zoom = 0.6f; if (g_zoom > 9) g_zoom = 9;
        // zoomed in, the picture follows the pointer so every corner can be reached
        static float ox, oy; float wx = 0, wy = 0; if (g_zoom <= 1) g_lockv = 0;
        if (g_lockv) { ox *= g_zoom / zw; oy *= g_zoom / zw; }   // (zooming keeps what is in the middle there)
        else if (g_zoom > 1 && hot(view)) { wx = -(g_px - vx) * (g_zoom - 1) * 1.1f; wy = -(g_py - vy) * (g_zoom - 1) * 1.1f; ox += (wx - ox) * 3 * g_dt; oy += (wy - oy) * 3 * g_dt; } else if (g_zoom <= 1) ox = oy = 0;
        if (in->pressed[MUI_BTN_R3]) { g_lockv = 0; g_yaw = g_yaw0; g_pitch = g_pitch0; g_zoom = 1; }
        // placing and sorting everything, and finding what is under the pointer, only when something moved: a detailed piece has 50,000 triangles
        static float lv[5]; static u32 lgen, lat; static float lpx, lpy; static int lpick; float nv[5] = {g_yaw, g_pitch, MX(vx + ox), MY(vy + oy), MS(268) * g_zoom / M.r}; int moved = lgen != g_gen;
        TK(1);
        static u32 lz, lfine; { dye_frame(pl); u32 mh = mx_frame(pl); TK(10); MXLOG; scan(-1); mx_patch(1); u32 h = Q.sum * 31 + mh; for (u32 i = 0; i < NZ; i++) { Q.kind[i] = !g_flat && mk_on(g_col[i], &g_mk[i]) ? 0 : (u8)zkind(g_sh[i]); h = h * 31 + Q.kind[i]; } if (h != lz) { lz = h; moved = 1; } }   // (the layers go by the zones' pictures)
        for (int i = 0; i < 5; i++) if (fabs_(nv[i] - lv[i]) > (i < 2 ? 0.0005f : i < 4 ? 0.2f : 0.0f)) moved = 1;
        static u32 lsee; if (moved && lsee != g_gen) { lsee = g_gen; g_logsee = 1; }
        if (moved) { for (int i = 0; i < 5; i++) lv[i] = nv[i]; lgen = g_gen; lfine = 0; view_new(nv, view, 0); lat = 0; }
        else if (!lfine) { lfine = 1; view_new(nv, view, 1); }   // at rest: once more, finer
        u32 px = 0; if (hot(view) && !g_drag) { if (!lat || lpx != g_px || lpy != g_py) { Q.px = MX(g_px); Q.py = MY(g_py); Q.pr = MS(9); vc_run(VC_HIT); lpick = Q.hit; lpx = g_px; lpy = g_py; lat = 1; } at = lpick; if (at >= 0) scan(at); }
        if (g_pick && at >= 0) {
            px = mx_pixel(at, MX(g_px), MY(g_py)); at = -1;
            if (g_click) { if (px > 1) { act_begin(); MKey *k = &g_mk[g_zone]; k->key = (k->key & 0xFF000000u) | (px & 0xFFFFFF) | K_ON | K_HAS; g_seen[g_zone].key = px & 0xFFFFFF; g_seen[g_zone].m = g_pxm; g_seen[g_zone].nm = nm_sum(g_nm); if (!k->lim) k->lim = KLIM; g_col[g_zone] = cval(g_zone) | C_SET | C_KEEP; g_pick = 0; g_colw = 1; g_msg = "Picked. The sliders say how close a color must be to match."; } else g_msg = px ? "This part has no picture to pick from." : "Still reading the pictures. Try again in a moment."; }
        }
        if (at >= 0 && g_holdb && (g_click || (g_stroke && g_tool == TOOL_TRI))) {
            if (g_click) { act_begin(); g_stroke = 1; g_put = full_tool((u32)at) ? 0 : g_zone; }   // all of it in this zone already: off again
            u32 n = mesh_apply(g_tool, own_t(at), g_put); if (g_mirror) { int m = mesh_mirror(own_t(at)); if (m >= 0) n += mesh_apply(g_tool, (u32)m, g_put); }
            if (n) { g_msg = ""; if (g_put && !g_col[g_put]) g_col[g_put] = cval(g_put) | C_SET | C_KEEP; else if (g_put && !(g_col[g_put] & C_SET)) g_msg = "Added to the zone. Its color is off: Apply color shows it."; changed(); }
        }
        TK(2); tex_frame(pl); TK(3); mui_clip_push(view); draw_mesh(at); mui_clip_pop(); mx_patch(0); TK(4); pxs = px > 1 ? dyed(px, g_pxm) : px;
    } else mui_text(vx, vy - 10, 17, 0xFFFFFFFFu, MUI_CENTRE, g_state == 1 ? "Reading the piece..." : g_why);
    // the tools
    static const char *const TN[2] = {"Island", "Triangle"}, *const TH[2] = {"Paints a whole connected part of the piece.", "Paints one triangle. Hold the button and move to paint more."};
    sg_frame();
    g_window(side, "Tool"); x = 842; y = 78; const float w = 406, X = 834, W = 422, H2 = 209; key(x, y + 3, 22, MUI_BTN_NORTH);
    for (u32 i = 0; i < 2; i++) if (button(mui_r(x + 32 + 88 * (float)i, y, 86, 28), TN[i], g_tool == i, TH[i])) g_tool = i;
    if (button_k(mui_r(x, y + 31, 202, 28), "Undo", MUI_BTN_WEST, "Takes back the last thing you did to this piece: painting, a color or a switch.") && g_state == 2) undo();
    if (button(mui_r(x + 204, y + 31, 202, 28), "Clear all", 0, "Takes all zones off this piece. Undo brings them back.") && g_state == 2) { act_begin(); for (u32 i = 0; i < M.nt; i++) Zn[i] = 0; g_msg = "Zones cleared. Undo brings them back."; changed(); }
    if (row(mui_r(X + 213, y - 1, H2, 30), "Mirror", (int)g_mirror, "Paints the same part on the other side too.")) g_mirror ^= 1;
    static const char *const SN[11] = {"", "", "2 zones", "3 zones", "4 zones", "5 zones", "6 zones", "7 zones", "8 zones", "9 zones", "10 zones"};
    if (button(mui_r(x, y + 62, 202, 28), "Suggest zones", g_sg.st != 0, "A first guess for the whole piece, by color and shape. Undo takes it back.")) sg_go();
    if (button(mui_r(x + 204, y + 62, 40, 28), "-", 0, "Fewer zones.")) sg_num(-1); if (button(mui_r(x + 366, y + 62, 40, 28), "+", 0, "More zones.")) sg_num(1);
    mui_text(x + 305, y + 68, 15, 0xFFFFFFFFu, MUI_CENTRE, SN[g_sgk]);
    TK(5); y = g_head(X, 182, W, "Zone");
    if (button(mui_r(X + W - 188, 183, 92, 24), "Copy", 0, "Copies the settings of all zones for another piece: colors, pigments and switches.")) zones_copy();
    if (button(mui_r(X + W - 94, 183, 92, 24), "Paste", 0, g_kb ? "Puts the copied settings on this piece's zones (Ctrl + V)." : "Puts the copied settings on this piece's zones (hold L3).")) zones_paste();
    for (u32 i = 0; i < NZ; i++) {
        MuiRect r = mui_r(x + 34 + 30.8f * (float)i, y, 28, 27); int h = hot(r); char d[3] = {(char)('0' + i), 0, 0}; if (i > 9) { d[0] = '1'; d[1] = (char)('0' + i - 10); }
        g_box(r.x - 1, r.y - 1, r.w + 2, r.h + 2, g_zone == i ? G_KEY : h ? 0xFFFFFFFFu : G_BLACK); g_box(r.x + 1, r.y + 1, r.w - 2, r.h - 2, im(sval(i), g_col[i] & C_SET ? 1 : 0.35f));
        if (i) { mui_text(r.x + 13.5f, r.y + 6, 14, G_BLACK, MUI_CENTRE, d); mui_text(r.x + 12.5f, r.y + 5, 14, 0xFFFFFFFFu, MUI_CENTRE, d); } else mui_text(r.x + 12.5f, r.y + 5, 14, g_col[0] & C_SET ? G_BLACK : 0xFFFFFFFFu, MUI_CENTRE, "-");
        if (press(r, i ? "Paint goes into this zone. Every zone has its own color." : "Takes paint off. Its color is for everything unpainted.")) pick_zone(i);
    }
    if (press(mui_r(x, y, 31, 27), "The zone before.")) pick_zone(g_zone ? g_zone - 1 : NZ - 1); if (press(mui_r(x + w - 31, y, 31, 27), "The next zone.")) pick_zone((g_zone + 1) % NZ);
    key(x, y + 2, 22, MUI_BTN_L1); key(x + w - key_w(22, MUI_BTN_R1), y + 2, 22, MUI_BTN_R1);
    MKey *mk = &g_mk[g_zone]; int mo = MO && (mk->key & K_ON); if (!mo) g_side = g_pick = 0;
    TK(6); y = g_head(X, 256, W, mo ? g_side ? "Color of the other pixels" : "Color of the matched pixels" : g_zone ? "Color of this zone" : "Color of the unpainted rest");
    int up = !g_side && (g_pz[g_zone] & 0x80) != 0;
    if (row(mui_r(X, y - 6, W, 30), "Use pigment", up, "On: a pigment from your list. Off: one plain color.") && g_state == 2) {
        if (g_side) g_msg = "Only the matched pixels can use a pigment."; else {
        act_begin(); g_pz[g_zone] ^= 0x80; up ^= 1; g_col[g_zone] = cval(g_zone) | C_KEEP | (up ? C_SET : 0);
        if (up && !pig_on(g_pz[g_zone])) { g_pz[g_zone] = 0x80; for (u32 i = 0; i < NPIG; i++) if (g_pig[i].n) { g_pz[g_zone] = (u8)(0x81 + i); break; } }
        g_colw = 1; }
    }
    y += 30;
    if (up) { int r = pig_pick(x, y, w, g_pz[g_zone]); if (r < 0) { apply_now(); tex_drop(); pig_open(1); return; } if (r && g_state == 2) { act_begin(); g_pz[g_zone] = (u8)(0x80 + r); g_col[g_zone] = cval(g_zone) | C_SET | C_KEEP; g_colw = 1; } }
    else if (picker_h(x, y, w, 92) && g_state == 2) {
        if (g_click) act_begin(); u32 c = hsv(g_h, g_s, g_v) | C_SET | C_KEEP; g_colw = 1;
        if (g_side) mk->rest = c | (rval(mk) & C_WHITE); else g_col[g_zone] = c | (cval(g_zone) & (C_WHITE | C_INV | C_GLOW));
    }
    TK(7); y += 124; u32 cc = cval(g_zone), rc = rval(mk);
    if (g_side) { if (row(mui_r(X, y, H2, 30), "Apply color", (rc & C_SET) != 0, "On: the other pixels get this color too. Off: they stay as the game has them.") && g_state == 2) { act_begin(); mk->rest = (rc | C_KEEP) ^ C_SET; g_colw = 1; } }
    else if (row(mui_r(X, y, H2, 30), "Apply color", (g_col[g_zone] & C_SET) != 0, "Puts this zone's color on the piece, or shows the game's own. The color is kept.") && g_state == 2) { act_begin(); g_col[g_zone] = (cc | C_KEEP) ^ C_SET; g_colw = 1; }
    static const char *const GN[4] = {"Off", "Soft", "Medium", "Strong"}; u32 gl = GLOW(cc);
    if (!WO) { row_off(mui_r(X + 213, y, H2, 30), "Glow"); row_off(mui_r(X, y + 30, H2, 30), "Whiteout"); row_off(mui_r(X + 213, y + 30, H2, 30), "Invert"); }
    else if (mo) {
    if (row_v(mui_r(X + 213, y, H2, 30), "Color for", g_side ? "The rest" : "Matched", "Which pixels of the zone the color above is for.")) { g_side ^= 1; to_hsv(g_side ? rc : cc); }
    if (row(mui_r(X, y + 30, H2, 30), "Whiteout", !g_side || (rc & C_WHITE), "For the rest. On: a clean color. Off: the color tints what is there.") && g_state == 2) {
        if (!g_side) g_msg = "Matched pixels always get a clean color."; else { act_begin(); mk->rest = (rc | C_KEEP) ^ C_WHITE; g_colw = 1; }
    }
    if (row(mui_r(X + 213, y + 30, H2, 30), "Swap", (mk->key & K_SWAP) != 0, "Colors everything that does not match instead.") && g_state == 2) { act_begin(); mk->key ^= K_SWAP; g_colw = 1; }
    } else {
    if (row_v(mui_r(X + 213, y, H2, 30), "Glow", GN[g_zone ? gl : 0], g_zone ? "Light in this zone's color on top of it. Works with a pigment and with Apply color off." : "Only a painted zone can glow.") && g_state == 2) {
        if (!g_zone) g_msg = "Only a painted zone can glow. Paint a zone first.";
        else { act_begin(); u32 q = (gl + 1) & 3; g_col[g_zone] = ((cc | C_KEEP) & ~C_GLOW) | q << 28; g_colw = 1; if (!q || !gl) changed(); }
    }
    cc = cval(g_zone);
    if (row(mui_r(X, y + 30, H2, 30), "Whiteout", (cc & C_WHITE) != 0, "On: a clean color. Off: the color tints what is there.") && g_state == 2) { act_begin(); g_col[g_zone] = (cc | C_KEEP) ^ C_WHITE; g_colw = 1; }
    int iv = (cc & C_WHITE) && (cc & C_INV);
    if (row(mui_r(X + 213, y + 30, H2, 30), "Invert", iv, "Whiteout with light and dark swapped.") && g_state == 2) { act_begin(); g_col[g_zone] = iv ? cc & ~C_INV : cc | C_KEEP | C_INV | C_WHITE; g_colw = 1; }
    }
    if (!MO) row_off(mui_r(X, y + 60, W, 30), "Match color");
    else if (row(mui_r(X, y + 60, mo ? H2 : W, 30), "Match color", mo, mo ? "Colors only the pixels close to the picked color." : "Colors only the pixels close to a color you pick on the piece, inside this zone.") && g_state == 2) {
        cc = cval(g_zone); act_begin(); mk->key ^= K_ON; g_side = g_pick = 0; to_hsv(cc); g_colw = 1;
        if (mk->key & K_ON) { if (GLOW(cc) && g_zone) changed(); g_col[g_zone] = (cc & ~(C_GLOW | C_INV)) | C_KEEP | C_SET; if (!mk->lim) mk->lim = KLIM; if (!(mk->key & K_HAS)) { g_pick = 1; g_msg = "Now pick a color on the piece."; } }
    }
    if (mo) {
        if (button(mui_r(X + 217, y + 62, H2 - 8, 26), g_pick ? "Click the piece..." : "Pick color", (int)g_pick, "Then press on the color to change, on the piece.") && g_state == 2) g_pick ^= 1;
        g_box(X + 217, y + 62, 26, 26, G_BLACK); if (mk->key & K_HAS) g_box(X + 219, y + 64, 22, 22, im(key_seen(g_zone), 1));
        int a = reach(mui_r(X, y + 90, H2, 30), 4, "Color reach", mk->lim & 127, "How far a pixel's hue may be from the picked color."), b = reach(mui_r(X + 213, y + 90, H2, 30), 5, "Light reach", mk->lim >> 8 & 127, "How much lighter or darker than the picked color a pixel may be.");
        if (g_state == 2 && (g_drag == 4 || g_drag == 5) && g_click) act_begin();
        if (g_state == 2 && ((u32)a != (mk->lim & 127) || (u32)b != (mk->lim >> 8 & 127))) { mk->lim = (mk->lim & ~0x7F7Fu) | (u32)a | (u32)b << 8; g_colw = 1; }
    } else y = g_head(X, y + 96, W, "View") - 130;
    y += 124;
    if (row_k(mui_r(X, y, H2, 30), "Colors only", (int)g_flat, MUI_BTN_PLUS, "Hides the textures so every zone stands out.")) g_flat ^= 1;
    if (row_k(mui_r(X + 213, y, H2, 30), "Lock view", (int)g_lockv, MUI_BTN_MINUS, "Zoomed in, the piece stays still while the pointer moves.")) lock_view();
    if (row_v(mui_r(X, y + 30, W, 30), "Armor", g_view == 2 ? "Target set" : "On", "The target set from the Transmog page can be painted too.")) { apply_now(); tex_drop(); g_view = g_view == 2 ? 0 : 2; looks_changed(); g_state = 0; g_msg = ""; }
    if (button_k(mui_r(x, y + 66, w, 30), "Close", MUI_BTN_CANCEL, "Leaves the painter. Everything is kept.")) { page_close(); return; }
    if (g_colw && (!g_drag || ((u32)(g_t * 20) & 1))) { g_colw = 0; if (g_state == 2 && !g_dirty && !store(0)) g_msg = "The color could not be kept."; else if (g_dirty) g_colw = 1; }
#ifdef ZP_TEST   // left on the d-pad: the next look of the list on the hunter; right: the view with the cut-out rule of 0.26 or with ours
    { static u32 k, wl, wr; if (in->dx > 0 && !wr && ZP_DYE + 0) { static const u32 D_[] = {0xC81414, 0x2850E6, 0xE6C828, 0xFFFFFF}; static u32 q; u32 v = D_[q++ & 3], in_ = U32(pl, 0x13C4); for (u32 s = 0; s < 5; s++) cust_col(pl, in_, s, v); forge_log(1, "[zonepaint] TEST dye %X, was %X", v, g_dye[0]); } else if (in->dx > 0 && !wr) { g_told ^= 1; tex_drop(); forge_log(1, "[zonepaint] TEST old rule %u", g_told); }
      if (in->dx < 0 && !wl && g_cs3 >= 0) { u32 i = k++ % (sizeof TL / sizeof *TL), id = 0; for (u32 q = 1; q < 4096 && !id; q++) { u32 o = gear(TL[i].p + 1u, q); if (o && vc_(o, 0x30) == TL[i].m) id = q; }
        forge_log(1, "[zonepaint] TEST look %u: %s %u, sex %u, gear %u", i, PF[TL[i].p], TL[i].m, TL[i].sex, id); if (id) { apply_now(); tex_drop(); Look *l = &g_ch3[g_cs3].a[0][TL[i].p]; l->id = (u16)id; l->sex = TL[i].sex; l->on = 1; l->nh = nhash(gear_name(TL[i].p, id)); g_lsave = 60; looks_changed(); go_slot(P2S[TL[i].p]); g_state = 0; } }
      wl = in->dx < 0; wr = in->dx > 0; }
#endif
#ifdef ZP_TEST   // test builds only (NODROP=1: textures held on purpose while the game frees them): up on the d-pad puts the next weapon class into the hunter's hands (its model alone, not the item)
    // down: 120 loads in a row with the weapon on show, every third one a change of class
    { static u32 k, at, auto_n, seen; static const u8 CL[14] = {7, 2, 3, 4, 6, 0, 8, 9, 10, 11, 12, 13, 14, 1}, MD[14] = {ZP_MODEL, 3, 3, 4, 3, 3, 5, 3, 4, 3, 3, 3, 4, 3};
      u32 go = in->dy < 0; static u32 wd; if (in->dy > 0 && !wd) { g_topen ^= 4; forge_log(1, "[zonepaint] TEST sticks open %u", g_topen); } wd = in->dy > 0;
      if (auto_n && !g_step && !at) { if (g_state != 2) { seen = 0; if (g_slot != 7) go_slot(7); } else if (++seen > 12) { seen = 0; auto_n--; if (auto_n % 3 == 0) go = 1; else { tex_drop(); reload(7); } if (auto_n % 20 == 0) forge_log(1, "[zonepaint] TEST %u loads left", auto_n); } }
      if (go && !g_step && !at) { go_slot(0); if (!NODROP) tex_drop(); at = WAIT + 1; }
      if (at && !--at && ok(U32(pl, 0x13C4))) { u32 i = k++ % 14; U8(U32(pl, 0x13C4), 0x4D4) = CL[i]; u32 (*rq)(u32, u32, u32) = (u32 (*)(u32, u32, u32))(T + OFF_REQ); u32 a = rq(pl, 7, MD[i]), b = rq(pl, 8, MD[i]); forge_log(1, "[zonepaint] TEST class %u model %u: %u %u", CL[i], MD[i], a, b); } }
#endif
    // short cuts
    if (g_state == 2 && in->pressed[MUI_BTN_WEST]) undo();
    { static float l3;   // L3: a tap copies, holding it pastes; with R3 it closes the page
      if (g_kb) { l3 = 0; if (forge_input_isKeyDown(224) || forge_input_isKeyDown(228)) { if (forge_input_isKeyPressed(6)) zones_copy(); if (forge_input_isKeyPressed(25)) zones_paste(); } }
      else { if (in->pressed[MUI_BTN_L3]) l3 = 0.001f; if (in->held[MUI_BTN_R3]) l3 = 0; if (l3 > 0) { if (!in->held[MUI_BTN_L3]) { l3 = 0; zones_copy(); } else if ((l3 += g_dt) > 0.5f) { l3 = 0; zones_paste(); } } } }
    if (in->pressed[MUI_BTN_MINUS]) lock_view();
    if (in->pressed[MUI_BTN_PLUS]) g_flat ^= 1;
    if (in->pressed[MUI_BTN_NORTH]) g_tool ^= 1;
    if (in->pressed[MUI_BTN_L1]) pick_zone(g_zone ? g_zone - 1 : NZ - 1); if (in->pressed[MUI_BTN_R1]) pick_zone((g_zone + 1) % NZ);
    if (g_held && !g_step) { g_held = 0; if (g_state == 2) g_msg = "Kept. Someone else here uses the same model, so it shows after the next loading screen."; }
    TK(8);
    Hint hk[7] = {{MUI_GLYPH_LSTICK, -1, "Pointer"}, {MUI_BTN_CONFIRM, -1, g_pick ? "Pick this color" : at >= 0 && (g_stroke ? !g_put : !g_zone || full_tool((u32)at)) ? "Unpaint" : "Paint"}, {MUI_GLYPH_RSTICK, -1, "Turn"}, {MUI_BTN_L2, MUI_BTN_R2, "Zoom"}, {MUI_BTN_R3, -1, "Reset view"}, {MUI_BTN_L1, MUI_BTN_R1, "Zone"}, {MUI_BTN_L3, -1, g_kb ? "Copy, Ctrl V: Paste" : "Copy, hold: Paste"}}; strip(hk, 7, g_step || g_dirty ? "Putting it on..." : 0);
    if (g_pick && pxs > 1) { g_box(g_px + 18, g_py + 14, 44, 44, G_BLACK); g_box(g_px + 20, g_py + 16, 40, 40, im(pxs, 1)); }
    pointer_draw(g_zone ? im(sval(g_zone), 1) : 0xFFFFFFFFu);
    if (g_dirty && !g_holdb && (g_apply -= g_dt) <= 0) apply_now();
    if (in->pressed[MUI_BTN_CANCEL]) { if (g_pick) { g_pick = 0; g_msg = ""; } else page_close(); }
}
// A town character of another mod can open the page (hubnpc.nro, when it is there): op 1 opens it, op 0 asks whether it is up.
extern void hubnpc_action(const char *name, int (*fn)(int op)) __attribute__((weak));
static u32 g_ask;   // 1 the painter, 2 the pigments, 3 customization
static int page_op(int op) { if (op == 1) g_ask = 1; return g_open || g_ask; }
static int pig_op(int op) { if (op == 1) g_ask = 2; return g_open || g_ask; }
static int look_op(int op) { if (op == 1) g_ask = 4; return g_open || g_ask; }
static int cust_op(int op) { if (op == 1) g_ask = 3; return g_open || g_ask; }
#include "boxmenu.h"
#include "shellmage.h"
// The game's own screen parts (prompts, map, gauges) stay out of sight while a page is up: each layout is drawn by 0x919CFC(layout, context).
static void *g_olay;
void lay_hook(u32 l, u32 c) { if (!g_open) ((void (*)(u32, u32))g_olay)(l, c); else back_draw(l, c); }
EXPORT void forge_onImGuiFreeRender(void) {
    static u32 was; u32 st = forge_input_isDown(MUI_FB_LS) && forge_input_isDown(MUI_FB_RS), tog = (st && !was && (!hubnpc_action || ZP_ANY)) || forge_input_isKeyPressed(65); was = st;   // L3 + R3, or F8
    if (!mui_frame_begin(g_dt)) return;
    device(); { u32 k = g_pad ? g_pad : mhgu_pad_type & 3; mui_set_glyphs(k ? (int)k - 1 : 0); }
    if (forge_graphics_isMenuOpen() || !g_loaded) return;
    u32 pl = hunter();
#ifdef ZP_TEST
    { static u32 k; static const u8 Q_[4] = {4, 1, 3, 2}; if (!g_open && tog && pl && ZP_OPEN != 0) g_ask = Q_[k++ & 3]; if (!g_open && tog && pl && g_topen) g_ask = g_topen; }
#endif
    if (!g_open && !g_ask && g_smback) { g_smback = 0; if (pl) { g_ask = 5; g_smpage = 1; } }   // (back to his list)
    if (!g_open) { if ((tog || g_ask) && pl) { if (g_ask == 2) pig_open(0); else if (g_ask == 4) tm_open(pl); else if (g_ask == 3) cust_open(pl); else if (g_ask == 5) g_open = 5; else { g_open = 1; g_state = 0; } g_msg = ""; g_view = 0; mui_set_theme(&GAME_THEME); font_open(); mui_open(); } g_ask = 0; return; }
    if (!pl) { if (g_open > 2) cust_end(0); tm_close(); g_open = 0; tex_drop(); font_close(); mui_close(); return; }
    if (tog) { if (g_open > 2) cust_end(pl); tm_close(); page_close(); return; }
    if (g_open == 2) { pig_page(); return; }
    if (g_open == 3) { cust_page(pl); return; }
    if (g_open == 4) { tm_page(pl); return; }
    if (g_open == 5) { sm_page(); return; }
#ifdef TIMING
    tk(0); draw_page(pl); tk(9); if (++g_tn == 300) { for (int i = 1; i < 11; i++) forge_log(1, "[zonepaint] step %d: %u us", i, (u32)g_ts[i] / 300 * 10 / 192); g_tn = 0; for (int i = 0; i < 12; i++) g_ts[i] = 0; }
#else
    draw_page(pl);
#endif
}
EXPORT void forge_onUpdate(float dt) {
    g_dt = dt > 0 && dt < 0.2f ? dt : 0.016f; g_t += g_dt; if (g_t > 1000) g_t = 0; g_ms += (u32)(g_dt * 1000 + 0.5f);
    if (!g_loaded) { load(); return; }
    reload_step(); sm_step();
#ifdef ZP_TEST
    net_test();
#endif
    u32 pl = hunter(), pv = menu_hunter(); body_all(pl, pv); looks_step(pl); net_step(pl); style_step(pl); vw_step(pl); live_step(pl); if (g_open == 4 && pl) tm_step(pl); if (pl && pl == g_cpl) { cust_step(pl); } for (u32 i = 0; i < 9; i++) if (paints(i)) { if (pl) colour(pl, i, 0, 0); if (pv) colour(pv, i, 9, 0); for (u32 r = 2; pl && r < 6; r++) { u32 o = row_pl(r); if (o) colour_other(o, i); } } for (u32 r = 0; g_unpig && r < 6; r++) if (g_unpig >> r & 1) { u32 o = row_pl(r); if (!o) g_unpig &= ~(1u << r); else if (ok(U32(o, 0x13C4)) && parts_free(o)) { g_unpig &= ~(1u << r); GF(0x289AE0u, o); } }   // (the game's own paint does not run every frame everywhere)
    if (g_save && !--g_save && !save()) g_save = 120;
    if (g_livesave && !--g_livesave && !save_live()) g_livesave = 120;
    if (g_psave && !--g_psave && !save_pig()) g_psave = 120;
    if (g_bsave && !--g_bsave && !save_body()) g_bsave = 120;
    if (g_lsave && !--g_lsave && !save_looks()) g_lsave = 120;
}
// Forge's own plugin menu: what is set once
extern unsigned char igTreeNode_Str(const char *s); extern void igTreePop(void); extern unsigned char igRadioButton_Bool(const char *s, unsigned char on); extern void igSameLine(float x, float w); extern void igTextUnformatted(const char *s, const char *e);
EXPORT void forge_onImGuiRender(void) {
    static const char *const PN[4] = {"Automatic##zp", "PlayStation##zp", "Xbox##zp", "Switch##zp"}, *const FN[4] = {"No controller seen yet: PlayStation is shown.", "In use now: PlayStation", "In use now: Xbox", "In use now: Switch"};
    if (!igTreeNode_Str("Zone Painter")) return;
    igTextUnformatted("Controller buttons shown in the painter", 0);
    for (u32 i = 0; i < 4; i++) { if (i) igSameLine(0, -1); if (igRadioButton_Bool(PN[i], g_pad == i)) { g_pad = i; g_save = 60; } }
    if (!g_pad) igTextUnformatted(FN[mhgu_pad_type & 3], 0);
    igTreePop();
}
EXPORT void forge_onImGuiInit(void *a, void *b, void *c) { (void)a; (void)b; (void)c; }
EXPORT void forge_onLoad(u8 *param) {
    ((u16 *)param)[0] = 0; ((u16 *)param)[1] = 1; ((u16 *)param)[2] = 0;
    const char *nm = "Zone Painter"; int i = 0; for (; nm[i]; i++) param[6 + i] = (u8)nm[i]; param[6 + i] = 0;
}
EXPORT void forge_onInit(void) {
    for (u32 i = 0; i < NC; i++) g_c[i].d = g_cd[i];
    for (u32 i = 0; i < NW; i++) { g_w[i].in = g_wd[i].in; g_w[i].out = g_wd[i].out; g_w[i].cap = sizeof g_wd[i].out; }
    T = forge_mem_getMainTextAddr();
    for (u32 i = 0; i < 40; i++) g_vt[i] = (u32)st_other;
    g_vt[0x28 / 4] = (u32)st_tell; g_vt[0x34 / 4] = (u32)st_read; g_vt[0x4C / 4] = (u32)st_len; g_vt[0x50 / 4] = (u32)st_seek;
    static const u32 at[18] = {OFF_MOD, OFF_MRL, OFF_REQ, OFF_PAINT, OFF_LITE, 0x919CFCu, 0x26F228u, 0x53AE0Cu, 0xB0B2A8u, 0x13F060u, 0x268808u, 0x288D10u, 0x3E1208u, 0x5C1FA4u, 0x717DCCu, 0x714E34u, 0x713DB8u, 0x3066FCu}; void *const fn[18] = {(void *)mod_hook, (void *)mrl_hook, (void *)req_hook, (void *)paint_hook, (void *)lite_hook, (void *)lay_hook, (void *)dcol_hook, (void *)put_hook, (void *)creator_hook, (void *)piece_hook, (void *)sexq_hook, (void *)part_hook, (void *)prev_hook, (void *)bxlm_hook, (void *)bxlist_hook, (void *)bxhelp_hook, (void *)bxupd_hook, (void *)pupd_hook};
    void **const org[18] = {&g_o[0], &g_o[1], &g_oreq, &g_op[0], &g_op[1], &g_olay, &g_o_dcol, &g_o_put, &g_o_cr, &g_o_piece, &g_o_sexq, &g_o_part, &g_o_prev, &g_o_bxlm, &g_o_bxlist, &g_o_bxhelp, &g_o_bxupd, &g_o_pupd}; u32 good = 0;
    for (u32 i = 0; i < 18; i++) good += forge_hook_create((void *)(T + at[i]), fn[i], org[i]).target != 0;
    mui_block_install(); if (!hubnpc_action) sm_install();   // (hubnpc.nro brings him itself)
    if (hubnpc_action) { hubnpc_action("Zone Painter", page_op); hubnpc_action("Pigments", pig_op); hubnpc_action("Customization", cust_op); hubnpc_action("Transmog", look_op); }
    forge_log(good == 18 ? 1 : 2, "[zonepaint] " VERSION ": %u of 18 hooks", good);
}
