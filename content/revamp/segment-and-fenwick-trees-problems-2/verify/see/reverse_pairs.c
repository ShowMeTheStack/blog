#include <stdio.h>
#include <stdlib.h>

#define MAXN 50000

static int s[MAXN], bit[MAXN + 1];
static int m;

static int cmp_int(const void *p, const void *q)
{
    int u = *(const int *)p, v = *(const int *)q;
    return (u > v) - (u < v);
}

/* s[0..m-1] = sorted distinct values of a,
   tree emptied */
static void compress(const int a[], int n)
{
    int i;
    for (i = 0; i < n; i++)
        s[i] = a[i];
    qsort(s, (size_t)n, sizeof s[0], cmp_int);
    m = 0;
    for (i = 0; i < n; i++)
        if (m == 0 || s[m - 1] != s[i])
            s[m++] = s[i];
    for (i = 0; i <= m; i++)
        bit[i] = 0;
}

/* how many distinct values are <= v */
static int rank_le(int v)
{
    int lo = 0, hi = m, mid;
    while (lo < hi) {
        mid = (lo + hi) / 2;
        if (s[mid] <= v)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo;
}

/* one more value of rank r */
static void add(int r)
{
    while (r <= m) {
        bit[r]++;
        r += r & -r;
    }
}

/* how many have rank <= r */
static int prefix(int r)
{
    int c = 0;
    while (r > 0) {
        c += bit[r];
        r -= r & -r;
    }
    return c;
}

/* Number of pairs i < j with a[i] > 2 * a[j].
   |a[i]| <= 10^9 and n <= 50000, so every
   2 * a[j] and the answer fit in an int. */
int reverse_pairs(const int a[], int n)
{
    int j, total = 0;
    if (n == 0)
        return 0;
    compress(a, n);
    for (j = 0; j < n; j++) {
        total += j - prefix(rank_le(2 * a[j]));
        add(rank_le(a[j]));
    }
    return total;
}

int main(void)
{
    int a[] = {7, 2, 9, 3, 1, 4};
    printf("pairs %d\n", reverse_pairs(a, 6));
    return 0;
}
