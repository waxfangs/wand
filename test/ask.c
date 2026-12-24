/* asks the real lists about a few things: ./ask */
#include <stdio.h>
#include "../about.h"
#include "../names.h"
int main(void)
{
    static const char *const c[] = { "3017620422003", "5000159407236", "9780140328721", "049000028911", "0000000000000" };
    int found = 0;
    for (int i = 0; i < 5; i++) {
        char name[120] = "", note[60] = ""; About a; about(c[i], &a);
        int r = names_ask(c[i], a.look, name, sizeof(name), note, sizeof(note));
        printf("ASK %s: %d [%s] %s\n", c[i], r, name, note); found += r > 0;
    }
    printf("ASK found %d\n", found);
    return found < 2;
}
