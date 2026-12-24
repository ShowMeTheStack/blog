#include <stdio.h>

#define MAXR 10
#define MAXC 10

static const int dr[4] = {-1, 1, 0, 0};
static const int dc[4] = {0, 0, -1, 1};

/* memo[r][c]: cells on the longest climbing path
   that starts at (r, c); 0 means not computed yet.
   A climbing path moves up, down, left or right
   and every step lands on a larger value. */
static int climb(int rows, int cols, int g[][MAXC],
                 int memo[][MAXC], int r, int c)
{
    int d, nr, nc, len, best = 1;
    if (memo[r][c] > 0)
        return memo[r][c];
    for (d = 0; d < 4; d++) {
        nr = r + dr[d];
        nc = c + dc[d];
        if (nr >= 0 && nr < rows
            && nc >= 0 && nc < cols
            && g[nr][nc] > g[r][c]) {
            len = 1 + climb(rows, cols, g, memo,
                            nr, nc);
            if (len > best)
                best = len;
        }
    }
    memo[r][c] = best;
    return best;
}

/* The number of cells on the longest climbing path
   anywhere in the grid; 0 for an empty grid. */
int longest_climb(int rows, int cols, int g[][MAXC])
{
    int memo[MAXR][MAXC], r, c, len, best = 0;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            memo[r][c] = 0;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++) {
            len = climb(rows, cols, g, memo, r, c);
            if (len > best)
                best = len;
        }
    return best;
}

int main(void)
{
    int g[MAXR][MAXC] = {
        {2, 3, 4},
        {1, 8, 5},
        {7, 6, 5}
    };
    printf("longest climb: %d cells\n", longest_climb(3, 3, g));
    return 0;
}
