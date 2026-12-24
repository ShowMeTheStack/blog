#include <stdio.h>

/* m is a matrix of rows x cols numbers stored
   row by row. Writes its numbers to out along the
   diagonals: start at the top left, go up and
   to the right, then down and to the left, and
   so on, bouncing off the walls. */
void diagonal_walk(const int *m, int rows,
                   int cols, int out[])
{
    int r = 0, c = 0, up = 1, k;
    for (k = 0; k < rows * cols; k++) {
        out[k] = m[r * cols + c];
        if (up && c == cols - 1) {  /* right wall */
            r++; up = 0;
        } else if (up && r == 0) {  /* top wall */
            c++; up = 0;
        } else if (up) {
            r--; c++;
        } else if (r == rows - 1) { /* bottom wall */
            c++; up = 1;
        } else if (c == 0) {        /* left wall */
            r++; up = 1;
        } else {
            r++; c--;
        }
    }
}

int main(void)
{
    int m[12] = {11, 12, 13, 14, 21, 22,
                 23, 24, 31, 32, 33, 34};
    int out[12], k;
    diagonal_walk(m, 3, 4, out);
    for (k = 0; k < 12; k++)
        printf("%d%s", out[k], k < 11 ? " " : "\n");
    return 0;
}
