#include <stdio.h>
#define MAXN 16

/* The judge. K[a][b] is 1 when person a knows person b. The only
   way to look at it is the question knows(a, b), and asked counts
   the questions. */
static int K[MAXN][MAXN] = {
    {0, 1, 0, 1, 0},
    {0, 0, 0, 1, 0},
    {1, 0, 0, 1, 0},
    {0, 0, 0, 0, 0},
    {1, 1, 0, 1, 0}
};
static int asked = 0;

int knows(int a, int b)
{
    asked++;
    return K[a][b];
}

/* The celebrity among people 0..n-1, or -1 if there is none. A
   celebrity knows nobody and is known by everybody else. */
int find_celebrity(int n)
{
    int lo = 0, hi = n - 1, i;
    if (n <= 0)
        return -1;
    while (lo < hi) {
        if (knows(lo, hi))
            lo++;   /* lo knows hi: lo is out */
        else
            hi--;   /* hi is not known by lo: out */
    }
    /* one is left: check the whole rule */
    for (i = 0; i < n; i++) {
        if (i == lo)
            continue;
        if (knows(lo, i) || !knows(i, lo))
            return -1;
    }
    return lo;
}

int main(void)
{
    int c;
    c = find_celebrity(5);
    printf("celebrity: %d, questions asked: %d\n", c, asked);
    return 0;
}
