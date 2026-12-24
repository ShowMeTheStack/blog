#include <stdio.h>
#include <stdlib.h>

struct cell {
    int val;
    struct cell *next;
    struct cell *extra;    /* any cell, or NULL */
};

static struct cell *new_cell(int val)
{
    struct cell *c = malloc(sizeof *c);

    if (c != NULL) {
        c->val = val;
        c->next = NULL;
        c->extra = NULL;
    }
    return c;
}

/* Takes out the copies that were put after the
   cells from head up to (not including) stop. */
static void undo(struct cell *head,
                 struct cell *stop)
{
    struct cell *q = head, *copy;

    while (q != stop) {
        copy = q->next;
        q->next = copy->next;
        free(copy);
        q = q->next;
    }
}

/* A new list with the same values, next and
   extra links, sharing no cell with the old
   one. The old list is unchanged. NULL if
   memory runs out. */
struct cell *copy_extra(struct cell *head)
{
    struct cell *p, *c, *first;

    for (p = head; p != NULL; p = p->next->next) {
        c = new_cell(p->val);
        if (c == NULL) {
            undo(head, p);
            return NULL;
        }
        c->next = p->next;
        p->next = c;
    }
    for (p = head; p != NULL; p = p->next->next)
        p->next->extra = (p->extra != NULL)
                       ? p->extra->next : NULL;
    first = (head != NULL) ? head->next : NULL;
    for (p = head; p != NULL; p = p->next) {
        c = p->next;
        p->next = c->next;
        c->next = (c->next != NULL)
                ? c->next->next : NULL;
    }
    return first;
}

static struct cell orig[5] = {
    {3, &orig[1], &orig[2]}, {8, &orig[2], &orig[0]},
    {5, &orig[3], NULL}, {1, &orig[4], &orig[3]},
    {9, NULL, &orig[1]}
};

static int shared(const struct cell *c)
{
    int i;

    for (i = 0; i < 5; i++)
        if (c == &orig[i])
            return 1;
    return 0;
}

int main(void)
{
    struct cell *copy = copy_extra(orig), *p;
    int any = 0;

    for (p = copy; p != NULL; p = p->next) {
        printf("value %d, extra ", p->val);
        if (p->extra != NULL)
            printf("%d\n", p->extra->val);
        else
            printf("none\n");
        any += shared(p) || shared(p->extra);
    }
    printf("cells shared with the original: %d\n", any);
    for (p = orig; p != NULL; p = p->next)
        printf("%d ", p->val);
    printf("(original still intact)\n");
    while (copy != NULL) {
        p = copy->next;
        free(copy);
        copy = p;
    }
    return 0;
}
