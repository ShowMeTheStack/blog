#include <stdio.h>

/* n lamps, all off. Round r (r = 1, 2, ..., n)
   flips every r-th lamp. Returns how many lamps
   are on after round n: floor(sqrt(n)). */
int lamps_on(int n)
{
    int lo = 0, hi = n, mid;     /* answer is in lo..hi */
    while (lo < hi) {
        mid = lo + (hi - lo) / 2 + (hi - lo) % 2;
        if (mid <= n / mid)         /* mid * mid <= n */
            lo = mid;
        else
            hi = mid - 1;
    }
    return lo;
}

int main(void)
{
    printf("n = 10: %d lamps on\n", lamps_on(10));
    printf("n = 2147483647: %d lamps on\n",
           lamps_on(2147483647));
    return 0;
}
