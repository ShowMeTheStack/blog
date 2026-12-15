#include <stdio.h>

#define N 100
#define WORDS ((N + 31) / 32)
unsigned long composite[WORDS];        /* 32-bit words; bit i is 1: i is not prime */

void bs_add(int i) { composite[i >> 5] |= 1UL << (i & 31); }
int  bs_has(int i) { return (int)((composite[i >> 5] >> (i & 31)) & 1); }

int bs_count(void) {                   /* sum of the words' popcounts */
    int n = 0, w;
    unsigned long x;
    for (w = 0; w < WORDS; w++)
        for (x = composite[w]; x != 0; x &= x - 1)
            n++;
    return n;
}

int main(void) {
    int p, m, i;
    bs_add(0);
    bs_add(1);
    for (p = 2; p * p < N; p++)
        if (!bs_has(p))
            for (m = p * p; m < N; m += p)
                bs_add(m);
    printf("primes below 40:");
    for (i = 0; i < 40; i++)
        if (!bs_has(i))
            printf(" %d", i);
    printf("\n%d primes below %d, stored in %d words\n",
           N - bs_count(), N, WORDS);
    return 0;
}
