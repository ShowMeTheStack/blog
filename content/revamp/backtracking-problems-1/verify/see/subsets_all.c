#include <stdio.h>

#define MAXN 10

const int *vals;               /* the input list */
int total;                     /* its length */
/* the selection built so far */
int pick[MAXN], len;
/* finished selections, one row each */
int (*sel)[MAXN];
int *sellen;
int nsel;

void grow(int start)       /* next from start on */
{
    int i, j;
    for (j = 0; j < len; j++)  /* store this node */
        sel[nsel][j] = pick[j];
    sellen[nsel++] = len;
    for (i = start; i < total; i++) {
        pick[len++] = vals[i]; /* choose */
        grow(i + 1);           /* explore */
        len--;                 /* unchoose */
    }
}

/* Stores every selection of a[0..n-1] (different values, n <= MAXN),
   elements in list order, and returns how many: 2^n. */
int all_subsets(const int a[], int n,
                int dest[][MAXN], int destlen[])
{
    vals = a, total = n, len = 0;
    sel = dest, sellen = destlen, nsel = 0;
    grow(0);
    return nsel;
}

int main(void)
{
    static int res[1 << MAXN][MAXN], rlen[1 << MAXN];
    int a[] = {2, 5, 9};
    int k, i, j;
    k = all_subsets(a, 3, res, rlen);
    for (i = 0; i < k; i++) {
        printf("[");
        for (j = 0; j < rlen[i]; j++)
            printf(j ? " %d" : "%d", res[i][j]);
        printf("]\n");
    }
    printf("%d selections\n", k);
    return 0;
}
