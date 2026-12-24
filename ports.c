/* WAND - what's plugged in (see ports.h). Only reads, changes nothing. */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <dirent.h>
#include <unistd.h>
#include <fcntl.h>
#include "ports.h"
#include "scan.h"

static const char *root(void) { const char *r = getenv("WAND_ROOT"); return r ? r : ""; }

static int word(char *out, size_t size, const char *fmt, ...)
{
    char p[400], q[500];
    va_list a; va_start(a, fmt); vsnprintf(p, sizeof(p), fmt, a); va_end(a);
    snprintf(q, sizeof(q), "%s%s", root(), p);
    out[0] = 0;
    FILE *f = fopen(q, "r");
    if (!f) return 0;
    if (!fgets(out, (int)size, f)) out[0] = 0;
    fclose(f);
    out[strcspn(out, "\r\n")] = 0;
    return out[0] != 0;
}

static void line(Ports *p, int loud, const char *fmt, ...)
{
    if (p->n >= PORT_LINES) return;
    va_list a; va_start(a, fmt); vsnprintf(p->text[p->n], sizeof(p->text[0]), fmt, a); va_end(a);
    p->loud[p->n++] = loud;
}

static int cmp(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }
/* the names in a folder, in order. Returns how many */
static int names(const char *path, char **out, int max)
{
    char q[500]; snprintf(q, sizeof(q), "%s%s", root(), path);
    DIR *d = opendir(q);
    struct dirent *e;
    int n = 0;
    if (!d) return 0;
    while ((e = readdir(d)) && n < max) if (e->d_name[0] != '.') out[n++] = strdup(e->d_name);
    closedir(d);
    qsort(out, (size_t)n, sizeof(*out), cmp);
    return n;
}

static const char *kind(int cls, int proto)
{
    switch (cls) {
    case 3: return proto == 1 ? "keyboard" : proto == 2 ? "mouse" : "input";
    case 1: return "sound"; case 2: case 10: return "serial"; case 8: return "storage";
    case 9: return "hub"; case 14: return "camera"; case 0xff: return "own kind";
    }
    return "other";
}

void ports_look(Ports *p)
{
    char *e[80], a[80], b[80], v[12], d[12];
    memset(p, 0, sizeof(*p));
    line(p, 0, "ON THE USB PORT");
    int n = names("/sys/bus/usb/devices", e, 80);
    for (int i = 0; i < n; i++) {
        if (strchr(e[i], ':') || !strncmp(e[i], "usb", 3)) continue;       /* its parts, and the Brick's own end */
        if (p->n >= 7) { p->usb++; continue; }
        word(v, sizeof(v), "/sys/bus/usb/devices/%s/idVendor", e[i]);
        word(d, sizeof(d), "/sys/bus/usb/devices/%s/idProduct", e[i]);
        word(a, sizeof(a), "/sys/bus/usb/devices/%s/manufacturer", e[i]);
        word(b, sizeof(b), "/sys/bus/usb/devices/%s/product", e[i]);
        char what[60] = "";
        size_t l = strlen(e[i]);
        for (int k = 0; k < n; k++) {
            if (strncmp(e[k], e[i], l) || e[k][l] != ':') continue;
            char c[12], t[12], path[300], drv[300];
            word(c, sizeof(c), "/sys/bus/usb/devices/%s/bInterfaceClass", e[k]);
            word(t, sizeof(t), "/sys/bus/usb/devices/%s/bInterfaceProtocol", e[k]);
            snprintf(path, sizeof(path), "%s/sys/bus/usb/devices/%s/driver", root(), e[k]);
            ssize_t r = readlink(path, drv, sizeof(drv) - 1);
            size_t u = strlen(what);
            /* "no driver" is the thing to know: the Brick sees it but can't use it */
            snprintf(what + u, sizeof(what) - u, "%s%s%s", u ? ", " : "", kind((int)strtol(c, NULL, 16), (int)strtol(t, NULL, 16)), r > 0 ? "" : " NO DRIVER");
        }
        p->usb++;
        line(p, 1, "%s:%s %.24s%s%.20s", v, d, a[0] || b[0] ? a : "(no name)", a[0] && b[0] ? " " : "", b);
        line(p, 0, "  %s", what[0] ? what : "(nothing inside it)");
    }
    for (int i = 0; i < n; i++) free(e[i]);
    if (!p->usb) line(p, 1, "nothing at all");

    /* everything that can press keys, the Brick's own buttons too */
    line(p, 0, "THINGS WITH KEYS   (* can type)");
    n = names("/sys/class/input", e, 80);
    for (int i = 0; i < n; i++) {
        int id;
        if (sscanf(e[i], "event%d", &id) == 1 && word(a, sizeof(a), "/sys/class/input/%s/device/name", e[i])) {
            char q[200]; snprintf(q, sizeof(q), "%s/dev/input/%s", root(), e[i]);
            int fd = open(q, O_RDONLY | O_NONBLOCK | O_CLOEXEC), t = fd >= 0 && scan_types(fd);
            if (fd >= 0) close(fd);
            line(p, t, "%s %s %.50s", t ? "*" : " ", e[i], a);
        }
        free(e[i]);
    }
    /* a scanner can also be set to talk as a serial port */
    n = names("/sys/class/tty", e, 80);
    for (int i = 0; i < n; i++) { if (!strncmp(e[i], "ttyUSB", 6) || !strncmp(e[i], "ttyACM", 6)) line(p, 1, "serial port: %s", e[i]); free(e[i]); }
}
