/* nearest_exit.c: fewest steps from the entrance of a maze to the nearest exit, an open cell on the border of the maze
   other than the entrance itself. BFS from the entrance, 4 directions. */
#include <stdio.h>

#define MAXR 10
#define MAXC 10

static const int dr[4] = {-1, 1, 0, 0};
static const int dc[4] = {0, 0, -1, 1};

/* g[r][c] is 0 (open) or 1 (wall). The entrance (sr, sc)
   is an open cell on the border. An exit is any OTHER open
   cell on the border. Returns the fewest steps (up, down,
   left, right) from the entrance to an exit, or -1 if no
   exit can be reached. dist doubles as the visited mark. */
int nearest_exit(int rows, int cols, int g[][MAXC],
                 int sr, int sc)
{
    int dist[MAXR][MAXC], qr[MAXR * MAXC], qc[MAXR * MAXC];
    int head = 0, tail = 0, r, c, d, nr, nc;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            dist[r][c] = -1;
    dist[sr][sc] = 0;
    qr[tail] = sr;
    qc[tail++] = sc;
    while (head < tail) {
        r = qr[head];
        c = qc[head++];
        if (dist[r][c] > 0 && (r == 0 || r == rows - 1
                               || c == 0 || c == cols - 1))
            return dist[r][c];      /* on the border: an exit */
        for (d = 0; d < 4; d++) {
            nr = r + dr[d];
            nc = c + dc[d];
            if (nr >= 0 && nr < rows && nc >= 0 && nc < cols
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
        {1, 1, 0, 1, 1, 1},
        {1, 0, 0, 0, 0, 1},
        {0, 0, 1, 0, 1, 1},
        {1, 0, 1, 0, 0, 0},
        {1, 1, 1, 0, 1, 1}
    };
    printf("entrance (4,3): nearest exit in %d steps\n",
           nearest_exit(5, 6, g, 4, 3));
    g[3][5] = 1;
    printf("with (3,5) walled: %d steps\n",
           nearest_exit(5, 6, g, 4, 3));
    return 0;
}
