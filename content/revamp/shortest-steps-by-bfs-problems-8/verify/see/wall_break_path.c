#include <stdio.h>

#define MAXR 10
#define MAXC 10
#define MAXK 10
#define MAXQ (MAXR * MAXC * (MAXK + 1))

static const int dr[4] = {-1, 1, 0, 0};
static const int dc[4] = {0, 0, -1, 1};

/* g[r][c] is 0 (open) or 1 (a wall); both corners are
   open. Fewest steps (up, down, left, right) from the top
   left corner to the bottom right corner when you may walk
   through at most k walls. A state is (row, column, walls
   broken so far); dist[r][c][b] is its BFS distance, -1 if
   not reached. Returns the fewest steps, or -1. */
int wall_break_path(int rows, int cols,
                    int g[][MAXC], int k)
{
    static int dist[MAXR][MAXC][MAXK + 1];
    static int qr[MAXQ], qc[MAXQ], qb[MAXQ];
    int head = 0, tail = 0, r, c, b, d, nr, nc, nb;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            for (b = 0; b <= k; b++)
                dist[r][c][b] = -1;
    dist[0][0][0] = 0;
    qr[tail] = 0;
    qc[tail] = 0;
    qb[tail++] = 0;
    while (head < tail) {
        r = qr[head];
        c = qc[head];
        b = qb[head++];
        if (r == rows - 1 && c == cols - 1)
            return dist[r][c][b];
        for (d = 0; d < 4; d++) {
            nr = r + dr[d];
            nc = c + dc[d];
            if (nr < 0 || nr >= rows
                || nc < 0 || nc >= cols)
                continue;
            nb = b + g[nr][nc];
            if (nb > k || dist[nr][nc][nb] >= 0)
                continue;
            dist[nr][nc][nb] = dist[r][c][b] + 1;
            qr[tail] = nr;
            qc[tail] = nc;
            qb[tail++] = nb;
        }
    }
    return -1;
}

int main(void)
{
    int g[MAXR][MAXC] = {
        {0, 1, 0, 0, 0},
        {0, 1, 0, 1, 0},
        {0, 0, 0, 1, 0}
    };
    printf("k = 1: %d steps\n", wall_break_path(3, 5, g, 1));
    printf("k = 0: %d steps\n", wall_break_path(3, 5, g, 0));
    g[2][1] = 1;
    printf("(2,1) walled, k = 0: %d steps\n",
           wall_break_path(3, 5, g, 0));
    return 0;
}
