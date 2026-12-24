#include <stdio.h>

struct node {
    int val;
    struct node *next;
};

/* Groups of 1, 2, 3 ... nodes from the head; the
   last group holds whatever is left. Every group
   with an even number of nodes is reversed in
   place. Returns the head. */
struct node *reverse_even_groups(
    struct node *head)
{
    struct node dummy, *before = &dummy;
    struct node *last, *cur, *moved;
    int k, len, i;

    dummy.next = head;
    for (k = 1; before->next != NULL; k++) {
        last = before;
        for (len = 0; len < k; len++) {
            if (last->next == NULL)
                break;
            last = last->next;
        }
        if (len % 2 == 1) {
            before = last;
            continue;
        }
        cur = before->next;
        for (i = 1; i < len; i++) {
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

static struct node pool[8] = {
    {5, &pool[1]}, {9, &pool[2]}, {2, &pool[3]},
    {10, &pool[4]}, {12, &pool[5]}, {16, &pool[6]},
    {8, &pool[7]}, {3, NULL}
};

int main(void)
{
    struct node *head = &pool[0];

    show(head);
    head = reverse_even_groups(head);
    show(head);
    return 0;
}
