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

/* in a sorted chain keep the first node of every
   run of equal values; returns the head */
struct node *keep_one(struct node *head)
{
    struct node *p = head, *dup;
    while (p != NULL && p->next != NULL) {
        if (p->next->data == p->data) {
            dup = p->next;
            p->next = dup->next;   /* unlink the copy */
            free(dup);
        } else {
            p = p->next;           /* differs: move on */
        }
    }
    return head;
}

int main(void)
{
    int v[] = {2, 2, 4, 7, 7, 7, 9};
    struct node *head = build(v, 7);
    print_list("sorted chain:", head);
    head = keep_one(head);
    print_list("one of each: ", head);
    free_list(head);
    return 0;
}
