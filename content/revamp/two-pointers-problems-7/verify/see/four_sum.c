#include <stdio.h>
#include <stdlib.h>

static int cmp_int(const void *x, const void *y)
{
    int u = *(const int *)x, v = *(const int *)y;
    return (u > v) - (u < v);
}

/* Pair search on a[lo..hi] (sorted) for the sum want.
   Every pair found is stored after x and y in out[k],
   each pair of values once. Returns the new k. */
static int add_pairs(const int a[], int lo, int hi,
                     int want, int x, int y,
                     int out[][4], int k)
{
    while (lo < hi) {
        int s = a[lo] + a[hi];
        if (s < want)
            lo++;
        else if (s > want)
            hi--;
        else {
            out[k][0] = x;
            out[k][1] = y;
            out[k][2] = a[lo];
            out[k][3] = a[hi];
            k++;
            lo++;
            hi--;
            while (lo < hi && a[lo] == a[lo - 1])
                lo++;
        }
    }
    return k;
}

/* Sorts a, then stores every quadruple of values with
   sum target once in out[k][0..3], smallest first.
   Returns the number found. */
int four_sum(int a[], int n, int target, int out[][4])
{
    int i, j, k = 0;
    qsort(a, n, sizeof a[0], cmp_int);
    for (i = 0; i + 3 < n; i++) {
        if (i > 0 && a[i] == a[i - 1])
            continue;
        for (j = i + 1; j + 2 < n; j++) {
            if (j > i + 1 && a[j] == a[j - 1])
                continue;
            k = add_pairs(a, j + 1, n - 1,
                          target - a[i] - a[j],
                          a[i], a[j], out, k);
        }
    }
    return k;
}

int main(void)
{
    int a[] = {5, 2, -1, 1, 2, 0, 3};
    int out[64][4];
    int k = four_sum(a, 7, 6, out), t;
    for (t = 0; t < k; t++)
        printf("%d %d %d %d\n", out[t][0], out[t][1],
               out[t][2], out[t][3]);
    printf("%d quadruples\n", k);
    return 0;
}
