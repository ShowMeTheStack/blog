#include <stdio.h>

/* Largest sum of a non-empty subarray of a[0..n-1], n >= 1.
   Stores one best range in *from and *to. */
long max_sub(const int a[], int n, int *from, int *to)
{
    long cur = a[0];  /* best ending at j */
    long best = a[0]; /* best so far */
    int start = 0, j;
    *from = 0;
    *to = 0;
    for (j = 1; j < n; j++) {
        if (cur < 0) {  /* it only hurts */
            cur = a[j];
            start = j;
        } else {
            cur += a[j];
        }
        if (cur > best) {
            best = cur;
            *from = start;
            *to = j;
        }
    }
    return best;
}

int main(void)
{
    int a[7] = {5, -9, 6, -2, 3, -8, 4};
    int b[3] = {-3, -1, -2};
    int f, t;
    long s = max_sub(a, 7, &f, &t);
    printf("best sum %ld in a[%d..%d]\n", s, f, t);
    s = max_sub(b, 3, &f, &t);
    printf("best sum %ld in a[%d..%d]\n", s, f, t);
    return 0;
}
