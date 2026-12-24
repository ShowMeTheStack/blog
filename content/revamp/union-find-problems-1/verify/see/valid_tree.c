/* valid_tree.c: do these edges make the n vertices one tree? Union-find. */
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

/* e[i] = {a, b} joins vertices a and b (0 .. n-1).
   Returns 1 if the edges form a tree on all n
   vertices: exactly n - 1 edges, and no loop. */
int is_tree(int e[][2], int m, int n)
{
    int i;
    if (m != n - 1)
        return 0;       /* a tree has n - 1 edges */
    for (i = 0; i < n; i++) {
        parent[i] = i;
        size[i] = 1;
    }
    for (i = 0; i < m; i++)
        if (!unite(e[i][0], e[i][1]))
            return 0;   /* this edge closes a loop */
    return 1;
}

int main(void)
{
    int e[][2] = {{0, 1}, {0, 2}, {1, 3}, {3, 4}};
    int f[][2] = {{0, 1}, {1, 2}, {2, 0}, {3, 4}};
    printf("edges 0-1 0-2 1-3 3-4 on 5 vertices: %s\n",
           is_tree(e, 4, 5) ? "a tree" : "not a tree");
    printf("edges 0-1 1-2 2-0 3-4 on 5 vertices: %s\n",
           is_tree(f, 4, 5) ? "a tree" : "not a tree");
    return 0;
}
