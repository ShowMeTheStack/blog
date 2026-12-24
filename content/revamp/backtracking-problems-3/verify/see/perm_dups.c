#include <stdio.h>
#include <stdlib.h>

#define MAXN 8

static int cmp_int(const void *x, const void *y)
{
    int u = *(const int *)x, v = *(const int *)y;
    return (u > v) - (u < v);
}

/* Fills place depth with every value not yet used. Among
   equal values the earlier copy must go in first, so each
   different arrangement is made exactly once. */
static void place(const int a[], int n, int depth,
                  int used[], int cur[],
                  int out[][MAXN], int *cnt)
{
    int i, j;
    if (depth == n) {
        for (j = 0; j < n; j++)
            out[*cnt][j] = cur[j];
        (*cnt)++;
        return;
    }
    for (i = 0; i < n; i++) {
        if (used[i])
            continue;
        if (i > 0 && a[i] == a[i - 1]
            && !used[i - 1])
            continue;
        used[i] = 1;
        cur[depth] = a[i];
        place(a, n, depth + 1, used, cur, out, cnt);
        used[i] = 0;
    }
}

/* Sorts a[0..n-1] (values may repeat), then stores every
   different arrangement once, in dictionary order.
   Returns how many there are. */
int perm_dups(int a[], int n, int out[][MAXN])
{
    int used[MAXN] = {0}, cur[MAXN], cnt = 0;
    qsort(a, n, sizeof a[0], cmp_int);
    place(a, n, 0, used, cur, out, &cnt);
    return cnt;
}

int main(void)
{
    int a[] = {6, 4, 4, 6};
    int out[24][MAXN];
    int cnt = perm_dups(a, 4, out), r, j;
    for (r = 0; r < cnt; r++) {
        for (j = 0; j < 4; j++)
            printf(j ? " %d" : "%d", out[r][j]);
        printf("\n");
    }
    printf("%d arrangements\n", cnt);
    return 0;
}
