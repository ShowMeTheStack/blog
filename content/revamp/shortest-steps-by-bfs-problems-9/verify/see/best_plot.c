/* Best empty plot: the empty cell whose total
   walking distance from every building is the
   smallest. 0 = empty land, 1 = building,
   2 = blocked. Walks go up, down, left, right
   over empty land only. One BFS
   per building adds its distances into dist[][]; a
   cell that an earlier building could not reach is
   skipped by every later BFS. */
#include <stdio.h>

#define MAXR 50
#define MAXC 50

static int dist[MAXR][MAXC];   /* sum so far */
static int reach[MAXR][MAXC];  /* buildings here */
static int d[MAXR][MAXC];      /* this BFS only */
static int qr[MAXR * MAXC], qc[MAXR * MAXC];
static const int dr[4] = {-1, 1, 0, 0};
static const int dc[4] = {0, 0, -1, 1};

/* BFS number k (from 0) from building (sr, sc) */
static void spread(int g[][MAXC], int rows, int cols,
                   int sr, int sc, int k)
{
    int head = 0, tail = 0, r, c, i;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            d[r][c] = -1;
    d[sr][sc] = 0;
    qr[tail] = sr; qc[tail] = sc; tail++;
    while (head < tail) {
        r = qr[head]; c = qc[head]; head++;
        for (i = 0; i < 4; i++) {
            int nr = r + dr[i], nc = c + dc[i];
            if (nr < 0 || nr >= rows) continue;
            if (nc < 0 || nc >= cols) continue;
            if (g[nr][nc] != 0) continue;
            if (d[nr][nc] != -1) continue;
            if (reach[nr][nc] != k) continue;
            d[nr][nc] = d[r][c] + 1;
            dist[nr][nc] += d[nr][nc];
            reach[nr][nc]++;
            qr[tail] = nr; qc[tail] = nc; tail++;
        }
    }
}

/* smallest total distance, -1 if no cell works */
int best_plot(int g[][MAXC], int rows, int cols)
{
    int r, c, nb = 0, best = -1;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++) {
            dist[r][c] = 0;
            reach[r][c] = 0;
        }
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            if (g[r][c] == 1)
                spread(g, rows, cols, r, c, nb++);
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            if (g[r][c] == 0 && reach[r][c] == nb)
                if (best < 0 || dist[r][c] < best)
                    best = dist[r][c];
    return best;
}

int main(void)
{
    int g[4][MAXC] = {{1, 0, 0, 0, 1},
                      {0, 0, 2, 0, 0},
                      {0, 2, 0, 0, 2},
                      {0, 0, 0, 1, 0}};
    printf("smallest total distance: %d\n",
           best_plot(g, 4, 5));
    return 0;
}
