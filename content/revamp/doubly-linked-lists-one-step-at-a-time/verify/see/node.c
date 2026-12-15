#include <stdio.h>
#include <stdlib.h>

struct node {
    int data;
    struct node *prev;   /* the node before this one, or NULL */
    struct node *next;   /* the node after this one, or NULL */
};

int main(void) {
    struct node *a = malloc(sizeof *a), *b = malloc(sizeof *b), *c = malloc(sizeof *c);
    struct node *p;
    if (a == NULL || b == NULL || c == NULL) return 1;
    a->data = 10;  a->prev = NULL;  a->next = b;
    b->data = 20;  b->prev = a;     b->next = c;
    c->data = 30;  c->prev = b;     c->next = NULL;

    printf("forwards:");
    for (p = a; p != NULL; p = p->next) printf(" %d", p->data);
    printf("\nbackwards:");
    for (p = c; p != NULL; p = p->prev) printf(" %d", p->data);
    printf("\nb->next->prev == b is %d\n", b->next->prev == b);
    printf("one node takes %lu bytes\n", (unsigned long) sizeof(struct node));
    free(a);  free(b);  free(c);
    return 0;
}
