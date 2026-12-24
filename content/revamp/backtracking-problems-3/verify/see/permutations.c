#include <stdio.h>

#define MAXN 8

/* Fills place depth of the arrangement with every unused value.
   used[i] says whether a[i] is already inside cur. */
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
        used[i] = 1;
        cur[depth] = a[i];
        place(a, n, depth + 1, used, cur, out, cnt);
        used[i] = 0;
    }
}

/* Stores every arrangement of the n different values of a.
   Returns how many there are (n factorial). */
int permutations(const int a[], int n,
                 int out[][MAXN])
{
    int used[MAXN] = {0}, cur[MAXN], cnt = 0;
    place(a, n, 0, used, cur, out, &cnt);
    return cnt;
}

int main(void)
{
    int a[] = {4, 6, 9};
    int out[6][MAXN];
    int cnt = permutations(a, 3, out), r, j;
    for (r = 0; r < cnt; r++) {
        for (j = 0; j < 3; j++)
            printf(j ? " %d" : "%d", out[r][j]);
        printf("\n");
    }
    printf("%d arrangements\n", cnt);
    return 0;
}
