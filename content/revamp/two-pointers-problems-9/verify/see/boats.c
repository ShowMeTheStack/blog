#include <stdio.h>
#include <stdlib.h>

static int cmp_int(const void *x, const void *y)
{
    int u = *(const int *)x, v = *(const int *)y;
    return (u > v) - (u < v);
}

/* Sorts w. A boat carries at most 2 people and at most
   limit in weight; every w[i] <= limit. Returns the
   fewest boats that carry everyone. */
int boats(int w[], int n, int limit)
{
    int i = 0, j = n - 1, count = 0;
    qsort(w, n, sizeof w[0], cmp_int);
    while (i <= j) {
        if (w[i] + w[j] <= limit)
            i++;
        j--;
        count++;
    }
    return count;
}

int main(void)
{
    int w[] = {6, 2, 5, 3, 7, 4, 1};
    printf("%d boats\n", boats(w, 7, 7));
    return 0;
}
