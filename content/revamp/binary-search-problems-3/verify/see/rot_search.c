#include <stdio.h>

/* a holds distinct values: a sorted array that was rotated
   (its last r values moved to the front). Returns the
   index of key, or -1. */
int rot_search(const int a[], int n, int key)
{
    int lo = 0, hi = n - 1, mid;
    while (lo <= hi) {
        mid = lo + (hi - lo) / 2;
        if (a[mid] == key)
            return mid;
        /* if a[lo] <= a[mid], lo..mid is sorted */
        if (a[lo] <= a[mid]) {
            if (a[lo] <= key && key < a[mid])
                hi = mid - 1;
            else
                lo = mid + 1;
        } else {   /* mid..hi is sorted */
            if (a[mid] < key && key <= a[hi])
                lo = mid + 1;
            else
                hi = mid - 1;
        }
    }
    return -1;
}

int main(void)
{
    int a[] = {31, 36, 42, 47, 5, 9, 14, 19, 24, 28};
    int r;
    r = rot_search(a, 10, 9);
    printf("9 is at index %d\n", r);
    return 0;
}
