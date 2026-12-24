#include <stdio.h>
#include <stdlib.h>

static int cmp_int(const void *x, const void *y)
{
    int u = *(const int *)x, v = *(const int *)y;
    return (u > v) - (u < v);
}

/* a holds n >= 3 values from -1000 to 1000, so any product of
   three of them fits in an int. Sorts a and returns the largest
   product of three values: the three largest, or the two most
   negative times the largest. */
int max3_product(int a[], int n)
{
    int p, q;
    qsort(a, (size_t)n, sizeof a[0], cmp_int);
    p = a[n - 1] * a[n - 2] * a[n - 3];
    q = a[0] * a[1] * a[n - 1];
    return p > q ? p : q;
}

int main(void)
{
    int a[] = {-8, -6, 1, 3, 5};
    int r;
    r = max3_product(a, 5);
    printf("largest product %d\n", r);
    return 0;
}
