/* WAND - saving (see keep.h) */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <time.h>
#include "keep.h"
#include "log.h"

static char file[300], bin[300], why[100];
static Kept *all;
static int count, room, top;             /* top: the highest number ever given out */

static void sorry(void) { snprintf(why, sizeof(why), "%s", errno ? strerror(errno) : "card full"); }

static char *plain(const char *s)                /* \n and friends back into what they were */
{
    char *o = malloc(strlen(s) + 1), *p = o;
    if (!o) return NULL;
    for (; *s; s++) {
        if (*s == '\\' && s[1] && strchr("nt\\", s[1])) { s++; *p++ = *s == 'n' ? '\n' : *s == 't' ? '\t' : '\\'; }
        else *p++ = *s;
    }
    *p = 0;
    return o;
}
static int line_of(char *l, size_t size, const Kept *k)
{
    int n = snprintf(l, size, "%d\t%lld\t%.2f\t%s\t", k->number, k->when, k->up, k->date);
    for (const char *s = k->code; *s && n < (int)size - 4; s++) {
        if (*s == '\n' || *s == '\t' || *s == '\\') { l[n++] = '\\'; l[n++] = *s == '\n' ? 'n' : *s == '\t' ? 't' : '\\'; }
        else l[n++] = *s;
    }
    l[n++] = '\n'; l[n] = 0;
    return n;
}
static int put(const Kept *k)
{
    if (count == room) { int r = room ? room * 2 : 256; Kept *a = realloc(all, (size_t)r * sizeof(*a)); if (!a) return 0; all = a; room = r; }
    all[count++] = *k;
    return 1;
}
static void settle_folder(void)                  /* a new name has to reach the card too */
{
    char d[300]; snprintf(d, sizeof(d), "%s", file);
    char *s = strrchr(d, '/'); if (s) *s = 0; else strcpy(d, ".");
    int fd = open(d, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (fd >= 0) { fsync(fd); close(fd); }
}
/* the power went in the middle of a line? Close that line, so the next one starts clean */
static int mend(const char *path)
{
    int fd = open(path, O_RDWR | O_CREAT | O_CLOEXEC, 0644);
    if (fd < 0) { sorry(); nlog("%s: %s", path, why); return 0; }
    off_t end = lseek(fd, 0, SEEK_END);
    char c = '\n';
    if (end > 0 && pread(fd, &c, 1, end - 1) == 1 && c != '\n') { if (pwrite(fd, "\n", 1, end) != 1) nlog("couldn't mend the last line"); fsync(fd); }
    close(fd);
    return 1;
}
static void read_all(const char *path, int keep)
{
    FILE *f = fopen(path, "r");
    char *l = NULL; size_t size = 0;
    while (f && getline(&l, &size, f) > 0) {
        Kept k; int at = 0;
        memset(&k, 0, sizeof(k));
        l[strcspn(l, "\r\n")] = 0;
        if (sscanf(l, "%d\t%lld\t%lf\t%19[^\t]\t%n", &k.number, &k.when, &k.up, k.date, &at) < 4 || !at || !l[at]) continue;
        if (k.number > top) top = k.number;
        if (keep && (k.code = plain(l + at)) && !put(&k)) free(k.code);
    }
    free(l);
    if (f) fclose(f);
}

int keep_open(const char *path, const char *wiped)
{
    for (int i = 0; i < count; i++) free(all[i].code);
    count = top = 0; why[0] = 0;
    snprintf(file, sizeof(file), "%s", path); snprintf(bin, sizeof(bin), "%s", wiped);
    errno = 0;
    int ok = mend(file);
    read_all(file, 1);
    if (access(bin, F_OK) == 0) { mend(bin); read_all(bin, 0); }
    settle_folder();
    return ok ? count : -1;
}

/* adds a line to the end of a file. All of it is on the card, or none of it is in the file */
static int append(const char *path, const char *l, int n)
{
    errno = 0;
    int fd = open(path, O_WRONLY | O_APPEND | O_CREAT | O_CLOEXEC, 0644), ok;
    if (fd < 0) { sorry(); return 0; }
    off_t was = lseek(fd, 0, SEEK_END);
    ok = write(fd, l, (size_t)n) == n && fsync(fd) == 0;
    if (!ok) { sorry(); if (ftruncate(fd, was)) nlog("couldn't take the half line back"); }
    close(fd);
    return ok;
}

static char buf[2 * CODE_MAX + 200];
int keep_add(const Scan *s)
{
    Kept k;
    time_t t = (time_t)s->when;
    struct tm tm;
    memset(&k, 0, sizeof(k));
    localtime_r(&t, &tm);
    strftime(k.date, sizeof(k.date), "%Y-%m-%d %H:%M:%S", &tm);
    k.number = top + 1; k.when = s->when; k.up = s->up; k.code = strdup(s->code);
    if (!k.code || !append(file, buf, line_of(buf, sizeof(buf), &k))) { nlog("NOT saved (%s): %s", why, s->code); free(k.code); return 0; }
    why[0] = 0;
    if (!put(&k)) free(k.code);
    return ++top;
}

int keep_count(void) { return count; }
const Kept *keep_get(int i) { return i >= 0 && i < count ? &all[i] : NULL; }
int keep_seen(const char *code) { int n = 0; for (int i = 0; i < count; i++) n += !strcmp(all[i].code, code); return n; }
const char *keep_error(void) { return why; }

/* first it's in wiped.txt, then the rest is written next to scans.txt and takes its place in one go:
 * whenever the power goes, nothing is lost */
int keep_wipe(int i)
{
    if (i < 0 || i >= count) return 0;
    if (!append(bin, buf, line_of(buf, sizeof(buf), &all[i]))) return 0;
    char tmp[320]; snprintf(tmp, sizeof(tmp), "%s.new", file);
    errno = 0;
    FILE *f = fopen(tmp, "w");
    int ok = f != NULL;
    for (int k = 0; k < count && ok; k++) if (k != i) { int n = line_of(buf, sizeof(buf), &all[k]); ok = fwrite(buf, 1, (size_t)n, f) == (size_t)n; }
    if (f) { ok = ok && fflush(f) == 0 && fsync(fileno(f)) == 0; ok = fclose(f) == 0 && ok; }
    ok = ok && rename(tmp, file) == 0;
    if (!ok) { sorry(); unlink(tmp); return 0; }
    settle_folder();
    free(all[i].code);
    memmove(all + i, all + i + 1, (size_t)(--count - i) * sizeof(*all));
    return 1;
}
