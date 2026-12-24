/* islands.c: the number of islands after each new square of land, with union-find. */
#include <stdio.h>

#define MAXCELL 10000

static int parent[MAXCELL];   /* the square above this one; a root is its own parent */
static int rank[MAXCELL];     /* for a root: a bound on the height of its tree */
static int land[MAXCELL];     /* 1 when the square is land */

static int find(int x)
{
    if (parent[x] != x)
        parent[x] = find(parent[x]);   /* path compression */
    return parent[x];
}

static int unite(int a, int b)         /* 1 when two different islands were joined */
{
    int ra = find(a), rb = find(b);
    if (ra == rb)
        return 0;
    if (rank[ra] < rank[rb])
        parent[ra] = rb;
    else if (rank[ra] > rank[rb])
        parent[rb] = ra;
    else {
        parent[rb] = ra;
        rank[ra]++;
    }
    return 1;
}

/* A rows x cols sea. pos[i] = (row, col) of the i-th square that turns to land;
   out[i] receives the number of islands right after that square. */
void islands_after_each(int rows, int cols,
                        int pos[][2], int k,
                        int out[])
{
    static const int dr[4] = {-1, 1, 0, 0};
    static const int dc[4] = {0, 0, -1, 1};
    int i, t, r, c, id, nr, nc, nid, count = 0;
    for (id = 0; id < rows * cols; id++) {
        parent[id] = id;
        rank[id] = 0;
        land[id] = 0;
    }
    for (i = 0; i < k; i++) {
        r = pos[i][0];
        c = pos[i][1];
        id = r * cols + c;
        if (!land[id]) {                    /* a square named again changes nothing */
            land[id] = 1;
            count++;                        /* a new island of one square */
            for (t = 0; t < 4; t++) {
                nr = r + dr[t];
                nc = c + dc[t];
                if (nr < 0 || nr >= rows)
                    continue;
                if (nc < 0 || nc >= cols)
                    continue;
                nid = nr * cols + nc;
                if (land[nid] && unite(id, nid))
                    count--;                /* two islands became one */
            }
        }
        out[i] = count;
    }
}

int main(void)
{
    int pos[][2] = {{0, 0}, {0, 2}, {2, 1}, {1, 1}, {0, 1}, {0, 0}, {2, 2}};
    int out[7], i;
    islands_after_each(3, 3, pos, 7, out);
    printf("islands after each square:");
    for (i = 0; i < 7; i++)
        printf(" %d", out[i]);
    printf("\n");
    return 0;
}
