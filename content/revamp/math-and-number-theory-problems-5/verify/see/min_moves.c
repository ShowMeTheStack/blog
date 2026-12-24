#include <stdio.h>

/* One move raises every element except one by 1.
   Returns the fewest moves that make all n
   elements equal (n >= 0, |a[i]| <= 100000,
   n <= 1000, so the answer fits in an int). */
int min_moves(const int a[], int n)
{
    int i, smallest, moves = 0;
    if (n == 0)
        return 0;
    smallest = a[0];
    for (i = 1; i < n; i++)
        if (a[i] < smallest)
            smallest = a[i];
    for (i = 0; i < n; i++)
        moves += a[i] - smallest;
    return moves;
}

int main(void)
{
    int a[] = {3, 8, 5, 6};
    printf("%d moves\n", min_moves(a, 4));
    return 0;
}
