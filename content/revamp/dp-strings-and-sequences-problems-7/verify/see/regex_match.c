#include <stdio.h>
#include <string.h>

#define MAXS 40

/* does pattern element e take the letter c? */
static int fits(char e, char c)
{
    return e == '.' || e == c;
}

/* 1 if the whole text s matches the pattern p. In p a
   dot takes any one letter, and a star means that the
   element before it may appear 0 or more times. A star
   never comes first and never follows a star.
   t[i][j] = 1 when the first i letters of s match the
   first j characters of p. */
int regex_match(const char *s, const char *p)
{
    int t[MAXS + 1][MAXS + 1];
    int n = (int)strlen(s);
    int m = (int)strlen(p);
    int i, j, star, ok;
    char e;
    for (i = 0; i <= n; i++)
        t[i][0] = (i == 0);
    for (i = 0; i <= n; i++)
        for (j = 1; j <= m; j++) {
            star = p[j - 1] == '*';
            e = star ? p[j - 2] : p[j - 1];
            ok = i > 0 && fits(e, s[i - 1]);
            if (star)
                t[i][j] = t[i][j - 2] ||
                    (ok && t[i - 1][j]);
            else
                t[i][j] = ok &&
                    t[i - 1][j - 1];
        }
    return t[n][m];
}

int main(void)
{
    int r1 = regex_match("BBD", "C*B*.");
    int r2 = regex_match("BBD", "C*BD");
    printf("C*B*. on BBD: %s\n", r1 ? "yes" : "no");
    printf("C*BD on BBD: %s\n", r2 ? "yes" : "no");
    return 0;
}
