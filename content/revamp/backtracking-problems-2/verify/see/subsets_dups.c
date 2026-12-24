#include <stdio.h>
#include <stdlib.h>

#define MAXN 12

static int cmp_int(const void *x, const void *y)
{
    int u = *(const int *)x, v = *(const int *)y;
    return (u > v) - (u < v);
}

/* Records the selection in cur (len values so far), then
   extends it with every value from index start on. An
   equal value is tried only once at the same place. */
static void grow(const int a[], int n, int start,
                 int len, int cur[], int out[][MAXN],
                 int outlen[], int *cnt)
{
    int i, j;
    for (j = 0; j < len; j++)
        out[*cnt][j] = cur[j];
    outlen[*cnt] = len;
    (*cnt)++;
    for (i = start; i < n; i++) {
        if (i > start && a[i] == a[i - 1])
            continue;
        cur[len] = a[i];
        grow(a, n, i + 1, len + 1, cur, out,
             outlen, cnt);
    }
}

/* Sorts a[0..n-1] (values may repeat), then stores every
   different selection exactly once: row r of out holds
   outlen[r] values in increasing order, and the rows are
   in dictionary order. Returns how many selections. */
int subsets_dups(int a[], int n, int out[][MAXN],
                 int outlen[])
{
    int cur[MAXN], cnt = 0;
    qsort(a, n, sizeof a[0], cmp_int);
    grow(a, n, 0, 0, cur, out, outlen, &cnt);
    return cnt;
}

int main(void)
{
    int a[] = {2, 1, 2, 5};
    static int out[1 << 4][MAXN], outlen[1 << 4];
    int cnt = subsets_dups(a, 4, out, outlen), r, j;
    for (r = 0; r < cnt; r++) {
        printf("[");
        for (j = 0; j < outlen[r]; j++)
            printf(j ? " %d" : "%d", out[r][j]);
        printf("]\n");
    }
    printf("%d selections\n", cnt);
    return 0;
}
