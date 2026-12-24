#include <stdio.h>
#include <stdlib.h>

/* cnt[v + 100] = how often the value v appears */
static int cnt[201];

/* rarer value first; same count: the larger value first */
static int cmp_rare(const void *x, const void *y)
{
    int u = *(const int *)x, v = *(const int *)y;
    if (cnt[u + 100] != cnt[v + 100])
        return cnt[u + 100] - cnt[v + 100];
    return (u < v) - (u > v);
}

/* a holds n values from -100 to 100. Rearranges a so that the
   values that appear fewer times come first; values that appear
   equally often stand in decreasing order. */
void rare_first(int a[], int n)
{
    int i;
    for (i = 0; i < 201; i++)
        cnt[i] = 0;
    for (i = 0; i < n; i++)
        cnt[a[i] + 100]++;
    qsort(a, (size_t)n, sizeof a[0], cmp_rare);
}

int main(void)
{
    int a[] = {4, 4, 1, 7, 7, 7, 2, 2};
    int i;
    rare_first(a, 8);
    for (i = 0; i < 8; i++)
        printf("%d%c", a[i], i < 7 ? ' ' : '\n');
    return 0;
}
