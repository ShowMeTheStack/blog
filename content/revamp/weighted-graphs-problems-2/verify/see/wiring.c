/* wiring.c: the cheapest way to connect all points when a cable between two points costs
   the Manhattan distance |x1 - x2| + |y1 - y2|. Prim's algorithm on the complete graph. */
#include <stdio.h>
#include <stdlib.h>

#define MAXN 1000
#define INF 1000000000

/* The total cost of the cheapest cables that
   link all n points (n >= 1). */
int wiring_cost(const int x[], const int y[], int n)
{
    int key[MAXN], in[MAXN], i, j, u, d, total = 0;
    for (i = 0; i < n; i++) {
        key[i] = INF;   /* cheapest cable to i */
        in[i] = 0;      /* 1: i is connected */
    }
    key[0] = 0;
    for (i = 0; i < n; i++) {
        u = -1;         /* the cheapest new point */
        for (j = 0; j < n; j++)
            if (!in[j] && (u < 0 || key[j] < key[u]))
                u = j;
        in[u] = 1;
        total += key[u];
        for (j = 0; j < n; j++) {
            d = abs(x[u] - x[j]) + abs(y[u] - y[j]);
            if (!in[j] && d < key[j])   /* cheaper */
                key[j] = d;
        }
    }
    return total;
}

int main(void)
{
    int x[] = {0, 2, 5, 6, 1}, y[] = {0, 3, 1, 5, 6};
    printf("cheapest wiring costs %d\n", wiring_cost(x, y, 5));
    return 0;
}
