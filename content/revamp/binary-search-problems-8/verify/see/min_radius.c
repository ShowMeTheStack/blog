#include <stdio.h>
#include <stdlib.h>

static int cmp_int(const void *p, const void *q)
{
    int a = *(const int *)p, b = *(const int *)q;
    return (a > b) - (a < b);
}

/* g[0..m-1] is sorted. Returns the first position whose
   value is >= x, or m when every value is smaller. */
int lower_bound(const int g[], int m, int x)
{
    int lo = 0, hi = m, mid;
    while (lo < hi) {
        mid = lo + (hi - lo) / 2;
        if (g[mid] < x)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo;
}

/* Houses at h[0..n-1] and heaters at g[0..m-1] (m >= 1), in
   any order; positions lie in 0..10^9. Sorts the heaters, finds
   every house's nearest heater, and returns the largest of
   those distances: the smallest radius that warms them all.
   p is the first heater at or right of the house; the nearest
   heater is that one or the one just left of it. */
int min_radius(const int h[], int n,
               int g[], int m)
{
    int i, p, d, best = 0;
    qsort(g, (size_t)m, sizeof *g, cmp_int);
    for (i = 0; i < n; i++) {
        p = lower_bound(g, m, h[i]);
        if (p < m)
            d = g[p] - h[i];
        else
            d = h[i] - g[p - 1];
        if (p > 0 && h[i] - g[p - 1] < d)
            d = h[i] - g[p - 1];
        if (d > best)
            best = d;
    }
    return best;
}

int main(void)
{
    int h[] = {5, 1, 14, 9, 20, 29};
    int g[] = {17, 3, 25, 10};
    int r;
    r = min_radius(h, 6, g, 4);
    printf("smallest radius %d\n", r);
    return 0;
}
