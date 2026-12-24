#include <stdio.h>

#define NMAX 19

/* g[m] = how many different binary search trees can
   hold m distinct keys. Any of the m keys can be the
   root; the keys smaller than it form the left subtree
   and the larger ones the right subtree, and the two
   sides are chosen independently of each other. */
int bst_shapes(int n)
{
    int g[NMAX + 1], m, k;
    g[0] = 1;
    for (m = 1; m <= n; m++) {
        g[m] = 0;
        for (k = 1; k <= m; k++)
            g[m] += g[k - 1] * g[m - k];
    }
    return g[n];
}

int main(void)
{
    printf("3 keys: %d shapes\n", bst_shapes(3));
    printf("4 keys: %d shapes\n", bst_shapes(4));
    return 0;
}
