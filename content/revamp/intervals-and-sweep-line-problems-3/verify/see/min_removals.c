#include <stdio.h>
#include <stdlib.h>

struct range {
    int lo;
    int hi;
};

static int by_hi(const void *x, const void *y)
{
    const struct range *p = (const struct range *)x;
    const struct range *q = (const struct range *)y;
    return (p->hi > q->hi) - (p->hi < q->hi);
}

/* r holds n ranges [lo, hi] with lo < hi; two ranges clash only if they share more than a
   single end point (touching is fine). Returns the fewest ranges to remove
   so that no two remaining ranges clash. Sorts r by hi. */
int min_removals(struct range r[], int n)
{
    int kept = 0, last_hi = 0, i;
    qsort(r, (size_t)n, sizeof r[0], by_hi);
    for (i = 0; i < n; i++) {
        if (kept == 0 || r[i].lo >= last_hi) {
            kept++;
            last_hi = r[i].hi;
        }
    }
    return n - kept;
}

int main(void)
{
    struct range r[] = {{1, 5}, {2, 4}, {3, 7}, {6, 9}, {4, 6}, {8, 10}};
    int k;
    k = min_removals(r, 6);
    printf("remove %d\n", k);
    return 0;
}
