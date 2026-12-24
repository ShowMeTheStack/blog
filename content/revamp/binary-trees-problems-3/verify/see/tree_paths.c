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

#define MAXLEN 128
#define MAXP 64

/* buf holds the path down to t's parent (len
   characters). Appends t; at a leaf, saves the
   line in out[k]. Returns the new count k. */
static int paths_go(const struct node *t,
                    char *buf, int len,
                    char out[][MAXLEN], int k)
{
    int n = len;
    if (t == NULL)
        return k;
    if (len > 0)
        n += sprintf(buf + n, "->");
    n += sprintf(buf + n, "%d", t->key);
    if (t->left == NULL && t->right == NULL) {
        strcpy(out[k], buf);
        return k + 1;
    }
    k = paths_go(t->left, buf, n, out, k);
    return paths_go(t->right, buf, n, out, k);
}

/* Writes every root to leaf path as a line of
   text, left to right. Returns how many. */
int tree_paths(const struct node *root,
               char out[][MAXLEN])
{
    char buf[MAXLEN];
    return paths_go(root, buf, 0, out, 0);
}

int main(void)
{
    int a[] = {4, 7, 2, NIL, 5, 9, NIL, NIL, NIL, NIL, NIL, 3, 8};
    struct node *t = build(a, 13, 0);
    char out[MAXP][MAXLEN];
    int k, i;

    k = tree_paths(t, out);
    for (i = 0; i < k; i++)
        printf("%s\n", out[i]);
    free_tree(t);
    return 0;
}
