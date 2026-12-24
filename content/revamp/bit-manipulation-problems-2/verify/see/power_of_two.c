#include <stdio.h>

/* 1 if n is 2 to the power k for some k >= 0, else 0. */
int power_of_two(int n)
{
    if (n <= 0)                /* 0 and negatives: never */
        return 0;
    return (n & (n - 1)) == 0; /* exactly one 1 bit */
}

int main(void)
{
    printf("64: %s\n", power_of_two(64) ? "yes" : "no");
    printf("96: %s\n", power_of_two(96) ? "yes" : "no");
    printf("0: %s\n", power_of_two(0) ? "yes" : "no");
    return 0;
}
