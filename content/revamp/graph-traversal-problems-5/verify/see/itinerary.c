/* One trip that uses every ticket exactly once,
   starting at the home city; of all such trips the
   alphabetically smallest. Every ticket is a
   directed edge. Each city's tickets are sorted by
   destination; walk(u) follows the smallest unused
   ticket again and again, and a city is written into
   the route, from the back, when it has no unused
   ticket left (Hierholzer's walk). */
#include <stdio.h>
#include <string.h>

#define MAXV 12
#define MAXE 20

static const char *names[MAXV];
static int nv;
static int adj[MAXV][MAXE], deg[MAXV], nxt[MAXV];
static int route[MAXE + 1], pos;

static int id_of(const char *s)
{
    int i;
    for (i = 0; i < nv; i++)
        if (strcmp(names[i], s) == 0)
            return i;
    names[nv] = s;
    return nv++;
}

static int before(int a, int b)
{
    return strcmp(names[a], names[b]) < 0;
}

/* insert v into u's sorted list of destinations */
static void add_ticket(int u, int v)
{
    int i = deg[u];
    while (i > 0 && before(v, adj[u][i - 1])) {
        adj[u][i] = adj[u][i - 1];
        i--;
    }
    adj[u][i] = v;
    deg[u]++;
}

static void walk(int u)
{
    while (nxt[u] < deg[u]) {
        int v = adj[u][nxt[u]];
        nxt[u]++;
        walk(v);
    }
    route[--pos] = u;
}

/* out[0..n] gets the n + 1 city names of the trip */
void itinerary(const char *from[], const char *to[],
               int n, const char *start,
               const char *out[])
{
    int i, s;
    nv = 0;
    memset(deg, 0, sizeof deg);
    memset(nxt, 0, sizeof nxt);
    s = id_of(start);
    for (i = 0; i < n; i++) {
        /* two statements: C leaves the order of argument evaluation open */
        int v = id_of(to[i]);
        add_ticket(id_of(from[i]), v);
    }
    pos = n + 1;
    walk(s);
    for (i = 0; i <= n; i++)
        out[i] = names[route[i]];
}

int main(void)
{
    const char *from[6] = {"DEL", "BOM", "DEL",
                           "CCU", "GOI", "BOM"};
    const char *to[6] = {"GOI", "CCU", "BOM",
                         "BOM", "DEL", "PNQ"};
    const char *out[7];
    int i;
    itinerary(from, to, 6, "DEL", out);
    printf("trip:");
    for (i = 0; i < 7; i++)
        printf(" %s", out[i]);
    printf("\n");
    return 0;
}
