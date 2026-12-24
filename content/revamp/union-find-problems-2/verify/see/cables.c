/* cables.c: the fewest cables to move so that
   every computer is connected. Union-find. */
#include <stdio.h>

#define MAXV 100000

static int parent[MAXV];  /* parent[x] == x: a leader */
static int size[MAXV];    /* group size, at the leader */

/* the leader of x; halves the path */
static int find(int x)
{
    while (parent[x] != x) {
        parent[x] = parent[parent[x]];
        x = parent[x];
    }
    return x;
}

/* 1 if two groups were joined, 0 if a and b
   were already together */
static int unite(int a, int b)
{
    int ra = find(a), rb = find(b), t;
    if (ra == rb)
        return 0;
    if (size[ra] < size[rb]) {  /* smaller under */
        t = ra;                 /* the bigger */
        ra = rb;
        rb = t;
    }
    parent[rb] = ra;
    size[ra] += size[rb];
    return 1;
}

/* c[i] = {a, b}: a cable between computers a and
   b (0 .. n-1). Returns the fewest moves that
   connect all n computers, or -1 if none can. */
int cables_needed(int c[][2], int m, int n)
{
    int i, groups = n, spare = 0;
    for (i = 0; i < n; i++) {
        parent[i] = i;
        size[i] = 1;
    }
    for (i = 0; i < m; i++) {
        if (unite(c[i][0], c[i][1]))
            groups--;       /* joined 2 groups */
        else
            spare++;        /* a spare cable */
    }
    if (spare < groups - 1)
        return -1;
    return groups - 1;  /* 1 spare per extra group */
}

int main(void)
{
    int c[][2] = {{0, 1}, {1, 2}, {2, 0}, {0, 3}, {1, 3}};
    int d[][2] = {{0, 1}, {1, 2}, {3, 4}};
    printf("6 computers, 5 cables: %d move(s)\n", cables_needed(c, 5, 6));
    printf("6 computers, 3 cables: %d\n", cables_needed(d, 3, 6));
    return 0;
}
