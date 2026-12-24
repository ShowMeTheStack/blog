#include <stdio.h>

/* "no share bought yet": minus infinity */
#define NEG (-1000000000)

static int mx(int a, int b)
{
    return a > b ? a : b;
}

/* p[] holds the price of one share on each of n days.
   You may buy and sell at most 2 times, one share at a
   time, and you must sell before you buy again. Returns
   the largest total profit (0 if trading never helps). */
int two_trades(const int p[], int n)
{
    int buy1 = NEG, sell1 = 0;
    int buy2 = NEG, sell2 = 0, i;
    for (i = 0; i < n; i++) {
        buy1 = mx(buy1, -p[i]);
        sell1 = mx(sell1, buy1 + p[i]);
        buy2 = mx(buy2, sell1 - p[i]);
        sell2 = mx(sell2, buy2 + p[i]);
    }
    return sell2;
}

int main(void)
{
    int a[] = {5, 2, 8, 1, 6, 3};
    int b[] = {1, 2, 3, 4, 5};
    int c[] = {9, 7, 4};
    printf("5 2 8 1 6 3 -> %d\n", two_trades(a, 6));
    printf("1 2 3 4 5   -> %d\n", two_trades(b, 5));
    printf("9 7 4       -> %d\n", two_trades(c, 3));
    return 0;
}
