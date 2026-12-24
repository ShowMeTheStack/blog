#include <stdio.h>
#include <stdlib.h>

#ifndef TREE_DEFS
#define TREE_DEFS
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

void free_tree(struct node *t)
{
    if (t == NULL)
        return;
    free_tree(t->left);
    free_tree(t->right);
    free(t);
}

void print_preorder(const struct node *t)
{
    if (t == NULL)
        return;
    printf(" %d", t->key);
    print_preorder(t->left);
    print_preorder(t->right);
}

void print_inorder(const struct node *t)
{
    if (t == NULL)
        return;
    print_inorder(t->left);
    printf(" %d", t->key);
    print_inorder(t->right);
}

int height(const struct node *t)
{
    int hl, hr;
    if (t == NULL)
        return 0;
    hl = height(t->left);
    hr = height(t->right);
    return 1 + (hl > hr ? hl : hr);
}
#endif

#ifndef LIST_DEFS
#define LIST_DEFS
/* a singly linked list of the sorted keys */
struct lnode {
    int data;
    struct lnode *next;
};

/* a chain holding v[0], v[1], ..., v[n-1] */
struct lnode *build_list(const int v[], int n)
{
    struct lnode *head = NULL, *p;
    int i;
    for (i = n - 1; i >= 0; i--) {
        p = malloc(sizeof *p);
        if (p == NULL) {
            perror("malloc");
            exit(EXIT_FAILURE);
        }
        p->data = v[i];
        p->next = head;
        head = p;
    }
    return head;
}

void print_list(const struct lnode *p)
{
    for (; p != NULL; p = p->next)
        printf(" %d", p->data);
    printf("\n");
}

void free_list(struct lnode *p)
{
    struct lnode *next;
    while (p != NULL) {
        next = p->next;
        free(p);
        p = next;
    }
}

int list_length(const struct lnode *p)
{
    int n = 0;
    for (; p != NULL; p = p->next)
        n++;
    return n;
}
#endif

/* Builds the balanced tree of the next count
   list nodes, in the order of the list: first
   the left part, then the node at *cur becomes
   the root and *cur moves on, then the right
   part. The tree's in-order IS the list. */
static struct node *grow(struct lnode **cur,
                         int count)
{
    struct node *left, *root;
    int nleft, nright;
    if (count == 0)
        return NULL;
    nleft = (count - 1) / 2;
    nright = count - 1 - nleft;
    left = grow(cur, nleft);
    root = new_node((*cur)->data);
    *cur = (*cur)->next;
    root->left = left;
    root->right = grow(cur, nright);
    return root;
}

/* A height balanced search tree holding the
   keys of a sorted list, in one pass. */
struct node *list_to_bst(struct lnode *head)
{
    struct lnode *cur = head;
    return grow(&cur, list_length(head));
}

int main(void)
{
    int v[] = {3, 7, 10, 15, 22, 30};
    struct lnode *list = build_list(v, 6);
    struct node *root;

    printf("list:");
    print_list(list);
    root = list_to_bst(list);
    printf("preorder:");
    print_preorder(root);
    printf("\ninorder:");
    print_inorder(root);
    printf("\nheight %d\n", height(root));
    free_tree(root);
    free_list(list);
    return 0;
}
