#include <stdio.h>

#define MAXK 16

/* Chooses the number for place depth of the set being built.
   Numbers only go up, so every set is made once, in order. */
static void pick(int n, int k, int start,
                 int depth, int cur[],
                 int out[][MAXK], int *cnt)
{
    int v, j;
    if (depth == k) {
        for (j = 0; j < k; j++)
            out[*cnt][j] = cur[j];
        (*cnt)++;
        return;
    }
    for (v = start; v <= n - (k - depth) + 1; v++) {
        cur[depth] = v;
        pick(n, k, v + 1, depth + 1, cur, out, cnt);
    }
}

/* Stores every set of k different numbers from 1..n,
   each set increasing, the sets in dictionary order.
   Returns how many sets there are. */
int combinations(int n, int k, int out[][MAXK])
{
    int cur[MAXK], cnt = 0;
    pick(n, k, 1, 0, cur, out, &cnt);
    return cnt;
}

int main(void)
{
    int out[16][MAXK];
    int cnt = combinations(5, 3, out), r, j;
    for (r = 0; r < cnt; r++) {
        for (j = 0; j < 3; j++)
            printf(j ? " %d" : "%d", out[r][j]);
        printf("\n");
    }
    printf("%d sets\n", cnt);
    return 0;
}
