#include <stdio.h>

#define N 50            /* the grid is at most N by N */
#define NONE (-1)       /* no way to stand here at this step */

/* g[r][c] is 0 (empty), 1 (cherry) or -1 (blocked); g[0][0] and
   g[n-1][n-1] are not blocked. Walk from (0,0) to (n-1,n-1) going
   right or down, then back going left or up, picking every cherry
   you stand on (it becomes 0). Return the most cherries, 0 when
   there is no way across. The way back is the way across reversed,
   so we walk TWO people across together: after t steps person 1 is
   in row a (column t - a) and person 2 in row b (column t - b).
   cur[a][b] = most cherries picked by both when they stand there. */
int cherry_trip(int g[][N], int n)
{
    static int cur[N][N], nxt[N][N];
    int t, a, b, pa, pb, best, gain, v;
    for (a = 0; a < n; a++)
        for (b = 0; b < n; b++)
            cur[a][b] = NONE;
    if (g[0][0] == -1)
        return 0;
    cur[0][0] = g[0][0];
    for (t = 1; t <= 2 * (n - 1); t++) {
        for (a = 0; a < n; a++)
            for (b = 0; b < n; b++)
                nxt[a][b] = NONE;
        for (a = 0; a < n; a++) {
            for (b = 0; b < n; b++) {
                if (t - a < 0 || t - a >= n ||
                    t - b < 0 || t - b >= n)
                    continue;       /* off the grid */
                if (g[a][t - a] == -1 ||
                    g[b][t - b] == -1)
                    continue;       /* blocked */
                best = NONE;
                for (pa = a - 1; pa <= a; pa++)
                    for (pb = b - 1; pb <= b; pb++)
                        if (pa >= 0 && pb >= 0 &&
                            cur[pa][pb] > best)
                            best = cur[pa][pb];
                if (best == NONE)
                    continue;   /* cannot get here */
                gain = g[a][t - a];
                if (a != b)     /* a shared cell */
                    gain += g[b][t - b];
                nxt[a][b] = best + gain;
            }
        }
        for (a = 0; a < n; a++)
            for (b = 0; b < n; b++)
                cur[a][b] = nxt[a][b];
    }
    v = cur[n - 1][n - 1];
    return v == NONE ? 0 : v;
}

int main(void)
{
    static int g[N][N] = {
        {0, 1, -1, 0},
        {0, 1, 0, -1},
        {1, 1, 0, 1},
        {1, 1, 1, 0}};
    printf("most cherries on the round trip: %d\n",
           cherry_trip(g, 4));
    return 0;
}
