/* WAND - scans.txt: one line for each scan, on the card before the screen says so.
 * number <tab> clock time in seconds <tab> seconds since the Brick started <tab> date and time <tab> code
 * (two clocks: with no internet the Brick's date can be wrong, but the gaps between scans still count)
 * In the code, a new line is written \n, a tab \t and a \ is \\. Wiped ones move to wiped.txt, same lines. */
#ifndef KEEP_H
#define KEEP_H
#include "scan.h"
typedef struct { int number; long long when; double up; char date[20]; char *code; } Kept;
int  keep_open(const char *path, const char *wiped);    /* how many are in it already, -1: it can't be written */
int  keep_add(const Scan *s);                    /* its number, or 0: not saved */
int  keep_count(void);
const Kept *keep_get(int i);                     /* 0: the oldest */
int  keep_seen(const char *code);                /* how many times it's in here */
int  keep_wipe(int i);
const char *keep_error(void);
#endif
