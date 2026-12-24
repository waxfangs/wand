/* WAND - drawing the screen (see view.h) */
#include <stdio.h>
#include <string.h>
#include "gfx.h"
#include "keep.h"
#include "view.h"
#include "version.h"

#define NIGHT RGB(0x1d1a33)
#define CREAM RGB(0xf4e9da)
#define HAZE  RGB(0x9a93b8)
#define PINK  RGB(0xff6f9c)
#define LEAF  RGB(0x9fd8a4)

static void centre(int y, int f, uint32_t c, const char *s) { g_text((SW - g_text_w(f, s)) / 2, y, f, c, 1, s); }

/* the code as big as it fits, over as many lines as it needs */
static void big(const char *s, int top, int room, uint32_t c)
{
    int len = (int)strlen(s), f, per = 1, rows = 1;
    for (f = T_HUGE; f <= T_SMALL; f++) {
        per = (SW - 60) / g_text_w(f, "0");
        rows = (len + per - 1) / per;
        if (rows * g_text_h(f) <= room) break;
    }
    if (f > T_SMALL) f = T_SMALL;
    if (rows > 1) per = (len + rows - 1) / rows;             /* even lines, not one long and one stub */
    int y = top + (room - rows * g_text_h(f)) / 2;
    for (int i = 0; i < len; i += per, y += g_text_h(f)) { char l[CODE_MAX]; snprintf(l, sizeof(l), "%.*s", per, s + i); centre(y, f, c, l); }
}

static void plugged(const Ports *p, int y)
{
    for (int i = 0; i < p->n; i++, y += 31) g_text(40, y, T_SMALL, p->loud[i] ? CREAM : HAZE, 1, p->text[i]);
}

void view_draw(const View *v, const ScanInfo *s, const Ports *p)
{
    char t[200];
    g_fill(NIGHT);
    g_text(40, 26, T_SMALL, HAZE, 1, "WAND reading test " VERSION);
    g_text(SW - 40 - g_text_w(T_SMALL, v->clock), 26, T_SMALL, HAZE, 1, v->clock);
    g_disc(52, 84, 9, s->found ? LEAF : PINK, 1);
    if (s->found) snprintf(t, sizeof(t), "Scanner: %.50s", s->name); else snprintf(t, sizeof(t), "No scanner found");
    g_text(74, 70, T_SMALL, CREAM, 1, t);

    if (v->list || !v->code[0]) {
        if (v->list) centre(124, T_BIG, CREAM, "What's plugged in");
        else centre(124, T_BIG, s->found ? CREAM : PINK, s->found ? "Scan something" : p->usb ? "Can't read it yet" : "Plug in the scanner");
        plugged(p, 226);
        snprintf(t, sizeof(t), "keys heard: %ld", s->keys);
        if (s->odd) snprintf(t + strlen(t), sizeof(t) - strlen(t), "   unknown key: %d", s->odd);
        if (s->error) snprintf(t + strlen(t), sizeof(t) - strlen(t), "   error: %d", s->error);
        g_text(40, 612, T_SMALL, s->keys ? LEAF : HAZE, 1, t);
    } else {
        if (v->glow) g_rect(0, 130, SW, 300, PINK, v->glow * .035f);
        big(v->code, 140, 280, v->number ? CREAM : PINK);
        if (v->number) { snprintf(t, sizeof(t), "saved as number %d", v->number); centre(440, T_MID, LEAF, t); }
        else { snprintf(t, sizeof(t), "NOT SAVED: %.40s", keep_error()); centre(440, T_MID, PINK, t); }
        int back = v->number ? 1 : 0;
        for (int i = 0; i < 3; i++) {
            char c[CODE_MAX], l[80];
            if (!keep_last(i + back, c, sizeof(c))) break;
            snprintf(l, sizeof(l), "%.58s", c);
            centre(504 + i * 34, T_SMALL, HAZE, l);
        }
    }
    if (v->before < 0) snprintf(t, sizeof(t), "The card can't be written: %.40s", keep_error());
    else snprintf(t, sizeof(t), "On the card: %d from before, %d since opening", v->before, v->here);
    centre(660, T_SMALL, v->before < 0 ? PINK : CREAM, t);
    centre(704, T_SMALL, HAZE, "Y  what's plugged in      MENU twice  leave");
    if (v->leaving) { g_rect(212, 330, 600, 100, CREAM, 1); centre(360, T_MID, NIGHT, "MENU again to leave"); }
}
