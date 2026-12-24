#include <stdio.h>

/* Moves every zero of a[0..n-1] to the end. The other values keep
   their order. One pass, no extra array. */
void move_zeroes(int a[], int n)
{
    int w = 0, r, t;
    for (r = 0; r < n; r++)
        if (a[r] != 0) {
            /* a[w] is a zero, or w == r */
            t = a[r];
            a[r] = a[w];
            a[w] = t;
            w++;
        }
}

int main(void)
{
    int a[] = {0, 3, 0, 5, 8, 0, 2};
    int i;
    move_zeroes(a, 7);
    for (i = 0; i < 7; i++)
        printf("%d%c", a[i], i < 6 ? ' ' : '\n');
    return 0;
}
