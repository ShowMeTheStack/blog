#include <stdio.h>
#include <stdlib.h>

static int cmp_rooms(const void *x, const void *y)
{
    int p = *(const int *)x, q = *(const int *)y;
    return (p > q) - (p < q);
}

/* Meeting k runs from lo[k] up to, but not including, hi[k] (lo < hi), so a
   meeting may start exactly when another ends. Returns the fewest rooms.
   Sorts lo and hi separately. */
int min_rooms(int lo[], int hi[], int n)
{
    int i = 0, j = 0, now = 0, best = 0;
    qsort(lo, (size_t)n, sizeof lo[0], cmp_rooms);
    qsort(hi, (size_t)n, sizeof hi[0], cmp_rooms);
    while (i < n) {
        if (lo[i] < hi[j]) {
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
    int lo[] = {9, 10, 11, 12, 14, 9};
    int hi[] = {12, 13, 14, 15, 16, 10};
    int k;
    k = min_rooms(lo, hi, 6);
    printf("rooms needed: %d\n", k);
    return 0;
}
