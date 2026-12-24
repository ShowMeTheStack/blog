#include <stdio.h>

/* a[0..n-1] holds only 0 and 1. Length of the longest run of consecutive 1s. */
int ones_run(const int a[], int n)
{
    int i, run = 0, best = 0;
    for (i = 0; i < n; i++) {
        if (a[i] == 1)
            run++;
        else
            run = 0;
        if (run > best)
            best = run;
    }
    return best;
}

int main(void)
{
    int a[] = {1, 1, 0, 1, 1, 1, 0, 1};
    printf("longest run of 1s: %d\n", ones_run(a, 8));
    return 0;
}
