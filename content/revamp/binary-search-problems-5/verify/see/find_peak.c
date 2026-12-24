#include <stdio.h>

/* n >= 1 and neighbouring values are different. A peak is
   an index i whose value is larger than both neighbours
   (outside the array counts as minus infinity). Returns
   the index of one peak. */
int find_peak(const int a[], int n)
{
    int lo = 0, hi = n - 1, mid;
    while (lo < hi) {
        mid = lo + (hi - lo) / 2;
        if (a[mid] < a[mid + 1])
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo;
}

int main(void)
{
    int a[] = {2, 5, 9, 6, 4, 7, 10, 8, 3};
    int r;
    r = find_peak(a, 9);
    printf("a peak at index %d\n", r);
    return 0;
}
