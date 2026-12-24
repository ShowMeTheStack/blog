#include <stdio.h>

struct node {
    int val;
    struct node *next;
};

/* The first node both chains share, or NULL.
   Each pointer walks its own chain, then the
   other one. */
struct node *chain_meet(struct node *a,
                        struct node *b)
{
    struct node *p = a, *q = b;

    while (p != q) {
        p = (p != NULL) ? p->next : b;
        q = (q != NULL) ? q->next : a;
    }
    return p;
}

static struct node pool[6] = {
    {3, &pool[1]}, {6, &pool[2]}, {9, &pool[4]},
    {15, &pool[4]}, {20, &pool[5]}, {25, NULL}
};

static void report(const struct node *m)
{
    if (m != NULL)
        printf("meet at node %d, value %d\n", (int)(m - pool), m->val);
    else
        printf("no meeting node\n");
}

int main(void)
{
    struct node *m = chain_meet(&pool[0], &pool[3]);

    report(m);
    pool[2].next = NULL;
    m = chain_meet(&pool[0], &pool[3]);
    report(m);
    return 0;
}
