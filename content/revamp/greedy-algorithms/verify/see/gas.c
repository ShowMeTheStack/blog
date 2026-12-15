/* gas.c: the circular tour (gas station) problem in one pass. */
#include <stdio.h>

/* Pump i gives gas[i] litres; driving on to pump i + 1 uses cost[i].
   Returns 1 and sets *start when some start completes the circle, else 0. */
int circular_tour(const int gas[], const int cost[], int n, int *start)
{
    int total = 0;                      /* gas minus cost over the whole circle */
    int tank = 0;                       /* fuel left since the current candidate start */
    int s = 0;                          /* the current candidate start */
    int i;
    for (i = 0; i < n; i++) {
        int net = gas[i] - cost[i];
        total += net;
        tank += net;
        if (tank < 0) {                 /* stuck before pump i + 1: no start in s..i works */
            s = i + 1;
            tank = 0;
        }
    }
    if (total < 0)
        return 0;                       /* not enough gas in the whole circle */
    *start = s;
    return 1;
}

int main(void)
{
    int gas[4] = {4, 6, 7, 4};
    int cost[4] = {6, 5, 3, 5};
    int gas2[3] = {1, 2, 3};
    int cost2[3] = {2, 2, 3};
    int s;
    if (circular_tour(gas, cost, 4, &s))
        printf("start at pump %d\n", s);
    if (!circular_tour(gas2, cost2, 3, &s))
        printf("second circle: no start works\n");
    return 0;
}
