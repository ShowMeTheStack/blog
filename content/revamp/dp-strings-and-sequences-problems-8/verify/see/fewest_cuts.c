#include <stdio.h>
#include <string.h>

#define MAXN 60

/* Fewest cuts so that every piece of s is a palindrome
   (reads the same backwards).
   pal[i][j] = 1 when s[i..j] is a palindrome: the two
   end letters agree and the inside is a palindrome.
   cut[k] = fewest cuts for the first k letters;
   cut[0] = -1 so that one whole piece costs 0 cuts. */
int fewest_cuts(const char *s)
{
    int pal[MAXN][MAXN];
    int cut[MAXN + 1];
    int n = (int)strlen(s);
    int i, j, k, len, in;
    for (len = 1; len <= n; len++)
        for (i = 0; i + len <= n; i++) {
            j = i + len - 1;
            in = len < 3 || pal[i + 1][j - 1];
            pal[i][j] = s[i] == s[j] && in;
        }
    cut[0] = -1;
    for (k = 1; k <= n; k++) {
        cut[k] = k - 1;
        for (i = 0; i < k; i++)
            if (pal[i][k - 1] &&
                cut[i] + 1 < cut[k])
                cut[k] = cut[i] + 1;
    }
    return n == 0 ? 0 : cut[n];
}

int main(void)
{
    printf("ABAAB: %d cut(s)\n", fewest_cuts("ABAAB"));
    printf("ABCD: %d cut(s)\n", fewest_cuts("ABCD"));
    return 0;
}
