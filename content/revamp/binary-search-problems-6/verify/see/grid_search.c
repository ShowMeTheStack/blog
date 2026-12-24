#include <stdio.h>

/* g holds rows x cols values, row after row, so cell
   (i, j) is g[i * cols + j]. Every row is sorted, and each
   row starts above the end of the row before it. Read row
   by row, the grid is one sorted line of rows * cols
   values. Finds key: returns 1 and fills *r, *c, else 0. */
int grid_search(const int g[], int rows, int cols,
                int key, int *r, int *c)
{
    int lo = 0, hi = rows * cols - 1, mid, i, j;
    while (lo <= hi) {
        mid = lo + (hi - lo) / 2;
        i = mid / cols;    /* row */
        j = mid % cols;    /* column */
        if (g[i * cols + j] == key) {
            *r = i;
            *c = j;
            return 1;
        }
        if (g[i * cols + j] < key)
            lo = mid + 1;
        else
            hi = mid - 1;
    }
    return 0;
}

int main(void)
{
    int g[] = {2, 5, 8, 12,
               15, 17, 21, 26,
               30, 33, 38, 44};
    int r, c, found;
    found = grid_search(g, 3, 4, 21, &r, &c);
    if (found)
        printf("21 found at row %d, column %d\n", r, c);
    found = grid_search(g, 3, 4, 20, &r, &c);
    if (!found)
        printf("20 is not in the grid\n");
    return 0;
}
