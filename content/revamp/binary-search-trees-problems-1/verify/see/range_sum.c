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

/* Sum of the keys k with lo <= k <= hi. */
int range_sum(const struct node *node,
              int lo, int hi)
{
    int sum = 0;
    if (node == NULL)
        return 0;
    if (lo < node->key)
        sum += range_sum(node->left,
                         lo, hi);
    if (lo <= node->key && node->key <= hi)
        sum += node->key;
    if (node->key < hi)
        sum += range_sum(node->right,
                         lo, hi);
    return sum;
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
    struct node *root = build(keys, 10);

    printf("sum of keys in [26, 66]: %d\n",
           range_sum(root, 26, 66));
    free_tree(root);
    return 0;
}
