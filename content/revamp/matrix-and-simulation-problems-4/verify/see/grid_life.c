#include <stdio.h>

/* Number of alive neighbours of (i, j): count the 3 x 3
   block around it (cells outside the grid are dead), then
   take away the cell itself. Reads only the OLD state:
   g % 2. */
static int alive_near(const int g[], int rows, int cols,
                      int i, int j)
{
    int r, c, n = 0;
    for (r = i - 1; r <= i + 1; r++)
        for (c = j - 1; c <= j + 1; c++)
            if (r >= 0 && r < rows
                && c >= 0 && c < cols)
                n += g[r * cols + c] % 2;
    return n - g[i * cols + j] % 2;
}

/* g is rows x cols, stored row by row, 1 = alive, 0 = dead.
   One generation, in place. While we work, a cell holds
   old + 2 * new: old = g % 2, new = g / 2. */
void grid_life(int g[], int rows, int cols)
{
    int i, j, n, old;
    for (i = 0; i < rows; i++)
        for (j = 0; j < cols; j++) {
            n = alive_near(g, rows, cols, i, j);
            old = g[i * cols + j] % 2;
            if (n == 3 || (old == 1 && n == 2))
                g[i * cols + j] += 2;
        }
    for (i = 0; i < rows * cols; i++)
        g[i] = g[i] / 2;
}

int main(void)
{
    int g[5][5] = {{0, 1, 0, 0, 0}, {0, 0, 1, 0, 0},
                   {1, 1, 1, 0, 0}, {0, 0, 0, 0, 0},
                   {0, 0, 0, 0, 0}};
    int i, j, t;
    for (t = 0; t < 2; t++) {
        grid_life(&g[0][0], 5, 5);
        printf("generation %d\n", t + 1);
        for (i = 0; i < 5; i++) {
            for (j = 0; j < 5; j++)
                printf(j ? " %d" : "%d", g[i][j]);
            printf("\n");
        }
    }
    return 0;
}
