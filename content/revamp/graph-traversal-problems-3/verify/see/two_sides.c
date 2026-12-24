#include <stdio.h>

#define MAXN 12   /* vertices 0..n-1 */

/* BFS from s: s goes on side 0, and every vertex it
   discovers goes on the side opposite its discoverer.
   Returns 0 when a link has both ends on one side. */
static int paint(int adj[][MAXN], int deg[],
                 int side[], int s)
{
    int queue[MAXN], qh = 0, qt = 0, u, v, k;
    side[s] = 0;
    queue[qt++] = s;
    while (qh < qt) {
        u = queue[qh++];
        for (k = 0; k < deg[u]; k++) {
            v = adj[u][k];
            if (side[v] == -1) {
                side[v] = 1 - side[u];
                queue[qt++] = v;
            } else if (side[v] == side[u])
                return 0;
        }
    }
    return 1;
}

/* n vertices 0..n-1; adj[u] holds the deg[u] neighbours
   of u (every link is listed from both ends). Puts each
   vertex on side 0 or 1 so that every link joins the
   two sides: fills side[] and returns 1, or returns 0
   when no such split exists. */
int two_sides(int n, int adj[][MAXN], int deg[],
              int side[])
{
    int u;
    for (u = 0; u < n; u++)
        side[u] = -1;
    for (u = 0; u < n; u++)
        if (side[u] == -1 &&
            !paint(adj, deg, side, u))
            return 0;
    return 1;
}

static void add_link(int adj[][MAXN], int deg[], int a, int b)
{
    adj[a][deg[a]++] = b;
    adj[b][deg[b]++] = a;
}

static void report(int n, int adj[][MAXN], int deg[])
{
    int side[MAXN], u;
    if (two_sides(n, adj, deg, side)) {
        printf("sides");
        for (u = 0; u < n; u++)
            printf(" %d", side[u]);
        printf("\n");
    } else
        printf("not possible\n");
}

int main(void)
{
    int adj[MAXN][MAXN], deg[MAXN] = {0};
    /* 7 vertices, links 0-1 0-2 1-3 2-3 3-4 2-5; 6 alone */
    add_link(adj, deg, 0, 1);
    add_link(adj, deg, 0, 2);
    add_link(adj, deg, 1, 3);
    add_link(adj, deg, 2, 3);
    add_link(adj, deg, 3, 4);
    add_link(adj, deg, 2, 5);
    printf("first network: ");
    report(7, adj, deg);
    add_link(adj, deg, 1, 2);      /* one more link: 1-2 */
    printf("with link 1-2: ");
    report(7, adj, deg);
    return 0;
}
