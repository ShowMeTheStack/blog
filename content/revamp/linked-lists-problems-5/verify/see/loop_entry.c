#include <stdio.h>

struct node {
    int val;
    struct node *next;
};

/* The first node of the loop, or NULL when the
   chain ends. */
struct node *loop_entry(struct node *head)
{
    struct node *slow = head, *fast = head;

    while (fast != NULL && fast->next != NULL) {
        slow = slow->next;
        fast = fast->next->next;
        if (slow == fast) {
            slow = head;
            while (slow != fast) {
                slow = slow->next;
                fast = fast->next;
            }
            return slow;
        }
    }
    return NULL;
}

static struct node pool[7] = {
    {3, &pool[1]}, {8, &pool[2]}, {1, &pool[3]},
    {6, &pool[4]}, {9, &pool[5]}, {4, &pool[6]},
    {7, &pool[2]}
};

int main(void)
{
    struct node *e = loop_entry(&pool[0]);

    if (e != NULL)
        printf("loop starts at node %d, value %d\n", (int)(e - pool), e->val);
    else
        printf("no loop\n");
    pool[6].next = NULL;
    e = loop_entry(&pool[0]);
    if (e != NULL)
        printf("loop starts at node %d, value %d\n", (int)(e - pool), e->val);
    else
        printf("no loop\n");
    return 0;
}
