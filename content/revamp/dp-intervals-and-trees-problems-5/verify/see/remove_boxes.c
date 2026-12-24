#include <stdio.h>

#define MAXN 100

static const int *a;
static int memo[MAXN][MAXN][MAXN];

/* Best score for boxes l..r when k more boxes of
   colour a[l] are glued on the left of l. */
static int go(int l, int r, int k)
{
    int best, m, t;
    if (l > r)
        return 0;
    if (memo[l][r][k] >= 0)
        return memo[l][r][k];
    best = (k + 1) * (k + 1) + go(l + 1, r, 0);
    for (m = l + 1; m <= r; m++) {
        if (a[m] == a[l]) {
            t = go(l + 1, m - 1, 0)
                + go(m, r, k + 1);
            if (t > best)
                best = t;
        }
    }
    memo[l][r][k] = best;
    return best;
}

static void reset(int n)
{
    int i, j, k;
    for (i = 0; i < n; i++)
        for (j = 0; j < n; j++)
            for (k = 0; k < n; k++)
                memo[i][j][k] = -1;
}

/* c[0..n-1] are the colours, 0 <= n <= MAXN. */
int remove_boxes(const int c[], int n)
{
    a = c;
    reset(n);
    return go(0, n - 1, 0);
}

int main(void)
{
    int c[] = {1, 2, 1, 3, 1, 2};
    printf("most points = %d\n", remove_boxes(c, 6));
    return 0;
}
