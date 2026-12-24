#include <stdio.h>

struct node {
    int val;
    struct node *next;
};

static struct node *reverse(struct node *head)
{
    struct node *prev = NULL;

    while (head != NULL) {
        struct node *next = head->next;
        head->next = prev;
        prev = head;
        head = next;
    }
    return prev;
}

/* 1 if the values read the same from both ends.
   The list is left exactly as it was found. */
int is_mirror(struct node *head)
{
    struct node *slow = head, *fast = head;
    struct node *half, *p, *q;
    int same;

    if (head == NULL)
        return 1;
    while (fast->next != NULL &&
           fast->next->next != NULL) {
        slow = slow->next;
        fast = fast->next->next;
    }
    half = reverse(slow->next);
    p = head;
    q = half;
    while (q != NULL && p->val == q->val) {
        p = p->next;
        q = q->next;
    }
    same = (q == NULL);
    slow->next = reverse(half);
    return same;
}

static void show(const struct node *p)
{
    for (; p != NULL; p = p->next)
        printf("%d ", p->val);
}

static struct node pool[5] = {
    {3, &pool[1]}, {8, &pool[2]}, {6, &pool[3]},
    {8, &pool[4]}, {3, NULL}
};

int main(void)
{
    int r;

    show(pool);
    r = is_mirror(pool);
    printf("-> %s\n", r ? "mirror" : "not a mirror");
    pool[3].val = 7;
    show(pool);
    r = is_mirror(pool);
    printf("-> %s\n", r ? "mirror" : "not a mirror");
    show(pool);
    printf("(list unchanged)\n");
    return 0;
}
