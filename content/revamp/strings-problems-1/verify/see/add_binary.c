#include <stdio.h>
#include <string.h>

/* s = a + b for binary strings; s has room enough */
void add_binary(const char *a, const char *b, char *s)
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
        s[k++] = (char)('0' + sum % 2);
        carry = sum / 2;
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

    add_binary("1011", "111", s);
    printf("1011 + 111 = %s\n", s);
    add_binary("0", "0", s);
    printf("0 + 0 = %s\n", s);
    return 0;
}
