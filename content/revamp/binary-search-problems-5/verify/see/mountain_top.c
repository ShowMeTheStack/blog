#include <stdio.h>

/* a[0..n-1] climbs strictly, then falls strictly (n >= 3),
   so it has exactly one top, and the top is never an end.
   Returns the index of the top: the first i where
   a[i] > a[i + 1]. */
int mountain_top(const int a[], int n)
{
    int lo = 1, hi = n - 2, mid;
    while (lo < hi) {
        mid = lo + (hi - lo) / 2;
        if (a[mid] < a[mid + 1])
            lo = mid + 1;  /* climbing */
        else
            hi = mid;      /* downhill */
    }
    return lo;
}

int main(void)
{
    int a[] = {2, 5, 8, 13, 17, 12, 9, 4};
    int r;
    r = mountain_top(a, 8);
    printf("top at index %d, value %d\n", r, a[r]);
    return 0;
}
