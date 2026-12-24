#include <stdio.h>

/* a is m x k, b is k x n, c is m x n, all stored row by row
   (a[i * k + t]). Computes c = a times b. Most entries of a
   and b are 0, so a 0 in a is skipped before the inner loop. */
void sparse_mul(const int a[], const int b[], int c[],
                int m, int k, int n)
{
    int i, t, j, x;
    for (i = 0; i < m * n; i++)
        c[i] = 0;
    for (i = 0; i < m; i++)
        for (t = 0; t < k; t++) {
            x = a[i * k + t];
            if (x == 0)
                continue;
            for (j = 0; j < n; j++)
                c[i * n + j] += x * b[t * n + j];
        }
}

/* Keep only the nonzero entries of b (k x n). Row t of b is
   the entries start[t] .. start[t + 1] - 1 of col[] (the
   column) and val[] (the value). Returns how many entries. */
int pack_rows(const int b[], int k, int n,
              int start[], int col[], int val[])
{
    int t, j, cnt = 0;
    for (t = 0; t < k; t++) {
        start[t] = cnt;
        for (j = 0; j < n; j++)
            if (b[t * n + j] != 0) {
                col[cnt] = j;
                val[cnt] = b[t * n + j];
                cnt++;
            }
    }
    start[k] = cnt;
    return cnt;
}

/* The same product, but the inner loop visits only the
   nonzero entries of row t of b. */
void sparse_mul_packed(const int a[], int m, int k, int n,
                       const int start[], const int col[],
                       const int val[], int c[])
{
    int i, t, p, x;
    for (i = 0; i < m * n; i++)
        c[i] = 0;
    for (i = 0; i < m; i++)
        for (t = 0; t < k; t++) {
            x = a[i * k + t];
            if (x == 0)
                continue;
            for (p = start[t]; p < start[t + 1]; p++)
                c[i * n + col[p]] += x * val[p];
        }
}

int main(void)
{
    int a[3][4] = {{2, 0, 0, 0}, {0, 0, 3, 0}, {4, 0, 0, -1}};
    int b[4][3] = {{0, 5, 0}, {0, 0, 0}, {0, 0, 6}, {7, 0, 0}};
    int c[3][3], d[3][3], start[5], col[12], val[12];
    int i, j, cnt;
    sparse_mul(&a[0][0], &b[0][0], &c[0][0], 3, 4, 3);
    printf("c = a times b\n");
    for (i = 0; i < 3; i++) {
        for (j = 0; j < 3; j++)
            printf(j ? " %d" : "%d", c[i][j]);
        printf("\n");
    }
    cnt = pack_rows(&b[0][0], 4, 3, start, col, val);
    printf("b keeps %d entries\n", cnt);
    printf("start:");
    for (i = 0; i <= 4; i++)
        printf(" %d", start[i]);
    printf("\ncol:");
    for (i = 0; i < cnt; i++)
        printf(" %d", col[i]);
    printf("\nval:");
    for (i = 0; i < cnt; i++)
        printf(" %d", val[i]);
    printf("\n");
    sparse_mul_packed(&a[0][0], 3, 4, 3, start, col, val, &d[0][0]);
    printf("packed gives the same: %s\n",
           d[0][1] == c[0][1] && d[2][0] == c[2][0] ? "yes" : "no");
    return 0;
}
