#include <stdio.h>
#include <stdlib.h>

/* How many stretches a[i..j] have a sum that is a multiple of k?
   k >= 1. cnt[r] = how many earlier prefixes left remainder r. */
long div_k_count(const int a[], int n,
                 int k)
{
    long *cnt, P = 0, count = 0;
    int j, r;
    cnt = calloc((size_t)k, sizeof *cnt);
    if (cnt == NULL)
        exit(1);
    cnt[0] = 1;  /* the empty prefix */
    for (j = 0; j < n; j++) {
        P += a[j];
        r = (int)(P % k);
        if (r < 0)   /* sign of P in C */
            r += k;
        count += cnt[r];  /* seen before */
        cnt[r]++;
    }
    free(cnt);
    return count;
}

int main(void)
{
    int a[6] = {3, -5, 4, 2, -6, 1};
    printf("multiples of 4: %ld\n", div_k_count(a, 6, 4));
    return 0;
}
