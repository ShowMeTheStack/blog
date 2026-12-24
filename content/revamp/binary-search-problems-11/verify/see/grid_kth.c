#include <stdio.h>

/* g is an n x n grid stored row by row: cell (i, j) is g[i * n + j].
   Every row and every column is sorted ascending. How many cells
   hold a value <= v? A staircase walk from the bottom left corner. */
static int count_upto(const int *g, int n,
        int v)
{
    int i = n - 1, j = 0, count = 0;
    while (i >= 0 && j < n) {
        if (g[i * n + j] <= v) {
            count += i + 1; /* rows 0..i */
            j++;
        } else
            i--;
    }
    return count;
}

/* The k-th smallest value, 1 <= k <= n * n: the smallest value v
   with at least k cells <= v. */
int grid_kth(const int *g, int n, int k)
{
    int lo = g[0], hi = g[n * n - 1], mid;
    while (lo < hi) {
        mid = lo + (hi - lo) / 2;
        if (count_upto(g, n, mid) >= k)
            hi = mid;     /* enough */
        else
            lo = mid + 1; /* too few */
    }
    return lo;
}

int main(void)
{
    int g[9] = {1, 3, 6,
                2, 4, 8,
                5, 8, 10};
    printf("7th smallest: %d\n", grid_kth(g, 3, 7));
    printf("4th smallest: %d\n", grid_kth(g, 3, 4));
    return 0;
}
