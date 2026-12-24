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

/* moves the last k nodes to the front, k >= 0;
   returns the new head */
struct node *rotate_right(struct node *head,
                          int k)
{
    struct node *last = head, *cut;
    int n = 1, i;
    if (head == NULL || head->next == NULL)
        return head;
    while (last->next != NULL) {  /* count, find last */
        last = last->next;
        n++;
    }
    k = k % n;                    /* n turns = no turn */
    if (k == 0)
        return head;
    cut = head;                   /* the new last node */
    for (i = 1; i < n - k; i++)
        cut = cut->next;
    last->next = head;            /* close the ring */
    head = cut->next;             /* new head */
    cut->next = NULL;             /* open the ring */
    return head;
}

int main(void)
{
    int v[] = {2, 7, 1, 8, 4};
    struct node *head = build(v, 5);
    print_list("chain:        ", head);
    head = rotate_right(head, 2);
    print_list("rotated by 2: ", head);
    head = rotate_right(head, 8);
    print_list("then by 8:    ", head);
    free_list(head);
    return 0;
}
