/* WAND - the one screen of the reading test */
#ifndef VIEW_H
#define VIEW_H
#include "scan.h"
#include "ports.h"
typedef struct {
    char code[CODE_MAX];           /* the newest, "" before the first */
    int number;                    /* its number, 0: it couldn't be saved */
    int before;                    /* how many were on the card when the app opened, -1: no file */
    int here;                      /* how many since */
    int list, leaving, glow;       /* what's plugged in, on top; "MENU again"; 0..10 just scanned */
    char clock[20];
} View;
void view_draw(const View *v, const ScanInfo *s, const Ports *p);
#endif
