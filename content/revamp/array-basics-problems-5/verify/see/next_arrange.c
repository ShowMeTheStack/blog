#include <stdio.h>

static void reverse(int a[], int lo, int hi)
{
    int t;
    while (lo < hi) {
        t = a[lo];
        a[lo] = a[hi];
        a[hi] = t;
        lo++;
        hi--;
    }
}

/* rearranges a into the next arrangement in dictionary order;
   after the last arrangement it wraps round to the first (sorted).
   Returns 1 when a next one existed, 0 when it wrapped round. */
int next_arrange(int a[], int n)
{
    int i, j, t;
    i = n - 2;
    while (i >= 0 && a[i] >= a[i + 1])   /* the tail a[i+1..] falls */
        i--;
    if (i >= 0) {
        j = n - 1;
        while (a[j] <= a[i])              /* the smallest value above a[i] */
            j--;
        t = a[i];
        a[i] = a[j];
        a[j] = t;
    }
    reverse(a, i + 1, n - 1);             /* the tail becomes rising */
    return i >= 0;
}

static void show(const int a[], int n)
{
    int i;
    for (i = 0; i < n; i++)
        printf(" %d", a[i]);
    printf("\n");
}

int main(void)
{
    int a[5] = {1, 3, 5, 4, 2};
    int b[3] = {3, 2, 1};
    next_arrange(a, 5);
    printf("next of 1 3 5 4 2:");
    show(a, 5);
    printf("next of 3 2 1 wraps to:");
    next_arrange(b, 3);
    show(b, 3);
    return 0;
}
