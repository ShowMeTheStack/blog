#include <stdio.h>

/* a is a sorted array that was rotated (its last r values moved
   to the front); values MAY repeat. Returns 1 if key is in a,
   else 0. When a[lo], a[mid] and a[hi] are all equal we cannot
   tell which half is sorted, so both ends shrink by one. */
int rot_search_dups(const int a[], int n, int key)
{
    int lo = 0, hi = n - 1, mid;
    while (lo <= hi) {
        mid = lo + (hi - lo) / 2;
        if (a[mid] == key)
            return 1;
        if (a[lo] == a[mid] && a[mid] == a[hi]) {
            lo++; hi--;
        } else if (a[lo] <= a[mid]) {
            if (a[lo] <= key && key < a[mid])
                hi = mid - 1;
            else
                lo = mid + 1;
        } else {                /* mid..hi sorted */
            if (a[mid] < key && key <= a[hi])
                lo = mid + 1;
            else
                hi = mid - 1;
        }
    }
    return 0;
}

int main(void)
{
    int a[] = {5, 5, 6, 9, 1, 5, 5, 5, 5};
    int r;
    r = rot_search_dups(a, 9, 6);
    printf("6: %s\n", r ? "yes" : "no");
    r = rot_search_dups(a, 9, 2);
    printf("2: %s\n", r ? "yes" : "no");
    return 0;
}
