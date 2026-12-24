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

/* 1 if some root to leaf path adds up to target. */
int has_path_sum(const struct node *t,
                 int target)
{
    int rest;
    if (t == NULL)
        return 0;
    if (t->left == NULL && t->right == NULL)
        return t->key == target;
    rest = target - t->key;
    return has_path_sum(t->left, rest) ||
           has_path_sum(t->right, rest);
}

int main(void)
{
    int a[] = {7, 3, 9, 2, 5, NIL, 4};
    struct node *t = build(a, 7, 0);
    int targets[] = {15, 20, 16};
    int i;

    for (i = 0; i < 3; i++)
        printf("target %d: %s\n", targets[i],
               has_path_sum(t, targets[i]) ? "yes" : "no");
    free_tree(t);
    return 0;
}
