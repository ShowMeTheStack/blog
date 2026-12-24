#include <stdio.h>

#define MAXC 20

/* routes top-left to bottom-right, right or down,
   never entering a blocked cell (g[r][c] == 1) */
int grid_blocked(int rows, int cols,
                 int g[][MAXC])
{
    int row[MAXC], r, c;

    for (c = 0; c < cols; c++)
        row[c] = 0;
    row[0] = 1;    /* the start cell, if free */
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++) {
            if (g[r][c] == 1)
                row[c] = 0;
            else if (c > 0)
                row[c] += row[c - 1];
        }
    return row[cols - 1];
}

int main(void)
{
    int g[MAXC][MAXC] = {
        {0, 0, 1, 0},
        {0, 0, 0, 0},
        {0, 1, 0, 0}
    };
    int h[MAXC][MAXC] = {
        {0, 0, 0, 0},
        {0, 0, 0, 0},
        {0, 0, 0, 0}
    };
    int k[MAXC][MAXC] = {
        {0, 0, 0, 0},
        {1, 0, 0, 0},
        {0, 0, 0, 0}
    };

    printf("example 3 x 4, 2 blocks: %d\n", grid_blocked(3, 4, g));
    printf("3 x 4, no blocks: %d\n", grid_blocked(3, 4, h));
    printf("3 x 4, cell (1, 0) blocked: %d\n", grid_blocked(3, 4, k));
    h[0][0] = 1;
    printf("3 x 4, start blocked: %d\n", grid_blocked(3, 4, h));
    return 0;
}
