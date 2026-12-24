#include <stdio.h>

/* Walls of height h[0..n-1], each 1 wide. Returns the units of
   water that stay between them after rain. Over a cell the water
   stands up to the lower of the tallest wall on its left and the
   tallest on its right. lmax is the tallest wall seen from the
   left end so far, rmax the tallest seen from the right end. */
int trapped_water(const int h[], int n)
{
    int lo = 0, hi = n - 1, lmax = 0, rmax = 0;
    int water = 0;
    while (lo <= hi) {
        if (lmax <= rmax) {     /* left is lower */
            if (h[lo] > lmax)
                lmax = h[lo];   /* new tallest */
            water += lmax - h[lo];
            lo++;
        } else {                /* right is lower */
            if (h[hi] > rmax)
                rmax = h[hi];
            water += rmax - h[hi];
            hi--;
        }
    }
    return water;
}

int main(void)
{
    int h[] = {3, 0, 2, 0, 4, 1, 2};
    printf("%d\n", trapped_water(h, 7));
    return 0;
}
