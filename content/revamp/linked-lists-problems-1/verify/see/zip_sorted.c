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

/* merges two sorted chains into one, reusing the nodes;
   on equal values the node of a goes first */
struct node *zip_sorted(struct node *a,
                        struct node *b)
{
    struct node dummy;
    struct node *tail = &dummy;
    dummy.next = NULL;
    while (a != NULL && b != NULL) {
        if (a->data <= b->data) {
            tail->next = a;
            a = a->next;
        } else {
            tail->next = b;
            b = b->next;
        }
        tail = tail->next;
    }
    tail->next = (a != NULL) ? a : b;   /* the rest, at once */
    return dummy.next;
}

int main(void)
{
    int va[] = {2, 5, 8, 11}, vb[] = {3, 5, 9};
    struct node *a = build(va, 4), *b = build(vb, 3), *z;
    print_list("chain a:", a);
    print_list("chain b:", b);
    z = zip_sorted(a, b);
    print_list("zipped: ", z);
    free_list(z);
    return 0;
}
