#include <stdio.h>

/* The garden is the segment from 0 to n.
   Tap i stands at point i and waters from
   i - range[i] to i + range[i]. reach[] is
   scratch space for n + 1 ints. Returns the
   fewest taps that water the whole garden,
   or -1 if that is impossible. */
int garden_taps(int n, const int range[],
                int reach[])
{
    int i, lo, hi;
    int taps = 0, end = 0, far = 0;
    for (i = 0; i <= n; i++)
        reach[i] = 0;
    /* reach[lo]: furthest water from lo */
    for (i = 0; i <= n; i++) {
        lo = i - range[i];
        if (lo < 0)
            lo = 0;
        hi = i + range[i];
        if (hi > n)
            hi = n;
        if (hi > reach[lo])
            reach[lo] = hi;
    }
    /* fewest jumps along the garden */
    for (i = 0; i < n; i++) {
        if (reach[i] > far)
            far = reach[i];
        if (i == end) {
            if (far <= i)
                return -1;
            taps++;
            end = far;
        }
    }
    return taps;
}

int main(void)
{
    int a[] = {1, 0, 2, 1, 0, 3, 0, 1};
    int b[] = {1, 0, 0, 1, 0, 1};
    int reach[8], t;
    t = garden_taps(7, a, reach);
    printf("garden 0 to 7: minimum taps %d\n", t);
    t = garden_taps(5, b, reach);
    if (t < 0)
        printf("garden 0 to 5: not possible\n");
    else
        printf("garden 0 to 5: minimum taps %d\n", t);
    return 0;
}
