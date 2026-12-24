/* WAND - drawing the Barcode Vault (see view.h) */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "about.h"
#include "gfx.h"
#include "keep.h"
#include "qr.h"
#include "view.h"
#include "version.h"

/* ---------- skins ---------- */

typedef struct { const char *name; uint32_t night, deep, dim, soft, main, pale, hot; int light; } Skin;
static const Skin ALL[SKINS] = {
    { "Phosphor", 0x040a07, 0x0d2a1b, 0x237a4b, 0x34bd71, 0x4dff94, 0xd8ffe6, 0xffb347, 0 },
    { "Amber",    0x0c0702, 0x2e1c06, 0x8a5a16, 0xcf8a22, 0xffb13b, 0xffedcb, 0x6fe0d0, 0 },
    { "Ice",      0x03080f, 0x0c2338, 0x27688f, 0x3c9fd0, 0x62d0ff, 0xe2f6ff, 0xff8f70, 0 },
    { "Violet",   0x0a0613, 0x231540, 0x6a4aa8, 0x9a78e0, 0xc3a4ff, 0xf2eaff, 0x7dffb0, 0 },
    { "Neon",     0x0b0410, 0x330f35, 0x9c2f83, 0xdb4bb0, 0xff6fd0, 0xffe6f7, 0x55f0ff, 0 },
    { "Chalk",    0x0a0a0b, 0x26272a, 0x6c6f76, 0xa3a7af, 0xe2e4e8, 0xffffff, 0xffd23f, 0 },
    { "Receipt",  0xece8dc, 0xd3cdbb, 0x8b8674, 0x5d594c, 0x24231f, 0x000000, 0xb3261e, 1 },
};
static const Skin *S = &ALL[0];
void view_skin(int i) { S = &ALL[i >= 0 && i < SKINS ? i : 0]; }
const char *view_skin_name(int i) { return ALL[i >= 0 && i < SKINS ? i : 0].name; }
#define NIGHT RGB(S->night)
#define DEEP  RGB(S->deep)
#define DIM   RGB(S->dim)
#define SOFT  RGB(S->soft)
#define MAIN  RGB(S->main)
#define PALE  RGB(S->pale)
#define HOT   RGB(S->hot)

/* ---------- small things ---------- */

static void centre(int y, int f, uint32_t c, const char *s) { g_text((SW - g_text_w(f, s)) / 2, y, f, c, 1, s); }
static void right(int x, int y, int f, uint32_t c, const char *s) { g_text(x - g_text_w(f, s), y, f, c, 1, s); }
static void line(int x, int y, int w, uint32_t c) { g_rect(x, y, w, 2, c, 1); }
static unsigned hash(unsigned a) { a ^= a >> 16; a *= 0x7feb352du; a ^= a >> 15; a *= 0x846ca68bu; return a ^ a >> 16; }
static void box(int x, int y, int w, int h, uint32_t c) { g_rect(x, y, w, 2, c, 1); g_rect(x, y + h - 2, w, 2, c, 1); g_rect(x, y, 2, h, c, 1); g_rect(x + w - 2, y, 2, h, c, 1); }

/* letters from..from+len of a code in one line; new lines inside it become | */
static void piece(char *o, const char *s, int from, int len)
{
    int i = 0;
    for (; i < len && s[from + i]; i++) { char c = s[from + i]; o[i] = c == '\n' || c == '\t' ? '|' : c < 32 || c > 126 ? '?' : c; }
    o[i] = 0;
}
static void cut(char *o, const char *s, int len)         /* with dots if it doesn't fit */
{
    piece(o, s, 0, len);
    if ((int)strlen(s) > len) strcpy(o + len - 3, "...");
}

/* as big as fits. Not cracked yet: the letters still flicker, and settle from the left */
static void big(const char *s, int top, int room, float age, uint32_t c)
{
    int len = (int)strlen(s), f, per = 1, rows = 1;
    for (f = T_BIG; f <= T_SMALL; f++) {
        per = (SW - 80) / g_text_w(f, "0");
        rows = (len + per - 1) / per;
        if (rows * g_text_h(f) <= room) break;
    }
    if (f > T_SMALL) f = T_SMALL;
    int most = room / g_text_h(f), over = rows > most;
    if (over) rows = most; else if (rows > 1 && f < T_SMALL) per = (len + rows - 1) / rows;
    int y = top + (room - rows * g_text_h(f)) / 2, shown = rows * per < len ? rows * per : len;
    int done = age > .9f ? shown : (int)(age / .9f * shown), beat = (int)(age * 24);
    int x0 = (SW - (rows > 1 ? per : len) * g_text_w(f, "0")) / 2;
    for (int r = 0; r < rows; r++, y += g_text_h(f)) {
        char l[80];
        piece(l, s, r * per, per);
        if (over && r == rows - 1) snprintf(l, sizeof(l), "... and %d more letters", len - r * per);
        int x = x0;
        for (int i = 0; l[i]; i++) {
            int at = r * per + i;
            char o[2] = { l[i], 0 };
            if (at >= done) o[0] = (char)(33 + hash((unsigned)(at * 977 + beat)) % 94);
            g_text(x, y, f, at >= done ? SOFT : c, 1, o);
            x += g_text_w(f, "0");
        }
    }
}

/* a code's own bars as a wave: black up, white down. This is what the sound is made of */
static void draw_bars(const char *code, int x, int y, int w, int h, uint32_t c, float grown)
{
    int n, m, striped, at = 0, last = -1;
    unsigned char *b = sound_bars(code, &n, &m, &striped);
    if (!b) return;
    int show = m > w / 3 ? w / 3 : m;                    /* a very long one: its beginning */
    for (int i = 0; i < n && at < show; at += b[i++]) {
        if (!b[i]) continue;
        int x0 = x + at * w / show, to = at + b[i] > show ? show : at + b[i], x1 = x + to * w / show, yy = i & 1 ? y + h - 3 : y;
        if (x0 - x > (int)(w * grown)) break;
        g_rect(x0, yy, x1 - x0 + 2, 3, c, 1);
        if (last >= 0 && last != yy) g_rect(x0, y, 2, h, c, 1);
        last = yy;
    }
    free(b);
}

static void volume(const View *v)
{
    char t[60];
    int x = SW - 40, on = v->vol_age < 2;
    snprintf(t, sizeof(t), "%3d%%", v->volume * 5);
    right(x, 30, T_SMALL, on ? PALE : SOFT, t);
    x -= g_text_w(T_SMALL, t) + 10;
    for (int i = 19; i >= 0; i--) { x -= 7; g_rect(x, 34, 4, 18, i < v->volume ? (on ? MAIN : SOFT) : DEEP, 1); }
    snprintf(t, sizeof(t), "%s", v->where && v->where[0] ? v->where : "Volume");
    right(x - 12, 30, T_SMALL, on || v->playing ? MAIN : SOFT, t);
}
static void head(const View *v, const ScanInfo *s, const char *title)
{
    char t[120];
    g_text(40, 22, T_MID, MAIN, 1, title);
    volume(v);
    g_disc(49, 86, 7, s->found ? MAIN : HOT, 1);
    if (s->found) snprintf(t, sizeof(t), "%.44s", s->name); else snprintf(t, sizeof(t), "no scanner");
    g_text(66, 72, T_SMALL, s->found ? SOFT : HOT, 1, t);
    if (v->names.busy) snprintf(t, sizeof(t), "finding names %d/%d", v->names.done, v->names.total);
    else if (v->battery >= 0) snprintf(t, sizeof(t), "%d kept   battery %d%%%s", keep_count(), v->battery, v->charging ? "+" : "");
    else snprintf(t, sizeof(t), "%d kept", keep_count());
    right(SW - 40, 72, T_SMALL, v->names.busy || (v->battery >= 0 && v->battery <= 10 && !v->charging) ? HOT : SOFT, t);
    line(40, 108, SW - 80, DIM);
}
static void foot(const char *s) { line(40, 708, SW - 80, DIM); centre(722, T_SMALL, SOFT, s); }
static void bar(const char *s) { g_rect(162, 340, 700, 84, HOT, 1); centre(362, T_MID, NIGHT, s); }

/* the line under everything: what just happened, or that it's listening */
static void prompt(const View *v)
{
    if (v->toast[0]) { g_text(42, 670, T_SMALL, v->toast_bad ? HOT : PALE, 1, v->toast); return; }
    const char *t = "> ready for the next one ";
    g_text(42, 670, T_SMALL, SOFT, 1, t);
    if (v->blink) g_rect(42 + g_text_w(T_SMALL, t), 672, 13, 22, MAIN, 1);
}

static void facts(const Kept *k, int x, int y, int step, int most)
{
    About a; char t[80];
    names_about(k->code, &a);
    g_text(x, y, T_MID, HOT, 1, a.kind);
    if (k->star) g_text(x + g_text_w(T_MID, a.kind) + 20, y, T_MID, PALE, 1, "*");
    y += 40;
    cut(t, a.more, most); g_text(x, y, T_SMALL, MAIN, 1, t); y += step;
    if (a.place && strcmp(a.place, a.more)) { cut(t, a.place, most); g_text(x, y, T_SMALL, MAIN, 1, t); y += step; }
    int n = keep_seen(k->code);
    if (n > 1) snprintf(t, sizeof(t), "%s  x%d", k->date, n); else snprintf(t, sizeof(t), "%s", k->date);
    g_text(x, y, T_SMALL, SOFT, 1, t);
}

/* ---------- the scan page ---------- */

static int real_time(const View *v) { return v->loop && v->loop->s && (v->loop->cycle < v->loop->n ? v->loop->cycle : v->loop->n) > RATE / 8; }
float view_head(const View *v)
{
    if (!real_time(v)) return fmodf(v->t, 1.8f) / 1.8f;
    double c = v->loop->cycle < v->loop->n ? v->loop->cycle : v->loop->n;
    return (float)(fmod(v->at * (double)v->loop->n, c) / c);
}

#define PX 40
#define PY 132
#define PW 944
#define PH 236
static void beam(int x, uint32_t c)
{
    for (int i = 26; i > 0; i--) g_rect(x - i, PY + 4, 2 * i, PH - 8, c, .012f);
    g_rect(x - 1, PY + 4, 3, PH - 8, c, 1);
}
static void bit(int x, int on, uint32_t c) { g_text(x - 7, PY + PH + 8, T_SMALL, c, 1, on ? "1" : "0"); }

/* waiting: your own barcodes drift by, and the beam reads them */
static void draw_drift(const View *v, int found)
{
    static unsigned char on[4000];
    static int n, made = -1;
    if (made != keep_count()) {
        made = keep_count(); n = 0;
        for (int k = 0; k < 14 && n < 3300; k++) {
            const Kept *q = keep_get(made - 1 - k);
            if (!q && k) break;
            int bn, m, striped, room = n + 420;
            unsigned char *b = sound_bars(q ? q->code : "BARCODE VAULT", &bn, &m, &striped);
            for (int i = 0; b && i < bn; i++) for (int j = 0; j < b[i] && n < room; j++) on[n++] = !(i & 1);
            free(b);
            for (int j = 0; j < 14; j++) on[n++] = 0;
        }
    }
    const int u = 6;
    float go = v->t * 26, bx = PX + PW / 2 + sinf(v->t * .9f) * (PW / 2 - 30);
    int from = (int)go / u, off = (int)go % u;
    for (int i = 0; i * u < PW + u && n; i++) {
        int x = PX + i * u - off, w = u, b = on[(from + i) % n];
        float d = fabsf(x + u / 2 - bx), near = found && d < 130 ? 1 - d / 130 : 0;
        if (x < PX) { w -= PX - x; x = PX; }
        if (x + w > PX + PW) w = PX + PW - x;
        if (w > 0 && b) { g_rect(x, PY + 12, w, PH - 24, DEEP, 1); if (near > 0) g_rect(x, PY + 12, w, PH - 24, near > .8f ? PALE : MAIN, near); }
        if ((from + i) % 3 == 0 && near > .1f && x > PX + 6 && x < PX + PW - 12) bit(x, b, near > .6f ? MAIN : DIM);
    }
    if (found) beam((int)bx, HOT);
}

/* caught one: the beam goes across it once and leaves its bars behind */
static void draw_caught(const View *v, const char *code)
{
    int n, m, striped, at = 0;
    unsigned char *b = sound_bars(code, &n, &m, &striped);
    if (!b) return;
    int show = m > 300 ? 300 : m, w = PW - 60, x0 = PX + 30, h = v->playing ? (int)(view_head(v) * w) : -1;
    float done = v->fresh && v->age < .8f ? v->age / .8f : 1;
    if (m > show && h >= 0 && real_time(v)) { h = (int)((double)h * m / show); if (h > w) h = -1; }     /* past the part that's shown */
    for (int i = 0; i < n && at < show; at += b[i++]) {
        int to = at + b[i] > show ? show : at + b[i], x = at * w / show, x1 = to * w / show;
        if (x > done * w) break;
        if (!(i & 1)) g_rect(x0 + x, PY + 16, x1 - x, PH - 32, h >= 0 && x <= h && x > h - 70 ? HOT : MAIN, 1);
        for (int j = at; j < to; j++) if (j * 48 / (show < 48 ? 48 : show) != (j - 1) * 48 / (show < 48 ? 48 : show)) bit(x0 + j * w / show + 6, !(i & 1), h >= 0 && x <= h && x > h - 70 ? HOT : DIM);
    }
    free(b);
    if (done < 1) beam(x0 + (int)(done * w), HOT);
    if (h >= 0) g_rect(x0 + h, PY + 8, 2, PH - 16, PALE, 1);
}

static void draw_scan(const View *v, const ScanInfo *s)
{
    const Kept *k = v->scanned && !v->unsaved && v->n ? keep_get(v->vis[v->pos]) : NULL;
    const char *code = !v->scanned ? NULL : v->unsaved ? v->loose : k ? k->code : NULL;
    char t[120];
    head(v, s, "SCAN");
    box(PX, PY, PW, PH, DEEP);
    if (!code) {
        draw_drift(v, s->found);
        centre(446, T_BIG, s->found ? MAIN : HOT, s->found ? "Ready to scan" : "Plug in the scanner");
        if (v->session) snprintf(t, sizeof(t), "%d this time, %d new", v->session, v->session_new); else snprintf(t, sizeof(t), s->found ? "point at a barcode and squeeze" : "it goes in the back, through the dongle");
        centre(548, T_MID, SOFT, t);
        if (v->toast[0]) prompt(v);
        foot(keep_count() ? "A last one   X surprise me   B vault   START menu   L2/R2 volume" : "B vault   START menu   L2/R2 volume   MENU x2 leave");
        return;
    }
    draw_caught(v, code);
    const char *name = names_get(code);
    float age = v->fresh ? v->age : 9;
    big(name ? name : code, 414, 124, age, v->unsaved ? HOT : PALE);
    if (name) { cut(t, code, 40); centre(540, T_SMALL, DIM, t); }
    About a; names_about(code, &a);
    if (!v->unsaved) {
        int seen = keep_seen(code);
        char l[60]; cut(l, a.more, 34);
        if (seen > 1) snprintf(t, sizeof(t), "SEEN %d TIMES", seen); else { snprintf(t, sizeof(t), "%s", v->tag); if (!strncmp(t, "FIRST", 5) && a.place && !strcmp(a.place, a.more)) l[0] = 0; }
        int w = g_text_w(T_MID, t) + 28;
        if (seen > 1) box(40, 580, w, 48, SOFT); else g_rect(40, 580, w, 48, v->fresh && v->age < 1.3f && (int)(v->age * 8) & 1 ? PALE : MAIN, 1);
        g_text(54, 587, T_MID, seen > 1 ? SOFT : NIGHT, 1, t);
        g_text(40 + w + 28, 587, T_MID, HOT, 1, a.kind);
        g_text(40 + w + 28 + g_text_w(T_MID, a.kind) + 22, 595, T_SMALL, MAIN, 1, l);
        if (k->star) right(984, 587, T_MID, PALE, "*");
        if (v->toast[0]) prompt(v);
        else { snprintf(t, sizeof(t), v->playing ? "playing number %04d" : "saved as number %04d", k->number); g_text(42, 670, T_SMALL, v->playing ? HOT : SOFT, 1, t);
               snprintf(t, sizeof(t), "%d this time, %d new", v->session, v->session_new); right(984, 670, T_SMALL, DIM, t); }
    } else {
        g_text(40, 587, T_MID, HOT, 1, "NOT SAVED");
        snprintf(t, sizeof(t), "%.34s: check the card, scan again", keep_error()); g_text(260, 595, T_SMALL, HOT, 1, t);
    }
    foot(v->unsaved ? "A play   X save WAV   B vault" : v->playing ? "A stop  X save WAV  Y star  SELECT name  D-pad shape it  B vault" : "A play  X save WAV  Y star  SELECT name  D-pad shape it  B vault");
}

/* ---------- the list ---------- */

static const char *const TAB_NAME[TAB_COUNT] = { "All", "Stars", "Products", "Books", "Music", "Other" };

static void draw_list(const View *v, const ScanInfo *s)
{
    char t[80];
    head(v, s, "BARCODE VAULT");
    int x = 40;
    for (int i = 0; i < TAB_COUNT; i++) {
        snprintf(t, sizeof(t), "%s %d", TAB_NAME[i], v->tabs[i]);
        int w = g_text_w(T_SMALL, t) + 24;
        if (i == v->tab) g_rect(x, 120, w, 34, MAIN, 1);
        g_text(x + 12, 124, T_SMALL, i == v->tab ? NIGHT : SOFT, 1, t);
        x += w + 8;
    }
    if (!v->n) {
        centre(330, T_BIG, MAIN, v->tab == TAB_ALL ? "The vault is empty" : "Nothing here yet");
        centre(430, T_MID, SOFT, v->tab == TAB_STARS ? "press Y on a scan to star it" : v->tab == TAB_MUSIC ? "press SELECT on a record or tape to find out" : s->found ? "scan something" : "plug in the scanner");
        prompt(v);
        foot("< > tabs   B scan   START menu   MENU x2 leave");
        return;
    }
    const int rows = 13;
    int first = v->pos - rows / 2;
    if (first > v->n - rows) first = v->n - rows;
    if (first < 0) first = 0;
    for (int r = 0; r < rows && first + r < v->n; r++) {
        const Kept *k = keep_get(v->vis[first + r]);
        if (!k) continue;
        int y = 176 + r * 37, on = first + r == v->pos;
        const char *name = names_get(k->code);
        if (on) g_rect(34, y - 4, 590, 35, MAIN, 1);
        snprintf(t, sizeof(t), "%04d", k->number);
        g_text(42, y, T_SMALL, on ? NIGHT : DIM, 1, t);
        if (k->star) g_text(104, y, T_SMALL, on ? NIGHT : HOT, 1, "*");
        cut(t, name ? name : k->code, 34);
        g_text(126, y, T_SMALL, on ? NIGHT : name ? PALE : MAIN, 1, t);
    }
    if (v->n > rows) { int h = 480 * rows / v->n; if (h < 14) h = 14; g_rect(634, 172, 3, 480, DEEP, 1); g_rect(633, 172 + (480 - h) * first / (v->n - rows), 5, h, SOFT, 1); }
    const Kept *k = keep_get(v->vis[v->pos]);
    if (k) {
        box(656, 172, 328, 150, DEEP);
        draw_bars(k->code, 672, 202, 296, 90, MAIN, v->age / .4f);
        facts(k, 656, 340, 32, 23);
        if (names_get(k->code)) {                        /* the whole name, over as many lines as it needs, its number, and who said so */
            const char *nm = names_get(k->code); int y = 500, len = (int)strlen(nm);
            for (int i = 0; i < len && y < 590; y += 28) {
                int to = 23; if (len - i > to) { while (to > 8 && nm[i + to] != ' ') to--; if (to == 8) to = 23; }
                snprintf(t, sizeof(t), "%.*s", to, nm + i); g_text(656, y, T_SMALL, PALE, 1, t);
                i += to; while (nm[i] == ' ') i++;
            }
            cut(t, k->code, 23); g_text(656, 596, T_SMALL, DIM, 1, t);
            g_text(656, 624, T_SMALL, DIM, 1, names_from(k->code));
        }
    }
    prompt(v);
    foot("A open  Y star  X wipe  SELECT name  < > tabs  B scan  START menu");
}

/* ---------- one code, and its sound ---------- */

/* the sound as it really is: a tone, one time round; grains, the whole loop */
static void draw_wave(const View *v, int x, int y, int w, int h)
{
    static float lo[1000], hi[1000];
    static int made = -1;
    box(x, y, w, h, DEEP);
    int in = w - 24, mid = y + h / 2, tall = h / 2 - 12;
    if (in > 1000) in = 1000;
    g_rect(x + 12, mid, in, 1, DEEP, 1);
    if (!v->loop || !v->loop->s) { centre(mid - 14, T_SMALL, DIM, "making the sound"); return; }
    const Loop *o = v->loop;
    int span = o->cycle < o->n ? (int)o->cycle : o->n;
    if (made != v->loop_no) {
        made = v->loop_no;
        for (int i = 0; i < in; i++) {
            int a = (int)((double)i * span / in), b = (int)((double)(i + 1) * span / in);
            float l = 9, g = -9;
            if (b <= a) b = a + 1;
            for (int j = a; j <= b && j < o->n; j++) { float q = (o->s[2 * j] + o->s[2 * j + 1]) * .5f; if (q < l) l = q; if (q > g) g = q; }
            lo[i] = l / .72f; hi[i] = g / .72f;
        }
    }
    int head_at = v->playing ? (int)(view_head(v) * in) % in : -1;
    for (int i = 0; i < in; i++) {
        int a = mid - (int)(hi[i] * tall), b = mid - (int)(lo[i] * tall);
        g_rect(x + 12 + i, a, 1, b - a + 2, head_at >= 0 && i <= head_at && i > head_at - 60 ? HOT : MAIN, 1);
    }
    if (head_at >= 0) g_rect(x + 12 + head_at, y + 6, 2, h - 12, PALE, 1);
}

static void knob(const View *v, int row, int y, const char *label, const char *value, float fill)
{
    int on = v->row == row, x = 500;
    if (on) g_rect(x - 8, y - 2, 492, 31, DEEP, 1);
    g_text(x, y, T_SMALL, on ? PALE : SOFT, 1, label);
    if (fill >= 0) {
        g_rect(x + 118, y + 9, 230, 8, S->light ? RGB(0xc2bba5) : on ? NIGHT : DEEP, 1);
        g_rect(x + 118, y + 9, (int)(230 * fill), 8, on ? HOT : SOFT, 1);
        right(x + 476, y, T_SMALL, on ? PALE : MAIN, value);
    } else {
        g_text(x + 118, y, T_SMALL, on ? PALE : MAIN, 1, value);
        if (on) right(x + 476, y, T_SMALL, HOT, "< >");
    }
}

/* a thumbstick, and what it does */
static void pad(int x, int y, float sx, float sy, const char *side, const char *up, const char *down)
{
    int on = sx != 0 || sy != 0, r = 37;
    box(x, y, 2 * r, 2 * r, on ? HOT : DIM);
    g_rect(x + r, y + 8, 1, 2 * r - 16, DEEP, 1); g_rect(x + 8, y + r, 2 * r - 16, 1, DEEP, 1);
    g_disc(x + r + sx * (r - 12), y + r - sy * (r - 12), 8, on ? HOT : SOFT, 1);
    g_text(x + 82, y - 4, T_SMALL, sx != 0 ? HOT : SOFT, 1, side);
    g_text(x + 82, y + 24, T_SMALL, sy > 0 ? HOT : SOFT, 1, up);
    g_text(x + 82, y + 52, T_SMALL, sy < 0 ? HOT : SOFT, 1, down);
}

static void draw_card(const View *v, const ScanInfo *s)
{
    const Kept *k = v->n ? keep_get(v->vis[v->pos]) : NULL;
    char t[90];
    if (!k) return;
    snprintf(t, sizeof(t), "NUMBER %04d", k->number);
    head(v, s, t);
    const char *name = names_get(k->code);
    if (name) { big(name, 116, 92, 9, PALE); cut(t, k->code, 40); centre(214, T_SMALL, DIM, t); }
    else big(k->code, 116, 130, 9, PALE);
    draw_wave(v, 40, 258, 944, 168);
    facts(k, 40, 438, 27, 31);
    pad(40, 562, v->stick[0], v->stick[1], "slow/fast", "up thin", "down dark");
    pad(256, 562, v->stick[2], v->stick[3], "stutter", "up echo", "down crush");
    double hz = sound_hz(&v->k);
    knob(v, ROW_MODE, 446, "Sound", v->k.mode == GRAINS ? "GRAINS" : "TONE", -1);
    snprintf(t, sizeof(t), hz < 10 ? "%.1f Hz" : "%.0f Hz", hz);
    knob(v, ROW_PITCH, 478, "Pitch", t, (float)(v->k.pitch - PITCH_MIN) / (PITCH_MAX - PITCH_MIN));
    snprintf(t, sizeof(t), v->k.warm ? "%d" : "raw", v->k.warm);
    knob(v, ROW_WARM, 510, "Warmth", t, v->k.warm / (float)KNOB_MAX);
    snprintf(t, sizeof(t), v->k.blur ? "%d" : "dry", v->k.blur);
    knob(v, ROW_BLUR, 542, "Blur", t, v->k.blur / (float)KNOB_MAX);
    snprintf(t, sizeof(t), v->k.echo ? "%d" : "off", v->k.echo);
    knob(v, ROW_ECHO, 574, "Echo", t, v->k.echo / (float)KNOB_MAX);
    snprintf(t, sizeof(t), v->k.crush ? "%d" : "off", v->k.crush);
    knob(v, ROW_CRUSH, 606, "Crush", t, v->k.crush / (float)KNOB_MAX);
    if (v->k.mode == GRAINS) { snprintf(t, sizeof(t), "%d", v->k.size); knob(v, ROW_SIZE, 638, "Size", t, v->k.size / (float)KNOB_MAX); }
    if (v->toast[0]) prompt(v);
    else if (v->live_s) { snprintf(t, sizeof(t), "X saves what you just played, %d s", v->live_s); g_disc(50, 684, v->playing && (int)(v->t * 3) & 1 ? 7 : 4, HOT, 1); g_text(68, 670, T_SMALL, HOT, 1, t); }
    else if (v->playing) {                               /* say so, and how fast: the picture of a tone is in slow motion */
        double r = v->loop && v->loop->s ? RATE / v->loop->cycle : 0;
        if (v->k.mode == GRAINS || !r) snprintf(t, sizeof(t), "playing"); else if (r < 10) snprintf(t, sizeof(t), "playing, %.1f times round a second", r);
        else snprintf(t, sizeof(t), "playing, %.0f times round a second (shown slowly)", r);
        g_disc(50, 684, (int)(v->t * 3) & 1 ? 7 : 4, HOT, 1); g_text(68, 670, T_SMALL, HOT, 1, t);
    }
    else { snprintf(t, sizeof(t), "%d of %d", v->pos + 1, v->n); g_text(42, 670, T_SMALL, DIM, 1, t); }
    foot(v->playing ? "A stop  X save WAV  Y star  SELECT name  L1/R1 next  START menu  B" : "A play  X save WAV  Y star  SELECT name  L1/R1 next  START menu  B");
}

/* black on white, as big as it goes: for scanning the Brick itself */
static void draw_show(const View *v)
{
    const Kept *k = v->n ? keep_get(v->vis[v->pos]) : NULL;
    if (!k) return;
    unsigned char w[220]; uint8_t q[QR_N][QR_N];
    int m, n = stripes(k->code, w, 220, &m), qr = qr_make(k->code, q);
    uint32_t ink = RGB(0x000000);
    char t[60];
    g_fill(RGB(0xffffff));
    if (qr && (v->show_qr || !n)) {
        int u = 18, x = (SW - QR_N * u) / 2, y = 84;
        for (int j = 0; j < QR_N; j++) for (int i = 0; i < QR_N; i++) if (q[j][i]) g_rect(x + i * u, y + j * u, u, u, ink, 1);
    } else if (n) {
        int u = SW / (m + 20), x = (SW - m * u) / 2;
        if (u > 8) u = 8, x = (SW - m * u) / 2;
        for (int i = 0; i < n; i++) { if (!(i & 1)) g_rect(x, 170, w[i] * u, 360, ink, 1); x += w[i] * u; }
    } else centre(340, T_MID, ink, "Too long to show");
    cut(t, k->code, 45);
    centre(650, T_SMALL, ink, t);
    centre(716, T_SMALL, RGB(0x777777), n && qr ? "< > stripes or QR     L1/R1 next     B back" : "L1/R1 next     B back");
}

/* ---------- the collection ---------- */

static void draw_stats(const View *v, const ScanInfo *s)
{
    int n = keep_count(), kinds[K_COUNT] = { 0 }, diff = 0, stars = 0, today = 0, named = 0, best = 0, np = 0;
    struct { const char *name; int n; } place[100];
    const char *most = NULL, *day = n ? keep_get(n - 1)->date : "";
    char t[90];
    head(v, s, "COLLECTION");
    for (int i = 0; i < n; i++) {
        const Kept *k = keep_get(i);
        About a; int seen = 0, before = 0;
        stars += k->star; today += !strcmp(k->date, day);
        for (int j = 0; j < n; j++) if (!strcmp(keep_get(j)->code, k->code)) { seen++; before += j < i; }
        if (before) continue;
        diff++;
        if (seen > best) { best = seen; most = k->code; }
        names_about(k->code, &a);
        kinds[a.sort]++;
        named += names_get(k->code) != NULL;
        if (a.place) { int j = 0; while (j < np && strcmp(place[j].name, a.place)) j++; if (j == np && np < 100) { place[np].name = a.place; place[np++].n = 0; } if (j < np) place[j].n++; }
    }
    for (int i = 1; i < np; i++) for (int j = i; j > 0 && place[j].n > place[j - 1].n; j--) { const char *a = place[j].name; int b = place[j].n; place[j] = place[j - 1]; place[j - 1].name = a; place[j - 1].n = b; }
    /* four big numbers */
    const struct { const char *l; int n; } top[4] = { { "scans", n }, { "different", diff }, { "countries", np }, { "stars", stars } };
    for (int i = 0; i < 4; i++) {
        int x = 40 + i * 240;
        box(x, 128, 224, 128, DEEP);
        snprintf(t, sizeof(t), "%d", top[i].n);
        g_text(x + 112 - g_text_w(T_BIG, t) / 2, 134, T_BIG, PALE, 1, t);
        g_text(x + 112 - g_text_w(T_SMALL, top[i].l) / 2, 214, T_SMALL, SOFT, 1, top[i].l);
    }
    static const char *const KIND[K_COUNT] = { "Products", "Books", "Music", "Links", "Words", "Numbers", "Cards etc" };
    g_text(40, 280, T_SMALL, HOT, 1, "WHAT");
    for (int i = 0; i < K_COUNT; i++) {
        int y = 316 + i * 30;
        g_text(40, y, T_SMALL, kinds[i] ? MAIN : DIM, 1, KIND[i]);
        g_rect(186, y + 6, 200, 14, DEEP, 1);
        if (diff && kinds[i]) { int w = 200 * kinds[i] / diff; g_rect(186, y + 6, w < 4 ? 4 : w, 14, MAIN, 1); }
        snprintf(t, sizeof(t), "%d", kinds[i]);
        right(456, y, T_SMALL, kinds[i] ? PALE : DIM, t);
    }
    g_text(520, 280, T_SMALL, HOT, 1, "WHERE FROM");
    if (!np) g_text(520, 318, T_SMALL, DIM, 1, "scan a product to begin");
    for (int i = 0; i < np && i < 6; i++) {
        int y = 318 + i * 34;
        if (i == 5 && np > 6) { snprintf(t, sizeof(t), "and %d more", np - 5); g_text(520, y, T_SMALL, SOFT, 1, t); break; }
        g_text(520, y, T_SMALL, MAIN, 1, place[i].name);
        snprintf(t, sizeof(t), "%d", place[i].n);
        right(984, y, T_SMALL, PALE, t);
    }
    int y = 552;
    line(40, y - 14, SW - 80, DEEP);
    snprintf(t, sizeof(t), "Newest day: %s, %d found", n ? day : "-", today); g_text(40, y, T_SMALL, SOFT, 1, t);
    if (best > 1) { char c[40]; cut(c, names_get(most) ? names_get(most) : most, 32); snprintf(t, sizeof(t), "Most scanned: %s, %d times", c, best); } else snprintf(t, sizeof(t), "Most scanned: nothing twice yet");
    g_text(40, y + 36, T_SMALL, SOFT, 1, t);
    snprintf(t, sizeof(t), "Names known: %d     Sounds saved: %d", named, v->sounds); g_text(40, y + 72, T_SMALL, SOFT, 1, t);
    prompt(v);
    foot("B back");
}

/* ---------- the rest ---------- */

static void draw_menu(const View *v, const ScanInfo *s)
{
    char t[90];
    head(v, s, "MENU");
    for (int i = 0; i < v->menu_n; i++) {
        int y = 122 + i * 35, on = i == v->menu_at;
        if (on) g_rect(34, y - 4, SW - 68, 34, MAIN, 1);
        g_text(50, y, T_SMALL, on ? NIGHT : MAIN, 1, v->menu[i].label);
        right(SW - 50, y, T_SMALL, on ? NIGHT : PALE, v->menu[i].value);
    }
    if (v->toast[0]) prompt(v);
    else if (v->names.busy || v->names.note[0]) {
        if (v->names.busy) snprintf(t, sizeof(t), "asking the free lists: %d of %d, %d found", v->names.done, v->names.total, v->names.found);
        else snprintf(t, sizeof(t), "last time: %.50s", v->names.note);
        g_text(42, 670, T_SMALL, HOT, 1, t);
    }
    foot("up/down choose   < > change   A do it   B back");
}

static void draw_ports(const View *v, const ScanInfo *s, const Ports *p)
{
    char t[120];
    head(v, s, "PLUGGED IN");
    for (int i = 0; i < p->n; i++) g_text(40, 130 + i * 32, T_SMALL, p->loud[i] ? MAIN : SOFT, 1, p->text[i]);
    snprintf(t, sizeof(t), "keys heard: %ld", s->keys);
    if (s->odd) snprintf(t + strlen(t), sizeof(t) - strlen(t), "   unknown key: %d", s->odd);
    if (s->error) snprintf(t + strlen(t), sizeof(t) - strlen(t), "   error: %d", s->error);
    g_text(40, 640, T_SMALL, SOFT, 1, t);
    foot("B back");
}

static void draw_help(const View *v, const ScanInfo *s)
{
    static const char *const H[][2] = {
        { "EVERYWHERE", "" }, { "L2/R2", "volume" }, { "START", "menu" }, { "B", "back; also between SCAN and the vault" }, { "MENU x2", "leave" },
        { "WITH A CODE", "" }, { "A", "play, stop" }, { "X", "save a WAV: the loop, or what you played" }, { "Y", "star" }, { "SELECT", "ask the free lists what it is" },
        { "D-pad", "shape the sound" }, { "L1/R1", "next code" }, { "Sticks", "bend it while it plays" },
        { "IN THE VAULT", "" }, { "A", "open" }, { "X x2", "wipe; SELECT right after brings it back" }, { "< >", "tabs" }, { "L1/R1", "a page up or down" } };
    head(v, s, "BUTTONS");
    int y = 120;
    for (int i = 0; i < 18; i++) {
        if (!H[i][1][0]) { y += i ? 8 : 0; g_text(40, y, T_SMALL, HOT, 1, H[i][0]); }
        else { g_text(64, y, T_SMALL, PALE, 1, H[i][0]); g_text(210, y, T_SMALL, MAIN, 1, H[i][1]); }
        y += 31;
    }
    foot("scan any time, on any page     B back");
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
        g_text(120, y, T_SMALL, i == 1 && v->cant ? HOT : i ? SOFT : MAIN, 1, t);
        if (left < n + 8) g_rect(122 + g_text_w(T_SMALL, t), y + 2, 13, 22, MAIN, 1);
        left -= n + 8;
    }
}

void view_draw(const View *v, const ScanInfo *s, const Ports *p)
{
    if (v->mode == V_SHOW) { draw_show(v); return; }
    g_fill(NIGHT);
    switch (v->mode) {
    case V_BOOT: draw_boot(v, s); break;
    case V_SCAN: draw_scan(v, s); break;
    case V_CARD: draw_card(v, s); break;
    case V_STATS: draw_stats(v, s); break;
    case V_MENU: draw_menu(v, s); break;
    case V_PORTS: draw_ports(v, s, p); break;
    case V_HELP: draw_help(v, s); break;
    default: draw_list(v, s);
    }
    if (v->cant && (v->mode == V_LIST || v->mode == V_SCAN)) { g_rect(34, 664, 590, 34, HOT, 1); g_text(42, 668, T_SMALL, NIGHT, 1, "THE CARD CAN'T BE WRITTEN"); }
    if (v->leaving) bar("MENU again to leave");
    if (S->light) return;                                /* paper has no scan lines */
    for (int y = 2; y < SH; y += 3) { uint32_t *q = px + y * SW; for (int x = 0; x < SW; x++) q[x] = 0xff000000u | ((q[x] >> 2 & 0x3f3f3f) + (q[x] >> 1 & 0x7f7f7f)); }
}
