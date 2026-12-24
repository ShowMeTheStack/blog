#include <stdio.h>

/* Days needed to ship w[0..n-1] in this order with a ship that
   carries at most c a day; every w[i] <= c. A parcel that does
   not fit any more starts the next day. w[i] > c - load
   is load + w[i] > c written so that it cannot overflow. */
int days_needed(const int w[], int n, int c)
{
    int i, days = 1, load = 0;
    for (i = 0; i < n; i++) {
        if (w[i] > c - load) {
            days++;
            load = 0;
        }
        load += w[i];
    }
    return days;
}

/* Smallest capacity that ships everything within d days
   (d >= 1). The weights add up to less than 2 * 10^9. */
int min_capacity(const int w[], int n, int d)
{
    int lo = 0, hi = 0, mid, i;
    for (i = 0; i < n; i++) {
        if (w[i] > lo)
            lo = w[i];      /* heaviest */
        hi += w[i];         /* the sum */
    }
    while (lo < hi) {
        mid = lo + (hi - lo) / 2;
        if (days_needed(w, n, mid) <= d)
            hi = mid;
        else
            lo = mid + 1;
    }
    return lo;
}

int main(void)
{
    int w[] = {3, 2, 2, 4, 1, 4};
    int c;
    c = min_capacity(w, 6, 3);
    printf("smallest capacity %d\n", c);
    return 0;
}
