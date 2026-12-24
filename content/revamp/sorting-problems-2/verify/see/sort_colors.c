#include <stdio.h>

static void swap(int *x, int *y)
{
    int t = *x;
    *x = *y;
    *y = t;
}

/* a holds only 0, 1 and 2. Sorts it in one pass,
   in place: a[0..lo-1] is 0, a[lo..mid-1] is 1,
   a[mid..hi] is not looked at yet, a[hi+1..] is 2. */
void sort_colors(int a[], int n)
{
    int lo = 0, mid = 0, hi = n - 1;
    while (mid <= hi) {
        if (a[mid] == 0) {
            swap(&a[lo], &a[mid]);
            lo++;
            mid++;
        } else if (a[mid] == 1) {
            mid++;
        } else {
            swap(&a[mid], &a[hi]);
            hi--;
        }
    }
}

int main(void)
{
    int a[] = {1, 2, 0, 2, 1, 0, 0};
    int i;
    sort_colors(a, 7);
    for (i = 0; i < 7; i++)
        printf("%d ", a[i]);
    printf("\n");
    return 0;
}
