#include <stdio.h>
#include <string.h>

/* s has n brackets, n / 2 of them '[' and
   n / 2 of them ']'. One swap exchanges any
   2 characters of s. Returns the fewest
   swaps that make s balanced. */
int bracket_swaps(const char s[], int n)
{
    int bal = 0, worst = 0, i;
    for (i = 0; i < n; i++) {
        if (s[i] == '[')
            bal++;
        else
            bal--;
        if (bal < worst)
            worst = bal;
    }
    return (1 - worst) / 2;
}

int main(void)
{
    const char *a = "]][[]]][[[";
    const char *b = "[[]]";
    const char *c = "]][[";
    printf("%s: minimum swaps %d\n", a,
        bracket_swaps(a, (int)strlen(a)));
    printf("%s: minimum swaps %d\n", b,
        bracket_swaps(b, (int)strlen(b)));
    printf("%s: minimum swaps %d\n", c,
        bracket_swaps(c, (int)strlen(c)));
    return 0;
}
