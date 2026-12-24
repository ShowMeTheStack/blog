#include <stdio.h>
#include <stdlib.h>

static int cmp_int(const void *x, const void *y)
{
    int u = *(const int *)x, v = *(const int *)y;
    return (u > v) - (u < v);
}

/* a is sorted. Counts the pairs lo < hi whose sum is
   at most x. */
static long pairs_upto(const int a[], int n, int x)
{
    int lo = 0, hi = n - 1;
    long count = 0;
    while (lo < hi) {
        if (a[lo] + a[hi] <= x) {
            count += hi - lo;
            lo++;
        } else
            hi--;
    }
    return count;
}

/* Sorts a. Returns how many pairs of positions have a
   sum between lower and upper, both ends included. */
long range_pairs(int a[], int n, int lower, int upper)
{
    qsort(a, n, sizeof a[0], cmp_int);
    return pairs_upto(a, n, upper)
         - pairs_upto(a, n, lower - 1);
}

int main(void)
{
    int a[] = {5, 1, 7, 3, 4, 2};
    printf("%ld pairs\n", range_pairs(a, 6, 6, 8));
    return 0;
}
