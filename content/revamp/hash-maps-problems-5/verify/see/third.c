#include <stdio.h>

/* Stores in out, in increasing order, the values that
   occur more than n / 3 times (at most 2). Returns
   how many. Two candidates, 2 passes, no table. */
int above_third(const int a[], int n,
                int out[])
{
    int c1 = 0, c2 = 0, n1 = 0, n2 = 0;
    int t1 = 0, t2 = 0, i, k = 0;
    for (i = 0; i < n; i++) {
        if (n1 > 0 && a[i] == c1)
            n1++;
        else if (n2 > 0 && a[i] == c2)
            n2++;
        else if (n1 == 0) {
            c1 = a[i];
            n1 = 1;
        } else if (n2 == 0) {
            c2 = a[i];
            n2 = 1;
        } else {
            n1--;
            n2--;
        }
    }
    for (i = 0; i < n; i++) {
        if (a[i] == c1)
            t1++;
        if (a[i] == c2)
            t2++;
    }
    if (t1 > n / 3)
        out[k++] = c1;
    if (c2 != c1 && t2 > n / 3)
        out[k++] = c2;
    if (k == 2 && out[0] > out[1]) {
        int t = out[0];
        out[0] = out[1];
        out[1] = t;
    }
    return k;
}

int main(void)
{
    int a[] = {3, 1, 3, 2, 3, 1, 1, 4, 3, 1};
    int out[2], i, k;
    k = above_third(a, 10, out);
    for (i = 0; i < k; i++)
        printf("%d ", out[i]);
    printf("\n%d values\n", k);
    return 0;
}
