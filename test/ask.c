/* asks the real lists, each by itself: ./ask */
#include <stdio.h>
#include "../about.h"
#include "../names.h"
int main(void)
{
    static const struct { int list; const char *code; } c[] = { { L_FOOD, "5000159407236" }, { L_FOOD, "3017620422003" }, { L_MUSIC, "602537479870" }, { L_MUSIC, "5000159407236" }, { L_BOOKS, "9780140328721" },
        { L_DRUGS, "300450449108" }, { L_GOODS, "012993441012" }, { L_GOODS, "5000159407243" } };
    int found = 0;
    for (int i = 0; i < 8; i++) {
        Found f; char note[60] = "";
        int r = names_ask(c[i].code, c[i].list, &f, note, sizeof(note));
        printf("ASK list %d, %s: %d [%s] [%s] [%s] %s\n", c[i].list, c[i].code, r, f.name, f.more, f.from, note); found += r > 0;
    }
    printf("ASK found %d\n", found);
    return found < 4;
}
