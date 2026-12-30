// Looks online (0.26): every hunter in a hub who has this plugin sees the others' looks. The looks go through the game's own connection, so this
// works wherever the hub does and needs nothing from the program around the game. A session has 16 numbered channels (four bits in the packet, a
// table of 16 in the network manager, set with 0xBA87C0); the game uses the first few. A game without the plugin has nobody on ours and drops the
// message itself (0xB20440). What is sent is only which piece each part looks like: the gear and its record stay as they are.
#define NL_CH 13u
#define NL_MAGIC 0x4B4C5A4Eu     // "NZLK"
#define NL_ARMOR 1400u           // from here on armor and weapons are added ones, numbered differently in every setup: their name decides
#define NL_WEAPON 200u
typedef struct { u32 magic; u8 ver, kind, slot, cl; u32 who; Look a[5], w; } NLook;   // slot: his place among the hunters; cl: his weapon class; who: his name
static struct { volatile u32 seq; u32 done; NLook m; } g_nbox[4];                      // by member of the session: what came in last
static struct { u32 on, slot, cl, who, pl, lkd, lkw, lks, n, flp; Look a[5], w; } g_rem[4];
static u32 g_ses, g_me, g_here;   // the session while we are in one, our number in it, a bit for each hunter there
static u32 g_nmask, g_ntime, g_noff; static NLook g_nsent; static void style_got(u32 member, const u8 *b, u32 len);   // netstyle.h

void net_got(u32 obj, u32 member, const u8 *b, u32 len) {   // the game calls this for each message on our channel
    (void)obj; member &= 0xFF; if (member > 3 || !b) return; if (len != sizeof(NLook)) { style_got(member, b, len); return; }
    g_nbox[member].seq++; __asm__ volatile("dmb ish" ::: "memory"); for (u32 i = 0; i < len; i++) ((u8 *)&g_nbox[member].m)[i] = b[i]; __asm__ volatile("dmb ish" ::: "memory"); g_nbox[member].seq++;
}
static u32 net_hash(u32 pl) { u32 in_ = ok(pl) ? U32(pl, 0x13C4) : 0, h = 5381; if (!ok(in_) || !U8(in_, C_NAME)) return 0; for (u32 i = 0; i < 0x20 && U8(in_, C_NAME + i); i++) h = h * 33 + U8(in_, C_NAME + i); return h; }
static u32 rem_pl(u32 i) {   // the hunter this member plays, if he is here
    if (!g_rem[i].on || !ok(g_nsp)) return 0; u32 pl = U32(g_nsp, 0x1C + 4 * g_rem[i].slot);
    return ok(pl) && pl != g_lpl && net_hash(pl) == g_rem[i].who ? pl : 0;
}
static int rem_of(u32 pl) { for (u32 i = 0; i < 4; i++) if (g_rem[i].on && rem_pl(i) == pl) return (int)i; return -1; }
static Look *rem_look(u32 pl, u32 p) {
    int i = ok(pl) ? rem_of(pl) : -1; if (i < 0) return 0; return p < 5 ? &g_rem[i].a[p] : g_rem[i].cl == wclass(pl) ? &g_rem[i].w : 0;
}
static u32 rem_piece(u32 rec) {   // (from piece_hook) the look of a record that belongs to one of them
    for (u32 i = 0; i < 4; i++) { u32 pl = rem_pl(i), in_ = pl ? U32(pl, 0x13C4) : 0; if (!ok(in_)) continue; u32 d = rec - (in_ + 0x18), k = d / 0x2C; if (d < 6 * 0x2C && k * 0x2C == d && k) return g_rem[i].a[k - 1].on == 1 ? gear(k, g_rem[i].a[k - 1].id) : 0; }
    return 0;
}
static void rem_asked(u32 pl, u32 slot, u32 model) { if (slot > 8) return; for (u32 i = 0; ok(g_nsp) && i < 4; i++) if (U32(g_nsp, 0x1C + 4 * i) == pl) { g_nask[i][slot][0] = pl; g_nask[i][slot][1] = model; } }
static void rem_flip(u32 pl, u32 slot, u32 y) { int i = slot < 5 ? rem_of(pl) : -1; if (i >= 0) g_rem[i].flp = (g_rem[i].flp & ~(1u << slot)) | (y ? 1u << slot : 0); }

static Look net_here(Look l, u32 p, u32 cl) {   // the same piece with the number it has here; nothing if this game does not have it
    Look none = {0, 0, 0, 0}; if (l.on != 1 || !l.id) return none; l.sex = l.sex == 1; if (l.id < (p < 5 ? NL_ARMOR : NL_WEAPON)) return l;
    u32 t, k = p < 5 ? 10 : 6, o = p < 5 ? p : 0; if (p < 5) t = g_tser; else { char b[32] = "table\\weapon00MsgData"; b[12] = (char)('0' + cl / 10); b[13] = (char)('0' + cl % 10); t = table(b, TY_TEXT, 1); }
    u32 n = ok(t) ? U32(t, 0x88) / k : 0; if (!l.nh) return none;
    if (l.id < n && nhash(str_of(t, l.id * k + o)) == l.nh) return l;
    for (u32 i = p < 5 ? NL_ARMOR : NL_WEAPON; i < n; i++) if (nhash(str_of(t, i * k + o)) == l.nh) { l.id = (u16)i; return l; }
    return none;
}
static int nsame(const void *a, const void *b, u32 n) { const u8 *x = a, *y = b; while (n--) if (*x++ != *y++) return 0; return 1; }
static void net_read(u32 i) {
    u32 s = g_nbox[i].seq; if (s == g_nbox[i].done || s & 1) return; if (!ok(g_tser)) return; NLook m; cpw(&m, &g_nbox[i].m, sizeof m); __asm__ volatile("dmb ish" ::: "memory"); if (g_nbox[i].seq != s) return; g_nbox[i].done = s;
    if (m.magic != NL_MAGIC || m.ver != 1 || m.kind != 1 || m.slot > 3 || m.cl > 14 || !m.who) return;
    Look a[5], w = net_here(m.w, 5, m.cl); u32 arm = 0, no = 0; for (u32 p = 0; p < 5; p++) { a[p] = net_here(m.a[p], p, 0); if (!nsame(&a[p], &g_rem[i].a[p], sizeof(Look))) arm |= 1u << p; no += m.a[p].on && !a[p].on; } no += m.w.on && !w.on;
    int nw = !g_rem[i].on || g_rem[i].who != m.who || g_rem[i].slot != m.slot; if (!nw && !arm && nsame(&w, &g_rem[i].w, sizeof w) && g_rem[i].cl == m.cl) return;
    if (!nsame(&w, &g_rem[i].w, sizeof w) || g_rem[i].cl != m.cl) g_rem[i].lkw = 1;
    for (u32 p = 0; p < 5; p++) g_rem[i].a[p] = a[p]; g_rem[i].w = w; g_rem[i].cl = m.cl; g_rem[i].slot = m.slot; g_rem[i].who = m.who; g_rem[i].on = 1; g_rem[i].lkd |= arm; g_rem[i].lks = 0; if (nw) g_rem[i].pl = 0;
    forge_log(1, "[zonepaint] looks of member %u (hunter %u): %u %u %u %u %u weapon %u, %u not here", i, m.slot, a[0].id, a[1].id, a[2].id, a[3].id, a[4].id, w.id, no);
}
static void rem_dress(u32 i, u32 pl) {   // puts on what is not on yet, one thing after the other (as vw_dress)
    if (g_rem[i].pl != pl) { g_rem[i].pl = pl; g_rem[i].lkd = 0x1F; g_rem[i].lkw = 1; g_rem[i].lks = 0; g_rem[i].flp = 0; }
    if ((!g_rem[i].lkd && !g_rem[i].lkw) || g_step || !parts_free(pl)) return;
    if (g_rem[i].lkw) {
        for (u32 s = 7; s < 9; s++) { u32 part = U32(pl, PARTS + 4 * s), f, *q = g_nask[g_rem[i].slot][s]; if (!ok(part) || q[0] != pl) continue; if (look_req(pl, s, q[1], &f) != U32(part, PART_LOADED) && !(GF(OFF_REQ, pl, s, q[1]) & 1)) return; }
        g_rem[i].lkw = 0; return;
    }
    if (!g_rem[i].lks) { U32(pl, N_EQUIP) |= g_rem[i].lkd << 1; g_rem[i].lks = 1; g_rem[i].n = 12; return; }
    if (g_rem[i].n) { g_rem[i].n--; return; }
    for (u32 p = 0; p < 5; p++) if (g_rem[i].lkd >> p & 1) {   // the same model of the other gender: another one in between
        u32 s = P2S[p], part = U32(pl, PARTS + 4 * s), m = ok(part) ? U32(part, PART_LOADED) : ~0u;
        if (m < 0x1000 && flips(pl, s, m) != (g_rem[i].flp >> s & 1)) { if (req_plain(pl, s, m == 1 ? 2 : 1)) { U32(pl, N_EQUIP) |= 2u << p; g_rem[i].n = 12; } return; }
        g_rem[i].lkd &= ~(1u << p);
    }
    g_rem[i].lks = 0;
}
static void net_step(u32 pl) {   // every frame
    g_nsp = (u32)forge_singleton_getInstanceByName("sPlayer"); u32 net = got(0x18393C4u); if (!net || g_noff || !ok(g_nsp)) return;
    u32 e = net + 0x280 + NL_CH * 0x14, own = U32(e, 0);
    if (!own) { GF(0xBA87C0u, net, NL_CH, (u32)g_nbox, (u32)net_got, 0); forge_log(1, "[zonepaint] looks online: channel %u", NL_CH); }
    else if (own != (u32)g_nbox) { g_noff = 1; forge_log(2, "[zonepaint] looks online: channel %u is taken, off", NL_CH); return; }
    u32 ses = U32(net, 0x208), db = ok(ses) ? U32(ses, 8) : 0, mask = 0, me; g_ses = g_here = 0;
    if (!ok(db) || !(U8(db, 0x41D0) & 1) || (me = U32(db, 0x41CC)) > 3) {
        if (g_nmask) forge_log(1, "[zonepaint] looks online: left"); for (u32 i = 0; i < 4; i++) { g_rem[i].on = 0; g_nbox[i].done = g_nbox[i].seq; } g_nmask = g_nsent.magic = 0; return;
    }
    for (u32 i = 0; i < 4; i++) { if (U8(db, 0x3030 + 0x128 * i)) mask |= 1u << i; else if (g_rem[i].on) { g_rem[i].on = 0; forge_log(1, "[zonepaint] looks online: member %u left", i); } }
    for (u32 i = 0; i < 4; i++) if (i != me && mask >> i & 1) { net_read(i); u32 h = rem_pl(i); if (h) rem_dress(i, h); else g_rem[i].pl = 0; }
    g_ses = ses; g_me = me; g_here = mask; if (g_ntime) g_ntime--;
    if (!pl || g_cs3 < 0 || !(mask & ~(1u << me))) { if (!(mask & ~(1u << me))) g_nmask = mask; return; }
    NLook m; memset(&m, 0, sizeof m); m.magic = NL_MAGIC; m.ver = 1; m.kind = 1; m.slot = 9; for (u32 i = 0; i < 4; i++) if (U32(g_nsp, 0x1C + 4 * i) == pl) m.slot = (u8)i;
    u32 cl = wclass(pl); if (m.slot > 3 || cl > 14 || !(m.who = net_hash(pl))) return; m.cl = (u8)cl; Chr *c = &g_ch3[g_cs3];
    for (u32 p = 0; p < 6; p++) { Look *l = p < 5 ? &c->a[0][p] : &c->w[0][cl]; if (l->on == 1) { if (p < 5) m.a[p] = *l; else m.w = *l; } }
    if (!(mask & ~g_nmask) && g_ntime && nsame(&m, &g_nsent, sizeof m)) return;
    GF(0xB2BF40u, ses, (u32)&m, sizeof m, 0xC0, 0x90, NL_CH);   // to all others, sent again until it is there
    if (mask & ~g_nmask || !nsame(&m, &g_nsent, sizeof m)) forge_log(1, "[zonepaint] looks sent (member %u, hunter %u, here %X)", me, m.slot, mask); g_nsent = m; g_nmask = mask; g_ntime = 1200;
}
#ifdef ZP_TEST
static void net_test(void) {   // the hard cases one after the other, 15 s each
    static u32 t, k; if (g_cs3 < 0 || !(g_nmask & (g_nmask - 1)) || ++t % 900) return; Chr *c = &g_ch3[g_cs3]; u32 q = k++ % 6, cl = wclass(g_lpl) & 15, a = 0, w = 0;
    for (u32 i = 1500; !a && i < U32(g_tser, 0x88) / 10; i++) { u32 all = 1; for (u32 p = 0; p < 5; p++) if (!gear_name(p, i)[0]) all = 0; if (all) a = i; } for (u32 i = NL_WEAPON; ok(g_twpn) && !w && i < U32(g_twpn, 0x88) / 6; i++) if (gear_name(5, i)[0]) w = i;
    for (u32 p = 0; p < 6; p++) { Look *l = p < 5 ? &c->a[0][p] : &c->w[0][cl]; u32 id = q < 2 ? 164 : q == 5 ? 50 : p < 5 ? a : w; if (p == 5 && (q < 2 || q == 5)) id = q == 5 ? 5 : 20; l->on = q != 2 && id; l->id = (u16)id; l->sex = q != 1; l->nh = q == 4 ? 12345 : nhash(gear_name(p, id)); }
    static u8 did; if (q == 3 && !(did & 1) && hair_n()) { did |= 1; g_cpl = g_lpl; int hs = 0, fs = 0, v; for (int i = 150; i <= hair_n() && !hs; i++) hs = i; for (int i = 1; i < 200 && !fs; i++) if (aug_face_at(0, 1, 5) == i) fs = i; (void)v; hair_put(g_lpl, hs); face_put(g_lpl, fs); cust_changed(); forge_log(1, "[zonepaint] TEST hair %d face %d", hs, fs); }
    if (q == 5) { g_bv[1][1] = g_bv[1][1] == 130 ? 100 : 130; g_bv[1][3] = 130; g_bv[1][4] = 130; reshape(1); g_live[g_cs3][1].glow = (u8)(g_live[g_cs3][1].glow ? 0 : 2); }
    forge_log(1, "[zonepaint] TEST phase %u: armor %u weapon %u", q, c->a[0][1].id, c->w[0][cl].id); looks_changed();
}
#endif
