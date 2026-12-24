#include <stdio.h>

struct node {
    int val;
    struct node *next;
};

/* Joins two sorted lists into one sorted list.
   On equal values the node of a goes first, so
   the sort stays stable. */
static struct node *merge(struct node *a,
                          struct node *b)
{
    struct node dummy, *tail = &dummy;

    while (a != NULL && b != NULL) {
        if (b->val < a->val) {
            tail->next = b;
            b = b->next;
        } else {
            tail->next = a;
            a = a->next;
        }
        tail = tail->next;
    }
    tail->next = (a != NULL) ? a : b;
    return dummy.next;
}

/* Merge sort on a list: cut in the middle, sort
   both halves, merge. Only links change, no node
   is copied. */
struct node *sort_list(struct node *head)
{
    struct node *slow = head, *fast, *second;

    if (head == NULL || head->next == NULL)
        return head;
    fast = head->next;
    while (fast != NULL && fast->next != NULL) {
        slow = slow->next;
        fast = fast->next->next;
    }
    second = slow->next;
    slow->next = NULL;
    head = sort_list(head);
    second = sort_list(second);
    return merge(head, second);
}

static void show(const struct node *p)
{
    for (; p != NULL; p = p->next)
        printf("%d ", p->val);
    printf("\n");
}

static struct node pool[6] = {
    {29, &pool[1]}, {7, &pool[2]}, {41, &pool[3]},
    {3, &pool[4]}, {18, &pool[5]}, {12, NULL}
};

int main(void)
{
    struct node *head = &pool[0];

    show(head);
    head = sort_list(head);
    show(head);
    return 0;
}
