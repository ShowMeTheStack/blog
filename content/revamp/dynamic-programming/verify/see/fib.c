#include <stdio.h>

long memo[41];               /* memo[k] = F(k), or 0 if not computed yet */
int calls;                   /* calls made to fib_memo */

long fib_memo(int n)         /* top-down */
{
    calls++;
    if (n <= 1)
        return n;
    if (memo[n] == 0)
        memo[n] = fib_memo(n - 1) + fib_memo(n - 2);
    return memo[n];
}

long fib_table(int n)        /* bottom-up, for 1 <= n <= 40 */
{
    long dp[41];
    int i;
    dp[0] = 0;
    dp[1] = 1;
    for (i = 2; i <= n; i++)
        dp[i] = dp[i - 1] + dp[i - 2];
    return dp[n];
}

int main(void)
{
    long f = fib_memo(40);
    printf("memo:  F(40) = %ld after %d calls\n", f, calls);
    printf("table: F(40) = %ld\n", fib_table(40));
    return 0;
}
