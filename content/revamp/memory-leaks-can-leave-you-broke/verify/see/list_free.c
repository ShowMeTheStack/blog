#include <stdio.h>
#include <stdlib.h>

typedef struct Node { int value; struct Node *next; } Node;

void list_free(Node *head) {
    while (head != NULL) {
        Node *next = head->next;       /* read the link first */
        free(head);
        head = next;                   /* the freed node is not touched */
    }
}

int main(void) {
    Node *head = NULL;
    Node *p;
    int i;
    for (i = 1; i <= 3; i++) {
        Node *n = malloc(sizeof *n);
        if (n == NULL) { list_free(head); return 1; }
        n->value = i;
        n->next = head;
        head = n;
    }
    for (p = head; p != NULL; p = p->next) printf("%d ", p->value);
    putchar('\n');
    list_free(head);
    return 0;
}
