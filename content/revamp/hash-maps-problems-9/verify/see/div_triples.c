#include <stdio.h>

#define M 2053    /* table size, prime; n <= 1000 */
static int key[M], used[M], cnt[M];

/* r mod d as a value in 0..d-1, also for negative r */
static int mod(int r, int d)
{
    r %= d;
    return r < 0 ? r + d : r;
}

/* the slot of residue x, or the empty slot for it */
static int find(int x)
{
    int h = (int)((unsigned)x % M);
    while (used[h] && key[h] != x)
        h = (h + 1) % M;
    return h;
}

/* Counts the triples i < j < k with a[i] + a[j] + a[k]
   divisible by d. The map holds, for each residue, how
   many of a[0..j-1] have it. */
int div_triples(const int a[], int n, int d)
{
    int j, k, h, rj, rk, need, total = 0;
    for (h = 0; h < M; h++)
        used[h] = 0;
    for (j = 0; j < n; j++) {
        rj = mod(a[j], d);
        for (k = j + 1; k < n; k++) {
            rk = mod(a[k], d);
            need = (d - (rj + rk) % d) % d;
            h = find(need);
            if (used[h])
                total += cnt[h];
        }
        h = find(rj);          /* now a[j] joins the map */
        if (!used[h]) {
            used[h] = 1;
            key[h] = rj;
            cnt[h] = 0;
        }
        cnt[h]++;
    }
    return total;
}

int main(void)
{
    int a[] = {3, 1, 4, 1, 5, 9};
    printf("%d triples\n", div_triples(a, 6, 5));
    return 0;
}
