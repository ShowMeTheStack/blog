#include <stdio.h>

/* 1 if n is 4 to the power k for some k >= 0, else 0. */
int power_of_four(int n)
{
    if (n <= 0)
        return 0;
    if ((n & (n - 1)) != 0)       /* more than one 1 bit */
        return 0;
    return (n & 0x55555555) != 0; /* 1 bit at even place */
}

int main(void)
{
    printf("64: %s\n", power_of_four(64) ? "yes" : "no");
    printf("32: %s\n", power_of_four(32) ? "yes" : "no");
    printf("1: %s\n", power_of_four(1) ? "yes" : "no");
    return 0;
}
