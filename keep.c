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

#define NLAST 8
static char file[300], why[100];
static char last[NLAST][CODE_MAX];
static int count, nlast;

static void remember(const char *code)
{
    memmove(last[1], last[0], sizeof(last) - sizeof(last[0]));
    snprintf(last[0], CODE_MAX, "%s", code);
    if (nlast < NLAST) nlast++;
}

int keep_open(const char *path)
{
    snprintf(file, sizeof(file), "%s", path);
    count = nlast = 0; why[0] = 0;
    int fd = open(file, O_RDWR | O_CREAT | O_CLOEXEC, 0644);
    if (fd < 0) { snprintf(why, sizeof(why), "%s", strerror(errno)); nlog("%s: %s", file, why); return -1; }
    /* the power went in the middle of a line? Close that line, so the next one starts clean */
    off_t end = lseek(fd, 0, SEEK_END);
    char c = '\n';
    if (end > 0 && pread(fd, &c, 1, end - 1) == 1 && c != '\n') { if (pwrite(fd, "\n", 1, end) != 1) nlog("couldn't mend the last line"); fsync(fd); }
    close(fd);
    /* the new file's name has to reach the card too */
    char d[300]; snprintf(d, sizeof(d), "%s", file);
    char *s = strrchr(d, '/'); if (s) *s = 0; else strcpy(d, ".");
    if ((fd = open(d, O_RDONLY | O_DIRECTORY | O_CLOEXEC)) >= 0) { fsync(fd); close(fd); }
    FILE *f = fopen(file, "r");
    char l[600];
    while (f && fgets(l, sizeof(l), f)) {
        int n, at = 0;
        if (sscanf(l, "%d\t%*d\t%*f\t%*[^\t]\t%n", &n, &at) < 1 || !at || !l[at]) continue;
        l[strcspn(l, "\r\n")] = 0;
        if (!l[at]) continue;
        if (n > count) count = n;
        remember(l + at);
    }
    if (f) fclose(f);
    return count;
}

int keep_add(const Scan *s)
{
    char l[600], date[40];
    time_t t = (time_t)s->when;
    struct tm tm;
    localtime_r(&t, &tm);
    strftime(date, sizeof(date), "%Y-%m-%d %H:%M:%S", &tm);
    int n = snprintf(l, sizeof(l), "%d\t%lld\t%.2f\t%s\t%s\n", count + 1, s->when, s->up, date, s->code);
    int fd = open(file, O_WRONLY | O_APPEND | O_CREAT | O_CLOEXEC, 0644), ok = 0;
    if (fd >= 0) {
        off_t was = lseek(fd, 0, SEEK_END);
        ok = write(fd, l, (size_t)n) == n && fsync(fd) == 0;
        if (!ok) { snprintf(why, sizeof(why), "%s", errno ? strerror(errno) : "card full"); if (ftruncate(fd, was)) nlog("couldn't take the half line back"); }
        close(fd);
    } else snprintf(why, sizeof(why), "%s", strerror(errno));
    if (!ok) { nlog("NOT saved (%s): %s", why, s->code); return 0; }
    why[0] = 0;
    remember(s->code);
    return ++count;
}

const char *keep_error(void) { return why; }
int keep_last(int back, char *code, int size) { if (back < 0 || back >= nlast) return 0; snprintf(code, (size_t)size, "%s", last[back]); return 1; }
