#include <stdio.h>

struct span {
    int lo;
    int hi;
};

#define MAXN 64

/* a (n ranges) and b (m ranges) are two lists of closed ranges, each sorted
   by lo with no two ranges of one list sharing a point. Writes every common
   part of an a-range and a b-range to out, in order, and returns how many. */
int list_common(const struct span a[], int n,
                const struct span b[], int m,
                struct span out[])
{
    int i = 0, j = 0, k = 0, lo, hi;
    while (i < n && j < m) {
        lo = a[i].lo > b[j].lo ? a[i].lo : b[j].lo;
        hi = a[i].hi < b[j].hi ? a[i].hi : b[j].hi;
        if (lo <= hi) {
            out[k].lo = lo;
            out[k].hi = hi;
            k++;
        }
        if (a[i].hi < b[j].hi)
            i++;
        else
            j++;
    }
    return k;
}

int main(void)
{
    struct span a[] = {{2, 4}, {6, 9}, {11, 13}, {15, 20}};
    struct span b[] = {{1, 3}, {4, 7}, {9, 12}, {14, 16}, {18, 19}};
    struct span out[MAXN];
    int k, i;
    k = list_common(a, 4, b, 5, out);
    for (i = 0; i < k; i++)
        printf("[%d, %d]\n", out[i].lo, out[i].hi);
    return 0;
}
