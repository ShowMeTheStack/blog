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

/* Lowest common ancestor of the keys p and
   q, which are both in the BST. A node is
   its own ancestor. */
struct node *lca(struct node *root,
                 int p, int q)
{
    struct node *cur = root;
    while (cur != NULL) {
        if (p < cur->key && q < cur->key)
            cur = cur->left;
        else if (p > cur->key && q > cur->key)
            cur = cur->right;
        else
            return cur;
    }
    return NULL;
}

/* The same idea, recursive. */
struct node *lca_rec(struct node *node,
                     int p, int q)
{
    if (node == NULL)
        return NULL;
    if (p < node->key && q < node->key)
        return lca_rec(node->left, p, q);
    if (p > node->key && q > node->key)
        return lca_rec(node->right, p, q);
    return node;
}

/* Recall of the plain binary tree version
   (no order used): look in both subtrees. */
struct node *lca_general(struct node *node,
                         int p, int q)
{
    struct node *l, *r;
    if (node == NULL)
        return NULL;
    if (node->key == p || node->key == q)
        return node;
    l = lca_general(node->left, p, q);
    r = lca_general(node->right, p, q);
    if (l != NULL && r != NULL)
        return node;
    return l != NULL ? l : r;
}

/* Follow-up: 1 if key is in the tree. */
int contains(const struct node *root, int key)
{
    while (root != NULL && root->key != key) {
        if (key < root->key)
            root = root->left;
        else
            root = root->right;
    }
    return root != NULL;
}

/* Follow-up: the LCA, or NULL if p or q
   is missing. */
struct node *lca_safe(struct node *root,
                      int p, int q)
{
    if (!contains(root, p) || !contains(root, q))
        return NULL;
    return lca(root, p, q);
}

/* edges on the way down from a node to key */
static int steps_to(const struct node *from,
                    int key)
{
    int d = 0;
    while (from->key != key) {
        if (key < from->key)
            from = from->left;
        else
            from = from->right;
        d++;
    }
    return d;
}

/* Follow-up: the number of edges on the
   path between p and q, or -1. */
int distance(struct node *root, int p, int q)
{
    struct node *a = lca_safe(root, p, q);
    if (a == NULL)
        return -1;
    return steps_to(a, p) + steps_to(a, q);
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
    int keys[] = {50, 25, 75, 10, 35, 60, 90, 5, 15, 30, 40, 55, 65};
    int pairs[][2] = {{5, 40}, {30, 35}, {15, 65}, {55, 90}, {10, 10}};
    struct node *root = build(keys, 13);
    struct node *a = lca(root, 5, 40);
    int i;

    printf("lca of 5 and 40: %d\n", a->key);
    for (i = 1; i < 5; i++) {
        a = lca(root, pairs[i][0], pairs[i][1]);
        printf("lca of %d and %d: %d\n",
               pairs[i][0], pairs[i][1], a->key);
    }
    printf("distance between 5 and 40: %d\n",
           distance(root, 5, 40));
    a = lca_safe(root, 5, 41);
    printf("lca of 5 and 41: %s\n",
           a == NULL ? "none, 41 is missing" : "found");
    free_tree(root);
    return 0;
}
