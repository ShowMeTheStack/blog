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

#define MAXN 256

/* Writes the keys column by column into out[]
   (leftmost column first) and the size of each
   column into sizes[]; returns the number of
   columns, *leftmost = the number of the first
   column. The root is in column 0, a left
   child is one column left, a right child one
   column right. Inside a column: top row first,
   and left to right on the same row. */
int tree_columns(const struct node *root,
                 int out[], int sizes[],
                 int *leftmost)
{
    const struct node *q[MAXN];
    int col[MAXN], first[MAXN];
    int head = 0, tail = 0, lo = 0, hi = 0;
    int w, c, i;
    if (root == NULL)
        return 0;
    q[tail] = root;
    col[tail++] = 0;
    while (head < tail) {   /* level order */
        const struct node *t = q[head];
        c = col[head++];
        if (c < lo)
            lo = c;
        if (c > hi)
            hi = c;
        if (t->left != NULL) {
            q[tail] = t->left;
            col[tail++] = c - 1;
        }
        if (t->right != NULL) {
            q[tail] = t->right;
            col[tail++] = c + 1;
        }
    }
    *leftmost = lo;
    w = hi - lo + 1;
    for (c = 0; c < w; c++)
        sizes[c] = 0;
    for (i = 0; i < tail; i++)
        sizes[col[i] - lo]++;
    first[0] = 0;
    for (c = 1; c < w; c++)
        first[c] = first[c - 1] + sizes[c - 1];
    for (i = 0; i < tail; i++)  /* same order */
        out[first[col[i] - lo]++] = q[i]->key;
    return w;
}

void print_columns(int w, const int out[],
                   const int sizes[], int lo)
{
    int c, j, k = 0;
    for (c = 0; c < w; c++) {
        printf("column %d:", lo + c);
        for (j = 0; j < sizes[c]; j++)
            printf(" %d", out[k++]);
        printf("\n");
    }
}

int main(void)
{
    int a[] = {6, 3, 9, 1, 5, 7, 12, NIL, NIL, NIL,
               8, NIL, NIL, 2};
    struct node *t = build(a, 14, 0);
    int out[MAXN], sizes[MAXN], w, lo;

    w = tree_columns(t, out, sizes, &lo);
    print_columns(w, out, sizes, lo);
    free_tree(t);
    return 0;
}
