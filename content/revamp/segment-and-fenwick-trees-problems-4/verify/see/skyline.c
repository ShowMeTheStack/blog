#include <stdio.h>
#include <stdlib.h>

#define MAXN 64   /* at most MAXN buildings */

static int cmp_int(const void *x, const void *y)
{
    int p = *(const int *)x, q = *(const int *)y;
    return (p > q) - (p < q);
}

/* Segment k of the line is the stretch xs[k] to xs[k+1]. The node covers
   segments nl to nr - 1. Raises every segment of l to r - 1 to at least h. */
static void raise_to(int tag[], int node, int nl,
                     int nr, int l, int r, int h)
{
    int mid;
    if (r <= nl || nr <= l)
        return;
    if (l <= nl && nr <= r) {
        if (h > tag[node])
            tag[node] = h;
        return;
    }
    mid = (nl + nr) / 2;
    raise_to(tag, 2 * node, nl, mid, l, r, h);
    raise_to(tag, 2 * node + 1, mid, nr, l, r, h);
}

/* Walks down carrying the biggest tag met so far; a leaf stores it. */
static void read_heights(const int tag[], int node,
                         int nl, int nr, int up,
                         int ht[])
{
    int mid;
    if (tag[node] > up)
        up = tag[node];
    if (nr - nl == 1) {
        ht[nl] = up;
        return;
    }
    mid = (nl + nr) / 2;
    read_heights(tag, 2 * node, nl, mid, up, ht);
    read_heights(tag, 2 * node + 1, mid, nr, up, ht);
}

static int index_of(const int xs[], int m, int x)
{
    int lo = 0, hi = m - 1, mid;
    while (lo < hi) {
        mid = (lo + hi) / 2;
        if (xs[mid] < x)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo;
}

/* Building k stands on l[k] to r[k] (l < r) with a flat roof of height h[k] >= 1.
   Stores the outline as points (px, ph): where it changes height, left to
   right, ending with the height 0 at the right end. Returns the number of points. */
int skyline(const int l[], const int r[],
            const int h[], int n,
            int px[], int ph[])
{
    int xs[2 * MAXN], ht[2 * MAXN];
    int tag[8 * MAXN] = {0};
    int m = 0, k, i, a, b, cnt = 0, cur = 0;
    if (n == 0)
        return 0;
    for (k = 0; k < n; k++) {
        xs[m++] = l[k];
        xs[m++] = r[k];
    }
    qsort(xs, (size_t)m, sizeof xs[0], cmp_int);
    for (i = 1, k = 1; i < m; i++)
        if (xs[i] != xs[k - 1])
            xs[k++] = xs[i];
    m = k;
    for (k = 0; k < n; k++) {
        a = index_of(xs, m, l[k]);
        b = index_of(xs, m, r[k]);
        raise_to(tag, 1, 0, m - 1, a, b, h[k]);
    }
    read_heights(tag, 1, 0, m - 1, 0, ht);
    for (i = 0; i < m - 1; i++)
        if (ht[i] != cur) {
            px[cnt] = xs[i];
            ph[cnt] = ht[i];
            cnt++;
            cur = ht[i];
        }
    px[cnt] = xs[m - 1];
    ph[cnt] = 0;
    return cnt + 1;
}

int main(void)
{
    int l[] = {1, 2, 5, 8, 14};
    int r[] = {6, 4, 10, 12, 17};
    int h[] = {4, 7, 5, 9, 3};
    int px[2 * MAXN], ph[2 * MAXN], cnt, i;
    cnt = skyline(l, r, h, 5, px, ph);
    printf("outline:");
    for (i = 0; i < cnt; i++)
        printf(" (%d,%d)", px[i], ph[i]);
    printf("\n");
    return 0;
}
