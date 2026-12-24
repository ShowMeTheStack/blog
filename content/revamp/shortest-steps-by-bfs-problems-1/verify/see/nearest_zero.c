#include <stdio.h>

#define MAXR 10
#define MAXC 10

static const int dr[4] = {-1, 1, 0, 0};
static const int dc[4] = {0, 0, -1, 1};

/* g[r][c] is 0 or 1. Writes into dist[r][c] the fewest
   steps (up, down, left, right) from (r, c) to a cell
   that holds a 0; a 0 cell gets 0. One BFS that starts
   from every 0 at once. If the grid has no 0 at all,
   every cell keeps -1. */
void nearest_zero(int rows, int cols, int g[][MAXC],
                  int dist[][MAXC])
{
    int qr[MAXR * MAXC], qc[MAXR * MAXC];
    int head = 0, tail = 0, r, c, d, nr, nc;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++) {
            dist[r][c] = -1;
            if (g[r][c] == 0) {
                dist[r][c] = 0;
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
                && dist[nr][nc] < 0) {
                dist[nr][nc] = dist[r][c] + 1;
                qr[tail] = nr;
                qc[tail++] = nc;
            }
        }
    }
}

int main(void)
{
    int g[MAXR][MAXC] = {
        {1, 1, 1, 0, 1},
        {1, 1, 1, 1, 1},
        {0, 1, 1, 1, 1},
        {1, 1, 0, 1, 1}
    };
    int dist[MAXR][MAXC], r, c;
    nearest_zero(4, 5, g, dist);
    for (r = 0; r < 4; r++) {
        for (c = 0; c < 5; c++)
            printf(c ? " %d" : "%d", dist[r][c]);
        printf("\n");
    }
    return 0;
}
