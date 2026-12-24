#include <stdio.h>

static int big(int a, int b)
{
    return a > b ? a : b;
}

/* p[0..n-1] are the prices by day; hold at most 1 share; after a
   sell, 1 day of rest before the next buy. The most profit. */
int cooldown(const int p[], int n)
{
    int hold, sold, rest, i, nh, ns, nr;

    if (n < 2)
        return 0;
    hold = -p[0];       /* holding, bought on day 0 */
    sold = 0;           /* sold today (nothing yet) */
    rest = 0;           /* free, no share, may buy */
    for (i = 1; i < n; i++) {
        nh = big(hold, rest - p[i]);  /* keep, or buy */
        ns = hold + p[i];             /* sell today */
        nr = big(rest, sold);         /* free, or rested */
        hold = nh;
        sold = ns;
        rest = nr;
    }
    return big(sold, rest);
}

int main(void)
{
    int p[] = {2, 1, 4, 5, 2, 9, 7};

    printf("cooldown = %d\n", cooldown(p, 7));
    return 0;
}
