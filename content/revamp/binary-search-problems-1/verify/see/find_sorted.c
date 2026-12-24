#include <stdio.h>

/* a[0..n-1] is sorted; return an index holding key, or -1 */
int find_sorted(const int a[], int n, int key)
{
    int lo = 0, hi = n - 1, mid;
    while (lo <= hi) {
        mid = lo + (hi - lo) / 2;
        if (a[mid] == key)
            return mid;
        if (a[mid] < key)
            lo = mid + 1;
        else
            hi = mid - 1;
    }
    return -1;
}

int main(void)
{
    int a[10] = {2, 5, 8, 12, 16, 23, 38, 56, 72, 91};
    printf("key 23 at index %d\n", find_sorted(a, 10, 23));
    printf("key 40 at index %d\n", find_sorted(a, 10, 40));
    return 0;
}
