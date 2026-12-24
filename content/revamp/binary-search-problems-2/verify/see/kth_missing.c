#include <stdio.h>

/* a[0..n-1]: different positive whole numbers in
   increasing order. Returns the k-th positive whole
   number (k >= 1) that is not in the array.
   miss = a[mid] - (mid + 1) is how many positive
   numbers below a[mid] are missing from the array. */
int kth_missing(const int a[], int n, int k)
{
    int lo = 0, hi = n, mid, miss;
    while (lo < hi) {
        mid = lo + (hi - lo) / 2;
        miss = a[mid] - (mid + 1);
        if (miss < k)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo + k;
}

int main(void)
{
    int a[5] = {3, 5, 6, 10, 13};
    int r;
    r = kth_missing(a, 5, 4);
    printf("4th missing number: %d\n", r);
    r = kth_missing(a, 5, 10);
    printf("10th missing number: %d\n", r);
    return 0;
}
