/* WAND - the Barcode Vault: scan things, keep them, look through them.
 * scan.c listens, keep.c saves, about.c knows what a code is, ports.c says what's plugged in, view.c draws. */
#include <SDL.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "about.h"
#include "gfx.h"
#include "input.h"
#include "keep.h"
#include "log.h"
#include "ports.h"
#include "scan.h"
#include "version.h"
#include "view.h"

static uint32_t screen[SW * SH];
static volatile sig_atomic_t stop;
static void on_signal(int s) { (void)s; stop = 1; }
static double now(void) { return (double)SDL_GetPerformanceCounter() / (double)SDL_GetPerformanceFrequency(); }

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

    View v;
    Ports ports;
    static char loose[CODE_MAX];
    static Scan s;
    memset(&v, 0, sizeof(v));
    int had = keep_open("scans.txt", "wiped.txt"), here = 0;
    v.cant = had < 0;
    nlog("on the card already: %d", had);
    scan_start();
    ports_look(&ports);
    for (int i = 0; i < ports.n; i++) nlog("  | %s", ports.text[i]);

    ScanInfo was; memset(&was, 0, sizeof(was));
    double since = now(), leave_at = -100, wipe_at = -100, looked = since, drawn = -100, again = 0;
    int back_to = V_LIST;
    v.mode = V_BOOT; v.sel = keep_count() - 1;
#define GO(m) do { v.mode = (m); since = T; dirty = 1; } while (0)
    while (!stop) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) { if (e.type == SDL_QUIT) stop = 1; else in_event(&e); }
        double T = now();
        int dirty = 0, n = keep_count();
        while (scan_next(&s)) {                          /* a scan is always welcome, on any screen */
            int number = keep_add(&s);
            nlog("scan %d: %.200s", number, s.code);
            if (number) { here++; v.cant = 0; } else snprintf(loose, sizeof(loose), "%s", s.code);
            v.unsaved = !number; v.loose = loose; v.fresh = 1; v.sel = keep_count() - 1; wipe_at = -100;
            GO(V_CARD);
        }
        n = keep_count();
        if (in_pressed(B_MENU)) { if (T - leave_at < 3) stop = 1; leave_at = T; dirty = 1; }

        int a = in_pressed(B_A), bb = in_pressed(B_B), x = in_pressed(B_X), y = in_pressed(B_Y), step = 0;
        int up = in_pressed(B_UP), down = in_pressed(B_DOWN), left = in_pressed(B_LEFT), rgt = in_pressed(B_RIGHT), l1 = in_pressed(B_L1), r1 = in_pressed(B_R1);
        /* held down: keep going */
        int hold = in_held(B_UP) || in_held(B_LEFT) ? 1 : in_held(B_DOWN) || in_held(B_RIGHT) ? -1 : 0;
        if (up || left || down || rgt) { step = up || left ? 1 : -1; again = T + .4; }
        else if (hold && T > again) { step = hold; again = T + .07; }
        if (l1) step = 15;
        if (r1) step = -15;
        if (v.mode == V_BOOT) { if (a || bb || T - since > 1.7) GO(V_LIST); }
        else if (v.mode == V_PORTS) { if (bb || y || a) GO(back_to); }
        else if (v.mode == V_SHOW) { if (a || bb || y || x) { v.fresh = 0; GO(V_CARD); } }
        else {
            if (step && n) {
                int to = v.sel + step;
                to = to < 0 ? 0 : to >= n ? n - 1 : to;
                if (to != v.sel || v.unsaved) { v.sel = to; v.fresh = v.unsaved = 0; since = T; dirty = 1; }
                wipe_at = -100;
            }
            if (y) { back_to = v.unsaved ? V_LIST : v.mode; v.fresh = 0; GO(V_PORTS); looked = -100; }
            else if (bb && T - wipe_at < 3) { wipe_at = -100; dirty = 1; }
            else if (bb && v.mode == V_CARD) { v.unsaved = 0; GO(V_LIST); }
            else if (x && n && !v.unsaved) {
                if (T - wipe_at < 3) {
                    int number = keep_get(v.sel)->number;
                    int ok = keep_wipe(v.sel);
                    nlog(ok ? "wiped %d" : "couldn't wipe %d", number);
                    wipe_at = -100; n = keep_count();
                    if (v.sel >= n) v.sel = n - 1;
                    v.fresh = 0;
                    if (ok) GO(n ? v.mode : V_LIST);
                } else wipe_at = T;
                dirty = 1;
            } else if (a && n && !v.unsaved) {
                unsigned char w[220]; int m;
                v.fresh = 0;
                if (v.mode == V_LIST) GO(V_CARD);
                else if (stripes(keep_get(v.sel)->code, w, 220, &m)) GO(V_SHOW);
            }
        }
        int leaving = T - leave_at < 3, wiping = T - wipe_at < 3;
        int blink = (long)(T * 1.6) & 1;
        if (leaving != v.leaving || wiping != v.wiping || (v.mode == V_LIST && blink != v.blink)) dirty = 1;
        v.leaving = leaving; v.wiping = wiping; v.blink = blink;
        time_t c = time(NULL); struct tm tm; localtime_r(&c, &tm);
        char clock[20]; strftime(clock, sizeof(clock), "%b %d  %H:%M", &tm);
        if (strcmp(clock, v.clock)) { strcpy(v.clock, clock); dirty = 1; }
        if (v.mode == V_PORTS && T - looked > 1.5) {
            Ports p; ports_look(&p); looked = T;
            if (memcmp(&p, &ports, sizeof(p))) { ports = p; dirty = 1; nlog("plugged in now:"); for (int i = 0; i < p.n; i++) nlog("  | %s", p.text[i]); }
        }
        ScanInfo si; memset(&si, 0, sizeof(si)); scan_info(&si);
        if (memcmp(&si, &was, sizeof(si))) { was = si; dirty = 1; }
        v.age = (float)(T - since);
        static float drawn_age = -1;
        if (v.mode != V_PORTS && v.mode != V_SHOW && drawn_age < VIEW_MOVING) dirty = 1;     /* still drawing itself in */
        if (dirty) {                                     /* otherwise nothing is drawn: easy on the battery */
            drawn_age = v.age;
            view_draw(&v, &si, &ports);
            SDL_UpdateTexture(tex, NULL, screen, SW * 4);
        }
        if (dirty || T - drawn > 1) { drawn = T; SDL_RenderClear(ren); SDL_RenderCopy(ren, tex, NULL, &to); SDL_RenderPresent(ren); }
        SDL_Delay(dirty ? 16 : 30);
    }
    scan_stop();
    in_stop();
    nlog("closed, %d scanned", here);
    nlog_close();
    SDL_Quit();
    return 0;
}
