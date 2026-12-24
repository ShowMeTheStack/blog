#include <stdio.h>

/* out[i] = product of every a[j] with j != i. No division. */
void product_others(const int a[], int n,
                    int out[])
{
    int i, right = 1;
    if (n == 0)
        return;
    out[0] = 1;
    /* product of everything left */
    for (i = 1; i < n; i++)
        out[i] = out[i - 1] * a[i - 1];
    /* times everything right */
    for (i = n - 1; i >= 0; i--) {
        out[i] *= right;
        right *= a[i];
    }
}

int main(void)
{
    int a[5] = {3, 1, 4, 2, 5};
    int b[4] = {5, 0, 2, 3};
    int out[5];
    int i;

    product_others(a, 5, out);
    for (i = 0; i < 5; i++)
        printf("%d%c", out[i], i < 4 ? ' ' : '\n');
    product_others(b, 4, out);
    for (i = 0; i < 4; i++)
        printf("%d%c", out[i], i < 3 ? ' ' : '\n');
    return 0;
}
