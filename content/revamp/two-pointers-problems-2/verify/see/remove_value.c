#include <stdio.h>

/* Removes every copy of v from a[0..n-1] in place. The other
   values keep their order at the front. Returns how many stay. */
int remove_value(int a[], int n, int v)
{
    int w = 0, r;
    for (r = 0; r < n; r++)
        if (a[r] != v)
            a[w++] = a[r];
    return w;
}

int main(void)
{
    int a[] = {4, 2, 4, 9, 4, 4, 7};
    int i, k = remove_value(a, 7, 4);
    printf("k = %d:", k);
    for (i = 0; i < k; i++)
        printf(" %d", a[i]);
    printf("\n");
    return 0;
}
