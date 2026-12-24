/* stones.c: the most stones that can be removed when a
   stone may go only while another stone shares its row
   or its column. Union-find over rows and columns. */
#include <stdio.h>

#define MAXC 10001          /* rows, columns 0 .. MAXC-1 */
#define NODES (2 * MAXC)    /* row r: node r, column c:
                               node MAXC + c */

static int parent[NODES];
static int size[NODES];
static int used[NODES];     /* 1: a row or column in use */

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

/* x becomes its own group the first time it is seen */
static int fresh(int x)
{
    if (used[x])
        return 0;
    used[x] = 1;
    parent[x] = x;
    size[x] = 1;
    return 1;
}

/* stone i lies in row r[i], column c[i]; no two
   stones share a point. Returns how many stones
   can be removed. */
int removable(const int r[], const int c[], int n)
{
    int i, groups = 0;
    for (i = 0; i < n; i++) {
        groups += fresh(r[i]);
        groups += fresh(MAXC + c[i]);
    }
    for (i = 0; i < n; i++)     /* row and column */
        if (unite(r[i], MAXC + c[i]))
            groups--;
    for (i = 0; i < n; i++) {   /* clean up */
        used[r[i]] = 0;
        used[MAXC + c[i]] = 0;
    }
    return n - groups;  /* 1 stone stays per group */
}

int main(void)
{
    int r[] = {0, 0, 1, 2, 2, 1};
    int c[] = {0, 2, 1, 0, 2, 3};
    printf("6 stones: %d can be removed\n", removable(r, c, 6));
    return 0;
}
