#include <stdio.h>

/* Writes the digits of x into d[], first digit first, and returns how many. */
static int digits(int x, int d[])
{
    int n = 0, t = x, i;
    do {
        n++;
        t /= 10;
    } while (t > 0);
    for (i = n - 1; i >= 0; i--) {
        d[i] = x % 10;
        x /= 10;
    }
    return n;
}

/* x is a whole number from 0 to 999999999. Swap 2 of its digits at most
   once so that the number becomes as large as possible. */
int max_swap(int x)
{
    int d[10], n, i, big, lo = -1, hi = -1, y = 0;
    n = digits(x, d);
    big = n - 1;
    for (i = n - 2; i >= 0; i--) {
        if (d[i] > d[big])
            big = i;
        else if (d[i] < d[big]) {
            lo = i;
            hi = big;
        }
    }
    if (lo >= 0) {
        i = d[lo];
        d[lo] = d[hi];
        d[hi] = i;
    }
    for (i = 0; i < n; i++)
        y = y * 10 + d[i];
    return y;
}

int main(void)
{
    printf("%d -> %d\n", 27371, max_swap(27371));
    printf("%d -> %d\n", 98761, max_swap(98761));
    printf("%d -> %d\n", 1993, max_swap(1993));
    return 0;
}
