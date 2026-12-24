#include <stdio.h>

struct node {
    int val;
    struct node *next;
};

/* Reverses the nodes at positions left..right
   (counted from 1; 1 <= left <= right <= length).
   Returns the new head. */
struct node *reverse_between(struct node *head,
                             int left, int right)
{
    struct node dummy, *before = &dummy;
    struct node *cur, *moved;
    int i;

    dummy.next = head;
    for (i = 1; i < left; i++)
        before = before->next;
    cur = before->next;
    for (i = left; i < right; i++) {
        moved = cur->next;
        cur->next = moved->next;
        moved->next = before->next;
        before->next = moved;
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
    head = reverse_between(head, 3, 6);
    show(head);
    return 0;
}
