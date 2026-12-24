/* collect_coins.c: a tree of n junctions (edges u-v), coin[i] = 1 if junction i
   has a coin. Start anywhere, pick up every coin within 2 steps of where you
   stand, walk along edges, come back to the start: fewest edge walks.
   Peel coinless leaves (cascade), then peel two layers of leaves; the answer
   is twice the edges that remain. */
#include <stdio.h>

#define MAXV 64

/* adjacency in arrays: head[u], nxt[e], to[e] (two
   half edges per tree edge); deg[u] = living
   neighbours; alive[u] = still in the tree */
int head[MAXV], nxt[2 * MAXV], to[2 * MAXV];
int deg[MAXV], alive[MAXV];
int queue[MAXV], leaves[MAXV];

void add_edge(int u, int v, int e)
{
    to[e] = v;
    nxt[e] = head[u];
    head[u] = e;
    deg[u]++;
}

int collect_coins(int n, const int coin[],
                  int edge[][2])
{
    int i, u, v, e, front = 0, rear = 0, left = n;
    int round, cnt;
    for (i = 0; i < n; i++) {
        head[i] = -1;
        deg[i] = 0;
        alive[i] = 1;
    }
    for (e = 0; e < n - 1; e++) {
        add_edge(edge[e][0], edge[e][1], 2 * e);
        add_edge(edge[e][1], edge[e][0], 2 * e + 1);
    }
    /* 1: coinless leaves go, and whatever becomes
       a coinless leaf after them */
    for (i = 0; i < n; i++)
        if (deg[i] <= 1 && !coin[i])
            queue[rear++] = i;
    while (front < rear) {
        u = queue[front++];
        alive[u] = 0;
        left--;
        for (e = head[u]; e != -1; e = nxt[e]) {
            v = to[e];
            if (!alive[v])
                continue;
            if (--deg[v] == 1 && !coin[v])
                queue[rear++] = v;
        }
    }
    /* 2: two layers of leaves go, layer by layer */
    for (round = 0; round < 2; round++) {
        cnt = 0;
        for (i = 0; i < n; i++)
            if (alive[i] && deg[i] <= 1)
                leaves[cnt++] = i;
        for (i = 0; i < cnt; i++) {
            u = leaves[i];
            alive[u] = 0;
            left--;
            for (e = head[u]; e != -1; e = nxt[e])
                if (alive[to[e]])
                    deg[to[e]]--;
        }
    }
    return left <= 1 ? 0 : 2 * (left - 1);
}

static void show(const char *name, int n, const int coin[], int edges[][2])
{
    int i;
    printf("%s, coins at", name);
    for (i = 0; i < n; i++)
        if (coin[i])
            printf(" %d", i);
    printf(": %d edge walks\n", collect_coins(n, coin, edges));
}

int main(void)
{
    int t[9][2] = {{0, 1}, {1, 2}, {2, 3}, {3, 4}, {4, 5},
                   {5, 6}, {2, 7}, {7, 8}, {1, 9}};
    int c1[10] = {1, 0, 0, 0, 0, 0, 1, 0, 1, 0};
    int c2[10] = {1, 0, 0, 0, 0, 0, 1, 0, 0, 0};
    int c3[10] = {0, 0, 0, 0, 0, 0, 1, 0, 0, 0};
    int c4[10] = {1, 1, 1, 1, 1, 1, 1, 1, 1, 1};
    show("10 junctions", 10, c1, t);
    show("10 junctions", 10, c2, t);
    show("10 junctions", 10, c3, t);
    show("10 junctions", 10, c4, t);
    return 0;
}
