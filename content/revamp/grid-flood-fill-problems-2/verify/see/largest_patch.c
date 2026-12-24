#include <stdio.h>

#define MAXR 10
#define MAXC 10

static const int dr[4] = {-1, 1, 0, 0};
static const int dc[4] = {0, 0, -1, 1};

/* Marks every land cell of the patch that
   contains (r, c). Returns the patch size. */
static int fill(int rows, int cols,
                int g[][MAXC],
                int seen[][MAXC], int r, int c)
{
    int size = 1, d, nr, nc;
    seen[r][c] = 1;
    for (d = 0; d < 4; d++) {
        nr = r + dr[d];
        nc = c + dc[d];
        if (nr >= 0 && nr < rows
            && nc >= 0 && nc < cols
            && g[nr][nc] && !seen[nr][nc])
            size += fill(rows, cols, g,
                         seen, nr, nc);
    }
    return size;
}

/* g[r][c] is 1 for land, 0 for water. Returns
   the size of the biggest patch of land
   (0 if there is no land). */
int largest_patch(int rows, int cols,
                  int g[][MAXC])
{
    int seen[MAXR][MAXC], r, c, size, best = 0;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            seen[r][c] = 0;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            if (g[r][c] && !seen[r][c]) {
                size = fill(rows, cols, g,
                            seen, r, c);
                if (size > best)
                    best = size;
            }
    return best;
}

int main(void)
{
    int g[MAXR][MAXC] = {
        {1, 1, 0, 0, 1},
        {0, 0, 0, 1, 1},
        {0, 0, 1, 0, 1},
        {1, 0, 1, 1, 0}
    };
    printf("biggest patch %d\n",
           largest_patch(4, 5, g));
    return 0;
}
