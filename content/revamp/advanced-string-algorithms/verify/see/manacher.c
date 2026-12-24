#include <stdio.h>
#include <string.h>

/* t = "#s0#s1#...#" has length 2n + 1; read it without building it */
static char at(const char *s, int x) { return x % 2 ? s[x / 2] : '#'; }

/* p[x] = radius of the longest palindrome of t centred at x */
void manacher(const char *s, int n, int p[])
{
    int m = 2 * n + 1, c = 0, r = 0, i, j, k;
    for (i = 0; i < m; i++) {
        k = 0;
        if (i < r) {                 /* inside: start from the mirror */
            j = 2 * c - i;
            k = p[j] < r - i ? p[j] : r - i;
        }
        while (i - k - 1 >= 0 && i + k + 1 < m
               && at(s, i - k - 1) == at(s, i + k + 1))
            k++;
        p[i] = k;
        if (i + k > r) {             /* reaches further right: new centre */
            c = i;
            r = i + k;
        }
    }
}

int main(void)
{
    const char *s = "ababcba";
    int n = (int)strlen(s), p[15], x, best = 0;
    manacher(s, n, p);
    printf("p =");
    for (x = 0; x < 2 * n + 1; x++) {
        printf(" %d", p[x]);
        if (p[x] > p[best])
            best = x;
    }
    printf("\nlongest %.*s\n", p[best], s + (best - p[best]) / 2);
    return 0;
}
