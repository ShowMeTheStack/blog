#include <stdio.h>
#include <stdlib.h>

/* Counts the primes below n (2, 3, 5, 7, ... that are
   less than n) with a sieve. For n up to 5000000. */
int count_primes(int n)
{
    char *composite;
    int i, j, count = 0;
    if (n < 3)
        return 0;
    composite = (char *)calloc((size_t)n, 1);
    if (composite == NULL)
        return -1;
    for (i = 2; i < n; i++) {
        if (composite[i])
            continue;
        count++;
        if (i <= (n - 1) / i)       /* i * i < n */
            for (j = i * i; j < n; j += i)
                composite[j] = 1;
    }
    free(composite);
    return count;
}

int main(void)
{
    printf("primes below 30: %d\n", count_primes(30));
    printf("primes below 1000000: %d\n",
           count_primes(1000000));
    return 0;
}
