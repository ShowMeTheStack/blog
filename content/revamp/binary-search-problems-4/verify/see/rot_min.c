#include <stdio.h>

/* a holds n >= 1 distinct values: a sorted array that was
   rotated. Returns the index of the smallest value, which
   is also the number of places the array was rotated. */
int rot_min(const int a[], int n)
{
    int lo = 0, hi = n - 1, mid;
    while (lo < hi) {
        mid = lo + (hi - lo) / 2;
        if (a[mid] > a[hi])
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo;
}

int main(void)
{
    int a[] = {22, 27, 35, 41, 48, 2, 8, 13, 17};
    int k = rot_min(a, 9);
    printf("smallest %d at index %d\n", a[k], k);
    return 0;
}
