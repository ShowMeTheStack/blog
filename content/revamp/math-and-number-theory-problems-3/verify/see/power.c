#include <stdio.h>

/* x to the power n by squaring: about 32 steps for any n.
   e holds |n| as an unsigned number, so n = INT_MIN works. */
double power(double x, int n)
{
    unsigned int e = n < 0 ? 0u - (unsigned int)n
                           : (unsigned int)n;
    double r = 1.0;
    if (n < 0)
        x = 1.0 / x;
    while (e > 0) {
        if (e % 2 == 1)
            r = r * x;
        x = x * x;
        e = e / 2;
    }
    return r;
}

int main(void)
{
    double r = power(3.0, 13);
    printf("3^13 = %.0f\n", r);
    return 0;
}
