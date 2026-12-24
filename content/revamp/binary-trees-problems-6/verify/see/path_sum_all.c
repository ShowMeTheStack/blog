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

#ifndef PATHS_DEFS
#define PATHS_DEFS
#define MAXD 64
#define MAXP 128

struct paths {
    int n;                 /* how many paths */
    int len[MAXP];         /* keys in path k */
    int key[MAXP][MAXD];   /* the keys of path k */
};
#endif

/* path[0..depth] are the keys from the root down
   to t; rest is target minus the keys above t.
   At a leaf with rest == 0 the path is saved. */
static void collect(const struct node *t, int rest,
                    int path[], int depth,
                    struct paths *res)
{
    int i, k;
    if (t == NULL)
        return;
    path[depth] = t->key;
    rest -= t->key;
    if (t->left == NULL && t->right == NULL) {
        if (rest != 0)
            return;
        k = res->n++;
        for (i = 0; i <= depth; i++)
            res->key[k][i] = path[i];
        res->len[k] = depth + 1;
        return;
    }
    collect(t->left, rest, path, depth + 1, res);
    collect(t->right, rest, path, depth + 1, res);
}

/* Every root to leaf path whose keys add up to
   target, left to right, into res. */
void path_sum_all(const struct node *root,
                  int target, struct paths *res)
{
    int path[MAXD];
    res->n = 0;
    collect(root, target, path, 0, res);
}

static void show_paths(const struct paths *res, int target)
{
    int k, i;
    printf("target %d: %d paths\n", target, res->n);
    for (k = 0; k < res->n; k++) {
        printf(" ");
        for (i = 0; i < res->len[k]; i++)
            printf(" %d", res->key[k][i]);
        printf("\n");
    }
}

int main(void)
{
    int a[] = {6, 3, 7, 4, 5, NIL, 2, 2, NIL, NIL, 1, NIL, NIL, 1, 5};
    struct node *t = build(a, 15, 0);
    struct paths res;

    path_sum_all(t, 15, &res);
    show_paths(&res, 15);
    path_sum_all(t, 10, &res);
    show_paths(&res, 10);
    free_tree(t);
    return 0;
}
