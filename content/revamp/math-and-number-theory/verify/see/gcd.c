#include <stdio.h>

/* Euclid: the common divisors of a and b are
   exactly the common divisors of b and a % b,
   so the greatest one is the same */
int gcd(int a, int b)
{
    while (b != 0) {
        int r = a % b;
        a = b;
        b = r;
    }
    return a;
}

/* divide first: a / g * b stays small,
   a * b / g may overflow */
int lcm(int a, int b)
{
    return a / gcd(a, b) * b;
}

int main(void)
{
    printf("gcd(252, 105) = %d\n", gcd(252, 105));
    printf("lcm(252, 105) = %d\n", lcm(252, 105));
    printf("gcd(17, 5) = %d\n", gcd(17, 5));
    printf("gcd(0, 9) = %d\n", gcd(0, 9));
    printf("gcd(1071, 462) = %d\n", gcd(1071, 462));
    return 0;
}
