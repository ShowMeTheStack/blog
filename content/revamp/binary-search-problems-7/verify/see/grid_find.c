#include <stdio.h>
#ifndef COLS
#define COLS 5
#endif

/* a has m rows and n columns (n <= COLS). Every row increases from
   left to right and every column increases from top to bottom.
   Looks for target; returns 1 and its row and column (from 0) in
   *r and *c, or returns 0. Starts at the top right corner. */
int grid_find(int a[][COLS], int m, int n,
              int target, int *r, int *c)
{
    int i = 0, j = n - 1;
    while (i < m && j >= 0) {
        if (a[i][j] == target) {
            *r = i;
            *c = j;
            return 1;
        }
        if (a[i][j] > target)
            j--; /* column j is out */
        else
            i++; /* row i is out */
    }
    return 0;
}

int main(void)
{
    int a[5][COLS] = {{2, 5, 9, 14, 20}, {4, 8, 12, 18, 23},
                      {7, 11, 15, 21, 27}, {10, 16, 19, 25, 31},
                      {13, 22, 26, 30, 36}};
    int r, c;
    if (grid_find(a, 5, 5, 19, &r, &c))
        printf("found at row %d, column %d\n", r, c);
    else
        printf("not found\n");
    if (grid_find(a, 5, 5, 17, &r, &c))
        printf("found at row %d, column %d\n", r, c);
    else
        printf("not found\n");
    return 0;
}
