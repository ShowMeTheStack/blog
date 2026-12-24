#include <stdio.h>
#include <stdlib.h>

#ifndef TREE_DEFS
#define TREE_DEFS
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

void free_tree(struct node *t)
{
    if (t == NULL)
        return;
    free_tree(t->left);
    free_tree(t->right);
    free(t);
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

int height(const struct node *t)
{
    int hl, hr;
    if (t == NULL)
        return 0;
    hl = height(t->left);
    hr = height(t->right);
    return 1 + (hl > hr ? hl : hr);
}
#endif

#ifndef BST_DEFS
#define BST_DEFS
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

struct node *build_bst(const int a[], int n)
{
    struct node *root = NULL;
    int i;
    for (i = 0; i < n; i++)
        root = insert(root, a[i]);
    return root;
}
#endif

#define MAXH 64

/* The iterator: a stack of the nodes still to
   be given out on the path to the next key,
   the next key itself on top. */
struct iter {
    const struct node *stack[MAXH];
    int top;
};

/* pushes t and then everything down its left */
static void push_left(struct iter *it,
                      const struct node *t)
{
    while (t != NULL) {
        it->stack[it->top++] = t;
        t = t->left;
    }
}

void iter_init(struct iter *it,
               const struct node *root)
{
    it->top = 0;
    push_left(it, root);
}

int iter_has_next(const struct iter *it)
{
    return it->top > 0;
}

/* the smallest key not given out yet */
int iter_next(struct iter *it)
{
    const struct node *t = it->stack[--it->top];
    push_left(it, t->right);
    return t->key;
}

int main(void)
{
    int keys[] = {50, 25, 75, 15, 35, 60, 90, 30};
    struct node *root = build_bst(keys, 8);
    struct iter it;

    iter_init(&it, root);
    printf("stack after init: %d nodes\n", it.top);
    printf("next gives:");
    while (iter_has_next(&it))
        printf(" %d", iter_next(&it));
    printf("\nhas_next now: %d\n", iter_has_next(&it));
    free_tree(root);
    return 0;
}
