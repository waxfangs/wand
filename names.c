/* WAND - what things are called (see names.h) */
#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>
#include "about.h"
#include "keep.h"
#include "log.h"
#include "names.h"
#include "net.h"

#define NAME_MAX_ 120
#define EVERY 4500                       /* ms between questions: they ask for at most 15 a minute */
typedef struct { char code[16], name[NAME_MAX_]; } Name;
static Name *all;
static int count, room;
static char file[300];

/* the worker's own list, and what it hands back */
typedef struct { char code[16]; int look; } Ask;
static Ask *asks;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static NamesInfo info;
static Name got;
static int have_got;
static volatile int stop;

static Name *entry(const char *code) { for (int i = 0; i < count; i++) if (!strcmp(all[i].code, code)) return &all[i]; return NULL; }
const char *names_get(const char *code) { Name *n = entry(code); return n && n->name[0] ? n->name : NULL; }

static void learn(const char *code, const char *name)
{
    Name *n = entry(code);
    if (!n) {
        if (count == room) { int r = room ? room * 2 : 128; Name *a = realloc(all, (size_t)r * sizeof(*a)); if (!a) return; all = a; room = r; }
        n = &all[count++];
        snprintf(n->code, sizeof(n->code), "%s", code);
    }
    snprintf(n->name, sizeof(n->name), "%s", name);
}
void names_open(const char *path)
{
    char l[300];
    count = 0;
    snprintf(file, sizeof(file), "%s", path);
    FILE *f = fopen(file, "r");
    while (f && fgets(l, sizeof(l), f)) {
        l[strcspn(l, "\r\n")] = 0;
        char *t = strchr(l, '\t');
        if (!t || t == l || t - l > 15) continue;
        *t = 0;
        learn(l, t + 1);
    }
    if (f) fclose(f);
}

/* ---------- reading the answer ---------- */

/* "key":"value" out of a piece of json, in plain letters: accents go, anything else unknown becomes nothing */
int names_read(const char *json, const char *key, char *o, int size)
{
    char k[60];
    int n = 0;
    o[0] = 0;
    snprintf(k, sizeof(k), "\"%s\"", key);
    const char *s = json;
    for (;;) {
        s = strstr(s, k);
        if (!s) return 0;
        s += strlen(k); s += strspn(s, " \n\t");
        if (*s != ':') continue;
        s++; s += strspn(s, " \n\t");
        if (*s == '"') break;
    }
    static const char *const PLAIN = "AAAAAA?CEEEEIIIIDNOOOOOxOUUUUYTsaaaaaa?ceeeeiiiidnooooo/ouuuuyty";    /* U+00C0 to U+00FF */
    for (s++; *s && *s != '"' && n < size - 3; ) {
        unsigned u = (unsigned char)*s++;
        if (u == '\\') {
            char e = *s ? *s++ : 0;
            if (e == 'u') { char h[5] = { 0 }; for (int i = 0; i < 4 && *s && *s != '"'; i++) h[i] = *s++; u = (unsigned)strtoul(h, NULL, 16); }
            else u = e == 'n' || e == 't' || e == 'r' ? ' ' : (unsigned char)e;
        } else if (u >= 0xc0) {
            int more = u >= 0xf0 ? 3 : u >= 0xe0 ? 2 : 1;
            u &= 0x3fu >> more;
            while (more-- && (*s & 0xc0) == 0x80) u = u << 6 | (*s++ & 0x3f);
        }
        if (u == 0xc6 || u == 0xe6) { o[n++] = u == 0xc6 ? 'A' : 'a'; o[n++] = 'e'; continue; }
        if (u == 0x152 || u == 0x153) { o[n++] = u == 0x152 ? 'O' : 'o'; o[n++] = 'e'; continue; }
        if (u >= 0xc0 && u <= 0xff) u = (unsigned char)PLAIN[u - 0xc0];
        else if (u == 0x2018 || u == 0x2019) u = '\'';
        else if (u == 0x201c || u == 0x201d) u = '"';
        else if (u == 0x2013 || u == 0x2014) u = '-';
        else if (u == 0xa0) u = ' ';
        if (u < 32 || u > 126 || (u == ' ' && (!n || o[n - 1] == ' '))) continue;
        o[n++] = (char)u;
    }
    while (n && o[n - 1] == ' ') n--;
    o[n] = 0;
    return n > 0;
}

static int ours(const char *host)                /* only ever follow them to one another */
{
    static const char *const OK[] = { "openfoodfacts.org", "openbeautyfacts.org", "openpetfoodfacts.org", "openproductsfacts.org", "openlibrary.org" };
    size_t h = strlen(host);
    for (int i = 0; i < 5; i++) { size_t k = strlen(OK[i]); if (h >= k && !strcasecmp(host + h - k, OK[i]) && (h == k || host[h - k - 1] == '.')) return 1; }
    return 0;
}

int names_ask(const char *code, int look, char *name, int size, char *note, int nsize)
{
    static char body[60000];
    char host[100], path[600], moved[600], a[NAME_MAX_], b[NAME_MAX_];
    int status = 0;
    if (look == LOOK_BOOK) { strcpy(host, "openlibrary.org"); snprintf(path, sizeof(path), "/api/books?bibkeys=ISBN:%s&format=json&jscmd=data", code); }
    else { strcpy(host, "world.openfoodfacts.org"); snprintf(path, sizeof(path), "/api/v3/product/%s?product_type=all&fields=product_name,product_name_en,brands", code); }
    name[0] = 0;
    for (int hop = 0; hop < 4; hop++) {
        if (!net_get(host, path, body, sizeof(body), &status, moved, sizeof(moved), note, nsize)) return -1;
        if (status < 300 || status > 399 || !moved[0]) break;
        if (moved[0] == '/') snprintf(path, sizeof(path), "%s", moved);
        else {
            char *h = strstr(moved, "://"), *p;
            if (!h || strncasecmp(moved, "https", 5) || !(p = strchr(h + 3, '/')) || p - h - 3 >= (int)sizeof(host)) return 0;
            snprintf(host, sizeof(host), "%.*s", (int)(p - h - 3), h + 3);
            snprintf(path, sizeof(path), "%s", p);
            if (!ours(host)) return 0;
        }
    }
    if (status == 429 || status == 403 || status >= 500) { snprintf(note, (size_t)nsize, status == 429 ? "the list asks for a break" : "the list is busy (%d)", status); return -1; }
    if (status != 200) return 0;
    if (look == LOOK_BOOK) {
        if (!names_read(body, "title", a, sizeof(a))) return 0;
        char *who = strstr(body, "\"authors\"");
        if (who && names_read(who, "name", b, sizeof(b))) snprintf(name, (size_t)size, "%.70s, %.40s", a, b); else snprintf(name, (size_t)size, "%s", a);
        return 1;
    }
    if (!names_read(body, "product_name_en", a, sizeof(a)) && !names_read(body, "product_name", a, sizeof(a))) a[0] = 0;
    if (names_read(body, "brands", b, sizeof(b))) b[strcspn(b, ",")] = 0;
    if (a[0] && b[0] && !strcasestr(a, b)) snprintf(name, (size_t)size, "%.40s %.70s", b, a); else snprintf(name, (size_t)size, "%s", a[0] ? a : b);
    return name[0] != 0;
}

/* ---------- asking, in the background ---------- */

static void *work(void *x)
{
    int total = (int)(long)x, trouble = 0;
    for (int i = 0; i < total && !stop; i++) {
        char name[NAME_MAX_], note[60] = "";
        int r = names_ask(asks[i].code, asks[i].look, name, sizeof(name), note, sizeof(note));
        while (have_got && !stop) usleep(20000);
        pthread_mutex_lock(&lock);
        if (r >= 0) { snprintf(got.code, sizeof(got.code), "%s", asks[i].code); snprintf(got.name, sizeof(got.name), "%s", name); have_got = 1; trouble = 0; info.done++; if (r) info.found++; }
        else { snprintf(info.note, sizeof(info.note), "%s", note); trouble++; }
        pthread_mutex_unlock(&lock);
        if (trouble >= 2 || (trouble && total == 1)) break;                 /* no internet: no use in going on */
        if (r < 0) i--;
        for (int t = 0; t < EVERY && !stop && i + 1 < total; t += 50) usleep(50000);
    }
    pthread_mutex_lock(&lock);
    info.busy = 0;
    if (!trouble) info.note[0] = 0;
    pthread_mutex_unlock(&lock);
    return NULL;
}

/* again: the ones the lists didn't know last time too */
static int collect(int again, Ask *o)
{
    int n = 0;
    for (int i = 0; i < keep_count(); i++) {
        About a;
        const char *code = keep_get(i)->code;
        about(code, &a);
        if (!a.look) continue;
        Name *k = entry(code);
        if (k && (k->name[0] || !again)) continue;
        int twice = 0;
        for (int j = 0; j < i && !twice; j++) twice = !strcmp(keep_get(j)->code, code);
        if (twice) continue;
        if (o) { snprintf(o[n].code, sizeof(o[n].code), "%s", code); o[n].look = a.look; }
        n++;
    }
    return n;
}
int names_missing(void) { return collect(1, NULL); }
static int go(int n)
{
    pthread_t t;
    memset(&info, 0, sizeof(info));
    info.total = n; info.busy = 1; stop = 0;
    if (pthread_create(&t, NULL, work, (void *)(long)n)) { info.busy = 0; return 0; }
    pthread_detach(t);
    return n;
}
int names_find_one(const char *code)
{
    About a; about(code, &a);
    if (info.busy || !a.look) return 0;
    free(asks);
    if (!(asks = calloc(1, sizeof(*asks)))) return 0;
    snprintf(asks[0].code, sizeof(asks[0].code), "%s", code); asks[0].look = a.look;
    return go(1);
}
int names_find(void)
{
    if (info.busy) return info.total;
    int again = collect(0, NULL) == 0, n = collect(again, NULL);
    if (!n) return 0;
    free(asks);
    if (!(asks = calloc((size_t)n, sizeof(*asks)))) return 0;
    collect(again, asks);
    return go(n);
}
void names_stop(void) { stop = 1; }

int names_tick(NamesInfo *i)
{
    int r = 0;
    pthread_mutex_lock(&lock);
    if (have_got) {
        learn(got.code, got.name);
        FILE *f = fopen(file, "a");              /* the last line for a code counts */
        if (f) { fprintf(f, "%s\t%s\n", got.code, got.name); fflush(f); fsync(fileno(f)); fclose(f); }
        have_got = 0; r = 1;
    }
    *i = info;
    pthread_mutex_unlock(&lock);
    return r;
}
