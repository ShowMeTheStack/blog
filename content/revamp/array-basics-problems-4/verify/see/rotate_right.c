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

/* move every element k places to the right, the last k come
   round to the front; k >= 0 may be bigger than n */
void rotate_right(int a[], int n, int k)
{
    if (n == 0)
        return;
    k = k % n;
    reverse(a, 0, n - 1);
    reverse(a, 0, k - 1);
    reverse(a, k, n - 1);
}

int main(void)
{
    int a[8] = {10, 20, 30, 40, 50, 60, 70, 80};
    int i;
    rotate_right(a, 8, 3);
    for (i = 0; i < 8; i++)
        printf("%d ", a[i]);
    printf("\n");
    return 0;
}
