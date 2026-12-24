/* critical_links.c: every link of a network whose failure splits the network
   (a bridge), by Tarjan's low-link DFS. Servers 0..n-1, two-way links. */
#include <stdio.h>

#define MAXV 64
#define MAXE 128

/* link e joins eu[e] and ev[e]; adj[u] lists the ids
   of the links at u; disc[u] = discovery time;
   low[u] = smallest disc reachable from u's subtree
   using at most one back edge; bridge[e] = 1 if
   link e is critical */
int n, m;
int eu[MAXE], ev[MAXE];
int adj[MAXV][MAXE], deg[MAXV];
int disc[MAXV], low[MAXV], timer;
int bridge[MAXE];

void add_link(int u, int v)
{
    eu[m] = u;
    ev[m] = v;
    adj[u][deg[u]++] = m;
    adj[v][deg[v]++] = m;
    m++;
}

/* pe: the link we arrived by, -1 at the start */
void dfs(int u, int pe)
{
    int k, e, v;
    disc[u] = low[u] = ++timer;
    for (k = 0; k < deg[u]; k++) {
        e = adj[u][k];
        if (e == pe)
            continue;  /* not back the same link */
        v = eu[e] + ev[e] - u;
        if (disc[v] == 0) {        /* tree edge */
            dfs(v, e);
            if (low[v] < low[u])
                low[u] = low[v];
            if (low[v] > disc[u])
                bridge[e] = 1; /* nothing climbs */
        } else if (disc[v] < low[u]) {
            low[u] = disc[v];      /* back edge */
        }
    }
}

/* out[][2] gets the critical links in input order;
   returns how many there are */
int critical_links(int nv, int k, int links[][2],
                   int out[][2])
{
    int i, cnt = 0;
    n = nv;
    m = 0;
    timer = 0;
    for (i = 0; i < n; i++) {
        deg[i] = 0;
        disc[i] = 0;
    }
    for (i = 0; i < k; i++) {
        bridge[i] = 0;
        add_link(links[i][0], links[i][1]);
    }
    for (i = 0; i < n; i++)
        if (disc[i] == 0)
            dfs(i, -1);
    for (i = 0; i < m; i++)
        if (bridge[i]) {
            out[cnt][0] = eu[i];
            out[cnt][1] = ev[i];
            cnt++;
        }
    return cnt;
}

static void show(const char *name, int nv, int k, int links[][2])
{
    int out[MAXE][2];
    int i, cnt = critical_links(nv, k, links, out);
    printf("%s, %d servers, %d links: %d critical", name, nv, k, cnt);
    for (i = 0; i < cnt; i++)
        printf(" %d-%d", out[i][0], out[i][1]);
    printf("\n");
}

int main(void)
{
    int g[8][2] = {{0, 1}, {0, 2}, {1, 2}, {2, 3},
                   {3, 4}, {4, 5}, {5, 6}, {6, 4}};
    int ring[4][2] = {{0, 1}, {1, 2}, {2, 3}, {3, 0}};
    int chain[3][2] = {{0, 1}, {1, 2}, {2, 3}};
    show("two triangles joined by a path", 7, 8, g);
    show("a ring", 4, 4, ring);
    show("a chain", 4, 3, chain);
    return 0;
}
