#include <stdio.h>

int is_prime(int n);             /* prototypes */
void print_primes(int limit);

int main(void) {
    print_primes(20);
    printf("is_prime(91) = %d\n", is_prime(91));
    return 0;
}

int is_prime(int n) {
    int d;
    if (n < 2)
        return 0;
    for (d = 2; d * d <= n; d++)
        if (n % d == 0)
            return 0;
    return 1;
}

void print_primes(int limit) {
    int n;
    for (n = 2; n <= limit; n++)
        if (is_prime(n))
            printf("%d ", n);
    printf("\n");
}
