/* WAND - the Barcode Vault: scan things, keep them, hear them.
 * scan.c listens, keep.c saves, about.c knows what a code is, names.c what it's called, sound.c turns it into sound,
 * play.c plays that, view.c draws. This file is the buttons, and what leads where. */
#include <SDL.h>
#include <dirent.h>
#include <errno.h>
#include <math.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include "about.h"
#include "battery.h"
#include "gfx.h"
#include "input.h"
#include "keep.h"
#include "light.h"
#include "live.h"
#include "log.h"
#include "names.h"
#include "play.h"
#include "ports.h"
#include "scan.h"
#include "sound.h"
#include "version.h"
#include "view.h"
#include "volkeys.h"

static uint32_t screen[SW * SH];
static volatile sig_atomic_t stop;
static void on_signal(int s) { (void)s; stop = 1; }
static double now(void) { return (double)SDL_GetPerformanceCounter() / (double)SDL_GetPerformanceFrequency(); }

/* ---------- settings.txt ---------- */

enum { SET_SKIN, SET_OUT, SET_DIRECT, SET_VOLUME, SET_HEAR, SET_DIM, SET_MODE, SET_PITCH, SET_WARM, SET_BLUR, SET_ECHO, SET_CRUSH, SET_SIZE, SETS };
static const struct { const char *name; int lo, hi, first; } SET[SETS] = {
    { "skin", 0, SKINS - 1, 0 }, { "output", 0, OUT_COUNT - 1, 0 }, { "direct", 0, 1, 0 }, { "volume", 0, 20, 9 }, { "play_scans", 0, 1, 0 }, { "dim_after", 0, 4, 2 },
    { "sound", 0, 1, TONE }, { "pitch", PITCH_MIN, PITCH_MAX, 0 }, { "warmth", 0, KNOB_MAX, 0 }, { "blur", 0, KNOB_MAX, 0 }, { "echo", 0, KNOB_MAX, 0 }, { "crush", 0, KNOB_MAX, 0 }, { "size", 0, KNOB_MAX, 5 },
};
static int set[SETS];
static int fit(int i, int v) { return v < SET[i].lo ? SET[i].lo : v > SET[i].hi ? SET[i].hi : v; }
static void settings_read(void)
{
    char l[100], k[40]; int v;
    for (int i = 0; i < SETS; i++) set[i] = SET[i].first;
    FILE *f = fopen("settings.txt", "r");
    while (f && fgets(l, sizeof(l), f)) if (sscanf(l, "%39[a-z_] = %d", k, &v) == 2) for (int i = 0; i < SETS; i++) if (!strcmp(k, SET[i].name)) set[i] = fit(i, v);
    if (f) fclose(f);
}
static void settings_write(void)
{
    FILE *f = fopen("settings.new", "w");
    if (!f) return;
    for (int i = 0; i < SETS; i++) fprintf(f, "%s = %d\n", SET[i].name, set[i]);
    int ok = fflush(f) == 0 && fsync(fileno(f)) == 0;
    if (fclose(f) == 0 && ok) rename("settings.new", "settings.txt");
}
static Knobs knobs(void) { Knobs k = { set[SET_MODE], set[SET_PITCH], set[SET_WARM], set[SET_BLUR], set[SET_ECHO], set[SET_CRUSH], set[SET_SIZE] }; return k; }

/* ---------- making sounds, in the background: only ever the newest wish ---------- */

static pthread_mutex_t mk_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t mk_go = PTHREAD_COND_INITIALIZER;
static char mk_code[CODE_MAX];
static Knobs mk_k;
static int mk_want, mk_done, mk_quit;            /* serial numbers */
static Loop mk_out;

static void *maker(void *x)
{
    static char code[CODE_MAX];
    (void)x;
    pthread_mutex_lock(&mk_lock);
    while (!mk_quit) {
        if (mk_want == mk_done) { pthread_cond_wait(&mk_go, &mk_lock); continue; }
        int id = mk_want; Knobs k = mk_k; Loop o;
        strcpy(code, mk_code);
        pthread_mutex_unlock(&mk_lock);
        if (!sound_make(code, &k, &o)) nlog("couldn't make that sound");
        pthread_mutex_lock(&mk_lock);
        sound_free(&mk_out);
        mk_out = o; mk_done = id;
    }
    pthread_mutex_unlock(&mk_lock);
    return NULL;
}
static void make(const char *code, const Knobs *k)
{
    pthread_mutex_lock(&mk_lock);
    snprintf(mk_code, sizeof(mk_code), "%s", code); mk_k = *k; mk_want++;
    pthread_cond_signal(&mk_go);
    pthread_mutex_unlock(&mk_lock);
}
static int made(Loop *o)                         /* 1: a new one is in o, and the old one is gone */
{
    int r = 0;
    pthread_mutex_lock(&mk_lock);
    if (mk_done == mk_want && mk_out.s) { sound_free(o); *o = mk_out; memset(&mk_out, 0, sizeof(mk_out)); r = 1; }
    pthread_mutex_unlock(&mk_lock);
    return r;
}

/* ---------- what the tab holds ---------- */

static View v;
static int *vis, vis_room;

static void sift(void)
{
    int n = keep_count();
    if (n + 1 > vis_room) { int *a = realloc(vis, (size_t)(n + 256) * sizeof(*a)); if (!a) return; vis = a; vis_room = n + 256; }
    memset(v.tabs, 0, sizeof(v.tabs));
    v.n = 0;
    for (int i = n - 1; i >= 0; i--) {
        const Kept *k = keep_get(i);
        About a; names_about(k->code, &a);
        int t = a.sort == K_PRODUCT ? TAB_PRODUCTS : a.sort == K_BOOK ? TAB_BOOKS : a.sort == K_MUSIC ? TAB_MUSIC : TAB_OTHER;
        v.tabs[TAB_ALL]++; v.tabs[t]++; v.tabs[TAB_STARS] += k->star;
        if (v.tab == TAB_ALL || v.tab == t || (v.tab == TAB_STARS && k->star)) vis[v.n++] = i;
    }
    v.vis = vis;
    if (v.pos >= v.n) v.pos = v.n - 1;
    if (v.pos < 0) v.pos = 0;
}
static const Kept *chosen(void) { return v.n ? keep_get(vis[v.pos]) : NULL; }

/* ---------- the rest ---------- */

static double T, toast_until;
static void say(int bad, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
static void say(int bad, const char *fmt, ...)
{
    va_list a; va_start(a, fmt); vsnprintf(v.toast, 68, fmt, a); va_end(a);
    v.toast_bad = bad; toast_until = T + (bad ? 5 : 3.5);
}

static int count_sounds(void)
{
    DIR *d = opendir("sounds"); struct dirent *e; int n = 0;
    while (d && (e = readdir(d))) { size_t l = strlen(e->d_name); n += l > 4 && !strcmp(e->d_name + l - 4, ".wav"); }
    if (d) closedir(d);
    return n;
}
static void save_wav(const char *code, const Loop *o, int live)
{
    char n[80], p[120];
    const char *name = names_get(code);
    sound_name(name ? name : code, live ? "live" : set[SET_MODE] == GRAINS ? "grains" : "tone", n, sizeof(n));
    mkdir("sounds", 0755);
    for (int i = 1; ; i++) { snprintf(p, sizeof(p), "sounds/%s-%d.wav", n, i); if (access(p, F_OK)) break; }
    if (sound_wav(p, o, !live)) { v.sounds++; say(0, "saved %s", p); nlog("saved a WAV, %.1f s", o->n / (double)RATE); }
    else { say(1, "couldn't save it: %s", errno ? strerror(errno) : "card full"); nlog("%s", v.toast); }
}

static const int DIM_S[5] = { 0, 30, 60, 120, 300 };
enum { M_SHOW, M_ROLL, M_PLAIN, M_NAMES, M_STATS, M_UNDO, M_SKIN, M_OUT, M_ROUTE, M_HEAR, M_DIM, M_PORTS, M_HELP, M_LEAVE, M_COUNT };
static MenuRow menu[MENU_MAX];
/* with_code: opened while looking at a code, so what can be done with it comes first */
static void menu_fill(int with_code)
{
    static const char *const OUT[OUT_COUNT] = { "Automatic", "Brick speaker", "Headphones, bottom jack", "USB dongle" };
    static const char *const LABEL[M_COUNT] = { "Show this code big, to scan it", "Roll the knobs (chance)", "Knobs back to plain", "Find all the names (Wi-Fi)", "Collection", "Bring back the last one wiped",
        "Colors", "Sound goes to   (A: try it)", "Brick sound route   (if it's silent)", "Play each scan by itself", "Dim the screen", "What's plugged in", "Buttons", "Leave" };
    v.menu_n = 0;
    for (int i = 0; i < M_COUNT; i++) {
        if (i <= M_PLAIN && !with_code) continue;
        MenuRow *r = &menu[v.menu_n++];
        r->id = i; r->label = LABEL[i]; r->value[0] = 0;
#define VAL(...) snprintf(r->value, sizeof(r->value), __VA_ARGS__)
        switch (i) {
        case M_SKIN: VAL("< %s >", view_skin_name(set[SET_SKIN])); break;
        case M_OUT: VAL("< %s >", OUT[set[SET_OUT]]); break;
        case M_ROUTE: VAL("< %s >", set[SET_DIRECT] ? "Direct" : "Normal"); break;
        case M_HEAR: VAL("< %s >", set[SET_HEAR] ? "Yes" : "No"); break;
        case M_DIM: if (set[SET_DIM]) VAL("< after %d s >", DIM_S[set[SET_DIM]]); else VAL("< never >"); break;
        case M_NAMES: if (v.names.busy) VAL("A: stop"); else { int n = names_missing(); if (n) VAL("%d without one", n); else VAL("all done"); } break;
        }
    }
    v.menu = menu;
    if (v.menu_at >= v.menu_n) v.menu_at = v.menu_n - 1;
}

/* what makes this find special, if anything */
static void tag_it(const char *code)
{
    About a; about(code, &a);
    int n = keep_count(), first = a.place != NULL;
    for (int i = 0; i < n - 1 && first; i++) { About b; about(keep_get(i)->code, &b); if (b.place && !strcmp(a.place, b.place)) first = 0; }
    if (first && n > 1) { snprintf(v.tag, sizeof(v.tag), "FIRST FROM %s", a.place); for (char *c = v.tag; *c; c++) if (*c >= 'a' && *c <= 'z') *c -= 32; }
    else strcpy(v.tag, "NEW FIND");
}

int main(void)
{
    signal(SIGINT, on_signal); signal(SIGTERM, on_signal); signal(SIGHUP, on_signal);
    nlog_open("wand-log.txt");
    nlog("WAND %s", VERSION);
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER | SDL_INIT_JOYSTICK) != 0) { nlog("SDL_Init: %s", SDL_GetError()); return 1; }
    SDL_Window *win = SDL_CreateWindow("WAND", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, SW, SH, SDL_WINDOW_FULLSCREEN_DESKTOP);
    if (!win) win = SDL_CreateWindow("WAND", 0, 0, SW, SH, 0);
    if (!win) { nlog("window: %s", SDL_GetError()); return 1; }
    SDL_ShowCursor(SDL_DISABLE);
    SDL_Renderer *ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!ren) ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    SDL_Texture *tex = ren ? SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, SW, SH) : NULL;
    if (!tex) { nlog("screen: %s", SDL_GetError()); return 1; }
    int w, h;
    SDL_GetRendererOutputSize(ren, &w, &h);
    SDL_Rect to = { 0, 0, w, h };
    if (w * 3 > h * 4) to.w = h * 4 / 3; else to.h = w * 3 / 4;
    to.x = (w - to.w) / 2; to.y = (h - to.h) / 2;
    nlog("video driver %s, screen %d x %d", SDL_GetCurrentVideoDriver(), w, h);
    px = screen;
    in_start();

    static Ports ports;
    static Scan s;
    static char loose[CODE_MAX], naming[16];
    static Loop loop;
    pthread_t mk;
    settings_read();
    view_skin(set[SET_SKIN]);
    int had = keep_open("scans.txt", "wiped.txt");
    v.cant = had < 0;
    names_open("names.txt");
    nlog("on the card already: %d", had);
    scan_start();
    light_start();
    play_open();
    play_out(set[SET_OUT], set[SET_DIRECT]);
    play_set_volume(set[SET_VOLUME]);
    ports_look(&ports);
    for (int i = 0; i < ports.n; i++) nlog("  | %s", ports.text[i]);
    int mk_on = pthread_create(&mk, NULL, maker, NULL) == 0;
    v.sounds = count_sounds();
    v.battery = -1;
    srand((unsigned)time(NULL));
    sift();

    ScanInfo was; memset(&was, 0, sizeof(was));
    T = now();
    double undo_until = -100, power_at = -100, since = T, leave_at = -100, wipe_at = -100, looked = T, drawn = -100, again = 0, vol_at = -100, touched = T, changed = 0, hear = -1;
    int back_to = V_LIST, home = V_SCAN, ret = V_SCAN, ready = 0, other = 1, dimmed = 0, heard = 0;     /* ready: loop is the sound of what's on the card screen; other: it's another code's */
    float drawn_age = -1;
    v.mode = V_BOOT;
#define GO(m) do { v.mode = (m); since = T; dirty = 1; } while (0)
#define SOUND_OF(code) do { Knobs kk = knobs(); make(code, &kk); ready = 0; other = 1; } while (0)
#define CHANGED() do { changed = T + 2; dirty = 1; } while (0)
    while (!stop) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) stop = 1;
            else if (e.type == SDL_AUDIODEVICEREMOVED && !e.adevice.iscapture) play_removed(e.adevice.which);
            else in_event(&e);
        }
        T = now();
        int dirty = 0;
        while (scan_next(&s)) {                          /* a scan is always welcome, on any screen */
            int number = keep_add(&s);
            nlog(number ? "scan kept" : "scan NOT kept");
            if (number) v.cant = 0; else snprintf(loose, sizeof(loose), "%s", s.code);
            v.unsaved = !number; v.loose = loose; v.scanned = v.fresh = 1; v.tab = TAB_ALL; v.pos = 0;
            v.session++;
            sift();
            wipe_at = undo_until = -100; v.toast[0] = 0; touched = T;
            strcpy(v.tag, "NEW FIND");
            if (number && keep_seen(s.code) == 1) {
                v.session_new++;
                tag_it(s.code);
                static const int ROUND[] = { 10, 25, 50, 100, 200, 300, 400, 500, 750, 1000, 1500, 2000 };
                for (int i = 0; i < 12; i++) if (keep_count() == ROUND[i]) say(0, "that makes %d in the vault", ROUND[i]);
            }
            if (set[SET_HEAR]) hear = 5; else { play_stop(); hear = -1; }
            SOUND_OF(s.code);
            home = V_SCAN;
            if (s.torn) say(1, "some letters were lost, scan it again");
            GO(V_SCAN);
        }

        /* ---- buttons */
        int hit[B_COUNT], any = 0;
        for (int i = 0; i < B_COUNT; i++) { hit[i] = in_pressed(i); any |= hit[i] || in_held(i); }
        if (any) {
            touched = T;
            if (dimmed) { memset(hit, 0, sizeof(hit)); again = T + .4; }      /* in the dark, the first press only puts the light on */
        }
        for (int i = 0; i < 4 && !(hit[B_UP] | hit[B_DOWN] | hit[B_LEFT] | hit[B_RIGHT]); i++) {      /* held down: keep going */
            int b = B_UP + i;
            if (!in_held(b)) continue;
            if (T > again) { hit[b] = 1; again = T + .07; }
            goto held;
        }
        if (hit[B_UP] | hit[B_DOWN] | hit[B_LEFT] | hit[B_RIGHT]) again = T + .4;
held:;
        static double vol_again;
        int vb = hit[B_R2] - hit[B_L2];
        if (vb) vol_again = T + .4;
        else if ((in_held(B_R2) || in_held(B_L2)) && T > vol_again) { vb = in_held(B_R2) ? 1 : -1; vol_again = T + .08; }
        int vk = volkeys_poll(T);                        /* the Brick's own buttons: on its own speaker the system uses them */
        if (play_on_dongle()) vb += vk;
        if (vk) touched = T;
        if (vb) { set[SET_VOLUME] = play_volume(vb); vol_at = T; CHANGED(); }
        if (hit[B_MENU]) { if (T - leave_at < 3) stop = 1; leave_at = T; }

        const Kept *k = chosen();
        const char *code = v.unsaved ? loose : k ? k->code : NULL;
        int on_scan = v.mode == V_SCAN && v.scanned;
        if (v.mode == V_BOOT) { if (hit[B_A] || hit[B_B] || T - since > 1.7) GO(V_SCAN); }
        else if (v.mode == V_SCAN) {
            home = V_SCAN;
            if (on_scan && !v.unsaved && k && (hit[B_UP] | hit[B_DOWN] | hit[B_LEFT] | hit[B_RIGHT])) { v.fresh = 0; GO(V_CARD); }
            else if (!v.scanned && v.n && (hit[B_A] || hit[B_X])) {        /* the last one again, or any one at all */
                v.tab = TAB_ALL; sift();
                v.pos = hit[B_X] ? rand() % v.n : 0;
                v.fresh = 0;
                SOUND_OF(chosen()->code);
                if (hit[B_X]) { hear = 0; GO(V_CARD); } else { v.scanned = 1; strcpy(v.tag, "LAST FIND"); GO(V_SCAN); }
                hit[B_A] = hit[B_X] = 0;
            }
            else if (hit[B_B]) { play_stop(); hear = -1; v.scanned = v.unsaved = v.fresh = 0; home = V_LIST; GO(V_LIST); }
        }
        else if (v.mode == V_LIST) {
            int step = hit[B_DOWN] - hit[B_UP] + 13 * (hit[B_R1] - hit[B_L1]), tab = hit[B_RIGHT] - hit[B_LEFT];
            if (step && v.n) { int p = v.pos + step; p = p < 0 ? 0 : p >= v.n ? v.n - 1 : p; if (p != v.pos) { v.pos = p; since = T; dirty = 1; } wipe_at = -100; }
            if (tab) { v.tab = (v.tab + tab + TAB_COUNT) % TAB_COUNT; v.pos = 0; sift(); since = T; dirty = 1; wipe_at = -100; }
            if (hit[B_A] && k) { v.fresh = v.unsaved = 0; SOUND_OF(k->code); if (play_on()) hear = 0; GO(V_CARD); }
            if (hit[B_X] && k) {
                if (T - wipe_at < 3) {
                    int ok = keep_wipe(vis[v.pos]);
                    wipe_at = -100;
                    if (ok) { say(0, "wiped. SELECT now brings it back"); undo_until = toast_until = T + 6; sift(); since = T; } else say(1, "couldn't wipe it: %s", keep_error());
                } else { wipe_at = T; say(1, "X again to wipe %04d", k->number); toast_until = T + 3; }
                dirty = 1;
            }
            home = V_LIST;
            if (hit[B_B]) { home = V_SCAN; v.scanned = 0; GO(V_SCAN); }
        } else if (v.mode == V_CARD) {
            int row = hit[B_DOWN] - hit[B_UP], turn = hit[B_RIGHT] - hit[B_LEFT], next = hit[B_R1] - hit[B_L1], rows = set[SET_MODE] == GRAINS ? 7 : 6;
            if (row) { v.row = (v.row + row + rows) % rows; dirty = 1; }
            if (turn && code) {
                int i = SET_MODE + v.row, was_v = set[i];
                set[i] = i == SET_MODE ? !set[i] : fit(i, set[i] + turn);
                if (set[i] != was_v) { int o = other; SOUND_OF(code); other = o; if (play_on()) hear = 0; CHANGED(); }
            }
            if (next && v.n && !v.unsaved) {
                int p = v.pos + next; p = p < 0 ? 0 : p >= v.n ? v.n - 1 : p;
                if (p != v.pos) { v.pos = p; v.fresh = 0; SOUND_OF(chosen()->code); if (play_on()) hear = 0; else play_live_forget(); since = T; dirty = 1; }
            }
            if (hit[B_B]) { play_stop(); hear = -1; v.fresh = 0; GO(home); }
        } else if (v.mode == V_SHOW) {
            int next = hit[B_R1] - hit[B_L1], p = v.pos + next;
            if (hit[B_LEFT] || hit[B_RIGHT]) { v.show_qr = !v.show_qr; dirty = 1; }
            if (next && p >= 0 && p < v.n) { v.pos = p; play_stop(); hear = -1; SOUND_OF(chosen()->code); dirty = 1; }
            if (hit[B_B] || hit[B_A] || hit[B_START]) { v.fresh = 0; hit[B_START] = hit[B_A] = 0; GO(ret); }
        } else if (v.mode == V_MENU) {
            int row = hit[B_DOWN] - hit[B_UP], turn = hit[B_RIGHT] - hit[B_LEFT];
            static const int OF[M_COUNT] = { [M_SKIN] = SET_SKIN + 1, [M_OUT] = SET_OUT + 1, [M_ROUTE] = SET_DIRECT + 1, [M_HEAR] = SET_HEAR + 1, [M_DIM] = SET_DIM + 1 };
            int id = menu[v.menu_at].id, with = ret == V_CARD || (ret == V_SCAN && v.scanned);
            if (row) { v.menu_at = (v.menu_at + row + v.menu_n) % v.menu_n; dirty = 1; }
            else if (hit[B_A] && OF[id] && id != M_OUT) turn = 1;
            if (turn && !row && OF[id]) {
                int i = OF[id] - 1, all = SET[i].hi + 1;
                set[i] = (set[i] + turn + all) % all;
                view_skin(set[SET_SKIN]);
                if (i == SET_OUT || i == SET_DIRECT) play_out(set[SET_OUT], set[SET_DIRECT]);
                CHANGED();
            }
            if (hit[B_A] && !row) switch (id) {
                case M_SHOW: v.show_qr = 0; GO(V_SHOW); break;
                case M_ROLL: case M_PLAIN: {
                    static const int LO[] = { 0, -30, 0, 0, 0, 0, 2 }, HI[] = { 1, 24, 7, 7, 6, 5, 8 };
                    for (int i = 0; i < 7; i++) set[SET_MODE + i] = id == M_PLAIN ? (i ? SET[SET_MODE + i].first : set[SET_MODE]) : LO[i] + rand() % (HI[i] - LO[i] + 1);
                    if (k) SOUND_OF(k->code);
                    if (play_on() || id == M_ROLL) hear = 0;
                    say(0, id == M_ROLL ? "rolled" : "plain again"); v.fresh = 0; ret = V_CARD; v.row = 0;
                    CHANGED(); GO(V_CARD); break; }
                case M_OUT: if (play_on() || hear >= 0) { play_stop(); hear = -1; } else { SOUND_OF(with && code ? code : keep_count() ? keep_get(keep_count() - 1)->code : "5000159407236"); hear = 4; } break;
                case M_NAMES:
                    if (v.names.busy) { names_stop(); say(0, "stopped"); }
                    else { int n = names_find(); if (n) say(0, "asking about %d, slowly, so the lists don't mind", n); else say(0, "nothing to look up"); }
                    dirty = 1; break;
                case M_UNDO: { int i = keep_undo(); if (i >= 0) { sift(); v.scanned = 0; ret = V_SCAN; say(0, "%04d is back in the vault", keep_get(i)->number); } else say(i == -2, i == -1 ? "nothing to bring back" : "couldn't bring it back"); dirty = 1; break; }
                case M_STATS: back_to = V_MENU; v.sounds = count_sounds(); GO(V_STATS); break;
                case M_PORTS: back_to = V_MENU; looked = -100; GO(V_PORTS); break;
                case M_HELP: back_to = V_MENU; GO(V_HELP); break;
                case M_LEAVE: stop = 1; break;
            }
            if (v.mode == V_MENU && (hit[B_B] || hit[B_START])) { if (!with) { play_stop(); hear = -1; } v.fresh = 0; hit[B_START] = 0; GO(ret); }
        } else if (hit[B_B] || hit[B_A] || hit[B_START]) { hit[B_START] = 0; GO(back_to); }

        if (hit[B_A] && (v.mode == V_CARD || on_scan) && since < T) {
            if (play_on() || hear >= 0) { play_stop(); hear = -1; } else if (ready) { play_loop(&loop, 0); heard = 1; } else hear = 0;
            dirty = 1;
        }
        if (hit[B_X] && code && since < T && (v.mode == V_CARD || on_scan)) {
            Loop take;
            int live = play_live(&take);
            if (!live && !ready) say(1, "still making it, try again");
            else { say(0, "saving..."); v.age = (float)(T - since); view_draw(&v, &was, &ports); SDL_UpdateTexture(tex, NULL, screen, SW * 4); SDL_RenderCopy(ren, tex, NULL, &to); SDL_RenderPresent(ren); save_wav(code, live ? &take : &loop, live); }
            if (live) sound_free(&take);
            dirty = 1;
        }
        if (hit[B_Y] && k && (v.mode == V_LIST || (on_scan && !v.unsaved) || (v.mode == V_CARD && !v.unsaved))) {
            int i = vis[v.pos], on = !k->star;
            if (keep_star(i)) {
                say(0, on ? "starred" : "star taken off");
                sift();
                if (v.mode != V_LIST && v.tab == TAB_STARS && !on) { v.tab = TAB_ALL; sift(); for (int j = 0; j < v.n; j++) if (vis[j] == i) v.pos = j; }
            } else say(1, "couldn't save the star: %s", keep_error());
            dirty = 1;
        }
        if (hit[B_SELECT] && k && !v.unsaved && since < T && T > undo_until && (v.mode == V_CARD || v.mode == V_LIST || on_scan)) {       /* what is it? */
            About a; about(k->code, &a);
            const char *name = names_get(k->code);
            if (name && names_from(k->code)[0]) say(0, "%s knows it", names_from(k->code));
            else if (a.sort == K_LINK || a.sort == K_WORDS || a.sort == K_OTHER) say(0, "it says it all already: no name to look up");
            else if (!a.look) say(0, "no list knows numbers like this one");
            else if (names_find_one(k->code)) { snprintf(naming, sizeof(naming), "%s", k->code); say(0, "asking the free lists over Wi-Fi..."); toast_until = T + 60; }
            else say(0, "still asking about the others");
            dirty = 1;
        }
        else if (hit[B_SELECT] && v.mode == V_LIST && T < undo_until) {
            undo_until = -100;
            int i = keep_undo();
            if (i >= 0) { v.tab = TAB_ALL; sift(); v.pos = keep_count() - 1 - i; since = T; say(0, "%04d is back", keep_get(i)->number); }
            else say(i == -2, i == -1 ? "nothing to bring back" : "couldn't bring it back");
            wipe_at = -100; dirty = 1;
        }
        if (hit[B_START] && since < T && (v.mode == V_LIST || v.mode == V_SCAN || v.mode == V_CARD) && !v.unsaved) { ret = v.mode; GO(V_MENU); v.menu_at = 0; }

        /* ---- what goes on by itself */
        if (made(&loop)) { ready = 1; other = 0; v.loop_no++; dirty = 1; if (hear >= 0) { heard = !play_on(); play_loop(&loop, hear); hear = -1; } }
        if (heard) {                                     /* started just now: is there anything to hear? */
            heard = 0;
            if (!play_on()) say(1, "%s. START: Sound goes to", play_where()[0] ? play_where() : "no sound");
            else if (!set[SET_VOLUME]) say(1, "the volume is at 0. R2 turns it up");
            dirty = 1;
        }
        v.loop = other ? NULL : &loop;
        play_tick(T);
        NamesInfo ni;
        if (names_tick(&ni)) { sift(); dirty = 1; }
        if (T - power_at > 20) { int p, c; power_at = T; battery_read(&p, &c); if (p != v.battery || c != v.charging) { v.battery = p; v.charging = c; dirty = 1; } }
        if (naming[0] && !ni.busy) {
            const char *name = names_get(naming);
            const Kept *c = chosen();
            int here = c && !strcmp(c->code, naming) && (v.mode == V_CARD || v.mode == V_LIST || (v.mode == V_SCAN && v.scanned));
            if (name) { say(0, here ? "found it: %s" : "that other one was: %s", name); if (here && v.mode == V_SCAN) { v.fresh = 1; since = T; } }
            else if (strstr(ni.note, "no internet")) say(1, "no internet. Is Wi-Fi on?"); else if (ni.note[0]) say(1, "not found yet: %s", ni.note); else say(0, "nobody knows this one. A mystery");
            naming[0] = 0; dirty = 1;
        }
        if (memcmp(&ni, &v.names, sizeof(ni))) { v.names = ni; dirty = 1; }
        if (v.mode == V_MENU && dirty) menu_fill(ret == V_CARD || (ret == V_SCAN && v.scanned));
        if (v.toast[0] && T > toast_until) { v.toast[0] = 0; dirty = 1; }
        if (changed && T > changed) { settings_write(); changed = 0; }

        int leaving = T - leave_at < 3, blink = (long)(T * 1.6) & 1, playing = play_on();
        if (leaving != v.leaving || (v.mode == V_LIST && blink != v.blink) || playing != v.playing) dirty = 1;
        v.leaving = leaving; v.blink = blink; v.playing = playing; v.at = play_at();
        v.volume = set[SET_VOLUME]; v.where = play_where(); v.k = knobs();
        float va = (float)(T - vol_at);
        if (va < 2 || (v.vol_age < 2 && va >= 2)) dirty = 1;
        v.vol_age = va;
        if (v.mode == V_PORTS && T - looked > 1.5) {
            static Ports p; ports_look(&p); looked = T;
            if (memcmp(&p, &ports, sizeof(p))) { ports = p; dirty = 1; nlog("plugged in now:"); for (int i = 0; i < p.n; i++) nlog("  | %s", p.text[i]); }
        }
        ScanInfo si; memset(&si, 0, sizeof(si)); scan_info(&si);
        if (memcmp(&si, &was, sizeof(si))) { was = si; dirty = 1; }

        int rest = set[SET_DIM] && v.mode != V_SHOW && T - touched > DIM_S[set[SET_DIM]];
        if (rest != dimmed) { dimmed = rest; light_set(rest ? LIGHT_DIM : LIGHT_ON); }

        v.age = (float)(T - since);
        /* the sticks bend whatever is playing */
        float st[4];
        in_stick(0, &st[0], &st[1]); in_stick(1, &st[2], &st[3]);
        st[1] = -st[1]; st[3] = -st[3];
        int bend = st[0] != 0 || st[1] != 0 || st[2] != 0 || st[3] != 0;
        if (bend) touched = T;
        if (memcmp(st, v.stick, sizeof(st)) && v.mode == V_CARD) dirty = 1;
        memcpy(v.stick, st, sizeof(st));
        if (playing) live_set(st[0], st[1], st[2], st[3]); else live_set(0, 0, 0, 0);
        int ls = play_live_s();
        if (ls != v.live_s) { v.live_s = ls; dirty = 1; }
        v.t = (float)fmod(T, 3600);
        int moving = drawn_age < VIEW_MOVING && (v.mode == V_BOOT || v.mode == V_LIST || v.mode == V_SCAN || v.mode == V_CARD);
        int head_moves = playing && (v.mode == V_CARD || on_scan) && !other;
        int waiting = v.mode == V_SCAN && !v.scanned && si.found && !dimmed;       /* the beam; after half a minute alone it takes it easy */
        if (moving || (head_moves && T - drawn > .035) || (waiting && T - drawn > (T - touched < 30 ? .035 : .2))) dirty = 1;
        if (dirty) {                                     /* otherwise nothing is drawn: easy on the battery */
            drawn_age = v.age;
            view_draw(&v, &si, &ports);
            SDL_UpdateTexture(tex, NULL, screen, SW * 4);
        }
        if (dirty || T - drawn > 1) { drawn = T; SDL_RenderClear(ren); SDL_RenderCopy(ren, tex, NULL, &to); SDL_RenderPresent(ren); }
        SDL_Delay(dirty ? 12 : 28);
    }
    settings_write();
    names_stop();
    play_close();
    light_back();
    scan_stop();
    pthread_mutex_lock(&mk_lock); mk_quit = 1; pthread_cond_signal(&mk_go); pthread_mutex_unlock(&mk_lock);
    if (mk_on) pthread_join(mk, NULL);
    sound_free(&loop); sound_free(&mk_out); free(vis);
    in_stop();
    nlog("closed");
    nlog_close();
    SDL_Quit();
    return 0;
}
