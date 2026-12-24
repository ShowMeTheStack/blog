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

/* The k-th smallest key (k = 1 is the
   smallest), or NULL if k is out of range.
   *k counts down the keys still to pass. */
struct node *kth_smallest(struct node *node,
                          int *k)
{
    struct node *found;
    if (node == NULL)
        return NULL;
    found = kth_smallest(node->left, k);
    if (found != NULL)
        return found;
    (*k)--;           /* pass this key */
    if (*k == 0)
        return node;
    return kth_smallest(node->right, k);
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
    int keys[] = {40, 20, 60, 10, 30, 50, 70, 25, 35};
    struct node *root = build(keys, 9);
    struct node *hit;
    int k = 4;

    hit = kth_smallest(root, &k);
    if (hit != NULL)
        printf("4th smallest key: %d\n", hit->key);
    else
        printf("fewer than 4 keys\n");
    free_tree(root);
    return 0;
}
