#include <stdio.h>

struct node {
    int val;
    struct node *next;
};

/* 1 if walking next pointers from head never
   reaches NULL (the chain loops), else 0. */
int has_loop(const struct node *head)
{
    const struct node *slow = head, *fast = head;

    while (fast != NULL && fast->next != NULL) {
        slow = slow->next;
        fast = fast->next->next;
        if (slow == fast)
            return 1;
    }
    return 0;
}

static struct node pool[6] = {
    {4, &pool[1]}, {8, &pool[2]}, {15, &pool[3]},
    {16, &pool[4]}, {23, &pool[5]}, {42, &pool[2]}
};

int main(void)
{
    int r = has_loop(&pool[0]);

    printf("last node links back to 15: %s\n", r ? "loop" : "no loop");
    pool[5].next = NULL;
    r = has_loop(&pool[0]);
    printf("last node links to nothing: %s\n", r ? "loop" : "no loop");
    return 0;
}
