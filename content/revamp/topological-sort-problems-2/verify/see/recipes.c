/* recipes.c: which recipes can be cooked from the supplies, with Kahn's algorithm. */
#include <stdio.h>
#include <string.h>

#define MAXR 100            /* recipes */
#define MAXN 400            /* distinct names */
#define MAXE 1000           /* (recipe, ingredient) pairs */

/* name[id] is a name; recipe r has the id r */
static const char *name[MAXN];
static int names;
/* the arrows out of u: list head[u], nxt[] */
static int head[MAXN], nxt[MAXE], to[MAXE];
static int indeg[MAXR];     /* ingredients still missing */
static int ready[MAXN];     /* 1 once an item is at hand */
static int queue[MAXN];

/* the id of a name, adding it when it is new */
static int id_of(const char *s)
{
    int i;
    for (i = 0; i < names; i++)
        if (strcmp(name[i], s) == 0)
            return i;
    name[names] = s;
    return names++;
}

/* recipe[0..nr-1] are the recipe names. need[k] is
   {recipe, ingredient}. supply[0..ns-1] is what we
   have. out[] gets the cookable recipes, in the order
   they become possible; the count is returned. */
int cookable(int nr, const char *recipe[],
             int m, const char *need[][2],
             int ns, const char *supply[],
             int out[])
{
    int i, r, u, e, cnt = 0;
    int front = 0, rear = 0;
    names = 0;
    for (i = 0; i < nr; i++)
        id_of(recipe[i]); /* id i */
    for (i = 0; i < MAXN; i++) {
        head[i] = -1;
        ready[i] = 0;
    }
    for (r = 0; r < nr; r++)
        indeg[r] = 0;
    for (i = 0; i < m; i++) { /* u -> r */
        r = id_of(need[i][0]);
        u = id_of(need[i][1]);
        to[i] = r;
        nxt[i] = head[u];
        head[u] = i;
        indeg[r]++;
    }
    /* the supplies are at hand */
    for (i = 0; i < ns; i++) {
        u = id_of(supply[i]);
        if (!ready[u]) {
            ready[u] = 1;
            queue[rear++] = u;
        }
    }
    while (front < rear) {
        u = queue[front++];
        for (e = head[u]; e != -1; e = nxt[e]) {
            r = to[e];
            if (--indeg[r] == 0 && !ready[r]) {
                ready[r] = 1; /* can cook */
                out[cnt++] = r;
                queue[rear++] = r;
            }
        }
    }
    return cnt;
}

int main(void)
{
    const char *recipe[] = {"bread", "toast", "cake",
                            "pudding", "chai"};
    const char *need[][2] = {{"bread", "flour"},
        {"bread", "milk"}, {"toast", "bread"},
        {"toast", "egg"}, {"cake", "flour"},
        {"cake", "sugar"}, {"cake", "cream"},
        {"pudding", "cake"}, {"pudding", "milk"},
        {"chai", "milk"}, {"chai", "sugar"}};
    const char *supply[] = {"flour", "milk", "egg", "sugar"};
    int out[MAXR], k, cnt;
    cnt = cookable(5, recipe, 11, need, 4, supply, out);
    printf("can cook:");
    for (k = 0; k < cnt; k++)
        printf(" %s", recipe[out[k]]);
    printf("\n%d of 5 recipes\n", cnt);
    return 0;
}
