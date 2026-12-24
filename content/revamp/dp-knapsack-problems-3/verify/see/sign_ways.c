#include <stdio.h>

#define MAXS 4000

/* Put + or - in front of every number (all >= 0) so the
   total becomes target. Counts the ways. The numbers with
   a minus have sum m, so s - 2m = target and
   m = (s - target) / 2: count groups with that sum. */
unsigned long sign_ways(const int a[], int n, int target)
{
    unsigned long ways[MAXS + 1];
    int s = 0, need, i, j;
    for (i = 0; i < n; i++)
        s += a[i];
    if (target > s || -target > s || (s - target) % 2 != 0)
        return 0;
    need = (s - target) / 2;
    for (j = 0; j <= need; j++)
        ways[j] = 0;
    ways[0] = 1;
    for (i = 0; i < n; i++)
        for (j = need; j >= a[i]; j--)
            ways[j] += ways[j - a[i]];
    return ways[need];
}

int main(void)
{
    int a[] = {2, 3, 1, 2, 2};
    printf("%lu ways\n", sign_ways(a, 5, 4));
    return 0;
}
