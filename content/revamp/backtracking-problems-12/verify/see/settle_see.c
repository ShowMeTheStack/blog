#include <stdio.h>

#define MAXP 12                /* people */

int bal[MAXP] = {6, 4, -3, -3, -4, 0};   /* net balance: + is owed, - owes */
int np = 6;                    /* number of people */

/* fewest payments that settle people start..np-1 */
int settle_from(int start)
{
    int j, best, r;
    while (start < np && bal[start] == 0)
        start++;               /* already settled, skip */
    if (start == np)
        return 0;              /* nobody left */
    best = np;                 /* more than any real answer */
    for (j = start + 1; j < np; j++) {
        if (bal[j] == 0 || (bal[j] < 0) == (bal[start] < 0))
            continue;          /* only someone on the other side */
        bal[j] += bal[start];  /* choose: start settles with j */
        r = 1 + settle_from(start + 1);  /* explore */
        bal[j] -= bal[start];  /* unchoose */
        if (r < best)
            best = r;
        if (bal[j] + bal[start] == 0)
            break;             /* an exact match is never beaten */
    }
    return best;
}

int main(void)
{
    int k;
    k = settle_from(0);
    printf("fewest payments: %d\n", k);
    return 0;
}
