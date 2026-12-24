#include <stdio.h>

#define MAXR 10
#define MAXC 10

static const int dr[4] = {-1, 1, 0, 0};
static const int dc[4] = {0, 0, -1, 1};

static int dist[MAXR][MAXC];
static int qr[MAXR * MAXC], qc[MAXR * MAXC];
static int head, tail;

/* flood fill: paint the first island 2 and put
   every one of its cells into the queue, dist 0 */
static void paint(int rows, int cols, int g[][MAXC],
                  int r, int c)
{
    int d;
    if (r < 0 || r >= rows || c < 0 || c >= cols
        || g[r][c] != 1)
        return;
    g[r][c] = 2;
    dist[r][c] = 0;
    qr[tail] = r;
    qc[tail++] = c;
    for (d = 0; d < 4; d++)
        paint(rows, cols, g, r + dr[d], c + dc[d]);
}

/* g: 0 water, 1 land, exactly two islands. Returns
   the fewest water cells to turn into land so that
   the two islands become one. g is changed: the
   first island becomes 2. */
int bridge(int rows, int cols, int g[][MAXC])
{
    int r, c, d, nr, nc, found = 0;
    head = tail = 0;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            dist[r][c] = -1;
    for (r = 0; r < rows && !found; r++)
        for (c = 0; c < cols && !found; c++)
            if (g[r][c] == 1) {
                paint(rows, cols, g, r, c);
                found = 1;
            }
    while (head < tail) {
        r = qr[head];
        c = qc[head++];
        for (d = 0; d < 4; d++) {
            nr = r + dr[d];
            nc = c + dc[d];
            if (nr < 0 || nr >= rows
                || nc < 0 || nc >= cols)
                continue;
            if (g[nr][nc] == 1)
                return dist[r][c];
            if (g[nr][nc] == 0 && dist[nr][nc] < 0) {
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
        {0, 1, 0, 0, 0},
        {0, 1, 1, 0, 0},
        {0, 0, 0, 0, 0},
        {0, 0, 0, 1, 0},
        {0, 0, 1, 1, 1}
    };
    printf("shortest bridge: %d cells\n", bridge(5, 5, g));
    return 0;
}
