#include <stdio.h>

struct span {
    int lo;
    int hi;
};

#define MAXN 64

/* a holds n closed ranges sorted by lo; no two of them share a point.
   x is a new range (x.lo <= x.hi). Writes the sorted list with x added
   (x joins every range it overlaps or touches) to out and returns its
   length (at most n + 1). */
int insert_range(const struct span a[], int n,
                 struct span x, struct span out[])
{
    int i = 0, k = 0;
    while (i < n && a[i].hi < x.lo)
        out[k++] = a[i++];
    while (i < n && a[i].lo <= x.hi) {
        if (a[i].lo < x.lo)
            x.lo = a[i].lo;
        if (a[i].hi > x.hi)
            x.hi = a[i].hi;
        i++;
    }
    out[k++] = x;
    while (i < n)
        out[k++] = a[i++];
    return k;
}

int main(void)
{
    struct span a[] = {{1, 2}, {4, 6}, {8, 9}, {11, 14}, {16, 18}};
    struct span x = {5, 12}, y = {7, 7};
    struct span out[MAXN];
    int k, i;
    k = insert_range(a, 5, x, out);
    for (i = 0; i < k; i++)
        printf("[%d, %d]\n", out[i].lo, out[i].hi);
    printf("---\n");
    k = insert_range(a, 5, y, out);
    for (i = 0; i < k; i++)
        printf("[%d, %d]\n", out[i].lo, out[i].hi);
    return 0;
}
