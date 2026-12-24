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

/* 1 if the two trees have the same shape and the same keys. */
int same_tree(const struct node *p,
              const struct node *q)
{
    if (p == NULL && q == NULL)
        return 1;
    if (p == NULL || q == NULL)
        return 0;
    if (p->key != q->key)
        return 0;
    return same_tree(p->left, q->left) &&
           same_tree(p->right, q->right);
}

int main(void)
{
    int a[] = {1, 2, 3, 4, NIL, 5, 6};
    int b[] = {1, 2, 3, 4, NIL, 5, 7};
    struct node *x = build(a, 7, 0);
    struct node *y = build(a, 7, 0);
    struct node *z = build(b, 7, 0);

    printf("x and y: %s\n", same_tree(x, y) ? "same" : "different");
    printf("x and z: %s\n", same_tree(x, z) ? "same" : "different");
    free_tree(x);
    free_tree(y);
    free_tree(z);
    return 0;
}
