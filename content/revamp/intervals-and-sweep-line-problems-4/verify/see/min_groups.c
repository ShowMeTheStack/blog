#include <stdio.h>
#include <stdlib.h>

static int cmp_groups(const void *x, const void *y)
{
    int p = *(const int *)x, q = *(const int *)y;
    return (p > q) - (p < q);
}

/* Range k is the closed range [lo[k], hi[k]] (lo <= hi), so two ranges that
   share even one point must be in different groups. Returns the fewest groups
   so that the ranges inside each group are disjoint. Sorts lo and hi separately. */
int min_groups(int lo[], int hi[], int n)
{
    int i = 0, j = 0, now = 0, best = 0;
    qsort(lo, (size_t)n, sizeof lo[0], cmp_groups);
    qsort(hi, (size_t)n, sizeof hi[0], cmp_groups);
    while (i < n) {
        if (lo[i] <= hi[j]) {
            now++;
            i++;
            if (now > best)
                best = now;
        } else {
            now--;
            j++;
        }
    }
    return best;
}

int main(void)
{
    int lo[] = {1, 4, 2, 6, 7, 5};
    int hi[] = {4, 6, 5, 9, 8, 7};
    int lo2[] = {1, 3, 5};
    int hi2[] = {3, 5, 7};
    int k1, k2;
    k1 = min_groups(lo, hi, 6);
    k2 = min_groups(lo2, hi2, 3);
    printf("groups needed: %d\n", k1);
    printf("touching chain: %d\n", k2);
    return 0;
}
