/* WAND - what things are called (see names.h) */
#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <unistd.h>
#include "about.h"
#include "keep.h"
#include "log.h"
#include "names.h"
#include "net.h"

#define NAME_MAX_ 120
typedef struct { char code[16]; Found f; } Name;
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
const char *names_get(const char *code) { Name *n = entry(code); return n && n->f.name[0] ? n->f.name : NULL; }
const char *names_from(const char *code) { Name *n = entry(code); return n ? n->f.from : ""; }
void names_about(const char *code, About *a)
{
    about(code, a);
    Name *n = a->look ? entry(code) : NULL;
    if (!n || !n->f.name[0]) return;
    if (!strcmp(n->f.from, "MusicBrainz")) { a->sort = K_MUSIC; strcpy(a->kind, "MUSIC"); }
    if (n->f.more[0]) snprintf(a->more, sizeof(a->more), "%s", n->f.more);
}

static void learn(const char *code, const Found *f)
{
    Name *n = entry(code);
    if (!n) {
        if (count == room) { int r = room ? room * 2 : 128; Name *a = realloc(all, (size_t)r * sizeof(*a)); if (!a) return; all = a; room = r; }
        n = &all[count++];
        snprintf(n->code, sizeof(n->code), "%s", code);
    }
    n->f = *f;
}
void names_open(const char *path)
{
    char l[400];
    count = 0;
    snprintf(file, sizeof(file), "%s", path);
    FILE *f = fopen(file, "r");
    while (f && fgets(l, sizeof(l), f)) {
        l[strcspn(l, "\r\n")] = 0;
        char *t = strchr(l, '\t');
        if (!t || t == l || t - l > 15) continue;
        *t = 0;
        Found n; memset(&n, 0, sizeof(n));
        char *from = strchr(t + 1, '\t'), *more = from ? strchr(from + 1, '\t') : NULL;
        if (from) *from = 0;
        if (more) *more = 0;
        snprintf(n.name, sizeof(n.name), "%s", t + 1);
        if (from) snprintf(n.from, sizeof(n.from), "%s", from + 1);
        if (more) snprintf(n.more, sizeof(n.more), "%s", more + 1);
        learn(l, &n);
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
    static const char *const OK[] = { "musicbrainz.org", "api.upcitemdb.com", "api.fda.gov", "openfoodfacts.org", "openbeautyfacts.org", "openpetfoodfacts.org", "openproductsfacts.org", "openlibrary.org" };
    size_t h = strlen(host);
    for (int i = 0; i < 8; i++) { size_t k = strlen(OK[i]); if (h >= k && !strcasecmp(host + h - k, OK[i]) && (h == k || host[h - k - 1] == '.')) return 1; }
    return 0;
}

/* each list has its own manners: how long to leave it alone between questions, in ms */
static const struct { const char *name; int every; } LIST[LISTS] = {
    { "Open Food Facts", 4200 }, { "MusicBrainz", 1300 }, { "Open Library", 1200 }, { "openFDA", 1200 }, { "UPCitemdb", 10500 } };
static double asked[LISTS];
static int full[LISTS];                          /* it said no more for now */
static double ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e3 + t.tv_nsec * 1e-6; }

static void add(char *o, int size, const char *s)        /* a, b, c */
{
    int n = (int)strlen(o);
    if (s[0]) snprintf(o + n, (size_t)(size - n), "%s%s", n ? ", " : "", s);
}

int names_ask(const char *code, int list, Found *f, char *note, int nsize)
{
    static char body[60000];
    char host[100], path[600], moved[600], a[120], b[120], c[60];
    int status = 0, n = (int)strlen(code);
    const char *p, *twelve = n == 13 && code[0] == '0' ? code + 1 : code;       /* the American way of writing it */
    memset(f, 0, sizeof(*f));
    switch (list) {
    case L_FOOD: strcpy(host, "world.openfoodfacts.org"); snprintf(path, sizeof(path), "/api/v3/product/%s?product_type=all&fields=product_name,product_name_en,brands,quantity,categories", code); break;
    case L_MUSIC: strcpy(host, "musicbrainz.org"); snprintf(path, sizeof(path), "/ws/2/release/?query=barcode:%s%%20OR%%20barcode:0%s&fmt=json&limit=1", twelve, twelve); break;
    case L_BOOKS: strcpy(host, "openlibrary.org"); snprintf(path, sizeof(path), "/api/books?bibkeys=ISBN:%s&format=json&jscmd=data", code); break;
    case L_DRUGS: strcpy(host, "api.fda.gov"); snprintf(path, sizeof(path), "/drug/label.json?search=openfda.upc:%%22%s%s%%22&limit=1", n == 12 ? "0" : "", code); break;
    default: strcpy(host, "api.upcitemdb.com"); snprintf(path, sizeof(path), "/prod/trial/lookup?upc=%s", code); break;
    }
    while (!stop && asked[list] > 0 && ms() - asked[list] < LIST[list].every) usleep(50000);
    int tries = 0;
    for (int hop = 0; hop < 4; hop++) {
        int ok = net_get(host, path, body, sizeof(body), &status, moved, sizeof(moved), note, nsize);
        asked[list] = ms();
        if (!ok) return strstr(note, "no internet") ? -2 : -1;
        if (status == 503 && tries++ < 3) { for (int t = 0; t < 30 * tries && !stop; t++) usleep(100000); hop--; continue; }       /* busy: a breath, and once more */
        if (status < 300 || status > 399 || !moved[0]) break;
        if (moved[0] == '/') snprintf(path, sizeof(path), "%s", moved);
        else {
            char *h = strstr(moved, "://"), *q;
            if (!h || strncasecmp(moved, "https", 5) || !(q = strchr(h + 3, '/')) || q - h - 3 >= (int)sizeof(host)) return 0;
            snprintf(host, sizeof(host), "%.*s", (int)(q - h - 3), h + 3);
            snprintf(path, sizeof(path), "%s", q);
            if (!ours(host)) return 0;
        }
    }
    if (status == 429 || status == 403 || status >= 500) { full[list] = status == 429 || status == 403; snprintf(note, (size_t)nsize, "%s is %s (%d)", LIST[list].name, full[list] ? "full for now" : "busy", status); return -1; }
    if (status != 200) return 0;
    snprintf(f->from, sizeof(f->from), "%s", LIST[list].name);
    int year = 0;
    switch (list) {
    case L_FOOD:
        if (!names_read(body, "product_name_en", a, sizeof(a)) && !names_read(body, "product_name", a, sizeof(a))) a[0] = 0;
        if (names_read(body, "brands", b, sizeof(b))) b[strcspn(b, ",")] = 0;
        if (a[0] && b[0] && !strcasestr(a, b)) snprintf(f->name, sizeof(f->name), "%.40s %.70s", b, a); else snprintf(f->name, sizeof(f->name), "%s", a[0] ? a : b);
        { static char cat[2000]; if (names_read(body, "categories", cat, sizeof(cat))) { char *l = strrchr(cat, ','); l = l ? l + 1 : cat; l += strspn(l, " "); if (!(l[0] && l[1] && l[2] == ':')) { snprintf(b, sizeof(b), "%.38s", l); if (!strchr(b, ' ')) for (char *q = b; *q; q++) if (*q == '-') *q = ' '; if (b[0] >= 'a' && b[0] <= 'z') b[0] -= 32; add(f->more, sizeof(f->more), b); } } }
        if (names_read(body, "quantity", b, 20)) { size_t q = strlen(b); if (q > 2 && !strcmp(b + q - 2, " e")) b[q - 2] = 0; add(f->more, sizeof(f->more), b); }
        break;
    case L_MUSIC:
        if (!(p = strstr(body, "\"releases\"")) || !names_read(p, "title", a, sizeof(a))) return 0;
        { const char *w = strstr(p, "\"artist-credit\""); if (w && names_read(w, "name", b, sizeof(b))) snprintf(f->name, sizeof(f->name), "%.60s, %.50s", a, b); else snprintf(f->name, sizeof(f->name), "%s", a); }
        if (names_read(p, "date", c, sizeof(c)) && (year = atoi(c)) > 1000) { snprintf(b, sizeof(b), "%d", year); add(f->more, sizeof(f->more), b); }
        if (names_read(p, "format", b, 24)) add(f->more, sizeof(f->more), b);
        if ((p = strstr(p, "\"label\"")) && names_read(p, "name", b, 34)) add(f->more, sizeof(f->more), b);
        break;
    case L_BOOKS:
        if (!names_read(body, "title", a, sizeof(a))) return 0;
        if ((p = strstr(body, "\"authors\"")) && names_read(p, "name", b, sizeof(b))) snprintf(f->name, sizeof(f->name), "%.70s, %.40s", a, b); else snprintf(f->name, sizeof(f->name), "%s", a);
        if (names_read(body, "publish_date", b, 24)) add(f->more, sizeof(f->more), b);
        if ((p = strstr(body, "\"publishers\"")) && names_read(p, "name", b, 34)) add(f->more, sizeof(f->more), b);
        break;
    case L_DRUGS:
        if (!(p = strstr(body, "\"brand_name\"")) || !(p = strchr(p, '['))) return 0;
        snprintf(b, sizeof(b), "{\"x\":%.100s", p + 1 + strspn(p + 1, " \n"));
        names_read(b, "x", f->name, sizeof(f->name));
        if ((p = strstr(body, "\"generic_name\"")) && (p = strchr(p, '['))) { snprintf(b, sizeof(b), "{\"x\":%.100s", p + 1 + strspn(p + 1, " \n")); if (names_read(b, "x", a, 50)) add(f->more, sizeof(f->more), a); }
        break;
    default:
        if (!(p = strstr(body, "\"items\"")) || !names_read(p, "title", f->name, sizeof(f->name))) return 0;
        if (names_read(p, "category", a, sizeof(a))) { char *l = strrchr(a, '>'); l = l ? l + 1 : a; l += strspn(l, " "); snprintf(b, sizeof(b), "%.40s", l); add(f->more, sizeof(f->more), b); }
    }
    return f->name[0] != 0;
}

int names_ask_all(const char *code, int look, Found *f, char *note, int nsize)
{
    int order[4], n = 0, missed = 0;
    const char *t = strlen(code) == 13 && code[0] == '0' ? code + 1 : code;
    if (look == LOOK_BOOK) order[n++] = L_BOOKS;
    else { if (strlen(t) == 12 && t[0] == '3') order[n++] = L_DRUGS; order[n++] = L_FOOD; if (strlen(code) > 8) order[n++] = L_MUSIC; }
    order[n++] = L_GOODS;                        /* the one with the fewest questions a day comes last */
    for (int i = 0; i < n && !stop; i++) {
        if (full[order[i]]) { missed = 1; continue; }
        int r = names_ask(code, order[i], f, note, nsize);
        if (r == 1 || r == -2) return r;
        if (r < 0) missed = 1;
    }
    memset(f, 0, sizeof(*f));
    strcpy(f->from, "nobody");
    return missed || stop ? -1 : 0;
}

/* ---------- asking, in the background ---------- */

static void *work(void *x)
{
    int total = (int)(long)x;
    memset(full, 0, sizeof(full));
    for (int i = 0; i < total && !stop; i++) {
        Found f; char note[60] = "";
        int r = names_ask_all(asks[i].code, asks[i].look, &f, note, sizeof(note));
        while (have_got && !stop) usleep(20000);
        pthread_mutex_lock(&lock);
        if (r >= 0) { snprintf(got.code, sizeof(got.code), "%s", asks[i].code); got.f = f; have_got = 1; }
        if (r != -2) { info.done++; info.found += r == 1; }
        snprintf(info.note, sizeof(info.note), "%s", r < 0 ? note : "");
        pthread_mutex_unlock(&lock);
        if (r == -2) break;                      /* no internet: no use in going on */
    }
    pthread_mutex_lock(&lock);
    info.busy = 0;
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
        if (k && (k->f.name[0] || (k->f.from[0] && !again))) continue;       /* unknown to an older version, with fewer lists: ask */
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
        learn(got.code, &got.f);
        FILE *f = fopen(file, "a");              /* the last line for a code counts */
        if (f) { fprintf(f, "%s\t%s\t%s\t%s\n", got.code, got.f.name, got.f.from, got.f.more); fflush(f); fsync(fileno(f)); fclose(f); }
        have_got = 0; r = 1;
    }
    *i = info;
    pthread_mutex_unlock(&lock);
    return r;
}
