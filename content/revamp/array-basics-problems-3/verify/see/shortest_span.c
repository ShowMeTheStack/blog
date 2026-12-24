#include <stdio.h>
#define MAXV 1000

/* a holds n values from 0 to MAXV - 1. The degree of an array is
   the largest count of any one value. Returns the length of the
   shortest stretch of a whose degree equals the degree of a. */
int shortest_span(const int a[], int n)
{
    int cnt[MAXV], first[MAXV], i, v, deg = 0, best = 0;
    for (v = 0; v < MAXV; v++) {
        cnt[v] = 0;
        first[v] = 0;
    }
    for (i = 0; i < n; i++) {
        v = a[i];
        if (cnt[v] == 0)
            first[v] = i;
        cnt[v]++;
        if (cnt[v] > deg) {
            deg = cnt[v];
            best = i - first[v] + 1;
        } else if (cnt[v] == deg && i - first[v] + 1 < best)
            best = i - first[v] + 1;
    }
    return best;
}

int main(void)
{
    int a[7] = {3, 5, 3, 5, 5, 8, 3};
    printf("3 5 3 5 5 8 3: %d\n", shortest_span(a, 7));
    return 0;
}
