#include <stdio.h>

/* a holds n values, each in 1..n, and each value occurs once or twice.
   Writes the values that occur twice into out, in the order they are
   found, and returns how many. The array comes back as it was. */
int find_twice(int a[], int n, int out[])
{
    int i, v, h, k = 0;
    for (i = 0; i < n; i++) {
        v = a[i] < 0 ? -a[i] : a[i];
        h = v - 1;             /* the home cell of value v */
        if (a[h] < 0)          /* home already marked: second visit */
            out[k++] = v;
        else                   /* first visit: mark the home */
            a[h] = -a[h];
    }
    for (i = 0; i < n; i++)    /* undo the marks */
        if (a[i] < 0)
            a[i] = -a[i];
    return k;
}

int main(void)
{
    int a[8] = {5, 2, 6, 2, 3, 6, 1, 4};
    int out[8], k, i;
    k = find_twice(a, 8, out);
    printf("appear twice:");
    for (i = 0; i < k; i++)
        printf(" %d", out[i]);
    printf("\n");
    return 0;
}
