#include <stdio.h>

/* the sum of the squares of n's digits */
int digit_squares(int n)
{
    int s = 0;
    while (n > 0) {
        int d = n % 10;
        s += d * d;
        n /= 10;
    }
    return s;
}

/* n >= 1. Repeat n = digit_squares(n). Returns 1
   if it reaches 1, 0 if it falls into a loop. After
   one step every value is at most 810, so seen[]
   can be indexed by the value itself. */
int is_happy(int n)
{
    char seen[811] = {0};
    n = digit_squares(n);
    while (n != 1 && !seen[n]) {
        seen[n] = 1;
        n = digit_squares(n);
    }
    return n == 1;
}

int main(void)
{
    printf("19: %d\n", is_happy(19));
    printf("2: %d\n", is_happy(2));
    return 0;
}
