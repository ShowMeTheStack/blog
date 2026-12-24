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

/* Height of t in nodes (empty = 0), or -1 as
   soon as a node's two heights differ by 2+. */
static int height_or_bad(
    const struct node *t)
{
    int l, r;
    if (t == NULL)
        return 0;
    l = height_or_bad(t->left);
    if (l < 0)
        return -1;
    r = height_or_bad(t->right);
    if (r < 0)
        return -1;
    if (l - r > 1 || r - l > 1)
        return -1;
    return 1 + (l > r ? l : r);
}

/* 1 if every node's two heights differ by <= 1. */
int is_balanced(const struct node *t)
{
    return height_or_bad(t) >= 0;
}

int main(void)
{
    int a[] = {6, 2, 9, 1, 4, 8, NIL};
    int b[] = {6, 2, 9, 1, NIL, NIL, NIL, 0};
    struct node *x = build(a, 7, 0);
    struct node *y = build(b, 8, 0);

    printf("x: %s\n", is_balanced(x) ? "balanced" : "not balanced");
    printf("y: %s\n", is_balanced(y) ? "balanced" : "not balanced");
    free_tree(x);
    free_tree(y);
    return 0;
}
