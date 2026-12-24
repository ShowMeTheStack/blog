#include <stdio.h>

struct node {
    int val;
    struct node *next;
};

/* the nodes hold the bits of a number, the first
   node the most significant one; returns the number */
int bits_to_int(const struct node *head)
{
    const struct node *p;
    int value = 0;

    for (p = head; p != NULL; p = p->next)
        value = value * 2 + p->val;
    return value;
}

static void show(const char *label, const struct node *p)
{
    printf("%s", label);
    for (; p != NULL; p = p->next)
        printf(" %d", p->val);
    printf("\n");
}

static struct node pool[6] = {
    {1, &pool[1]}, {0, &pool[2]}, {1, &pool[3]},
    {1, &pool[4]}, {0, &pool[5]}, {1, NULL}
};

static struct node small[4] = {
    {0, &small[1]}, {0, &small[2]}, {1, &small[3]}, {1, NULL}
};

int main(void)
{
    show("bits: ", pool);
    printf("value: %d\n", bits_to_int(pool));
    show("bits: ", small);
    printf("value: %d\n", bits_to_int(small));
    return 0;
}
