#include <stdio.h>

static int big(int a, int b)
{
    return a > b ? a : b;
}

static int small(int a, int b)
{
    return a < b ? a : b;
}

/* the largest product of a contiguous block of a[0..n-1]
   (at least 1 value; every block's product fits in an int) */
int best_product(const int a[], int n)
{
    int hi, lo, best, i, x, ph, pl;

    if (n < 1)
        return 0;
    hi = lo = best = a[0];  /* blocks ending at 0 */
    for (i = 1; i < n; i++) {
        x = a[i];
        ph = hi * x;        /* extend the largest */
        pl = lo * x;        /* extend the smallest */
        hi = big(x, big(ph, pl));  /* largest at i */
        lo = small(x, small(ph, pl)); /* smallest */
        best = big(best, hi);
    }
    return best;
}

int main(void)
{
    int a[] = {2, -3, 4, -1, 0, 5, -2};

    printf("best_product = %d\n", best_product(a, 7));
    return 0;
}
