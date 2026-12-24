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

/* How many elements have a value with the highest
   count. Needs n <= 100 (table size M). */
int top_count(const int a[], int n)
{
    int i, h, best = 0, total = 0;
    for (h = 0; h < M; h++)
        used[h] = cnt[h] = 0;
    for (i = 0; i < n; i++) {
        h = find(a[i]);
        if (!used[h]) {
            used[h] = 1;
            key[h] = a[i];
        }
        cnt[h]++;
        if (cnt[h] > best) {
            best = cnt[h];    /* a new top count */
            total = best;     /* only this value */
        } else if (cnt[h] == best)
            total += best;    /* one more on top */
    }
    return total;
}

int main(void)
{
    int a[] = {4, 9, 4, 2, 9, 7};
    printf("elements with the top count: %d\n", top_count(a, 6));
    return 0;
}
