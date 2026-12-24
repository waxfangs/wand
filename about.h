/* WAND - what a code says about itself, with no internet: what kind it is, its stripes, its sigil */
#ifndef ABOUT_H
#define ABOUT_H
#include <stdint.h>
typedef struct { char kind[24], more[48]; } About;
void about(const char *code, About *a);

#define SIG_W 23                                 /* the sigil: a walk of the code's own, mirrored. Same code, same sigil, always */
#define SIG_H 15
#define SIG_STEPS 190
typedef struct { unsigned char v[SIG_H][SIG_W]; int x, y, set; } Sigil;     /* visits to each place; where the walker is; which letters it draws with */
void sigil(const char *code, int steps, Sigil *s);

/* a barcode that really scans. Fills in widths (bar, space, bar...), returns how many, 0: too long or not plain letters */
int stripes(const char *code, unsigned char *w, int max, int *modules);
#endif
