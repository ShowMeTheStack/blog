#include <stdio.h>

#define MAXC 20

/* paths top-left to bottom-right, right or down */
int grid_paths(int rows, int cols)
{
    int row[MAXC], r, c;

    /* top row: 1 way into each cell */
    for (c = 0; c < cols; c++)
        row[c] = 1;
    /* row[c] is above, row[c - 1] is left */
    for (r = 1; r < rows; r++)
        for (c = 1; c < cols; c++)
            row[c] += row[c - 1];
    return row[cols - 1];
}

int main(void)
{
    printf("grid_paths(3, 4) = %d\n", grid_paths(3, 4));
    printf("grid_paths(1, 5) = %d\n", grid_paths(1, 5));
    printf("grid_paths(7, 3) = %d\n", grid_paths(7, 3));
    printf("grid_paths(10, 10) = %d\n", grid_paths(10, 10));
    return 0;
}
