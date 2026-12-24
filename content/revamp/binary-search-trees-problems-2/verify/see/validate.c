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

/* 1 if every key in the subtree lies
   strictly between the keys of lo and hi.
   A NULL limit means no limit. */
int valid(const struct node *node,
          const struct node *lo,
          const struct node *hi)
{
    if (node == NULL)
        return 1;
    if (lo != NULL && node->key <= lo->key)
        return 0;
    if (hi != NULL && node->key >= hi->key)
        return 0;
    return valid(node->left, lo, node)
        && valid(node->right, node, hi);
}

/* The same answer by an in-order walk: the
   keys must come out strictly increasing.
   *prev is the node visited just before. */
int valid_inorder(const struct node *node,
                  const struct node **prev)
{
    if (node == NULL)
        return 1;
    if (!valid_inorder(node->left, prev))
        return 0;
    if (*prev != NULL
        && node->key <= (*prev)->key)
        return 0;
    *prev = node;
    return valid_inorder(node->right, prev);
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
    int keys[] = {40, 20, 60, 10, 30, 50, 70};
    struct node *root = build(keys, 7);
    const struct node *prev = NULL;

    printf("tree A: %s\n",
           valid(root, NULL, NULL) ? "valid" : "not valid");
    root->left->right->key = 45;    /* 30 becomes 45 */
    printf("tree B: %s\n",
           valid(root, NULL, NULL) ? "valid" : "not valid");
    printf("tree B, in-order check: %s\n",
           valid_inorder(root, &prev) ? "valid" : "not valid");
    free_tree(root);
    return 0;
}
