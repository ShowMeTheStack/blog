#include <stdio.h>
#include <string.h>

#define MAXN 64
#define MAXM 64

/* Number of ways to pick letters of s, keeping
   their order, so that they spell t. ways[i][j] =
   the ways for the first i letters of s and the
   first j letters of t. */
unsigned long count_sub(const char *s,
                        const char *t)
{
    unsigned long ways[MAXN + 1][MAXM + 1];
    int n = (int)strlen(s), m = (int)strlen(t), i, j;
    for (j = 0; j <= m; j++)
        ways[0][j] = (j == 0);
    for (i = 1; i <= n; i++) {
        ways[i][0] = 1;
        for (j = 1; j <= m; j++) {
            ways[i][j] = ways[i - 1][j];
            if (s[i - 1] == t[j - 1])
                ways[i][j] += ways[i - 1][j - 1];
        }
    }
    return ways[n][m];
}

int main(void)
{
    printf("%lu\n", count_sub("banana", "ana"));
    return 0;
}
