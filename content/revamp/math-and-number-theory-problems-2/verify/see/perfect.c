#include <stdio.h>

/* 1 if n equals the sum of its divisors smaller than n.
   Every divisor i up to sqrt(n) comes with n / i.
   The guards keep sum + d from passing n, so the
   sum never overflows. */
int is_perfect(int n)
{
    int sum = 1, i;
    if (n <= 1)
        return 0;
    for (i = 2; i <= n / i; i++) {
        if (n % i == 0) {
            if (sum > n - i)
                return 0;
            sum = sum + i;
            if (i != n / i) {
                if (sum > n - n / i)
                    return 0;
                sum = sum + n / i;
            }
        }
    }
    return sum == n;
}

int main(void)
{
    int n = 28;
    if (is_perfect(n))
        printf("%d is perfect\n", n);
    else
        printf("%d is not perfect\n", n);
    return 0;
}
