#include <stdio.h>

/* 1 if x reads the same forwards and backwards.
   Builds the reverse of the LAST half only. */
int is_palindrome(int x)
{
    int rev = 0;
    if (x < 0 || (x % 10 == 0 && x != 0))
        return 0;
    while (x > rev) {
        rev = rev * 10 + x % 10;
        x = x / 10;
    }
    return x == rev || x == rev / 10;
}

int main(void)
{
    int x = 12321;
    if (is_palindrome(x))
        printf("%d is a palindrome\n", x);
    else
        printf("%d is not a palindrome\n", x);
    return 0;
}
