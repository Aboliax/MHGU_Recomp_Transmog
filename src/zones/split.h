// Zone split, game-free: builds a MOD with the zoned triangles in meshes and materials of their own, and the MRL with those materials.
// Port of zones/zone-editor.html's buildZones / addMaterials (byte for byte the same output).
// Zone file: "ZON1", u32 index count and vertex bytes of the MOD it was made for (another model: not applied), u16 materials added,
// u16 meshes; per material: char source[124], u32 zone; per mesh: u16 mesh, u16 triangles, u8 zone[triangles] padded to 4.
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned u32;
static u32 r32(const u8 *p) { return p[0] | p[1] << 8 | p[2] << 16 | (u32)p[3] << 24; }
static u32 r16(const u8 *p) { return p[0] | p[1] << 8; }
static void w32(u8 *p, u32 v) { p[0] = (u8)v; p[1] = (u8)(v >> 8); p[2] = (u8)(v >> 16); p[3] = (u8)(v >> 24); }
static void w16(u8 *p, u32 v) { p[0] = (u8)v; p[1] = (u8)(v >> 8); }
static void cp(u8 *d, const u8 *s, u32 n) { while (n--) *d++ = *s++; }
#define ZMAXMESH 128
typedef struct { const u8 *b; u32 n, nadd, nmesh; const u8 *add, *mesh; u32 glow; } Zon;   // glow: a bit per zone (1..31) whose triangles are drawn a second time, adding light; the caller sets it after zon_open
static int zon_open(Zon *z, const u8 *b, u32 n) {
    if (n < 16 || r32(b) != 0x314E4F5A) return 0;
    z->glow = 0; z->b = b; z->n = n; z->nadd = r16(b + 12); z->nmesh = r16(b + 14); z->add = b + 16; z->mesh = b + 16 + 128 * z->nadd;
    u32 o = 16 + 128 * z->nadd;
    for (u32 i = 0; i < z->nmesh; i++) { if (o + 4 > n) return 0; o += 4 + ((r16(b + o + 2) + 3) & ~3u); }
    return o <= n && z->nadd <= 64;
}
static int zname(const u8 *add, char *out) {   // "<source>z<zone>_"
    int k = 0; while (add[k] && k < 120) { out[k] = (char)add[k]; k++; }
    u32 z = r32(add + 124); out[k++] = 'z'; if (z > 9) out[k++] = (char)('0' + z / 10 % 10); out[k++] = (char)('0' + z % 10); out[k++] = '_'; out[k] = 0;
    return k;
}
static int zglow(const Zon *z, u32 a) { u32 k = r32(z->add + 128 * a + 124); return k && k < 32 && z->glow >> k & 1; }   // does added material a have a light twin
static u32 nglow(const Zon *z) { u32 n = 0; for (u32 a = 0; a < z->nadd; a++) n += (u32)zglow(z, a); return n; }   // they come after all the added ones, in the same order
static void gname(const u8 *add, char *out) { int k = zname(add, out); out[k - 1] = 'g'; out[k++] = '_'; out[k] = 0; }   // "<source>z<zone>g_"
static u32 jam(const char *s) { u32 c = ~0u; for (; *s; s++) { c ^= (u8)*s; for (int k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320u ^ c >> 1 : c >> 1; } return c; }
static int same(const u8 *a, const u8 *b) { for (u32 i = 0; i < 124; i++) { if (a[i] != b[i]) return 0; if (!a[i]) return 1; } return 1; }
// one mesh's strips as triangles, only those of zone `want`; returns the indices written (0xFFFF between triangles). seen: bit per zone
static u32 pick(const u8 *ib, u32 cnt, const u8 *zone, u32 ntri, u32 want, u8 *out, u32 cap, u32 *total, u32 *seen) {
    u32 t = 0, w = 0, k = 0, a = 0, b = 0;
    for (u32 i = 0; i < cnt; i++) {
        u32 c = r16(ib + 2 * i);
        if (c == 0xFFFF) { k = 0; continue; }
        if (k >= 2 && a != b && b != c && a != c) {
            u32 z = t < ntri ? zone[t] : 0; t++;
            if (seen && z < 32) *seen |= 1u << z;
            if (out && z == want) {
                if (w + 4 > cap) return ~0u;
                if (w) w16(out + 2 * w++, 0xFFFF);
                int odd = (k - 2) & 1; w16(out + 2 * w++, odd ? b : a); w16(out + 2 * w++, odd ? a : b); w16(out + 2 * w++, c);
            }
        }
        a = b; b = c; k++;
    }
    if (total) *total = t;
    return w;
}
// 0 = leave the model alone (another model, no room, a layout we don't know)
static u32 split_mod(const u8 *d, u32 n, const Zon *z, u8 *o, u32 cap) {
    if (n < 0x84 || r32(d) != 0x00444F4D || r32(d + 0x10) != r32(z->b + 4) || r32(d + 0x18) != r32(z->b + 8)) return 0;
    u32 nm = r16(d + 8), nmat = r16(d + 10), vbsz = r32(d + 0x18), matoff = r32(d + 0x2C), meshoff = r32(d + 0x30), vboff = r32(d + 0x34), iboff = r32(d + 0x38), endoff = r32(d + 0x3C), nbr = r32(d + 0x80);
    u32 bst = meshoff + nm * 0x30;
    if (nm > ZMAXMESH || matoff + nmat * 128 != meshoff || bst + nbr * 0x90 != vboff || iboff > n || endoff > n || iboff + r32(d + 0x10) * 2 > n) return 0;
    static struct { u16 src; u8 zone, moved, twin; } m[ZMAXMESH]; static u32 at_[ZMAXMESH][2]; static const u8 *zm[ZMAXMESH]; static u32 brec[ZMAXMESH];
    u32 nn = nm, r = 0;
    for (u32 i = 0; i < nm; i++) { m[i].src = (u16)i; m[i].zone = 0; m[i].moved = 0; m[i].twin = 0xFF; zm[i] = 0; brec[i] = r; r += d[meshoff + i * 0x30 + 0x25]; }
    if (r != nbr) return 0;
    const u8 *q = z->mesh;
    for (u32 i = 0; i < z->nmesh; i++) {
        u32 mi = r16(q), nt = r16(q + 2), tot = 0, seen = 0;
        if (mi >= nm) return 0;
        const u8 *e = d + meshoff + mi * 0x30;
        pick(d + iboff + 2 * r32(e + 0x18), r32(e + 0x1C), q + 4, nt, 0, 0, 0, &tot, &seen);
        if (tot != nt) return 0;
        if (seen & ~1u) {
            zm[mi] = q; u32 first = 1;
            for (u32 k = 0; k < 32; k++) if (seen >> k & 1) {
                if (first) { m[mi].zone = (u8)k; m[mi].moved = 1; first = 0; }
                else { if (nn >= ZMAXMESH) return 0; m[nn].src = (u16)mi; m[nn].zone = (u8)k; m[nn].moved = 1; m[nn].twin = 0xFF; nn++; }
            }
        }
        q += 4 + ((nt + 3) & ~3u);
    }
    u32 gl = nglow(z), n1 = nn;
    for (u32 i = 0; i < n1 && z->glow; i++) if (m[i].moved && m[i].zone && z->glow >> m[i].zone & 1) { if (nn >= ZMAXMESH) return 0; m[nn] = m[i]; m[nn].twin = (u8)i; nn++; }
    u32 nrec = 0; for (u32 i = 0; i < nn; i++) nrec += d[meshoff + m[i].src * 0x30 + 0x25];
    u32 om = matoff + (nmat + z->nadd + gl) * 128, ob = om + nn * 0x30, ov = ob + nrec * 0x90, oi = ov + vbsz;
    if (oi > cap) return 0;
    cp(o, d, matoff + nmat * 128);
    for (u32 i = 0; i < z->nadd; i++) { u8 *s = o + matoff + (nmat + i) * 128; for (u32 k = 0; k < 128; k++) s[k] = 0; zname(z->add + 128 * i, (char *)s); }
    for (u32 i = 0, g = 0; i < z->nadd; i++) if (zglow(z, i)) { u8 *s = o + matoff + (nmat + z->nadd + g++) * 128; for (u32 k = 0; k < 128; k++) s[k] = 0; gname(z->add + 128 * i, (char *)s); }
    u32 ni = 0; u8 *b = o + ob;
    for (u32 i = 0; i < nn; i++) {
        const u8 *e = d + meshoff + m[i].src * 0x30; u8 *w = o + om + i * 0x30; u32 bf = r32(e + 4), mt = bf >> 12 & 0xFFF, cnt;
        cp(w, e, 0x30);
        if (m[i].moved && m[i].zone) {
            u32 a = 0; for (; a < z->nadd; a++) if (r32(z->add + 128 * a + 124) == m[i].zone && same(z->add + 128 * a, d + matoff + mt * 128)) break;
            if (a == z->nadd) return 0;
            if (m[i].twin != 0xFF) { u32 g = 0; for (u32 k = 0; k < a; k++) g += (u32)zglow(z, k); a = z->nadd + g; w[9] = 2; }   // (drawn with the see-through things)
            w32(w + 4, (bf & ~0xFFF000u) | (nmat + a) << 12);
        }
        if (i >= nm) w[0x26] = (u8)(i + 1);
        u32 nb = e[0x25]; cp(b, d + bst + brec[m[i].src] * 0x90, nb * 0x90); b += nb * 0x90;
        if (m[i].twin != 0xFF) { w32(w + 0x18, at_[m[i].twin][0]); w32(w + 0x1C, at_[m[i].twin][1]); continue; }   // the same triangles
        const u8 *ib = d + iboff + 2 * r32(e + 0x18); u32 room = (cap - oi) / 2 - ni;
        if (m[i].moved) { cnt = pick(ib, r32(e + 0x1C), zm[m[i].src] + 4, r16(zm[m[i].src] + 2), m[i].zone, o + oi + 2 * ni, room, 0, 0); if (cnt == ~0u) return 0; }
        else { cnt = r32(e + 0x1C); if (cnt + 1 > room) return 0; cp(o + oi + 2 * ni, ib, 2 * cnt); }
        w32(w + 0x18, at_[i][0] = ni); w32(w + 0x1C, at_[i][1] = cnt); ni += cnt; w16(o + oi + 2 * ni++, 0xFFFF);
    }
    cp(o + ov, d + vboff, vbsz);
    u32 oe = oi + 2 * ni; if (oe + (n - endoff) > cap) return 0;
    cp(o + oe, d + endoff, n - endoff);
    w16(o + 8, nn); w16(o + 10, nmat + z->nadd + gl); w32(o + 0x10, ni);
    w32(o + 0x30, om); w32(o + 0x34, ov); w32(o + 0x38, oi); w32(o + 0x3C, oe); w32(o + 0x80, nrec);
    return oe + (n - endoff);
}
static u32 split_mrl(const u8 *d, u32 n, const Zon *z, u8 *o, u32 cap) {
    if (n < 0x1C || r32(d) != 0x004C524D) return 0;
    u32 nm = r32(d + 8), mo = r32(d + 0x18), t1 = nm + z->nadd, tot = t1 + nglow(z), len = mo + tot * 0x3C; static u16 src[256]; static u8 ga[64]; for (u32 a = 0, g = 0; a < z->nadd; a++) if (zglow(z, a)) ga[g++] = (u8)a;
    if (tot > 256 || mo + nm * 0x3C > n || len + 16 > cap) return 0;
    cp(o, d, mo);
    for (u32 i = 0; i < tot; i++) {
        u32 s = i;
        u32 k = i < nm ? 0 : i < t1 ? i - nm : ga[i - t1];   // which added one
        if (i >= nm) {
            u32 h = jam((const char *)z->add + 128 * k); for (s = 0; s < nm; s++) if (r32(d + mo + s * 0x3C + 4) == h) break;
            if (s == nm) return 0;
        }
        src[i] = (u16)s; cp(o + mo + i * 0x3C, d + mo + s * 0x3C, 0x3C);
        if (i >= nm) { char nmz[132]; if (i < t1) zname(z->add + 128 * k, nmz); else gname(z->add + 128 * k, nmz); w32(o + mo + i * 0x3C + 4, jam(nmz)); }
        if (i >= t1) { u8 *r = o + mo + i * 0x3C; w32(r + 0x0C, 0xD3B1D18Eu); w32(r + 0x10, 0x7D2F61BBu); w32(r + 0x1C, (r32(r + 0x1C) & 0xFFFFFu) | 0x91900000u); }   // BSAddAlpha, depth test without write, as the game's own see-through materials
    }
#define PAD() while (len & 15) o[len++] = 0
    PAD();
    for (int pass = 0; pass < 2; pass++) for (u32 i = 0; i < tot; i++) {
        const u8 *r = d + mo + src[i] * 0x3C; u32 sz = r32(r + (pass ? 0x30 : 8)), of = r32(r + (pass ? 0x38 : 0x34));
        if (pass && !of) continue;
        if (of + sz > n || of + sz < of || len + sz + 16 > cap) return 0;
        w32(o + mo + i * 0x3C + (pass ? 0x38 : 0x34), len); cp(o + len, d + of, sz); len += sz; PAD();
    }
    w32(o + 8, tot);
    return len;
}
