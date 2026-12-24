#include <stdio.h>
#include <stdlib.h>

struct node {
    int key;
    struct node *left;
    struct node *right;
};

struct node *new_node(int key)
{
    struct node *n = malloc(sizeof *n);
    if (n == NULL) {
        fprintf(stderr, "out of memory\n");
        exit(1);
    }
    n->key = key;
    n->left = NULL;
    n->right = NULL;
    return n;
}

/* build a tree from its keys in level order;
   -1 marks an empty place, and an empty place
   has no children listed */
struct node *from_level(const int a[], int n)
{
    struct node **queue;
    struct node *root;
    struct node *p;
    int head = 0, tail = 0;
    int i;
    if (n == 0 || a[0] == -1)
        return NULL;
    queue = malloc(n * sizeof *queue);
    if (queue == NULL) {
        fprintf(stderr, "out of memory\n");
        exit(1);
    }
    root = new_node(a[0]);
    queue[tail++] = root;
    for (i = 1; i < n && head < tail; i += 2) {
        p = queue[head++];
        if (a[i] != -1)
            queue[tail++] = p->left = new_node(a[i]);
        if (i + 1 < n && a[i + 1] != -1)
            queue[tail++] = p->right
                = new_node(a[i + 1]);
    }
    free(queue);
    return root;
}

void free_tree(struct node *t)
{
    if (t == NULL)
        return;
    free_tree(t->left);
    free_tree(t->right);
    free(t);
}

#define BUILD(a) from_level(a, \
    (int)(sizeof a / sizeof a[0]))

/* every key exactly d steps BELOW t
   (d = 0 means t itself) */
void down(const struct node *t, int d,
          int out[], int *m)
{
    if (t == NULL)
        return;
    if (d == 0) {
        out[(*m)++] = t->key;
        return;
    }
    down(t->left, d - 1, out, m);
    down(t->right, d - 1, out, m);
}

/* returns the distance from t down to the
   target, or -1 when the target is not under
   t; on the way back up every ancestor adds
   the nodes k steps away that pass through it */
int find(const struct node *t, int target, int k,
         int out[], int *m)
{
    int d;
    const struct node *other;
    if (t == NULL)
        return -1;
    if (t->key == target) {
        down(t, k, out, m);
        return 0;
    }
    d = find(t->left, target, k, out, m);
    other = t->right;
    if (d < 0) {
        d = find(t->right, target, k, out, m);
        other = t->left;
    }
    if (d < 0)
        return -1;
    d = d + 1;
    if (d == k)
        out[(*m)++] = t->key;
    else if (d < k)
        down(other, k - d - 1, out, m);
    return d;
}

/* all keys at distance k from the node with
   key target; returns how many were written */
int distance_k(const struct node *root,
               int target, int k, int out[])
{
    int m = 0;
    find(root, target, k, out, &m);
    return m;
}

int main(void)
{
    int a[] = {10, 4, 15, 2, 7, 12, 18, -1, -1,
               5, 9, -1, -1, -1, 20};
    struct node *t = BUILD(a);
    int out[16];
    int k, m, i;

    for (k = 2; k <= 3; k++) {
        m = distance_k(t, 4, k, out);
        printf("%d steps from 4:", k);
        for (i = 0; i < m; i++)
            printf(" %d", out[i]);
        printf("\n");
    }
    m = distance_k(t, 20, 4, out);
    printf("4 steps from 20:");
    for (i = 0; i < m; i++)
        printf(" %d", out[i]);
    printf("\n");
    free_tree(t);
    return 0;
}
