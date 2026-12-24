#include <stdio.h>

/* a[0..n-1] is sorted. Keeps one copy of every value at the front
   and returns how many values are kept. */
int dedup_sorted(int a[], int n)
{
    int w, r;
    if (n == 0)
        return 0;
    /* a[0..w-1] holds the kept values */
    w = 1;
    for (r = 1; r < n; r++)
        if (a[r] != a[w - 1])
            a[w++] = a[r];
    return w;
}

int main(void)
{
    int a[] = {1, 1, 2, 2, 2, 3, 5, 5};
    int i, k = dedup_sorted(a, 8);
    printf("k = %d:", k);
    for (i = 0; i < k; i++)
        printf(" %d", a[i]);
    printf("\n");
    return 0;
}
