#include <stdio.h>
#include <stdlib.h>

#define MAXN 12   /* values are 1..MAXN, all different */
#define MAXD 8    /* at most 8 neighbours per node */

typedef struct Node {
    int val;
    int deg;
    struct Node *nb[MAXD];
} Node;

/* Copies u and everything reachable from u.
   made[v] is the copy of the node with value v,
   or NULL if that node is not copied yet. */
static Node *copy_from(Node *u, Node *made[])
{
    Node *v, *w;
    int i;
    v = (Node *)malloc(sizeof(Node));
    v->val = u->val;
    v->deg = u->deg;
    made[u->val] = v;
    for (i = 0; i < u->deg; i++) {
        w = u->nb[i];
        if (made[w->val] == NULL)
            copy_from(w, made);
        v->nb[i] = made[w->val];
    }
    return v;
}

/* Returns a deep copy of the connected graph
   that contains start (NULL for an empty graph). */
Node *clone_graph(Node *start)
{
    Node *made[MAXN + 1];
    int i;
    if (start == NULL)
        return NULL;
    for (i = 0; i <= MAXN; i++)
        made[i] = NULL;
    return copy_from(start, made);
}

static void link2(Node *a, Node *b)
{
    a->nb[a->deg++] = b;
    b->nb[b->deg++] = a;
}

/* the example graph: nodes 1..5, edges 1-2 1-3 2-4 3-4 4-5 */
static void make_example(Node n[])
{
    int i;
    for (i = 1; i <= 5; i++) {
        n[i].val = i;
        n[i].deg = 0;
    }
    link2(&n[1], &n[2]);
    link2(&n[1], &n[3]);
    link2(&n[2], &n[4]);
    link2(&n[3], &n[4]);
    link2(&n[4], &n[5]);
}

/* prints "v: neighbours" for every node reachable from u, once each */
static void dump(Node *u, int seen[], Node *orig, int *shared)
{
    int i;
    seen[u->val] = 1;
    for (i = 1; i <= 5; i++)
        if (u == &orig[i])
            (*shared)++;
    printf("%d:", u->val);
    for (i = 0; i < u->deg; i++)
        printf(" %d", u->nb[i]->val);
    printf("\n");
    for (i = 0; i < u->deg; i++)
        if (!seen[u->nb[i]->val])
            dump(u->nb[i], seen, orig, shared);
}

/* frees every node reachable from u */
static void release(Node *u)
{
    Node *all[MAXN + 1];
    int seen[MAXN + 1] = {0}, head = 0, tail = 0, i;
    all[tail++] = u;
    seen[u->val] = 1;
    while (head < tail) {
        u = all[head++];
        for (i = 0; i < u->deg; i++)
            if (!seen[u->nb[i]->val]) {
                seen[u->nb[i]->val] = 1;
                all[tail++] = u->nb[i];
            }
    }
    for (i = 0; i < tail; i++)
        free(all[i]);
}

int main(void)
{
    Node n[6], *copy;
    int seen[MAXN + 1] = {0}, shared = 0;
    make_example(n);
    copy = clone_graph(&n[1]);
    printf("the copy:\n");
    dump(copy, seen, n, &shared);
    printf("original nodes inside the copy: %d\n", shared);
    release(copy);
    return 0;
}
