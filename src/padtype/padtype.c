// Pad type: an engine module for MHGU Recomp that tells plugins which kind of controller is in the player's hands.
//
// The port sees every controller as the console's own, so a plugin can't know whose buttons to draw. SDL does know: this module
// listens to the port's SDL events and, whenever a controller is plugged in or used, asks SDL for its type. A plugin that wants
// it exports one word, and the module writes to it (nothing is hooked, nothing of the game or the port is changed):
//     __attribute__((visibility("default"))) volatile unsigned mhgu_pad_type;   // 0 not known, 1 PlayStation, 2 Xbox, 3 Switch
// Second service (0.2), fast drawing: a plugin's ImGui calls cost about 2 us each, too much for a model's thousands of triangles.
//     unsigned (*volatile mhgu_draw_tris)(void *list, const ImDrawVert *v, unsigned n);
// is filled in here: after ImDrawList_PrimReserve(list, n, n) it copies n vertices (three a triangle) into the list at once.
// Third (0.3), a detailed model's view: placing, sorting, hiding, layering, picking and writing its triangles as native code.
//     unsigned (*volatile mhgu_mesh_view)(void *list, VC *q, unsigned op);   // ../painter/viewcore.h
// With several controllers the one used last counts. Keyboard and mouse are left to the plugin (Forge reports their keys).
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "engine_module_api.h"
#define VERSION "0.4"
#define GUEST_BASE 0x10000000000ull   // where the port maps the console's memory
MHGU_ENGINE_MODULE_EXPORT const uint32_t mhgu_engine_module_api = MHGU_ENGINE_MODULE_API;
enum { EV_JAXIS = 0x600, EV_JBUTTON = 0x603, EV_JADDED = 0x605, EV_AXIS = 0x650, EV_BUTTON = 0x651, EV_ADDED = 0x653 };   // SDL3's event numbers
typedef union { uint32_t type; struct { uint32_t type, reserved; uint64_t time; uint32_t which; uint8_t axis, pad[3]; int16_t value; } a; uint8_t raw[128]; } Ev;
static const MhguHost *g_host;
static int (*g_type_of)(uint32_t);
static const char *(*g_name_of)(uint32_t);
static uint32_t (*g_find)(const char *);
static volatile LONG g_kind;
static uint32_t g_at, g_dat, g_dfn; static ULONGLONG g_looked;

static int kind_of(int t) {   // SDL_GamepadType
    if (t >= 4 && t <= 6) return 1;    // PS3, PS4, PS5
    if (t >= 7 && t <= 11) return 3;   // Switch Pro, Joy-Cons, GameCube
    return 2;                          // Xbox, and everything that isn't known: most pads carry its letters
}
#ifndef PADTYPE_TEST
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32;
#define VB ((uint8_t *)GUEST_BASE)
#include "../painter/viewcore.h"
// ---- fast drawing. The plugin knows a list by a stand-in in the console's memory; the port keeps a table of { real object, stand-in, ... }.
// That table is private, so it is looked for once, and what it gives is checked against the list's own bookkeeping at every call.
typedef struct { uint32_t r[16]; } Cpu;   // (the start of the port's: r0..r15)
typedef struct { uint8_t *host; uint32_t guest; uint16_t type; uint8_t flags; uint8_t *shadow; } Mirror;
static int readable(const void *p, size_t n) {
    MEMORY_BASIC_INFORMATION b;
    return p && VirtualQuery(p, &b, sizeof b) && b.State == MEM_COMMIT && (b.Protect & (PAGE_READWRITE | PAGE_WRITECOPY)) && !(b.Protect & PAGE_GUARD) && (const uint8_t *)p + n <= (uint8_t *)b.BaseAddress + b.RegionSize;
}
// ImDrawList: IdxBuffer {size, room, data} at 16, VtxBuffer at 32, the next vertex number at 52, the write places at 64 (vertices) and 72
static int reserved(const uint8_t *l, uint32_t n) {
    int32_t is = *(int32_t *)(l + 16), ic = *(int32_t *)(l + 20), vs = *(int32_t *)(l + 32), vc = *(int32_t *)(l + 36); uint8_t *id = *(uint8_t **)(l + 24), *vd = *(uint8_t **)(l + 40);
    return id && vd && is >= (int32_t)n && vs >= (int32_t)n && ic >= is && vc >= vs && *(uint8_t **)(l + 72) == id + 2 * (size_t)(is - (int32_t)n) && *(uint8_t **)(l + 64) == vd + 20 * (size_t)(vs - (int32_t)n);
}
static const Mirror *find_list(uint32_t g, uint32_t n) {
    const uint8_t *b = (const uint8_t *)GetModuleHandleA(NULL); const IMAGE_NT_HEADERS *h = (const void *)(b + ((const IMAGE_DOS_HEADER *)b)->e_lfanew); const IMAGE_SECTION_HEADER *s = IMAGE_FIRST_SECTION(h);
    for (int i = 0; i < h->FileHeader.NumberOfSections; i++, s++) {
        if (!(s->Characteristics & IMAGE_SCN_MEM_WRITE)) continue;
        const uint8_t *p = b + s->VirtualAddress, *e = p + s->Misc.VirtualSize;
        while (p < e) {   // (parts of it may never have been touched or not be readable)
            MEMORY_BASIC_INFORMATION r; if (!VirtualQuery(p, &r, sizeof r)) break;
            const uint8_t *q = (const uint8_t *)r.BaseAddress + r.RegionSize; if (q > e) q = e;
            if (r.State == MEM_COMMIT && (r.Protect & (PAGE_READWRITE | PAGE_WRITECOPY)) && !(r.Protect & PAGE_GUARD))
                for (const uint8_t *m = (const uint8_t *)(((uintptr_t)p + 7) & ~(uintptr_t)7); m + sizeof(Mirror) <= q; m += 8) {
                    const Mirror *k = (const Mirror *)m;
                    if (k->guest == g && readable(k->host, 200) && reserved(k->host, n)) return k;
                }
            p = q;
        }
    }
    return NULL;
}
static uint8_t *list_of(uint32_t g, uint32_t n) {   // the list, when n vertices have just been set aside in it
    static const Mirror *at; static int tries;
    if (!g || !n || n > 60000) return NULL;
    if (!at || at->guest != g || !at->host) {
        if (tries >= 4) return NULL;
        tries++; at = find_list(g, n); g_host->log("[padtype] fast drawing: %s\n", at ? "on" : "the port's list was not found, off");
        if (!at) return NULL;
    }
    return reserved(at->host, n) ? at->host : NULL;
}
static void took(uint8_t *l, uint32_t n) {   // the n vertices are written: their numbers, and on
    uint16_t *ix = *(uint16_t **)(l + 72); uint32_t *cur = (uint32_t *)(l + 52);
    for (uint32_t i = 0; i < n; i++) ix[i] = (uint16_t)(*cur + i);
    *(uint8_t **)(l + 64) += 20 * (size_t)n; *(uint16_t **)(l + 72) += n; *cur += n;
}
static void draw_tris(Cpu *c) {
    uint32_t v = c->r[1], n = c->r[2]; uint8_t *l = v ? list_of(c->r[0], n) : NULL; c->r[0] = 0; if (!l) return;
    memcpy(*(uint8_t **)(l + 64), (const void *)(GUEST_BASE + v), 20 * (size_t)n); took(l, n); c->r[0] = 1;
}
static void mesh_view(Cpu *c) {
    uint32_t g = c->r[0], a = c->r[1], op = c->r[2]; VC *q = VP(VC, a); c->r[0] = 0;
    if (!a || q->ver != VC_VERSION || !q->nt || q->nt > 65535 || !q->nv || !q->gw || !q->gh) return;
    if (op == VC_VIEW) vc_view(q); else if (op == VC_HIT) vc_hit(q); else if (op == VC_SCAN) vc_scan(q);
    else { uint8_t *l = op == VC_FILL ? list_of(g, 3 * q->n) : NULL; if (!l) return; vc_fill(q, *(CD **)(l + 64)); took(l, 3 * q->n); }
    c->r[0] = 1;
}
static uint32_t g_vfn, g_vat;
static void hand_draw(void) {
    static ULONGLONG looked; ULONGLONG now;
    if ((g_dat || !g_dfn) && (g_vat || !g_vfn)) return;
    if ((now = GetTickCount64()) - looked < 1000) return;
    looked = now;
    if (!g_dat && g_dfn && (g_dat = g_find("mhgu_draw_tris"))) { *(volatile uint32_t *)(GUEST_BASE + g_dat) = g_dfn; g_host->log("[padtype] fast drawing offered to a plugin\n"); }
    if (!g_vat && g_vfn && (g_vat = g_find("mhgu_mesh_view"))) { *(volatile uint32_t *)(GUEST_BASE + g_vat) = g_vfn; g_host->log("[padtype] native model view offered to a plugin\n"); }
}
static void hand_over(void) {
    if (!g_at) {   // the plugins load after the modules: look once a second until one has the word
        ULONGLONG now = GetTickCount64();
        if (now - g_looked < 1000) return;
        g_looked = now;
        g_at = g_find("mhgu_pad_type");
        if (!g_at) return;
        g_host->log("[padtype] a plugin asks for it\n");
    }
    *(volatile uint32_t *)(GUEST_BASE + g_at) = (uint32_t)g_kind;
}
#else
static void hand_over(void) {}
static void hand_draw(void) {}
#endif
static void used(uint32_t which) {
    static volatile LONG last_which = -1;
    if ((LONG)which != last_which) {
        int k = kind_of(g_type_of(which));
        last_which = (LONG)which;
        if (k != g_kind) {
            static const char *const N[] = {"?", "PlayStation", "Xbox", "Switch"};
            const char *n = g_name_of ? g_name_of(which) : NULL;
            g_kind = k;
            g_host->log("[padtype] %s buttons (%s)\n", N[k], n ? n : "no name");
        }
    }
    hand_over();
}
static bool on_event(void *user, Ev *e) {
    (void)user; hand_draw();
    switch (e->type) {
        case EV_JAXIS: case EV_AXIS: if (e->a.value > -16000 && e->a.value < 16000) break;   // (a resting stick trembles)
        // fall through
        case EV_JBUTTON: case EV_BUTTON: case EV_ADDED: used(e->a.which); break;
        default: if (g_kind && !g_at) hand_over();
    }
    return true;
}
#ifndef PADTYPE_TEST
MHGU_ENGINE_MODULE_EXPORT bool mhgu_engine_module_entry(const MhguHost *host, MhguEngineModule *out) {
    g_host = host;
    HMODULE exe = GetModuleHandleA(NULL), sdl = GetModuleHandleA("SDL3.dll");
    bool (*watch)(bool (*)(void *, Ev *), void *) = sdl ? (void *)GetProcAddress(sdl, "SDL_AddEventWatch") : NULL;
    uint32_t *(*pads)(int *) = sdl ? (void *)GetProcAddress(sdl, "SDL_GetGamepads") : NULL;
    void (*sfree)(void *) = sdl ? (void *)GetProcAddress(sdl, "SDL_free") : NULL;
    g_type_of = sdl ? (void *)GetProcAddress(sdl, "SDL_GetGamepadTypeForID") : NULL;
    g_name_of = sdl ? (void *)GetProcAddress(sdl, "SDL_GetGamepadNameForID") : NULL;
    g_find = (void *)GetProcAddress(exe, "loader_find_symbol");
    if (!watch || !g_type_of || !g_find) { host->log("[padtype] port %s: SDL or the plugin list not found, not started\n", host->port_version); return false; }
    uint32_t (*reg)(const char *, void (*)(Cpu *)) = (void *)GetProcAddress(exe, "hle_register"); if (reg) { g_dfn = reg("padtype:draw_tris", draw_tris); g_vfn = reg("padtype:mesh_view", mesh_view); }
    int n = 0; uint32_t *ids = pads ? pads(&n) : NULL;
    if (ids && n) used(ids[0]);   // plugged in before the game started
    if (ids && sfree) sfree(ids);
    if (!watch(on_event, NULL)) { host->log("[padtype] SDL refused the event watch, not started\n"); return false; }
    host->log("[padtype] " VERSION " started, %d controllers\n", n);
    out->name = "Pad type";
    return true;
}
#endif
