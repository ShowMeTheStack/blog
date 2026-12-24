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
struct node *reverse(struct node *p)
{
    struct node *prev = NULL, *next;
    while (p != NULL) {
        next = p->next;
        p->next = prev;
        prev = p;
        p = next;
    }
    return prev;
}

/* first, last, second, second last, ...; the same
   nodes, relinked; returns the head */
struct node *weave_halves(struct node *head)
{
    struct node *slow = head, *fast = head;
    struct node *a, *b, *an, *bn;
    if (head == NULL)
        return NULL;
    while (fast->next != NULL
           && fast->next->next != NULL) {
        slow = slow->next;        /* 1. find the middle */
        fast = fast->next->next;
    }
    b = reverse(slow->next);      /* 2. second half, */
    slow->next = NULL;            /*    cut and reversed */
    a = head;
    while (b != NULL) {           /* 3. weave */
        an = a->next;
        bn = b->next;
        a->next = b;
        b->next = an;
        a = an;
        b = bn;
    }
    return head;
}

int main(void)
{
    int v[] = {10, 20, 30, 40, 50, 60, 70};
    struct node *head = build(v, 7);
    print_list("chain: ", head);
    head = weave_halves(head);
    print_list("woven: ", head);
    free_list(head);
    return 0;
}
