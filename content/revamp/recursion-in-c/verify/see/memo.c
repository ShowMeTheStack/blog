#include <stdio.h>

long fib_memo(int n, long memo[]) {
    if (n <= 1)
        return n;
    if (memo[n] == -1)                     /* not computed yet */
        memo[n] = fib_memo(n - 1, memo) + fib_memo(n - 2, memo);
    return memo[n];
}

int main(void) {
    long memo[47];
    int i;
    for (i = 0; i < 47; i++)
        memo[i] = -1;
    printf("fib(10) = %ld\n", fib_memo(10, memo));
    printf("fib(46) = %ld\n", fib_memo(46, memo));
    return 0;
}
