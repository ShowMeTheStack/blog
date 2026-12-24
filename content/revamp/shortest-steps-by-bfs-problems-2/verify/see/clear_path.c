/* clear_path.c: fewest cells on a path from the top left corner to the bottom right corner of a square board, moving to
   any of the 8 touching cells, through open cells only. BFS on the grid with 8 neighbours. */
#include <stdio.h>

#define MAXR 10
#define MAXC 10

static const int dr[8] = {-1, -1, -1, 0, 0, 1, 1, 1};
static const int dc[8] = {-1, 0, 1, -1, 1, -1, 0, 1};

/* g[r][c] is 0 (open) or 1 (blocked), n rows by n columns.
   Returns the number of cells on a shortest path from
   (0,0) to (n-1,n-1) through open cells, both ends counted,
   moving to any of the 8 touching cells; -1 if no path. */
int clear_path(int n, int g[][MAXC])
{
    int dist[MAXR][MAXC], qr[MAXR * MAXC], qc[MAXR * MAXC];
    int head = 0, tail = 0, r, c, d, nr, nc;
    if (g[0][0] == 1 || g[n - 1][n - 1] == 1)
        return -1;
    for (r = 0; r < n; r++)
        for (c = 0; c < n; c++)
            dist[r][c] = -1;
    dist[0][0] = 1;
    qr[tail] = 0;
    qc[tail++] = 0;
    while (head < tail) {
        r = qr[head];
        c = qc[head++];
        if (r == n - 1 && c == n - 1)
            return dist[r][c];
        for (d = 0; d < 8; d++) {
            nr = r + dr[d];
            nc = c + dc[d];
            if (nr >= 0 && nr < n && nc >= 0 && nc < n
                && g[nr][nc] == 0 && dist[nr][nc] < 0) {
                dist[nr][nc] = dist[r][c] + 1;
                qr[tail] = nr;
                qc[tail++] = nc;
            }
        }
    }
    return -1;
}

int main(void)
{
    int g[MAXR][MAXC] = {
        {0, 0, 1, 0, 0},
        {1, 0, 1, 0, 1},
        {0, 0, 0, 0, 0},
        {0, 1, 1, 1, 0},
        {0, 0, 1, 0, 0}
    };
    printf("cells on the shortest clear path: %d\n",
           clear_path(5, g));
    g[2][3] = 1;
    printf("with (2,3) blocked too: %d\n", clear_path(5, g));
    return 0;
}
