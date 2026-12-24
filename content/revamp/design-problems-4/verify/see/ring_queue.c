#include <stdio.h>
#include <stdlib.h>

/* A queue of at most cap numbers kept in a
   ring: a[head] is the front, the count
   values after it (wrapping at cap) follow. */
typedef struct {
    int *a;
    int cap, head, count;
} Ring;

void ring_init(Ring *q, int cap)
{
    q->a = (int *)malloc(
        (size_t)cap * sizeof(int));
    if (q->a == NULL) exit(1);
    q->cap = cap;
    q->head = 0;
    q->count = 0;
}

int ring_empty(const Ring *q)
{
    return q->count == 0;
}

int ring_full(const Ring *q)
{
    return q->count == q->cap;
}

/* 1 if x went in, 0 if the ring was full */
int ring_enqueue(Ring *q, int x)
{
    int slot;
    if (q->count == q->cap)
        return 0;
    slot = (q->head + q->count) % q->cap;
    q->a[slot] = x;
    q->count++;
    return 1;
}

/* 1 if the front left, 0 if it was empty */
int ring_dequeue(Ring *q)
{
    if (q->count == 0)
        return 0;
    q->head = (q->head + 1) % q->cap;
    q->count--;
    return 1;
}

/* the front value, or -1 when empty */
int ring_front(const Ring *q)
{
    if (q->count == 0)
        return -1;
    return q->a[q->head];
}

/* the back value, or -1 when empty */
int ring_rear(const Ring *q)
{
    int slot;
    if (q->count == 0)
        return -1;
    slot = (q->head + q->count - 1)
           % q->cap;
    return q->a[slot];
}

void ring_free(Ring *q)
{
    free(q->a);
}

int main(void)
{
    Ring q;
    ring_init(&q, 4);
    printf("enqueue 10 -> %d\n", ring_enqueue(&q, 10));
    printf("enqueue 20 -> %d\n", ring_enqueue(&q, 20));
    printf("enqueue 30 -> %d\n", ring_enqueue(&q, 30));
    printf("dequeue -> %d\n", ring_dequeue(&q));
    printf("enqueue 40 -> %d\n", ring_enqueue(&q, 40));
    printf("enqueue 50 -> %d\n", ring_enqueue(&q, 50));
    printf("enqueue 60 -> %d\n", ring_enqueue(&q, 60));
    printf("front -> %d\n", ring_front(&q));
    printf("rear -> %d\n", ring_rear(&q));
    printf("full -> %d\n", ring_full(&q));
    printf("dequeue -> %d\n", ring_dequeue(&q));
    printf("dequeue -> %d\n", ring_dequeue(&q));
    printf("front -> %d\n", ring_front(&q));
    printf("dequeue -> %d\n", ring_dequeue(&q));
    printf("dequeue -> %d\n", ring_dequeue(&q));
    printf("empty -> %d\n", ring_empty(&q));
    printf("dequeue -> %d\n", ring_dequeue(&q));
    printf("rear -> %d\n", ring_rear(&q));
    ring_free(&q);
    return 0;
}
