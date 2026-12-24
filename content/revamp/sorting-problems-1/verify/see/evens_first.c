#include <stdio.h>

/* Puts every even value of a[0..n-1] before every odd value,
   in place. The order inside each group is free. */
void evens_first(int a[], int n)
{
    int i = 0, j = n - 1, t;
    while (i < j) {
        if (a[i] % 2 == 0)
            i++;
        else if (a[j] % 2 != 0)
            j--;
        else {
            /* odd left, even right */
            t = a[i];
            a[i] = a[j];
            a[j] = t;
            i++;
            j--;
        }
    }
}

int main(void)
{
    int a[] = {3, 8, -5, 6, 7, 4};
    int i;
    evens_first(a, 6);
    for (i = 0; i < 6; i++)
        printf("%d%c", a[i], i < 5 ? ' ' : '\n');
    return 0;
}
