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

/* turns every arrow round; returns the new head */
struct node *reverse_chain(struct node *head)
{
    struct node *prev = NULL, *curr = head, *next;
    while (curr != NULL) {
        next = curr->next;   /* save the rest */
        curr->next = prev;   /* turn the arrow */
        prev = curr;         /* step forward */
        curr = next;
    }
    return prev;
}

int main(void)
{
    int v[] = {6, 2, 9, 4, 7};
    struct node *head = build(v, 5);
    print_list("chain:   ", head);
    head = reverse_chain(head);
    print_list("reversed:", head);
    free_list(head);
    return 0;
}
