#include <stdio.h>

/* x >= 0. Returns the largest m with m * m <= x.
   m * m <= x is tested as m <= x / m, which cannot overflow. */
int isqrt(int x)
{
    int lo = 1, hi = x, mid, ans = 0;
    while (lo <= hi) {
        mid = lo + (hi - lo) / 2;
        if (mid <= x / mid) {
            ans = mid;
            lo = mid + 1;
        } else
            hi = mid - 1;
    }
    return ans;
}

int main(void)
{
    int r;
    r = isqrt(50);
    printf("isqrt(50) = %d\n", r);
    return 0;
}
