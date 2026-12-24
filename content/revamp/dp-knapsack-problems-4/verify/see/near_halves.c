#include <stdio.h>
#include <stdlib.h>

/* each half holds at most 15 numbers */
#define MAXH 15
#define MAXSUB (1 << MAXH)

/* one subset of a half: how many numbers it takes
   and their sum */
struct sub {
    int cnt;
    int sum;
};

static int by_cnt_sum(const void *x, const void *y)
{
    const struct sub *u = (const struct sub *)x;
    const struct sub *v = (const struct sub *)y;
    if (u->cnt != v->cnt)
        return u->cnt - v->cnt;
    return (u->sum > v->sum) - (u->sum < v->sum);
}

/* every subset of a[0..h-1] as (count, sum), sorted by
   count and then by sum */
static void all_subsets(const int a[], int h,
                        struct sub out[])
{
    int m, i;
    for (m = 0; m < (1 << h); m++) {
        out[m].cnt = 0;
        out[m].sum = 0;
        for (i = 0; i < h; i++)
            if (m & (1 << i)) {
                out[m].cnt++;
                out[m].sum += a[i];
            }
    }
    qsort(out, (size_t)(1 << h), sizeof out[0],
          by_cnt_sum);
}

/* first index in r[lo..hi) whose 2 * sum is >= want
   (the sums in that range are sorted) */
static int first_reaching(const struct sub r[],
                          int lo, int hi, int want)
{
    int mid;
    while (lo < hi) {
        mid = lo + (hi - lo) / 2;
        if (2 * r[mid].sum < want)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo;
}

/* a[] holds 2h numbers (h at most 15). Split them into
   two groups of h numbers each so that the two group
   sums are as close as possible; returns that smallest
   difference. */
int near_halves(const int a[], int h)
{
    static struct sub L[MAXSUB], R[MAXSUB];
    static int start[MAXH + 2];
    int total = 0, best = -1, i, c, j, d, diff;
    for (i = 0; i < 2 * h; i++)
        total += a[i];
    all_subsets(a, h, L);
    all_subsets(a + h, h, R);
    /* start[c]: the first right subset of count c */
    j = 0;
    for (c = 0; c <= h; c++) {
        start[c] = j;
        while (j < (1 << h) && R[j].cnt == c)
            j++;
    }
    start[h + 1] = j;
    for (i = 0; i < (1 << h); i++) {
        /* the right half must give the other c numbers */
        c = h - L[i].cnt;
        /* we want 2 * t as close to d as we can get */
        d = total - 2 * L[i].sum;
        j = first_reaching(R, start[c],
                           start[c + 1], d);
        if (j < start[c + 1]) {
            diff = 2 * R[j].sum - d;
            if (best < 0 || diff < best)
                best = diff;
        }
        if (j > start[c]) {
            diff = d - 2 * R[j - 1].sum;
            if (best < 0 || diff < best)
                best = diff;
        }
    }
    return best;
}

int main(void)
{
    int a[] = {4, 7, 2, 9, 3, 6};
    int b[] = {10, 1, 1, 1, 1, 1};
    printf("4 7 2 9 3 6  -> %d\n", near_halves(a, 3));
    printf("10 1 1 1 1 1 -> %d\n", near_halves(b, 3));
    return 0;
}
