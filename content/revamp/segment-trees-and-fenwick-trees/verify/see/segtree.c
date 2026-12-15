#include <stdio.h>

#define N 8

long t[4 * N];      /* t[1] is the root; node i has children 2i and 2i + 1 */
int visits;         /* nodes entered by the last query */

void build(const int *a, int node, int l, int r) {
    int mid;
    if (l == r) { t[node] = a[l]; return; }
    mid = l + (r - l) / 2;
    build(a, 2 * node, l, mid);
    build(a, 2 * node + 1, mid + 1, r);
    t[node] = t[2 * node] + t[2 * node + 1];
}

long query(int node, int l, int r, int ql, int qr) {
    int mid;
    visits++;
    if (qr < l || r < ql) return 0;              /* no overlap */
    if (ql <= l && r <= qr) return t[node];      /* full overlap */
    mid = l + (r - l) / 2;                       /* partial overlap */
    return query(2 * node, l, mid, ql, qr)
         + query(2 * node + 1, mid + 1, r, ql, qr);
}

void update(int node, int l, int r, int pos, int val) {
    int mid;
    if (l == r) { t[node] = val; return; }
    mid = l + (r - l) / 2;
    if (pos <= mid) update(2 * node, l, mid, pos, val);
    else            update(2 * node + 1, mid + 1, r, pos, val);
    t[node] = t[2 * node] + t[2 * node + 1];
}

long range_sum(int l, int r) {
    visits = 0;
    return query(1, 0, N - 1, l, r);
}

int main(void) {
    int a[N] = {5, 3, 6, 1, 2, 7, 4, 8};
    int first, i;
    long s;
    build(a, 1, 0, N - 1);
    for (first = 1; first < 2 * N; first *= 2) {     /* one level per line */
        printf("level:");
        for (i = first; i < 2 * first; i++)
            printf(" %ld", t[i]);
        printf("\n");
    }
    s = range_sum(2, 6);
    printf("sum of a[2..6] = %ld, %d nodes visited\n", s, visits);
    s = range_sum(0, 6);
    printf("sum of a[0..6] = %ld, %d nodes visited\n", s, visits);
    update(1, 0, N - 1, 3, 5);                       /* a[3] = 5 */
    s = range_sum(2, 6);
    printf("after a[3] = 5: sum of a[2..6] = %ld, root %ld\n", s, t[1]);
    return 0;
}
