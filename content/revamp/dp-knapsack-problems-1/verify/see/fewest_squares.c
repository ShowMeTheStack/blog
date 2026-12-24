#include <stdio.h>

#define MAXN 10000
#define INF 1000000

/* fewest perfect squares that add up to n */
int fewest_squares(int n)
{
    int best[MAXN + 1], a, s;

    best[0] = 0;
    for (a = 1; a <= n; a++) {
        best[a] = INF;
        for (s = 1; s * s <= a; s++)    /* last square */
            if (best[a - s * s] + 1 < best[a])
                best[a] = best[a - s * s] + 1;
    }
    return best[n];
}

int main(void)
{
    int n = 18;

    printf("fewest_squares(%d) = %d\n", n, fewest_squares(n));
    printf("fewest_squares(7) = %d\n", fewest_squares(7));
    printf("fewest_squares(16) = %d\n", fewest_squares(16));
    printf("fewest_squares(0) = %d\n", fewest_squares(0));
    return 0;
}
