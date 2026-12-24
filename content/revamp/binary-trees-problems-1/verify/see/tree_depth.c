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

/* nodes on the longest path from the root
   down to a leaf; the empty tree has 0 */
int depth(const struct node *t)
{
    int l, r;
    if (t == NULL)
        return 0;
    l = depth(t->left);
    r = depth(t->right);
    return 1 + (l > r ? l : r);
}

int main(void)
{
    int a[] = {6, 2, 8, 1, 4, -1, 9, -1, -1, 3};
    int one[] = {5};
    struct node *t = BUILD(a);
    struct node *s = BUILD(one);

    printf("depth of the example: %d\n", depth(t));
    printf("one node: %d\n", depth(s));
    printf("empty tree: %d\n", depth(NULL));
    free_tree(t);
    free_tree(s);
    return 0;
}
