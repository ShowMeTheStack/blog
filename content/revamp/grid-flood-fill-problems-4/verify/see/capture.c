#include <stdio.h>

#define MAXR 10
#define MAXC 10

static const int dr[4] = {-1, 1, 0, 0};
static const int dc[4] = {0, 0, -1, 1};

/* A board of 'X' (wall) and 'O' (open). An open
   region that touches the border is safe; any other
   open region is captured: its cells become 'X'. One
   BFS seeded by ALL open border cells marks the safe
   cells 'S'; then one pass turns the 'O' left over
   into 'X' and the 'S' back into 'O'. Returns how
   many cells were captured. */
int capture(int rows, int cols, char g[][MAXC])
{
    int qr[MAXR * MAXC], qc[MAXR * MAXC];
    int head = 0, tail = 0, taken = 0;
    int r, c, d, nr, nc;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            if (g[r][c] == 'O'
                && (r == 0 || r == rows - 1
                    || c == 0 || c == cols - 1)) {
                g[r][c] = 'S';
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
                && g[nr][nc] == 'O') {
                g[nr][nc] = 'S';
                qr[tail] = nr;
                qc[tail++] = nc;
            }
        }
    }
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++) {
            if (g[r][c] == 'O') {
                g[r][c] = 'X';
                taken++;
            } else if (g[r][c] == 'S')
                g[r][c] = 'O';
        }
    return taken;
}

static void show(int rows, int cols, char g[][MAXC])
{
    int r, c;
    for (r = 0; r < rows; r++) {
        for (c = 0; c < cols; c++)
            printf("%c ", g[r][c]);
        printf("\n");
    }
}

int main(void)
{
    char g[MAXR][MAXC] = {
        {'X', 'X', 'X', 'X', 'X', 'X'},
        {'X', 'O', 'O', 'X', 'O', 'X'},
        {'X', 'X', 'O', 'X', 'O', 'O'},
        {'X', 'O', 'X', 'X', 'X', 'X'}
    };
    int taken;
    printf("before\n");
    show(4, 6, g);
    taken = capture(4, 6, g);
    printf("after: %d cells captured\n", taken);
    show(4, 6, g);
    return 0;
}
