/* WAND - a code turned into sound (see sound.h) */
#include <errno.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "about.h"
#include "sound.h"
/* only powf and friends in here: the double pow, exp and log need a newer system than the Brick's */

unsigned char *sound_bars(const char *code, int *n, int *modules, int *striped)
{
    int len = (int)strlen(code);
    unsigned char *w = malloc((size_t)len * 8 + 240);
    if (!w || !len) { free(w); return NULL; }
    *n = stripes(code, w, 220, modules);
    *striped = *n > 0;
    if (*n) return w;
    int on = 1, k = 0;                           /* a run at a time; the first may be 0 wide if it starts white */
    w[0] = 0;
    for (int i = 0; i < len * 8; i++) {
        int b = (unsigned char)code[i / 8] >> (7 - i % 8) & 1;
        if (b != on || w[k] == 255) { if (b == on) w[++k] = 0; w[++k] = 0; on = b; }
        w[k]++;
    }
    *n = k + 1; *modules = len * 8;
    return w;
}

double sound_hz(const Knobs *k) { return 55 * powf(2, k->pitch / 12.f); }

/* ---------- the wave: black pushes out, white pulls in ---------- */

typedef struct { float *sum; int n; } Wave;      /* running total, so any stretch of it can be averaged: that keeps edges clean */

static int wave_make(Wave *w, const unsigned char *bars, int n, int modules)
{
    w->sum = malloc(((size_t)modules + 1) * sizeof(float));
    w->n = modules;
    if (!w->sum) return 0;
    int black = 0, at = 0;
    for (int i = 0; i < n; i += 2) black += bars[i];
    double mean = (2. * black - modules) / modules, s = 0;
    w->sum[0] = 0;
    for (int i = 0; i < n; i++) for (int k = 0; k < bars[i]; k++) { s += (i & 1 ? -1 : 1) - mean; w->sum[++at] = (float)s; }
    return 1;
}
static inline float total(const Wave *w, double p)
{
    int i = (int)p;
    if (i >= w->n) i = w->n - 1;
    return w->sum[i] + (w->sum[i + 1] - w->sum[i]) * (float)(p - i);
}
static inline float wave_at(const Wave *w, double *p, double inc)
{
    double q = *p + inc;
    float a = -total(w, *p), wraps = 0;
    while (q >= w->n) { q -= w->n; wraps += w->sum[w->n]; }
    *p = q;
    return (a + wraps + total(w, q)) / (float)inc;
}

/* ---------- softening ---------- */

typedef struct { float b0, a1, a2, z1, z2; } Lp;
static void lp_set(Lp *f, float hz)
{
    float w = 2 * (float)M_PI * hz / RATE, al = sinf(w) / (2 * .62f), c = cosf(w), a0 = 1 + al;
    f->b0 = (1 - c) / 2 / a0; f->a1 = -2 * c / a0; f->a2 = (1 - al) / a0; f->z1 = f->z2 = 0;
}
static inline float lp_run(Lp *f, float x)
{
    float y = f->b0 * x + f->z1;
    f->z1 = 2 * f->b0 * x - f->a1 * y + f->z2;
    f->z2 = f->b0 * x - f->a2 * y;
    return y + 1e-20f;
}

/* a small room: four delays feeding each other */
#define ROOM 8192
typedef struct { float d[4][ROOM], damp[4]; int at; } Room;
static void room_run(Room *r, float *l, float *rr, float wet, float fb)
{
    static const int len[4] = { 3571, 4513, 5779, 7349 };
    float o[4], s = 0;
    for (int i = 0; i < 4; i++) { o[i] = r->d[i][(r->at - len[i]) & (ROOM - 1)]; r->damp[i] += (o[i] - r->damp[i]) * .45f; s += r->damp[i]; }
    for (int i = 0; i < 4; i++) r->d[i][r->at] = (i & 1 ? *rr : *l) + (r->damp[i] - s * .5f) * fb + 1e-20f;
    r->at = (r->at + 1) & (ROOM - 1);
    *l = *l * (1 - wet * .5f) + (o[0] + o[2]) * wet * .6f;
    *rr = *rr * (1 - wet * .5f) + (o[1] + o[3]) * wet * .6f;
}

/* the loop goes round until the filters have settled, then once more to keep: so its end meets its start */
static int soften(Loop *o, const Knobs *k)
{
    if (!k->warm && !k->blur && !k->echo && !k->crush) return 1;
    enum { WAIT = 17280 };                       /* the echo: 0.36 s */
    float (*d)[2] = calloc(WAIT, sizeof(*d)), efb = k->echo * .082f, held[2] = { 0, 0 };
    int step = 1 + k->crush * k->crush / 3, dp = 0;
    float q = powf(2, 8.5f - .7f * k->crush);
    Lp f[4];
    Room *r = calloc(1, sizeof(*r));
    float *out = malloc((size_t)o->n * 2 * sizeof(float));
    if (!r || !out || !d) { free(r); free(out); free(d); return 0; }
    float hz = 14000 * powf(2, -.58f * k->warm), wet = k->blur * .075f, fb = .5f + k->blur * .044f;
    for (int i = 0; i < 4; i++) lp_set(&f[i], hz);
    int settle = k->blur ? (int)(RATE * .11f * 6 / -logf(fb)) : RATE / 4;
    if (k->echo) { int e = (int)(WAIT * 6 / -logf(efb)); if (e > settle) settle = e; }
    int start = o->n - settle % o->n;
    for (int i = -settle; i < o->n; i++) {
        int at = i < 0 ? (start + i + settle) % o->n : i;
        float l = o->s[2 * at], rr = o->s[2 * at + 1];
        if (k->crush) { if (((at % step) + step) % step == 0) { held[0] = roundf(l * q) / q; held[1] = roundf(rr * q) / q; } l = held[0]; rr = held[1]; }
        if (k->warm) { l = lp_run(&f[1], lp_run(&f[0], l)); rr = lp_run(&f[3], lp_run(&f[2], rr)); }
        if (k->echo) { float a = d[dp][0], b = d[dp][1]; d[dp][0] = l + b * efb + 1e-20f; d[dp][1] = rr + a * efb + 1e-20f; if (++dp == WAIT) dp = 0; l += a * efb; rr += b * efb; }
        if (k->blur) room_run(r, &l, &rr, wet, fb);
        if (i >= 0) { out[2 * i] = l; out[2 * i + 1] = rr; }
    }
    free(r); free(d); free(o->s);
    o->s = out;
    return 1;
}

/* cut short? Then the end melts into what came before the start */
static void join(Loop *o, int extra)
{
    for (int i = 0; i < extra; i++) {
        float a = (float)i / extra;
        for (int c = 0; c < 2; c++) o->s[2 * i + c] = o->s[2 * i + c] * a + o->s[2 * (o->n + i) + c] * (1 - a);
    }
}

static int make_tone(const Wave *w, const Knobs *k, Loop *o)
{
    /* a product is 95 wide: its pitch is how often it goes round. Longer codes run at the same speed, so they go round slower */
    double cycle = w->n / (sound_hz(k) * 95) * RATE, most = (double)LONGEST * RATE;
    int turns = (int)(8. * RATE / cycle + .5), cut = 0;
    if (turns < 1) turns = 1;
    double len = turns * cycle;
    if (len > most) { cut = RATE / 20; len = most; }
    o->n = (int)(len + .5);
    double inc = cut ? w->n / cycle : (double)turns * w->n / o->n;
    o->cycle = w->n / inc;
    o->s = malloc((size_t)(o->n + cut) * 2 * sizeof(float));
    if (!o->s) return 0;
    /* blur also brings in two more of it, one a turn quicker and one a turn slower: they drift apart and meet again at the loop */
    double p = 0, pl = 0, pr = 0, each = cut ? 0 : (double)w->n / o->n;
    double il = inc + each, ir = inc + (turns > 1 ? -each : 2 * each);
    float mixin = cut ? 0 : k->blur * .08f;
    for (int i = 0; i < o->n + cut; i++) {
        float m = wave_at(w, &p, inc), l = m, r = m;
        if (mixin > 0) { l += wave_at(w, &pl, il) * mixin; r += wave_at(w, &pr, ir) * mixin; }
        o->s[2 * i] = l; o->s[2 * i + 1] = r;
    }
    if (cut) join(o, cut);
    return 1;
}

/* each black bar is a grain as long as the bar is wide, each white one the silence after it. The grain is a piece of
 * the tone, starting at that bar. Wider bars are lower. The left of the barcode is in your left ear */
static int make_grains(const Wave *w, const unsigned char *bars, int n, const Knobs *k, Loop *o)
{
    static const double RATIO[5] = { 1, 2, 1, 1.5, .5 };
    double unit = .008 * powf(1.36f, k->size) * RATE, len = unit * w->n, most = (double)LONGEST * RATE;
    if (len > most) len = most;
    o->n = (int)(len + .5); o->cycle = o->n;
    o->s = calloc((size_t)o->n * 2, sizeof(float));
    if (!o->s) return 0;
    double base = sound_hz(k) * 95 / RATE;
    float edge = .06f + k->blur * .044f, wide = 1 + k->blur * .55f;
    int at = 0;
    for (int i = 0; i < n; at += bars[i++]) {
        if (i & 1 || !bars[i]) continue;
        int from = (int)(at * unit), d = (int)(bars[i] * unit * wide);
        if (from >= o->n) break;
        if (d > o->n) d = o->n;
        double p = at, inc = base * RATIO[bars[i] > 4 ? 0 : bars[i]];
        float pan = (float)at / w->n * .8f + .1f, gl = cosf(pan * (float)M_PI / 2), gr = sinf(pan * (float)M_PI / 2);
        int e = (int)(d * edge);
        if (e < 48) e = 48;
        if (e > d / 2) e = d / 2;
        for (int j = 0; j < d; j++) {
            int near = j < d - 1 - j ? j : d - 1 - j;
            float g = near >= e ? 1 : .5f - .5f * cosf((float)M_PI * near / e), v = wave_at(w, &p, inc) * g;
            int q = from + j;
            if (q >= o->n) q -= o->n;
            o->s[2 * q] += v * gl; o->s[2 * q + 1] += v * gr;
        }
    }
    return 1;
}

int sound_make(const char *code, const Knobs *k, Loop *o)
{
    int n, modules, striped, ok;
    Wave w = { 0 };
    memset(o, 0, sizeof(*o));
    unsigned char *bars = sound_bars(code, &n, &modules, &striped);
    if (!bars) return 0;
    ok = wave_make(&w, bars, n, modules) && (k->mode == GRAINS ? make_grains(&w, bars, n, k, o) : make_tone(&w, k, o)) && soften(o, k);
    free(bars); free(w.sum);
    if (!ok) { sound_free(o); return 0; }
    double mean[2] = { 0, 0 }, sq = 0;
    float peak = 1e-6f;
    for (int i = 0; i < o->n * 2; i++) mean[i & 1] += o->s[i];
    for (int i = 0; i < o->n * 2; i++) {
        o->s[i] -= (float)(mean[i & 1] / o->n);
        float a = fabsf(o->s[i]);
        if (a > peak) peak = a;
    }
    for (int i = 0; i < o->n * 2; i++) { o->s[i] *= .7f / peak; sq += o->s[i] * o->s[i]; }
    /* played at one loudness whatever the code, so none of them jumps out at you in headphones */
    float rms = (float)sqrt(sq / (o->n * 2));
    o->gain = rms > .17f ? .17f / rms : 1;
    return 1;
}
void sound_free(Loop *o) { free(o->s); memset(o, 0, sizeof(*o)); }

static void le(unsigned char *p, uint32_t v, int n) { while (n--) { *p++ = (unsigned char)v; v >>= 8; } }
int sound_wav(const char *path, const Loop *o, int loops)
{
    unsigned char h[44 + 68], *b = malloc(6 * 4096);
    char tmp[512];
    uint32_t data = (uint32_t)o->n * 6;
    if (!b) return 0;
    snprintf(tmp, sizeof(tmp), "%s.part", path);
    size_t hs = loops ? sizeof(h) : 44;
    memset(h, 0, sizeof(h));
    memcpy(h, "RIFF", 4); le(h + 4, data + (uint32_t)hs - 8, 4); memcpy(h + 8, "WAVEfmt ", 8); le(h + 16, 16, 4);
    le(h + 20, 1, 2); le(h + 22, 2, 2); le(h + 24, RATE, 4); le(h + 28, RATE * 6, 4); le(h + 32, 6, 2); le(h + 34, 24, 2);
    if (loops) { memcpy(h + 36, "smpl", 4); le(h + 40, 60, 4); le(h + 52, 1000000000u / RATE, 4); le(h + 56, 60, 4); le(h + 72, 1, 4); le(h + 92, (uint32_t)o->n - 1, 4); }
    memcpy(h + hs - 8, "data", 4); le(h + hs - 4, data, 4);
    errno = 0;
    FILE *f = fopen(tmp, "wb");
    int ok = f && fwrite(h, hs, 1, f) == 1;
    for (int i = 0; ok && i < o->n;) {
        int m = o->n - i > 4096 ? 4096 : o->n - i;
        for (int j = 0; j < m * 2; j++) { float v = o->s[2 * i + j]; v = v > 1 ? 1 : v < -1 ? -1 : v; le(b + 3 * j, (uint32_t)(int32_t)lrintf(v * 8388607), 3); }
        ok = fwrite(b, 6, (size_t)m, f) == (size_t)m;
        i += m;
    }
    ok = ok && fflush(f) == 0 && fsync(fileno(f)) == 0;
    if (f) ok = fclose(f) == 0 && ok;
    ok = ok && rename(tmp, path) == 0;
    if (!ok) { int e = errno; unlink(tmp); errno = e; }
    free(b);
    return ok;
}

void sound_name(const char *code, const char *what, char *o, int size)
{
    char c[33];
    int n = 0, gap = 0;
    const char *s = strstr(code, "://") ? strstr(code, "://") + 3 : code;
    for (; *s && n < 32; s++) {
        int ok = (*s >= '0' && *s <= '9') || (*s >= 'a' && *s <= 'z') || (*s >= 'A' && *s <= 'Z');
        if (ok) { if (gap && n && n < 31) c[n++] = '-'; c[n++] = *s; }
        gap = !ok;
    }
    c[n] = 0;
    snprintf(o, (size_t)size, "%s-%s", n ? c : "code", what);
}
