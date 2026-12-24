/* cheapest.c: the cheapest trip with at most k stops. Bellman-Ford, one round per flight. */
#include <stdio.h>

#define MAXN 100
#define INF 1000000000

/* f[i] = {from, to, price}. A trip with k stops
   uses at most k + 1 flights. Returns the
   cheapest price from src to dst, or -1. */
int cheapest_trip(int f[][3], int m, int n,
                  int src, int dst, int k)
{
    int dist[MAXN], next[MAXN], round, i, a, b;
    for (i = 0; i < n; i++)
        dist[i] = INF;
    dist[src] = 0;
    for (round = 0; round <= k; round++) {
        for (i = 0; i < n; i++)
            next[i] = dist[i];      /* a copy */
        for (i = 0; i < m; i++) {
            a = f[i][0];
            b = f[i][1];
            if (dist[a] != INF &&
                dist[a] + f[i][2] < next[b])
                next[b] = dist[a] + f[i][2];
        }
        for (i = 0; i < n; i++)
            dist[i] = next[i];
    }
    return dist[dst] == INF ? -1 : dist[dst];
}

int main(void)
{
    int f[][3] = {{0, 1, 5}, {1, 2, 5}, {2, 4, 5}, {0, 3, 8}, {3, 4, 9}, {0, 4, 30}};
    int k;
    for (k = 0; k <= 2; k++)
        printf("k = %d: %d\n", k, cheapest_trip(f, 6, 5, 0, 4, k));
    return 0;
}
