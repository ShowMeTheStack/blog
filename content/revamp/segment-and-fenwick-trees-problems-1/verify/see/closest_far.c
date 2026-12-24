#include <stdio.h>
#include <stdlib.h>

#define MAXN 100000

static int s[MAXN], rk[MAXN], bit[MAXN + 1];
static int m, top;

static int cmp_int(const void *p, const void *q)
{
    int u = *(const int *)p, v = *(const int *)q;
    return (u > v) - (u < v);
}

/* s[0..m-1] = sorted distinct values of a,
   rk[i] = rank (1..m) of a[i], tree emptied */
static void compress(const int a[], int n)
{
    int i, lo, hi, mid;
    for (i = 0; i < n; i++)
        s[i] = a[i];
    qsort(s, (size_t)n, sizeof s[0], cmp_int);
    m = 0;
    for (i = 0; i < n; i++)
        if (m == 0 || s[m - 1] != s[i])
            s[m++] = s[i];
    for (i = 0; i < n; i++) {
        lo = 0;
        hi = m - 1;
        while (lo < hi) {
            mid = (lo + hi) / 2;
            if (s[mid] < a[i])
                lo = mid + 1;
            else
                hi = mid;
        }
        rk[i] = lo + 1;
    }
    for (i = 0; i <= m; i++)
        bit[i] = 0;
    top = 1;
    while (top * 2 <= m)
        top *= 2;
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

/* rank of the k-th smallest */
static int kth(int k)
{
    int pos = 0, step;
    for (step = top; step > 0; step /= 2)
        if (pos + step <= m && bit[pos + step] < k) {
            pos += step;
            k -= bit[pos];
        }
    return pos + 1;
}

/* Smallest |a[i] - a[j]| over all i, j with
   |i - j| >= x (x >= 0; i = j counts when x = 0).
   Returns -1 if no such pair. |a[i]| <= 10^9. */
int closest_far(const int a[], int n, int x)
{
    int j, c, d, best = -1;
    if (x >= n)
        return -1;
    compress(a, n);
    for (j = x; j < n; j++) {
        add(rk[j - x]);
        c = prefix(rk[j]);
        if (c > 0) {
            d = a[j] - s[kth(c) - 1];
            if (best < 0 || d < best)
                best = d;
        }
        if (c < j - x + 1) {
            d = s[kth(c + 1) - 1] - a[j];
            if (best < 0 || d < best)
                best = d;
        }
    }
    return best;
}

int main(void)
{
    int a[] = {10, 4, 17, 9, 13, 6};
    printf("smallest difference %d\n",
           closest_far(a, 6, 2));
    return 0;
}
