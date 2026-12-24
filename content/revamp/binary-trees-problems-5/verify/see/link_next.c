#include <stdio.h>
#include <stdlib.h>

#ifndef LNODE_DEFS
#define LNODE_DEFS

/* The usual node, plus a 4th pointer: next, the
   neighbour on the right of the same level. */
struct lnode {
    int key;
    struct lnode *left;
    struct lnode *right;
    struct lnode *next;
};

struct lnode *new_lnode(int key)
{
    struct lnode *n = malloc(sizeof *n);
    if (n == NULL) {
        perror("malloc");
        exit(EXIT_FAILURE);
    }
    n->key = key;
    n->left = NULL;
    n->right = NULL;
    n->next = NULL;
    return n;
}

/* A perfect tree from a level order list of 2^h - 1 keys:
   the children of a[i] are a[2i+1] and a[2i+2]. */
struct lnode *build_perfect(const int a[], int n, int i)
{
    struct lnode *t;
    if (i >= n)
        return NULL;
    t = new_lnode(a[i]);
    t->left = build_perfect(a, n, 2 * i + 1);
    t->right = build_perfect(a, n, 2 * i + 2);
    return t;
}

void free_ltree(struct lnode *t)
{
    if (t == NULL)
        return;
    free_ltree(t->left);
    free_ltree(t->right);
    free(t);
}

/* Prints every level as its next chain, top to bottom. */
void print_levels(const struct lnode *root)
{
    const struct lnode *level, *t;
    for (level = root; level != NULL; level = level->left) {
        for (t = level; t != NULL; t = t->next)
            printf("%d -> ", t->key);
        printf("NULL\n");
    }
}
#endif

/* Links every node to its right neighbour on the
   same level; the last node of a level keeps NULL.
   Perfect tree only. No queue: the finished next
   pointers of a level are the path along it. */
void link_next(struct lnode *root)
{
    struct lnode *level = root;  /* leftmost node */
    struct lnode *t;
    while (level != NULL && level->left != NULL) {
        for (t = level; t != NULL; t = t->next) {
            t->left->next = t->right;
            if (t->next != NULL)
                t->right->next = t->next->left;
        }
        level = level->left;
    }
}

int main(void)
{
    int a[7] = {20, 10, 30, 5, 15, 25, 35};
    struct lnode *t = build_perfect(a, 7, 0);

    link_next(t);
    print_levels(t);
    free_ltree(t);
    return 0;
}
