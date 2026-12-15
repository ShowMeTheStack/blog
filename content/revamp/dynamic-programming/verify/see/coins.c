#include <stdio.h>

/* fewest coins making amount (at most 100); 0 if no combination works */
int min_coins(const int c[], int k, int amount, int *out)
{
    int m[101];
    int a, j;
    m[0] = 0;                                /* no coins for 0 */
    for (a = 1; a <= amount; a++) {
        m[a] = amount + 1;                   /* more than any real answer */
        for (j = 0; j < k; j++)
            if (c[j] <= a && m[a - c[j]] + 1 < m[a])
                m[a] = m[a - c[j]] + 1;
    }
    if (m[amount] > amount)
        return 0;
    *out = m[amount];
    return 1;
}

int main(void)
{
    int coins[3] = {1, 2, 5};
    int twos[1] = {2};
    int n, a;
    for (a = 0; a <= 11; a++)
        if (min_coins(coins, 3, a, &n))
            printf(a > 0 ? " %d" : "%d", n);
    if (!min_coins(twos, 1, 3, &n))
        printf("\n3 from coins of 2: impossible\n");
    return 0;
}
