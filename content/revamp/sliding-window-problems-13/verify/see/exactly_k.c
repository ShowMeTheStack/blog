#include <stdio.h>

/* Counts the windows of a[0..n-1] that hold at most
   k different values. Every a[i] is in 1..n, so
   cnt[v] counts value v; cnt has room for n + 1. */
long at_most(const int a[], int n, int k,
             int cnt[])
{
    int l = 0, r, v, kinds = 0;
    long total = 0;
    for (v = 0; v <= n; v++)
        cnt[v] = 0;
    for (r = 0; r < n; r++) {
        v = a[r];  /* enters */
        if (cnt[v] == 0)
            kinds++;  /* a new value */
        cnt[v]++;
        while (kinds > k) {  /* shrink */
            v = a[l];  /* leaves */
            cnt[v]--;
            if (cnt[v] == 0)
                kinds--;  /* a value gone */
            l++;
        }
        total += r - l + 1;  /* end at r */
    }
    return total;
}

/* Counts the windows with exactly k different
   values: at most k, minus at most k - 1. */
long exactly_k(const int a[], int n, int k,
               int cnt[])
{
    long more, fewer;
    if (k < 1)
        return 0;
    more = at_most(a, n, k, cnt);
    fewer = at_most(a, n, k - 1, cnt);
    return more - fewer;
}

int main(void)
{
    int a[] = {1, 1, 2, 1, 3, 2, 3};
    int cnt[8];
    long w = exactly_k(a, 7, 2, cnt);
    printf("%ld windows\n", w);
    return 0;
}
