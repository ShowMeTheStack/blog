#include <stdio.h>

/* How many pieces are needed when no piece may sum
   to more than cap. Needs cap >= every a[i]. */
static int pieces(const int a[], int n, int cap)
{
    int i, count = 1, sum = 0;
    for (i = 0; i < n; i++) {
        if (sum + a[i] > cap) {
            count++;
            sum = 0;
        }
        sum += a[i];
    }
    return count;
}

/* Cuts a[0..n-1] into k pieces, keeping the order,
   so that the largest piece sum is as small as
   possible, and returns that sum.
   1 <= k <= n, and every a[i] >= 0. */
int split_array(const int a[], int n, int k)
{
    int i, lo = 0, hi = 0;
    for (i = 0; i < n; i++) {
        if (a[i] > lo)
            lo = a[i];
        hi += a[i];
    }
    while (lo < hi) {
        int mid = lo + (hi - lo) / 2;
        if (pieces(a, n, mid) <= k)
            hi = mid;
        else
            lo = mid + 1;
    }
    return lo;
}

int main(void)
{
    int a[] = {4, 9, 3, 6, 8, 2};
    printf("smallest largest piece = %d\n", split_array(a, 6, 3));
    return 0;
}
