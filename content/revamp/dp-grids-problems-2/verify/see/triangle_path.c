#include <stdio.h>

#define MAXR 20

/* cheapest path from the top of a triangle to
   its bottom row; each step goes to one of the
   2 numbers below: same column, or one right */
int triangle_path(int n, int t[][MAXR])
{
    int best[MAXR], i, j, m;

    for (j = 0; j < n; j++)      /* bottom row */
        best[j] = t[n - 1][j];
    for (i = n - 2; i >= 0; i--)
        for (j = 0; j <= i; j++) {
            m = best[j];
            if (best[j + 1] < m)
                m = best[j + 1];
            best[j] = t[i][j] + m;
        }
    return best[0];
}

int main(void)
{
    int t[MAXR][MAXR] = {
        {5},
        {7, 3},
        {1, 9, 9},
        {4, 2, 8, 8}
    };
    int u[MAXR][MAXR] = {
        {1},
        {4, 3}
    };
    int one[MAXR][MAXR] = {
        {8}
    };

    printf("example, 4 rows: %d\n", triangle_path(4, t));
    printf("2 rows [1; 4 3]: %d\n", triangle_path(2, u));
    printf("1 row [8]: %d\n", triangle_path(1, one));
    return 0;
}
