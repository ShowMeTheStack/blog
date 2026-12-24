#include <stdio.h>

/* a[0..n-1] holds n different numbers taken from 0..n, so exactly
   one number of 0..n is absent. Returns it. */
int missing_number(const int a[], int n)
{
    int x = n, i;
    for (i = 0; i < n; i++)
        x ^= i ^ a[i];      /* a number present twice cancels */
    return x;
}

int main(void)
{
    int a[] = {4, 0, 3, 1};
    printf("absent: %d\n", missing_number(a, 4));
    return 0;
}
