#include <stdio.h>

/* Largest sum of any k consecutive values of a[0..n-1]. Needs 1 <= k <= n.
   Values are small enough that every sum fits in an int. */
int best_window(const int a[], int n, int k)
{
    int s = 0, best, i;
    for (i = 0; i < k; i++)
        s += a[i];
    best = s;
    for (i = k; i < n; i++) {
        s += a[i] - a[i - k];
        if (s > best)
            best = s;
    }
    return best;
}

int main(void)
{
    int a[] = {4, -2, 7, 3, -8, 9, 6, -1};
    int best = best_window(a, 8, 3);
    printf("best sum %d, average %.2f\n", best, (double)best / 3);
    return 0;
}
