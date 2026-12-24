#include <stdio.h>

#define M 211  /* table size, prime */
static int key[M], used[M], done[M];

/* the slot of x, or the empty slot where x goes */
static int find(int x)
{
    int h = (int)((unsigned)x % M);
    while (used[h] && key[h] != x)
        h = (h + 1) % M;
    return h;
}

/* Stores in out the values found in both a and b, each
   once, in the order they first appear in b. Returns
   how many. Needs n <= 100 (table size M). */
int common_once(const int a[], int n,
                const int b[], int m,
                int out[])
{
    int i, h, k = 0;
    for (h = 0; h < M; h++)
        used[h] = done[h] = 0;
    for (i = 0; i < n; i++) {
        h = find(a[i]);
        used[h] = 1;
        key[h] = a[i];
    }
    for (i = 0; i < m; i++) {
        h = find(b[i]);
        if (used[h] && !done[h]) {
            done[h] = 1;
            out[k++] = b[i];
        }
    }
    return k;
}

int main(void)
{
    int a[] = {40, 15, 40, 251, 6, 15};
    int b[] = {251, 9, 15, 251, 7, 40, 251, 15};
    int out[8], i, k;
    k = common_once(a, 6, b, 8, out);
    for (i = 0; i < k; i++)
        printf("%d ", out[i]);
    printf("\n%d values\n", k);
    return 0;
}
