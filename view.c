/* WAND - drawing the Barcode Vault (see view.h) */
#include <stdio.h>
#include <string.h>
#include "about.h"
#include "gfx.h"
#include "keep.h"
#include "view.h"
#include "version.h"

#define NIGHT RGB(0x040a07)
#define GREEN RGB(0x4dff94)
#define SOFT  RGB(0x2fb56b)
#define DIM   RGB(0x1c6b41)
#define DEEP  RGB(0x0b2417)
#define PALE  RGB(0xd8ffe6)
#define AMBER RGB(0xffb347)

static void centre(int y, int f, uint32_t c, const char *s) { g_text((SW - g_text_w(f, s)) / 2, y, f, c, 1, s); }
static void right(int x, int y, int f, uint32_t c, const char *s) { g_text(x - g_text_w(f, s), y, f, c, 1, s); }
static void line(int x, int y, int w, uint32_t c) { g_rect(x, y, w, 2, c, 1); }
static unsigned hash(unsigned a) { a ^= a >> 16; a *= 0x7feb352du; a ^= a >> 15; a *= 0x846ca68bu; return a ^ a >> 16; }

/* letters n..n+len of a code in one line; new lines inside it become | */
static void piece(char *o, const char *s, int from, int len)
{
    int i = 0;
    for (; i < len && s[from + i]; i++) { char c = s[from + i]; o[i] = c == '\n' || c == '\t' ? '|' : c < 32 || c > 126 ? '?' : c; }
    o[i] = 0;
}

/* the code, as big as fits. Not cracked yet: the letters still flicker, and settle from the left */
static void big(const char *s, int top, int room, float age, uint32_t c)
{
    int len = (int)strlen(s), f, per = 1, rows = 1;
    for (f = T_BIG; f <= T_SMALL; f++) {
        per = (SW - 80) / g_text_w(f, "0");
        rows = (len + per - 1) / per;
        if (rows * g_text_h(f) <= room) break;
    }
    if (f > T_SMALL) f = T_SMALL;
    int most = room / g_text_h(f), cut = rows > most;
    if (cut) rows = most; else if (rows > 1 && f < T_SMALL) per = (len + rows - 1) / rows;
    int y = top + (room - rows * g_text_h(f)) / 2, shown = rows * per < len ? rows * per : len;
    int done = age > 1.1f ? shown : (int)(age / 1.1f * shown), beat = (int)(age * 24);
    int x0 = (SW - (rows > 1 ? per : len) * g_text_w(f, "0")) / 2;
    for (int r = 0; r < rows; r++, y += g_text_h(f)) {
        char l[80];
        piece(l, s, r * per, per);
        if (cut && r == rows - 1) snprintf(l, sizeof(l), "... and %d more letters", len - r * per);
        int x = x0;
        for (int i = 0; l[i]; i++) {
            int at = r * per + i;
            char o[2] = { l[i], 0 };
            if (at >= done) o[0] = (char)(33 + hash((unsigned)(at * 977 + beat)) % 94);
            g_text(x, y, f, at >= done ? SOFT : at > done - 3 && done < shown ? PALE : c, 1, o);
            x += g_text_w(f, "0");
        }
    }
}

static void draw_sigil(const char *code, int x, int y, int cw, int ch, float grown)
{
    static const char *const SET[6] = { " :-=+*#%@@", " .:;ox%#@@", " ^*xX$&@##", " -=/|HNM#@", " ~+?]VWM&@", " :!<vXKB88" };
    Sigil s;
    int n = grown >= 1 ? SIG_STEPS : (int)(grown * SIG_STEPS);
    sigil(code, n, &s);
    for (int j = 0; j < SIG_H; j++) for (int i = 0; i < SIG_W; i++) {
        int v = s.v[j][i];
        if (!v) { g_rect(x + i * cw + cw / 2 - 1, y + j * ch + ch / 2, 2, 2, DEEP, 1); continue; }
        char o[2] = { SET[s.set][v > 9 ? 9 : v], 0 };
        int far = i > SIG_W / 2 ? i - SIG_W / 2 : SIG_W / 2 - i, here = n < SIG_STEPS && j == s.y && far == s.x;
        uint32_t c = here ? AMBER : v == 1 ? SOFT : v < 4 ? GREEN : PALE;
        g_text(x + i * cw + (cw - g_text_w(T_SMALL, o)) / 2, y + j * ch + (ch - g_text_h(T_SMALL)) / 2, T_SMALL, c, 1, o);
    }
}

static void corners(int x, int y, int w, int h, uint32_t c)
{
    for (int k = 0; k < 4; k++) {
        int X = k & 1 ? x + w : x, Y = k & 2 ? y + h : y;
        g_rect(k & 1 ? X - 18 : X, Y, 18, 2, c, 1);
        g_rect(X, k & 2 ? Y - 18 : Y, 2, 18 + (k == 3) * 2, c, 1);
    }
}

/* real stripes: returns 0 if this code can't have them */
static int draw_stripes(const char *code, int cx, int y, int h, int fit, int biggest, uint32_t c, float grown)
{
    unsigned char w[220];
    int m, n = stripes(code, w, 220, &m);
    if (!n) return 0;
    int u = fit / (m + 20);
    if (u < 1) return 0;
    if (u > biggest) u = biggest;
    int x = cx - m * u / 2, end = x + (int)(m * u * grown);
    for (int i = 0; i < n && x < end; i++) { if (!(i & 1)) g_rect(x, y, w[i] * u, h, c, 1); x += w[i] * u; }
    return 1;
}

static void head(const View *v, const ScanInfo *s)
{
    char t[120];
    g_text(40, 22, T_MID, GREEN, 1, "BARCODE VAULT");
    right(SW - 40, 30, T_SMALL, SOFT, v->clock);
    g_disc(49, 86, 7, s->found ? GREEN : AMBER, 1);
    if (s->found) snprintf(t, sizeof(t), "%.44s", s->name); else snprintf(t, sizeof(t), "no scanner");
    g_text(66, 72, T_SMALL, s->found ? SOFT : AMBER, 1, t);
    snprintf(t, sizeof(t), "%d kept", keep_count());
    right(SW - 40, 72, T_SMALL, SOFT, t);
    line(40, 108, SW - 80, DIM);
}
static void foot(const char *s) { line(40, 708, SW - 80, DIM); centre(722, T_SMALL, SOFT, s); }
static void bar(const char *s) { g_rect(162, 340, 700, 84, AMBER, 1); centre(362, T_MID, NIGHT, s); }

static void facts(const Kept *k, int x, int y, int step)
{
    About a; char t[80];
    about(k->code, &a);
    g_text(x, y, T_MID, AMBER, 1, a.kind);
    snprintf(t, sizeof(t), "%.24s%s", a.more, strlen(a.more) > 24 ? "..." : "");
    g_text(x, y + 44, T_SMALL, GREEN, 1, t);
    if (k->number) {
        g_text(x, y + 44 + step, T_SMALL, SOFT, 1, k->date);
        int n = keep_seen(k->code);
        if (n > 1) { snprintf(t, sizeof(t), "scanned %d times", n); g_text(x, y + 44 + 2 * step, T_SMALL, SOFT, 1, t); }
    }
}

static void draw_list(const View *v, const ScanInfo *s)
{
    int n = keep_count();
    head(v, s);
    if (!n) {
        centre(300, T_BIG, GREEN, "The vault is empty");
        centre(400, T_MID, SOFT, s->found ? "scan something" : "plug in the scanner");
        foot("Y ports    MENU x2 leave");
        return;
    }
    /* the newest on top */
    const int rows = 15;
    int at = n - 1 - v->sel, first = at - rows / 2;
    if (first > n - rows) first = n - rows;
    if (first < 0) first = 0;
    for (int r = 0; r < rows && first + r < n; r++) {
        const Kept *k = keep_get(n - 1 - first - r);
        int y = 124 + r * 36, on = first + r == at;
        char num[12], t[40];
        if (on) g_rect(34, y - 4, 590, 34, GREEN, 1);
        snprintf(num, sizeof(num), "%04d", k->number);
        g_text(42, y, T_SMALL, on ? NIGHT : DIM, 1, num);
        piece(t, k->code, 0, 34);
        if (strlen(k->code) > 34) strcpy(t + 31, "...");
        g_text(116, y, T_SMALL, on ? NIGHT : GREEN, 1, t);
    }
    if (n > rows) { int h = 540 * rows / n; if (h < 14) h = 14; g_rect(632, 120, 3, 540, DEEP, 1); g_rect(631, 120 + (540 - h) * first / (n - rows), 5, h, SOFT, 1); }
    const Kept *k = keep_get(v->sel);
    if (k) {
        corners(654, 122, 330, 316, DIM);
        draw_sigil(k->code, 658, 130, 14, 20, v->age / .7f);
        facts(k, 656, 462, 36);
    }
    g_text(42, 670, T_SMALL, SOFT, 1, "> ready for the next one");
    if (v->blink) g_rect(42 + g_text_w(T_SMALL, "> ready for the next one "), 672, 13, 22, GREEN, 1);
    foot("A open   X x2 wipe   L1/R1 page   Y ports   MENU x2 leave");
}

static void draw_card(const View *v, const ScanInfo *s)
{
    Kept lost = { 0 };
    const Kept *k = v->unsaved ? &lost : keep_get(v->sel);
    char t[90];
    lost.code = (char *)(v->loose ? v->loose : "");
    if (!k) return;
    head(v, s);
    if (v->fresh && v->age < .16f) g_rect(0, 112, SW, 190, GREEN, .25f);
    big(k->code, 118, 176, v->fresh ? v->age : 9, v->unsaved ? AMBER : PALE);
    float grown = v->age / (v->fresh ? 2.2f : .7f);
    corners(60, 312, 384, 316, DIM);
    draw_sigil(k->code, 68, 320, 16, 20, grown);
    if (v->unsaved) snprintf(t, sizeof(t), "NOT SAVED");
    else snprintf(t, sizeof(t), v->fresh ? "saved as %04d" : "number %04d", k->number);
    g_text(490, 316, T_MID, v->unsaved ? AMBER : GREEN, 1, t);
    facts(k, 490, 372, 34);
    if (v->unsaved) { g_text(490, 450, T_SMALL, AMBER, 1, keep_error()); g_text(490, 484, T_SMALL, AMBER, 1, "check the card, scan it again"); }
    float g = grown > 1 ? 1 : grown;
    int lines = draw_stripes(k->code, 737, 536, 92, 510, 4, SOFT, g);
    if (!lines) g_text(490, 570, T_SMALL, DIM, 1, "too long for stripes");
    if (!v->unsaved) { snprintf(t, sizeof(t), "%d of %d", keep_count() - v->sel, keep_count()); centre(662, T_SMALL, DIM, t); }
    foot(v->unsaved ? "B back" : lines ? "A show stripes   < > next one   X x2 wipe   B back" : "< > next one   X x2 wipe   B back");
}

/* black on white, as big as it goes: for scanning the Brick itself */
static void draw_show(const View *v)
{
    const Kept *k = keep_get(v->sel);
    if (!k) return;
    g_fill(RGB(0xffffff));
    draw_stripes(k->code, SW / 2, 170, 360, SW, 8, RGB(0x000000), 1);
    char t[60]; piece(t, k->code, 0, 27);
    centre(560, T_MID, RGB(0x000000), t);
}

static void draw_ports(const View *v, const ScanInfo *s, const Ports *p)
{
    char t[120];
    head(v, s);
    for (int i = 0; i < p->n; i++) g_text(40, 130 + i * 32, T_SMALL, p->loud[i] ? GREEN : SOFT, 1, p->text[i]);
    snprintf(t, sizeof(t), "keys heard: %ld", s->keys);
    if (s->odd) snprintf(t + strlen(t), sizeof(t) - strlen(t), "   unknown key: %d", s->odd);
    if (s->error) snprintf(t + strlen(t), sizeof(t) - strlen(t), "   error: %d", s->error);
    g_text(40, 640, T_SMALL, SOFT, 1, t);
    foot("B back");
}

/* every line of it is true */
static void draw_boot(const View *v, const ScanInfo *s)
{
    char l[5][80];
    snprintf(l[0], 80, "barcode vault " VERSION);
    snprintf(l[1], 80, "memory card ..... %s", v->cant ? "CAN'T WRITE" : "ok");
    snprintf(l[2], 80, "codes kept ...... %d", keep_count());
    snprintf(l[3], 80, "scanner ......... %.40s", s->found ? s->name : "not yet");
    snprintf(l[4], 80, "opening the vault");
    int left = (int)(v->age * 130), y = 200;
    for (int i = 0; i < 5 && left > 0; i++, y += 44) {
        char t[80]; int n = (int)strlen(l[i]);
        snprintf(t, sizeof(t), "%.*s", left < n ? left : n, l[i]);
        g_text(120, y, T_SMALL, i == 1 && v->cant ? AMBER : i ? SOFT : GREEN, 1, t);
        if (left < n + 8) g_rect(122 + g_text_w(T_SMALL, t), y + 2, 13, 22, GREEN, 1);
        left -= n + 8;
    }
}

void view_draw(const View *v, const ScanInfo *s, const Ports *p)
{
    if (v->mode == V_SHOW) { draw_show(v); return; }
    g_fill(NIGHT);
    if (v->mode == V_BOOT) draw_boot(v, s);
    else if (v->mode == V_CARD) draw_card(v, s);
    else if (v->mode == V_PORTS) draw_ports(v, s, p);
    else draw_list(v, s);
    if (v->cant && v->mode == V_LIST) { g_rect(34, 664, 590, 34, AMBER, 1); g_text(42, 668, T_SMALL, NIGHT, 1, "THE CARD CAN'T BE WRITTEN"); }
    if (v->wiping) bar("X again to wipe this one");
    if (v->leaving) bar("MENU again to leave");
    /* the glass of an old monitor */
    for (int y = 2; y < SH; y += 3) { uint32_t *q = px + y * SW; for (int x = 0; x < SW; x++) q[x] = 0xff000000u | ((q[x] >> 2 & 0x3f3f3f) + (q[x] >> 1 & 0x7f7f7f)); }
}
