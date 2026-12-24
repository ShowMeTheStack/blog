#include <stdio.h>

/* a[] holds only 0s and 1s. Delete exactly
   one element: return the longest run of
   1s that can remain (0 if none). */
int ones_del(const int a[], int n)
{
    int lo = 0, hi, zeros = 0, best = 0;
    for (hi = 0; hi < n; hi++) {
        if (a[hi] == 0)
            zeros++;
        /* 2 zeros in the window: shrink */
        while (zeros > 1) {
            if (a[lo] == 0)
                zeros--;
            lo++;
        }
        /* length - 1 = ones that stay */
        if (hi - lo > best)
            best = hi - lo;
    }
    return best;
}

int main(void)
{
    int a[] = {1, 1, 0, 1, 1, 1, 0, 1, 1, 1};
    int n = (int)(sizeof a / sizeof a[0]);
    printf("longest run after one deletion: %d\n", ones_del(a, n));
    return 0;
}
