/* Ratio questions: every known ratio x / y = v is
   an edge x -> y of weight v and an edge y -> x of
   weight 1 / v. A question p / q is a DFS from p
   to q; the product of the weights on the path is
   the answer, -1 when q cannot be reached or a
   name is unknown. */
#include <stdio.h>
#include <string.h>

#define MAXV 20
#define MAXE 40

#ifndef RATIO_STRUCT
#define RATIO_STRUCT
struct ratio {
    const char *num;
    const char *den;
    double val;
};
#endif

static const char *names[MAXV];
static int nv;
static int adj[MAXV][MAXE], deg[MAXV];
static double wt[MAXV][MAXE];
static int seen[MAXV];

/* index of a name; a new name gets the next index */
static int id_of(const char *s, int add)
{
    int i;
    for (i = 0; i < nv; i++)
        if (strcmp(names[i], s) == 0)
            return i;
    if (!add)
        return -1;
    names[nv] = s;
    return nv++;
}

static void add_edge(int u, int v, double w)
{
    adj[u][deg[u]] = v;
    wt[u][deg[u]] = w;
    deg[u]++;
}

/* product of weights from u to t, -1 if no path */
static double dfs(int u, int t)
{
    int i;
    if (u == t)
        return 1.0;
    seen[u] = 1;
    for (i = 0; i < deg[u]; i++)
        if (!seen[adj[u][i]]) {
            double r = dfs(adj[u][i], t);
            if (r > 0)
                return wt[u][i] * r;
        }
    return -1.0;
}

/* answers q[i].val for every question */
void eval_ratios(const struct ratio eq[], int ne,
                 struct ratio q[], int nq)
{
    int i, u, v;
    nv = 0;
    memset(deg, 0, sizeof deg);
    for (i = 0; i < ne; i++) {
        u = id_of(eq[i].num, 1);
        v = id_of(eq[i].den, 1);
        add_edge(u, v, eq[i].val);
        add_edge(v, u, 1.0 / eq[i].val);
    }
    for (i = 0; i < nq; i++) {
        u = id_of(q[i].num, 0);
        v = id_of(q[i].den, 0);
        memset(seen, 0, sizeof seen);
        if (u < 0 || v < 0)
            q[i].val = -1.0;
        else
            q[i].val = dfs(u, v);
    }
}

int main(void)
{
    struct ratio eq[4] = {{"a", "b", 3.0},
                          {"b", "c", 2.0},
                          {"d", "c", 5.0},
                          {"e", "f", 7.0}};
    struct ratio q[6] = {{"a", "c", 0}, {"a", "d", 0},
                         {"d", "b", 0}, {"b", "b", 0},
                         {"a", "e", 0}, {"a", "x", 0}};
    int i;
    eval_ratios(eq, 4, q, 6);
    for (i = 0; i < 6; i++)
        printf("%s / %s = %g\n", q[i].num, q[i].den,
               q[i].val);
    return 0;
}
