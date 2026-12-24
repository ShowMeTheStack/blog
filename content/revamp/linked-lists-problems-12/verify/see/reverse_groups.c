#include <stdio.h>

struct node {
    int val;
    struct node *next;
};

/* Reverses the list k nodes at a time, from the front.
   Fewer than k nodes left at the end stay as they are.
   k >= 1. Moves the nodes, not the values. Returns the new head. */
struct node *reverse_groups(struct node *head, int k)
{
    struct node dummy, *before = &dummy;
    struct node *cur, *moved, *probe;
    int i;

    dummy.next = head;
    for (;;) {
        probe = before->next;
        for (i = 0; i < k && probe != NULL; i++)
            probe = probe->next;
        if (i < k)
            break;
        cur = before->next;
        for (i = 1; i < k; i++) {
            moved = cur->next;
            cur->next = moved->next;
            moved->next = before->next;
            before->next = moved;
        }
        before = cur;
    }
    return dummy.next;
}

static void show(const struct node *p)
{
    for (; p != NULL; p = p->next)
        printf("%d ", p->val);
    printf("\n");
}

static struct node pool[7] = {
    {10, &pool[1]}, {20, &pool[2]}, {30, &pool[3]},
    {40, &pool[4]}, {50, &pool[5]}, {60, &pool[6]},
    {70, NULL}
};

int main(void)
{
    struct node *head = &pool[0];

    show(head);
    head = reverse_groups(head, 3);
    show(head);
    return 0;
}
