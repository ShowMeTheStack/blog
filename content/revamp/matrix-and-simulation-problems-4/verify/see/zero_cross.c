#include <stdio.h>

/* m is rows x cols, stored row by row (m[i * cols + j]).
   Every cell that is 0 turns its whole row and its whole
   column into 0. The first row and the first column hold
   the flags, so no extra array is needed. */
void zero_cross(int m[], int rows, int cols)
{
    int i, j, row0 = 0, col0 = 0;
    if (rows <= 0 || cols <= 0)
        return;
    for (j = 0; j < cols; j++)
        if (m[j] == 0)
            row0 = 1;
    for (i = 0; i < rows; i++)
        if (m[i * cols] == 0)
            col0 = 1;
    for (i = 1; i < rows; i++)
        for (j = 1; j < cols; j++)
            if (m[i * cols + j] == 0) {
                m[i * cols] = 0;
                m[j] = 0;
            }
    for (i = 1; i < rows; i++)
        for (j = 1; j < cols; j++)
            if (m[i * cols] == 0 || m[j] == 0)
                m[i * cols + j] = 0;
    if (row0)
        for (j = 0; j < cols; j++)
            m[j] = 0;
    if (col0)
        for (i = 0; i < rows; i++)
            m[i * cols] = 0;
}

int main(void)
{
    int a[3][4] = {{3, 8, 0, 6}, {2, 5, 7, 4}, {9, 0, 1, 3}};
    int i, j;
    zero_cross(&a[0][0], 3, 4);
    for (i = 0; i < 3; i++) {
        for (j = 0; j < 4; j++)
            printf(j ? " %d" : "%d", a[i][j]);
        printf("\n");
    }
    return 0;
}
