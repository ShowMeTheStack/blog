#include <stdio.h>

int main(void) {
    int a[] = {-2, 1, -3, 4, -1, 2, 1, -5, 4};
    int n = sizeof a / sizeof a[0];
    int cur = a[0], best = a[0];   /* best sum ending at j, best overall */
    int start = 0, bs = 0, be = 0;
    int j;
    for (j = 1; j < n; j++) {
        if (cur < 0) {             /* a negative running sum only hurts */
            cur = a[j];
            start = j;
        } else {
            cur += a[j];
        }
        if (cur > best) {
            best = cur;
            bs = start;
            be = j;
        }
    }
    printf("best sum %d in a[%d..%d]\n", best, bs, be);
    return 0;
}
