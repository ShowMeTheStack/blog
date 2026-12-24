/* flood_fill.c: repaint the region of equal colours around a start cell (4 directions) with a new colour. */
#include <stdio.h>

#define ROWS 4
#define COLS 5

/* paints every cell that can be reached from (r, c) through cells of colour `from`; returns how many cells it painted */
int fill(int *g, int rows, int cols,
         int r, int c, int from, int to)
{
    int count;
    if (r < 0 || r >= rows || c < 0 || c >= cols)
        return 0;                       /* off the grid */
    if (g[r * cols + c] != from)
        return 0;                       /* another colour, or already painted */
    g[r * cols + c] = to;
    count = 1;
    count += fill(g, rows, cols, r - 1, c, from, to);
    count += fill(g, rows, cols, r + 1, c, from, to);
    count += fill(g, rows, cols, r, c - 1, from, to);
    count += fill(g, rows, cols, r, c + 1, from, to);
    return count;
}

int flood(int *g, int rows, int cols,
          int r, int c, int color)
{
    int from = g[r * cols + c];
    if (from == color)                  /* nothing to do; without this test the recursion never ends */
        return 0;
    return fill(g, rows, cols, r, c, from, color);
}

void show(const int *g, int rows, int cols)
{
    int r, c;
    for (r = 0; r < rows; r++) {
        for (c = 0; c < cols; c++)
            printf("%d ", g[r * cols + c]);
        printf("\n");
    }
}

int main(void)
{
    int g[ROWS * COLS] = { 1, 1, 0, 0, 2,
                           1, 0, 0, 3, 0,
                           1, 1, 0, 3, 3,
                           2, 1, 0, 0, 0 };
    int n;
    printf("before\n");
    show(g, ROWS, COLS);
    n = flood(g, ROWS, COLS, 1, 2, 7);
    printf("after flood(1, 2, 7): %d cells painted\n", n);
    show(g, ROWS, COLS);
    return 0;
}
