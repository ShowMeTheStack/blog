#include <stdio.h>

#define MAXN 6

/* a[0..n-1] are the numbers on a row of bulbs. Popping
   a bulb earns its number times the numbers of its two
   neighbours at that moment (past either end counts
   as 1). Returns the most coins for popping all bulbs. */
int pop_bulbs(const int a[], int n)
{
    static int dp[MAXN + 2][MAXN + 2];
    int v[MAXN + 2];
    int i, len, l, r, k, best, c;
    v[0] = 1;
    v[n + 1] = 1;
    for (i = 1; i <= n; i++)
        v[i] = a[i - 1];
    for (l = 0; l <= n + 1; l++)
        for (r = 0; r <= n + 1; r++)
            dp[l][r] = 0;
    for (len = 2; len <= n + 1; len++)
        for (l = 0; l + len <= n + 1; l++) {
            r = l + len;
            best = 0;
            for (k = l + 1; k < r; k++) {
                c = dp[l][k] + dp[k][r]
                    + v[l] * v[k] * v[r];
                if (c > best)
                    best = c;
            }
            dp[l][r] = best;
        }
    return dp[0][n + 1];
}

int main(void)
{
    int a[] = {3, 1, 5, 8};
    printf("most coins: %d\n", pop_bulbs(a, 4));
    return 0;
}
