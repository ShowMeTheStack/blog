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

#define MAXKEY 1000

/* Builds the subtree for in[lo..hi]. Its root is
   the next preorder key, pre[*next]. pos[key] is
   the place of key in the inorder list. */
static struct node *build_go(const int pre[],
                             int *next, int lo,
                             int hi, const int pos[])
{
    struct node *t;
    int m;
    if (lo > hi)
        return NULL;
    t = new_node(pre[*next]);
    *next += 1;
    m = pos[t->key];
    t->left = build_go(pre, next, lo, m - 1,
                       pos);
    t->right = build_go(pre, next, m + 1, hi,
                        pos);
    return t;
}

/* pre and in: the preorder and inorder lists of
   one tree, n keys, all different, 0 to 999. */
struct node *build_tree(const int pre[],
                        const int in[], int n)
{
    int pos[MAXKEY];
    int i, next = 0;
    for (i = 0; i < n; i++)
        pos[in[i]] = i;
    return build_go(pre, &next, 0, n - 1,
                    pos);
}

static void postorder(const struct node *t)
{
    if (t == NULL)
        return;
    postorder(t->left);
    postorder(t->right);
    printf(" %d", t->key);
}

int main(void)
{
    int pre[] = {4, 9, 7, 1, 3, 5, 2, 8, 6};
    int in[] = {7, 9, 3, 1, 5, 4, 8, 2, 6};
    struct node *t = build_tree(pre, in, 9);

    printf("postorder:");
    postorder(t);
    printf("\n");
    free_tree(t);
    return 0;
}
