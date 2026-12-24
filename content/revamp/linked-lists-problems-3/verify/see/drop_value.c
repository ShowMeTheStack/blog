#include <stdio.h>
#include <stdlib.h>

struct node {
    int val;
    struct node *next;
};

/* a chain holding v[0], v[1], ..., v[n-1] */
static struct node *build(const int v[], int n)
{
    struct node *head = NULL, *p;
    int i;

    for (i = n - 1; i >= 0; i--) {
        p = malloc(sizeof *p);
        if (p == NULL)
            exit(1);
        p->val = v[i];
        p->next = head;
        head = p;
    }
    return head;
}

static void print_list(const char *label, const struct node *p)
{
    printf("%s", label);
    for (; p != NULL; p = p->next)
        printf(" %d", p->val);
    printf("\n");
}

static void free_list(struct node *p)
{
    struct node *next;

    while (p != NULL) {
        next = p->next;
        free(p);
        p = next;
    }
}

/* removes and frees every node holding x; returns
   the new head, NULL when no node is left */
struct node *drop_value(struct node *head, int x)
{
    struct node dummy;
    struct node *prev = &dummy, *gone;

    dummy.next = head;
    while (prev->next != NULL) {
        if (prev->next->val == x) {
            gone = prev->next;
            prev->next = gone->next;
            free(gone);
        } else {
            prev = prev->next;
        }
    }
    return dummy.next;
}

int main(void)
{
    int v[] = {6, 1, 6, 6, 3, 6};
    struct node *head = build(v, 6);

    print_list("chain:    ", head);
    head = drop_value(head, 6);
    print_list("without 6:", head);
    free_list(head);
    return 0;
}
