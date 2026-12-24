/* checks the sounds: same in, same out; loops meet; levels are safe; WAVs hold what played.
 * ./sound out/ also leaves a few WAVs there */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../live.h"
#include "../sound.h"
#define CHECK(x) do { if (!(x)) { printf("FAILED line %d: %s (%s mode %d pitch %d warm %d blur %d size %d)\n", __LINE__, #x, name, k.mode, k.pitch, k.warm, k.blur, k.size); return 1; } } while (0)
int main(int argc, char **argv)
{
    static char text[1400], huge[4297];
    for (int i = 0; i < 1399; i++) text[i] = "the moss grows where no one looks. "[i % 35];
    for (int i = 0; i < 4296; i++) huge[i] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789"[i * 7 % 36];
    const char *codes[] = { "5000159407236", "012345678905", "5000159407237", "A", "ABCDEFGHIJKLMNOPQRSTUVWXY", "https://example.org/a/long/path?with=things&and=more", text, huge };
    static const Knobs ks[] = { {TONE,0,0,0,0,0,5}, {TONE,-60,0,0,0,0,5}, {TONE,36,0,10,0,0,5}, {TONE,0,10,0,0,0,5}, {TONE,-12,6,7,0,0,5}, {TONE,-48,0,10,0,0,5}, {GRAINS,0,0,0,0,0,0}, {GRAINS,12,0,3,0,0,5}, {GRAINS,-12,8,10,0,0,10}, {GRAINS,36,10,0,0,0,3}, {GRAINS,-60,10,10,0,0,0}, {TONE,-40,0,0,10,0,5}, {GRAINS,0,3,2,6,4,4}, {TONE,0,0,0,0,10,5}, {GRAINS,7,10,10,10,10,10} };
    double worst = 0; int made = 0;
    for (int c = 0; c < 8; c++) for (int i = 0; i < 15; i++) {
        Knobs k = ks[i]; const char *name = c > 4 ? "long" : codes[c]; Loop a, b;
        CHECK(sound_make(codes[c], &k, &a)); CHECK(sound_make(codes[c], &k, &b));
        CHECK(a.n == b.n && !memcmp(a.s, b.s, (size_t)a.n * 8));
        CHECK(a.n > 200 && a.n <= LONGEST * RATE + 1);
        double sq = 0, peak = 0, step = 0;
        for (int j = 0; j < a.n * 2; j++) { double v = a.s[j]; CHECK(isfinite(v)); sq += v * v; if (fabs(v) > peak) peak = fabs(v); if (j > 1) step = fmax(step, fabs(v - a.s[j - 2])); }
        double seam = fmax(fabs(a.s[0] - a.s[2 * a.n - 2]), fabs(a.s[1] - a.s[2 * a.n - 1])), loud = sqrt(sq / (a.n * 2)) * a.gain;
        CHECK(peak < .701 && peak > .69 && loud < .171 && loud > .01);
        CHECK(seam <= fmax(step * 1.001, .004));                     /* the join is no rougher than the sound itself */
        worst = fmax(worst, seam); made++;
        if (argc > 1 && c < 6) {
            char f[300], nm[80]; sound_name(codes[c], k.mode ? "grains" : "tone", nm, sizeof(nm)); snprintf(f, sizeof(f), "%s/%s-%02d.wav", argv[1], nm, i);
            CHECK(sound_wav(f, &a, 1));
        }
        if (c == 0 || c == 6) printf("%-14.14s %s p%+d w%d b%d s%d: %.2f s, rms %.3f gain %.2f\n", codes[c], k.mode ? "grains" : "tone  ", k.pitch, k.warm, k.blur, k.size, a.n / (double)RATE, sqrt(sq / (a.n * 2)), a.gain);
        sound_free(&a); sound_free(&b);
    }
    /* one digit different is a different sound */
    { Knobs k = ks[0]; const char *name = "pair"; Loop a, b; sound_make("5000159407236", &k, &a); sound_make("5000159407243", &k, &b);
      double d = 0; for (int j = 0; j < 2000; j++) d += fabs(a.s[2 * j] - b.s[2 * j]); CHECK(d > 50); sound_free(&a); sound_free(&b); }
    /* the sticks: thrown about wildly it stays finite and never past 1; let go, and it's the plain sound again */
    { Knobs k = ks[0]; const char *name = "sticks"; Loop a; sound_make(codes[0], &k, &a); live_reset(); double pos = 0; unsigned r = 1; double wild = 0;
      for (int i = 0; i < 40 * RATE; i++) {
          if (i % 2000 == 0) { float s[4]; for (int c = 0; c < 4; c++) { r = r * 1664525u + 1013904223u; s[c] = i < 20 * RATE ? (int)(r >> 16) % 2001 / 1000.f - 1 : 0; } live_set(s[0], s[1], s[2], s[3]); }
          pos += live_speed(); while (pos >= a.n) pos -= a.n;
          float l = a.s[2 * (int)pos] * a.gain, q = a.s[2 * (int)pos + 1] * a.gain, l0 = l; live_run(&l, &q);
          CHECK(isfinite(l) && isfinite(q) && fabsf(l) < 1 && fabsf(q) < 1); wild = fmax(wild, fabs(l));
          if (i > 39 * RATE) CHECK(fabsf(l - l0) < .002f);
      } CHECK(wild > .2); sound_free(&a); }
    printf("SOUND GOOD (%d made)\n", made);
    return 0;
}
