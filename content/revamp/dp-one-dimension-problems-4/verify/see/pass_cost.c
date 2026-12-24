#include <stdio.h>

#define MAXN 365

static const int span[3] = {1, 7, 30};   /* days a pass covers */

/* days[0..n-1]: the travel days, increasing, 1..365;
   cost[k]: the price of the pass that covers span[k] days.
   Returns the cheapest total that covers every travel day. */
int pass_cost(const int days[], int n, const int cost[])
{
    int dp[MAXN + 1], i, j, k, c, best;

    dp[n] = 0;                 /* no travel day left: pay nothing */
    for (i = n - 1; i >= 0; i--) {
        best = cost[0] + dp[i + 1];   /* a 1 day pass for days[i] */
        for (k = 1; k < 3; k++) {
            j = i + 1;         /* first travel day the pass misses */
            while (j < n && days[j] < days[i] + span[k])
                j++;
            c = cost[k] + dp[j];
            if (c < best)
                best = c;
        }
        dp[i] = best;          /* cheapest from days[i] onwards */
    }
    return dp[0];
}

int main(void)
{
    int days[] = {1, 3, 5, 8, 20, 22};
    int cost[] = {3, 8, 25};
    printf("cheapest: %d\n", pass_cost(days, 6, cost));
    return 0;
}
