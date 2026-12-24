#include <stdio.h>

/* Returns the smallest positive whole number (1, 2, 3 ...)
   that is not in a[0..n-1]. Rearranges a: every value v in
   1..n is sent to its home cell a[v - 1]; everything else
   stays where the swaps leave it. */
int first_missing(int a[], int n)
{
    int i, v;
    for (i = 0; i < n; i++) {
        v = a[i];
        while (v >= 1 && v <= n
               && a[v - 1] != v) {
            /* swap a[i] and a[v - 1] */
            a[i] = a[v - 1];
            a[v - 1] = v;
            v = a[i];
        }
    }
    for (i = 0; i < n; i++)
        if (a[i] != i + 1)
            return i + 1;
    return n + 1;
}

int main(void)
{
    int a[] = {5, 3, -1, 8, 1, 3, 2};
    int r, i;
    r = first_missing(a, 7);
    printf("smallest missing positive %d\n", r);
    printf("array after placement:");
    for (i = 0; i < 7; i++)
        printf(" %d", a[i]);
    printf("\n");
    return 0;
}
