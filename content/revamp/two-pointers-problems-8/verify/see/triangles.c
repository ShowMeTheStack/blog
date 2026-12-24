#include <stdio.h>
#include <stdlib.h>

static int cmp_int(const void *x, const void *y)
{
    int u = *(const int *)x, v = *(const int *)y;
    return (u > v) - (u < v);
}

/* Sorts a. Returns how many triples of positions hold
   side lengths that make a triangle (positive area):
   the two shorter sides together beat the longest. */
int triangles(int a[], int n)
{
    int k, count = 0;
    qsort(a, n, sizeof a[0], cmp_int);
    for (k = n - 1; k >= 2; k--) {
        int lo = 0, hi = k - 1;
        while (lo < hi) {
            if (a[lo] + a[hi] > a[k]) {
                count += hi - lo;
                hi--;
            } else
                lo++;
        }
    }
    return count;
}

int main(void)
{
    int a[] = {8, 2, 6, 3, 2, 4};
    printf("%d triangles\n", triangles(a, 6));
    return 0;
}
