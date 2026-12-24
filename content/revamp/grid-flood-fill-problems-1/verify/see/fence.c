/* fence.c: length of fence needed around all the land (a side of a land cell that touches water or the outside of the grid). */
#include <stdio.h>

#define ROWS 4
#define COLS 5

int fence(const int *g, int rows, int cols)
{
    int r, c, i, land = 0, shared = 0;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++) {
            i = r * cols + c;
            if (g[i] == 1) {
                land++;
                if (r > 0 && g[i - cols] == 1)
                    shared++;           /* land above */
                if (c > 0 && g[i - 1] == 1)
                    shared++;           /* land on the left */
            }
        }
    return 4 * land - 2 * shared;
}

int main(void)
{
    int g[ROWS * COLS] = { 1, 1, 0, 0, 0,
                           0, 1, 1, 1, 0,
                           0, 1, 0, 1, 0,
                           0, 1, 1, 1, 0 };
    printf("fence = %d\n", fence(g, ROWS, COLS));
    return 0;
}
