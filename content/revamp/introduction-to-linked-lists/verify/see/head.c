#include <stdio.h>
#include <stdlib.h>

struct node {
    int data;
    struct node *next;
};

struct node *new_node(int value)
{
    struct node *n = malloc(sizeof *n);
    if (n == NULL) {
        printf("out of memory\n");
        exit(EXIT_FAILURE);
    }
    n->data = value;
    n->next = NULL;
    return n;
}

/* wrong: head is a copy of the caller's pointer */
void push_copy(struct node *head, int value)
{
    struct node *n = new_node(value);
    n->next = head;
    head = n;                  /* changes the copy; the caller never sees n */
}

/* way 1: return the new head and let the caller store it */
struct node *insert_front(struct node *head, int value)
{
    struct node *n = new_node(value);
    n->next = head;
    return n;
}

/* way 2: receive the address of the caller's head */
void push(struct node **headp, int value)
{
    struct node *n = new_node(value);
    n->next = *headp;
    *headp = n;
}

int main(void)
{
    struct node *head = NULL;
    struct node *p, *next;
    push_copy(head, 10);
    printf("after push_copy(head, 10): head is %s\n", head == NULL ? "NULL" : "not NULL");
    head = insert_front(head, 20);
    push(&head, 30);
    for (p = head; p != NULL; p = p->next)
        printf("%d -> ", p->data);
    printf("NULL\n");
    while (head != NULL) {
        next = head->next;
        free(head);
        head = next;
    }
    return 0;
}
