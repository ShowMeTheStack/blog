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

#define MAXQ 64

/* Writes the rightmost key of every level into
   out[], top to bottom. Returns the levels. */
int right_view(const struct node *root,
               int out[])
{
    const struct node *queue[MAXQ];
    int head = 0, tail = 0, levels = 0;
    if (root == NULL)
        return 0;
    queue[tail++] = root;
    while (head < tail) {
        int count = tail - head;
        int i;
        for (i = 0; i < count; i++) {
            const struct node *t = queue[head++];
            if (i == count - 1)
                out[levels++] = t->key;
            if (t->left != NULL)
                queue[tail++] = t->left;
            if (t->right != NULL)
                queue[tail++] = t->right;
        }
    }
    return levels;
}

int main(void)
{
    int a[] = {10, 4, 15, 2, 7, 12, NIL, NIL, NIL, 6, NIL};
    struct node *t = build(a, 11, 0);
    int out[MAXQ];
    int levels, i;

    levels = right_view(t, out);
    printf("right view:");
    for (i = 0; i < levels; i++)
        printf(" %d", out[i]);
    printf("\n");
    free_tree(t);
    return 0;
}
