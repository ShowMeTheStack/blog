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

/* sorted chain: removes every value that appears
   more than once, all its copies; returns the head */
struct node *drop_repeated(struct node *head)
{
    struct node dummy, *prev = &dummy, *p = head, *q;
    dummy.next = head;
    while (p != NULL) {
        if (p->next != NULL
            && p->next->data == p->data) {
            int v = p->data;      /* a run of v */
            while (p != NULL && p->data == v) {
                q = p->next;
                free(p);
                p = q;
            }
            prev->next = p;       /* drop the run */
        } else {
            prev = p;             /* keep p */
            p = p->next;
        }
    }
    return dummy.next;
}

int main(void)
{
    int v[] = {2, 3, 3, 5, 7, 7, 7, 9};
    struct node *head = build(v, 8);
    print_list("sorted chain: ", head);
    head = drop_repeated(head);
    print_list("once only:    ", head);
    free_list(head);
    return 0;
}
