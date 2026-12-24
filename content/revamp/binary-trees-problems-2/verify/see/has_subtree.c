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

/* 1 if p and q are the same tree. */
static int equal_at(const struct node *p,
                    const struct node *q)
{
    if (p == NULL && q == NULL)
        return 1;
    if (p == NULL || q == NULL)
        return 0;
    return p->key == q->key &&
           equal_at(p->left, q->left) &&
           equal_at(p->right, q->right);
}

/* 1 if t is s or hangs somewhere below s. */
int has_subtree(const struct node *s,
                const struct node *t)
{
    if (t == NULL)
        return 1;
    if (s == NULL)
        return 0;
    return equal_at(s, t) ||
           has_subtree(s->left, t) ||
           has_subtree(s->right, t);
}

int main(void)
{
    int a[] = {6, 4, 8, 1, 5, 7, 9};
    int b[] = {8, 7, 9};
    int c[] = {8, 7};
    struct node *s = build(a, 7, 0);
    struct node *t = build(b, 3, 0);
    struct node *u = build(c, 2, 0);

    printf("t inside s: %s\n", has_subtree(s, t) ? "yes" : "no");
    printf("u inside s: %s\n", has_subtree(s, u) ? "yes" : "no");
    free_tree(s);
    free_tree(t);
    free_tree(u);
    return 0;
}
