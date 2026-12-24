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

/* the middle node; the second one when the length is even */
struct node *centre_node(struct node *head)
{
    struct node *slow = head, *fast = head;
    while (fast != NULL && fast->next != NULL) {
        slow = slow->next;           /* 1 step */
        fast = fast->next->next;     /* 2 steps */
    }
    return slow;
}

int main(void)
{
    int v6[] = {5, 3, 8, 1, 9, 6}, v5[] = {5, 3, 8, 1, 9};
    struct node *a = build(v6, 6), *b = build(v5, 5);
    print_list("chain:", a);
    printf("centre: %d\n", centre_node(a)->data);
    print_list("chain:", b);
    printf("centre: %d\n", centre_node(b)->data);
    free_list(a);
    free_list(b);
    return 0;
}
