#include <stdio.h>
#include <stdlib.h>

#ifndef RIDE_DEFINED
#define RIDE_DEFINED
struct ride {
    int s, e, tip;   /* pays e - s + tip */
};
#endif

static int by_end(const void *p, const void *q)
{
    const struct ride *a = p, *b = q;

    return a->e - b->e;
}

/* a road with points 1..n, m rides (s < e); one passenger at a
   time, driving forward only; the most money for the whole road */
long taxi(int n, struct ride r[], int m)
{
    long *best = malloc((n + 1) * sizeof *best);
    long cand, ans;
    int x, j = 0;

    qsort(r, m, sizeof r[0], by_end); /* by end */
    best[0] = 0;              /* money at point 0 */
    for (x = 1; x <= n; x++) {
        best[x] = best[x - 1];  /* drive on, empty */
        while (j < m && r[j].e == x) { /* ends at x */
            cand = best[r[j].s] + (x - r[j].s + r[j].tip);
            if (cand > best[x])
                best[x] = cand;
            j++;
        }
    }
    ans = best[n];
    free(best);
    return ans;
}

int main(void)
{
    struct ride r[] = {{1, 5, 1}, {4, 8, 2}, {2, 4, 4}, {8, 10, 1}, {5, 9, 3}};

    printf("taxi = %ld\n", taxi(10, r, 5));
    return 0;
}
