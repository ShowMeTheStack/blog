#include <stdio.h>

/* n friends 1..n stand in a circle. Starting at
   friend 1 you count k friends (1 is the first),
   the k-th leaves, counting restarts at the next
   friend. Returns the friend who is left.
   1 <= n <= 500, k >= 1. */
int last_friend(int n, int k)
{
    int pos = 0, size;
    for (size = 2; size <= n; size++)
        pos = (pos + k) % size;
    return pos + 1;
}

int main(void)
{
    printf("n = 7, k = 3: friend %d is left\n",
           last_friend(7, 3));
    printf("n = 1, k = 4: friend %d is left\n",
           last_friend(1, 4));
    return 0;
}
