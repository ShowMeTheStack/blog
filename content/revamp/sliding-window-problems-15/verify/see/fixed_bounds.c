#include <stdio.h>

/* Counts the windows of a[0..n-1] whose smallest
   value is lo and whose largest value is hi. */
long fixed_bounds(const int a[], int n,
                  int lo, int hi)
{
    int last_lo = -1, last_hi = -1;
    int bad = -1, r, m;
    long total = 0;
    for (r = 0; r < n; r++) {
        if (a[r] < lo || a[r] > hi)
            bad = r;  /* ruins windows */
        if (a[r] == lo)
            last_lo = r;
        if (a[r] == hi)
            last_hi = r;
        m = last_lo;
        if (last_hi < m)
            m = last_hi;  /* earlier one */
        if (m > bad)  /* starts bad+1..m */
            total += m - bad;
    }
    return total;
}

int main(void)
{
    int a[] = {1, 2, 7, 1, 5, 1, 5, 3};
    long w = fixed_bounds(a, 8, 1, 5);
    printf("%ld windows\n", w);
    return 0;
}
