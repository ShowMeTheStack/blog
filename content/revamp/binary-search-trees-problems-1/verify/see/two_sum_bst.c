#include <stdio.h>
#include <stdlib.h>

struct node {
    int key;
    struct node *left;
    struct node *right;
};

struct node *new_node(int key)
{
    struct node *n = malloc(sizeof *n);
    if (n == NULL)
        exit(1);
    n->key = key;
    n->left = NULL;
    n->right = NULL;
    return n;
}

struct node *insert(struct node *node, int key)
{
    if (node == NULL)
        return new_node(key);
    if (key < node->key)
        node->left = insert(node->left, key);
    else if (key > node->key)
        node->right = insert(node->right, key);
    return node;
}

#define MAXN 64

/* In-order walk that appends the keys to a[],
   so a[] comes out sorted. Returns the count. */
static int inorder_fill(const struct node *t,
                        int a[], int n)
{
    if (t == NULL)
        return n;
    n = inorder_fill(t->left, a, n);
    a[n++] = t->key;
    return inorder_fill(t->right, a, n);
}

/* 1 if 2 different keys of the tree add up to
   target (they are stored in *x and *y), else 0. */
int two_sum_bst(const struct node *root,
                int target, int *x, int *y)
{
    int a[MAXN];
    int n = inorder_fill(root, a, 0);
    int lo = 0, hi = n - 1;
    while (lo < hi) {
        int s = a[lo] + a[hi];
        if (s == target) {
            *x = a[lo];
            *y = a[hi];
            return 1;
        }
        if (s < target)
            lo++;
        else
            hi--;
    }
    return 0;
}

void free_tree(struct node *t)
{
    if (t == NULL)
        return;
    free_tree(t->left);
    free_tree(t->right);
    free(t);
}

struct node *build(const int a[], int n)
{
    struct node *root = NULL;
    int i;
    for (i = 0; i < n; i++)
        root = insert(root, a[i]);
    return root;
}

int main(void)
{
    int keys[] = {45, 20, 70, 10, 30, 60, 90, 25, 35, 65};
    int targets[] = {95, 58};
    struct node *root = build(keys, 10);
    int i, x, y;

    for (i = 0; i < 2; i++) {
        if (two_sum_bst(root, targets[i], &x, &y))
            printf("target %d: %d + %d\n",
                   targets[i], x, y);
        else
            printf("target %d: no pair\n", targets[i]);
    }
    free_tree(root);
    return 0;
}
