#include <stdio.h>

/* Returns a + b without + or -: XOR is the sum of every
   column with the carries left out, AND shifted left is the
   carries; repeat until no carry is left. */
int add_bits(int a, int b)
{
    unsigned x = (unsigned)a, y = (unsigned)b, carry;
    while (y != 0) {
        carry = (x & y) << 1;  /* 1s that move up */
        x = x ^ y;             /* sum, no carries */
        y = carry;             /* add the carries next */
    }
    return (int)x;
}

int main(void)
{
    printf("13 + 7 = %d\n", add_bits(13, 7));
    printf("9 + (-4) = %d\n", add_bits(9, -4));
    return 0;
}
