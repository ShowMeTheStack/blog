#include <stdio.h>

#define MAXA 64
#define INF 1000000

/* fewest coins that add up to amount, or -1 */
int fewest_coins(const int coin[], int k, int amount)
{
    int best[MAXA + 1], a, j;

    best[0] = 0;
    for (a = 1; a <= amount; a++) {
        best[a] = INF;
        for (j = 0; j < k; j++)    /* last coin */
            if (coin[j] <= a
                && best[a - coin[j]] + 1 < best[a])
                best[a] = best[a - coin[j]] + 1;
    }
    return best[amount] >= INF ? -1 : best[amount];
}

int main(void)
{
    int coin[] = {1, 5, 6, 9};
    int odd[] = {2, 4};

    printf("fewest_coins(11) = %d\n", fewest_coins(coin, 4, 11));
    printf("fewest_coins(0) = %d\n", fewest_coins(coin, 4, 0));
    printf("coins 2 4, amount 7: %d\n", fewest_coins(odd, 2, 7));
    printf("coins 2 4, amount 8: %d\n", fewest_coins(odd, 2, 8));
    return 0;
}
