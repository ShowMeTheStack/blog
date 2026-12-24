#include <stdio.h>

struct node {
    int val;
    struct node *next;
};

/* Swaps the nodes 2 by 2 (positions 1 and 2, 3 and 4, ...).
   An odd node at the end stays where it is.
   Moves the nodes, not the values. Returns the new head. */
struct node *swap_pairs(struct node *head)
{
    struct node dummy, *before = &dummy;
    struct node *first, *second;

    dummy.next = head;
    while (before->next != NULL
           && before->next->next != NULL) {
        first = before->next;
        second = first->next;
        first->next = second->next;
        second->next = first;
        before->next = second;
        before = first;
    }
    return dummy.next;
}

static void show(const struct node *p)
{
    for (; p != NULL; p = p->next)
        printf("%d ", p->val);
    printf("\n");
}

static struct node pool[5] = {
    {10, &pool[1]}, {20, &pool[2]}, {30, &pool[3]},
    {40, &pool[4]}, {50, NULL}
};

int main(void)
{
    struct node *head = &pool[0];

    show(head);
    head = swap_pairs(head);
    show(head);
    return 0;
}
