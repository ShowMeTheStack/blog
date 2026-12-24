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

/* nodes on the shortest path from the root
   down to a LEAF; the empty tree has 0 */
int min_depth(const struct node *t)
{
    int l, r;
    if (t == NULL)
        return 0;
    if (t->left == NULL)
        return 1 + min_depth(t->right);
    if (t->right == NULL)
        return 1 + min_depth(t->left);
    l = min_depth(t->left);
    r = min_depth(t->right);
    return 1 + (l < r ? l : r);
}

/* the tempting wrong copy of depth(): an empty
   side answers 0 and wins the minimum */
int min_depth_wrong(const struct node *t)
{
    int l, r;
    if (t == NULL)
        return 0;
    l = min_depth_wrong(t->left);
    r = min_depth_wrong(t->right);
    return 1 + (l < r ? l : r);
}

int count(const struct node *t)
{
    return t == NULL ? 0
        : 1 + count(t->left) + count(t->right);
}

/* level by level: stop at the first leaf */
int min_depth_bfs(struct node *root)
{
    struct node **queue;
    struct node *p;
    int head = 0, tail = 0, level = 0;
    int end, found = 0;
    if (root == NULL)
        return 0;
    queue = malloc(count(root) * sizeof *queue);
    if (queue == NULL) {
        fprintf(stderr, "out of memory\n");
        exit(1);
    }
    queue[tail++] = root;
    while (found == 0) {
        level++;
        end = tail;
        while (head < end && found == 0) {
            p = queue[head++];
            if (p->left == NULL && p->right == NULL)
                found = level;
            if (p->left != NULL)
                queue[tail++] = p->left;
            if (p->right != NULL)
                queue[tail++] = p->right;
        }
    }
    free(queue);
    return found;
}

int main(void)
{
    int a[] = {4, 2, 7, -1, 3, 5, 8};
    int two[] = {1, 2};
    struct node *t = BUILD(a);
    struct node *u = BUILD(two);
    int d, b, w;

    d = min_depth(t);
    b = min_depth_bfs(t);
    w = min_depth_wrong(t);
    printf("example: min depth %d, bfs %d, "
           "wrong copy %d\n", d, b, w);
    d = min_depth(u);
    w = min_depth_wrong(u);
    printf("root 1 with left child 2: min depth "
           "%d, wrong copy %d\n", d, w);
    printf("empty tree: %d\n", min_depth(NULL));
    free_tree(t);
    free_tree(u);
    return 0;
}
