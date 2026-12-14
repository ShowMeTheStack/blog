#include <stdio.h>

int is_prime(int k) {
    int d;
    if (k < 2)
        return 0;
    for (d = 2; d * d < k; d++)
        if (k % d == 0)
            return 0;
    return 1;
}

int main(void) {
    int count = 0;
    int k;
    for (k = 1; k <= 10; k++)
        if (is_prime(k))
            count++;
    printf("primes up to 10: %d\n", count);
    return 0;
}
