#include <stdio.h>
#include <string.h>

#define MAXN 64
#define MAXM 64

/* Does pattern p match the whole text s? '?' stands
   for any one letter and '*' for any run of letters,
   even none. ok[i][j] = 1 when the first i letters
   of s match the first j letters of p. */
int wildcard(const char *s, const char *p)
{
    int ok[MAXN + 1][MAXM + 1];
    int n = (int)strlen(s), m = (int)strlen(p), i, j;
    ok[0][0] = 1;
    for (j = 1; j <= m; j++)
        ok[0][j] = p[j - 1] == '*' && ok[0][j - 1];
    for (i = 1; i <= n; i++) {
        ok[i][0] = 0;
        for (j = 1; j <= m; j++) {
            if (p[j - 1] == '*')
                ok[i][j] = ok[i][j - 1]
                    || ok[i - 1][j];
            else if (p[j - 1] == '?'
                     || p[j - 1] == s[i - 1])
                ok[i][j] = ok[i - 1][j - 1];
            else
                ok[i][j] = 0;
        }
    }
    return ok[n][m];
}

int main(void)
{
    printf("a*?b matches abcab: %s\n",
           wildcard("abcab", "a*?b") ? "yes" : "no");
    printf("a*c matches abcab: %s\n",
           wildcard("abcab", "a*c") ? "yes" : "no");
    return 0;
}
