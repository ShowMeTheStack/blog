#include <stdio.h>

/* a[0..n-1] holds only 0 and 1. Length of the longest run of consecutive cells
   that becomes all 1s after at most k of its 0s are flipped to 1. */
int ones_after_flips(const int a[], int n, int k)
{
    int left = 0, right, zeros = 0, best = 0;
    for (right = 0; right < n; right++) {
        if (a[right] == 0)
            zeros++;
        while (zeros > k) {
            if (a[left] == 0)
                zeros--;
            left++;
        }
        if (right - left + 1 > best)
            best = right - left + 1;
    }
    return best;
}

int main(void)
{
    int a[] = {1, 0, 1, 1, 0, 1, 0, 1, 1, 1};
    printf("longest run after 2 flips: %d\n", ones_after_flips(a, 10, 2));
    return 0;
}
