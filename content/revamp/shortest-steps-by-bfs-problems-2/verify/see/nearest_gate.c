/* nearest_gate.c: how many steps is every room from its nearest gate? Multi-source BFS: every gate starts in the queue. */
#include <stdio.h>

#define MAXR 10
#define MAXC 10
#define WALL -1
#define GATE 0
#define ROOM 9999   /* an empty room: larger than any distance on the grid */

static const int dr[4] = {-1, 1, 0, 0};
static const int dc[4] = {0, 0, -1, 1};

/* g[r][c] is WALL (-1), GATE (0) or ROOM (9999, an empty
   room). Writes into every room the number of steps (up,
   down, left, right) to its nearest gate; a room that no
   gate can reach keeps ROOM. All the gates start in the
   queue at distance 0: one BFS, not one BFS per gate. */
void nearest_gate(int rows, int cols, int g[][MAXC])
{
    int qr[MAXR * MAXC], qc[MAXR * MAXC];
    int head = 0, tail = 0, r, c, d, nr, nc;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            if (g[r][c] == GATE) {
                qr[tail] = r;
                qc[tail++] = c;
            }
    while (head < tail) {
        r = qr[head];
        c = qc[head++];
        for (d = 0; d < 4; d++) {
            nr = r + dr[d];
            nc = c + dc[d];
            if (nr >= 0 && nr < rows
                && nc >= 0 && nc < cols
                && g[nr][nc] == ROOM) {
                g[nr][nc] = g[r][c] + 1;
                qr[tail] = nr;
                qc[tail++] = nc;
            }
        }
    }
}

/* W = wall, - = room with no distance yet (or never reached) */
static void show(int rows, int cols, int g[][MAXC])
{
    int r, c;
    for (r = 0; r < rows; r++) {
        for (c = 0; c < cols; c++) {
            if (g[r][c] == WALL)
                printf("  W");
            else if (g[r][c] == ROOM)
                printf("  -");
            else
                printf("%3d", g[r][c]);
        }
        printf("\n");
    }
}

int main(void)
{
    int g[MAXR][MAXC] = {
        {ROOM, ROOM, WALL, GATE, ROOM},
        {ROOM, WALL, ROOM, ROOM, ROOM},
        {ROOM, ROOM, ROOM, WALL, WALL},
        {GATE, ROOM, WALL, ROOM, ROOM}
    };
    printf("before (0 = gate, W = wall, - = room):\n");
    show(4, 5, g);
    nearest_gate(4, 5, g);
    printf("after (steps to the nearest gate):\n");
    show(4, 5, g);
    return 0;
}
