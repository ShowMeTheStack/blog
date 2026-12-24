#include <stdio.h>

#define MAXV 8
#define MAXE 16

/* edges 0..m-1 with ends eu, ev; adj[u] lists the
   ids of the edges at u; disc[u] = discovery time,
   low[u] = smallest disc reachable from u's
   subtree using at most one back edge */
int n, m;
int eu[MAXE], ev[MAXE];
int adj[MAXV][MAXE];
int deg[MAXV];
int disc[MAXV], low[MAXV], timer;
int bridge[MAXE], cut[MAXV];

void add_edge(int u, int v)
{
    eu[m] = u;
    ev[m] = v;
    adj[u][deg[u]++] = m;
    adj[v][deg[v]++] = m;
    m++;
}

/* pe: the edge we arrived by, -1 at the root */
void dfs(int u, int pe)
{
    int k, e, v, children = 0;
    disc[u] = low[u] = ++timer;
    for (k = 0; k < deg[u]; k++) {
        e = adj[u][k];
        if (e == pe)
            continue;   /* not back the same edge */
        v = eu[e] + ev[e] - u;
        if (disc[v] == 0) {     /* tree edge */
            children++;
            dfs(v, e);
            if (low[v] < low[u])
                low[u] = low[v];
            if (low[v] > disc[u])
                bridge[e] = 1;  /* nothing climbs */
            if (pe != -1 && low[v] >= disc[u])
                cut[u] = 1;
        } else if (disc[v] < low[u]) {
            low[u] = disc[v];   /* back edge */
        }
    }
    if (pe == -1 && children > 1)
        cut[u] = 1;     /* the root: 2+ subtrees */
}

static void run(const char *name, int nv, int k, int e[][2])
{
    int i;
    n = nv;
    m = 0;
    timer = 0;
    for (i = 0; i < n; i++) {
        deg[i] = 0;
        disc[i] = 0;
        cut[i] = 0;
    }
    for (i = 0; i < k; i++) {
        bridge[i] = 0;
        add_edge(e[i][0], e[i][1]);
    }
    for (i = 0; i < n; i++)     /* every component */
        if (disc[i] == 0)
            dfs(i, -1);
    printf("%s\n  disc:", name);
    for (i = 0; i < n; i++)
        printf(" %d", disc[i]);
    printf("\n  low: ");
    for (i = 0; i < n; i++)
        printf(" %d", low[i]);
    printf("\n  bridges:");
    for (i = 0; i < m; i++)
        if (bridge[i])
            printf(" %d-%d", eu[i], ev[i]);
    printf("\n  articulation points:");
    for (i = 0; i < n; i++)
        if (cut[i])
            printf(" %d", i);
    printf("\n");
}

int main(void)
{
    int g[8][2] = {{0, 1}, {1, 2}, {2, 0}, {1, 3},
                   {3, 4}, {4, 5}, {5, 3}, {4, 6}};
    int d[2][2] = {{0, 1}, {0, 1}};
    run("seven vertices", 7, 8, g);
    run("a double edge", 2, 2, d);
    return 0;
}
