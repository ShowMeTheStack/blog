/* effort.c: the route from the top-left cell to the bottom-right cell whose biggest height
   step is the smallest. Dijkstra with a min-heap, where a route's cost is its biggest step. */
#include <stdio.h>

#define MAXR 100
#define MAXC 100
#define MAXN (MAXR * MAXC)
#define INF 1000000000

static int best[MAXN];                              /* best[v]: smallest effort known for cell v */
static int hd[4 * MAXN + 1], hv[4 * MAXN + 1], hsize;   /* heap of (effort, cell) */

static void push(int d, int v)
{
    int i = hsize++;
    while (i > 0 && hd[(i - 1) / 2] > d) {
        hd[i] = hd[(i - 1) / 2];
        hv[i] = hv[(i - 1) / 2];
        i = (i - 1) / 2;
    }
    hd[i] = d;
    hv[i] = v;
}

static void pop(int *d, int *v)         /* removes the smallest effort */
{
    int ld, lv, i = 0, c;
    *d = hd[0];
    *v = hv[0];
    hsize--;
    ld = hd[hsize];
    lv = hv[hsize];
    for (;;) {
        c = 2 * i + 1;
        if (c >= hsize)
            break;
        if (c + 1 < hsize && hd[c + 1] < hd[c])
            c++;
        if (hd[c] >= ld)
            break;
        hd[i] = hd[c];
        hv[i] = hv[c];
        i = c;
    }
    hd[i] = ld;
    hv[i] = lv;
}

static int step(int a, int b)           /* the height difference, never negative */
{
    return a > b ? a - b : b - a;
}

/* h[r][c] is the height of the cell in row r, column c; moves go up, down, left, right.
   The effort of a route is its biggest step between two neighbouring cells. Returns the
   smallest effort of any route from (0, 0) to (rows - 1, cols - 1). */
int min_effort(int h[][MAXC], int rows, int cols)
{
    static const int dr[4] = {-1, 1, 0, 0};
    static const int dc[4] = {0, 0, -1, 1};
    int i, d, u, r, c, k, nr, nc, v, nd, target = rows * cols - 1;
    for (i = 0; i <= target; i++)
        best[i] = INF;
    best[0] = 0;
    hsize = 0;
    push(0, 0);
    while (hsize > 0) {
        pop(&d, &u);
        if (d > best[u])
            continue;           /* an old pair */
        if (u == target)
            return d;           /* d is final */
        r = u / cols;
        c = u % cols;
        for (k = 0; k < 4; k++) {
            nr = r + dr[k];
            nc = c + dc[k];
            if (nr < 0 || nr >= rows || nc < 0 || nc >= cols)
                continue;
            v = nr * cols + nc;
            nd = step(h[r][c], h[nr][nc]);
            if (nd < d)
                nd = d;         /* the biggest step so far */
            if (nd < best[v]) {
                best[v] = nd;
                push(nd, v);
            }
        }
    }
    return best[target];
}

int main(void)
{
    int h[3][MAXC] = {{1, 3, 5}, {2, 8, 3}, {1, 4, 2}};
    printf("smallest effort: %d\n", min_effort(h, 3, 3));
    return 0;
}
