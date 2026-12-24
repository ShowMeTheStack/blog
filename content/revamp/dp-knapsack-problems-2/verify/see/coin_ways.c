#include <stdio.h>

#define MAXA 200

/* Counts the different sets of coins that add up
   to amount. Order does not matter and every coin
   value may be used any number of times. */
unsigned long coin_ways(const int coin[], int k,
                        int amount)
{
    unsigned long ways[MAXA + 1];
    int i, a;
    for (a = 0; a <= amount; a++)
        ways[a] = 0;
    ways[0] = 1;
    for (i = 0; i < k; i++)
        for (a = coin[i]; a <= amount; a++)
            ways[a] += ways[a - coin[i]];
    return ways[amount];
}

int main(void)
{
    int coin[] = {1, 3, 4};
    printf("%lu ways\n", coin_ways(coin, 3, 6));
    return 0;
}
