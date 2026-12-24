#include <stdio.h>
#include <stdlib.h>

#ifndef TREE_DEFS
#define TREE_DEFS
#define NIL (-1)

struct node {
    int key;
    struct node *left;
    struct node *right;
};

struct node *new_node(int key)
{
    struct node *n = malloc(sizeof *n);
    if (n == NULL) {
        perror("malloc");
        exit(EXIT_FAILURE);
    }
    n->key = key;
    n->left = NULL;
    n->right = NULL;
    return n;
}

/* Builds a tree from a list in level order:
   the children of a[i] are a[2i+1] and a[2i+2],
   and NIL means there is no node at that place. */
struct node *build(const int a[], int n, int i)
{
    struct node *t;
    if (i >= n || a[i] == NIL)
        return NULL;
    t = new_node(a[i]);
    t->left = build(a, n, 2 * i + 1);
    t->right = build(a, n, 2 * i + 2);
    return t;
}

void free_tree(struct node *t)
{
    if (t == NULL)
        return;
    free_tree(t->left);
    free_tree(t->right);
    free(t);
}
#endif

/* Keys p and q are both in the tree, all keys
   differ. Returns the lowest node with p and q
   in its subtree (a node is in its own). */
const struct node *lca(const struct node *t,
                       int p, int q)
{
    const struct node *l, *r;
    if (t == NULL || t->key == p || t->key == q)
        return t;
    l = lca(t->left, p, q);
    r = lca(t->right, p, q);
    if (l != NULL && r != NULL)
        return t;
    return l != NULL ? l : r;
}

int main(void)
{
    int a[] = {4, 9, 2, 7, 1, 8, 6, NIL, NIL, 3, 5};
    struct node *t = build(a, 11, 0);
    int ps[] = {3, 3, 9, 7};
    int qs[] = {5, 8, 5, 8};
    int i;

    for (i = 0; i < 4; i++)
        printf("lca of %d and %d: %d\n", ps[i], qs[i],
               lca(t, ps[i], qs[i])->key);
    free_tree(t);
    return 0;
}
