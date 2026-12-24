#include <stdio.h>

/* a * b % m for a, b in 0..m-1 using only int:
   double a and add it when the bit of b is 1 */
int mulmod(int a, int b, int m)
{
    int r = 0;
    while (b > 0) {
        if (b % 2 == 1) {
            r = r + a;
            if (r >= m)
                r = r - m;
        }
        a = a + a;
        if (a >= m)
            a = a - m;
        b = b / 2;
    }
    return r;
}

/* a^n % m by squaring, for a >= 0, n >= 0, m >= 1 */
int powmod(int a, int n, int m)
{
    int r = 1 % m;
    a = a % m;
    while (n > 0) {
        if (n % 2 == 1)
            r = mulmod(r, a, m);   /* this bit of n is 1 */
        a = mulmod(a, a, m);       /* a, a^2, a^4, a^8, ... */
        n = n / 2;
    }
    return r;
}

#define M 1000000007

int main(void)
{
    int inv = powmod(3, M - 2, M);
    printf("3^13 mod 1000 = %d\n", powmod(3, 13, 1000));
    printf("2^10 mod 1000 = %d\n", powmod(2, 10, 1000));
    printf("2^30 mod M = %d\n", powmod(2, 30, M));
    printf("7^0 mod 13 = %d\n", powmod(7, 0, 13));
    printf("inverse of 3 mod M = %d\n", inv);
    printf("check: 3 * %d mod M = %d\n", inv, mulmod(3, inv, M));
    return 0;
}
