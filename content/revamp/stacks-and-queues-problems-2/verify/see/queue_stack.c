#include <stdio.h>

#define CAP 100

/* A stack built from one queue. The queue is a circular array and we use
   only its enqueue, dequeue, front and size. To push x we enqueue it and
   then rotate every older value behind it, so x sits at the front. */
typedef struct {
    int a[CAP];
    int head;
    int size;
} Queue;

static void enq(Queue *q, int x)
{
    q->a[(q->head + q->size) % CAP] = x;
    q->size++;
}

static int deq(Queue *q)
{
    int x = q->a[q->head];
    q->head = (q->head + 1) % CAP;
    q->size--;
    return x;
}

void st_init(Queue *q)
{
    q->head = 0;
    q->size = 0;
}

void st_push(Queue *q, int x)
{
    int k;
    enq(q, x);
    for (k = 0; k < q->size - 1; k++)
        enq(q, deq(q));
}

/* st_top and st_pop need a non-empty stack */
int st_top(const Queue *q)
{
    return q->a[q->head];
}

int st_pop(Queue *q)
{
    return deq(q);
}

int st_empty(const Queue *q)
{
    return q->size == 0;
}

int main(void)
{
    Queue q;
    st_init(&q);
    st_push(&q, 1);
    st_push(&q, 2);
    st_push(&q, 3);
    printf("top %d\n", st_top(&q));
    st_push(&q, 4);
    printf("pop %d\n", st_pop(&q));
    printf("pop %d\n", st_pop(&q));
    st_push(&q, 5);
    printf("pop %d\n", st_pop(&q));
    printf("pop %d\n", st_pop(&q));
    printf("pop %d\n", st_pop(&q));
    printf("empty %d\n", st_empty(&q));
    return 0;
}
