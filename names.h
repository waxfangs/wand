/* WAND - what things are called. Only looked up when asked, only a product or book number is sent, to these free lists:
 *   Open Food Facts and its sisters (cosmetics, pet food, everything else), MusicBrainz (records, CDs, tapes),
 *   Open Library (books), openFDA (US medicine), UPCitemdb (shop goods; 100 a day)
 * names.txt keeps the answers: code <tab> name <tab> list <tab> details. No name, but a list: nobody knew it. */
#ifndef NAMES_H
#define NAMES_H
#include "about.h"
void names_open(const char *path);
const char *names_get(const char *code);         /* NULL: don't know */
const char *names_from(const char *code);        /* which list said so, "" if it isn't known (a name from an older version: ask again, for the details) */
void names_about(const char *code, About *a);       /* about(), and what the lists added: details, and that it's music */
int  names_missing(void);                        /* how many in the vault could be looked up */
int  names_find(void);                           /* starts, in the background. Returns how many it will ask for */
int  names_find_one(const char *code);           /* just this one, even if the lists didn't know it before. 0: can't now */
void names_stop(void);
typedef struct { int busy, done, total, found; char note[60]; } NamesInfo;
int  names_tick(NamesInfo *i);                   /* from the main loop. 1: a new name came in */
/* the parts tests can reach */
int  names_read(const char *json, const char *key, char *o, int size);
typedef struct { char name[120], more[64], from[20]; } Found;
enum { L_FOOD, L_MUSIC, L_BOOKS, L_DRUGS, L_GOODS, LISTS };
int  names_ask(const char *code, int list, Found *f, char *note, int nsize);     /* one list. 1 found, 0 not known, -1 it can't say now, -2 no internet */
int  names_ask_all(const char *code, int look, Found *f, char *note, int nsize);  /* one after another. As above; -1: not found, but not everyone could be asked */
#endif
