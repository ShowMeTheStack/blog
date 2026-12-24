#include <stdio.h>

/* Every value in a[0..n-1] appears twice except one (n is odd).
   Returns that one value. */
int single_number(const int a[], int n)
{
    int x = 0, i;
    for (i = 0; i < n; i++)
        x ^= a[i];          /* equal values cancel: v ^ v is 0 */
    return x;
}

int main(void)
{
    int a[] = {7, 3, 5, 3, 7};
    printf("alone: %d\n", single_number(a, 5));
    return 0;
}
