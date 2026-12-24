#include <stdio.h>

/* a[0..n-1] is sorted; return the first index i with
   a[i] >= key, or n if there is none: the place where key
   can be inserted to keep the array sorted */
int insert_pos(const int a[], int n, int key)
{
    int lo = 0, hi = n, mid;
    while (lo < hi) {
        mid = lo + (hi - lo) / 2;
        if (a[mid] < key)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo;
}

int main(void)
{
    int a[7] = {3, 7, 7, 12, 18, 25, 31};
    printf("key 9 goes at index %d\n", insert_pos(a, 7, 9));
    printf("key 7 goes at index %d\n", insert_pos(a, 7, 7));
    printf("key 40 goes at index %d\n", insert_pos(a, 7, 40));
    return 0;
}
