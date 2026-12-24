#include <stdio.h>

/* Hours needed at speed k. Every p[i] >= 1. Stops as soon
   as the total passes limit, so the sum cannot overflow. */
int hours_needed(const int p[], int n,
                 int k, int limit)
{
    int i, hrs = 0;
    for (i = 0; i < n; i++) {
        /* p[i] / k, rounded up */
        hrs += (p[i] - 1) / k + 1;
        if (hrs > limit)
            return hrs;
    }
    return hrs;
}

/* Smallest speed k >= 1 with hours_needed(k) <= h.
   Needs n <= h, otherwise no speed works. */
int min_speed(const int p[], int n, int h)
{
    int lo = 1, hi = 1, mid, i;
    for (i = 0; i < n; i++)
        if (p[i] > hi)
            hi = p[i];
    while (lo < hi) {
        mid = lo + (hi - lo) / 2;
        if (hours_needed(p, n, mid, h) <= h)
            hi = mid;
        else
            lo = mid + 1;
    }
    return lo;
}

int main(void)
{
    int p[] = {4, 10, 3, 7, 9};
    int k;
    k = min_speed(p, 5, 8);
    printf("slowest speed %d\n", k);
    return 0;
}
