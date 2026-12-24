#include <stdio.h>

struct node {
    int val;
    struct node *next;
};

/* Removes the n-th node counted from the end
   (n = 1 is the last node). Returns the new
   head. If there are fewer than n nodes,
   nothing changes. */
struct node *drop_nth_from_end(struct node *head,
                               int n)
{
    struct node dummy;
    struct node *lead = &dummy, *lag = &dummy;
    int i;

    if (n < 1)
        return head;
    dummy.next = head;
    for (i = 0; i < n; i++) {
        lead = lead->next;
        if (lead == NULL)
            return head;
    }
    while (lead->next != NULL) {
        lead = lead->next;
        lag = lag->next;
    }
    lag->next = lag->next->next;
    return dummy.next;
}

static void show(const struct node *p)
{
    for (; p != NULL; p = p->next)
        printf("%d ", p->val);
    printf("\n");
}

static struct node pool[6] = {
    {11, &pool[1]}, {22, &pool[2]}, {33, &pool[3]},
    {44, &pool[4]}, {55, &pool[5]}, {66, NULL}
};

int main(void)
{
    struct node *head = &pool[0];

    show(head);
    head = drop_nth_from_end(head, 2);
    show(head);
    head = drop_nth_from_end(head, 5);
    show(head);
    return 0;
}
