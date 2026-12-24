/* redundant.c: the edge that closes a loop, found with union-find. */
#include <stdio.h>

#define MAXV 1000

static int parent[MAXV];    /* parent[x] == x: x leads a group */
static int size[MAXV];      /* group size, kept at the leader */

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

/* e[i] = {a, b} joins towns a and b (0 .. n-1).
   The edges form a tree plus one extra edge.
   Returns the index of the edge that closes
   the loop: the last one that can be removed. */
int redundant_edge(int e[][2], int m, int n)
{
    int i;
    for (i = 0; i < n; i++) {
        parent[i] = i;
        size[i] = 1;
    }
    for (i = 0; i < m; i++)
        if (!unite(e[i][0], e[i][1]))
            return i;       /* already joined */
    return -1;
}

int main(void)
{
    int e[][2] = {{0, 1}, {2, 3}, {1, 2}, {0, 3}, {3, 4}, {4, 5}};
    int k = redundant_edge(e, 6, 6);
    printf("edge %d = (%d, %d) closes a loop\n", k, e[k][0], e[k][1]);
    return 0;
}
