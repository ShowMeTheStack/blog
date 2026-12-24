#include <stdio.h>

/* A binary tree with nodes 0..n-1 and root 0.
   lc[v] and rc[v] are the children of v, or -1
   when there is none. */
static const int *lc, *rc;
static int count;

/* 0: v is not watched yet, 1: v is watched but
   has no camera, 2: v has a camera. A camera
   watches its own node, its parent and its
   children. */
static int visit(int v)
{
    int a, b;
    if (v < 0)
        return 1;
    a = visit(lc[v]);
    b = visit(rc[v]);
    if (a == 0 || b == 0) {
        count++;
        return 2;
    }
    if (a == 2 || b == 2)
        return 1;
    return 0;
}

int cameras(const int L[], const int R[], int n)
{
    lc = L;
    rc = R;
    count = 0;
    if (n == 0)
        return 0;
    if (visit(0) == 0)
        count++;
    return count;
}

int main(void)
{
    int L[] = {1, 3, -1, 6, -1, 8, -1, -1, -1};
    int R[] = {2, 4, 5, -1, 7, -1, -1, -1, -1};
    printf("cameras = %d\n", cameras(L, R, 9));
    return 0;
}
