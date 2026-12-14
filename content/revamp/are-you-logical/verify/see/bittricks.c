#include <stdio.h>

int is_pow2(unsigned x) {
    return x != 0 && (x & (x - 1)) == 0;
}

unsigned lowest_bit(unsigned x) {
    return x & -x;
}

int count_bits(unsigned x) {
    int n = 0;
    for (; x != 0; x &= x - 1)
        n++;
    return n;
}

int main(void) {
    unsigned v[] = {0, 1, 12, 16, 40, 255};
    int i;
    for (i = 0; i < 6; i++)
        printf("%3u: pow2 %d, lowest %2u, ones %d\n", v[i],
               is_pow2(v[i]), lowest_bit(v[i]), count_bits(v[i]));
    return 0;
}
