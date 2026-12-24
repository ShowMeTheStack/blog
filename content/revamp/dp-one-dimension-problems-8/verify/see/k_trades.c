#include <stdio.h>

/* "no share bought yet": minus infinity */
#define NEG (-1000000000)
/* at most 100 trades */
#define MAXK 100

static int mx(int a, int b)
{
    return a > b ? a : b;
}

/* p[] holds the price of one share on each of n days (n at
   most 1000). You may buy and sell at most k times (k at
   most 100), one share at a time, selling before you buy
   again. Returns the largest total profit. */
int k_trades(const int p[], int n, int k)
{
    int buy[MAXK + 1], sell[MAXK + 1];
    int i, t, total = 0;
    /* the limit never binds: take every rise */
    if (k >= n / 2) {
        for (i = 1; i < n; i++)
            if (p[i] > p[i - 1])
                total += p[i] - p[i - 1];
        return total;
    }
    /* 0 trades: profit 0 */
    sell[0] = 0;
    for (t = 1; t <= k; t++) {
        buy[t] = NEG;
        sell[t] = 0;
    }
    for (i = 0; i < n; i++)
        for (t = 1; t <= k; t++) {
            buy[t] = mx(buy[t], sell[t - 1] - p[i]);
            sell[t] = mx(sell[t], buy[t] + p[i]);
        }
    return sell[k];
}

int main(void)
{
    int a[] = {1, 5, 2, 6, 3, 7};
    int k;
    for (k = 1; k <= 3; k++)
        printf("1 5 2 6 3 7, k = %d -> %d\n",
               k, k_trades(a, 6, k));
    return 0;
}
