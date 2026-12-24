#include <stdio.h>
#include <stdlib.h>

struct node {
    int val;
    struct node *next;
};

static struct node *new_node(int val)
{
    struct node *n = malloc(sizeof *n);

    if (n != NULL) {
        n->val = val;
        n->next = NULL;
    }
    return n;
}

void free_list(struct node *p)
{
    while (p != NULL) {
        struct node *next = p->next;
        free(p);
        p = next;
    }
}

/* a and b hold the digits of two numbers, least
   significant digit first. Returns a new list
   with the digits of the sum, or NULL if memory
   runs out. */
struct node *add_digits(const struct node *a,
                        const struct node *b)
{
    struct node dummy, *tail = &dummy, *n;
    int carry = 0, sum;

    dummy.next = NULL;
    while (a != NULL || b != NULL || carry != 0) {
        sum = carry;
        if (a != NULL) {
            sum += a->val;
            a = a->next;
        }
        if (b != NULL) {
            sum += b->val;
            b = b->next;
        }
        n = new_node(sum % 10);
        if (n == NULL) {
            free_list(dummy.next);
            return NULL;
        }
        tail->next = n;
        tail = n;
        carry = sum / 10;
    }
    return dummy.next;
}

static unsigned long value(const struct node *p)
{
    unsigned long v = 0, place = 1;

    for (; p != NULL; p = p->next) {
        v += (unsigned long)p->val * place;
        place *= 10;
    }
    return v;
}

static void show(const struct node *p)
{
    unsigned long v = value(p);

    for (; p != NULL; p = p->next)
        printf("%d ", p->val);
    printf("is %lu\n", v);
}

static struct node a[3] = {{9, &a[1]}, {9, &a[2]}, {1, NULL}};
static struct node b[2] = {{5, &b[1]}, {9, NULL}};

int main(void)
{
    struct node *sum = add_digits(a, b);

    show(a);
    show(b);
    show(sum);
    free_list(sum);
    return 0;
}
