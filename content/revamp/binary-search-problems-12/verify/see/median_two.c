#include <stdio.h>
#include <limits.h>

/* a[0..m-1] and b[0..n-1] are sorted, m + n >= 1: the median of all
   m + n values. Cut a after i values and b after j values so that
   the left parts hold half of everything; the cut is right when
   nothing on the left is bigger than anything on the right. Binary
   search for i in the shorter array; j follows from i. */
double median_two(const int a[], int m,
        const int b[], int n)
{
    int lo, hi, i, j, half, aL, aR, bL, bR, L, R;
    if (m > n) /* search the shorter array */
        return median_two(b, n, a, m);
    half = (m + n + 1) / 2; /* left part size */
    lo = 0;
    hi = m;
    while (lo <= hi) {
        i = lo + (hi - lo) / 2; /* from a */
        j = half - i; /* from b */
        aL = i == 0 ? INT_MIN : a[i - 1];
        aR = i == m ? INT_MAX : a[i];
        bL = j == 0 ? INT_MIN : b[j - 1];
        bR = j == n ? INT_MAX : b[j];
        if (aL > bR)
            hi = i - 1; /* too much of a */
        else if (bL > aR)
            lo = i + 1; /* too little of a */
        else {
            L = aL > bL ? aL : bL; /* max left */
            R = aR < bR ? aR : bR; /* min right */
            if ((m + n) % 2 == 1)
                return L;
            return (L + (double)R) / 2;
        }
    }
    return 0; /* not reached for sorted input */
}

int main(void)
{
    int a[4] = {1, 5, 8, 12};
    int b[5] = {2, 3, 10, 14, 16};
    printf("median of 9 values: %.1f\n", median_two(a, 4, b, 5));
    printf("median of 8 values: %.1f\n", median_two(a, 4, b, 4));
    return 0;
}
