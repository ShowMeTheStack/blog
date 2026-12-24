#include <stdio.h>
#include <stdlib.h>

#ifndef PTREE_DEFS
#define PTREE_DEFS
#ifndef NIL
#define NIL (-1)
#endif

/* A node that also knows its parent. */
struct pnode {
    int key;
    struct pnode *left;
    struct pnode *right;
    struct pnode *parent;
};

struct pnode *new_pnode(int key, struct pnode *parent)
{
    struct pnode *n = malloc(sizeof *n);
    if (n == NULL) {
        perror("malloc");
        exit(EXIT_FAILURE);
    }
    n->key = key;
    n->left = NULL;
    n->right = NULL;
    n->parent = parent;
    return n;
}

/* The same level order list as build: the
   children of a[i] are a[2i+1] and a[2i+2], NIL
   is no node; every node also gets its parent. */
struct pnode *build_p(const int a[], int n, int i,
                      struct pnode *parent)
{
    struct pnode *t;
    if (i >= n || a[i] == NIL)
        return NULL;
    t = new_pnode(a[i], parent);
    t->left = build_p(a, n, 2 * i + 1, t);
    t->right = build_p(a, n, 2 * i + 2, t);
    return t;
}

/* the node with this key (keys are different) */
struct pnode *find_p(struct pnode *t, int key)
{
    struct pnode *f;
    if (t == NULL || t->key == key)
        return t;
    f = find_p(t->left, key);
    return f != NULL ? f : find_p(t->right, key);
}

void free_ptree(struct pnode *t)
{
    if (t == NULL)
        return;
    free_ptree(t->left);
    free_ptree(t->right);
    free(t);
}
#endif

/* steps from t up to the root */
static int depth(const struct pnode *t)
{
    int d = 0;
    while (t->parent != NULL) {
        t = t->parent;
        d++;
    }
    return d;
}

/* p and q are nodes of one tree and know their
   parents; the root is not given. Lift the deeper
   one to the depth of the other, then climb both
   together until they are the same node. */
const struct pnode *parent_lca(const struct pnode *p,
                               const struct pnode *q)
{
    int dp = depth(p), dq = depth(q);
    while (dp > dq) {
        p = p->parent;
        dp--;
    }
    while (dq > dp) {
        q = q->parent;
        dq--;
    }
    while (p != q) {
        p = p->parent;
        q = q->parent;
    }
    return p;
}

/* The switching trick: a walker that passes the
   root restarts at the OTHER start. Both walk
   the same total distance, so they meet at the
   lowest common ancestor. */
const struct pnode *parent_lca_switch(
    const struct pnode *p, const struct pnode *q)
{
    const struct pnode *a = p, *b = q;
    while (a != b) {
        a = a->parent != NULL ? a->parent : q;
        b = b->parent != NULL ? b->parent : p;
    }
    return a;
}

int main(void)
{
    int a[] = {4, 9, 2, 7, 1, 8, 6, NIL, NIL, 3, 5};
    struct pnode *t = build_p(a, 11, 0, NULL);
    int ps[] = {3, 3, 9, 7};
    int qs[] = {5, 8, 5, 8};
    int i;

    for (i = 0; i < 4; i++) {
        struct pnode *p = find_p(t, ps[i]);
        struct pnode *q = find_p(t, qs[i]);
        printf("lca of %d and %d: %d, by switching: %d\n",
               ps[i], qs[i], parent_lca(p, q)->key,
               parent_lca_switch(p, q)->key);
    }
    free_ptree(t);
    return 0;
}
