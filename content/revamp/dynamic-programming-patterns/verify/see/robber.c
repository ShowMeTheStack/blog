#include <stdio.h>
#include <stdlib.h>

struct node {
    int val;
    struct node *left, *right;
};

struct node *new_node(int val, struct node *left, struct node *right) {
    struct node *t = malloc(sizeof *t);
    if (t == NULL) exit(1);
    t->val = val;
    t->left = left;
    t->right = right;
    return t;
}

void free_tree(struct node *t) {
    if (t == NULL) return;
    free_tree(t->left);
    free_tree(t->right);
    free(t);
}

struct pair {
    int with;      /* best total in the subtree if this node is robbed */
    int without;   /* best total if it is not */
};

static int max(int a, int b) { return a > b ? a : b; }

struct pair rob(const struct node *t) {
    struct pair l, r, p;
    if (t == NULL) {
        p.with = 0;
        p.without = 0;
        return p;
    }
    l = rob(t->left);                            /* children first */
    r = rob(t->right);
    p.with = t->val + l.without + r.without;     /* children must be skipped */
    p.without = max(l.with, l.without) + max(r.with, r.without);
    printf("node %d: with %d, without %d\n", t->val, p.with, p.without);
    return p;
}

int main(void) {
    struct node *root;
    struct pair p;
    root = new_node(3, new_node(4, new_node(1, NULL, NULL), new_node(3, NULL, NULL)),
                       new_node(5, NULL, new_node(1, NULL, NULL)));
    p = rob(root);
    printf("best: %d\n", max(p.with, p.without));
    free_tree(root);
    return 0;
}
