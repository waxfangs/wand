/* WAND - a code turned into sound. Nothing here is random: the same code with the same
 * knobs is the same sound, sample for sample. What plays is exactly what a WAV gets. */
#ifndef SOUND_H
#define SOUND_H
#define RATE 48000
#define LONGEST 30                       /* seconds */
enum { TONE, GRAINS };
typedef struct { int mode, pitch, warm, blur, echo, crush, size; } Knobs;
#define PITCH_MIN (-60)                  /* semitones from 55 loops of a product's stripes a second */
#define PITCH_MAX 36
#define KNOB_MAX 10                      /* all the others: 0..10 */
typedef struct { float *s; int n; float gain; double cycle; } Loop;      /* s: left, right...; n frames; gain: what it's played at; cycle: frames in one run through the code */

/* the code as bars: widths, black first, then white, black... Up to 27 letters it's the real stripes,
 * longer it's the letters themselves, eight ons and offs each. Free it. n: bars, modules: total width */
unsigned char *sound_bars(const char *code, int *n, int *modules, int *striped);
double sound_hz(const Knobs *k);
int  sound_make(const char *code, const Knobs *k, Loop *o);
void sound_free(Loop *o);
int  sound_wav(const char *path, const Loop *o, int loops);      /* 24 bit stereo, with its loop marked if it is one. 0: errno says why */
void sound_name(const char *code, const char *what, char *o, int size);    /* a safe file name, no ending */
#endif
