/* clean_one.c: which infected machine to clean so that the fewest machines end up infected,
   with union-find over the network. */
#include <stdio.h>

#define MAXN 300

static int parent[MAXN];     /* the machine above this one; a root is its own parent */
static int size[MAXN];       /* for a root: how many machines are in its group */
static int infected[MAXN];   /* for a root: how many of its group start infected */

static int find(int x)
{
    if (parent[x] != x)
        parent[x] = find(parent[x]);   /* path compression */
    return parent[x];
}

static void unite(int a, int b)        /* union by size: the smaller group hangs under the larger */
{
    int ra = find(a), rb = find(b), t;
    if (ra == rb)
        return;
    if (size[ra] < size[rb]) {
        t = ra;
        ra = rb;
        rb = t;
    }
    parent[rb] = ra;
    size[ra] += size[rb];
}

/* n machines, g[i][j] = 1 when i and j are wired together, initial[0..k-1] start infected.
   Returns the machine to clean; the smallest index when several save the same number. */
int best_to_clean(int n, int g[][MAXN],
                  const int initial[], int k)
{
    int i, j, root, saved, better;
    int best = -1, best_saved = -1;
    for (i = 0; i < n; i++) {
        parent[i] = i;
        size[i] = 1;
        infected[i] = 0;
    }
    for (i = 0; i < n; i++)
        for (j = i + 1; j < n; j++)
            if (g[i][j])
                unite(i, j);
    for (i = 0; i < k; i++)
        infected[find(initial[i])]++;  /* count the infected of each group at its root */
    for (i = 0; i < k; i++) {
        root = find(initial[i]);
        saved = infected[root] == 1 ? size[root] : 0;
        better = saved > best_saved;
        if (saved == best_saved && initial[i] < best)
            better = 1;
        if (better) {
            best_saved = saved;
            best = initial[i];
        }
    }
    return best;
}

int main(void)
{
    static int g[MAXN][MAXN] = {
        {1, 1, 0, 0, 0, 0, 0, 0, 0},   /* 0 is wired to 1 */
        {1, 1, 0, 0, 0, 0, 0, 0, 0},
        {0, 0, 1, 1, 0, 0, 0, 0, 0},   /* 2 to 3, 3 to 4, 4 to 5 */
        {0, 0, 1, 1, 1, 0, 0, 0, 0},
        {0, 0, 0, 1, 1, 1, 0, 0, 0},
        {0, 0, 0, 0, 1, 1, 0, 0, 0},
        {0, 0, 0, 0, 0, 0, 1, 1, 0},   /* 6 to 7, 7 to 8 */
        {0, 0, 0, 0, 0, 0, 1, 1, 1},
        {0, 0, 0, 0, 0, 0, 0, 1, 1}
    };
    int initial[] = {1, 3, 4, 6};
    printf("9 machines, infected 1 3 4 6: clean machine %d\n", best_to_clean(9, g, initial, 4));
    return 0;
}
