#include <stdio.h>
#include <string.h>

/* s = a + b for decimal strings; s has room enough */
void add_strings(const char *a, const char *b, char *s)
{
    int i = (int)strlen(a) - 1, j = (int)strlen(b) - 1;
    int k = 0, carry = 0, sum, lo, hi;
    char t;

    while (i >= 0 || j >= 0 || carry) {
        sum = carry;
        if (i >= 0)
            sum += a[i--] - '0';
        if (j >= 0)
            sum += b[j--] - '0';
        s[k++] = (char)('0' + sum % 10);
        carry = sum / 10;
    }
    s[k] = '\0';
    for (lo = 0, hi = k - 1; lo < hi; lo++, hi--) {
        t = s[lo];
        s[lo] = s[hi];
        s[hi] = t;
    }
}

int main(void)
{
    char s[80];

    add_strings("4968", "357", s);
    printf("4968 + 357 = %s\n", s);
    add_strings("99", "1", s);
    printf("99 + 1 = %s\n", s);
    return 0;
}
