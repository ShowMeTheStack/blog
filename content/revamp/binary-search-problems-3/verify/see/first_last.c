#include <stdio.h>

/* a is sorted. Index of the leftmost key, or -1. */
int first_pos(const int a[], int n, int key)
{
    int lo = 0, hi = n, mid;
    while (lo < hi) {
        mid = lo + (hi - lo) / 2;
        if (a[mid] < key)
            lo = mid + 1;
        else
            hi = mid;
    }
    if (lo < n && a[lo] == key)
        return lo;
    return -1;
}

/* a is sorted. Index of the rightmost key, or -1. */
int last_pos(const int a[], int n, int key)
{
    int lo = 0, hi = n, mid;
    while (lo < hi) {
        mid = lo + (hi - lo) / 2;
        if (a[mid] <= key)
            lo = mid + 1;
        else
            hi = mid;
    }
    if (lo > 0 && a[lo - 1] == key)
        return lo - 1;
    return -1;
}

int main(void)
{
    int a[] = {1, 3, 3, 5, 5, 5, 5, 8, 9, 9, 12};
    int f, l;
    f = first_pos(a, 11, 5);
    l = last_pos(a, 11, 5);
    printf("first %d, last %d\n", f, l);
    return 0;
}
