#include <stdio.h>

/* Writes the decimal digits of run at s[w..] and
   returns the position after them. */
static int put_count(char s[], int w, int run)
{
    char digits[10];
    int len = 0;
    while (run > 0) {
        digits[len++] = (char)('0' + run % 10);
        run /= 10;
    }
    while (len > 0)
        s[w++] = digits[--len];
    return w;
}

/* Replaces every run of equal characters in s[0..n-1]
   by the character and, when the run is longer than 1,
   its length in digits. In place; returns the new
   length. */
int compress(char s[], int n)
{
    int i = 0, w = 0;
    while (i < n) {
        char c = s[i];
        int run = 0;
        while (i < n && s[i] == c) {
            i++;
            run++;
        }
        s[w++] = c;
        if (run > 1)
            w = put_count(s, w, run);
    }
    return w;
}

int main(void)
{
    char s[] = "bbbaacdddd";
    int n = compress(s, 10), t;
    for (t = 0; t < n; t++)
        putchar(s[t]);
    printf("\n%d chars\n", n);
    return 0;
}
