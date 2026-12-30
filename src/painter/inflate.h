// zlib streams (RFC 1950 / 1951), own code.
typedef struct { const u8 *in; u32 inlen, pos; u32 bitbuf, bitcnt; u8 *out; u32 outcap, outlen; int err; } Inf;
typedef struct { u16 count[16]; u16 sym[288]; } InfHuff;
static int inf_bits(Inf *s, int n) {
    while (s->bitcnt < (u32)n) {
        if (s->pos >= s->inlen) { s->err = 1; return 0; }
        s->bitbuf |= (u32)s->in[s->pos++] << s->bitcnt; s->bitcnt += 8;
    }
    int v = (int)(s->bitbuf & ((1u << n) - 1)); s->bitbuf >>= n; s->bitcnt -= (u32)n; return v;
}
static int inf_huff_build(InfHuff *h, const u8 *len, int n) {
    u16 offs[16]; int i;
    for (i = 0; i < 16; i++) h->count[i] = 0;
    for (i = 0; i < n; i++) h->count[len[i]]++;
    h->count[0] = 0;
    offs[1] = 0; for (i = 1; i < 15; i++) offs[i + 1] = (u16)(offs[i] + h->count[i]);
    for (i = 0; i < n; i++) if (len[i]) h->sym[offs[len[i]]++] = (u16)i;
    return 0;
}
static int inf_decode(Inf *s, const InfHuff *h) {   // canonical code, bit by bit (MSB-first code bits)
    int code = 0, first = 0, index = 0;
    for (int l = 1; l < 16; l++) {
        code |= inf_bits(s, 1);
        if (s->err) return -1;
        int c = h->count[l];
        if (code - c < first) return h->sym[index + (code - first)];
        index += c; first += c; first <<= 1; code <<= 1;
    }
    s->err = 2; return -1;
}
static const u16 INF_LBASE[29] = {3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258};
static const u8  INF_LEXT[29]  = {0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0};
static const u16 INF_DBASE[30] = {1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577};
static const u8  INF_DEXT[30]  = {0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13};
static int inf_block(Inf *s, const InfHuff *lit, const InfHuff *dist) {
    for (;;) {
        int sym = inf_decode(s, lit);
        if (sym < 0) return -1;
        if (sym < 256) { if (s->outlen >= s->outcap) { s->err = 3; return -1; } s->out[s->outlen++] = (u8)sym; continue; }
        if (sym == 256) return 0;
        sym -= 257; if (sym >= 29) { s->err = 4; return -1; }
        int len = INF_LBASE[sym] + inf_bits(s, INF_LEXT[sym]);
        int ds = inf_decode(s, dist);
        if (ds < 0 || ds >= 30) { s->err = 5; return -1; }
        u32 d = INF_DBASE[ds] + (u32)inf_bits(s, INF_DEXT[ds]);
        if (s->err || d > s->outlen || s->outlen + (u32)len > s->outcap) { s->err = 6; return -1; }
        for (int i = 0; i < len; i++) { s->out[s->outlen] = s->out[s->outlen - d]; s->outlen++; }
    }
}
static InfHuff g_inf_hl, g_inf_hd;   // (static: too big for comfort on the stack)
__attribute__((noinline)) static int inf_inflate(const u8 *in, u32 inlen, u8 *out, u32 outcap) {   // zlib stream -> bytes written, or -1
    if (inlen < 2 || (in[0] & 0x0F) != 8 || ((in[0] << 8) | in[1]) % 31) return -1;
    Inf s = {in, inlen, 2, 0, 0, out, outcap, 0, 0};
    int last;
    do {
        last = inf_bits(&s, 1);
        int type = inf_bits(&s, 2);
        if (s.err) return -1;
        if (type == 0) {   // stored
            s.bitbuf = 0; s.bitcnt = 0;
            if (s.pos + 4 > s.inlen) return -1;
            u32 len = s.in[s.pos] | (s.in[s.pos + 1] << 8); s.pos += 4;
            if (s.pos + len > s.inlen || s.outlen + len > s.outcap) return -1;
            for (u32 i = 0; i < len; i++) s.out[s.outlen++] = s.in[s.pos++];
        } else if (type == 1) {   // fixed codes
            u8 l[288]; int i;
            for (i = 0; i < 144; i++) l[i] = 8;
            for (; i < 256; i++) l[i] = 9;
            for (; i < 280; i++) l[i] = 7;
            for (; i < 288; i++) l[i] = 8;
            inf_huff_build(&g_inf_hl, l, 288);
            for (i = 0; i < 30; i++) l[i] = 5;
            inf_huff_build(&g_inf_hd, l, 30);
            if (inf_block(&s, &g_inf_hl, &g_inf_hd)) return -1;
        } else if (type == 2) {   // dynamic codes
            static const u8 ORD[19] = {16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15};
            int nlen = inf_bits(&s, 5) + 257, ndist = inf_bits(&s, 5) + 1, ncode = inf_bits(&s, 4) + 4;
            u8 l[320]; int i;
            for (i = 0; i < 19; i++) l[i] = 0;
            for (i = 0; i < ncode; i++) l[ORD[i]] = (u8)inf_bits(&s, 3);
            if (s.err || nlen > 286 || ndist > 30) return -1;
            InfHuff hc; inf_huff_build(&hc, l, 19);
            for (i = 0; i < nlen + ndist;) {
                int sym = inf_decode(&s, &hc);
                if (sym < 0) return -1;
                if (sym < 16) { l[i++] = (u8)sym; continue; }
                int rep, val = 0;
                if (sym == 16) { if (!i) return -1; val = l[i - 1]; rep = 3 + inf_bits(&s, 2); }
                else if (sym == 17) rep = 3 + inf_bits(&s, 3);
                else rep = 11 + inf_bits(&s, 7);
                if (i + rep > nlen + ndist) return -1;
                while (rep--) l[i++] = (u8)val;
            }
            inf_huff_build(&g_inf_hl, l, nlen);
            inf_huff_build(&g_inf_hd, l + nlen, ndist);
            if (inf_block(&s, &g_inf_hl, &g_inf_hd)) return -1;
        } else return -1;
    } while (!last);
    return (int)s.outlen;
}

