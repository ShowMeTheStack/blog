#include <stdio.h>

/* a is sorted, may hold negatives. Stores the squares
   of its elements, in increasing order, in out[0..n-1]. */
void sorted_squares(const int a[], int n, int out[])
{
    int lo = 0, hi = n - 1, k = n - 1;
    while (lo <= hi) {
        int L = a[lo] * a[lo];
        int R = a[hi] * a[hi];
        if (L > R) {
            out[k--] = L;
            lo++;
        } else {
            out[k--] = R;
            hi--;
        }
    }
}

int main(void)
{
    int a[] = {-7, -3, 2, 3, 11};
    int out[5], i;
    sorted_squares(a, 5, out);
    for (i = 0; i < 5; i++)
        printf("%d ", out[i]);
    printf("\n");
    return 0;
}
