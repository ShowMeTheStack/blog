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

/* r holds the n busy ranges of all employees
   together, lo < hi in each. Sorts r by lo and
   writes every gap where nobody is busy to
   out[] as [from, to], in increasing order.
   Returns how many gaps there are. */
int free_gaps(struct range r[], int n,
              struct range out[])
{
    int m = 0, reach, i;
    if (n == 0)
        return 0;
    qsort(r, (size_t)n, sizeof r[0], by_lo);
    reach = r[0].hi;
    for (i = 1; i < n; i++) {
        if (r[i].lo > reach) {
            out[m].lo = reach;
            out[m].hi = r[i].lo;
            m++;
        }
        if (r[i].hi > reach)
            reach = r[i].hi;
    }
    return m;
}

int main(void)
{
    struct range r[] = {{1, 3}, {8, 9}, {2, 5},
                        {6, 11}, {3, 4}, {13, 15}};
    struct range out[6];
    int m, i;
    m = free_gaps(r, 6, out);
    for (i = 0; i < m; i++)
        printf("free from %d to %d\n", out[i].lo, out[i].hi);
    return 0;
}
