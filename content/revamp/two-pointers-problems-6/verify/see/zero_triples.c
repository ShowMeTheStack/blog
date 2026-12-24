#include <stdio.h>
#include <stdlib.h>

static int cmp_int(const void *x, const void *y)
{
    int u = *(const int *)x, v = *(const int *)y;
    return (u > v) - (u < v);
}

static void put(int t[3], int x, int y, int z)
{
    t[0] = x;
    t[1] = y;
    t[2] = z;
}

/* Sorts a, then stores every triple of values with sum 0 once
   in out[k][0..2], smallest first. Returns the number found. */
int zero_triples(int a[], int n, int out[][3])
{
    int i, k = 0;
    qsort(a, n, sizeof a[0], cmp_int);
    for (i = 0; i + 2 < n; i++) {
        int lo = i + 1, hi = n - 1;
        if (i > 0 && a[i] == a[i - 1])
            continue;
        while (lo < hi) {
            int s = a[i] + a[lo] + a[hi];
            if (s < 0)
                lo++;
            else if (s > 0)
                hi--;
            else {
                put(out[k++], a[i], a[lo], a[hi]);
                lo++;
                hi--;
                while (lo < hi && a[lo] == a[lo - 1])
                    lo++;
            }
        }
    }
    return k;
}

int main(void)
{
    int a[] = {2, -1, 0, -4, 5, -1, -4, -4};
    int out[64][3];
    int k = zero_triples(a, 8, out), t;
    for (t = 0; t < k; t++)
        printf("%d %d %d\n", out[t][0], out[t][1], out[t][2]);
    printf("%d triples\n", k);
    return 0;
}
