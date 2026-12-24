#include <stdio.h>

/* r[i] is the rating of child i in a row of
   n. Every child gets at least 1 candy, and
   a child rated higher than a neighbour
   gets more candies than that neighbour.
   c[] gets the candies. Returns the
   smallest possible total. */
int candy(const int r[], int n, int c[])
{
    int i, total = 0;
    for (i = 0; i < n; i++)
        c[i] = 1;
    /* left to right: rise from the left */
    for (i = 1; i < n; i++)
        if (r[i] > r[i - 1])
            c[i] = c[i - 1] + 1;
    /* right to left: rise from the right */
    for (i = n - 2; i >= 0; i--)
        if (r[i] > r[i + 1])
            if (c[i] < c[i + 1] + 1)
                c[i] = c[i + 1] + 1;
    for (i = 0; i < n; i++)
        total += c[i];
    return total;
}

int main(void)
{
    int r[] = {1, 5, 4, 3, 2, 2, 6};
    int c[7], i, total;
    total = candy(r, 7, c);
    printf("candies:");
    for (i = 0; i < 7; i++)
        printf(" %d", c[i]);
    printf("\ntotal %d\n", total);
    return 0;
}
