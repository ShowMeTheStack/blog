#include <stdio.h>

/* a holds n values, each in 1..n. Writes the values of 1..n that
   do not occur into out (increasing) and returns how many.
   The array comes back as it was. */
int find_missing(int a[], int n, int out[])
{
    int i, v, k = 0;
    for (i = 0; i < n; i++) {
        v = a[i] < 0 ? -a[i] : a[i];
        if (a[v - 1] > 0)  /* mark v */
            a[v - 1] = -a[v - 1];
    }
    for (i = 0; i < n; i++) {
        if (a[i] > 0)  /* never marked */
            out[k++] = i + 1;
        else  /* undo the mark */
            a[i] = -a[i];
    }
    return k;
}

int main(void)
{
    int a[7] = {5, 3, 5, 1, 7, 3, 1};
    int out[7], k, i;
    k = find_missing(a, 7, out);
    printf("missing:");
    for (i = 0; i < k; i++)
        printf(" %d", out[i]);
    printf("\n");
    return 0;
}
