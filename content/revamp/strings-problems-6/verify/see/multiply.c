/* p = a * b for decimal digit strings of any length.
   Digit i of a times digit j of b lands in cell i + j + 1
   of n + m cells (counted from the left); every product is
   added into its cell, then one carry pass runs from the
   right, and leading zeros are dropped (but "0" stays). */
#include <stdio.h>
#include <string.h>

#define MAXD 256

void multiply(const char *a, const char *b, char *p)
{
    int n = (int)strlen(a), m = (int)strlen(b);
    int cell[MAXD], i, j, k, start;

    for (k = 0; k < n + m; k++)
        cell[k] = 0;
    for (i = n - 1; i >= 0; i--) {
        int da = a[i] - '0';
        for (j = m - 1; j >= 0; j--)
            cell[i + j + 1] += da * (b[j] - '0');
    }
    for (k = n + m - 1; k > 0; k--) {
        cell[k - 1] += cell[k] / 10;
        cell[k] %= 10;
    }
    start = 0;
    while (start < n + m - 1 && cell[start] == 0)
        start++;
    for (k = start; k < n + m; k++)
        *p++ = (char)('0' + cell[k]);
    *p = '\0';
}

int main(void)
{
    char p[128];

    multiply("246", "73", p);
    printf("246 * 73 = %s\n", p);
    multiply("99", "99", p);
    printf("99 * 99 = %s\n", p);
    multiply("123456789123456789", "987654321987654321", p);
    printf("123456789123456789 * 987654321987654321 = %s\n", p);
    return 0;
}
