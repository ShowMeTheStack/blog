#include <stdio.h>

/* Leftmost index i with a[0] + ... + a[i-1] == a[i+1] + ... + a[n-1].
   An empty side counts as 0. Returns -1 if there is none. */
int pivot(const int a[], int n)
{
    long total = 0, left = 0;
    int i;
    for (i = 0; i < n; i++)
        total += a[i];
    for (i = 0; i < n; i++) {
        /* right = total - left - a[i] */
        if (left == total - left - a[i])
            return i;
        left += a[i];
    }
    return -1;
}

int main(void)
{
    int a[6] = {3, 1, 2, 9, 4, 2};
    int b[4] = {2, 3, 4, 1};
    printf("pivot %d\n", pivot(a, 6));
    printf("pivot %d\n", pivot(b, 4));
    return 0;
}
