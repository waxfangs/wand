/* WAND - the thumbsticks (see live.h). Runs inside the sound callback: no waiting, no memory asked for */
#include <math.h>
#include <string.h>
#include "live.h"
#include "sound.h"

#define PAST 16384                       /* the last third of a second, for the stutter */
#define ECHO 32768
#define TIME 18000                       /* 0.375 s */
static volatile float want[4];
static volatile int moved;
static float at[4];                      /* the sticks, gliding */
static float past[PAST][2], held[PAST][2], echo[ECHO][2], dark[2];
static int pw, ew, on, hp;               /* on: stuttering; hp: where in the slice */
static float env;
static float g, k, a1, a2, a3, z[2][2]; static int kind, count;      /* the filter */
static float hold[2]; static int held_for;

void live_set(float lx, float ly, float rx, float ry)
{
    want[0] = lx; want[1] = ly; want[2] = rx; want[3] = ry;
    if (fabsf(lx) + fabsf(ly) + fabsf(rx) + fabsf(ry) > .02f) moved = 1;
}
int live_moved(void) { int m = moved; moved = 0; return m; }
void live_reset(void)
{
    memset(at, 0, sizeof(at)); memset(past, 0, sizeof(past)); memset(echo, 0, sizeof(echo)); memset(z, 0, sizeof(z)); memset(dark, 0, sizeof(dark));
    on = 0; env = 0; kind = 0; count = 0;
}
float live_soft(float x)
{
    float a = fabsf(x);
    if (a <= .7f) return x;
    a = .7f + .29f * tanhf((a - .7f) / .29f);
    return x < 0 ? -a : a;
}
float live_speed(void)
{
    for (int i = 0; i < 4; i++) at[i] += (want[i] - at[i]) * .0012f;
    if (fabsf(at[0]) < 1e-4f) return 1;
    return exp2f(at[0] < 0 ? at[0] * 2.5f : at[0] * 1.5f);
}

static void filter(void)                 /* every so often is enough: the stick glides */
{
    float y = at[1];
    kind = y < -.01f ? -1 : y > .01f ? 1 : 0;
    float hz = y < 0 ? 15000 * exp2f(y * 6.6f) : 25 * exp2f(y * 7);
    g = tanf((float)M_PI * hz / RATE); k = 1.1f - .55f * fabsf(y);
    a1 = 1 / (1 + g * (g + k)); a2 = g * a1; a3 = g * a2;
}

void live_run(float *l, float *r)
{
    float *io[2] = { l, r };
    past[pw][0] = *l; past[pw][1] = *r;
    pw = (pw + 1) & (PAST - 1);

    /* stutter: hold on to the last moment */
    float a = fabsf(at[2]);
    int now = a > .2f;
    if (now && !on) { memcpy(held, past + pw, (size_t)(PAST - pw) * sizeof(past[0])); memcpy(held + PAST - pw, past, (size_t)pw * sizeof(past[0])); hp = 0; }
    on = now;
    env += ((now ? 1 : 0) - env) * .008f;
    if (env > .001f) {
        int len = (int)(RATE * .2f * exp2f(-4.2f * (a > .2f ? (a - .2f) / .8f : 0)));
        if (hp >= len) hp = 0;
        int p = PAST - len + (at[2] < 0 ? len - 1 - hp : hp), edge = hp < len - 1 - hp ? hp : len - 1 - hp;
        float w = edge < 60 ? edge / 60.f : 1;
        for (int c = 0; c < 2; c++) *io[c] = *io[c] * (1 - env) + held[p][c] * w * env;
        hp++;
    }

    /* crushed: fewer steps in time and in height */
    float y = at[3], down = y < -.03f ? -y : 0, up = y > .03f ? y : 0;
    if (down > 0) {
        if (++held_for >= 1 + (int)(down * down * 40)) { held_for = 0; float q = exp2f(9 - 7.2f * down); for (int c = 0; c < 2; c++) hold[c] = roundf(*io[c] * q) / q; }
        float m = down * 4 > 1 ? 1 : down * 4;
        for (int c = 0; c < 2; c++) *io[c] += (hold[c] - *io[c]) * m;
    }

    if (!(count++ & 31)) filter();
    if (kind) for (int c = 0; c < 2; c++) {
        float v3 = *io[c] - z[c][1], v1 = a1 * z[c][0] + a2 * v3, v2 = z[c][1] + a2 * z[c][0] + a3 * v3;
        z[c][0] = 2 * v1 - z[c][0]; z[c][1] = 2 * v2 - z[c][1];
        *io[c] = kind < 0 ? v2 : *io[c] - k * v1 - v2;
    } else z[0][0] = z[1][0] = 0, z[0][1] = *l, z[1][1] = *r;

    /* echo: the stick throws sound into it, and it dies away by itself */
    int e = (ew - TIME) & (ECHO - 1);
    float el = echo[e][0], er = echo[e][1], fb = .55f + .33f * up;
    dark[0] += (el - dark[0]) * .35f; dark[1] += (er - dark[1]) * .35f;
    echo[ew][0] = live_soft(*l * up + dark[1] * fb) + 1e-20f;             /* from side to side */
    echo[ew][1] = live_soft(*r * up * .6f + dark[0] * fb) + 1e-20f;
    ew = (ew + 1) & (ECHO - 1);
    *l = live_soft(*l + el * .8f); *r = live_soft(*r + er * .8f);
}
