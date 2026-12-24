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

/* smallest key of a non-empty subtree */
struct node *min_node(struct node *node)
{
    while (node->left != NULL)
        node = node->left;
    return node;
}

/* remove key from the subtree at node;
   return the subtree's new root */
struct node *delete_key(struct node *node,
                        int key)
{
    struct node *child, *succ;
    if (node == NULL)
        return NULL;       /* key absent */
    if (key < node->key)
        node->left = delete_key(node->left, key);
    else if (key > node->key)
        node->right = delete_key(node->right, key);
    else if (node->left == NULL
             || node->right == NULL) {
        child = node->left != NULL ?
                node->left : node->right;
        free(node);        /* cases 1 and 2 */
        return child;
    } else {               /* two children */
        succ = min_node(node->right);
        node->key = succ->key;
        node->right =
            delete_key(node->right, succ->key);
    }
    return node;
}

/* Follow-up: the same deletion with a loop.
   link is the pointer that holds the node
   we look at (the root pointer at first). */
struct node *delete_iter(struct node *root,
                         int key)
{
    struct node **link = &root, *node, *succ;
    while (*link != NULL && (*link)->key != key)
        link = key < (*link)->key ?
               &(*link)->left : &(*link)->right;
    node = *link;
    if (node == NULL)
        return root;       /* key absent */
    if (node->left == NULL || node->right == NULL) {
        *link = node->left != NULL ?
                node->left : node->right;
        free(node);
        return root;
    }
    link = &node->right;   /* two children */
    while ((*link)->left != NULL)
        link = &(*link)->left;
    succ = *link;
    node->key = succ->key;
    *link = succ->right;   /* unhook the successor */
    free(succ);
    return root;
}

void print_preorder(const struct node *t)
{
    if (t == NULL)
        return;
    printf(" %d", t->key);
    print_preorder(t->left);
    print_preorder(t->right);
}

void print_inorder(const struct node *t)
{
    if (t == NULL)
        return;
    print_inorder(t->left);
    printf(" %d", t->key);
    print_inorder(t->right);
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
    int victims[] = {5, 10, 50, 99};
    struct node *root = build(keys, 13);
    int v;

    for (v = 0; v < 4; v++) {
        root = delete_key(root, victims[v]);
        printf("delete %d: in order", victims[v]);
        print_inorder(root);
        printf("\n           preorder");
        print_preorder(root);
        printf("\n");
    }
    free_tree(root);
    return 0;
}
