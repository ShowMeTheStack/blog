#include <stdio.h>

/* Returns x with its 32 bits in the opposite order:
   bit 0 goes to bit 31, bit 1 to bit 30, and so on. */
unsigned reverse_bits(unsigned x)
{
    unsigned r = 0;
    int i;
    for (i = 0; i < 32; i++) {
        r = (r << 1) | (x & 1);  /* low bit of x enters r */
        x >>= 1;                 /* and leaves x */
    }
    return r;
}

int main(void)
{
    printf("reverse of 13: %u\n", reverse_bits(13u));
    return 0;
}
