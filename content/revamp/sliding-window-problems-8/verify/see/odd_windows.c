#include <stdio.h>

/* Number of windows of a[0..n-1] that hold at most k odd
   values; 0 when k < 0. */
static int at_most(const int a[],
                   int n, int k)
{
    int i = 0, j, odd = 0, count = 0;
    if (k < 0)
        return 0;
    for (j = 0; j < n; j++) {
        if (a[j] % 2 != 0) /* enters */
            odd++;
        while (odd > k) {
            if (a[i] % 2 != 0) /* leaves */
                odd--;
            i++;
        }
        count += j - i + 1;
    }
    return count;
}

/* Number of windows of a[0..n-1] (positive values) that
   hold exactly k odd values. */
int odd_windows(const int a[], int n, int k)
{
    return at_most(a, n, k)
        - at_most(a, n, k - 1);
}

int main(void)
{
    int a[] = {2, 1, 1, 4, 1, 2};
    printf("windows: %d\n", odd_windows(a, 6, 2));
    return 0;
}
