/* prints the widths of a code's stripes, for test/stripes.py */
#include <stdio.h>
#include "../about.h"
int main(int c, char **v) { for (int i = 1; i < c; i++) { unsigned char w[220]; int m, n = stripes(v[i], w, 220, &m); for (int k = 0; k < n; k++) putchar('0' + w[k]); putchar('\n'); } return 0; }
