#include <stdio.h>
#define MAXN 1000

/* Length of the longest window of a[0..n-1] (n <= MAXN)
   whose largest and smallest values differ by at most
   limit (limit >= 0). hi[] and lo[] are deques of
   indices: hi keeps the candidates for the maximum
   (values falling from front to back), lo the
   candidates for the minimum (values rising). */
int bounded_window(const int a[], int n,
                   int limit)
{
    int hi[MAXN], lo[MAXN];
    int hh = 0, ht = 0, lh = 0, lt = 0;
    int i = 0, j, best = 0;
    for (j = 0; j < n; j++) {
        while (ht > hh && a[hi[ht - 1]] < a[j])
            ht--;       /* beaten, drop it */
        hi[ht++] = j;
        while (lt > lh && a[lo[lt - 1]] > a[j])
            lt--;
        lo[lt++] = j;
        while (a[hi[hh]] - a[lo[lh]] > limit) {
            i++;        /* a[i] leaves */
            if (hi[hh] < i)
                hh++;
            if (lo[lh] < i)
                lh++;
        }
        if (j - i + 1 > best)
            best = j - i + 1;
    }
    return best;
}

int main(void)
{
    int a[] = {8, 3, 5, 7, 4, 9, 2, 6};
    printf("longest: %d\n", bounded_window(a, 8, 4));
    return 0;
}
