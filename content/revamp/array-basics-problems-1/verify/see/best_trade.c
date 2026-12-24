#include <stdio.h>

/* p[0..n-1] are the prices on n days (never negative). Buy on one day
   and sell on a later day; returns the largest profit, 0 if none. */
int best_trade(const int p[], int n)
{
    int lowest, best, i;
    if (n < 2)
        return 0;
    lowest = p[0];
    best = 0;
    for (i = 1; i < n; i++) {
        if (p[i] - lowest > best)
            best = p[i] - lowest;  /* sell today */
        if (p[i] < lowest)
            lowest = p[i];  /* cheaper day to buy */
    }
    return best;
}

int main(void)
{
    int p[] = {12, 9, 11, 5, 8, 14, 10, 13};
    int q[] = {9, 7, 5, 3};
    printf("best profit %d\n", best_trade(p, 8));
    printf("falling prices: %d\n", best_trade(q, 4));
    return 0;
}
