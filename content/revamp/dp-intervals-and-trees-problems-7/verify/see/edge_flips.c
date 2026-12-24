#include <stdio.h>

#define MAXN 100000

static int head[MAXN], nxt[2 * MAXN];
static int dst[2 * MAXN], w[2 * MAXN];
static int order[MAXN], par[MAXN];

/* Adds a walking step u to v; cost 0 when it
   follows a road arrow, 1 when it goes against
   it. */
static void add(int e, int u, int v, int cost)
{
    dst[e] = v;
    w[e] = cost;
    nxt[e] = head[u];
    head[u] = e;
}

/* n cities 0..n-1 and n-1 one-way roads from[i]
   to to[i]; as two-way roads they form a tree.
   ans[c] = fewest roads to turn round so that
   every city can be reached from city c. */
void edge_flips(int n, const int from[],
                const int to[], int ans[])
{
    int i, e, u, v, qh = 0, qt = 0;
    for (i = 0; i < n; i++)
        head[i] = -1;
    for (i = 0; i < n - 1; i++) {
        add(2 * i, from[i], to[i], 0);
        add(2 * i + 1, to[i], from[i], 1);
    }
    ans[0] = 0;
    par[0] = -1;
    order[qt++] = 0;
    while (qh < qt) {
        u = order[qh++];
        for (e = head[u]; e >= 0; e = nxt[e]) {
            v = dst[e];
            if (v != par[u]) {
                par[v] = u;
                ans[0] += w[e];
                order[qt++] = v;
            }
        }
    }
    for (i = 0; i < n; i++) {
        u = order[i];
        for (e = head[u]; e >= 0; e = nxt[e]) {
            v = dst[e];
            if (v != par[u])
                ans[v] = ans[u] + (w[e] ? -1 : 1);
        }
    }
}

int main(void)
{
    int from[] = {2, 0, 3, 1, 5};
    int to[] = {0, 1, 1, 4, 3};
    int ans[6], i;
    edge_flips(6, from, to, ans);
    for (i = 0; i < 6; i++)
        printf("capital %d: %d\n", i, ans[i]);
    return 0;
}
