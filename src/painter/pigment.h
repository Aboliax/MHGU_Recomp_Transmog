// Pigments: colours that change by themselves, made once and put on as many zones as wanted. A pigment is up to 8 colours (as many as the
// game's own rainbow has); each has a strength, a time it holds and a time to fade into the next. Kept in the save folder, pigments.bin:
// "ZPG1", then 100 records as below. A zone names its pigment by number (zonepaint.bin), so a change here shows everywhere at once.
#define NPIG 100u
#define NSTEP 8u
typedef struct { u32 rgb; u16 str, hold, fade, pad; } PStep;   // percent, 1/100 s, 1/100 s
typedef struct { char name[24]; u32 n; PStep s[NSTEP]; } Pig;   // n 0: a free place
static Pig g_pig[NPIG]; static u32 g_ms, g_psave;
static int pig_on(u32 pz) { return (pz & 0x80) && (pz & 0x7F) && (pz & 0x7F) <= NPIG && g_pig[(pz & 0x7F) - 1].n; }   // a zone's pigment byte: number from 1, bit 7 in use
static u32 pig_len(const Pig *p) { u32 t = 0; for (u32 i = 0; i < p->n; i++) t += p->s[i].hold + p->s[i].fade; return t; }
static void pig_at(const Pig *p, u32 t, float *o) {   // the colour t hundredths into the round, 1 = the full colour
    u32 n = p->n > NSTEP ? NSTEP : p->n, a = 0, b = 0; float k = 0;
    if (n > 1) for (u32 i = 0; i < n; i++) {
        const PStep *s = &p->s[i]; if (t < s->hold) { a = b = i; break; } t -= s->hold;
        if (t < s->fade) { a = i; b = (i + 1) % n; k = (float)t / (float)s->fade; break; } t -= s->fade;
    }
    for (u32 c = 0; c < 3; c++) {
        float x = (float)(p->s[a].rgb >> (16 - 8 * c) & 255) * (float)p->s[a].str, y = (float)(p->s[b].rgb >> (16 - 8 * c) & 255) * (float)p->s[b].str;
        o[c] = (x + (y - x) * k) * (1.0f / 25500.0f);
    }
}
static void pig_now(const Pig *p, float *o) { u32 l = pig_len(p); pig_at(p, l ? g_ms / 10 % l : 0, o); }
static u32 pig_rgb(const float *o) { u32 c = 0; for (u32 i = 0; i < 3; i++) { float v = o[i] * 255 + 0.5f; c = c << 8 | (v > 255 ? 255 : (u32)v); } return c; }
static u32 pig_see(const Pig *p) { float o[3]; pig_now(p, o); return pig_rgb(o); }
static void pig_name(char *o, u32 i) { const char *s = "Pigment "; while (*s) *o++ = *s++; if (++i > 99) *o++ = (char)('0' + i / 100); if (i > 9) *o++ = (char)('0' + i / 10 % 10); *o++ = (char)('0' + i % 10); *o = 0; }
static void pig_first(void) {   // the one to begin with: the eight colours of the game's rainbow
    static const u32 R[8] = {0xE37EED, 0xC19FFF, 0x9ACCF1, 0x79E585, 0xBDF366, 0xF5EC63, 0xF08D5C, 0xE878A1};
    for (u32 i = 0; i < 8; i++) g_pig[0].name[i] = "Rainbow"[i];
    g_pig[0].n = 8; for (u32 i = 0; i < 8; i++) g_pig[0].s[i] = (PStep){R[i], 100, 0, 100, 0};
}
static int pig_ok(const Pig *p) {
    if (p->n > NSTEP || p->name[23]) return 0;
    for (u32 i = 0; i < NSTEP; i++) if (p->s[i].str > 300 || p->s[i].hold > 1000 || p->s[i].fade > 1000) return 0;
    return 1;
}
