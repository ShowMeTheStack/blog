#include <stdio.h>

/* Smallest start value v >= 1 such that the running total
   v + a[0] + ... + a[i] stays >= 1 at every i. */
int min_start(const int a[], int n)
{
    /* low: the lowest running total */
    long run = 0, low = 0;
    int i;
    for (i = 0; i < n; i++) {
        run += a[i];
        if (run < low)
            low = run;
    }
    return (int)(1 - low);  /* >= 1 */
}

int main(void)
{
    int a[5] = {3, -6, 2, -4, 1};
    int b[3] = {2, 1, 3};
    printf("start value %d\n", min_start(a, 5));
    printf("start value %d\n", min_start(b, 3));
    return 0;
}
