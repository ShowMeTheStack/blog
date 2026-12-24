#include <stdio.h>
#include <stdlib.h>

struct node {
    int data;
    struct node *next;
};

/* a chain holding v[0], v[1], ..., v[n-1] */
struct node *build(const int v[], int n)
{
    struct node *head = NULL, *p;
    int i;
    for (i = n - 1; i >= 0; i--) {
        p = malloc(sizeof *p);
        if (p == NULL)
            exit(1);
        p->data = v[i];
        p->next = head;
        head = p;
    }
    return head;
}

void print_list(const char *label, const struct node *p)
{
    printf("%s", label);
    for (; p != NULL; p = p->next)
        printf(" %d", p->data);
    printf("\n");
}

void free_list(struct node *p)
{
    struct node *next;
    while (p != NULL) {
        next = p->next;
        free(p);
        p = next;
    }
}

/* removes the nodes of a at positions lo..hi (counted
   from 0, 0 <= lo <= hi < length) and puts the whole
   chain b in their place; b's nodes are reused;
   returns the head of the result */
struct node *splice_list(struct node *a, int lo,
                         int hi, struct node *b)
{
    struct node dummy, *prev = &dummy, *p, *q, *tail;
    int i;
    dummy.next = a;
    for (i = 0; i < lo; i++)      /* node before lo */
        prev = prev->next;
    p = prev->next;
    for (i = lo; i <= hi; i++) {  /* free lo..hi */
        q = p->next;
        free(p);
        p = q;
    }                             /* p: after hi */
    if (b == NULL) {
        prev->next = p;           /* nothing to add */
        return dummy.next;
    }
    tail = b;
    while (tail->next != NULL)    /* last node of b */
        tail = tail->next;
    prev->next = b;               /* splice b in */
    tail->next = p;
    return dummy.next;
}

int main(void)
{
    int va[] = {4, 8, 15, 16, 23, 42};
    int vb[] = {70, 71, 72};
    struct node *a = build(va, 6), *b = build(vb, 3);
    print_list("chain a:", a);
    print_list("chain b:", b);
    a = splice_list(a, 2, 3, b);
    print_list("spliced:", a);
    free_list(a);
    return 0;
}
