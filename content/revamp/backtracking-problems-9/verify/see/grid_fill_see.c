#include <stdio.h>

unsigned long fill_calls;                 /* calls made, for the cost slide */

/* bit d of rows_used[r] is set when digit d is already in row r;
   the same for columns and for the 9 boxes of 3 x 3 cells */
static int rows_used[9], cols_used[9], boxes_used[9];

/* fill the blanks from cell pos on; 1 when done */
static int fill(int g[9][9], int pos)
{
    int r, c, b, d, taken;
    fill_calls++;
    while (pos < 81 && g[pos / 9][pos % 9] != 0)
        pos++;                          /* a given */
    if (pos == 81) return 1;            /* no blank left */
    r = pos / 9;
    c = pos % 9;
    b = r / 3 * 3 + c / 3;              /* the box */
    taken = rows_used[r] | cols_used[c] | boxes_used[b];
    for (d = 1; d <= 9; d++) {
        if (taken >> d & 1) continue;   /* d clashes */
        g[r][c] = d;                    /* choose */
        rows_used[r] |= 1 << d;
        cols_used[c] |= 1 << d;
        boxes_used[b] |= 1 << d;
        if (fill(g, pos + 1)) return 1; /* explore */
        g[r][c] = 0;                    /* un-choose */
        rows_used[r] &= ~(1 << d);
        cols_used[c] &= ~(1 << d);
        boxes_used[b] &= ~(1 << d);
    }
    return 0;                           /* no digit fits */
}

/* take in the given digits: 1 if they do not clash, else 0 */
int setup(int g[9][9])
{
    int r, c, d, b;
    for (r = 0; r < 9; r++)
        rows_used[r] = cols_used[r] = boxes_used[r] = 0;
    for (r = 0; r < 9; r++)
        for (c = 0; c < 9; c++) {
            d = g[r][c];
            if (d == 0)
                continue;
            b = r / 3 * 3 + c / 3;
            if (d < 0 || d > 9
                || ((rows_used[r] | cols_used[c] | boxes_used[b]) >> d & 1))
                return 0;                 /* bad digit or a clash */
            rows_used[r] |= 1 << d;
            cols_used[c] |= 1 << d;
            boxes_used[b] |= 1 << d;
        }
    fill_calls = 0;
    return 1;
}

int main(void)
{
    int puzzle[9][9] = {{2, 9, 0, 0, 1, 0, 0, 0, 8},
                        {8, 5, 3, 9, 2, 7, 4, 6, 1},
                        {1, 6, 4, 5, 8, 3, 7, 9, 2},
                        {9, 4, 2, 3, 6, 1, 8, 7, 5},
                        {6, 3, 1, 7, 5, 8, 2, 4, 9},
                        {5, 7, 8, 0, 9, 2, 1, 3, 0},
                        {4, 1, 9, 8, 3, 0, 5, 2, 7},
                        {7, 2, 0, 1, 4, 9, 6, 8, 3},
                        {3, 8, 6, 2, 0, 5, 9, 1, 4}};
    int ok;
    ok = setup(puzzle);
    ok = ok && fill(puzzle, 0);
    printf("solved %d after %lu calls, row 0 is", ok, fill_calls);
    printf(" %d %d %d %d %d %d %d %d %d\n", puzzle[0][0], puzzle[0][1], puzzle[0][2], puzzle[0][3],
           puzzle[0][4], puzzle[0][5], puzzle[0][6], puzzle[0][7], puzzle[0][8]);
    return 0;
}
