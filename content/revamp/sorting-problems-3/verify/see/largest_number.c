#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define MAXN 100
#define DIG 12                  /* an int has at most 10 digits */

/* Puts a before b when the joined text ab is larger than ba. */
static int cmp_join(const void *x, const void *y)
{
    const char *a = (const char *)x;
    const char *b = (const char *)y;
    char ab[2 * DIG], ba[2 * DIG];
    strcpy(ab, a);
    strcat(ab, b);
    strcpy(ba, b);
    strcat(ba, a);
    return strcmp(ba, ab);
}

/* Writes into out the largest number that the n values of a
   can form when they are written one after another. */
void largest_number(const int a[], int n, char out[])
{
    static char s[MAXN][DIG];
    int i;
    for (i = 0; i < n; i++)
        sprintf(s[i], "%d", a[i]);
    qsort(s, n, DIG, cmp_join);
    out[0] = 0;
    for (i = 0; i < n; i++)
        strcat(out, s[i]);
    if (out[0] == '0')      /* all zeros: one 0 */
        strcpy(out, "0");
}

int main(void)
{
    int a[] = {8, 89, 82, 5, 50};
    char out[MAXN * DIG];
    largest_number(a, 5, out);
    printf("%s\n", out);
    return 0;
}
