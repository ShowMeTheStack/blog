#include <stdio.h>
#include <string.h>

#define MAXS 40

/* t[i][j] = fewest edits that turn the first i letters
   of x into the first j letters of y. An edit is one
   insert, one delete or one replace of a letter. */
int edit_distance(const char *x, const char *y)
{
    int t[MAXS + 1][MAXS + 1];
    int m = (int)strlen(x), n = (int)strlen(y);
    int i, j, best;
    for (i = 0; i <= m; i++)
        t[i][0] = i;
    for (j = 0; j <= n; j++)
        t[0][j] = j;
    for (i = 1; i <= m; i++)
        for (j = 1; j <= n; j++)
            if (x[i - 1] == y[j - 1])
                t[i][j] = t[i - 1][j - 1];
            else {
                best = t[i - 1][j - 1];
                if (t[i - 1][j] < best)
                    best = t[i - 1][j];
                if (t[i][j - 1] < best)
                    best = t[i][j - 1];
                t[i][j] = best + 1;
            }
    return t[m][n];
}

int main(void)
{
    printf("%d\n", edit_distance("CASTLE", "CRATES"));
    return 0;
}
