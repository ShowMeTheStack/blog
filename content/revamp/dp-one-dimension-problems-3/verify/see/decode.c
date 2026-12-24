#include <stdio.h>
#include <string.h>

/* ways to read digits as letters, 1 is A, 26 is Z */
int decode(const char *s)
{
    int n = (int)strlen(s), prev1 = 1, prev2 = 0;
    int now, v, i;
    /* prev1: ways for i-1 digits, prev2: for i-2 */

    for (i = 1; i <= n; i++) {
        now = 0;
        if (s[i - 1] != '0')    /* digit alone */
            now += prev1;
        if (i >= 2) {           /* last two digits */
            v = (s[i - 2] - '0') * 10
                + (s[i - 1] - '0');
            if (v >= 10 && v <= 26)
                now += prev2;
        }
        prev2 = prev1;
        prev1 = now;
    }
    return prev1;
}

int main(void)
{
    printf("decode(11106) = %d\n", decode("11106"));
    printf("decode(226) = %d\n", decode("226"));
    printf("decode(06) = %d\n", decode("06"));
    printf("decode(100) = %d\n", decode("100"));
    return 0;
}
