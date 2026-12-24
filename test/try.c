/* Without a Brick: a pretend scanner (named pipes full of key presses), the real reading, saving
 * and drawing. `./try real` makes a true virtual keyboard instead (needs /dev/uinput). */
#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <linux/input.h>
#include <linux/uinput.h>
#include "../keep.h"
#include "../ports.h"
#include "../scan.h"
#include "../names.h"
#include "../about.h"

static int out, slow;                     /* slow: a key a thousandth of a second, as fast as USB lets a scanner type */
#define CHECK(x) do { if (!(x)) { printf("FAILED line %d: %s\n", __LINE__, #x); exit(1); } } while (0)
static void ev(int t, int c, int v) { struct input_event e; memset(&e, 0, sizeof(e)); e.type = t; e.code = c; e.value = v; CHECK(write(out, &e, sizeof(e)) == sizeof(e)); }
static void tap(int k) { ev(EV_KEY, k, 1); ev(EV_SYN, 0, 0); ev(EV_KEY, k, 0); ev(EV_SYN, 0, 0); }
static void type(const char *s, int enter)
{
    static const char low[] = "..1234567890-=..qwertyuiop[]..asdfghjkl;'`.\\zxcvbnm,./", up[] = "..!@#$%^&*()_+..QWERTYUIOP{}..ASDFGHJKL:\"~.|ZXCVBNM<>?";
    for (; *s; s++) {
        int k = 0, sh = 0;
        if (*s == ' ') k = KEY_SPACE;
        for (int i = 2; low[i] && !k; i++) if (low[i] == *s && !(*s == '.' && i != KEY_DOT)) k = i;
        for (int i = 2; up[i] && !k; i++) if (up[i] == *s) { k = i; sh = 1; }
        CHECK(k);
        if (sh) ev(EV_KEY, KEY_LEFTSHIFT, 1);
        tap(k);
        if (slow) usleep(1000);
        if (sh) ev(EV_KEY, KEY_LEFTSHIFT, 0);
    }
    if (enter) tap(KEY_ENTER);
}
static int plug(void)
{
    out = open("/dev/uinput", O_WRONLY); if (out < 0) { perror("uinput"); return 0; }
    ioctl(out, UI_SET_EVBIT, EV_KEY); for (int k = 1; k < 120; k++) ioctl(out, UI_SET_KEYBIT, k);
    struct uinput_setup u; memset(&u, 0, sizeof(u)); strcpy(u.name, "Pretend Scanner"); u.id.bustype = BUS_USB;
    CHECK(!ioctl(out, UI_DEV_SETUP, &u) && !ioctl(out, UI_DEV_CREATE));
    return 1;
}
static int wait_scan(Scan *s) { for (int i = 0; i < 100; i++) { if (scan_next(s)) return 1; usleep(20000); } return 0; }
static Ports p;
static const char *newest(void) { const Kept *k = keep_get(keep_count() - 1); return k ? k->code : ""; }

int main(int argc, char **argv)
{
    int real = slow = argc > 1 && !strcmp(argv[1], "real");
    static Scan s; ScanInfo i;
    unlink("t-scans.txt"); unlink("t-wiped.txt");
    /* a file from the first version still opens */
    FILE *old = fopen("t-scans.txt", "w"); fputs("1\t1798118874\t318.58\t2026-12-24 08:27:54\t012345678905\n2\t1798118875\t319.58\t2026-12-24 08:27:55\tHELLO\n", old); fclose(old);
    old = fopen("t-wiped.txt", "w"); fputs("3\t1798118876\t320\t2026-12-24 08:28:00\tGONE\n", old); fclose(old);
    CHECK(keep_open("t-scans.txt", "t-wiped.txt") == 2 && !strcmp(newest(), "HELLO") && !strcmp(keep_get(0)->date, "2026-12-24"));
    { char l[2][200] = { "", "" }; const char *f[2] = { "t-scans.txt", "t-wiped.txt" }; for (int k = 0; k < 2; k++) { FILE *q = fopen(f[k], "r"); CHECK(fgets(l[k], 200, q)); fclose(q); }
      CHECK(!strcmp(l[0], "1\t2026-12-24\t-\t012345678905\n") && !strcmp(l[1], "3\t2026-12-24\t-\tGONE\n")); }      /* no times of day left */
    CHECK(keep_undo() == 2 && keep_count() == 3 && !strcmp(newest(), "GONE") && keep_undo() == -1);
    unlink("t-scans.txt"); unlink("t-wiped.txt"); CHECK(keep_open("t-scans.txt", "t-wiped.txt") == 0);
    scan_start();
    ports_look(&p);
    if (real) {
        if (!plug()) return 2;
        sleep(3);                                            /* plugged in while the app is open */
        scan_info(&i); printf("found %d: %s\n", i.found, i.name); CHECK(i.found >= 1);
        ports_look(&p); int star = 0; for (int k = 0; k < p.n; k++) { puts(p.text[k]); star |= p.text[k][0] == '*' && strstr(p.text[k], "Pretend Scanner"); } CHECK(star);
        /* nobody else may hear it */
        char path[60]; int other = -1;
        for (int k = 0; k < 64 && other < 0; k++) { char nm[80] = ""; snprintf(path, sizeof(path), "/dev/input/event%d", k); int f = open(path, O_RDONLY | O_NONBLOCK); if (f < 0) continue; ioctl(f, EVIOCGNAME(79), nm); if (!strcmp(nm, "Pretend Scanner")) other = f; else close(f); }
        CHECK(other >= 0);
        type("quiet", 1); CHECK(wait_scan(&s) && !strcmp(s.code, "quiet"));
        struct input_event e; CHECK(read(other, &e, sizeof(e)) < 0 && errno == EAGAIN); puts("nobody else heard it");
        close(other);
    } else {
        char f[200]; snprintf(f, sizeof(f), "%s/event3", getenv("WAND_INPUT")); unlink(f); CHECK(!mkfifo(f, 0644));
        out = open(f, O_RDWR); CHECK(out >= 0);
        usleep(1300000);
    }
    scan_info(&i); CHECK(i.found);
    static const char *codes[] = { "012345678905", "9780306406157", "ABCDEFGHIJKLMNOPQRSTUVWXY", "Hello, World", "p5 s3 b7", "A-B_c:d/e+f.g", "0001", "Say \"hi\" & (go) ~ | \\ <ok>?",
        "https://example.org/a/long/path?with=things&and=more%20things#end", "BEGIN:VCARD\nVERSION:3.0\nFN:Moss Fern\nTEL:555\tx\nEND:VCARD", "5000159407236", "4006381333931", "MOSS", "5000159407236" };
    int n = 0;
    for (int k = 0; k < 14; k++) {
        for (const char *c = codes[k], *e; ; c = e + 1) {     /* lines inside a code: Enters in the middle of it */
            char part[200]; e = c + strcspn(c, "\n\t"); snprintf(part, sizeof(part), "%.*s", (int)(e - c), c);
            type(part, !*e && k != 3);                        /* and one with no Enter at the end */
            if (!*e) break;
            tap(*e == '\n' ? KEY_ENTER : KEY_TAB);
        }
        CHECK(wait_scan(&s)); if (strcmp(s.code, codes[k])) printf("sent [%s] read [%s]\n", codes[k], s.code);
        CHECK(!strcmp(s.code, codes[k]));
        CHECK(keep_add(&s) == ++n && !strcmp(newest(), codes[k]));
    }
    CHECK(keep_seen("5000159407236") == 2);
    /* the biggest QR code there is */
    { static char huge[CODE_MAX]; for (int k = 0; k < 4296; k++) huge[k] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789"[k * 7 % 36];
      for (int k = 0; k < 4296; k++) { char c[2] = { huge[k], 0 }; type(c, 0); if (real) usleep(1500); }     /* a very fast scanner */
      tap(KEY_ENTER); CHECK(wait_scan(&s) && !strcmp(s.code, huge) && !s.torn); CHECK(keep_add(&s) == ++n); }
    /* thirty in a row, five a second */
    for (int k = 0; k < 30; k++) { char c[30]; snprintf(c, sizeof(c), "FAST%08d", k * 7919); type(c, 1); usleep(200000); }
    for (int k = 0; k < 30; k++) { char c[30]; snprintf(c, sizeof(c), "FAST%08d", k * 7919); CHECK(wait_scan(&s) && !strcmp(c, s.code)); CHECK(keep_add(&s) == ++n); }
    CHECK(!scan_next(&s));
    tap(KEY_ENTER); usleep(500000); CHECK(!scan_next(&s));   /* only an Enter isn't a scan */
    /* pulled out halfway, and back in */
    if (real) {
        ioctl(out, UI_DEV_DESTROY); usleep(1500000); scan_info(&i); CHECK(!strstr(i.name, "Pretend"));
        close(out); CHECK(plug()); sleep(3); type("BACK", 1); CHECK(wait_scan(&s) && !strcmp(s.code, "BACK")); puts("unplugged and back: fine");
    }
    scan_stop();
    /* the battery dies in the middle of a line */
    FILE *f = fopen("t-scans.txt", "a"); fputs("39\t2026-1", f); fclose(f);
    CHECK(keep_open("t-scans.txt", "t-wiped.txt") == n && !strncmp(newest(), "FAST", 4));
    for (int k = 0; k < 14; k++) CHECK(!strcmp(keep_get(k)->code, codes[k]));      /* lines, tabs and \ survived the file */
    strcpy(s.code, "after the battery"); CHECK(keep_add(&s) == n + 1); CHECK(keep_open("t-scans.txt", "t-wiped.txt") == n + 1 && !strcmp(newest(), "after the battery"));
    /* wiping: only that one goes, and its number isn't used again */
    CHECK(keep_star(4) && keep_get(4)->star);
    CHECK(keep_wipe(n) && keep_wipe(3) && keep_count() == n - 1);
    CHECK(keep_open("t-scans.txt", "t-wiped.txt") == n - 1 && !strcmp(keep_get(3)->code, codes[4]) && keep_get(3)->number == 5 && keep_get(3)->star);
    /* and back, to where it was */
    CHECK(keep_undo() == 3 && keep_get(3)->number == 4 && !strcmp(keep_get(3)->code, codes[3]));
    CHECK(keep_open("t-scans.txt", "t-wiped.txt") == n && keep_wipe(3));
    /* the power went while wiping: it's in both files, so it wasn't wiped */
    { FILE *w = fopen("t-wiped.txt", "a"); fputs("5\t2026-12-24\t-\tp5 s3 b7\n", w); fclose(w); }
    CHECK(keep_open("t-scans.txt", "t-wiped.txt") == n - 1 && keep_undo() == 3 && keep_get(3)->number == 4 && keep_wipe(3));
    CHECK(keep_add(&s) == n + 2);
    /* a card that can't be written says so */
    CHECK(keep_open("/nowhere/scans.txt", "/nowhere/w") == -1 && !keep_add(&s) && keep_error()[0]);
    /* names out of an answer */
    { char o[60]; CHECK(names_read("{\"product\":{\"brands\":\"X\",\"product_name\" : \"P\\u00e2t\xc3\xa9 \\\"Moss\\\" \xf0\x9f\x8c\xb1 1\\/2\"}}", "product_name", o, sizeof(o)) && !strcmp(o, "Pate \"Moss\" 1/2"));
      CHECK(!names_read("{\"product_name\":null}", "product_name", o, sizeof(o)) && names_read("{\"title\":\"abcdefghijklmnopqrstuvwxyz\"}", "title", o, 10) && strlen(o) < 10); }
    puts("ALL GOOD");
    return 0;
}
