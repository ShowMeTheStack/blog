#include <stdio.h>

/* cost[i][c]: painting house i with colour c (0 red, 1 green,
   2 blue). Neighbours must differ. Returns the cheapest total. */
int paint_cost(int n, int cost[][3])
{
    int prev[3], cur[3], i, c, other, best;

    if (n == 0)
        return 0;
    for (c = 0; c < 3; c++)
        prev[c] = cost[0][c];  /* one house: its own price */
    for (i = 1; i < n; i++) {
        for (c = 0; c < 3; c++) {
            other = prev[(c + 1) % 3];   /* cheaper of the other 2 */
            if (prev[(c + 2) % 3] < other)
                other = prev[(c + 2) % 3];
            cur[c] = cost[i][c] + other;
        }
        for (c = 0; c < 3; c++)
            prev[c] = cur[c];  /* only the last row is needed */
    }
    best = prev[0];
    for (c = 1; c < 3; c++)
        if (prev[c] < best)
            best = prev[c];
    return best;
}

int main(void)
{
    int cost[4][3] = {{7, 3, 8}, {6, 9, 2}, {5, 4, 10}, {3, 7, 6}};
    printf("cheapest: %d\n", paint_cost(4, cost));
    return 0;
}
