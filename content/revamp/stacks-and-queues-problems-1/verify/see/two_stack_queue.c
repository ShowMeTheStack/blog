#include <stdio.h>

#define CAP 100

/* A queue built from two stacks. New values go onto the "in" stack.
   Values come out of the "out" stack. When "out" is empty, everything
   from "in" is moved over, which reverses the order once. */
typedef struct {
    int in[CAP];
    int nin;
    int out[CAP];
    int nout;
} Queue;

void q_init(Queue *q)
{
    q->nin = 0;
    q->nout = 0;
}

void q_push(Queue *q, int x)
{
    q->in[q->nin++] = x;
}

static void refill(Queue *q)
{
    if (q->nout == 0)
        while (q->nin > 0)
            q->out[q->nout++] = q->in[--q->nin];
}

/* q_peek and q_pop need a non-empty queue */
int q_peek(Queue *q)
{
    refill(q);
    return q->out[q->nout - 1];
}

int q_pop(Queue *q)
{
    refill(q);
    return q->out[--q->nout];
}

int q_empty(const Queue *q)
{
    return q->nin == 0 && q->nout == 0;
}

int main(void)
{
    Queue q;
    q_init(&q);
    q_push(&q, 1);
    q_push(&q, 2);
    q_push(&q, 3);
    printf("peek %d\n", q_peek(&q));
    q_push(&q, 4);
    printf("pop %d\n", q_pop(&q));
    printf("pop %d\n", q_pop(&q));
    q_push(&q, 5);
    printf("pop %d\n", q_pop(&q));
    printf("pop %d\n", q_pop(&q));
    printf("pop %d\n", q_pop(&q));
    printf("empty %d\n", q_empty(&q));
    return 0;
}
