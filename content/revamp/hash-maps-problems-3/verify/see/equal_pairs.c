#include <stdio.h>

#define M 211  /* table size, prime */
static int key[M], cnt[M], used[M];

/* the slot of x, or the empty slot where x goes */
static int find(int x)
{
    int h = (int)((unsigned)x % M);
    while (used[h] && key[h] != x)
        h = (h + 1) % M;
    return h;
}

/* The number of pairs i < j with a[i] == a[j].
   Needs n <= 100 (table size M). */
int equal_pairs(const int a[], int n)
{
    int i, h, pairs = 0;
    for (h = 0; h < M; h++)
        used[h] = cnt[h] = 0;
    for (i = 0; i < n; i++) {
        h = find(a[i]);
        if (!used[h]) {
            used[h] = 1;
            key[h] = a[i];
        }
        pairs += cnt[h];  /* 1 per earlier copy */
        cnt[h]++;
    }
    return pairs;
}

int main(void)
{
    int a[] = {12, 223, 12, 12, 223, 7};
    printf("equal pairs: %d\n", equal_pairs(a, 6));
    return 0;
}
