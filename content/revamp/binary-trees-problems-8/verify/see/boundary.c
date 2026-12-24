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

#define MAXN 1000

static int is_leaf(const struct node *t)
{
    return t->left == NULL && t->right == NULL;
}

/* Down the left edge: the left child when there
   is one, else the right child. Stops before a
   leaf (the leaves come in their own pass). */
static int left_edge(const struct node *t,
                     int out[], int k)
{
    while (t != NULL && !is_leaf(t)) {
        out[k++] = t->key;
        t = t->left != NULL ? t->left : t->right;
    }
    return k;
}

/* every leaf, left to right */
static int leaves(const struct node *t,
                  int out[], int k)
{
    if (t == NULL)
        return k;
    if (is_leaf(t)) {
        out[k] = t->key;
        return k + 1;
    }
    k = leaves(t->left, out, k);
    return leaves(t->right, out, k);
}

/* Up the right edge: the node is written AFTER
   the call below it, so the deepest comes first. */
static int right_edge(const struct node *t,
                      int out[], int k)
{
    if (t == NULL || is_leaf(t))
        return k;
    k = right_edge(t->right != NULL ? t->right
                                    : t->left,
                   out, k);
    out[k] = t->key;
    return k + 1;
}

/* The boundary, anticlockwise: root, left edge
   down, leaves left to right, right edge up.
   Every node once. Returns the count. */
int boundary(const struct node *root, int out[])
{
    int k = 0;
    if (root == NULL)
        return 0;
    out[k++] = root->key;
    if (is_leaf(root))
        return k;
    k = left_edge(root->left, out, k);
    k = leaves(root, out, k);
    return right_edge(root->right, out, k);
}

int main(void)
{
    int a[] = {5, 2, 9, NIL, 7, 4, 6, NIL, NIL, 1, 3, NIL, NIL, NIL, 8};
    struct node *t = build(a, 15, 0);
    int out[MAXN], n, i;

    n = boundary(t, out);
    printf("boundary:");
    for (i = 0; i < n; i++)
        printf(" %d", out[i]);
    printf("\n");
    free_tree(t);
    return 0;
}
