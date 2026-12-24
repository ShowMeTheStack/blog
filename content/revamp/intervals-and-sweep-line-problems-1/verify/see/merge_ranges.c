#include <stdio.h>
#include <stdlib.h>

struct range {
    int lo;
    int hi;
};

static int by_lo(const void *x, const void *y)
{
    const struct range *p = (const struct range *)x;
    const struct range *q = (const struct range *)y;
    return (p->lo > q->lo) - (p->lo < q->lo);
}

/* r holds n closed ranges [lo, hi]. Sorts r by lo and joins the ranges that
   overlap or touch (3 touches 3). The merged ranges are written to the front
   of r. Returns how many there are. */
int merge_ranges(struct range r[], int n)
{
    int m = 0, i;
    if (n == 0)
        return 0;
    qsort(r, (size_t)n, sizeof r[0], by_lo);
    for (i = 1; i < n; i++) {
        if (r[i].lo <= r[m].hi) {
            if (r[i].hi > r[m].hi)
                r[m].hi = r[i].hi;
        } else {
            m++;
            r[m] = r[i];
        }
    }
    return m + 1;
}

int main(void)
{
    struct range r[] = {{8, 10}, {1, 3}, {15, 18}, {2, 6}, {9, 12}, {6, 7}};
    int m, i;
    m = merge_ranges(r, 6);
    for (i = 0; i < m; i++)
        printf("[%d, %d]\n", r[i].lo, r[i].hi);
    return 0;
}
