#include <stdio.h>
#include <string.h>

#define MAXS 40

/* 1 if c can be made by merging a and b so that the
   letters of a keep their order and the letters of b
   keep theirs. t[i][j] = 1 when the first i letters
   of a and the first j letters of b make the first
   i + j letters of c. */
int interleave(const char *a, const char *b,
               const char *c)
{
    int t[MAXS + 1][MAXS + 1];
    int m = (int)strlen(a);
    int n = (int)strlen(b);
    int i, j, fa, fb;
    char ch;
    if ((int)strlen(c) != m + n)
        return 0;
    t[0][0] = 1;
    for (i = 0; i <= m; i++)
        for (j = 0; j <= n; j++) {
            if (i + j == 0)
                continue;
            ch = c[i + j - 1];
            fa = i > 0 && a[i - 1] == ch;
            fb = j > 0 && b[j - 1] == ch;
            t[i][j] = (fa && t[i - 1][j])
                   || (fb && t[i][j - 1]);
        }
    return t[m][n];
}

int main(void)
{
    int r1 = interleave("ABC", "ABD", "AABDBC");
    int r2 = interleave("ABC", "ABD", "DABCAB");
    printf("AABDBC: %s\n", r1 ? "yes" : "no");
    printf("DABCAB: %s\n", r2 ? "yes" : "no");
    return 0;
}
