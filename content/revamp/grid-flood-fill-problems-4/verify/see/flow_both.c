#include <stdio.h>

#define MAXR 10
#define MAXC 10

static const int dr[4] = {-1, 1, 0, 0};
static const int dc[4] = {0, 0, -1, 1};

/* Fills reach[][] with 1 for every cell from which
   water can run to the sea at the grid's edge:
   which 0 is the sea along the top row and left
   column, which 1 the sea along the bottom row and
   right column. Starts from all the edge cells at
   once and walks UPHILL (to equal or higher cells). */
static void spread(int rows, int cols, int h[][MAXC],
                   int reach[][MAXC], int which)
{
    int qr[MAXR * MAXC], qc[MAXR * MAXC];
    int head = 0, tail = 0, r, c, d, nr, nc;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++) {
            reach[r][c] = 0;
            if (which == 0 ? (r == 0 || c == 0)
                : (r == rows - 1 || c == cols - 1)) {
                reach[r][c] = 1;
                qr[tail] = r;
                qc[tail++] = c;
            }
        }
    while (head < tail) {
        r = qr[head];
        c = qc[head++];
        for (d = 0; d < 4; d++) {
            nr = r + dr[d];
            nc = c + dc[d];
            if (nr >= 0 && nr < rows
                && nc >= 0 && nc < cols
                && !reach[nr][nc]
                && h[nr][nc] >= h[r][c]) {
                reach[nr][nc] = 1;
                qr[tail] = nr;
                qc[tail++] = nc;
            }
        }
    }
}

/* h[r][c] is the height of a cell. Water runs from
   a cell to a side neighbour of equal or lower
   height. Stores in out[k] = {r, c} the cells from
   which water can reach BOTH seas, in reading
   order. Returns how many. */
int flow_both(int rows, int cols, int h[][MAXC],
              int out[][2])
{
    int a[MAXR][MAXC], b[MAXR][MAXC], r, c, k = 0;
    spread(rows, cols, h, a, 0);
    spread(rows, cols, h, b, 1);
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            if (a[r][c] && b[r][c]) {
                out[k][0] = r;
                out[k][1] = c;
                k++;
            }
    return k;
}

int main(void)
{
    int h[MAXR][MAXC] = {
        {3, 3, 4, 5, 2},
        {3, 1, 2, 6, 4},
        {4, 5, 3, 2, 1},
        {2, 6, 2, 4, 3}
    };
    int out[MAXR * MAXC][2], k, i;
    k = flow_both(4, 5, h, out);
    for (i = 0; i < k; i++)
        printf("(%d,%d) ", out[i][0], out[i][1]);
    printf("\n%d cells\n", k);
    return 0;
}
