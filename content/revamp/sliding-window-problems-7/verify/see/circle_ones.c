#include <stdio.h>

/* a[0..n-1] holds 0s and 1s placed on a circle (a[n-1]
   sits next to a[0]). A swap exchanges the values of any
   two positions. Returns the fewest swaps that gather
   every 1 into one block of the circle. */
int circle_ones(const int a[], int n)
{
    int k = 0, ones = 0, most, i;
    for (i = 0; i < n; i++)
        k += a[i];      /* count the 1s */
    for (i = 0; i < k; i++)
        ones += a[i];   /* a[0..k-1] */
    most = ones;
    for (i = 1; i < n; i++) {
        ones -= a[i - 1];   /* leaves */
        ones += a[(i + k - 1) % n]; /* in */
        if (ones > most)
            most = ones;
    }
    return k - most;
}

int main(void)
{
    int a[] = {1, 0, 0, 1, 0, 0, 0, 1};
    printf("fewest swaps: %d\n", circle_ones(a, 8));
    return 0;
}
