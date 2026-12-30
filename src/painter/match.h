// Match color: inside a zone only the pixels near a picked color take the zone's color, with the light and dark they had; the others keep
// theirs or get a second color. The game shows it through whiteout.c 0.7 (its request and the formula are described there). This file has
// what a zone keeps, the request and the same formula for the painter's own view (matchview.h).
#define K_ON 0x1000000u     // matching is on
#define K_SWAP 0x2000000u   // the pixels NOT near the picked color are meant
#define K_HAS 0x4000000u    // a pixel was picked (struct MKey: remote.h)
#define KLIM (38u | 52u << 8 | 30u << 16)
static MKey g_mk[NZ], g_unk[UNDO][NZ]; static u32 g_side, g_pick;   // which color the field sets: 0 the matched pixels, 1 the rest; a pixel is being picked
static int mk_same(const MKey *a, const MKey *b) { return a->key == b->key && a->rest == b->rest && a->lim == b->lim; }
#define MO (mhgu_whiteout >= 7)
static int mk_on(u32 c, const MKey *k) { return MO && (c & C_SET) && (k->key & (K_ON | K_HAS)) == (K_ON | K_HAS); }
static u32 rval(const MKey *k) { return k->rest ? k->rest : 0x5A5A64u | C_WHITE; }
static u32 q8(float v, u32 top) { v = v * (float)top + 0.5f; return v < 0 ? 0 : v > (float)top ? top : (u32)v; }
static u32 base_tex(u32 mat);
// The console's graphics library, for the textures of ours and to ask how the game reads its own
static u32 (*g_gpa)(u32 dev, const char *name); static u32 g_dev; static u32 (*g_tfmt)(u32 tex);
EXPORT void forge_onNvnInit(u32 gpa, u32 dev, u32 queue) { (void)queue; g_dev = dev; g_gpa = (u32 (*)(u32, const char *))gpa; if (gpa) g_tfmt = (u32 (*)(u32))g_gpa(dev, "nvnTextureGetFormat"); }
static int tex_lin(u32 mat) {   // 1: the shaders get this material's picture in linear light (an sRGB format)
    u32 t = mat && g_tfmt ? base_tex(mat) : 0, f = t ? g_tfmt(t) : 0;
#ifdef ZP_TEST
    static u32 said; if (f && said != f) { said = f; forge_log(1, "[zonepaint] TEST base picture format %X", f); }
#endif
    return f >= 0x45 && f <= 0x48;
}
static float lin8(u32 b) { float c = (float)b * (1.0f / 255); return c * (c * (c * 0.305306011f + 0.682171111f) + 0.012522878f); }
static float texel(u32 b, int lin) { return lin ? lin8(b) : (float)b * (1.0f / 255); }
static void mk_pack(const MKey *k, const float *tgt, const float *pig, int lin, u32 *o) {   // the four words of 0x16D
    u32 r = rval(k), rs = r & C_SET, rw = rs && (r & C_WHITE), a[3], t[3]; float key[3];
    for (u32 i = 0; i < 3; i++) { key[i] = texel(k->key >> (16 - 8 * i) & 255, lin); t[i] = q8(tgt[i], 255); float c = (float)(r >> (16 - 8 * i) & 255) * (1.0f / 255); a[i] = q8(rw ? c : rs ? c * pig[i] : pig[i], 255); }
    u32 lc = k->lim & 127, ll = k->lim >> 8 & 127, so = k->lim >> 16 & 63; if (!ll) ll = 1;   // (y is then above 1, which no pigment of the game is: that tells ours from the game's)
    o[0] = 0x42800000u | q8(key[0], 127) << 16 | q8(key[1], 255) << 8 | q8(key[2], 127) << 1 | (rw != 0);
    o[1] = 0x3F800000u | t[0] << 15 | t[1] << 7 | ll;
    o[2] = 0x3F800000u | t[2] << 15 | a[0] << 7 | lc;
    o[3] = 0x3F800000u | a[1] << 15 | a[2] << 7 | so << 1 | (k->key & K_SWAP ? 1 : 0);
}
typedef struct { float key[3], tgt[3], oth[3], rl, rc, soft, kl, hr, hb; u32 grey, swap; } MForm;
static void mk_open(const u32 *w, MForm *f) {   // the words read back as the shader does
    u32 x = w[0] & 0x7FFFFF, y = w[1] & 0x7FFFFF, z = w[2] & 0x7FFFFF, q = w[3] & 0x7FFFFF;
    f->key[0] = (float)(x >> 16) / 127; f->key[1] = (float)(x >> 8 & 255) / 255; f->key[2] = (float)(x >> 1 & 127) / 127; f->grey = x & 1; f->swap = q & 1;
    f->tgt[0] = (float)(y >> 15) / 255; f->tgt[1] = (float)(y >> 7 & 255) / 255; f->tgt[2] = (float)(z >> 15) / 255; f->oth[0] = (float)(z >> 7 & 255) / 255; f->oth[1] = (float)(q >> 15) / 255; f->oth[2] = (float)(q >> 7 & 255) / 255;
    f->rl = (float)(y & 127) / 127; f->rc = (float)(z & 127) / 63.5f; f->soft = 0.02f + (float)(q >> 1 & 63) / 126;
    f->kl = f->key[0] * 0.299f + f->key[1] * 0.587f + f->key[2] * 0.114f; f->hr = (f->key[0] - f->kl) / (f->kl + 0.05f); f->hb = (f->key[2] - f->kl) / (f->kl + 0.05f);
}
static float mk_edge(float r, float soft, float d) { float e = r * soft + 0.02f, t = (d - r) / e; t = t < 0 ? 0 : t > 1 ? 1 : t; return 1 - t * t * (3 - 2 * t); }
static void mk_pixel(const MForm *f, const float *t, float *o) {
    float l = t[0] * 0.299f + t[1] * 0.587f + t[2] * 0.114f, a = (t[0] - l) / (l + 0.05f) - f->hr, b = (t[2] - l) / (l + 0.05f) - f->hb, m = mk_edge(f->rc, f->soft, __builtin_sqrtf(a * a + b * b)) * mk_edge(f->rl, f->soft, fabs_(l - f->kl));
    if (f->swap) m = 1 - m; float g = l * 1.3f, s = l / (f->kl > 0.05f ? f->kl : 0.05f); if (g > 1) g = 1; if (s > 1.6f) s = 1.6f;
    for (int i = 0; i < 3; i++) { float n = (f->grey ? g : t[i]) * f->oth[i]; o[i] = n + (f->tgt[i] * s - n) * m; }
}

