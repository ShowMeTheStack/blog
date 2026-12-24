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

/* one node as the three things we sort by */
struct cell {
    int col, row, key;
};

/* Writes the column, row and key of every node
   into cells[], counting at *n. */
static void mark(const struct node *t, int row,
                 int col, struct cell cells[],
                 int *n)
{
    if (t == NULL)
        return;
    cells[*n].col = col;
    cells[*n].row = row;
    cells[*n].key = t->key;
    (*n)++;
    mark(t->left, row + 1, col - 1, cells, n);
    mark(t->right, row + 1, col + 1, cells, n);
}

/* column first, then row, then the key itself */
static int by_col_row_key(const void *x,
                          const void *y)
{
    const struct cell *a = x;
    const struct cell *b = y;
    if (a->col != b->col)
        return a->col < b->col ? -1 : 1;
    if (a->row != b->row)
        return a->row < b->row ? -1 : 1;
    return (a->key > b->key) - (a->key < b->key);
}

/* Like tree_columns, but two nodes on the same
   row of the same column come in key order. */
int column_ties(const struct node *root,
                int out[], int sizes[],
                int *leftmost)
{
    struct cell cells[MAXN];
    int n = 0, i, w = 0;
    mark(root, 0, 0, cells, &n);
    if (n == 0)
        return 0;
    qsort(cells, (size_t)n, sizeof cells[0],
          by_col_row_key);
    *leftmost = cells[0].col;
    for (i = 0; i < n; i++) {
        if (i == 0
            || cells[i].col != cells[i - 1].col)
            sizes[w++] = 0;   /* a new column */
        sizes[w - 1]++;
        out[i] = cells[i].key;
    }
    return w;
}

void print_by_column(int w, const int out[],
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

    w = column_ties(t, out, sizes, &lo);
    print_by_column(w, out, sizes, lo);
    free_tree(t);
    return 0;
}
