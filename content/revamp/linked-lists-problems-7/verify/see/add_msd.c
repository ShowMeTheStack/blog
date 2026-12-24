#include <stdio.h>
#include <stdlib.h>

struct node {
    int val;
    struct node *next;
};

/* A new node holding val, put in front of next. */
static struct node *push_front(int val,
                               struct node *next)
{
    struct node *n = malloc(sizeof *n);

    if (n != NULL) {
        n->val = val;
        n->next = next;
    }
    return n;
}

static void free_list(struct node *p)
{
    while (p != NULL) {
        struct node *next = p->next;
        free(p);
        p = next;
    }
}

/* Pushes the digits of the chain onto a fresh
   stack (an array, first digit at the bottom).
   Returns the count; *st is NULL if memory runs
   out. */
static int to_stack(const struct node *p, int **st)
{
    const struct node *q;
    int n = 0, i;

    for (q = p; q != NULL; q = q->next)
        n++;
    *st = malloc((n > 0 ? n : 1) * sizeof **st);
    if (*st == NULL)
        return 0;
    for (i = 0; i < n; i++, p = p->next)
        (*st)[i] = p->val;
    return n;
}

/* a and b hold the digits of two numbers, most
   significant digit first. Returns a new chain
   with the digits of the sum in the same form,
   or NULL if memory runs out. The inputs stay
   unchanged. */
struct node *add_msd(const struct node *a,
                     const struct node *b)
{
    struct node *head = NULL, *n;
    int *sa, *sb, na, nb, carry = 0, sum;

    na = to_stack(a, &sa);
    nb = to_stack(b, &sb);
    if (sa == NULL || sb == NULL) {
        free(sa);
        free(sb);
        return NULL;
    }
    while (na > 0 || nb > 0 || carry != 0) {
        sum = carry;
        if (na > 0)
            sum += sa[--na];
        if (nb > 0)
            sum += sb[--nb];
        n = push_front(sum % 10, head);
        if (n == NULL) {
            free_list(head);
            head = NULL;
            break;
        }
        head = n;
        carry = sum / 10;
    }
    free(sa);
    free(sb);
    return head;
}

static unsigned long value(const struct node *p)
{
    unsigned long v = 0;

    for (; p != NULL; p = p->next)
        v = v * 10 + (unsigned long)p->val;
    return v;
}

static void show(const struct node *p)
{
    unsigned long v = value(p);

    for (; p != NULL; p = p->next)
        printf("%d ", p->val);
    printf("is %lu\n", v);
}

static struct node a[4] = {{6, &a[1]}, {9, &a[2]}, {4, &a[3]}, {7, NULL}};
static struct node b[3] = {{3, &b[1]}, {5, &b[2]}, {8, NULL}};

int main(void)
{
    struct node *sum = add_msd(a, b);

    show(a);
    show(b);
    show(sum);
    free_list(sum);
    return 0;
}
