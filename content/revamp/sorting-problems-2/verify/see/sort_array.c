#include <stdio.h>

/* Merges the sorted halves a[lo..mid-1] and a[mid..hi-1]
   through tmp. */
static void merge(int a[], int tmp[],
                  int lo, int mid, int hi)
{
    int i = lo, j = mid, k = lo;
    while (i < mid && j < hi) {
        /* <= keeps equal values in order */
        if (a[i] <= a[j])
            tmp[k++] = a[i++];
        else
            tmp[k++] = a[j++];
    }
    while (i < mid)
        tmp[k++] = a[i++];
    while (j < hi)
        tmp[k++] = a[j++];
    for (k = lo; k < hi; k++)
        a[k] = tmp[k];
}

/* Sorts a[lo..hi-1] in increasing order. tmp is a work array of the
   same size as a. Always about n log n steps. */
void merge_sort(int a[], int tmp[],
                int lo, int hi)
{
    int mid;
    if (hi - lo < 2)
        return;
    /* lo + hi could overflow, this cannot */
    mid = lo + (hi - lo) / 2;
    merge_sort(a, tmp, lo, mid);
    merge_sort(a, tmp, mid, hi);
    merge(a, tmp, lo, mid, hi);
}

int main(void)
{
    int a[] = {5, -2, 9, 1, 5, 6, -2, 3}, tmp[8];
    int i;
    merge_sort(a, tmp, 0, 8);
    for (i = 0; i < 8; i++)
        printf("%d%c", a[i], i < 7 ? ' ' : '\n');
    return 0;
}
