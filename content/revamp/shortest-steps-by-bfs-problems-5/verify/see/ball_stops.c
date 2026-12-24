#include <stdio.h>

#define MAXR 10
#define MAXC 10

static const int dr[4] = {-1, 1, 0, 0};
static const int dc[4] = {0, 0, -1, 1};

/* 1 if (r, c) is inside the grid and not a wall */
static int is_open(int rows, int cols, int g[][MAXC],
                   int r, int c)
{
    return r >= 0 && r < rows && c >= 0 && c < cols
        && g[r][c] == 0;
}

/* g[r][c]: 0 open, 1 wall. From a resting cell the
   ball rolls up, down, left or right and keeps
   rolling until the next cell is a wall or outside
   the grid; only there it stops. Returns 1 if the
   ball can come to rest at (tr, tc) when it starts
   at rest at (sr, sc), else 0. */
int ball_stops(int rows, int cols, int g[][MAXC],
               int sr, int sc, int tr, int tc)
{
    int seen[MAXR][MAXC], qr[MAXR * MAXC];
    int qc[MAXR * MAXC], head = 0, tail = 0;
    int r, c, d, nr, nc;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            seen[r][c] = 0;
    seen[sr][sc] = 1;
    qr[tail] = sr;
    qc[tail++] = sc;
    while (head < tail) {
        r = qr[head];
        c = qc[head++];
        if (r == tr && c == tc)
            return 1;
        for (d = 0; d < 4; d++) {
            nr = r + dr[d];
            nc = c + dc[d];
            while (is_open(rows, cols, g, nr, nc)) {
                nr += dr[d];
                nc += dc[d];
            }
            nr -= dr[d];
            nc -= dc[d];
            if (!seen[nr][nc]) {
                seen[nr][nc] = 1;
                qr[tail] = nr;
                qc[tail++] = nc;
            }
        }
    }
    return 0;
}

int main(void)
{
    int g[MAXR][MAXC] = {
        {0, 0, 1, 0},
        {0, 0, 0, 0},
        {1, 0, 0, 0},
        {0, 0, 1, 0}
    };
    printf("from (0,0) to (3,3): %s\n",
           ball_stops(4, 4, g, 0, 0, 3, 3) ? "yes" : "no");
    printf("from (0,0) to (2,2): %s\n",
           ball_stops(4, 4, g, 0, 0, 2, 2) ? "yes" : "no");
    return 0;
}
