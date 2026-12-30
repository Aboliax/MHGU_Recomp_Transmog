// Whiteout: an engine module for MHGU Recomp. A transmog plugin can ask for a material's texture in grey, so that the tint it
// writes gives a clean colour with only the texture's shading left.
//
// The request travels in the material's own pigment parameter (0x16D = x, R, G, B): no shader of the game reads x and the game
// leaves it 0. 16 <= x < 24 turns the base texture grey, brightened by k = x - 16 (0 = 1.3); 24 <= x < 28 the same with
// light and dark swapped (1 - grey, on the raw light value: swapped by perceived brightness, light cloth goes almost black). 28 <= x < 32 is a light of its own (a surface
// drawn a second time with an additive blend): the picture is only the pigment's color, a little darker where the texture is dark, no lamp,
// shine or fog on it; from 30 on the texture's alpha still cuts it out. 32 <= x < 64: the surface as it is, with light on top;
// the 23 bits behind x's exponent are the light's color, 7 bits each for R, G, B, and 2 for the strength (1-3). Without a request every shader gives
// the same picture as before.
//
// 64 <= x < 128 (0.7): recolors by pixel. The texture's pixels near a key color get a color of their own, with the light and dark they had;
// the others keep theirs or get a second color. The 23 bits behind the exponents of x, y, z, w (y, z, w: the exponent of 1.0, so they
// stay plain numbers) hold all of it, highest bits first:
//     x: key r7 g8 b7, others in grey 1 (their color then is clean, else it is multiplied in)
//     y: new color r8 g8, light reach 7 (0..1)      z: new color b8, others r8, color reach 7 (0..2)
//     w: others g8 b8, softness 6 (0..1), swapped 1 (the ones NOT near the key get the new color)
// The game multiplies y, z, w into the surface as its armor pigment; in this mode that is left out.
//
// How: the port compiles each translated shader through its exported vk_glsl_to_spirv, which only forwards to the function that
// vk_glsl_to_spirv_stage_ex also forwards to (same arguments when there are no defines). The module sends the first to its own
// function, which edits the source text and goes on through the second: no copied machine code, and the port's shader cache sees
// the edited source, so it keeps both versions apart. When either export is missing the module steps aside.
// Some builds of the port have the grey part built in (vk_neutral_patch_fs, same request values, without the swapped kind). There the
// module takes that function's place: same edit, handed back to the port, which compiles it as before.
// A plugin can ask whether the module is there (0.6): it exports one word, and the module writes its version x 10 into it (7: with recoloring by pixel).
//     __attribute__((visibility("default"))) volatile unsigned mhgu_whiteout;   // 0: no shader, the plugin hides what needs it
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "engine_module_api.h"

#define VERSION "0.7"
#define GUEST_BASE 0x10000000000ull   // where the port maps the console's memory
#define FRAGMENT 1
MHGU_ENGINE_MODULE_EXPORT const uint32_t mhgu_engine_module_api = MHGU_ENGINE_MODULE_API;
static const MhguHost *g_host;
typedef uint32_t *(*StageExFn)(const char *, size_t, int, const char *, const char *const *, int, uint64_t, int, size_t *);
static StageExFn g_stage_ex;
static volatile LONG g_count;
static int g_frag = FRAGMENT;

// ---- text edit
// The base texture is the 2D sampler whose r, g, b are multiplied by cbK[0][1], [0][2], [0][3]; cbK[0][0] must be unused.
static int find_reg(const char *blk, const char *end, int comp) {
    char pat[24];
    snprintf(pat, sizeof pat, "= as_u(t[%d]);", comp);
    const char *q = strstr(blk, pat);
    if (!q || q > end) return -1;
    while (q > blk && q[-1] != 'r') q--;
    return q > blk ? atoi(q) : -1;
}
static int mul_by(const char *src, int reg, int comp, int *cb) {
    char a[32];
    snprintf(a, sizeof a, "(as_f(r%d) * as_f(cb", reg);
    for (const char *p = src; (p = strstr(p, a)); p++) {
        int k, c0, c1;
        if (sscanf(p + strlen(a), "%d[%d][%d]", &k, &c0, &c1) == 3 && !c0 && c1 == comp && (*cb < 0 || *cb == k)) { *cb = k; return 1; }
    }
    return 0;
}
static int find_base(const char *src, int *cb) {
    for (const char *p = src; (p = strstr(p, "{ vec4 t = texture(t")); p++) {
        int tn = atoi(p + 20), k = -1;
        const char *end = strchr(p, '}');
        char s[48];
        if (!end) break;
        snprintf(s, sizeof s, "uniform sampler2D t%d;", tn);
        if (!strstr(src, s)) continue;
        int r = find_reg(p, end, 0), g = find_reg(p, end, 1), b = find_reg(p, end, 2);
        if (r < 0 || g < 0 || b < 0 || !mul_by(src, r, 1, &k) || !mul_by(src, g, 2, &k) || !mul_by(src, b, 3, &k)) continue;
        snprintf(s, sizeof s, "cb%d[0][0]", k);
        if (strstr(src, s)) continue;
        snprintf(s, sizeof s, "uvec4 cb%d[", k);
        if (!strstr(src, s)) continue;
        *cb = k;
        return tn;
    }
    return -1;
}
// the first function that holds shader code: the port may have wrapped the game's main()
static const char *first_main(const char *src) {
    static const char *const N[] = {"void main()", "void hdr_guarded_main()", "void hdr_game_main()"};
    const char *best = NULL;
    for (int i = 0; i < 3; i++) { const char *m = strstr(src, N[i]); if (m && (!best || m < best)) best = m; }
    return best;
}
static char *edit(const char *src) {
    if (!strstr(src, "uniform sampler2D") || strstr(src, "neu_tex(")) return NULL;   // (neu_tex: a host with this built in)
    int cb = -1, tn = find_base(src, &cb);
    const char *at = first_main(src);
    if (tn < 0 || !at) return NULL;
    const char *end = strchr(at, '{'); int dep = 0;   // the bracket that closes it
    for (; end && *end; end++) { if (*end == '{') dep++; else if (*end == '}' && !--dep) break; }
    if (!end || !*end || !strstr(src, "out vec4 c0;")) end = NULL;
    char help[4096], call[32], pig[32], tail[640] = "";
    int hn = snprintf(help, sizeof help,
        "float neu_l = 1.0;\n"
        "uint neu_b(int i) { return cb%d[0][i] & 0x7FFFFFu; }\n"
        "bool neu_on() { return (cb%d[0][0] >> 23) == 133u; }\n"
        "uint neu_p(int c) { return neu_on() ? 0x3F800000u : cb%d[0][c]; }\n"
        "float neu_g(vec3 c) { return dot(c, vec3(0.299, 0.587, 0.114)); }\n"
        "vec2 neu_h(vec3 c, float l) { return vec2(c.r - l, c.b - l) / (l + 0.05); }\n"   // the hue and how strong it is, whatever the light
        "vec3 neu_key(vec3 t) {\n"
        "  uint x = neu_b(0), y = neu_b(1), z = neu_b(2), w = neu_b(3);\n"
        "  vec3 key = vec3(float(x >> 16) / 127.0, float((x >> 8) & 255u) / 255.0, float((x >> 1) & 127u) / 127.0);\n"
        "  vec3 tgt = vec3(float(y >> 15), float((y >> 7) & 255u), float(z >> 15)) / 255.0;\n"
        "  vec3 oth = vec3(float((z >> 7) & 255u), float(w >> 15), float((w >> 7) & 255u)) / 255.0;\n"
        "  float rl = float(y & 127u) / 127.0, rc = float(z & 127u) / 63.5, soft = 0.02 + float((w >> 1) & 63u) / 126.0;\n"
        "  float l = neu_g(t), kl = neu_g(key), dc = length(neu_h(t, l) - neu_h(key, kl)), dl = abs(l - kl);\n"
        "  float m = (1.0 - smoothstep(rc, rc * (1.0 + soft) + 0.02, dc)) * (1.0 - smoothstep(rl, rl * (1.0 + soft) + 0.02, dl));\n"
        "  if ((w & 1u) != 0u) m = 1.0 - m;\n"
        "  vec3 a = (x & 1u) != 0u ? vec3(min(l * 1.3, 1.0)) * oth : t * oth;\n"
        "  return mix(a, tgt * min(l / max(kl, 0.05), 1.6), m);\n"
        "}\n"
        "vec4 neu_tex(sampler2D s, vec2 uv) {\n"
        "  vec4 t = texture(s, uv);\n"
        "  float x = uintBitsToFloat(cb%d[0][0]);\n"
        "  if (x >= 16.0 && x < 24.0) { float k = x - 16.0; if (k <= 0.0) k = 1.3;\n"
        "    t.rgb = vec3(min(dot(t.rgb, vec3(0.299, 0.587, 0.114)) * k, 1.0)); }\n"
        "  else if (x >= 24.0 && x < 28.0) { float k = x - 24.0; if (k <= 0.0) k = 1.3;\n"
        "    t.rgb = vec3(1.0 - min(dot(t.rgb, vec3(0.299, 0.587, 0.114)) * k, 1.0)); }\n"
        "  else if (x >= 28.0 && x < 64.0) neu_l = 0.3 + 0.7 * min(dot(t.rgb, vec3(0.299, 0.587, 0.114)) * 1.3, 1.0);\n"
        "  if (neu_on()) t.rgb = neu_key(t.rgb);\n"
        "  return t;\n"
        "}\n", cb, cb, cb, cb);
    int cn = snprintf(call, sizeof call, "texture(t%d, ", tn);
    int en = end ? snprintf(tail, sizeof tail, "  { vec4 k = uintBitsToFloat(cb%d[0]); if (k.x >= 28.0 && k.x < 32.0) c0 = vec4(k.yzw * neu_l, k.x < 30.0 ? 1.0 : c0.a);\n"
        "    else if (k.x >= 32.0 && k.x < 64.0) { uint b = cb%d[0][0]; vec3 g = vec3(float((b >> 16) & 127u), float((b >> 9) & 127u), float((b >> 2) & 127u)) / 127.0;\n"
        "      c0.rgb += g * g * neu_l * ((b & 3u) == 1u ? 0.3 : (b & 3u) == 2u ? 0.6 : 1.0); } }\n", cb, cb) : 0;
    char *out = malloc(strlen(src) + (size_t)hn + (size_t)en + 1), *o = out;   // ("neu_tex" is as long as "texture")
    if (!out) return NULL;
    memcpy(o, src, (size_t)(at - src)); o += at - src;
    memcpy(o, help, (size_t)hn); o += hn;
    if (end) { size_t n = (size_t)(end - at); memcpy(o, at, n); memcpy(o + n, tail, (size_t)en); strcpy(o + n + en, end); }
    else strcpy(o, at);
    for (char *p = o; (p = strstr(p, call)); p += cn) memcpy(p, "neu_tex", 7);
    // the armor pigment as the game's code reads it: neu_p(c) for cbK[0][c], c = 1..3 (never longer)
    int pn = snprintf(pig, sizeof pig, "cb%d[0][", cb);
    for (char *p = o; (p = strstr(p, pig));) {
        if (p[pn] < '1' || p[pn] > '3' || p[pn + 1] != ']') { p += pn; continue; }
        memcpy(p, "neu_p(", 6); p[6] = p[pn]; p[7] = ')'; memmove(p + 8, p + pn + 2, strlen(p + pn + 2) + 1); p += 8;
    }
    return out;
}

#ifndef WHITEOUT_TEST
// The plugins load after the modules: looked for once a second, on the port's own events and shaders, until one has the word.
static uint32_t (*g_find)(const char *);
static void offer(void) {
    static volatile LONG done; static ULONGLONG looked; ULONGLONG now = GetTickCount64(); uint32_t at;
    if (done || !g_find || now - looked < 1000) return;
    looked = now;
    if (!(at = g_find("mhgu_whiteout")) || InterlockedExchange(&done, 1)) return;
    *(volatile uint32_t *)(GUEST_BASE + at) = 7; g_host->log("[whiteout] a plugin asks for it\n");
}
static bool on_event(void *user, void *e) { (void)user; (void)e; offer(); return true; }
static uint32_t *hook(const char *src, int stage, const char *name, size_t *nwords) {
    offer(); char *e = src && stage == g_frag ? edit(src) : NULL;
    if (e) {
        uint32_t *r = g_stage_ex(e, strlen(e), stage, name, NULL, 0, 0, 0, nwords);
        free(e);
        if (r) { LONG n = InterlockedIncrement(&g_count); if (n == 1 || n % 100 == 0) g_host->log("[whiteout] %ld shaders ready for grey\n", n); return r; }
        g_host->log("[whiteout] an edited shader did not compile, using the game's\n");
    }
    return g_stage_ex(src, strlen(src), stage, name, NULL, 0, 0, 0, nwords);
}
static char *builtin_hook(const char *src, uint64_t fs_hash) {
    (void)fs_hash;
    offer(); char *e = src ? edit(src) : NULL;   // (the port frees it: both use the system's C runtime)
    if (e) { LONG n = InterlockedIncrement(&g_count); if (n == 1 || n % 100 == 0) g_host->log("[whiteout] %ld shaders ready for grey\n", n); }
    return e;
}
static void bye(void) { g_host->log("[whiteout] %ld shaders were edited\n", g_count); }

MHGU_ENGINE_MODULE_EXPORT bool mhgu_engine_module_entry(const MhguHost *host, MhguEngineModule *out) {
    g_host = host;
    HMODULE exe = GetModuleHandleA(NULL);
    unsigned char *f = (unsigned char *)GetProcAddress(exe, "vk_glsl_to_spirv");
    g_stage_ex = (StageExFn)GetProcAddress(exe, "vk_glsl_to_spirv_stage_ex");
    unsigned char *own = (unsigned char *)GetProcAddress(exe, "vk_neutral_patch_fs");
    if (own) f = own;
    if (!f || !g_stage_ex) { host->log("[whiteout] port %s has no shader functions I know, not started\n", host->port_version); return false; }
    unsigned char jmp[12] = {0x48, 0xB8, 0, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0xE0};   // mov rax, hook; jmp rax
    void *h = own ? (void *)builtin_hook : (void *)hook;
    memcpy(jmp + 2, &h, 8);
    DWORD old;
    if (!VirtualProtect(f, sizeof jmp, PAGE_EXECUTE_READWRITE, &old)) { host->log("[whiteout] can't write the port's code, not started\n"); return false; }
    memcpy(f, jmp, sizeof jmp);
    VirtualProtect(f, sizeof jmp, old, &old);
    FlushInstructionCache(GetCurrentProcess(), f, sizeof jmp);
    HMODULE sdl = GetModuleHandleA("SDL3.dll"); g_find = (void *)GetProcAddress(exe, "loader_find_symbol");
    bool (*watch)(bool (*)(void *, void *), void *) = sdl ? (void *)GetProcAddress(sdl, "SDL_AddEventWatch") : NULL;
    if (watch) watch(on_event, NULL);
    host->log("[whiteout] " VERSION " started (port %s%s)\n", host->port_version, own ? ", in place of its own" : "");
    out->name = "Whiteout";
    out->shutdown = bye;
    return true;
}
#endif
