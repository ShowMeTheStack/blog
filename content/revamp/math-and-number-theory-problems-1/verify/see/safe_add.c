#include <stdio.h>
#include <limits.h>

/* Stores a + b in *sum and returns 1 when it fits
   in an int. Returns 0 (and writes nothing) when it
   would overflow. The check never overflows itself. */
int safe_add(int a, int b, int *sum)
{
    if (b > 0 && a > INT_MAX - b)
        return 0;
    if (b < 0 && a < INT_MIN - b)
        return 0;
    *sum = a + b;
    return 1;
}

int main(void)
{
    int s;
    if (safe_add(2000000000, 200000000, &s))
        printf("sum %d\n", s);
    else
        printf("overflow\n");
    return 0;
}
