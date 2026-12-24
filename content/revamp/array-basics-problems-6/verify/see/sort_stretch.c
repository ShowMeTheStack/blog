#include <stdio.h>

/* the shortest stretch a[lo..hi] which, sorted on its own, leaves the
   whole array sorted. Returns its length (0 when a is already sorted)
   and puts the ends into *plo and *phi (-1 and -1 when sorted). */
int sort_stretch(const int a[], int n, int *plo, int *phi)
{
    int i, mx, mn, lo = -1, hi = -1;
    if (n > 0) {
        mx = a[0];
        for (i = 1; i < n; i++) {      /* left to right: the largest so far */
            if (a[i] < mx)
                hi = i;                /* a[i] is below something before it */
            else
                mx = a[i];
        }
        mn = a[n - 1];
        for (i = n - 2; i >= 0; i--) { /* right to left: the smallest so far */
            if (a[i] > mn)
                lo = i;                /* a[i] is above something after it */
            else
                mn = a[i];
        }
    }
    *plo = lo;
    *phi = hi;
    return hi < 0 ? 0 : hi - lo + 1;
}

int main(void)
{
    int a[7] = {1, 3, 5, 4, 2, 6, 8};
    int lo, hi, len;
    len = sort_stretch(a, 7, &lo, &hi);
    printf("sort a[%d..%d], length %d\n", lo, hi, len);
    return 0;
}
