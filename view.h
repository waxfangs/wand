/* WAND - the Barcode Vault's screens */
#ifndef VIEW_H
#define VIEW_H
#include "names.h"
#include "ports.h"
#include "scan.h"
#include "sound.h"
enum { V_BOOT, V_SCAN, V_LIST, V_CARD, V_SHOW, V_STATS, V_MENU, V_PORTS, V_HELP };
enum { TAB_ALL, TAB_STARS, TAB_PRODUCTS, TAB_BOOKS, TAB_MUSIC, TAB_OTHER, TAB_COUNT };
enum { ROW_MODE, ROW_PITCH, ROW_WARM, ROW_BLUR, ROW_ECHO, ROW_CRUSH, ROW_SIZE };
#define MENU_MAX 16
typedef struct { int id; const char *label; char value[48]; } MenuRow;
typedef struct {
    int mode;
    float age;                     /* seconds since this screen, or this code, came up: things draw themselves in */
    const int *vis; int n, pos;    /* what the tab holds, newest first (numbers for keep_get), and which one is chosen */
    int tab, tabs[TAB_COUNT];
    float t;                       /* a clock that never stops, for what keeps moving */
    int scanned, session, session_new;     /* the scan page: showing one (the newest), how many since opening, never seen before */
    char tag[48];                  /* NEW FIND, and what else is special about it */
    int battery, charging;         /* -1: can't tell */
    int fresh, unsaved, leaving, blink, cant;
    const char *loose;             /* the code that couldn't be saved */
    Knobs k; int row;              /* the card's knobs, and which one is chosen */
    const Loop *loop; int loop_no; /* the sound as it is now, and its serial number; NULL while it's being made */
    int playing; float at;
    float stick[4]; int live_s;     /* left x, y, right x, y (up is 1); seconds played with the sticks */
    int show_qr;
    int volume, dongle; const char *where; float vol_age;
    const MenuRow *menu; int menu_n, menu_at;
    int sounds;                    /* WAVs in the folder */
    NamesInfo names;
    char toast[90]; int toast_bad;
} View;
#define VIEW_MOVING 1.3f           /* after this many seconds nothing draws itself in any more */
void view_draw(const View *v, const ScanInfo *s, const Ports *p);
void view_skin(int i);
const char *view_skin_name(int i);
float view_head(const View *v);    /* where the sound is in the code, 0..1. A tone goes round too fast to see: that's in slow motion */
#define SKINS 7
#endif
