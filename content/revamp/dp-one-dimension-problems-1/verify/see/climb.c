#include <stdio.h>

/* ways to climb n steps, 1 or 2 at a time (n <= 45) */
int climb(int n)
{
    /* a = ways(0) = 1, b = ways(1) = 1 */
    int a = 1, b = 1, next, i;

    for (i = 2; i <= n; i++) {
        next = a + b;
        a = b;
        b = next;
    }
    return b;
}

int main(void)
{
    int n;

    for (n = 1; n <= 6; n++)
        printf("climb(%d) = %d\n", n, climb(n));
    return 0;
}
