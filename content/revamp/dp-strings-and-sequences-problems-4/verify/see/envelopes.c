#include <stdio.h>
#include <stdlib.h>

#define MAXN 64

#ifndef ENV_DEFS
#define ENV_DEFS
struct env {
    int w, h;
};
#endif

/* Sorting rule: narrower first; of one width the
   taller first, so two of one width never nest. */
static int by_width(const void *p, const void *q)
{
    const struct env *a = p, *b = q;
    if (a->w != b->w)
        return a->w - b->w;
    return b->h - a->h;
}

/* Most envelopes that nest one inside another.
   After the sort, the answer is the longest strictly
   rising run of heights. tail[m] = the smallest
   height that can end a chain of m + 1 envelopes. */
int envelopes(const struct env in[], int n)
{
    struct env e[MAXN];
    int tail[MAXN], size = 0, i, lo, hi, mid;
    for (i = 0; i < n; i++)
        e[i] = in[i];
    qsort(e, (size_t)n, sizeof e[0], by_width);
    for (i = 0; i < n; i++) {
        lo = 0;
        hi = size;
        while (lo < hi) {
            mid = (lo + hi) / 2;
            if (tail[mid] < e[i].h)
                lo = mid + 1;
            else
                hi = mid;
        }
        tail[lo] = e[i].h;
        if (lo == size)
            size++;
    }
    return size;
}

int main(void)
{
    struct env e[] = {{5, 4}, {6, 6}, {6, 5}, {2, 3},
                      {4, 5}, {7, 8}, {3, 3}};
    printf("%d\n", envelopes(e, 7));
    return 0;
}
