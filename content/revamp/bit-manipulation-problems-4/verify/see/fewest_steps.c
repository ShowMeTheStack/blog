#include <stdio.h>

/* One step adds or subtracts a power of 2. Returns the
   fewest steps that turn n (n >= 1) into 0. Look at the
   bits from the lowest: a lone 1 is subtracted; a run
   of 1s gets the lowest power added, which carries the
   whole run into a single 1 above it. */
int fewest_steps(int n)
{
    int steps = 0, p = 1;
    while (n > 0) {
        if (n & p) {
            steps++;
            if (n & (p << 1))
                n += p;
            else
                n -= p;
        }
        p <<= 1;
    }
    return steps;
}

int main(void)
{
    int n = 39;
    printf("%d needs %d steps\n", n, fewest_steps(n));
    return 0;
}
