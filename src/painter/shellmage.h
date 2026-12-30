// Shellmage, the wizard in the Hunters' Pub: talk to him and he opens our pages. His model, pictures and motion are our own files
// (nativeNX/npc/shellmage); his sunglasses are the game's Shadow Shades, loaded from the player's own game while he is there.
// A body is a weapon object of the town hunter (uPlWeapon) that wears our model: placed at its spot in the hunter's space every frame and
// posed here from the motion file. Without his files, or with another mod that already has him, nothing of this runs.
#define SM_MODEL "npc\\shellmage\\shellmage"
#define SM_CROWD "app:/nativeNX/contentreg/hubs/pub.npcs"
#define SM_TOWN 7          // the Hunters' Pub
#define SM_HELM 66         // Shadow Shades, men's head piece
#define SM_ID 9830u        // a model number the game has nothing for
#define SM_FRAMES 1080.0f
static const float SM_AT[4] = {16, 410, 224, 4}, SM_R = 230;   // x y z and facing in degrees; how near one has to be
// the glasses in the space of his head joint, cm (measured once): p = head x (at + turn x size x inner x point)
static const float SG_AT[3] = {-0.221304f, -73.807167f, 5.241298f}, SG_Q[4] = {0.738778f, 0.673745f, -0.016548f, -0.000728f}, SG_S[3] = {1.450789f, 1.411438f, 0.946092f}, SG_IN[4] = {0.731868f, 0.668441f, -0.108147f, 0.076553f};
#define SMN 8
static struct { u32 u, pl, res, what; } g_smu[SMN];   // every object ever made here: one that is no longer used stays hidden, or the game would hang it on the hunter's back
static u32 g_smw, g_smg, g_smpl, g_smlmt, g_smlr, g_smmod, g_smh, g_smhpl, g_smgm, g_smcam, g_smwait, g_smset, g_smage, g_smback, g_smpt, g_smpage, g_smnear, g_smgone; static int g_smon = -1;   // -1 not looked yet, 0 not here, 1 he is ours
static u32 g_smbeat, g_smptbeat; static float g_smfr, g_smhp[3], g_smhq[4]; static u8 g_smhok;
static void *g_o_place, *g_o_wpass, *g_o_town, *g_o_find, *g_o_list, *g_o_text, *g_o_vcam;
static int hp(u32 p) { return p >= 0x08000000u && p < 0xF0000000u && !(p & 3); }
static int sm_live(u32 u) { if (!hp(u)) return 0; u32 s = U32(u, 0xC) & 7, v = U32(u, 0); if ((s != 1 && s != 2) || v < T + 0x13F2000u || v >= T + 0x184B000u) return 0; u32 f = U32(v, 0x2AC); return f > T && f < T + 0x13F1DECu; }
static int sm_idx(u32 w) { for (int i = 0; i < SMN; i++) if (g_smu[i].u == w && w && U32(w, 0x30) == g_smu[i].pl && U32(w, 0xF0) == g_smu[i].res) return i; return -1; }   // (its parent and its model still ours: never a real weapon)
static float sm_atan2(float y, float x) { float ax = fabs_(x), ay = fabs_(y), a = (ax < ay ? ax : ay) / ((ax > ay ? ax : ay) + 1e-9f), s = a * a, r = ((-0.0464964749f * s + 0.15931422f) * s - 0.327622764f) * s * a + a; if (ay > ax) r = 1.57079637f - r; if (x < 0) r = 3.14159274f - r; return y < 0 ? -r : r; }
static void qmul(const float *a, const float *b, float *o) { float r[4] = {a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1], a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0], a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3], a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2]}; for (int i = 0; i < 4; i++) o[i] = r[i]; }
static void qrot(const float *q, const float *v, float *o) { float t[3] = {2 * (q[1] * v[2] - q[2] * v[1]), 2 * (q[2] * v[0] - q[0] * v[2]), 2 * (q[0] * v[1] - q[1] * v[0])}, r[3] = {v[0] + q[3] * t[0] + q[1] * t[2] - q[2] * t[1], v[1] + q[3] * t[1] + q[2] * t[0] - q[0] * t[2], v[2] + q[3] * t[2] + q[0] * t[1] - q[1] * t[0]}; for (int i = 0; i < 3; i++) o[i] = r[i]; }

// ---- the motion file: one motion; rotations as 4 x 14 bits, positions and sizes as 3 x 16 bits over bounds, each key with the step to the next
static u32 lp(u32 b, u32 v) { return v >= b ? v : b + v; }
static u32 sm_lmt(u32 r) {   // the file's data once it is all there
    if (!hp(r)) return 0; u32 q = U32(r, 0x64), n = U32(r, 0x54); if (!hp(q) || n < 0x100 || n > 0x400000u || U32(q, 0) != 0x00544D4Cu || U32(q, 4) != 0x10043u) return 0;
    u32 h = lp(q, U32(q, 8)) - q; if (h + 0x60 > n) return 0; u32 t = lp(q, U32(q, h)) - q, k = U32(q, h + 4); return (t & 3) || !k || k > 200 || t + 0x24 * k > n ? 0 : q;
}
static float s14(u32 v) { return (float)((int)(v << 18) >> 18) / 4096.0f; }
static int sm_key(u32 b, u32 t, float fr, float *o) {   // 4 numbers, 3 or none
    u32 n = U32(t, 8) / 8, p = lp(b, U32(t, 12)), f = 0, rot = U8(t, 0) == 6; if (!n || (!rot && U8(t, 0) != 4)) return 0; float v[2][4] = {{0}}, w = 0; u32 d = 0, k = 0;
    for (;; k++) { d = rot ? U32(p, 8 * k + 4) >> 24 : U32(p, 8 * k + 4) >> 16; if (!d || k + 1 >= n || fr < (float)(f + d)) break; f += d; }
    u32 two = d && k + 1 < n && fr > (float)f; if (two) w = (fr - (float)f) / (float)d; u32 bd = rot ? 0 : lp(b, U32(t, 0x20));
    for (u32 i = 0; i <= two; i++) { u32 l = U32(p, 8 * (k + i)), h = U32(p, 8 * (k + i) + 4);
        if (rot) { v[i][3] = s14(l & 0x3FFF); v[i][2] = s14(l >> 14 & 0x3FFF); v[i][1] = s14((l >> 28 | h << 4) & 0x3FFF); v[i][0] = s14(h >> 10 & 0x3FFF); }
        else { v[i][0] = F32(bd, 16) + F32(bd, 0) * (float)(l & 0xFFFF) / 65535; v[i][1] = F32(bd, 20) + F32(bd, 4) * (float)(l >> 16) / 65535; v[i][2] = F32(bd, 24) + F32(bd, 8) * (float)(h & 0xFFFF) / 65535; } }
    float s = 1; if (rot && two && v[0][0] * v[1][0] + v[0][1] * v[1][1] + v[0][2] * v[1][2] + v[0][3] * v[1][3] < 0) s = -1; for (int i = 0; i < 4; i++) o[i] = v[0][i] * (1 - w) + s * v[1][i] * w;
    if (rot) { float m = __builtin_sqrtf(o[0] * o[0] + o[1] * o[1] + o[2] * o[2] + o[3] * o[3]); if (m < 1e-6f) return 0; for (int i = 0; i < 4; i++) o[i] /= m; } return rot ? 4 : 3;
}
// ---- his pose. A joint is 0xA0 bytes: +0x50 its place at rest, +0x60 turn, +0x70 size, +0x80 place; the table at +0x498 has the joint of each number
static u32 sm_joint(u32 w, u32 no) { u32 tab = U32(w, 0x498), arr = U32(w, 0x494), j = hp(arr) && ok(tab & ~3u) ? U8(tab, no) : 0xFF; return j == 0xFF || j >= U32(w, 0x490) ? 0 : arr + 0xA0 * j; }
static void sm_rest(u32 w) {   // a weapon object leaves the first joint at 0 and squeezes the one with number 1
    u32 a = U32(w, 0x494), n = U32(w, 0x490); if (!hp(a) || !n || n > 255) return; for (u32 j = 0; j < n; j++) for (int c = 0; c < 3; c++) F32(a, 0xA0 * j + 0x70 + 4 * c) = 1; for (int c = 0; c < 3; c++) F32(a, 0x80 + 4 * c) = F32(a, 0x50 + 4 * c);
}
static void sm_pose(u32 w) {
    u32 b = g_smlmt; if (!b || !hp(U32(w, 0x494)) || !U32(w, 0x490)) return; sm_rest(w); u32 h = lp(b, U32(b, 8)), t = lp(b, U32(h, 0)), n = U32(h, 4);
    for (u32 i = 0; i < n; i++, t += 0x24) { u32 use = U8(t, 1), j = use > 2 ? 0 : sm_joint(w, U8(t, 3)); float o[4]; if (!j) continue; int k = sm_key(b, t, g_smfr, o); if (k != (use ? 3 : 4)) continue; for (int c = 0; c < k; c++) F32(j, (use == 0 ? 0x60 : use == 1 ? 0x80 : 0x70) + 4 * c) = o[c]; }
    // smoke and lights turn their front to the camera
    float sn = sin_(SM_AT[3] * 0.0174533f), cs = cos_(SM_AT[3] * 0.0174533f);
    if (hp(g_smcam) && U32(g_smcam, 0) == T + 0x1730E10u) {
        float x = F32(g_smcam, 0x40) - SM_AT[0], y = F32(g_smcam, 0x44) - SM_AT[1], z = F32(g_smcam, 0x48) - SM_AT[2], lx = cs * x - sn * z, lz = sn * x + cs * z;
        for (u32 i = 192; i < 206; i++) { u32 j = sm_joint(w, i); if (!j) continue; float dx = lx - F32(j, 0x80), dy = y - F32(j, 0x84), dz = lz - F32(j, 0x88), a = sm_atan2(dx, dz) * 0.5f, e = sm_atan2(dy, __builtin_sqrtf(dx * dx + dz * dz)) * 0.5f, sy = sin_(a), cy = cos_(a), sp = sin_(e), cp = cos_(e);
            F32(j, 0x60) = -cy * sp; F32(j, 0x64) = sy * cp; F32(j, 0x68) = sy * sp; F32(j, 0x6C) = cy * cp; }
    }
    // where his head is now, for the glasses
    static const u8 CH[7] = {0, 150, 151, 152, 153, 154, 3}; float p[3] = {0, 0, 0}, q[4] = {0, 0, 0, 1};
    for (int i = 0; i < 7; i++) { u32 j = sm_joint(w, CH[i]); if (!j) return; float a[3] = {F32(j, 0x80), F32(j, 0x84), F32(j, 0x88)}, r[4] = {F32(j, 0x60), F32(j, 0x64), F32(j, 0x68), F32(j, 0x6C)}; qrot(q, a, a); for (int c = 0; c < 3; c++) p[c] += a[c]; qmul(q, r, q); }
    for (int c = 0; c < 3; c++) g_smhp[c] = p[c]; for (int c = 0; c < 4; c++) g_smhq[c] = q[c]; g_smhok = 1;
}
static void sm_glasses(u32 w) { sm_rest(w); u32 a = U32(w, 0x494); if (!hp(a) || !U32(w, 0x490)) return; float b[3] = {F32(a, 0x50), F32(a, 0x54), F32(a, 0x58)}; qrot(SG_IN, b, b); for (int c = 0; c < 3; c++) F32(a, 0x80 + 4 * c) = b[c]; for (int c = 0; c < 4; c++) F32(a, 0x60 + 4 * c) = SG_IN[c]; }
static void sm_posed(u32 w) { if (w == g_smw) sm_pose(w); else if (w == g_smg) sm_glasses(w); }
static int sm_screen(void) { u32 m = U32(T, 0x1899458u); return ok(m) && (U32(m, 0x15C) || U32(m, 0x160) || U32(m, 0x164) || U32(m, 0x16C)); }   // a shop, a list, the box: some have a camera of their own that must not see him
static int sm_place(u32 w) {   // 1: one of ours, placed
    int i = sm_idx(w); if (i < 0) return 0; u32 p = g_smu[i].pl; if (!sm_live(p)) return 1; u32 m = U32(T, 0x1899458u);
    int show = g_smon == 1 && p == g_smpl && g_smlmt && g_smage < 30 && !(ok(m) && U32(m, 0x15C)) && (w == g_smw || (w == g_smg && g_smhok));
    float a = SM_AT[3] * 0.0087266f, q[4] = {0, sin_(a), 0, cos_(a)}, v[3] = {SM_AT[0], SM_AT[1], SM_AT[2]}, s[3] = {1, 1, 1};
#ifdef SM_CLOSE   // test builds: his face in front of the camera, turned a little further every few seconds
    if (show && hp(g_smcam)) { static u32 k; float f[3], l = 0; for (int c = 0; c < 3; c++) { f[c] = F32(g_smcam, 0x60 + 4 * c) - F32(g_smcam, 0x40 + 4 * c); l += f[c] * f[c]; } l = __builtin_sqrtf(l); if (w == g_smw) k++;
        float y = sm_atan2(-f[0], -f[2]) * 0.5f + (float)((int)(k / 240 % 3) - 1) * 0.42f; q[1] = sin_(y); q[3] = cos_(y); for (int c = 0; c < 3; c++) v[c] = F32(g_smcam, 0x40 + 4 * c) + f[c] / l * 75; v[1] -= 146; }
#endif
    if (w == g_smg && show) { float o[3], t[4]; qrot(g_smhq, SG_AT, o); for (int c = 0; c < 3; c++) o[c] += g_smhp[c]; qrot(q, o, o); for (int c = 0; c < 3; c++) { v[c] += o[c]; s[c] = SG_S[c]; } qmul(g_smhq, SG_Q, t); qmul(q, t, q); }
    float hq[4] = {0, -F32(p, 0x54), 0, F32(p, 0x5C)}, n = __builtin_sqrtf(hq[1] * hq[1] + hq[3] * hq[3]); if (n < 0.5f) { hq[1] = 0; hq[3] = n = 1; } hq[1] /= n; hq[3] /= n;   // into the hunter's space, whose child it is
    for (int c = 0; c < 3; c++) v[c] -= F32(p, 0x40 + 4 * c); qrot(hq, v, v); qmul(hq, q, q);
    for (int c = 0; c < 3; c++) { F32(w, 0x40 + 4 * c) = show ? v[c] : 0; F32(w, 0x60 + 4 * c) = show ? s[c] : 0; } F32(w, 0x4C) = 1; F32(w, 0x6C) = 0; for (int c = 0; c < 4; c++) F32(w, 0x50 + 4 * c) = q[c];
    U32(w, 0x13C8) = U32(w, 0x13CC); U32(w, 0x13CC) = ~0u; U32(w, 0x1408) = 0; U32(w, 0x110) = (U32(w, 0x110) & ~0x200000u) | 1;
    ((void (*)(u32, u32, u32))U32(U32(w, 0), 0x48))(w, p, ~0u); if (show) sm_posed(w); GF(0x93AF60u, w); GF(0x88F62Cu, w); return 1;
}
u32 place_hook(u32 w) { return sm_place(w) ? 0 : ((u32 (*)(u32))g_o_place)(w); }
u32 wpass_hook(u32 m, u32 a, u32 b, u32 c) { if (m == g_smw || m == g_smg) { if (m && sm_idx(m) >= 0) sm_posed(m); } return ((u32 (*)(u32, u32, u32, u32))g_o_wpass)(m, a, b, c); }
void vcam_hook(u32 c) { ((void (*)(u32))g_o_vcam)(c); g_smcam = c; }
static int sm_orphan(u32 w) { return sm_idx(w) >= 0 && !sm_live(U32(w, 0x30)); }   // (pupd_hook asks: its hunter is gone, the game must not follow the pointer)

// ---- loading and making
static u32 sm_file(u32 dti, const char *path) { u32 m = got(0x1839450u); return m && dti ? ((u32 (*)(u32, u32, const char *, u32))U32(U32(m, 0), 0x30))(m, dti, path, 2) : 0; }
static int sm_ready(u32 m) {   // joints, faces and then the surfaces come one after the other: used earlier, the next picture crashes
    if (!hp(m) || !U32(m, 0x68) || !hp(U32(m, 0x6C)) || !hp(U32(m, 0xA0)) || !hp(U32(m, 0x210))) return 0; u32 t = U32(m, 0x214), n = U32(m, 0x84); if (!hp(t) || !n || n > 64) return 0; for (u32 i = 0; i < n; i++) if (!hp(U32(t, 4 * i))) return 0; return 1;
}
static u32 sm_make(u32 pl, u32 res, u32 what) {
    int k = -1; for (int i = 0; i < SMN; i++) { if (g_smu[i].u && sm_live(g_smu[i].u) && sm_idx(g_smu[i].u) == i) { if (g_smu[i].pl == pl && g_smu[i].res == res && g_smu[i].what == what) return g_smu[i].u; } else if (k < 0) k = i; }
    u32 mgr = got(0x1838D2Cu); if (k < 0 || !mgr) return 0; u32 w = GF(0x30765Cu, 0x1420, 0x10); if (!hp(w)) return 0; GF(0x307698u, w); ((void (*)(u32, u32, u32))U32(U32(w, 0), 0x48))(w, pl, ~0u);
    U8(w, 0x1051) = U8(pl, 0x1051); U32(w, 0x1374) = 7; for (int c = 0; c < 3; c++) F32(w, 0x60 + 4 * c) = 0; U32(w, 0x137C) = SM_ID + what; U32(w, 0x13A4) = U32(w, 0x13A8) = U32(w, 0x13AC) = 0;
    g_smu[k].u = w; g_smu[k].pl = pl; g_smu[k].res = res; g_smu[k].what = what;   // (known before the game sees it)
    GF(0x3071F8u, w, res); GF(0x306E98u, w, 4); GF(0x289670u, pl, 7, w); GF(0xC067ECu, mgr, U8(pl, 0x1052) == 2 ? 7 : 3, w, 0, 0);
    forge_log(1, "[zonepaint] Shellmage: object %u is %08X, %u joints", what, w, U32(w, 0x490)); return w;
}
static void sm_free(void) {   // left the Pub: the files go back once nothing wears them
    for (int i = 0; i < SMN; i++) if (g_smu[i].u && sm_live(g_smu[i].u) && sm_idx(g_smu[i].u) == i) return; else g_smu[i].u = 0;
    u32 rm = got(0x1839450u), ld = got(0x18571E8u); if (!rm) return;
    if (g_smmod) GF(0xBC8414u, rm, g_smmod); if (g_smlr) GF(0xBC8414u, rm, g_smlr); if (g_smgm) GF(0xBC8414u, rm, g_smgm); if (g_smh && ld) GF(0x152F6Cu, ld, g_smh, g_smhpl);
    g_smmod = g_smlr = g_smgm = g_smh = g_smlmt = g_smw = g_smg = g_smpl = g_smwait = g_smgone = 0; g_smhok = 0; forge_log(1, "[zonepaint] Shellmage: files given back");
}
static void sm_town(u32 pl) {   // once a frame in the Pub
    static u32 said; float dt = 1; { u32 s = U32(T, 0x2126764u); if (ok(s)) { float v = F32(s, 0x68); if (v > 0.05f && v < 8) dt = v; } }
    if (g_smpl != pl) { g_smpl = pl; g_smw = g_smg = 0; g_smhok = 0; g_smset = 0; } g_smage = 0; g_smgone = 0; g_smbeat++; g_smfr += dt; while (g_smfr >= SM_FRAMES) g_smfr -= SM_FRAMES;
    float dx = F32(pl, 0x40) - SM_AT[0], dz = F32(pl, 0x48) - SM_AT[2]; g_smnear = dx * dx + dz * dz < SM_R * SM_R;
    if (g_smnear && g_smpt && g_smbeat - g_smptbeat < 4 && !g_open && !g_ask && !mui_is_blocking() && !sm_screen() && GF(0x285E2Cu, pl, 1) == 1) { g_ask = 5; g_smpage = 0; }
    if (g_smset < 5) { g_smset++; return; }
    if (!g_smmod) { u32 d = U32(T, 0x1839354u); g_smmod = sm_file(d, SM_MODEL); g_smlr = sm_file(T + 0x2125210u, SM_MODEL); return; }
    if (!g_smlmt) g_smlmt = sm_lmt(g_smlr);
    if (!g_smw) { if (!sm_ready(g_smmod) || !g_smlmt) { g_smwait = 0; return; } if (++g_smwait < 30) return; g_smw = sm_make(pl, g_smmod, 0); if (!g_smw) g_smset = 0; return; }
    if (sm_idx(g_smw) < 0 || !sm_live(g_smw)) { g_smw = 0; return; }
    if (!g_smg) {   // the glasses
        u32 ld = got(0x18571E8u); static u32 t; if (!ld) return; if (!g_smh) { g_smh = GF(0x1529A8u, ld, 0x2A, 4, SM_HELM, pl); g_smhpl = pl; t = 0; return; }
        if (!(U8(g_smh, 0x50) & 0x11)) return; if (!g_smgm) { g_smgm = res_find(jam("player\\mod\\m\\pl066\\m_helm066"), 0x58A15856u); if (!g_smgm && !said) { said = 1; forge_log(2, "[zonepaint] Shellmage: no sunglasses in this game's files"); } return; }
        if (!sm_ready(g_smgm)) { t = 0; return; } if (++t < 30) return; g_smg = sm_make(pl, g_smgm, 1); return;
    }
    if (sm_idx(g_smg) < 0 || !sm_live(g_smg)) g_smg = 0;
}
static int sm_there(const char *p) { u32 f; if (_ZN2nn2fs8OpenFileEPNS0_10FileHandleEPKci(&f, p, 1)) return 0; _ZN2nn2fs9CloseFileENS0_10FileHandleE(f); return 1; }
void town_hook(u32 pl, u32 a, u32 b, u32 c) {
    u32 gc = U32(T, 0x188CA48u);
    if (pl && g_smon && ok(gc) && U8(gc, 0x4C) == SM_TOWN && pl == hunter()) {
        if (g_smon < 0) { g_smon = !sm_there(SM_CROWD) && sm_there("app:/nativeNX/npc/shellmage/shellmage.mod") && sm_there("app:/nativeNX/npc/shellmage/shellmage.lmt"); forge_log(1, "[zonepaint] Shellmage: %s", g_smon ? "in the Pub" : "not from here"); }
        if (g_smon == 1) sm_town(pl);
    }
    ((void (*)(u32, u32, u32, u32))g_o_town)(pl, a, b, c);
}
static void sm_step(void) { if (g_smage < 100000) g_smage++; if (g_smage > 30) { g_smnear = g_smpt = 0; } if (g_smage > 120 && (g_smmod || g_smh) && !(g_smgone++ % 60)) sm_free(); }   // every frame, anywhere

// ---- the talk point: the game's own button prompt, with his name; the point's own action (the Palico Board) never runs
void find_hook(u32 m) {
    ((void (*)(u32))g_o_find)(m); g_smpt = 0; if (!m || g_smon != 1 || g_smage > 3 || !g_smnear || !g_smw || sm_screen()) return;
    if (g_open || g_ask || mui_is_blocking()) { U32(m, 0x1CC) = 0; U8(m, 0x1D0) = U8(m, 0x1D1) = U8(m, 0x1D2) = 0xFF; U32(m, 0x1D4) = 0; return; }   // (the button that reads on would also take the bench next to him)
    F32(m, 0x1C0) = SM_AT[0]; F32(m, 0x1C4) = F32(g_smpl, 0x44); F32(m, 0x1C8) = SM_AT[2]; U32(m, 0x1CC) = 0; U8(m, 0x1D0) = 0x12; U8(m, 0x1D1) = 7; U8(m, 0x1D2) = 0; U32(m, 0x1D4) = 0; g_smpt = m; g_smptbeat = g_smbeat;
}
void list_hook(u32 m) { if (m && g_smpt == m && U8(m, 0x1D1) == 0x20) U8(m, 0x1D1) = 7; ((void (*)(u32))g_o_list)(m); if (m && g_smpt == m && U8(m, 0x1D1) == 7) U8(m, 0x1D1) = 0x20; }
const char *text_hook(u32 g, u32 i) { u32 at = (u32)__builtin_return_address(0) - T; return g_smpt && i == 32 && at == 0x5BD57Cu ? "Shellmage" : ((const char *(*)(u32, u32))g_o_text)(g, i); }   // (the prompt's own request for "Palico Board", the same number in every language)

// ---- what he says, then his list
static void sm_page(void) {
    const MuiInput *in = keys(); float tx, ty; pointer(in, &tx, &ty); static u32 sel; static const u8 ASK[4] = {4, 1, 2, 3};
    static const char *const N[4] = {"Transmog", "Gear Painting", "Pigments", "Customization"}, *const H[4] = {"Give your gear the look of other armor and weapons.", "Paint every part of your armor and weapon in its own color.", "Mix colors that change over time, to paint your gear with.", "Change your name, face, hair, voice, colors and body."};
    g_window(mui_r(240, 520, 800, 146), "Shellmage"); const char *a = "I might be out of shells, but I ain't outta", *b = "spells. Let's get you lookin' nice."; if (g_smpage) { a = H[sel]; b = ""; }
    mui_text(268, 582, 20, 0xFFFFFFFFu, MUI_LEFT, a); mui_text(268, 612, 20, 0xFFFFFFFFu, MUI_LEFT, b);
    if (!g_smpage) { key(1000, 632, 24, MUI_BTN_CONFIRM); if (g_click) g_smpage = 1; if (in->pressed[MUI_BTN_CANCEL]) page_close(); return; }
    float y = g_window(mui_r(96, 90, 330, 236), "What will it be?") + 8; int go = -1; if (in->dy) sel = (sel + (in->dy > 0 ? 1 : 3)) & 3;
    static float ox, oy; int mouse = ox != g_mx || oy != g_my; ox = g_mx; oy = g_my;
    for (u32 i = 0; i < 4; i++) { MuiRect r = mui_r(104, y + 44 * (float)i, 314, 42); if (mouse && g_mx >= r.x && g_mx < r.x + r.w && g_my >= r.y && g_my < r.y + r.h) sel = i; if (sel == i) g_box(r.x, r.y, r.w, r.h, G_GOLD); g_box(r.x, r.y + r.h, r.w, 2, G_LINE); mui_text(r.x + 14, r.y + 11, 20, 0xFFFFFFFFu, MUI_LEFT, N[i]); }
    if (g_click) go = (int)sel; if (in->pressed[MUI_BTN_CANCEL]) { page_close(); return; }
    static const Hint HK[2] = {{MUI_BTN_CONFIRM, -1, "Choose"}, {MUI_BTN_CANCEL, -1, "Leave"}}; strip(HK, 2, 0); if (go >= 0) { page_close(); g_smback = 1; g_ask = ASK[go]; }
}
#ifdef ZP_TEST   // test builds: travelling to the Hunters Hub leads to the Pub (a young save has no Pub yet)
static void *g_o_go; void go_hook(u32 r) { if (U32(r, 0xCC) < 2 && U8(r, 0xC8) == 0) { u32 gc = U32(T, 0x188CA48u), was = U8(gc, 0x4C); U8(gc, 0x4C) = SM_TOWN; U32(r, 0xC4) = GF(0x12750u, 0); U8(gc, 0x4C) = was; U8(r, 0xC8) = SM_TOWN; forge_log(1, "[zonepaint] TEST to the Pub, scene %08X", U32(r, 0xC4)); } ((void (*)(u32))g_o_go)(r); }
#endif
static void sm_install(void) {
#ifdef ZP_TEST
    forge_hook_create((void *)(T + 0x6BDFD0u), (void *)go_hook, &g_o_go);
#endif
    static const u32 at[7] = {0x3077F0u, 0x94E2A4u, 0x28D84Cu, 0x508528u, 0x509A4Cu, 0xB84114u, 0x2ACE8u}; void *const fn[7] = {(void *)place_hook, (void *)wpass_hook, (void *)town_hook, (void *)find_hook, (void *)list_hook, (void *)text_hook, (void *)vcam_hook}; void **const org[7] = {&g_o_place, &g_o_wpass, &g_o_town, &g_o_find, &g_o_list, &g_o_text, &g_o_vcam};
    u32 n = 0; for (u32 i = 0; i < 7; i++) n += forge_hook_create((void *)(T + at[i]), fn[i], org[i]).target != 0; if (n != 7) forge_log(2, "[zonepaint] Shellmage: %u of 7 hooks", n);
}
