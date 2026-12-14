#include <stdio.h>
#include <limits.h>

int reverse_digits(int n, int *out) {
    int r = 0;
    while (n != 0) {
        int d = n % 10;               /* has the sign of n */
        if (r > INT_MAX / 10 || (r == INT_MAX / 10 && d > INT_MAX % 10) ||
            r < INT_MIN / 10 || (r == INT_MIN / 10 && d < INT_MIN % 10))
            return -1;
        r = r * 10 + d;
        n /= 10;
    }
    *out = r;
    return 0;
}

int main(void) {
    int tests[5];
    int i, r;
    tests[0] = 1234; tests[1] = -560; tests[2] = 1463847412;
    tests[3] = 1000000003; tests[4] = INT_MIN;
    for (i = 0; i < 5; i++) {
        if (reverse_digits(tests[i], &r) == 0)
            printf("%d -> %d\n", tests[i], r);
        else
            printf("%d -> does not fit\n", tests[i]);
    }
    return 0;
}
