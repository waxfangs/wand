/* WAND - playing (see play.h). What's here was learned the hard way in ETHER, STITCH and SKIFF:
 *  - the Brick's chip keeps its own volume at 0 until something raises it (trimui/sound.sh does)
 *  - the speaker only plays through the system's own output, so that is tried first
 *  - a dongle is opened by name, with its volume all the way up, and the app does the rest */
#include <SDL.h>
#include <dirent.h>
#include <fcntl.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/ioctl.h>
#include <unistd.h>
#include <linux/input.h>
#include "linemix.h"
#include "live.h"
#include "log.h"
#include "play.h"
#include "volkeys.h"

#define STEPS 20
#define MELT (RATE / 12)

typedef struct { float *s; int n; float gain; } Tape;
/* shared with the callback, only touched with the device locked */
static Tape cur, old;
static double pos, old_pos;
static int melt, stopping;
static long long left;                           /* frames until it fades by itself, -1: never */
static float level;                              /* the volume, gliding */
static volatile float want_level;
static volatile int at_end;
/* everything played since it started, for when the sticks were used: the last minute of it */
#define TAKE (60 * RATE)
static float *take;
static volatile int take_w, take_n, take_live, take_hold;

static SDL_AudioDeviceID dev;
static int vol = 9, choice, direct, dongle, jack_was = -2, have_audio, failed;
static char full_card[32], where[40] = "", card_now[32];
static double looked, idle_since;

static void callback(void *u, Uint8 *stream, int len)
{
    (void)u;
    float *o = (float *)stream;
    int n = len / (int)(2 * sizeof(float));
    for (int i = 0; i < n; i++) {
        float l = 0, r = 0, speed = live_speed();
        if (cur.s) {
            int p = (int)pos, q = p + 1 < cur.n ? p + 1 : 0;
            float g = cur.gain, f = (float)(pos - p);
            if (melt > 0) g *= 1 - (float)melt / MELT;
            l = (cur.s[2 * p] * (1 - f) + cur.s[2 * q] * f) * g; r = (cur.s[2 * p + 1] * (1 - f) + cur.s[2 * q + 1] * f) * g;
            pos += speed;
            while (pos >= cur.n) pos -= cur.n;
        }
        if (melt > 0) {
            if (old.s) {
                int p = (int)old_pos;
                float g = old.gain * (float)melt / MELT;
                l += old.s[2 * p] * g; r += old.s[2 * p + 1] * g;
                old_pos += speed;
                while (old_pos >= old.n) old_pos -= old.n;
            }
            melt--;
        }
        live_run(&l, &r);
        if (take && !take_hold && !stopping) { take[2 * take_w] = l; take[2 * take_w + 1] = r; take_w = take_w + 1 < TAKE ? take_w + 1 : 0; if (take_n < TAKE) take_n++; }
        if (left > 0 && --left == 0) stopping = 1;
        float to = stopping ? 0 : want_level;
        level += (to - level) * (stopping ? .0006f : .002f);
        if (stopping && level < .0004f) { level = 0; at_end = 1; }
        o[2 * i] = live_soft(l * level); o[2 * i + 1] = live_soft(r * level);
    }
}

static void set_level(void) { float k = (float)vol / STEPS; want_level = k * k * 1.6f; }

/* ---------- where to ---------- */

int play_jack(void)
{
    for (int i = 0; i < 32; i++) {
        char p[40]; unsigned char can[SW_MAX / 8 + 1] = { 0 }, is[SW_MAX / 8 + 1] = { 0 };
        snprintf(p, sizeof(p), "/dev/input/event%d", i);
        int f = open(p, O_RDONLY | O_NONBLOCK | O_CLOEXEC), r = -1;
        if (f < 0) continue;
        if (ioctl(f, EVIOCGBIT(EV_SW, sizeof(can)), can) >= 0 && (can[SW_HEADPHONE_INSERT / 8] >> SW_HEADPHONE_INSERT % 8 & 1) && ioctl(f, EVIOCGSW(sizeof(is)), is) >= 0)
            r = is[SW_HEADPHONE_INSERT / 8] >> SW_HEADPHONE_INSERT % 8 & 1;
        close(f);
        if (r >= 0) return r;
    }
    return -1;
}

static void brick_ready(void)                    /* the chip's volume up, and the speaker on or off */
{
    int jack = play_jack();
    const char *how = choice == OUT_SPEAKER ? "speaker" : choice == OUT_PHONES ? "phones" : jack == 1 ? "phones" : jack == 0 ? "speaker" : "both";
    char cmd[80];
    snprintf(cmd, sizeof(cmd), "sh ./sound.sh %s >> launch-log.txt 2>&1", how);
    int r = system(cmd);
    if (jack != jack_was) nlog("headphone jack: %s", jack < 0 ? "the Brick doesn't say" : jack ? "in use" : "empty");
    jack_was = jack;
    nlog("the Brick's own sound: %s%s", how, r ? " (sound.sh had trouble)" : "");
    snprintf(where, sizeof(where), "%s", !strcmp(how, "both") ? "Brick" : !strcmp(how, "phones") ? "Headphones" : "Speaker");
}

static SDL_AudioDeviceID open_one(const char *alsa, const char *label)
{
    SDL_AudioSpec want, have;
    SDL_zero(want);
    want.freq = RATE; want.format = AUDIO_F32SYS; want.channels = 2; want.samples = 1024; want.callback = callback;
    if (alsa) setenv("AUDIODEV", alsa, 1);       /* SDL's ALSA driver opens this for the default device */
    SDL_AudioDeviceID id = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
    if (alsa) unsetenv("AUDIODEV");
    if (id) nlog("playing on %s (%s), %d frames", label, alsa ? alsa : "default", have.samples);
    else nlog("%s (%s) wouldn't open: %s", label, alsa ? alsa : "default", SDL_GetError());
    return id;
}

typedef struct { char id[32]; int usb; } Card;
static int cards(Card *c, int max)
{
    const char *root = getenv("WAND_ROOT"), *d = SDL_GetCurrentAudioDriver();
    char p[300], line[256], kind[32];
    int n = 0, num;
    if (!root && (!d || strcmp(d, "alsa"))) return 0;
    snprintf(p, sizeof(p), "%s/proc/asound/cards", root ? root : "");
    FILE *f = fopen(p, "r");
    while (f && n < max && fgets(line, sizeof(line), f)) {
        if (sscanf(line, " %d [%31[^] ] %*[^:]: %31s", &num, c[n].id, kind) != 3) continue;
        snprintf(p, sizeof(p), "%s/proc/asound/card%d/pcm0p", root ? root : "", num);
        if (access(p, F_OK)) continue;           /* it can't play: a camera's microphone, say */
        c[n++].usb = !strncasecmp(kind, "usb", 3);
    }
    if (f) fclose(f);
    return n;
}

static void open_dev(void)
{
    Card c[8];
    char a[64];
    int n = cards(c, 8);
    dev = 0; dongle = 0; card_now[0] = 0;
    if (choice == OUT_AUTO || choice == OUT_DONGLE)
        for (int i = 0; i < n && !dev; i++) if (c[i].usb) {
            snprintf(a, sizeof(a), "plughw:CARD=%s,DEV=0", c[i].id);
            if (!(dev = open_one(a, "the dongle"))) continue;
            dongle = 1;
            snprintf(card_now, sizeof(card_now), "%s", c[i].id);
            snprintf(where, sizeof(where), "Dongle");
            if (strcmp(full_card, c[i].id)) { line_mix_full(c[i].id); snprintf(full_card, sizeof(full_card), "%s", c[i].id); }
        }
    if (!dev && choice == OUT_DONGLE) { snprintf(where, sizeof(where), "No dongle found"); return; }
    if (!dev) {
        brick_ready();
        for (int k = 0; k < 2 && !dev; k++) {
            if (k == direct) { dev = open_one(NULL, "the Brick, through the system"); continue; }
            for (int i = 0; i < n && !dev; i++) if (!c[i].usb) { snprintf(a, sizeof(a), "plughw:CARD=%s,DEV=0", c[i].id); dev = open_one(a, "the Brick, direct"); }
        }
    }
    if (!dev) { snprintf(where, sizeof(where), "No sound"); return; }
    SDL_PauseAudioDevice(dev, 0);
}

static void close_dev(void) { if (dev) SDL_CloseAudioDevice(dev); dev = 0; }
static void forget(Tape *t) { free(t->s); memset(t, 0, sizeof(*t)); }
static void all_quiet(void) { close_dev(); forget(&cur); forget(&old); melt = 0; level = 0; stopping = 0; at_end = 0; left = -1; }

void play_open(void)
{
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) { nlog("no sound: %s", SDL_GetError()); snprintf(where, sizeof(where), "No sound"); return; }
    have_audio = 1;
    nlog("audio driver: %s", SDL_GetCurrentAudioDriver() ? SDL_GetCurrentAudioDriver() : "none");
    volkeys_open();
    set_level();
}
void play_close(void)
{
    if (dev && cur.s) { stopping = 1; SDL_Delay(120); }
    all_quiet();
    free(take); take = NULL;
    line_mix_restore();
    volkeys_close();
}

void play_loop(const Loop *l, double seconds)
{
    if (!have_audio || !l->s) return;
    Tape t = { malloc((size_t)l->n * 2 * sizeof(float)), l->n, l->gain }, was = { 0 };
    if (!t.s) return;
    memcpy(t.s, l->s, (size_t)l->n * 2 * sizeof(float));
    if (dev) SDL_LockAudioDevice(dev);
    int going = dev && cur.s && !stopping;
    was = old;
    old = cur; old_pos = pos;
    /* a knob was turned: stay at the same place in it */
    pos = going && cur.n ? (int)(pos / cur.n * t.n) % t.n : 0;
    cur = t;
    melt = old.s ? MELT : 0;
    stopping = 0; at_end = 0;
    if (!going) { live_reset(); if (!take) take = malloc((size_t)TAKE * 2 * sizeof(float)); take_w = take_n = take_live = 0; }
    if (!going || seconds > 0) left = seconds > 0 ? (long long)(seconds * RATE) : -1;
    if (dev) SDL_UnlockAudioDevice(dev);
    forget(&was);
    if (!dev) { open_dev(); failed = !dev; if (!dev) { forget(&cur); forget(&old); } }
}
void play_stop(void) { if (dev) { SDL_LockAudioDevice(dev); stopping = 1; SDL_UnlockAudioDevice(dev); } }
int play_on(void) { return dev && cur.s && !stopping; }
int play_live_s(void) { return take_live ? (take_n + RATE / 2) / RATE : 0; }
void play_live_forget(void) { take_live = 0; }
int play_live(Loop *o)
{
    memset(o, 0, sizeof(*o));
    if (!take || !take_live || take_n < RATE / 10) return 0;
    take_hold = 1;
    SDL_Delay(30);                               /* the callback is past it now */
    int n = take_n, from = n < TAKE ? 0 : take_w;
    float peak = 1e-6f;
    if ((o->s = malloc((size_t)n * 2 * sizeof(float)))) {
        o->n = n; o->gain = 1; o->cycle = n;
        for (int i = 0, j = from; i < n; i++) { for (int c = 0; c < 2; c++) { float v = o->s[2 * i + c] = take[2 * j + c]; if (fabsf(v) > peak) peak = fabsf(v); } if (++j == TAKE) j = 0; }
        for (int i = 0; i < n * 2; i++) o->s[i] *= .7f / peak;
        for (int i = 0; i < RATE / 100 && i < n; i++) for (int c = 0; c < 2; c++) o->s[2 * (n - 1 - i) + c] *= i / (RATE / 100.f);      /* no click where it's cut */
    }
    take_w = take_n = take_live = 0;             /* the next take starts here */
    take_hold = 0;
    return o->s != NULL;
}
float play_at(void)
{
    if (!dev || !cur.s) return 0;
    double p = pos - 1024;                       /* what's heard now was handed over a moment ago */
    if (p < 0) p += cur.n;
    return (float)(p / cur.n);
}

void play_tick(double now)
{
    if (live_moved() && dev && cur.s && !stopping) take_live = 1;
    if (!dev) return;
    if (at_end) { all_quiet(); idle_since = now; return; }      /* the sound card sleeps when nothing plays */
    if (now - looked < 1.5) return;
    looked = now;
    Card c[8];
    int n = cards(c, 8), here = 0, usb = 0;
    for (int i = 0; i < n; i++) { if (c[i].usb) usb = 1; if (!strcmp(c[i].id, card_now)) here = 1; }
    int move = dongle ? !here : choice == OUT_AUTO && usb;
    if (!dongle && choice == OUT_AUTO && jack_was >= 0) { int j = play_jack(); if (j >= 0 && j != jack_was) { if (!j) { nlog("headphones out: quiet"); all_quiet(); } else { close_dev(); open_dev(); } return; } }
    if (!move) return;
    /* pulled out while it plays: go quiet, rather than carry on out loud through the speaker */
    if (dongle) { nlog("the dongle is gone: quiet"); full_card[0] = 0; all_quiet(); where[0] = 0; return; }
    nlog("a dongle is here");
    close_dev(); open_dev();
    if (!dev) all_quiet();
}
void play_removed(unsigned id) { if (dev && id == dev) { nlog("the sound output was unplugged: quiet"); full_card[0] = 0; all_quiet(); where[0] = 0; } }

void play_out(int out, int d)
{
    int was = dev != 0;
    if (out == choice && d == direct) return;
    choice = out; direct = d;
    close_dev();
    where[0] = 0;
    if (was && cur.s) { level = 0; open_dev(); if (!dev) all_quiet(); }
}
void play_set_volume(int v) { vol = v < 0 ? 0 : v > STEPS ? STEPS : v; set_level(); }
int play_volume(int by) { play_set_volume(vol + by); return vol; }
const char *play_where(void) { return where; }
int play_on_dongle(void) { return dev && dongle; }
