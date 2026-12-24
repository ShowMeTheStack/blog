#include <stdio.h>

/* a[0..n-1] is sorted and 1 <= k <= n. The k values closest to
   x sit next to each other in a; returns the position where that
   window starts. On a tie the smaller values win. Values and x
   lie in -10^9..10^9, so every difference fits in an int.
   a[mid] farther from x than a[mid + k]: the window must move
   right past mid; otherwise mid or a start left of it is best. */
int closest_k(const int a[], int n,
              int k, int x)
{
    int lo = 0, hi = n - k, mid;
    while (lo < hi) {
        mid = lo + (hi - lo) / 2;
        if (x - a[mid] > a[mid + k] - x)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo;
}

int main(void)
{
    int a[] = {1, 3, 5, 8, 12, 15, 19, 24};
    int s, i;
    s = closest_k(a, 8, 3, 10);
    for (i = s; i < s + 3; i++)
        printf(i > s ? " %d" : "%d", a[i]);
    printf("\n");
    return 0;
}
