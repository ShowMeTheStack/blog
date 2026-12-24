/* delay.c: how long until every city hears the news. Dijkstra with a min-heap. */
#include <stdio.h>

#define MAXN 100
#define MAXE 6000
#define INF 1000000000

static int head[MAXN], nxt[MAXE], to[MAXE], cost[MAXE];   /* adjacency lists in arrays */
static int dist[MAXN];
static int hd[MAXE + 1], hv[MAXE + 1], hsize;             /* heap of (distance, vertex) */

static void push(int d, int v)
{
    int i = hsize++;
    while (i > 0 && hd[(i - 1) / 2] > d) {
        hd[i] = hd[(i - 1) / 2];
        hv[i] = hv[(i - 1) / 2];
        i = (i - 1) / 2;
    }
    hd[i] = d;
    hv[i] = v;
}

static void pop(int *d, int *v)         /* removes the smallest distance */
{
    int ld, lv, i = 0, c;
    *d = hd[0];
    *v = hv[0];
    hsize--;
    ld = hd[hsize];
    lv = hv[hsize];
    for (;;) {
        c = 2 * i + 1;
        if (c >= hsize)
            break;
        if (c + 1 < hsize && hd[c + 1] < hd[c])
            c++;
        if (hd[c] >= ld)
            break;
        hd[i] = hd[c];
        hv[i] = hv[c];
        i = c;
    }
    hd[i] = ld;
    hv[i] = lv;
}

/* dist[v] = the cheapest time from src to v
   (INF if v cannot be reached) */
void dijkstra(int n, int src)
{
    int i, u, v, d, e, nd;
    for (i = 0; i < n; i++)
        dist[i] = INF;
    dist[src] = 0;
    hsize = 0;
    push(0, src);
    while (hsize > 0) {
        pop(&d, &u);
        if (d > dist[u])
            continue;       /* an old entry */
        for (e = head[u]; e != -1; e = nxt[e]) {
            v = to[e];
            nd = d + cost[e];
            if (nd < dist[v]) {   /* cheaper */
                dist[v] = nd;
                push(nd, v);
            }
        }
    }
}

/* t[i] = {from, to, time}: a one-way cable.
   Returns when the last city hears the news,
   or -1 if some city never does. */
int network_delay(int t[][3], int m, int n, int src)
{
    int i, worst = 0;
    for (i = 0; i < n; i++)
        head[i] = -1;
    for (i = 0; i < m; i++) {
        to[i] = t[i][1];
        cost[i] = t[i][2];
        nxt[i] = head[t[i][0]];
        head[t[i][0]] = i;
    }
    dijkstra(n, src);
    for (i = 0; i < n; i++) {
        if (dist[i] == INF)
            return -1;
        if (dist[i] > worst)
            worst = dist[i];
    }
    return worst;
}

int main(void)
{
    int t[][3] = {{0, 1, 4}, {0, 2, 1}, {2, 1, 2}, {1, 3, 1}, {2, 3, 5}, {3, 4, 3}};
    printf("everyone hears at time %d\n", network_delay(t, 6, 5, 0));
    return 0;
}
