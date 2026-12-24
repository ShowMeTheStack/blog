#include <stdio.h>
#include <stdlib.h>

static int cmp_int(const void *x, const void *y)
{
    int u = *(const int *)x, v = *(const int *)y;
    return (u > v) - (u < v);
}

/* pos[] sorted: can m balls go in with every two at least gap
   apart? Greedy: the first basket, then always the first basket
   far enough from the last ball. */
static int fits(const int pos[], int n, int m,
        int gap)
{
    int i, placed = 1, last = pos[0];
    for (i = 1; i < n && placed < m; i++)
        if (pos[i] - last >= gap) {
            placed++;
            last = pos[i];
        }
    return placed >= m;
}

/* Baskets at distinct positions pos[0..n-1] (any order),
   2 <= m <= n balls: the largest possible smallest gap.
   Sorts pos. */
int ball_gap(int pos[], int n, int m)
{
    int lo = 1, hi, mid;
    qsort(pos, (size_t)n, sizeof pos[0], cmp_int);
    hi = pos[n - 1] - pos[0];
    while (lo < hi) {
        mid = lo + (hi - lo + 1) / 2; /* round up */
        if (fits(pos, n, m, mid))
            lo = mid; /* mid fits */
        else
            hi = mid - 1; /* too wide */
    }
    return lo;
}

int main(void)
{
    int pos[6] = {8, 1, 12, 4, 9, 2};
    printf("3 balls: smallest gap at best %d\n", ball_gap(pos, 6, 3));
    printf("4 balls: smallest gap at best %d\n", ball_gap(pos, 6, 4));
    return 0;
}
