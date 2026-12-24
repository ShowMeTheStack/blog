#include <stdio.h>

#define MAXR 10
#define MAXC 10

static const int dr[4] = {-1, 1, 0, 0};
static const int dc[4] = {0, 0, -1, 1};

/* g[r][c]: 0 empty, 1 fresh, 2 spoiled. Every minute
   each spoiled fruit spoils the fresh fruits next to
   it (up, down, left, right). Returns the minutes
   until nothing is fresh, or -1 if some fruit
   never spoils. */
int spoil_time(int rows, int cols, int g[][MAXC])
{
    int dist[MAXR][MAXC], qr[MAXR * MAXC];
    int qc[MAXR * MAXC], head = 0, tail = 0;
    int r, c, d, nr, nc, fresh = 0, last = 0;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++) {
            dist[r][c] = -1;
            if (g[r][c] == 2) {
                dist[r][c] = 0;
                qr[tail] = r;
                qc[tail++] = c;
            } else if (g[r][c] == 1)
                fresh++;
        }
    while (head < tail) {
        r = qr[head];
        c = qc[head++];
        for (d = 0; d < 4; d++) {
            nr = r + dr[d];
            nc = c + dc[d];
            if (nr >= 0 && nr < rows
                && nc >= 0 && nc < cols
                && g[nr][nc] == 1
                && dist[nr][nc] < 0) {
                dist[nr][nc] = dist[r][c] + 1;
                last = dist[nr][nc];
                fresh--;
                qr[tail] = nr;
                qc[tail++] = nc;
            }
        }
    }
    return fresh > 0 ? -1 : last;
}

int main(void)
{
    int g[MAXR][MAXC] = {
        {2, 0, 0, 0, 1},
        {1, 1, 0, 1, 2},
        {1, 1, 0, 0, 1}
    };
    printf("first grid: %d minutes\n", spoil_time(3, 5, g));
    g[1][0] = 0;
    printf("second grid: %d minutes\n", spoil_time(3, 5, g));
    return 0;
}
