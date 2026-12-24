#include <stdio.h>

#define MAXV 1000

/* pick a value v: earn v, and every v-1 and v+1 vanishes.
   Values are 1..MAXV; the best total of points. */
int pick_earn(const int a[], int n)
{
    int pts[MAXV + 1] = {0};    /* no points yet */
    int prev2 = 0, prev1 = 0, now, v, top = 0, i;

    for (i = 0; i < n; i++) {
        pts[a[i]] += a[i];    /* copies together */
        if (a[i] > top)
            top = a[i];
    }
    for (v = 1; v <= top; v++) {
        now = prev2 + pts[v];     /* take value v */
        if (prev1 > now)
            now = prev1;          /* or skip it */
        prev2 = prev1;
        prev1 = now;
    }
    return prev1;
}

int main(void)
{
    int a[] = {5, 1, 3, 5, 3, 3, 6};

    printf("pick_earn = %d\n", pick_earn(a, 7));
    return 0;
}
