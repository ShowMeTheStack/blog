#include <stdio.h>

/* Returns how many of the 32 bits of x are 1. */
int bits_on(unsigned x)
{
    int n = 0;
    while (x != 0) {
        x &= x - 1;         /* erase the lowest 1 bit */
        n++;
    }
    return n;
}

int main(void)
{
    printf("bits on in 1000: %d\n", bits_on(1000u));
    return 0;
}
