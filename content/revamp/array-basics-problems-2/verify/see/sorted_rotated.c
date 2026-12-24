#include <stdio.h>

/* a holds n values. 1 if a is a non-decreasing array that was
   turned round the end by some number of places (0 allowed). */
int sorted_rotated(const int a[], int n)
{
    int i, drops = 0;
    for (i = 0; i < n; i++)
        if (a[i] > a[(i + 1) % n])
            drops++;
    return drops <= 1;
}

int main(void)
{
    int a[6] = {6, 8, 8, 1, 3, 5};
    int b[5] = {4, 7, 2, 5, 9};
    printf("6 8 8 1 3 5: %s\n", sorted_rotated(a, 6) ? "yes" : "no");
    printf("4 7 2 5 9: %s\n", sorted_rotated(b, 5) ? "yes" : "no");
    return 0;
}
