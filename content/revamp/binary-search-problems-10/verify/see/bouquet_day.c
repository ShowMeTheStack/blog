#include <stdio.h>

/* How many bouquets can be cut on the given day? A bouquet is
   k open flowers standing next to each other. */
static int bouquets_by(const int bloom[],
        int n, int day, int k)
{
    int i, run = 0, made = 0;
    for (i = 0; i < n; i++) {
        if (bloom[i] <= day) {
            run++;
            if (run == k) {
                made++;
                run = 0;
            }
        } else
            run = 0;
    }
    return made;
}

/* The first day on which m bouquets of k adjacent flowers can be
   cut, or -1 when the row can never give m * k flowers. */
int bouquet_day(const int bloom[], int n,
        int m, int k)
{
    int lo, hi, mid, i;
    if (m > n / k) /* m * k > n */
        return -1;
    lo = hi = bloom[0];
    for (i = 1; i < n; i++) {
        if (bloom[i] < lo) lo = bloom[i];
        if (bloom[i] > hi) hi = bloom[i];
    }
    while (lo < hi) {
        mid = lo + (hi - lo) / 2;
        if (bouquets_by(bloom, n, mid, k) >= m)
            hi = mid; /* mid works */
        else
            lo = mid + 1; /* too few */
    }
    return lo;
}

int main(void)
{
    int bloom[8] = {3, 9, 2, 6, 5, 1, 8, 4};
    printf("2 bouquets of 2: day %d\n", bouquet_day(bloom, 8, 2, 2));
    printf("3 bouquets of 2: day %d\n", bouquet_day(bloom, 8, 3, 2));
    printf("5 bouquets of 2: day %d\n", bouquet_day(bloom, 8, 5, 2));
    return 0;
}
