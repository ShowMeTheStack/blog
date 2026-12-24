#include <stdio.h>

#define CAP 100

/* A stack that also tells its smallest value in O(1). Next to every value we
   keep low[i], the smallest value among val[0..i]. */
typedef struct {
    int val[CAP];
    int low[CAP];
    int n;
} MinStack;

void ms_init(MinStack *s)
{
    s->n = 0;
}

void ms_push(MinStack *s, int x)
{
    int n = s->n;
    s->val[n] = x;
    if (n == 0 || x < s->low[n - 1])
        s->low[n] = x;
    else
        s->low[n] = s->low[n - 1];
    s->n++;
}

/* ms_pop, ms_top and ms_min need a non-empty stack */
int ms_pop(MinStack *s)
{
    return s->val[--s->n];
}

int ms_top(const MinStack *s)
{
    return s->val[s->n - 1];
}

int ms_min(const MinStack *s)
{
    return s->low[s->n - 1];
}

int main(void)
{
    MinStack s;
    ms_init(&s);
    ms_push(&s, 5);
    ms_push(&s, 3);
    ms_push(&s, 7);
    ms_push(&s, 3);
    printf("min %d\n", ms_min(&s));
    printf("pop %d\n", ms_pop(&s));
    printf("min %d\n", ms_min(&s));
    printf("pop %d\n", ms_pop(&s));
    printf("min %d\n", ms_min(&s));
    printf("pop %d\n", ms_pop(&s));
    printf("min %d\n", ms_min(&s));
    printf("top %d\n", ms_top(&s));
    return 0;
}
