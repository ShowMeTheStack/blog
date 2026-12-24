#include <stdio.h>
#include <stdlib.h>

#define MAXW 100

/* Index i owns the tickets prefix[i-1] .. prefix[i]-1, where
   prefix[i] = w[0] + ... + w[i]. Draw a ticket, find its owner. */
struct picker {
    int n;
    int prefix[MAXW];
};

/* build the running totals once: O(n) */
void picker_init(struct picker *p,
        const int w[], int n)
{
    int i, sum = 0;
    p->n = n;
    for (i = 0; i < n; i++) {
        sum += w[i];
        p->prefix[i] = sum;
    }
}

/* The owner of ticket r (0 <= r < total): the first index i
   with prefix[i] > r. The last prefix is the total, so it
   always exists: hi starts at n - 1. */
int pick_ticket(const struct picker *p,
        int r)
{
    int lo = 0, hi = p->n - 1, mid;
    while (lo < hi) {
        mid = lo + (hi - lo) / 2;
        if (p->prefix[mid] > r)
            hi = mid;
        else
            lo = mid + 1;
    }
    return lo;
}

/* one random pick: O(log n) */
int pick(const struct picker *p)
{
    int total = p->prefix[p->n - 1];
    return pick_ticket(p, rand() % total);
}

int main(void)
{
    int w[4] = {1, 3, 2, 4}, i, count[4] = {0, 0, 0, 0};
    struct picker p;
    picker_init(&p, w, 4);
    printf("ticket 5 -> index %d\n", pick_ticket(&p, 5));
    printf("ticket 0 -> index %d\n", pick_ticket(&p, 0));
    srand(7);
    for (i = 0; i < 10000; i++)
        count[pick(&p)]++;
    for (i = 0; i < 4; i++)
        printf("index %d: weight %d, picked %d times\n", i, w[i], count[i]);
    return 0;
}
