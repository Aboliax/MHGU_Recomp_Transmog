// The Suggest zones button: finds the piece's file, reads its pictures a bit every frame (large ones take a second), then suggest.h makes the zones.
#include "suggest.h"
static struct { u32 st, gen, n, off[24], cs[24], sz[24]; u8 mats[24][64], done[24], skin[64]; char path[64]; u32 fr; } g_sg;   // st: 1 reading the pictures
static u32 sg_rd(u32 off, u8 *b, u32 n) { return (u32)file_at(g_sg.path, off, b, n); }
static int sg_file(void) {   // g_nm -> its file's pictures, by material. 0 = none found (the zones then go by shape alone)
    char *q = g_sg.path; const char *s = g_nm; u32 d = 0, l = 0; while (s[l]) l++; u32 e = l; while (e && s[e - 1] >= '0' && s[e - 1] <= '9') e--; for (u32 i = e; i < l; i++) d = d * 10 + (u32)(s[i] - '0'); if (e == l || l < 6 || d > 9999) return 0;
    q = cat_(q, "app:/nativeNX/arc/");
    if (Weap) { q = cat_(q, "weapon/w"); *q++ = s[1]; *q++ = s[2]; *q++ = '/'; q = num3(q, d); s += 4; }
    else { q = cat_(q, s[0] == 'f' ? "player/com/f/" : "player/com/m/"); q = num3(q, d); *q++ = '/'; for (u32 i = 2; i < e && i < 8; i++) *q++ = s[i]; *q = 0; }
    cat_(q, ".arc"); u8 h[12]; if (!file_at(g_sg.path, 0, h, 12) || h[0] != 'A' || h[2] != 'C') return 0;
    u32 n = h[6] | h[7] << 8, mi = ~0u; if (n > 24) n = 24; if (!file_at(g_sg.path, 12, g_ivdir, n * 80)) return 0;
    for (u32 i = 0; i < n; i++) { const char *p = (const char *)(g_ivdir + 80 * i), *b = p; for (const char *c = p; c < p + 63 && *c; c++) if (*c == '\\') b = c + 1; if (r32(g_ivdir + 80 * i + 64) == 0x2749C8A8u && streq(b, s)) mi = i; }
    if (mi == ~0u) return 0; const u8 *x = g_ivdir + 80 * mi; u32 cs = r32(x + 68), sz = r32(x + 72) & 0x1FFFFFFFu, of = r32(x + 76), half = sizeof g_io / 2 & ~3u; if (cs > half || sz > half || !file_at(g_sg.path, of, cs == sz ? g_io : g_io + half, cs)) return 0;
    if (cs != sz && inf_inflate(g_io + half, cs, g_io, sz) != (int)sz) return 0;
    for (u32 m = 0; m < M.nmat && m < 64; m++) {
        const char *b = sg_base(g_io, sz, jam(M.mname[m])); if (!b) continue; if (sg_skin(b)) { g_sg.skin[m] = 1; continue; }
        for (u32 i = 0; i < n; i++) { const u8 *c = g_ivdir + 80 * i; if (r32(c + 64) != 0x241F5DEBu || !streq((const char *)c, b)) continue; g_sg.mats[i][m] = 1; g_sg.off[i] = r32(c + 76); g_sg.cs[i] = r32(c + 68); g_sg.sz[i] = r32(c + 72) & 0x1FFFFFFFu; break; }
    }
    return 1;
}
static void sg_show(int again) {   // the zones onto the piece. Again: another number right after, still the same step for Undo
    if (again) { u32 k = (g_una + UNDO - 1) % UNDO; for (u32 i = 0; i < NZ; i++) { g_col[i] = g_unc[k][i]; g_pz[i] = g_unp[k][i]; g_mk[i] = g_unk[k][i]; } } else act_begin();
    u32 n = sg_cut(g_sgk); g_sgl = g_gen; for (u32 z = 1; z <= n; z++) if (!g_col[z]) g_col[z] = cval(z) | C_SET | C_KEEP;
    static char m[96]; char *q = m; if (n > 9) *q++ = '1'; *q++ = (char)('0' + n % 10); cat_(q, n < 2 ? n ? " zone: this piece has only one part." : " zones: there is only bare skin here." : " zones suggested. Fix them with Island and Triangle, or press Undo."); g_msg = m; g_zone = g_zone > n ? 1 : g_zone; pick_zone(g_zone); changed(); g_colw = 1;
}
static int mx_busy(void);
static void sg_go(void) {
    if (g_state != 2 || g_sg.st) return; if (mx_busy()) { g_msg = "Still reading the pictures. Try again in a moment."; return; } if (g_sgl == g_gen && Sgg) { sg_show(1); return; }
    for (u32 i = 0; i < sizeof g_sg; i++) ((u8 *)&g_sg)[i] = 0; int f = sg_file(); sg_begin(g_sg.skin); g_sg.gen = g_gen; g_sg.st = 1; g_sg.n = ~0u; if (!f) forge_log(2, "[zonepaint] suggest: no pictures for %s (%s)", g_nm, g_sg.path); g_msg = "Looking at the piece...";
}
static void sg_num(int d) { u32 k = (u32)((int)g_sgk + d); if (k < 2 || k > NZ - 1) return; g_sgk = k; if (g_state == 2 && g_sgl == g_gen && !g_sg.st) sg_show(1); }
static void sg_frame(void) {
    if (!g_sg.st) return; if (g_state != 2 || g_gen != g_sg.gen) { g_sg.st = 0; if (g_state == 2) g_msg = ""; return; } g_sg.fr++;
    if (g_sg.n != ~0u) { if (sg_more(0x28000)) return; u32 i = g_sg.n; g_sg.done[i] = 1; g_sg.n = ~0u; if (sg_picture()) { sg_colors(g_sg.mats[i], Sglab, Sgt.w, Sgt.h); return; } forge_log(2, "[zonepaint] suggest: picture %u of %s not read (%u)", i, g_nm, Sgt.err); for (u32 m = 0; m < 64; m++) g_sg.mats[i][m] = 0; return; }
    for (u32 i = 0; i < 24; i++) if (g_sg.sz[i] && !g_sg.done[i]) { sg_open(sg_rd, g_sg.off[i], g_sg.cs[i], g_sg.sz[i]); g_sg.n = i; return; }
    u8 no[64]; u32 any = 0; for (u32 m = 0; m < 64; m++) { no[m] = !g_sg.skin[m]; for (u32 i = 0; i < 24; i++) if (g_sg.mats[i][m]) no[m] = 0; any |= no[m]; } if (any) sg_colors(no, 0, 0, 0);
    sg_finish(); g_sg.st = 0; forge_log(1, "[zonepaint] suggest: %s, %u islands, %u parts, %u frames", g_nm, Sgn, Sgg, g_sg.fr); sg_show(0);
}
