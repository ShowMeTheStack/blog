#include <stdio.h>

int is_pow2(unsigned x)           { return x != 0 && (x & (x - 1)) == 0; }
unsigned lowest_bit(unsigned x)   { return x & -x; }
unsigned clear_lowest(unsigned x) { return x & (x - 1); }

int popcount(unsigned x) {
    int n = 0;
    while (x != 0) {
        x &= x - 1;             /* remove the lowest 1 bit */
        n++;
    }
    return n;
}

int main(void) {
    unsigned xs[] = {44, 64, 96, 200, 0};
    unsigned x;
    int i;
    printf("  x  pow2  lowest  cleared  ones\n");
    for (i = 0; i < 5; i++) {
        x = xs[i];
        printf("%3u  %4d  %6u  %7u  %4d\n", x, is_pow2(x),
               lowest_bit(x), clear_lowest(x), popcount(x));
    }
    return 0;
}
