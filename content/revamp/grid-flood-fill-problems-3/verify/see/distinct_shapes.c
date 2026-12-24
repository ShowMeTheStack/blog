#include <stdio.h>
#include <string.h>

#define MAXR 10
#define MAXC 10
#define MAXCELLS (MAXR * MAXC)
#define SIGLEN (2 * MAXCELLS + 1)

static const int dr[4] = {-1, 1, 0, 0};
static const int dc[4] = {0, 0, -1, 1};
static const char move[4] = {'U', 'D', 'L', 'R'};

/* Floods the island of (r, c) and writes its path
   signature into sig: the letter of every move the
   flood takes, and a B whenever a call returns.
   Two islands have the same shape exactly when
   their signatures are equal. */
static void walk(int rows, int cols, int g[][MAXC],
                 int seen[][MAXC], int r, int c,
                 char sig[], int *len)
{
    int d, nr, nc;
    seen[r][c] = 1;
    for (d = 0; d < 4; d++) {
        nr = r + dr[d];
        nc = c + dc[d];
        if (nr >= 0 && nr < rows
            && nc >= 0 && nc < cols
            && g[nr][nc] && !seen[nr][nc]) {
            sig[(*len)++] = move[d];
            walk(rows, cols, g, seen, nr, nc,
                 sig, len);
            sig[(*len)++] = 'B';
        }
    }
}

/* g[r][c] is 1 for land, 0 for water. Counts the
   different island shapes: two islands have the
   same shape when one can be slid onto the other
   without turning or flipping it. */
int distinct_shapes(int rows, int cols, int g[][MAXC])
{
    static char shape[MAXCELLS][SIGLEN];
    char sig[SIGLEN];
    int seen[MAXR][MAXC], r, c, k, len, kinds = 0;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            seen[r][c] = 0;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            if (g[r][c] && !seen[r][c]) {
                len = 0;
                walk(rows, cols, g, seen, r, c,
                     sig, &len);
                sig[len] = '\0';
                for (k = 0; k < kinds; k++)
                    if (strcmp(shape[k], sig) == 0)
                        break;
                if (k == kinds)
                    strcpy(shape[kinds++], sig);
            }
    return kinds;
}

int main(void)
{
    int g[MAXR][MAXC] = {
        {1, 0, 0, 1, 0, 0},
        {1, 1, 0, 1, 1, 0},
        {0, 0, 0, 0, 0, 1},
        {1, 1, 0, 0, 0, 1},
        {0, 0, 0, 1, 0, 0}
    };
    printf("%d shapes\n", distinct_shapes(5, 6, g));
    return 0;
}
