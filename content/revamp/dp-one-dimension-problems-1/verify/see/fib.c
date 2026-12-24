#include <stdio.h>

#define MAXN 46

/* top down: an answer is stored the first time it is found */
int fib_memo(int n, int memo[])
{
    if (n <= 1)
        return n;
    if (memo[n] != -1)       /* already known */
        return memo[n];
    memo[n] = fib_memo(n - 1, memo)
            + fib_memo(n - 2, memo);
    return memo[n];
}

/* bottom up: fill f[0..n] from left to right */
int fib_table(int n)
{
    int f[MAXN + 1], i;

    f[0] = 0;
    f[1] = 1;
    for (i = 2; i <= n; i++)
        f[i] = f[i - 1] + f[i - 2];
    return f[n];
}

/* the memo version with a fresh cache (n <= 46) */
int fib(int n)
{
    int memo[MAXN + 1], i;

    for (i = 0; i <= n; i++)
        memo[i] = -1;        /* not known yet */
    return fib_memo(n, memo);
}

int main(void)
{
    int n;

    for (n = 0; n <= 8; n++)
        printf("fib(%d) = %d by memo, %d by table\n",
               n, fib(n), fib_table(n));
    return 0;
}
