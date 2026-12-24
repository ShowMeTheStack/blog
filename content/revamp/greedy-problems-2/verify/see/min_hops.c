#include <stdio.h>

/* a[i] is the longest hop allowed from cell i.
   Returns the fewest hops from cell 0 to the last
   cell, or -1 if it cannot be reached. n >= 1. */
int min_hops(const int a[], int n)
{
    int hops = 0, end = 0, far = 0, i;
    for (i = 0; i < n - 1; i++) {
        if (i + a[i] > far)
            far = i + a[i];
        if (i == end) {
            if (far <= i)
                return -1;
            hops++;
            end = far;
            if (end >= n - 1)
                break;
        }
    }
    return hops;
}

int main(void)
{
    int a[] = {3, 2, 4, 1, 1, 1, 5, 1, 1};
    int b[] = {1, 1, 0, 3, 1};
    int r1, r2;
    r1 = min_hops(a, 9);
    r2 = min_hops(b, 5);
    printf("first row: %d hops\n", r1);
    printf("second row: %d\n", r2);
    return 0;
}
