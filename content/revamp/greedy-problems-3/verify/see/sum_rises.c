#include <stdio.h>

/* p[i] is the price on day i. You may hold at most
   1 share at a time, and buy and sell as often as
   you like. Returns the largest total profit. */
int sum_rises(const int p[], int n)
{
    int profit = 0, i;
    for (i = 1; i < n; i++)
        if (p[i] > p[i - 1])
            profit += p[i] - p[i - 1];
    return profit;
}

int main(void)
{
    int a[] = {3, 8, 2, 5, 5, 9, 1};
    int b[] = {9, 7, 4, 4, 1};
    int r1, r2;
    r1 = sum_rises(a, 7);
    r2 = sum_rises(b, 5);
    printf("first row: profit %d\n", r1);
    printf("second row: profit %d\n", r2);
    return 0;
}
