#include <stdio.h>

/* All values are positive and target >= 1. Returns the length of the shortest
   run of consecutive values whose sum is at least target, or 0 if none. */
int short_stretch(const int a[], int n, int target)
{
    int left = 0, right, s = 0, best = 0;
    for (right = 0; right < n; right++) {
        s += a[right];
        while (s >= target) {
            if (best == 0 || right - left + 1 < best)
                best = right - left + 1;
            s -= a[left];
            left++;
        }
    }
    return best;
}

int main(void)
{
    int a[] = {5, 1, 3, 2, 7, 1, 4};
    printf("shortest length %d\n", short_stretch(a, 7, 10));
    return 0;
}
