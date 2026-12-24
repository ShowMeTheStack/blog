#include <stdio.h>

struct node {
    int val;
    struct node *next;
};

/* Removes the value of node p from the chain when
   only p is known (no head) and p is not the last
   node: p takes over the value of its next node,
   and that next node is unlinked. O(1). */
void delete_given(struct node *p)
{
    struct node *gone = p->next;

    p->val = gone->val;
    p->next = gone->next;
}

static void show(const struct node *p)
{
    for (; p != NULL; p = p->next)
        printf("%d ", p->val);
    printf("\n");
}

static struct node pool[5] = {
    {12, &pool[1]}, {7, &pool[2]}, {25, &pool[3]},
    {3, &pool[4]}, {18, NULL}
};

int main(void)
{
    show(&pool[0]);
    delete_given(&pool[2]);     /* the node holding 25 */
    show(&pool[0]);
    delete_given(&pool[2]);     /* it now holds 3, one before the last */
    show(&pool[0]);
    return 0;
}
