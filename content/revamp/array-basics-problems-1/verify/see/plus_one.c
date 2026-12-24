#include <stdio.h>

/* d[0..n-1] are the digits of a number, most significant first (no
   leading zero, n >= 1). Adds 1 in place and returns the new length:
   n, or n + 1 when every digit was 9. d must have room for n + 1. */
int plus_one(int d[], int n)
{
    int i;
    for (i = n - 1; i >= 0; i--) {
        if (d[i] < 9) {
            d[i]++;
            return n;   /* no carry left */
        }
        d[i] = 0;   /* 9 + 1: write 0, carry */
    }
    d[0] = 1;   /* all were 9: now all 0 */
    d[n] = 0;
    return n + 1;
}

static void show_digits(const int d[], int n)
{
    int i;
    for (i = 0; i < n; i++)
        printf("%d", d[i]);
    printf("\n");
}

int main(void)
{
    int a[4] = {3, 9, 9};
    int b[4] = {9, 9, 9};
    int len;
    len = plus_one(a, 3);
    show_digits(a, len);
    len = plus_one(b, 3);
    show_digits(b, len);
    return 0;
}
