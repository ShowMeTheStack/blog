#include <stdio.h>
#include <stdlib.h>

#define MAXLEN 32

static int cmp_int(const void *x, const void *y)
{
    int u = *(const int *)x, v = *(const int *)y;
    return (u > v) - (u < v);
}

/* Adds coins from index start on to the pile in cur
   (depth coins so far). Each coin is used at most once,
   and an equal coin is tried only once at the same place. */
static void grow(const int c[], int m, int start,
                 int left, int depth, int cur[],
                 int out[][MAXLEN], int *cnt)
{
    int i, j;
    if (left == 0) {
        for (j = 0; j < depth; j++)
            out[*cnt][j] = cur[j];
        out[*cnt][depth] = 0;
        (*cnt)++;
        return;
    }
    for (i = start; i < m && c[i] <= left; i++) {
        if (i > start && c[i] == c[i - 1])
            continue;
        cur[depth] = c[i];
        grow(c, m, i + 1, left - c[i], depth + 1,
             cur, out, cnt);
    }
}

/* Sorts the coins coin[0..m-1] (all above 0, values may
   repeat), then stores every different pile that adds up
   to target, each coin used at most once. A pile is its
   values smallest first and a 0 after the last one.
   Returns the number of piles. */
int once_piles(int coin[], int m, int target,
               int out[][MAXLEN])
{
    int cur[MAXLEN], cnt = 0;
    qsort(coin, m, sizeof coin[0], cmp_int);
    grow(coin, m, 0, target, 0, cur, out, &cnt);
    return cnt;
}

int main(void)
{
    int coin[] = {3, 1, 3, 2, 6, 1};
    int out[16][MAXLEN];
    int cnt = once_piles(coin, 6, 7, out), r, j;
    for (r = 0; r < cnt; r++) {
        for (j = 0; out[r][j] != 0; j++)
            printf(j ? " + %d" : "%d", out[r][j]);
        printf(" = 7\n");
    }
    printf("%d piles\n", cnt);
    return 0;
}
