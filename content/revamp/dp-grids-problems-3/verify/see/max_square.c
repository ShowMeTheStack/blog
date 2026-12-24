#include <stdio.h>

#define MAXC 20

/* area of the largest square made only of 1s;
   side[r][c] = side of the largest such square
   whose bottom-right corner is cell (r, c) */
int max_square(int rows, int cols, int g[][MAXC])
{
    int side[MAXC][MAXC], r, c, m, best = 0;

    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++) {
            if (g[r][c] == 0)
                side[r][c] = 0;
            else if (r == 0 || c == 0)
                side[r][c] = 1;
            else {
                m = side[r - 1][c];
                if (side[r][c - 1] < m)
                    m = side[r][c - 1];
                if (side[r - 1][c - 1] < m)
                    m = side[r - 1][c - 1];
                side[r][c] = m + 1;
            }
            if (side[r][c] > best)
                best = side[r][c];
        }
    return best * best;
}

int main(void)
{
    int g[MAXC][MAXC] = {
        {1, 1, 0, 1, 1},
        {1, 1, 1, 1, 1},
        {0, 1, 1, 1, 1},
        {1, 1, 1, 1, 0}
    };
    int ring[MAXC][MAXC] = {
        {1, 1, 1},
        {1, 0, 1},
        {1, 1, 1}
    };
    int zero[MAXC][MAXC] = {
        {0, 0},
        {0, 0}
    };

    printf("example 4 x 5: %d\n", max_square(4, 5, g));
    printf("3 x 3 ring of 1s: %d\n", max_square(3, 3, ring));
    printf("2 x 2 all 0: %d\n", max_square(2, 2, zero));
    return 0;
}
