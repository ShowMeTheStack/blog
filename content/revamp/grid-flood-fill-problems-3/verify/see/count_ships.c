#include <stdio.h>

#define MAXR 10
#define MAXC 10

/* g[r][c] is 1 for a ship cell, 0 for water. Every
   ship is a straight line of cells, 1 x k or k x 1,
   and two ships never touch (up, down, left, right).
   Counts the ships in one pass with no extra memory:
   a ship is counted at its first cell, the one with
   no ship cell above it and none to its left. */
int count_ships(int rows, int cols, int g[][MAXC])
{
    int r, c, count = 0;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            if (g[r][c]
                && (r == 0 || !g[r - 1][c])
                && (c == 0 || !g[r][c - 1]))
                count++;
    return count;
}

int main(void)
{
    int g[MAXR][MAXC] = {
        {1, 0, 0, 1, 0, 0},
        {1, 0, 0, 1, 0, 1},
        {1, 0, 0, 0, 0, 0},
        {0, 0, 1, 1, 1, 0}
    };
    printf("%d ships\n", count_ships(4, 6, g));
    return 0;
}
