#include <stdio.h>
#include <string.h>

static void reverse(char d[], int lo, int hi)
{
    char t;
    while (lo < hi) {
        t = d[lo];
        d[lo] = d[hi];
        d[hi] = t;
        lo++;
        hi--;
    }
}

/* the smallest number bigger than n that uses exactly the digits of n;
   -1 when there is none, or when it does not fit in a 32 bit int */
int next_digits(int n)
{
    char d[12], t;
    int len = 0, i, j, m;
    while (n > 0) {                      /* digits, last digit first */
        d[len++] = (char)('0' + n % 10);
        n /= 10;
    }
    reverse(d, 0, len - 1);              /* first digit first */
    d[len] = '\0';
    i = len - 2;
    while (i >= 0 && d[i] >= d[i + 1])   /* the tail d[i+1..] falls */
        i--;
    if (i < 0)
        return -1;                       /* already the largest arrangement */
    j = len - 1;
    while (d[j] <= d[i])                 /* the smallest digit above d[i] */
        j--;
    t = d[i];
    d[i] = d[j];
    d[j] = t;
    reverse(d, i + 1, len - 1);          /* the tail becomes rising */
    if (len == 10 && strcmp(d, "2147483647") > 0)
        return -1;                       /* too big for a 32 bit int */
    m = 0;
    for (i = 0; i < len; i++)
        m = m * 10 + (d[i] - '0');
    return m;
}

int main(void)
{
    printf("%d -> %d\n", 435762, next_digits(435762));
    printf("%d -> %d\n", 54321, next_digits(54321));
    printf("%d -> %d\n", 1999999999, next_digits(1999999999));
    return 0;
}
