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

/* nodes on the longest chain from t down;
   the empty tree has 0 (the height from d31) */
int height(const struct node *t)
{
    int l, r;
    if (t == NULL)
        return 0;
    l = height(t->left);
    r = height(t->right);
    return 1 + (l > r ? l : r);
}

/* returns the distance from t down to the start
   node, or -1 when start is not under t; *best
   keeps the farthest distance seen so far */
int spread(const struct node *t, int start,
           int *best)
{
    int d, far;
    const struct node *other;
    if (t == NULL)
        return -1;
    if (t->key == start) {
        far = height(t) - 1;
        if (far > *best)
            *best = far;
        return 0;
    }
    d = spread(t->left, start, best);
    other = t->right;
    if (d < 0) {
        d = spread(t->right, start, best);
        other = t->left;
    }
    if (d < 0)
        return -1;
    d = d + 1;
    far = d + height(other);
    if (far > *best)
        *best = far;
    return d;
}

/* minutes until every node is reached, when
   the start node is reached at minute 0 and
   each minute every reached node reaches its
   neighbours (parent and children) */
int spread_time(const struct node *root, int start)
{
    int best = 0;
    spread(root, start, &best);
    return best;
}

int main(void)
{
    int a[] = {10, 4, 15, 2, 7, 12, 18, -1, -1,
               5, 9, -1, -1, -1, 20};
    struct node *t = BUILD(a);

    printf("start 7: %d minutes\n", spread_time(t, 7));
    printf("start 10 (the root): %d minutes\n",
           spread_time(t, 10));
    printf("start 20 (a leaf): %d minutes\n",
           spread_time(t, 20));
    free_tree(t);
    return 0;
}
