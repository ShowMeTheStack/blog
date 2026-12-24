#include <stdio.h>
#include <stdlib.h>

static int cmp_int(const void *x, const void *y)
{
    int u = *(const int *)x, v = *(const int *)y;
    return (u > v) - (u < v);
}

/* a holds n >= 2 different values, each within a million of 0.
   Sorts a, writes every pair with the smallest difference into
   out (smaller value first, pairs in increasing order) and
   returns how many pairs there are. */
int closest_pairs(int a[], int n, int out[][2])
{
    int i, best, k = 0;
    qsort(a, (size_t)n, sizeof a[0], cmp_int);
    best = a[1] - a[0];
    for (i = 2; i < n; i++)
        if (a[i] - a[i - 1] < best)
            best = a[i] - a[i - 1];
    for (i = 1; i < n; i++)
        if (a[i] - a[i - 1] == best) {
            out[k][0] = a[i - 1]; out[k][1] = a[i];
            k++;
        }
    return k;
}

int main(void)
{
    int a[] = {9, 1, 6, 12, 4, 14};
    int out[5][2];
    int k, i;
    k = closest_pairs(a, 6, out);
    for (i = 0; i < k; i++)
        printf("%d %d\n", out[i][0], out[i][1]);
    printf("%d pairs with gap %d\n", k, out[0][1] - out[0][0]);
    return 0;
}
