#include <stdio.h>
#include <stdlib.h>

#define MAXLEN 32

static int cmp_int(const void *x, const void *y)
{
    int u = *(const int *)x, v = *(const int *)y;
    return (u > v) - (u < v);
}

/* Adds more coins to the pile in cur (depth coins so far).
   Only coins from index start on may be used, so a pile
   is never built twice in another order. */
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
        cur[depth] = c[i];
        grow(c, m, i, left - c[i], depth + 1,
             cur, out, cnt);
    }
}

/* Sorts the coin values coin[0..m-1] (all different, all
   above 0), then stores every pile of coins that adds up
   to target, each coin value may be used again and again.
   A pile is stored as its values, smallest first, and a 0
   after the last one. Returns the number of piles. */
int coin_piles(int coin[], int m, int target,
               int out[][MAXLEN])
{
    int cur[MAXLEN], cnt = 0;
    qsort(coin, m, sizeof coin[0], cmp_int);
    grow(coin, m, 0, target, 0, cur, out, &cnt);
    return cnt;
}

int main(void)
{
    int coin[] = {4, 2, 7};
    int out[16][MAXLEN];
    int cnt = coin_piles(coin, 3, 11, out), r, j;
    for (r = 0; r < cnt; r++) {
        for (j = 0; out[r][j] != 0; j++)
            printf(j ? " + %d" : "%d", out[r][j]);
        printf(" = 11\n");
    }
    printf("%d piles\n", cnt);
    return 0;
}
