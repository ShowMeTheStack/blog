#include <stdio.h>

#define MAXC 20

/* cheapest route top-left to bottom-right, moving
   right or down, paying the cost of every cell */
int min_path(int rows, int cols,
             int g[][MAXC])
{
    int row[MAXC], r, c, m;

    row[0] = g[0][0];
    for (c = 1; c < cols; c++)
        row[c] = row[c - 1] + g[0][c];
    for (r = 1; r < rows; r++) {
        row[0] += g[r][0];
        for (c = 1; c < cols; c++) {
            m = row[c];          /* above */
            if (row[c - 1] < m)
                m = row[c - 1];  /* left */
            row[c] = m + g[r][c];
        }
    }
    return row[cols - 1];
}

int main(void)
{
    int g[MAXC][MAXC] = {
        {1, 3, 1, 8},
        {1, 5, 1, 1},
        {4, 2, 1, 1}
    };
    int h[MAXC][MAXC] = {
        {7, 7, 7},
        {7, 7, 7},
        {7, 7, 7}
    };
    int one[MAXC][MAXC] = {
        {9}
    };

    printf("example 3 x 4: %d\n", min_path(3, 4, g));
    printf("3 x 3, every cell 7: %d\n", min_path(3, 3, h));
    printf("1 x 1 [9]: %d\n", min_path(1, 1, one));
    return 0;
}
