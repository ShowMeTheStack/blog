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

/* nodes at positions 1, 3, 5, ... first, then the
   nodes at positions 2, 4, 6, ...; each group keeps
   its old order; the same nodes, relinked */
struct node *odd_even_group(struct node *head)
{
    struct node *odd, *even, *even_head;
    if (head == NULL)
        return NULL;
    odd = head;
    even = even_head = head->next;
    while (even != NULL && even->next != NULL) {
        odd->next = even->next;   /* skip over even */
        odd = odd->next;
        even->next = odd->next;   /* skip over odd */
        even = even->next;
    }
    odd->next = even_head;        /* join the groups */
    return head;
}

int main(void)
{
    int v[] = {5, 3, 8, 1, 9, 6, 7};
    struct node *head = build(v, 7);
    print_list("chain:    ", head);
    head = odd_even_group(head);
    print_list("regrouped:", head);
    free_list(head);
    return 0;
}
