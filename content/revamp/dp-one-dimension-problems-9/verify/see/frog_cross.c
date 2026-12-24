#include <stdio.h>
#include <string.h>

/* at most 2000 stones */
#define MAXN 2000

/* pos[] holds the positions of n stones in increasing
   order, the first at 0. The frog stands on the first
   stone. Its first hop is 1 unit long; after a hop of k
   units the next hop is k - 1, k or k + 1 units, always
   forward and never 0, and it must land exactly on a
   stone. Returns 1 if the frog can reach the last stone,
   else 0. */
int frog_cross(const int pos[], int n)
{
    /* can[j][k]: stone j is reached by a hop of k units */
    static char can[MAXN][MAXN + 2];
    int i, j, k, step;
    for (i = 0; i < n; i++)
        memset(can[i], 0, (size_t)(n + 2));
    /* on stone 0 with "last hop" 0: the next hop is 1 */
    can[0][0] = 1;
    for (i = 0; i < n; i++)
        for (j = i + 1; j < n; j++) {
            step = pos[j] - pos[i];
            /* a hop of k units needs k stones before it */
            if (step > n)
                break;
            if (can[i][step - 1] || can[i][step]
                || can[i][step + 1])
                can[j][step] = 1;
        }
    for (k = 0; k <= n; k++)
        if (can[n - 1][k])
            return 1;
    return 0;
}

int main(void)
{
    int a[] = {0, 1, 3, 4, 6, 9};
    int b[] = {0, 1, 2, 5, 8};
    printf("stones 0 1 3 4 6 9: %s\n",
           frog_cross(a, 6) ? "yes" : "no");
    printf("stones 0 1 2 5 8:   %s\n",
           frog_cross(b, 5) ? "yes" : "no");
    return 0;
}
