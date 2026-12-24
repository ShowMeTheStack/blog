#include <stdio.h>

/* Sum of a[i] / d rounded up, for a[0..n-1] with every
   a[i] >= 1. Stops as soon as the sum passes limit, so it
   cannot overflow. */
int ceil_sum(const int a[], int n,
             int d, int limit)
{
    int i, s = 0;
    for (i = 0; i < n; i++) {
        /* a[i] / d, rounded up */
        s += (a[i] - 1) / d + 1;
        if (s > limit)
            return s;
    }
    return s;
}

/* Smallest divisor d >= 1 with ceil_sum(d) <= t.
   Needs t >= n, otherwise no divisor works. */
int min_divisor(const int a[], int n, int t)
{
    int lo = 1, hi = 1, mid, i;
    for (i = 0; i < n; i++)
        if (a[i] > hi)
            hi = a[i];      /* largest */
    while (lo < hi) {
        mid = lo + (hi - lo) / 2;
        if (ceil_sum(a, n, mid, t) <= t)
            hi = mid;
        else
            lo = mid + 1;
    }
    return lo;
}

int main(void)
{
    int a[] = {7, 15, 4, 10};
    int d;
    d = min_divisor(a, 4, 8);
    printf("smallest divisor %d\n", d);
    return 0;
}
