#include <stdio.h>
int calls;
int price = 5;
int cost_of(int w, int h)
{
    int cost;
    calls = calls + 1;
    cost = w * h * price;
    printf("&w=%p &h=%p &cost=%p\n", (void *)&w, (void *)&h, (void *)&cost);
    return cost;
}
int main(void)
{
    int width = 3;
    int height = 4;
    int total;
    printf("&width=%p &height=%p &total=%p\n", (void *)&width, (void *)&height, (void *)&total);
    printf("&calls=%p &price=%p main=%p cost_of=%p lit=%p\n", (void *)&calls, (void *)&price, (void *)main, (void *)cost_of, (void *)"x");
    total = cost_of(width, height);
    printf("cost = %d after %d call\n", total, calls);
    return 0;
}
