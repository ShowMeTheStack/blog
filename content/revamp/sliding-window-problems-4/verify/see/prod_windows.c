#include <stdio.h>

/* a[] holds positive numbers. Counts the windows (runs of
   neighbours) whose product is below the limit k. */
int prod_windows(const int a[], int n, int k)
{
    int lo = 0, hi, count = 0;
    long prod = 1;
    if (k <= 1)
        return 0;
    for (hi = 0; hi < n; hi++) {
        prod *= a[hi];  /* a[hi] enters */
        while (prod >= k) {  /* shrink */
            prod /= a[lo];  /* leaves */
            lo++;
        }
        count += hi - lo + 1;
    }
    return count;
}

int main(void)
{
    int a[] = {4, 2, 3, 6, 1, 5};
    printf("windows below 40: %d\n", prod_windows(a, 6, 40));
    return 0;
}
