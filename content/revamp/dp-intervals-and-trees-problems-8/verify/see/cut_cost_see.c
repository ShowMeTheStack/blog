#include <stdio.h>

#define MAXM 6

/* A stick of length n is cut at the m distinct marks
   cuts[0..m-1] (any order, each in 1..n-1). A cut costs
   the length of the piece it cuts. Returns the least
   total cost over all orders of the cuts. */
int cut_cost(int n, const int cuts[], int m)
{
    int c[MAXM + 2], dp[MAXM + 2][MAXM + 2];
    int i, j, k, len, t, best;

    /* c = 0, the marks sorted, then n */
    c[0] = 0;
    for (i = 1; i <= m; i++) {
        t = cuts[i - 1];
        for (j = i - 1; j >= 1 && c[j] > t; j--)
            c[j + 1] = c[j];
        c[j + 1] = t;
    }
    c[m + 1] = n;

    for (i = 0; i <= m; i++)
        dp[i][i + 1] = 0;
    for (len = 2; len <= m + 1; len++)
        for (i = 0; i + len <= m + 1; i++) {
            j = i + len;
            best = -1;
            for (k = i + 1; k < j; k++) {
                t = dp[i][k] + dp[k][j];
                if (best < 0 || t < best)
                    best = t;
            }
            dp[i][j] = best + c[j] - c[i];
        }
    return dp[0][m + 1];
}

int main(void)
{
    int cuts[] = {9, 3, 5, 10};

    printf("least cost %d\n", cut_cost(12, cuts, 4));
    return 0;
}
