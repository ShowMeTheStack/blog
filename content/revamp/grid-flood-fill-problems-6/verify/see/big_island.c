#include <stdio.h>

#define MAXR 10
#define MAXC 10

static const int dr[4] = {-1, 1, 0, 0};
static const int dc[4] = {0, 0, -1, 1};

/* Paints the island of (r, c) with the number id
   (land is 1 before, id after); returns its size. */
static int paint(int rows, int cols, int g[][MAXC],
                 int r, int c, int id)
{
    int d, nr, nc, n = 1;
    g[r][c] = id;
    for (d = 0; d < 4; d++) {
        nr = r + dr[d];
        nc = c + dc[d];
        if (nr >= 0 && nr < rows
            && nc >= 0 && nc < cols
            && g[nr][nc] == 1)
            n += paint(rows, cols, g, nr, nc, id);
    }
    return n;
}

/* g has 0 for water and 1 for land. At most one
   water cell may be turned into land. Returns the
   size of the largest island that can be made.
   Pass 1 gives every island an id (2, 3, ...) and
   its size; pass 2 tries every water cell: 1 + the
   sizes of the DISTINCT islands around it. g holds
   the ids afterwards. */
int big_island(int rows, int cols, int g[][MAXC])
{
    int size[MAXR * MAXC + 2], seen[4];
    int r, c, d, j, k, nr, nc, id, sum;
    int next = 2, best = 0;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            if (g[r][c] == 1) {
                size[next] = paint(rows, cols, g,
                                   r, c, next);
                if (size[next] > best)
                    best = size[next];
                next++;
            }
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++) {
            if (g[r][c] != 0)
                continue;
            sum = 1;
            k = 0;
            for (d = 0; d < 4; d++) {
                nr = r + dr[d];
                nc = c + dc[d];
                if (nr < 0 || nr >= rows
                    || nc < 0 || nc >= cols)
                    continue;
                id = g[nr][nc];
                if (id == 0)
                    continue;
                j = 0;
                while (j < k && seen[j] != id)
                    j++;
                if (j < k)
                    continue;
                seen[k++] = id;
                sum += size[id];
            }
            if (sum > best)
                best = sum;
        }
    return best;
}

int main(void)
{
    int g[MAXR][MAXC] = {
        {1, 1, 0, 1, 0},
        {1, 0, 0, 1, 0},
        {0, 0, 1, 0, 0},
        {1, 1, 1, 0, 1}
    };
    printf("largest island after one flip: %d\n",
           big_island(4, 5, g));
    return 0;
}
