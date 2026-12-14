#include <stdio.h>

int calls;            /* no starting value: .bss */
int price = 5;        /* a starting value: .data */

int cost_of(int w, int h)
{
    int cost;

    calls = calls + 1;
    cost = w * h * price;
    return cost;
}

int main(void)
{
    int width = 3;
    int height = 4;
    int total;

    total = cost_of(width, height);
    total = total + cost_of(2, 5);
    printf("cost = %d after %d calls\n", total, calls);
    return 0;
}
