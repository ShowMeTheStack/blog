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

/* straighten the tree, in place, into a
   chain hanging to the right, in preorder:
   at every node, hang the right subtree
   under the LAST (rightmost) node of the
   left subtree, then move the whole left
   subtree over to the right */
void flatten(struct node *root)
{
    struct node *cur = root;
    struct node *last;
    while (cur != NULL) {
        if (cur->left != NULL) {
            last = cur->left;
            while (last->right != NULL)
                last = last->right;
            last->right = cur->right;
            cur->right = cur->left;
            cur->left = NULL;
        }
        cur = cur->right;
    }
}

void print_preorder(const struct node *t)
{
    if (t == NULL)
        return;
    printf(" %d", t->key);
    print_preorder(t->left);
    print_preorder(t->right);
}

int main(void)
{
    int a[] = {6, 3, 8, 1, 4, 7, 9, -1, 2};
    struct node *t = BUILD(a);
    const struct node *p;
    int lefts = 0;

    printf("preorder before:");
    print_preorder(t);
    flatten(t);
    printf("\nchain after:    ");
    for (p = t; p != NULL; p = p->right) {
        printf(" %d", p->key);
        if (p->left != NULL)
            lefts++;
    }
    printf("\nleft pointers still set: %d\n", lefts);
    free_tree(t);
    return 0;
}
