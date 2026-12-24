/* WAND - what things are called. Only looked up when asked: one product or book number at a time goes to
 * Open Food Facts (and its sisters for cosmetics, pet food and everything else) or Open Library, nothing else is
 * sent. names.txt keeps the answers: code <tab> name, no name if the lists don't know it. */
#ifndef NAMES_H
#define NAMES_H
void names_open(const char *path);
const char *names_get(const char *code);         /* NULL: don't know */
int  names_missing(void);                        /* how many in the vault could be looked up */
int  names_find(void);                           /* starts, in the background. Returns how many it will ask for */
int  names_find_one(const char *code);           /* just this one, even if the lists didn't know it before. 0: can't now */
void names_stop(void);
typedef struct { int busy, done, total, found; char note[60]; } NamesInfo;
int  names_tick(NamesInfo *i);                   /* from the main loop. 1: a new name came in */
/* the parts tests can reach */
int  names_read(const char *json, const char *key, char *o, int size);
int  names_ask(const char *code, int look, char *name, int size, char *note, int nsize);     /* 1 found, 0 not known, -1 no luck */
#endif
