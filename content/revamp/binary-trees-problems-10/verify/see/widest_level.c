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

int count(const struct node *t)
{
    return t == NULL ? 0
        : 1 + count(t->left) + count(t->right);
}

/* the widest level, the empty places between
   the first and the last node of a level
   included: positions as in a heap array
   (children of position x at 2x and 2x + 1),
   counted from the first node of each level,
   so they stay small however deep the tree */
int widest_level(const struct node *root)
{
    const struct node **q;
    const struct node *p;
    int *pos;
    int head = 0, tail = 0, best = 0;
    int end, first, w, x, n;
    if (root == NULL)
        return 0;
    n = count(root);
    q = malloc(n * sizeof *q);
    pos = malloc(n * sizeof *pos);
    if (q == NULL || pos == NULL) {
        fprintf(stderr, "out of memory\n");
        exit(1);
    }
    q[tail] = root;
    pos[tail++] = 0;
    while (head < tail) {
        end = tail;             /* one level */
        first = pos[head];
        w = pos[end - 1] - first + 1;
        if (w > best)
            best = w;
        while (head < end) {
            p = q[head];
            x = pos[head] - first;
            head++;
            if (p->left != NULL) {
                q[tail] = p->left;
                pos[tail++] = 2 * x;
            }
            if (p->right != NULL) {
                q[tail] = p->right;
                pos[tail++] = 2 * x + 1;
            }
        }
    }
    free(q);
    free(pos);
    return best;
}

int main(void)
{
    int a[] = {8, 3, 10, 1, 6, -1, 14, -1, 2,
               -1, -1, 13};
    int b[] = {1, 2, 3, 4, -1, -1, 7};
    struct node *t = BUILD(a);
    struct node *u = BUILD(b);

    printf("widest level of the example: %d\n",
           widest_level(t));
    printf("two far apart leaves: %d\n",
           widest_level(u));
    printf("empty tree: %d\n", widest_level(NULL));
    free_tree(t);
    free_tree(u);
    return 0;
}
