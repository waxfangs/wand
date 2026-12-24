/* WAND - the Barcode Vault's screens */
#ifndef VIEW_H
#define VIEW_H
#include "scan.h"
#include "ports.h"
enum { V_BOOT, V_LIST, V_CARD, V_SHOW, V_PORTS };
typedef struct {
    int mode, sel;                 /* sel: which one, 0 is the oldest */
    float age;                     /* seconds since this screen, or this code, came up: things draw themselves in */
    int fresh, unsaved;            /* just scanned / it couldn't be saved */
    int wiping, leaving, blink, cant;      /* "X again", "MENU again", the cursor, the card can't be written */
    const char *loose;             /* the code that couldn't be saved */
    char clock[20];
} View;
#define VIEW_MOVING 2.4f           /* after this many seconds nothing moves any more */
void view_draw(const View *v, const ScanInfo *s, const Ports *p);
#endif
