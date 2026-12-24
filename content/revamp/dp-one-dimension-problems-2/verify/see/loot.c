#include <stdio.h>

/* best total from a[0..n-1], never two neighbours */
int loot(const int a[], int n)
{
    int prev2 = 0, prev1 = 0, now, i;
    /* prev2: best to house i-2, prev1: to i-1 */

    for (i = 0; i < n; i++) {
        now = prev2 + a[i];      /* take house i */
        if (prev1 > now)
            now = prev1;         /* or skip it */
        prev2 = prev1;
        prev1 = now;
    }
    return prev1;
}

int main(void)
{
    int a[] = {2, 7, 9, 3, 1};

    printf("loot = %d\n", loot(a, 5));
    return 0;
}
