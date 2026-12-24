#include <stdio.h>
#include <limits.h>

/* Reverses the digits of x (the sign stays).
   Returns 0 when the answer would not fit in an int.
   The check happens BEFORE rev * 10, so nothing overflows. */
int reverse_digits(int x)
{
    int rev = 0;
    while (x != 0) {
        int d = x % 10;
        x = x / 10;
        if (rev > INT_MAX / 10 || rev < INT_MIN / 10)
            return 0;
        rev = rev * 10 + d;
    }
    return rev;
}

int main(void)
{
    int x = 1534236469;
    printf("%d -> %d\n", x, reverse_digits(x));
    return 0;
}
