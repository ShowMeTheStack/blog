#include <stdio.h>
#include <stdlib.h>

static int cmp_int(const void *x, const void *y)
{
    int u = *(const int *)x, v = *(const int *)y;
    return (u > v) - (u < v);
}

static int dist(int s, int target)
{
    return s > target ? s - target : target - s;
}

/* n >= 3. Sorts a, then returns the sum of 3 elements
   (at different positions) closest to target. */
int closest_sum(int a[], int n, int target)
{
    int i, best;
    qsort(a, n, sizeof a[0], cmp_int);
    best = a[0] + a[1] + a[2];
    for (i = 0; i + 2 < n; i++) {
        int lo = i + 1, hi = n - 1;
        while (lo < hi) {
            int s = a[i] + a[lo] + a[hi];
            if (dist(s, target) < dist(best, target))
                best = s;
            if (s == target)
                return s;
            if (s < target)
                lo++;
            else
                hi--;
        }
    }
    return best;
}

int main(void)
{
    int a[] = {2, 7, -1, 5, -6};
    printf("closest sum = %d\n", closest_sum(a, 5, 9));
    return 0;
}
