#include <stdio.h>

/* a[0..n-1] is sorted, n is odd, and every value appears
   exactly twice except one value that appears once.
   Returns the index of that single value. */
int unpaired(const int a[], int n)
{
    int lo = 0, hi = n - 1, mid;
    while (lo < hi) {
        mid = lo + (hi - lo) / 2;
        if (mid % 2 == 1)
            mid--;  /* pair starts even */
        if (a[mid] == a[mid + 1])
            lo = mid + 2;  /* in step */
        else
            hi = mid;      /* step broken */
    }
    return lo;
}

int main(void)
{
    int a[] = {2, 2, 3, 3, 5, 5, 7, 8, 8, 10, 10};
    int r;
    r = unpaired(a, 11);
    printf("single value %d at index %d\n", a[r], r);
    return 0;
}
