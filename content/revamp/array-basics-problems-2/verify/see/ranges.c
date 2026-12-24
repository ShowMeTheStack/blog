#include <stdio.h>

/* print the k stretches as lo..hi, a single value on its own */
static void show(const int lo[], const int hi[], int k)
{
    int t;
    for (t = 0; t < k; t++) {
        if (lo[t] == hi[t])
            printf("%d", lo[t]);
        else
            printf("%d..%d", lo[t], hi[t]);
        printf(t + 1 < k ? ", " : "\n");
    }
}

/* a holds n distinct values in increasing order. Writes the
   stretches of consecutive values as lo[t]..hi[t]; returns
   how many there are. */
int ranges(const int a[], int n, int lo[], int hi[])
{
    int i = 0, k = 0, start;
    while (i < n) {
        start = i;
        while (i + 1 < n && a[i + 1] - 1 == a[i])
            i++;
        lo[k] = a[start];
        hi[k] = a[i];
        k++;
        i++;
    }
    return k;
}

int main(void)
{
    int a[8] = {2, 3, 4, 7, 9, 10, 11, 15};
    int lo[8], hi[8], k;
    k = ranges(a, 8, lo, hi);
    printf("%d ranges: ", k);
    show(lo, hi, k);
    return 0;
}
