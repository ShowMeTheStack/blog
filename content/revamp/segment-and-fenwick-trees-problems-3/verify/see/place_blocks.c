#include <stdio.h>

#define MAXP 50000

/* Fenwick: posts by position */
static int cnt[MAXP + 1];
/* max tree: gap before a post */
static int seg[2 * (MAXP + 1)];
/* leaves 0..maxpos, power of 2 */
static int n1, top;

static int max2(int a, int b)
{
    return a > b ? a : b;
}

static void start(int maxpos)
{
    int i;
    n1 = maxpos + 1;
    for (i = 0; i <= maxpos; i++)
        cnt[i] = 0;
    for (i = 0; i < 2 * n1; i++)
        seg[i] = 0;
    top = 1;
    while (top * 2 <= maxpos)
        top *= 2;
}

/* a post at position p */
static void add(int p)
{
    while (p <= n1 - 1) {
        cnt[p]++;
        p += p & -p;
    }
}

/* posts at positions 1..p */
static int prefix(int p)
{
    int c = 0;
    while (p > 0) {
        c += cnt[p];
        p -= p & -p;
    }
    return c;
}

/* position of the k-th post */
static int kth(int k)
{
    int pos = 0, step;
    for (step = top; step > 0; step /= 2)
        if (pos + step < n1 &&
            cnt[pos + step] < k) {
            pos += step;
            k -= cnt[pos];
        }
    return pos + 1;
}

static void seg_set(int i, int v)
{
    i += n1;
    seg[i] = v;
    for (i /= 2; i >= 1; i /= 2)
        seg[i] = max2(seg[2 * i], seg[2 * i + 1]);
}

/* positions l..r */
static int seg_max(int l, int r)
{
    int best = 0;
    l += n1;
    r += n1 + 1;
    for (; l < r; l /= 2, r /= 2) {
        if (l & 1)
            best = max2(best, seg[l++]);
        if (r & 1)
            best = max2(best, seg[--r]);
    }
    return best;
}

/* Road positions 0..maxpos. Command i is
   t[i] = 1: put a post at x[i] (not used yet), or
   t[i] = 2: can a plank of length len[i] lie
   inside 0..x[i], touching posts allowed but
   no post strictly inside it?
   Writes 1 or 0 per ask into ans, returns the
   number of asks. maxpos <= 50000. */
int place_blocks(int maxpos, int q, const int t[],
                 const int x[], const int len[],
                 int ans[])
{
    int i, c, p, nxt, posts = 0, asks = 0;
    start(maxpos);
    for (i = 0; i < q; i++) {
        if (t[i] == 1) {
            c = prefix(x[i] - 1);
            p = c > 0 ? kth(c) : 0;
            if (c < posts) {
                nxt = kth(c + 1);
                seg_set(nxt, nxt - x[i]);
            }
            seg_set(x[i], x[i] - p);
            add(x[i]);
            posts++;
        } else {
            c = prefix(x[i]);
            p = c > 0 ? kth(c) : 0;
            ans[asks++] = max2(seg_max(0, p),
                               x[i] - p) >= len[i];
        }
    }
    return asks;
}

int main(void)
{
    int t[] = {1, 2, 1, 2, 1, 2, 2, 2};
    int x[] = {5, 12, 10, 12, 8, 15, 9, 7};
    int len[] = {0, 6, 0, 6, 0, 5, 6, 5};
    int ans[8], k, i;
    k = place_blocks(15, 8, t, x, len, ans);
    for (i = 0; i < k; i++)
        printf("%s\n", ans[i] ? "yes" : "no");
    return 0;
}
