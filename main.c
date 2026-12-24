/* WAND - step 1: can the Brick read the scanner, and keep what it reads?
 * scan.c listens, keep.c saves, ports.c says what's plugged in, view.c draws. */
#include <SDL.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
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

    View v, shown;
    Ports ports;
    memset(&v, 0, sizeof(v)); memset(&shown, 1, sizeof(shown));
    v.before = keep_open("scans.txt");
    nlog("on the card already: %d", v.before);
    scan_start();
    ports_look(&ports);
    for (int i = 0; i < ports.n; i++) nlog("  | %s", ports.text[i]);

    ScanInfo was; memset(&was, 1, sizeof(was));
    double looked = now(), leave_at = -100, glow_at = -100;
    while (!stop) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) { if (e.type == SDL_QUIT) stop = 1; else in_event(&e); }
        double T = now();
        int dirty = 0;
        Scan s;
        while (scan_next(&s)) {
            snprintf(v.code, sizeof(v.code), "%s", s.code);
            v.number = keep_add(&s);
            if (v.number) v.here++;
            v.list = 0; glow_at = T; dirty = 1;
            nlog("scan %d: %s", v.number, s.code);
        }
        if (in_pressed(B_Y)) v.list = !v.list;
        if (in_pressed(B_MENU)) { if (T - leave_at < 3) stop = 1; leave_at = T; }
        v.leaving = T - leave_at < 3;
        v.glow = T - glow_at < 1 ? 10 - (int)((T - glow_at) * 10) : 0;
        time_t c = time(NULL); struct tm tm; localtime_r(&c, &tm);
        strftime(v.clock, sizeof(v.clock), "%b %d  %H:%M", &tm);
        if (T - looked > 1.5 && (v.list || !v.code[0])) {
            Ports p; ports_look(&p); looked = T;
            if (memcmp(&p, &ports, sizeof(p))) { ports = p; dirty = 1; nlog("plugged in now:"); for (int i = 0; i < p.n; i++) nlog("  | %s", p.text[i]); }
        }
        ScanInfo si; memset(&si, 0, sizeof(si)); scan_info(&si);
        if (memcmp(&si, &was, sizeof(si)) || memcmp(&v, &shown, sizeof(v))) dirty = 1;
        if (dirty) {                                     /* only drawn when something changed: easy on the battery */
            was = si; shown = v;
            view_draw(&v, &si, &ports);
            SDL_UpdateTexture(tex, NULL, screen, SW * 4);
        }
        static double drawn;
        if (dirty || T - drawn > 1) { drawn = T; SDL_RenderClear(ren); SDL_RenderCopy(ren, tex, NULL, &to); SDL_RenderPresent(ren); }
        SDL_Delay(30);
    }
    scan_stop();
    in_stop();
    nlog("closed, %d scanned", v.here);
    nlog_close();
    SDL_Quit();
    return 0;
}
