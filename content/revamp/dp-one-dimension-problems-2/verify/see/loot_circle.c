#include <stdio.h>

/* best total from the row a[0..n-1], never two neighbours */
int loot_row(const int a[], int n)
{
    int prev2 = 0, prev1 = 0, now, i;

    for (i = 0; i < n; i++) {
        now = prev2 + a[i];      /* take house i */
        if (prev1 > now)
            now = prev1;         /* or skip it */
        prev2 = prev1;
        prev1 = now;
    }
    return prev1;
}

/* houses in a circle: house 0 and house n-1 are neighbours */
int loot_circle(const int a[], int n)
{
    int skip_last, skip_first;

    if (n == 0)
        return 0;
    if (n == 1)
        return a[0];
    skip_last = loot_row(a, n - 1);   /* 0..n-2 */
    skip_first = loot_row(a + 1, n - 1); /* 1..n-1 */
    if (skip_last > skip_first)
        return skip_last;
    return skip_first;
}

int main(void)
{
    int a[] = {6, 2, 5, 3, 7};

    printf("row    = %d\n", loot_row(a, 5));
    printf("circle = %d\n", loot_circle(a, 5));
    return 0;
}
