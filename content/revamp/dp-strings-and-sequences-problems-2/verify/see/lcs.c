#include <stdio.h>
#include <string.h>

#define MAXS 40

/* t[i][j] = length of the longest common subsequence
   of the first i letters of x and the first j of y.
   If out is not NULL, one such subsequence is
   written there. Returns the length. */
int lcs(const char *x, const char *y, char *out)
{
    int t[MAXS + 1][MAXS + 1];
    int m = (int)strlen(x), n = (int)strlen(y);
    int i, j, k;
    for (i = 0; i <= m; i++)
        t[i][0] = 0;
    for (j = 0; j <= n; j++)
        t[0][j] = 0;
    for (i = 1; i <= m; i++)
        for (j = 1; j <= n; j++)
            if (x[i - 1] == y[j - 1])
                t[i][j] = t[i - 1][j - 1] + 1;
            else if (t[i - 1][j] >= t[i][j - 1])
                t[i][j] = t[i - 1][j];
            else
                t[i][j] = t[i][j - 1];
    if (out != NULL) {
        k = t[m][n];
        out[k] = '\0';
        i = m;
        j = n;
        while (i > 0 && j > 0)
            if (x[i - 1] == y[j - 1]) {
                out[--k] = x[i - 1];
                i--;
                j--;
            } else if (t[i - 1][j] >= t[i][j - 1])
                i--;
            else
                j--;
    }
    return t[m][n];
}

int main(void)
{
    char s[MAXS + 1];
    int len = lcs("PLANTED", "PLATES", s);
    printf("%d %s\n", len, s);
    return 0;
}
