#include <stdio.h>
#include <stdlib.h>

static int cmp_desc(const void *x, const void *y)
{
    int u = *(const int *)x, v = *(const int *)y;
    return (u < v) - (u > v);
}

/* Lays stick k and all later sticks onto the 4 sides.
   side[j] is the length already on side j, L the side
   wanted. Returns 1 if every stick finds a place. */
static int lay(const int a[], int n, int k, int L,
               int side[])
{
    int j, t, same;
    if (k == n)
        return 1;
    for (j = 0; j < 4; j++) {
        if (side[j] + a[k] > L)
            continue;
        same = 0;
        for (t = 0; t < j; t++)
            if (side[t] == side[j])
                same = 1;
        if (same)
            continue;
        side[j] += a[k];
        if (lay(a, n, k + 1, L, side))
            return 1;
        side[j] -= a[k];
    }
    return 0;
}

/* The total length of the n sticks. */
static int total_of(const int a[], int n)
{
    int i, t = 0;
    for (i = 0; i < n; i++)
        t += a[i];
    return t;
}

/* 1 if all n sticks (lengths above 0) can be laid as
   the 4 sides of a square, each stick used once and
   whole; else 0. Sorts the sticks longest first. */
int square_sticks(int a[], int n)
{
    int side[4] = {0, 0, 0, 0};
    int total = total_of(a, n);
    if (n < 4 || total % 4 != 0)
        return 0;
    qsort(a, n, sizeof a[0], cmp_desc);
    if (a[0] > total / 4)
        return 0;
    return lay(a, n, 0, total / 4, side);
}

static void print_sticks(const int a[], int n)
{
    int i;
    for (i = 0; i < n; i++)
        printf(i ? " %d" : "%d", a[i]);
}

int main(void)
{
    int a[] = {2, 3, 7, 2, 3, 2, 7, 2};
    int b[] = {5, 5, 5, 5, 4};
    print_sticks(a, 8);
    if (square_sticks(a, 8))
        printf(": a square of side %d\n", total_of(a, 8) / 4);
    else
        printf(": no square\n");
    print_sticks(b, 5);
    if (square_sticks(b, 5))
        printf(": a square of side %d\n", total_of(b, 5) / 4);
    else
        printf(": no square\n");
    return 0;
}
