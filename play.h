/* WAND - playing a loop, and getting it to the right place: the Brick's speaker, headphones in the
 * bottom, or a USB dongle. The app has its own volume, which always works. */
#ifndef PLAY_H
#define PLAY_H
#include "sound.h"
enum { OUT_AUTO, OUT_SPEAKER, OUT_PHONES, OUT_DONGLE, OUT_COUNT };
void play_open(void);
void play_close(void);
void play_loop(const Loop *l, double seconds);  /* takes its own copy. Already playing: melts into it. seconds: then it fades, 0: on and on */
void play_stop(void);                            /* fades */
int  play_on(void);
float play_at(void);                             /* 0..1 through the loop */
int  play_live(Loop *o);                         /* what was just played with the sticks, up to the last minute. 0: they weren't used. Free it */
int  play_live_s(void);                          /* how long that is by now, 0: not used */
void play_live_forget(void);
void play_tick(double now);                      /* now and then, from the main loop */
void play_removed(unsigned id);                  /* SDL says a sound card is gone */
void play_out(int out, int direct);              /* direct: past the system's own mixer, if that stays quiet */
int  play_volume(int by);                        /* 0..20 */
void play_set_volume(int v);
const char *play_where(void);                    /* where it's going now */
int  play_on_dongle(void);
int  play_jack(void);                            /* headphones in the bottom: 1 yes, 0 no, -1 the Brick won't say */
#endif
