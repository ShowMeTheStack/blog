#include <stdio.h>

#define MAXV 8
#define MAXE 16

/* vertices 0..n-1, edges 0..m-1 with ends eu, ev;
   adj[u] lists the ids of the edges at u;
   ptr[u] is the next edge of u to try;
   walk[] collects the answer in reverse order */
int n, m;
int eu[MAXE], ev[MAXE];
int adj[MAXV][MAXE];
int deg[MAXV];
int used[MAXE], ptr[MAXV];
int walk[MAXE + 1], len;

void add_edge(int u, int v)
{
    eu[m] = u;
    ev[m] = v;
    adj[u][deg[u]++] = m;
    adj[v][deg[v]++] = m;
    m++;
}

/* Hierholzer: an Euler walk from s, every edge
   once. A vertex is written when it has no unused
   edge left, so walk[] comes out reversed. */
void euler(int s)
{
    int stack[MAXE + 1], top = 0, u, e;
    stack[top++] = s;
    len = 0;
    while (top > 0) {
        u = stack[top - 1];
        while (ptr[u] < deg[u]
               && used[adj[u][ptr[u]]])
            ptr[u]++;       /* skip walked edges */
        if (ptr[u] == deg[u]) {
            walk[len++] = u;    /* stuck: u done */
            top--;
        } else {
            e = adj[u][ptr[u]];
            used[e] = 1;
            /* push the other end of e */
            stack[top++] = eu[e] + ev[e] - u;
        }
    }
}

/* 0 odd vertices: any vertex with an edge starts;
   2 odd: one of them must; otherwise -1 */
int start_vertex(void)
{
    int u, odd = 0, s = -1, any = -1;
    for (u = 0; u < n; u++) {
        if (deg[u] % 2 == 1) {
            odd++;
            if (s < 0)
                s = u;
        }
        if (deg[u] > 0 && any < 0)
            any = u;
    }
    if (odd == 0)
        return any;
    return odd == 2 ? s : -1;
}

static void run(const char *name, int nv, int k, int e[][2])
{
    int i, s;
    n = nv;
    m = 0;
    for (i = 0; i < n; i++) {
        deg[i] = 0;
        ptr[i] = 0;
    }
    for (i = 0; i < k; i++) {
        used[i] = 0;
        add_edge(e[i][0], e[i][1]);
    }
    s = start_vertex();
    printf("%s: ", name);
    if (s < 0) {
        printf("no Euler walk\n");
        return;
    }
    euler(s);
    if (len != m + 1) {     /* some edges were never reached */
        printf("edges not connected\n");
        return;
    }
    printf("%s", walk[0] == walk[len - 1] ? "circuit" : "path");
    for (i = len - 1; i >= 0; i--)
        printf(" %d", walk[i]);
    printf("\n");
}

int main(void)
{
    int c[6][2] = {{0, 1}, {1, 2}, {2, 0},
                   {1, 3}, {3, 4}, {4, 1}};
    int p[7][2] = {{0, 1}, {1, 2}, {2, 0},
                   {1, 3}, {3, 4}, {4, 1}, {2, 3}};
    int d[6][2] = {{0, 1}, {1, 2}, {2, 0},
                   {3, 4}, {4, 5}, {5, 3}};
    run("two triangles at 1", 5, 6, c);
    run("plus the edge 2-3", 5, 7, p);
    run("two separate triangles", 6, 6, d);
    return 0;
}
