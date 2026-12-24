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

#include <string.h>

#define TSIZE 8192

/* A small hash table: prefix sum -> how often it
   occurs on the path above the current node. */
struct table {
    int used[TSIZE], key[TSIZE], count[TSIZE];
};

/* the count cell of key, made (as 0) if new */
static int *cell(struct table *h, int key)
{
    unsigned i = (unsigned)key * 2654435761u % TSIZE;
    while (h->used[i] && h->key[i] != key)
        i = (i + 1) % TSIZE;
    h->used[i] = 1;
    h->key[i] = key;
    return &h->count[i];
}

/* cur: sum of the keys from the root down to the
   parent of t. seen counts every prefix sum on
   the path above t (the empty prefix 0 included). */
static int walk(const struct node *t, int cur,
                int target, struct table *seen)
{
    int c;
    if (t == NULL)
        return 0;
    cur += t->key;
    c = *cell(seen, cur - target);
    *cell(seen, cur) += 1;
    c += walk(t->left, cur, target, seen);
    c += walk(t->right, cur, target, seen);
    *cell(seen, cur) -= 1;
    return c;
}

/* How many downward paths (start anywhere, go
   down, end anywhere) add up to target. The tree
   has at most 1000 nodes. */
int count_paths(const struct node *root, int target)
{
    static struct table seen;
    memset(&seen, 0, sizeof seen);
    *cell(&seen, 0) = 1;
    return walk(root, 0, target, &seen);
}

int main(void)
{
    int a[] = {6, 3, 7, 4, 5, NIL, 2, 2, NIL, NIL, 1, NIL, NIL, 1, 5};
    struct node *t = build(a, 15, 0);
    int targets[] = {9, 7, 6};
    int i;

    for (i = 0; i < 3; i++)
        printf("target %d: %d paths\n", targets[i],
               count_paths(t, targets[i]));
    free_tree(t);
    return 0;
}
