#include <stdio.h>
#include <string.h>

#define MAXS 40

/* t[i][j] = length of the longest palindromic subsequence
   inside s[i..j]. Short pieces are solved first. */
int pal_subseq(const char *s)
{
    int t[MAXS + 2][MAXS + 2];
    int n = (int)strlen(s), i, j, len;
    for (i = 0; i <= n + 1; i++)
        for (j = 0; j <= n + 1; j++)
            t[i][j] = 0;
    for (i = 0; i < n; i++)
        t[i][i] = 1;
    for (len = 2; len <= n; len++)
        for (i = 0; i + len - 1 < n; i++) {
            j = i + len - 1;
            if (s[i] == s[j])
                t[i][j] = t[i + 1][j - 1] + 2;
            else if (t[i + 1][j] >= t[i][j - 1])
                t[i][j] = t[i + 1][j];
            else
                t[i][j] = t[i][j - 1];
        }
    return n == 0 ? 0 : t[0][n - 1];
}

int main(void)
{
    printf("%d\n", pal_subseq("CHARACTER"));
    return 0;
}
