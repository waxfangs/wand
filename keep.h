/* WAND - scans.txt: one line for each scan, on the card before the screen says so.
 * number <tab> clock time in seconds <tab> seconds since the Brick started <tab> date and time <tab> code
 * (two clocks: with no internet the Brick's date can be wrong, but the gaps between scans still count) */
#ifndef KEEP_H
#define KEEP_H
#include "scan.h"
int  keep_open(const char *path);                /* how many are in it already, -1: no file */
int  keep_add(const Scan *s);                    /* its number, or 0: not saved */
const char *keep_error(void);
int  keep_last(int back, char *code, int size);  /* 0: the newest */
#endif
