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

/* 1 if p is the mirror image of q. */
static int mirror_of(const struct node *p,
                     const struct node *q)
{
    if (p == NULL && q == NULL)
        return 1;
    if (p == NULL || q == NULL)
        return 0;
    if (p->key != q->key)
        return 0;
    return mirror_of(p->left, q->right) &&
           mirror_of(p->right, q->left);
}

/* 1 if the tree is its own mirror image. */
int is_symmetric(const struct node *t)
{
    if (t == NULL)
        return 1;
    return mirror_of(t->left, t->right);
}

int main(void)
{
    int a[] = {5, 3, 3, 1, 2, 2, 1};
    int b[] = {5, 3, 3, 1, 2, 2, 4};
    struct node *x = build(a, 7, 0);
    struct node *y = build(b, 7, 0);

    printf("x: %s\n", is_symmetric(x) ? "symmetric" : "not symmetric");
    printf("y: %s\n", is_symmetric(y) ? "symmetric" : "not symmetric");
    free_tree(x);
    free_tree(y);
    return 0;
}
