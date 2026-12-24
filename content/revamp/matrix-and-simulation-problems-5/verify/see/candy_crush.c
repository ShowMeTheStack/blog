#include <stdio.h>
#include <stdlib.h>

/* If the 3 cells b[p], b[p + step], b[p + 2 * step] hold
   the same candy (ignoring the sign), turn all 3 negative.
   step is 1 along a row and cols down a column. */
static void mark3(int b[], int p, int step)
{
    int v = abs(b[p]);
    if (v != 0 && abs(b[p + step]) == v
        && abs(b[p + 2 * step]) == v) {
        b[p] = -v;
        b[p + step] = -v;
        b[p + 2 * step] = -v;
    }
}

/* b is rows x cols, stored row by row (b[i * cols + j]).
   0 = empty, 1, 2, 3 ... = kinds of candy. Marks (makes
   negative) every candy that lies in a run of 3 or more
   equal candies, along a row or down a column.
   Returns how many candies are marked. */
static int mark_runs(int b[], int rows, int cols)
{
    int i, j, count = 0;
    for (i = 0; i < rows; i++)
        for (j = 0; j + 2 < cols; j++)
            mark3(b, i * cols + j, 1);
    for (i = 0; i + 2 < rows; i++)
        for (j = 0; j < cols; j++)
            mark3(b, i * cols + j, cols);
    for (i = 0; i < rows * cols; i++)
        if (b[i] < 0)
            count++;
    return count;
}

/* Gravity: in every column the candies that are still
   positive slide down, the marked ones vanish, and the
   cells left at the top become 0. */
static void drop(int b[], int rows, int cols)
{
    int i, j, w;
    for (j = 0; j < cols; j++) {
        w = rows - 1;
        for (i = rows - 1; i >= 0; i--)
            if (b[i * cols + j] > 0) {
                b[w * cols + j] = b[i * cols + j];
                w--;
            }
        while (w >= 0) {
            b[w * cols + j] = 0;
            w--;
        }
    }
}

/* Crushes and drops until nothing more can be crushed.
   Returns the number of rounds that crushed something. */
int candy_crush(int b[], int rows, int cols)
{
    int rounds = 0;
    while (mark_runs(b, rows, cols) > 0) {
        drop(b, rows, cols);
        rounds++;
    }
    return rounds;
}

int main(void)
{
    int b[5][5] = {{3, 1, 4, 3, 3}, {2, 2, 1, 3, 2},
                   {4, 4, 4, 4, 3}, {1, 2, 1, 4, 4},
                   {4, 1, 1, 4, 4}};
    int i, j, r;
    r = candy_crush(&b[0][0], 5, 5);
    printf("rounds %d\n", r);
    for (i = 0; i < 5; i++) {
        for (j = 0; j < 5; j++)
            printf(j ? " %d" : "%d", b[i][j]);
        printf("\n");
    }
    return 0;
}
