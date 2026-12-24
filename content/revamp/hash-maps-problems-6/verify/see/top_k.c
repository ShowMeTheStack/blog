#include <stdio.h>

#define M 211  /* table size, prime */
#define MAXN 100
static int key[M], cnt[M], used[M];

/* the slot of x, or the empty slot where x goes */
static int find(int x)
{
    int h = (int)((unsigned)x % M);
    while (used[h] && key[h] != x)
        h = (h + 1) % M;
    return h;
}

/* Stores in out the k most frequent values of a, most
   frequent first (ties in any order). Returns how many
   it stored: k, or fewer if a has fewer distinct
   values. Needs n <= 100. */
int top_k(const int a[], int n, int k,
          int out[])
{
    int head[MAXN + 1], next[M];
    int i, h, c, got = 0;
    for (h = 0; h < M; h++)
        used[h] = cnt[h] = 0;
    for (i = 0; i < n; i++) {
        h = find(a[i]);
        used[h] = 1;
        key[h] = a[i];
        cnt[h]++;
    }
    for (c = 0; c <= n; c++)
        head[c] = -1;
    for (h = 0; h < M; h++)
        if (used[h]) {     /* bucket = count */
            next[h] = head[cnt[h]];
            head[cnt[h]] = h;
        }
    for (c = n; c >= 1 && got < k; c--)
        for (h = head[c]; h != -1 && got < k;
             h = next[h])
            out[got++] = key[h];
    return got;
}

int main(void)
{
    int a[] = {4, 1, 1, 7, 4, 4, 9, 1, 7, 4};
    int out[10], i, got;
    got = top_k(a, 10, 2, out);
    for (i = 0; i < got; i++)
        printf("%d ", out[i]);
    printf("\n%d values\n", got);
    return 0;
}
