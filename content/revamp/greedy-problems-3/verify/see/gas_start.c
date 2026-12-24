#include <stdio.h>

/* gain[i] = fuel you can load at stop i, cost[i] = fuel needed to drive from
   stop i to the next stop (stop n - 1 is followed by stop 0).
   Returns the smallest stop from which a full round is possible, or -1. */
int gas_start(const int gain[], const int cost[], int n)
{
    int start = 0, tank = 0, total = 0, i;
    for (i = 0; i < n; i++) {
        tank += gain[i] - cost[i];
        total += gain[i] - cost[i];
        if (tank < 0) {
            start = i + 1;
            tank = 0;
        }
    }
    return total >= 0 ? start : -1;
}

int main(void)
{
    int gain[] = {3, 1, 2, 5, 1, 4};
    int cost[] = {4, 2, 1, 3, 3, 2};
    int s = gas_start(gain, cost, 6);
    if (s >= 0)
        printf("start at stop %d\n", s);
    else
        printf("no start works\n");
    return 0;
}
