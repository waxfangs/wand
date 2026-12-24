/* WAND - the thumbsticks, bending the sound while it plays. Let go and it's the plain sound again.
 *   left:  sideways, slower and faster like tape. Down, dark. Up, thin
 *   right: sideways, stutter: the last moment over and over, shorter the further you push (left: backwards).
 *          Up, echo. Down, crushed */
#ifndef LIVE_H
#define LIVE_H
void  live_set(float lx, float ly, float rx, float ry);     /* -1..1, up is 1 */
void  live_reset(void);
float live_speed(void);                  /* for the next frame */
void  live_run(float *l, float *r);      /* one frame, in place */
int   live_moved(void);                  /* 1 once if a stick did something since the last call */
float live_soft(float x);                /* never past 1, gently */
#endif
