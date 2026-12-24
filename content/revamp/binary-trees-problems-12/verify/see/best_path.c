#include <stdio.h>
#include <stdlib.h>

#ifndef TREE_DEFS
#define TREE_DEFS
/* keys stay between -1000 and 1000, so this
   value can mark an empty place in the list */
#define NIL (-9999)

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

/* Best sum of a path that starts at t and only
   goes down (0 when no such path helps).
   *best grows to the best path seen so far,
   bent at the node where it is updated. */
static int arm(const struct node *t, int *best)
{
    int l, r, through, up;
    if (t == NULL)
        return 0;
    l = arm(t->left, best);
    r = arm(t->right, best);
    through = t->key + l + r;
    if (through > *best)
        *best = through;
    up = t->key + (l > r ? l : r);
    return up > 0 ? up : 0;
}

/* Biggest sum of the keys on any path between
   two nodes (a single node is a path too). */
int best_path_sum(const struct node *t)
{
    int best;
    if (t == NULL)
        return 0;
    best = t->key;
    arm(t, &best);
    return best;
}

int main(void)
{
    int a[] = {-30, 4, 10, 7, -2, 8, 6, NIL, NIL,
               NIL, NIL, NIL, NIL, NIL, 5};
    struct node *t = build(a, 15, 0);

    printf("best path sum: %d\n", best_path_sum(t));
    free_tree(t);
    return 0;
}
