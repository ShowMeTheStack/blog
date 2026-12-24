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

/* Returns the height of t in edges (empty = -1).
   *best grows to the longest path seen. */
static int diam_go(const struct node *t,
                   int *best)
{
    int l, r;
    if (t == NULL)
        return -1;
    l = diam_go(t->left, best) + 1;
    r = diam_go(t->right, best) + 1;
    if (l + r > *best)
        *best = l + r;
    return l > r ? l : r;
}

/* Edges on the longest path between two nodes. */
int diameter(const struct node *t)
{
    int best = 0;
    diam_go(t, &best);
    return best;
}

int main(void)
{
    int a[] = {2, 1, NIL, 4, 5, NIL, NIL, 6, NIL, NIL, 7};
    struct node *t = build(a, 11, 0);

    printf("diameter: %d\n", diameter(t));
    free_tree(t);
    return 0;
}
