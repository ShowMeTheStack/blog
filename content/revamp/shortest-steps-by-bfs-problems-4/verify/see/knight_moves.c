#include <stdio.h>
#include <stdlib.h>

#define LIM 300          /* |x|, |y| at most LIM */
#define OFF 2            /* room below 0 */
#define SIDE (LIM + 2 * OFF + 1)

static const int dx[8] = {1,2,2,1,-1,-2,-2,-1};
static const int dy[8] = {2,1,-1,-2,-2,-1,1,2};

static int dist[SIDE][SIDE];
static int qx[SIDE * SIDE], qy[SIDE * SIDE];

/* Fewest knight moves from (0, 0) to (x, y) on an
   endless board. The board is symmetric, so the
   target is mirrored into x >= 0, y >= 0, and the
   search stays inside -2 .. x + 2 by -2 .. y + 2:
   a shortest route never needs more room. dist is
   indexed with OFF added: square (-2, -2) is
   dist[0][0]. */
int knight_moves(int x, int y)
{
    int head = 0, tail = 0, i, j, d, cx, cy, nx, ny;
    x = abs(x);
    y = abs(y);
    if (x == 0 && y == 0)
        return 0;
    for (i = 0; i <= x + 2 * OFF; i++)
        for (j = 0; j <= y + 2 * OFF; j++)
            dist[i][j] = -1;
    dist[OFF][OFF] = 0;
    qx[tail] = 0;
    qy[tail++] = 0;
    while (head < tail) {
        cx = qx[head];
        cy = qy[head++];
        for (d = 0; d < 8; d++) {
            nx = cx + dx[d];
            ny = cy + dy[d];
            if (nx >= -OFF && nx <= x + OFF
                && ny >= -OFF && ny <= y + OFF
                && dist[nx + OFF][ny + OFF] < 0) {
                dist[nx + OFF][ny + OFF] =
                    dist[cx + OFF][cy + OFF] + 1;
                if (nx == x && ny == y)
                    return dist[nx + OFF][ny + OFF];
                qx[tail] = nx;
                qy[tail++] = ny;
            }
        }
    }
    return -1;
}

int main(void)
{
    printf("to (4, -3): %d moves\n", knight_moves(4, -3));
    printf("to (1, 1): %d moves\n", knight_moves(1, 1));
    return 0;
}
