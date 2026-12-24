#include <stdio.h>

/* Largest sum of a non-empty stretch of a[0..n-1] laid on a circle
   (after a[n-1] comes a[0]), each element used at most once. n >= 1.
   cur_max / best_max: Kadane. cur_min / best_min: the same with the
   signs flipped, the stretch a wrapping answer leaves out. */
long circ_max(const int a[], int n)
{
    long cur_max = a[0], best_max = a[0];
    long cur_min = a[0], best_min = a[0];
    long total = a[0];
    int j;
    for (j = 1; j < n; j++) {
        cur_max = (cur_max < 0 ? 0 : cur_max) + a[j];
        cur_min = (cur_min > 0 ? 0 : cur_min) + a[j];
        if (cur_max > best_max)
            best_max = cur_max;
        if (cur_min < best_min)
            best_min = cur_min;
        total += a[j];
    }
    if (best_max < 0)        /* all negative */
        return best_max;
    if (total - best_min > best_max)
        return total - best_min;    /* wraps */
    return best_max;
}

int main(void)
{
    int a[7] = {4, -2, -6, 3, 5, -1, 2};
    int b[3] = {-3, -1, -2};
    printf("best sum on the circle %ld\n", circ_max(a, 7));
    printf("best sum on the circle %ld\n", circ_max(b, 3));
    return 0;
}
