#include <stdio.h>
#include <stdlib.h>

#ifndef JOB_DEFINED
#define JOB_DEFINED
struct job {
    int s, e, pay;   /* from s to e */
};
#endif

static int by_end(const void *p, const void *q)
{
    const struct job *a = p, *b = q;

    return a->e - b->e;
}

static int big(int a, int b)
{
    return a > b ? a : b;
}

/* how many of the sorted jobs j[0..m-1] end by time t (end <= t) */
static int ended_by(const struct job j[], int m, int t)
{
    int lo = 0, hi = m, mid;  /* count in lo..hi */

    while (lo < hi) {
        mid = (lo + hi) / 2;
        if (j[mid].e <= t)
            lo = mid + 1;  /* mid ends in time */
        else
            hi = mid;      /* mid runs too late */
    }
    return lo;
}

/* the most pay from jobs that do not overlap (end == start is fine) */
int best_pay(struct job j[], int m)
{
    int *best = malloc((m + 1) * sizeof *best);
    int i, k, take, ans;

    qsort(j, m, sizeof j[0], by_end);  /* by end */
    best[0] = 0;               /* best[i]: first i jobs */
    for (i = 1; i <= m; i++) {
        k = ended_by(j, i - 1, j[i - 1].s);
        take = best[k] + j[i - 1].pay;  /* take it */
        best[i] = big(best[i - 1], take);
    }
    ans = best[m];
    free(best);
    return ans;
}

int main(void)
{
    struct job j[] = {{4, 7, 40}, {1, 4, 30}, {7, 10, 60}, {3, 5, 25}, {6, 9, 45}};

    printf("best_pay = %d\n", best_pay(j, 5));
    return 0;
}
