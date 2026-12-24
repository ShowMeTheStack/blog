#include <stdio.h>

/* Counts the layouts of this row and the rows below it.
   Bit c of cols says column c already holds a queen.
   d1 and d2 are the 2 diagonal directions, already moved
   to this row: a 1 bit means that square is attacked. */
int count_from(int n, int cols, int d1, int d2)
{
    int all = (1 << n) - 1;
    int avail = all & ~(cols | d1 | d2);
    int total = 0, bit;
    if (cols == all)
        return 1;
    while (avail) {
        bit = avail & -avail;
        avail -= bit;
        total += count_from(n, cols | bit,
                            ((d1 | bit) << 1) & all,
                            (d2 | bit) >> 1);
    }
    return total;
}

/* How many ways can n queens stand on an n by n board
   so that no 2 attack each other? Only the count. */
int queen_count(int n)
{
    return count_from(n, 0, 0, 0);
}

int main(void)
{
    printf("n = 4: %d layouts\n", queen_count(4));
    printf("n = 8: %d layouts\n", queen_count(8));
    return 0;
}
