// Zone lists of several hunters on one model, game-free. Everybody who wears a piece shares its model file, so the
// file is split for all of them at once: each combination of zones gets a number of its own (1..31), and cm says which zone that is for whom.
// The colors sit on each hunter's own materials, so everyone keeps their own. Also the packing of a list for the way to the others.
#define NOWN 5u        // whose: 0 the hunter who plays here, 1 + n the others by their number in the session
#define NCOMB 32u
static u32 zmerge(const u8 *const *lst, const u32 *len, const u32 *own, u32 k, u32 nzone, u8 *o, u32 cap, u8 cm[NCOMB][NOWN]) {   // -> bytes, 0 = they don't go together
    Zon z[NOWN]; const u8 *q[NOWN]; u32 at[NOWN], nc = 1, n = 16, na = 0, nm = 0, tup[NCOMB]; tup[0] = 0; if (!k || k > NOWN) return 0;
    for (u32 i = 0; i < k; i++) { if (!zon_open(&z[i], lst[i], len[i]) || r32(lst[i] + 4) != r32(lst[0] + 4) || r32(lst[i] + 8) != r32(lst[0] + 8)) return 0; }
    static u8 body[0x12000]; u32 bn = 0;
    for (u32 mi = 0; mi < ZMAXMESH; mi++) {
        u32 nt = 0, any = 0; for (u32 i = 0; i < k; i++) { q[i] = 0; const u8 *p = z[i].mesh; for (at[i] = 0; at[i] < z[i].nmesh; at[i]++) { u32 t = r16(p + 2); if (r16(p) == mi) { q[i] = p + 4; if (any && nt != t) return 0; nt = t; any = 1; break; } p += 4 + ((t + 3) & ~3u); } }
        if (!any) continue; if (bn + 8 + nt > sizeof body) return 0; w16(body + bn, mi); w16(body + bn + 2, nt); bn += 4; nm++;
        for (u32 t = 0; t < nt; t++) {
            u32 v = 0, c = 0; for (u32 i = 0; i < k; i++) if (q[i] && q[i][t] < nzone) v |= (u32)q[i][t] << (5 * i);
            while (c < nc && tup[c] != v) c++; if (c == nc) { if (nc == NCOMB) return 0; tup[nc++] = v; } body[bn++] = (u8)c;
        }
        while (bn & 3) body[bn++] = 0;
    }
    if (cap < 16) return 0; w32(o, 0x314E4F5A); w32(o + 4, r32(lst[0] + 4)); w32(o + 8, r32(lst[0] + 8));
    for (u32 c = 1; c < nc; c++) {   // its surfaces: those every one of its zones names
        u32 f = 0; while (!(tup[c] >> (5 * f) & 31)) f++;
        for (u32 a = 0; a < z[f].nadd; a++) {
            const u8 *s = z[f].add + 128 * a; if (r32(s + 124) != (tup[c] >> (5 * f) & 31)) continue; u32 all = 1;
            for (u32 i = f + 1; i < k && all; i++) { u32 w = tup[c] >> (5 * i) & 31, hit = !w; for (u32 b = 0; b < z[i].nadd && !hit; b++) hit = r32(z[i].add + 128 * b + 124) == w && same(z[i].add + 128 * b, s); all = hit; }
            if (!all) continue; if (na == 64 || n + 128 > cap) return 0; cp(o + n, s, 124); w32(o + n + 124, c); n += 128; na++;
        }
    }
    if (n + bn > cap) return 0; cp(o + n, body, bn); w16(o + 12, na); w16(o + 14, nm);
    memset(cm, 0, NCOMB * NOWN); for (u32 c = 1; c < nc; c++) for (u32 i = 0; i < k; i++) cm[c][own[i]] = (u8)(tup[c] >> (5 * i) & 31);
    return n + bn;
}
static int zon_clean(u8 *b, u32 n, u32 nzone) {   // a list that came from somebody else: only what the split can take
    Zon z; if (n > 0x12000 || !zon_open(&z, b, n)) return 0;
    for (u32 a = 0; a < z.nadd; a++) { u8 *s = b + 16 + 128 * a; s[120] = 0; u32 v = r32(s + 124); if (!s[0] || !v || v >= nzone) return 0; }
    u32 o = 16 + 128 * z.nadd; for (u32 i = 0; i < z.nmesh; i++) { u32 t = r16(b + o + 2); for (u32 j = 0; j < t; j++) if (b[o + 4 + j] >= nzone) return 0; o += 4 + ((t + 3) & ~3u); }
    return o == n;
}
static u32 rl_pack(const u8 *s, u32 n, u8 *o, u32 cap) {   // c < 128: c + 1 bytes as they are; else c - 125 (3..130) times the next one. 0 = no room
    u32 w = 0, i = 0, l = 0;   // l: where the bytes not written yet begin
    while (i <= n) {
        u32 r = 0; if (i < n) { r = 1; while (r < 130 && i + r < n && s[i + r] == s[i]) r++; }
        if (r >= 3 || i == n) {
            while (l < i) { u32 k = i - l > 128 ? 128 : i - l; if (w + 1 + k > cap) return 0; o[w++] = (u8)(k - 1); cp(o + w, s + l, k); w += k; l += k; }
            if (i == n) break; if (w + 2 > cap) return 0; o[w++] = (u8)(r + 125); o[w++] = s[i]; i += r; l = i;
        } else i += r;
    }
    return w;
}
static u32 rl_unpack(const u8 *s, u32 n, u8 *o, u32 cap) {
    u32 w = 0, i = 0; while (i < n) { u32 c = s[i++], k = c < 128 ? c + 1 : c - 125; if (w + k > cap || (c < 128 ? i + k > n : i >= n)) return 0; if (c < 128) { cp(o + w, s + i, k); i += k; } else { memset(o + w, s[i++], k); } w += k; }
    return w;
}
