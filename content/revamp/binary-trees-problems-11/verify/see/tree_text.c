#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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

/* write t as text after out[]: preorder, one
   token per node, # for every empty subtree,
   a comma after each token; returns the
   number of characters written */
int write_tree(const struct node *t,
               char *out)
{
    int n;
    if (t == NULL)
        return sprintf(out, "#,");
    n = sprintf(out, "%d,", t->key);
    n += write_tree(t->left, out + n);
    n += write_tree(t->right, out + n);
    return n;
}

/* the whole tree as one text (no comma at
   the end); out[] needs 14 n + 2 characters
   for n nodes */
void to_text(const struct node *t,
             char *out)
{
    int n = write_tree(t, out);
    out[n - 1] = '\0';
}

/* read one tree from the text at *p and move
   *p past it (and past the comma after it) */
struct node *read_tree(const char **p)
{
    struct node *t;
    char *end;
    if (**p == '#') {
        *p += 1;
        if (**p == ',')
            *p += 1;
        return NULL;
    }
    t = new_node((int)strtol(*p, &end, 10));
    *p = end;
    if (**p == ',')
        *p += 1;
    t->left = read_tree(p);
    t->right = read_tree(p);
    return t;
}

struct node *from_text(const char *s)
{
    return read_tree(&s);
}

int main(void)
{
    struct node *t = new_node(12);
    struct node *copy;
    char text[80], again[80];

    t->left = new_node(-5);
    t->left->left = new_node(1);
    t->right = new_node(20);
    t->right->right = new_node(25);
    to_text(t, text);
    printf("text: %s\n", text);
    copy = from_text(text);
    to_text(copy, again);
    printf("rebuilt and written again: %s\n",
           strcmp(text, again) == 0 ? "the same text"
                                    : "different");
    to_text(NULL, text);
    printf("the empty tree: %s\n", text);
    free_tree(t);
    free_tree(copy);
    return 0;
}
