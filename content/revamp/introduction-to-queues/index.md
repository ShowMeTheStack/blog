---
title: "Queues and Circular Queues"
slug: "introduction-to-queues"
date: "2024-08-11T07:00:32.354Z"
updated: "2026-12-14"
description: "A queue hands items back in the order they arrived. This chapter builds it three ways in C: a naive array that wastes space, a circular array with a count, and a linked list with front and rear pointers, and then uses it for scheduling, buffering and classic interview problems."
tags: [data-structures, algorithms, queue, circular-queue, fifo, ring-buffer, linked-list, c]
series: "Data Structures and Algorithms"
series_order: 21
teaches: [queue-adt, fifo, linear-array-queue, front-rear-indices, drift-and-wasted-space, circular-queue, modulo-wraparound, full-vs-empty-detection-conventions, size-counter-convention, linked-list-queue, queue-applications-scheduling-buffering]
mentions: [stack-adt, lifo, node-and-head, amortized-analysis, fcfs, round-robin, producer-consumer, bfs, deque-adt, priority-queue-adt, strux-workbench]
prerequisites: [introduction-to-stacks, introduction-to-linked-lists, dynamic-arrays-and-amortized-analysis]
merged_from: [introduction-to-queues]
---

A printer that receives three documents prints them in the order they arrived. A web server that is busy answers waiting requests oldest first, and an operating system hands the processor to ready processes in turn. Each of these keeps a waiting line in which items join at one end and leave from the other. That line is a **queue**, and it is the second of the two simple ordered containers after the [stack](/introduction-to-stacks).

This chapter defines the queue, then builds it three ways in C. A naive array version shows the problem every array queue must solve, a circular array solves it, and a linked list removes the fixed capacity. It ends with the queue's main uses and the interview questions built on it.

**Prerequisites:** [Stacks](/introduction-to-stacks) for the push and pop vocabulary and for [returning a status instead of a sentinel value](/introduction-to-stacks#error-signalling), [singly linked lists](/introduction-to-linked-lists) for nodes and `malloc`, and [dynamic arrays](/dynamic-arrays-and-amortized-analysis) for growth by doubling and amortized cost. The animations come from [Strux](/strux-the-dsa-workbench), which runs the same algorithms as this chapter's programs.

## The queue ADT {#queue-adt}

A queue is an abstract data type: it is defined by what its operations do, and the storage behind them is left open. The operations are these.

- `enqueue(x)` adds `x` at the **rear** of the queue.
- `dequeue()` removes the item at the **front** and returns it.
- `peek()` (also called `front()`) returns the front item without removing it.
- `isEmpty()` and `size()` report how many items are waiting.
- `isFull()` exists only for a queue with a fixed capacity.

The rule that ties them together is **FIFO**, first in, first out: if `x` was enqueued before `y`, then `x` is dequeued before `y`. A stack follows the opposite rule, [LIFO](/introduction-to-stacks#stack-adt), last in, first out.

Take an empty queue and enqueue 10, 20 and 30. A dequeue returns 10, the item that has waited longest. After an enqueue of 40 the queue holds 20, 30, 40 from front to rear, and the next dequeue returns 20. A stack given the same operations would have returned 30 first and then 40.

![A row of four boxes holding 10, 20, 30 and 40 from left to right. An arrow labelled dequeue leaves the left end, marked front, and an arrow labelled enqueue enters at the right end, marked rear. Below, a stack holding the same values vertically with 40 on top, with push and pop arrows at the top only.](figures/queue-adt.svg)

*Figure 1. A queue adds at the rear and removes at the front; a stack adds and removes at the same end.*

Two operations can fail. A dequeue or peek on an empty queue is an **underflow**, and an enqueue on a full fixed-size queue is an **overflow**. As for stacks, the functions in this chapter return a `bool` status and pass the value out through a pointer, so a queue may hold any `int`, including -1, without confusing data with an error code.

<Quiz id="q1" />

## A queue in an array {#array-queue}

The obvious way to store a queue is in an array with two indices. Strux and this chapter use the same convention.

### Front and rear indices {#front-rear}

- `front` is the index of the item that leaves next.
- `rear` is the index where the next item will be stored, one past the last item.

Both start at 0, so the queue is empty exactly when `front == rear`, and it holds `rear - front` items. An enqueue writes `items[rear]` and moves `rear` one step right; a dequeue reads `items[front]` and moves `front` one step right. Neither operation shifts any other item, so both take constant time.

```c id="naive-core"
typedef struct {
    int items[CAP];
    int front;   // index of the item that leaves next
    int rear;    // index where the next item arrives
} LinearQueue;

bool enqueue(LinearQueue *q, int x) {
    if (q->rear == CAP)          // rear has run off the end
        return false;
    q->items[q->rear] = x;
    q->rear++;
    return true;
}

bool dequeue(LinearQueue *q, int *out) {
    if (q->front == q->rear)     // nothing is waiting
        return false;
    *out = q->items[q->front];
    q->front++;
    return true;
}
```

<details><summary>Full program</summary>

```c title="naive.c"
#include <stdbool.h>
#include <stdio.h>

#define CAP 5

typedef struct {
    int items[CAP];
    int front;   // index of the item that leaves next
    int rear;    // index where the next item arrives
} LinearQueue;

bool enqueue(LinearQueue *q, int x) {
    if (q->rear == CAP)          // rear has run off the end
        return false;
    q->items[q->rear] = x;
    q->rear++;
    return true;
}

bool dequeue(LinearQueue *q, int *out) {
    if (q->front == q->rear)     // nothing is waiting
        return false;
    *out = q->items[q->front];
    q->front++;
    return true;
}

int main(void) {
    LinearQueue q = {.front = 0, .rear = 0};
    int ops[] = {10, 20, 30, 0, 0, 40, 50, 60};   // 0 stands for a dequeue
    char label[16];
    printf("op          front rear waiting\n");
    for (int i = 0; i < 8; i++) {
        int x = ops[i];
        if (x == 0 && dequeue(&q, &x))
            snprintf(label, sizeof label, "out %d", x);
        else if (x == 0)
            snprintf(label, sizeof label, "out: empty");
        else if (enqueue(&q, x))
            snprintf(label, sizeof label, "in %d", x);
        else
            snprintf(label, sizeof label, "in %d: full", x);
        printf("%-12s%5d%5d%8d\n", label, q.front, q.rear, q.rear - q.front);
    }
    return 0;
}
```

</details>

The program runs eight operations on a queue with `CAP` 5: enqueue 10, 20 and 30, dequeue twice, then enqueue 40, 50 and 60.

```text output-of="naive.c"
op          front rear waiting
in 10           0    1       1
in 20           0    2       2
in 30           0    3       3
out 10          1    3       2
out 20          2    3       1
in 40           2    4       2
in 50           2    5       3
in 60: full     2    5       3
```

### Drift: the queue that fills up while half empty {#drift}

The last line is the problem. Only 3 items are waiting in 5 slots, yet the enqueue of 60 is refused. Both indices only ever move right, so the whole queue drifts toward the end of the array. The slots behind `front` once held 10 and 20, and nothing will ever be stored there again. After `rear` reaches `CAP`, every enqueue fails, however many items have left.

![Three snapshots of a five-slot array. First: 10, 20, 30 in slots 0 to 2, front at 0 and rear at 3. Second, after two dequeues: slots 0 and 1 are greyed out as wasted, 30 is in slot 2, front at 2 and rear at 3. Third, after enqueuing 40 and 50: 30, 40, 50 in slots 2 to 4, front at 2 and rear at 5, past the end, and an enqueue of 60 is refused although slots 0 and 1 are free.](figures/drift.svg)

*Figure 2. Drift in the naive array queue: slots behind front are never used again, so the queue reports full with 3 items in 5 slots.*

<StruxReplay input="verify/strux/queue-naive.json" label="Watch the queue drift in Strux" />

Three repairs are common, and only the last one is satisfactory.

1. **Reset when empty.** When a dequeue removes the last item, set `front` and `rear` back to 0. This helps only if the queue empties completely from time to time; a queue that always holds at least one item still drifts to the end.
2. **Shift on every dequeue.** Move the remaining items one slot left so the front is always slot 0. The queue never drifts, but a dequeue of a queue holding $n$ items now moves $n - 1$ of them, so dequeue costs $\Theta(n)$ in the worst case. Shifting only when `rear` reaches the end is no cure either: a queue that stays nearly full shifts almost all its items on nearly every enqueue.
3. **Wrap around.** Let `rear` continue at slot 0 after the last slot, and let `front` follow it. The free slots at the start are reused and nothing moves. This is the circular queue.

<Quiz id="q2" />

## The circular queue {#circular-queue}

Picture the array bent into a ring, so that slot 0 follows the last slot. The indices still move in one direction only, but after `CAP - 1` comes 0. The step that does this is

$$
\text{rear} \leftarrow (\text{rear} + 1) \bmod \text{CAP},
$$

and the same for `front`. With `CAP` 5, an index at slot 4 moves to $(4 + 1) \bmod 5 = 0$.

The ring creates a new difficulty. In the linear queue, `front == rear` meant empty. In a ring, a queue that fills every slot also brings `rear` all the way round to `front`, so the test cannot tell a full queue from an empty one. This chapter's code, like Strux, keeps a third field, `count`, the number of items waiting. The queue is empty when `count` is 0 and full when `count` equals `CAP`; the [next section](#full-empty) compares this with the other conventions.

```c id="circular-core"
typedef struct {
    int items[CAP];
    int front;   // index of the item that leaves next
    int rear;    // index where the next item arrives
    int count;   // how many items are waiting
} Queue;

bool enqueue(Queue *q, int x) {
    if (q->count == CAP)
        return false;                    // full
    q->items[q->rear] = x;
    q->rear = (q->rear + 1) % CAP;       // after the last slot comes slot 0
    q->count++;
    return true;
}

bool dequeue(Queue *q, int *out) {
    if (q->count == 0)
        return false;                    // empty
    *out = q->items[q->front];
    q->front = (q->front + 1) % CAP;
    q->count--;
    return true;
}
```

<details><summary>Full program</summary>

```c title="circular.c"
#include <stdbool.h>
#include <stdio.h>

#define CAP 5

typedef struct {
    int items[CAP];
    int front;   // index of the item that leaves next
    int rear;    // index where the next item arrives
    int count;   // how many items are waiting
} Queue;

bool enqueue(Queue *q, int x) {
    if (q->count == CAP)
        return false;                    // full
    q->items[q->rear] = x;
    q->rear = (q->rear + 1) % CAP;       // after the last slot comes slot 0
    q->count++;
    return true;
}

bool dequeue(Queue *q, int *out) {
    if (q->count == 0)
        return false;                    // empty
    *out = q->items[q->front];
    q->front = (q->front + 1) % CAP;
    q->count--;
    return true;
}

int main(void) {
    Queue q = {.front = 0, .rear = 0, .count = 0};
    int ops[] = {10, 20, 30, 0, 0, 40, 50, 60, 70, 0, 80, 90};   // 0 stands for a dequeue
    char label[16];
    printf("op          front rear count  queue\n");
    for (int i = 0; i < 12; i++) {
        int x = ops[i];
        if (x == 0 && dequeue(&q, &x))
            snprintf(label, sizeof label, "out %d", x);
        else if (x == 0)
            snprintf(label, sizeof label, "out: empty");
        else if (enqueue(&q, x))
            snprintf(label, sizeof label, "in %d", x);
        else
            snprintf(label, sizeof label, "in %d: full", x);
        printf("%-12s%5d%5d%6d  ", label, q.front, q.rear, q.count);
        for (int k = 0; k < q.count; k++)            // front first
            printf(" %d", q.items[(q.front + k) % CAP]);
        printf("\n");
    }
    return 0;
}
```

</details>

The program starts like the naive one and then keeps going: after 40 and 50 it enqueues 60 and 70, dequeues once, and enqueues 80 and 90. The last column lists the queue from front to rear.

```text output-of="circular.c"
op          front rear count  queue
in 10           0    1     1   10
in 20           0    2     2   10 20
in 30           0    3     3   10 20 30
out 10          1    3     2   20 30
out 20          2    3     1   30
in 40           2    4     2   30 40
in 50           2    0     3   30 40 50
in 60           2    1     4   30 40 50 60
in 70           2    2     5   30 40 50 60 70
out 30          3    2     4   40 50 60 70
in 80           3    3     5   40 50 60 70 80
in 90: full     3    3     5   40 50 60 70 80
```

The enqueue of 50 fills slot 4 and sends `rear` round to 0, so 60 and 70 go into slots 0 and 1, the slots the naive queue had lost. After 80 the queue holds 5 items in 5 slots, and `front` and `rear` are both 3. The test `count == CAP` refuses 90; `front == rear` alone could not have told this state from an empty queue.

![A ring of five slots numbered 0 to 4, holding 60 in slot 0, 70 in slot 1, 80 in slot 2, 40 in slot 3 and 50 in slot 4. The front and rear markers both point at slot 3. An arrow runs round the ring in the direction of increasing index. Below the ring, the same array laid flat: 60, 70, 80, 40, 50, with count = 5 of 5. The queue read from front is 40, 50, 60, 70, 80.](figures/ring.svg)

*Figure 3. The circular queue after the last line of the program: full, with front and rear at the same slot.*

<StruxReplay input="verify/strux/queue-circular.json" label="Watch the wrap-around in Strux" />

Strux's version returns -1 from an empty dequeue to keep the animation short; otherwise it runs the same steps as the program.

### Wrap-around with the modulo operator {#modulo}

Three formulas cover everything a circular queue needs.

- The $k$-th item from the front, counting from 0, is in slot $(\text{front} + k) \bmod \text{CAP}$. The program prints the queue this way.
- The rear index is redundant once `front` and `count` are known: $\text{rear} = (\text{front} + \text{count}) \bmod \text{CAP}$. In the last line, $(3 + 5) \bmod 5 = 3$.
- The last item, the one that arrived most recently, is in slot $(\text{rear} + \text{CAP} - 1) \bmod \text{CAP}$.

The third formula adds `CAP` before subtracting 1 because of [how C defines `%`](/what-handles-operations-in-c#remainder). Integer division in C truncates toward zero, so the remainder has the sign of the dividend: `-1 % 5` is -1, whereas the remainder in mathematics is 4. When `rear` is 0, the tempting `(rear - 1) % CAP` gives -1 and reads before the array; `(rear + CAP - 1) % CAP` gives $(0 + 5 - 1) \bmod 5 = 4$, the last slot.

When `CAP` is a power of two, $i \bmod \text{CAP}$ equals the bitwise `i & (CAP - 1)` for non-negative `i`, which is why many ring buffers use capacities such as 8 or 1024. With other capacities a compare does the same job: `if (++rear == CAP) rear = 0;`.

<Quiz id="q3" />

<Quiz id="q4" />

## Telling a full queue from an empty one {#full-empty}

With $n$ slots and both indices moving round the ring, a queue that holds no items and a queue that holds $n$ items look identical if only `front` and `rear` are stored. Counting how many states there are shows why: the pair (`front`, `rear`) can take $n \times n$ values, but the queue can be in $n \times (n + 1)$ states, since for each `front` it may hold 0 to $n$ items. Two indices alone cannot represent all of them, so every circular queue adds something or gives something up.

![Two five-slot arrays, one above the other. Top, labelled empty with count 0: no values, front and rear both at slot 2. Bottom, labelled full with count 5: slots 0 to 4 hold 40, 50, 10, 20, 30, so the queue read from front is 10, 20, 30, 40, 50, and front and rear are again both at slot 2.](figures/full-or-empty.svg)

*Figure 4. With front and rear alone, an empty queue and a full queue can be the same picture.*

Three conventions are in use. Each is correct; they differ in capacity and in what the code must update.

| Convention | Empty when | Full when | Items in $n$ slots |
|---|---|---|---|
| Keep one slot empty | `front == rear` | `(rear + 1) % n == front` | $n - 1$ |
| Keep a count | `count == 0` | `count == n` | $n$ |
| Keep a flag | `front == rear` and not `full` | `full` | $n$ |

**One empty slot.** The queue refuses an enqueue that would make `rear` catch up with `front`, so `front == rear` can only mean empty. Nothing extra is stored, but one slot is always unused: a 5-slot array holds at most 4 items, and the size is $(\text{rear} - \text{front} + n) \bmod n$. Solutions to LeetCode 622 often allocate $k + 1$ slots for this reason.

**A count.** This chapter's convention. Empty and full are read directly from `count`, every slot is used, and `size()` simply returns `count`. Each enqueue and dequeue updates one more field.

**A flag.** A `bool full` is set by an enqueue that makes `rear` equal to `front` and cleared by every dequeue. It uses every slot and needs one bit of state. Many textbooks use a close relative: `front` and `rear` start at -1, `rear` points at the last item instead of one past it, and `front == -1` plays the role of the flag. That version must reset both indices to -1 when the last item leaves.

The convention changes the numbers in an exam answer. With 5 slots, five enqueues on an empty queue succeed under the count or the flag but only four succeed under one-empty-slot, and `rear` ends at a different index under the -1 convention. State the convention before tracing.

**Problem.** A circular queue on 6 slots uses the one-empty-slot convention. At some moment `front` is 4 and `rear` is 2. How many items are waiting, which slots hold them, and how many more enqueues succeed before the queue reports full?

> [!SOLUTION] Show solution
>
> 1. The size formula of this convention gives
>
>    $$
>    \begin{aligned}
>    &(\text{rear} - \text{front} + n) \bmod n\\
>    &= (2 - 4 + 6) \bmod 6 = 4.
>    \end{aligned}
>    $$
>
> 2. Counting from `front` and wrapping after slot 5, the items sit in slots 4, 5, 0 and 1. Slot 2, where `rear` points, and slot 3 are free.
> 3. The convention holds at most $6 - 1 = 5$ items, so exactly one more enqueue succeeds. It writes slot 2 and moves `rear` to 3; then $(3 + 1) \bmod 6 = 4$ equals `front`, and the next enqueue is refused although slot 3 is free.

<Quiz id="q5" />

> [!DEEPER] Going deeper
> When one thread only enqueues and another only dequeues, the one-empty-slot convention has a real advantage. The producer writes only `rear` and the consumer writes only `front`, so neither variable is written by both threads. A shared `count` is written by both and needs a lock or an atomic read-modify-write. The two indices still have to be atomic variables: each side stores its own index with release ordering after touching the slot, and loads the other side's index with acquire ordering, so the item in a slot is visible before the index that publishes it. What the convention avoids is a read-modify-write that both threads perform on the same variable. A further variant, used with a capacity that is a power of two, keeps `front` and `rear` as free-running unsigned counters that are never reduced: the slot is the counter masked with `CAP - 1`, the size is `rear - front` in unsigned arithmetic, which stays correct when the counters wrap past the largest value, and all slots are usable. The [bounded-buffer problem](/bounded-buffer-problem#semaphore-solution) builds the locked version of this producer-consumer ring.

> [!STRUX] Practice in Strux
> - [Linear queue against circular queue](strux:compare/queue-array-naive,circular-queue) runs both on the same operations; type `+1 +2 +3 +4 - - +5 +6` with capacity 4 and watch only one of them accept 5 and 6.
> - [Circular queue](strux:topic/circular-queue) has a "Round and round" preset with capacity 3; predict where `front` and `rear` stand after each pair of operations before pressing play.

## A linked queue {#linked-queue}

An array queue has a fixed capacity. A linked list grows one node at a time, and a queue needs only its two ends. Keep two pointers: `front` to the first node, where items leave, and `rear` to the last node, where items join. Each `struct node` holds `data` and `next`, and the queue is the pair of pointers, both `NULL` when it is empty.

The direction matters. Removing the first node of a singly linked list takes constant time, and so does adding after the last node when a pointer to it is kept. Removing the last node would need its predecessor, which a singly linked list can find only by walking from the head. So the front of the queue is the head of the list, and the rear is its tail.

```c id="linked-core"
bool enqueue(LinkedQueue *q, int x) {
    struct node *n = malloc(sizeof *n);
    if (n == NULL)
        return false;                    // out of memory
    n->data = x;
    n->next = NULL;
    if (q->rear == NULL)
        q->front = n;                    // the only node is front and rear
    else
        q->rear->next = n;               // hang it after the old last node
    q->rear = n;
    return true;
}

bool dequeue(LinkedQueue *q, int *out) {
    struct node *old = q->front;
    if (old == NULL)
        return false;                    // empty
    *out = old->data;
    q->front = old->next;
    if (q->front == NULL)
        q->rear = NULL;                  // the last node left: reset rear too
    free(old);
    return true;
}
```

<details><summary>Full program</summary>

```c title="linked.c"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

struct node {
    int data;
    struct node *next;
};

typedef struct {
    struct node *front;   // the node that leaves next
    struct node *rear;    // the node that arrived last
} LinkedQueue;

bool enqueue(LinkedQueue *q, int x) {
    struct node *n = malloc(sizeof *n);
    if (n == NULL)
        return false;                    // out of memory
    n->data = x;
    n->next = NULL;
    if (q->rear == NULL)
        q->front = n;                    // the only node is front and rear
    else
        q->rear->next = n;               // hang it after the old last node
    q->rear = n;
    return true;
}

bool dequeue(LinkedQueue *q, int *out) {
    struct node *old = q->front;
    if (old == NULL)
        return false;                    // empty
    *out = old->data;
    q->front = old->next;
    if (q->front == NULL)
        q->rear = NULL;                  // the last node left: reset rear too
    free(old);
    return true;
}

static void show(const char *what, const LinkedQueue *q) {
    printf("%-8s queue:", what);
    for (const struct node *p = q->front; p != NULL; p = p->next)
        printf(" %d", p->data);
    printf("%s\n", q->rear == NULL ? "  (front and rear are NULL)" : "");
}

int main(void) {
    LinkedQueue q = {.front = NULL, .rear = NULL};
    int ops[] = {10, 20, 30, 0, 40, 0, 0, 0, 50};   // 0 stands for a dequeue
    char label[16];
    for (int i = 0; i < 9; i++) {
        int x = ops[i];
        if (x == 0 && dequeue(&q, &x))
            snprintf(label, sizeof label, "out %d", x);
        else if (x == 0)
            snprintf(label, sizeof label, "out: empty");
        else if (enqueue(&q, x))
            snprintf(label, sizeof label, "in %d", x);
        else
            snprintf(label, sizeof label, "in %d: failed", x);
        show(label, &q);
    }
    int x;
    while (dequeue(&q, &x))                  // free what is left
        ;
    printf("each node takes %zu bytes\n", sizeof(struct node));
    return 0;
}
```

</details>

```text output-of="linked.c"
in 10    queue: 10
in 20    queue: 10 20
in 30    queue: 10 20 30
out 10   queue: 20 30
in 40    queue: 20 30 40
out 20   queue: 30 40
out 30   queue: 40
out 40   queue:  (front and rear are NULL)
in 50    queue: 50
each node takes 16 bytes
```

![A linked queue holding 20, 30 and 40 in three nodes connected by next arrows. A pointer labelled front points at the 20 node and a pointer labelled rear points at the 40 node. A new node holding 50, drawn dashed, hangs after the 40 node with its next field NULL, and a dashed arrow shows rear moving to it. Notes below the nodes: enqueue sets rear->next = n and then rear = n; dequeue sets front = front->next and then frees the old front node, here the 20 node.](figures/linked-queue.svg)

*Figure 5. A linked queue: enqueue attaches after rear, dequeue unhooks the node at front.*

A [circular singly linked list](/circular-linked-lists-one-step-at-a-time) can do the same job with a single pointer. Keep only `rear`; since the last node links back to the first, `rear->next` is the front, so both ends are reached in one step.

The empty case needs care at both ends. An enqueue into an empty queue must set `front` as well as `rear`. A dequeue that removes the last node must set `rear` to `NULL` as well as `front`; without that line `rear` still points at the freed node, and the next enqueue writes into freed memory through `rear->next` while `front` stays `NULL`, so the new item is lost.

<StruxReplay input="verify/strux/queue-linked.json" label="Watch the linked queue in Strux" />

All five operations, `enqueue`, `dequeue`, `peek`, `isEmpty` and `size` (with a counter field), take $\Theta(1)$ time in the worst case. The price is memory and speed per item. On a typical 64-bit machine each node takes 16 bytes for a 4-byte `int`: 4 bytes of data, 4 of padding and an 8-byte pointer, before the allocator adds its own bookkeeping. Every enqueue also calls `malloc` and every dequeue calls `free`, and the nodes may be scattered in memory. A full circular array stores the same items in 4 bytes each, side by side. The linked queue wins when the number of items is unknown or varies widely; the array wins when a sensible bound is known.

| Implementation | enqueue | dequeue | Space for $n$ items |
|---|---|---|---|
| Naive array | $\Theta(1)$, but drifts to full | $\Theta(1)$ | fixed array |
| Array, shift on dequeue | $\Theta(1)$ | $\Theta(n)$ | fixed array |
| Circular array | $\Theta(1)$ | $\Theta(1)$ | fixed array |
| Linked list | $\Theta(1)$ | $\Theta(1)$ | $\Theta(n)$ nodes with pointers |
| Growable circular array | $\Theta(1)$ amortized | $\Theta(1)$ | $\Theta(\text{largest } n \text{ so far})$ |

<Quiz id="q6" />

## A reusable queue that grows {#reusable-queue}

Later chapters need a queue of integers without a capacity chosen in advance: [breadth-first search](/graph-traversal) puts every reachable vertex into one. The last row of the table gives both advantages: a circular array that doubles when it is full, as a [dynamic array](/dynamic-arrays-and-amortized-analysis#aggregate) does. The array is reached through a pointer, `cap` becomes a field, and an enqueue into a full queue first calls `grow`. The array never shrinks, so its memory follows the largest size the queue has reached; halving the array when it falls to a quarter full would make the space $\Theta(n)$ again at the same amortized cost.

Growing a ring has one trap. Copying the slots in index order, which is what `realloc` does, keeps the wrapped layout: in a full 4-slot queue whose front is at slot 2, the items 3, 4, 5, 6 sit in slots 2, 3, 0, 1, and after `realloc` to 8 slots the formula $(\text{front} + k) \bmod 8$ would read slots 4 and 5, which hold nothing. So `grow` copies in queue order, front first, into a new array, and the queue restarts at slot 0.

```c id="grow-core"
static bool grow(Queue *q) {
    int newcap = 2 * q->cap;
    int *bigger = malloc((size_t)newcap * sizeof *bigger);
    if (bigger == NULL)
        return false;
    for (int k = 0; k < q->count; k++)      // unwrap: the front item goes to slot 0
        bigger[k] = q->items[(q->front + k) % q->cap];
    free(q->items);
    q->items = bigger;
    q->cap = newcap;
    q->front = 0;
    q->rear = q->count;
    return true;
}
```

The copy costs $\Theta(n)$, but it happens only when the capacity doubles, so as with a dynamic array the copies made during $m$ enqueues move fewer than $2m$ items in total, and each enqueue is $\Theta(1)$ amortized.

<details><summary>Full program</summary>

```c title="queue.c"
// A reusable queue of ints: a circular array with a count that doubles when full.
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

typedef struct {
    int *items;
    int cap;     // number of slots
    int front;   // index of the item that leaves next
    int rear;    // index where the next item arrives
    int count;   // how many items are waiting
} Queue;

bool queue_init(Queue *q, int cap) {
    q->items = malloc((size_t)cap * sizeof *q->items);
    q->cap = cap;
    q->front = q->rear = q->count = 0;
    return q->items != NULL;
}

void queue_free(Queue *q) {
    free(q->items);
    q->items = NULL;
    q->cap = q->front = q->rear = q->count = 0;
}

bool queue_is_empty(const Queue *q) { return q->count == 0; }
int queue_size(const Queue *q) { return q->count; }

static bool grow(Queue *q) {
    int newcap = 2 * q->cap;
    int *bigger = malloc((size_t)newcap * sizeof *bigger);
    if (bigger == NULL)
        return false;
    for (int k = 0; k < q->count; k++)      // unwrap: the front item goes to slot 0
        bigger[k] = q->items[(q->front + k) % q->cap];
    free(q->items);
    q->items = bigger;
    q->cap = newcap;
    q->front = 0;
    q->rear = q->count;
    return true;
}

bool enqueue(Queue *q, int x) {
    if (q->count == q->cap && !grow(q))
        return false;                       // full, and no memory to grow
    q->items[q->rear] = x;
    q->rear = (q->rear + 1) % q->cap;
    q->count++;
    return true;
}

bool dequeue(Queue *q, int *out) {
    if (q->count == 0)
        return false;
    *out = q->items[q->front];
    q->front = (q->front + 1) % q->cap;
    q->count--;
    return true;
}

bool peek(const Queue *q, int *out) {
    if (q->count == 0)
        return false;
    *out = q->items[q->front];
    return true;
}

static void show_slots(const char *when, const Queue *q) {
    printf("%s cap %d, front %d, rear %d, slots:", when, q->cap, q->front, q->rear);
    for (int i = 0; i < q->cap; i++) {
        bool waiting = (i - q->front + q->cap) % q->cap < q->count;
        if (waiting)
            printf(" %d", q->items[i]);
        else
            printf(" .");
    }
    printf("\n");
}

int main(void) {
    Queue q;
    int x;
    if (!queue_init(&q, 4))
        return 1;
    enqueue(&q, 1);
    enqueue(&q, 2);
    enqueue(&q, 3);
    dequeue(&q, &x);
    dequeue(&q, &x);
    for (int v = 4; v <= 6; v++)            // 5 and 6 wrap round to slots 0 and 1
        enqueue(&q, v);
    show_slots("full:  ", &q);
    enqueue(&q, 7);                         // no free slot: the array doubles
    show_slots("grown: ", &q);
    if (peek(&q, &x))
        printf("front item %d, size %d\n", x, queue_size(&q));
    printf("out:");
    while (dequeue(&q, &x))
        printf(" %d", x);
    printf("\nempty: %s\n", queue_is_empty(&q) ? "yes" : "no");
    queue_free(&q);
    return 0;
}
```

```text output-of="queue.c"
full:   cap 4, front 2, rear 2, slots: 5 6 3 4
grown:  cap 8, front 0, rear 5, slots: 3 4 5 6 7 . . .
front item 3, size 5
out: 3 4 5 6 7
empty: yes
```

</details>

The program fills a 4-slot queue so that it wraps, holding 3, 4, 5, 6 in slots 2, 3, 0, 1. The enqueue of 7 doubles the array to 8 slots and unwraps it: 3, 4, 5, 6, 7 now sit in slots 0 to 4, `front` is 0 and `rear` is 5. Later chapters paste this file whenever they need a queue.

> [!DEEPER] Going deeper
> In Java's library, `ArrayDeque` is this design: a resizable circular array with a head and a tail index, used for both queues and stacks. Its documentation says it is likely to be faster than `LinkedList` when used as a queue, for the reasons given above: contiguous storage and no node per item. When it grows it meets the same trap as `grow`, and it moves the wrapped part of the array so that the items stay in queue order. See [collections in Java](/collections-in-java#queues).

> [!STRUX] Practice in Strux
> - [Linked queue against circular queue](strux:compare/queue-linked,circular-queue) runs both on the same operations; type `+10 +20 +30 - +40 - - - +50` and compare when `rear` is reset in one and wraps in the other.
> - [Stacks and queues](strux:course/stacks-queues) is a guided sequence through both structures, with a note on what to watch at each step.

## Where queues are used {#applications}

A queue is the right structure whenever work must be served in arrival order, or whenever a fast producer and a slower consumer must be decoupled.

**Scheduling.** An operating system keeps ready processes in a [ready queue](/process-scheduling). First-come, first-served scheduling runs them in queue order. [Round robin](/priority-and-round-robin-scheduling#round-robin) gives the front process one time slice and, if it is not finished, enqueues it again at the rear. Take three jobs that need 3, 1 and 2 slices, queued as A, B, C. The slices go to A, B, C, A, C, A: B finishes after slice 2, C after slice 5 and A after slice 6. Print spoolers and web servers serve waiting jobs the same way, and simulations of bank counters or traffic lights model each waiting line as a queue of arrival times.

**Buffering.** A keyboard driver stores keystrokes in a circular buffer until a program reads them, and a network card does the same with arriving packets. The producer enqueues at its own speed and the consumer dequeues at its own; the buffer absorbs bursts as long as it does not fill. The [bounded-buffer problem](/bounded-buffer-problem) adds the locking needed when the two sides are threads, and [the kernel I/O subsystem](/the-kernel-io-subsystem) shows where such buffers sit in an operating system.

**Breadth-first search.** To explore a graph or a tree level by level, start with the source in a queue, and repeatedly dequeue a vertex and enqueue its unvisited neighbours. Because the queue is FIFO, every vertex at distance 1 is dequeued before any vertex at distance 2, which is why [breadth-first search](/graph-traversal#bfs-shortest) finds shortest paths in an unweighted graph. On a tree the same loop is [level-order traversal](/binary-tree-traversals#level-order).

Two related structures keep the name but change the rule. A [priority queue](/heaps-priority-queues-and-heapsort) removes the item with the highest priority instead of the oldest one, and a [deque](/dsa-queues) allows adding and removing at both ends.

## Interview questions {#interview}

The classic queue questions test whether FIFO and LIFO can simulate each other and whether a circular buffer is written correctly.

**Implement a queue using two stacks (LeetCode 232).** Use an `in` stack for enqueues and an `out` stack for dequeues. Give the cost of each operation.

> [!SOLUTION] Show solution
>
> 1. Enqueue pushes onto `in`. Dequeue pops from `out`; only when `out` is empty does it first move every item of `in` onto `out`, which reverses them so that the oldest item ends on top. The counter `moves` only records how many items are carried.
>
>    ```c id="twostacks-core"
>    typedef struct {
>        Stack in, out;   // enqueue pushes on in; dequeue pops from out
>    } TwoStackQueue;
>
>    bool enqueue(TwoStackQueue *q, int x) {
>        return push(&q->in, x);
>    }
>
>    bool dequeue(TwoStackQueue *q, int *out) {
>        if (q->out.top == 0) {           // refill only when out is empty
>            int x;
>            while (pop(&q->in, &x)) {
>                push(&q->out, x);        // the oldest item ends up on top
>                moves++;
>            }
>        }
>        return pop(&q->out, out);
>    }
>    ```
>
> 2. Enqueue 1, 2, 3 and dequeue. `out` is empty, so all 3 items move and the dequeue returns 1. Enqueue 4, then dequeue three times: 2 and 3 come straight from `out`, and the last dequeue moves the 1 item in `in` and returns 4. In total 4 items were moved, one move per item.
> 3. A single dequeue can move all $n$ items, so its worst case is $\Theta(n)$. But each item is pushed onto `in` once, moved once and popped from `out` once, so it takes part in at most four pushes and pops. In $m$ queue operations at most $m$ items enter, so the number $P$ of pushes and pops satisfies
>
>    $$
>    P \le 4m,
>    $$
>
>    and the rest of the work is constant per call. Both operations are therefore $\Theta(1)$ amortized, the same [aggregate argument](/dynamic-arrays-and-amortized-analysis#aggregate) as for dynamic arrays.

<details><summary>Full program</summary>

```c title="twostacks.c"
#include <stdbool.h>
#include <stdio.h>

#define CAP 16

typedef struct {
    int a[CAP];
    int top;     // number of items on the stack
} Stack;

static int moves = 0;   // items carried from in to out

static bool push(Stack *s, int x) {
    if (s->top == CAP)
        return false;
    s->a[s->top++] = x;
    return true;
}

static bool pop(Stack *s, int *x) {
    if (s->top == 0)
        return false;
    *x = s->a[--s->top];
    return true;
}

typedef struct {
    Stack in, out;   // enqueue pushes on in; dequeue pops from out
} TwoStackQueue;

bool enqueue(TwoStackQueue *q, int x) {
    return push(&q->in, x);
}

bool dequeue(TwoStackQueue *q, int *out) {
    if (q->out.top == 0) {           // refill only when out is empty
        int x;
        while (pop(&q->in, &x)) {
            push(&q->out, x);        // the oldest item ends up on top
            moves++;
        }
    }
    return pop(&q->out, out);
}

int main(void) {
    TwoStackQueue q = {0};
    int x;
    for (int v = 1; v <= 3; v++)
        enqueue(&q, v);
    dequeue(&q, &x);
    printf("out %d, moves so far %d\n", x, moves);
    enqueue(&q, 4);
    while (dequeue(&q, &x))
        printf("out %d, moves so far %d\n", x, moves);
    return 0;
}
```

```text output-of="twostacks.c"
out 1, moves so far 3
out 2, moves so far 3
out 3, moves so far 3
out 4, moves so far 4
```

</details>

<Quiz id="q7" />

**Implement a stack using queues (LeetCode 225).** Make push expensive and pop cheap with a single queue.

> [!SOLUTION] Show solution
>
> 1. To push `x`, enqueue it, then dequeue and re-enqueue each of the items that were already there. Afterwards `x` is at the front, so pop and top are a plain dequeue and peek.
> 2. Push 1, 2, 3. After 1 the queue is 1. Pushing 2 gives 1, 2 and one rotation makes it 2, 1. Pushing 3 gives 2, 1, 3 and two rotations make it 3, 2, 1, so the next pop returns 3.
> 3. The $k$-th push makes $k - 1$ rotations, so push is $\Theta(n)$ and $n$ pushes make
>
>    $$
>    0 + 1 + \cdots + (n - 1) = \frac{n(n - 1)}{2}
>    $$
>
>    rotations in total, 3 for the example. Pop is $\Theta(1)$. Unlike the two-stack queue, the expensive step here repeats on every push, so $n$ pushes cost $\Theta(n^2)$ and push stays $\Theta(n)$ even amortized. A version with two queues can move the cost to pop instead.

**Design a circular queue (LeetCode 622).** The circular queue of this chapter is the answer. The interview traps are the ones discussed above: say which full and empty convention you use, and compute the index of the last item as `(rear + CAP - 1) % CAP` so that it stays non-negative when `rear` is 0. LeetCode's version returns -1 from `Front` and `Rear` of an empty queue, which is safe there only because the problem promises non-negative values.

**Number of recent calls (LeetCode 933).** Each call `ping(t)` arrives with a larger time `t` in milliseconds and must return how many pings fell in the window $[t - 3000, t]$.

> [!SOLUTION] Show solution
>
> 1. Keep the timestamps in a queue. On `ping(t)`, enqueue `t`, then dequeue from the front while the front is less than $t - 3000$. The answer is the size of the queue.
> 2. Pings at 1, 100, 3001 and 3002 return 1, 2, 3 and 3. At $t = 3002$ the window starts at $3002 - 3000 = 2$, so the ping at 1 leaves the queue.
> 3. The times arrive in increasing order, so old pings are always at the front, which is what makes a queue the right structure. Each timestamp is enqueued once and dequeued at most once, so each ping costs $\Theta(1)$ amortized.

**Reverse a queue.** Reverse the order of the items using only queue operations and one stack.

> [!SOLUTION] Show solution
>
> 1. Dequeue every item and push it onto the stack, then pop every item and enqueue it. The stack reverses the order: 10, 20, 30, 40, 50 becomes 50, 40, 30, 20, 10.
> 2. Each item is moved twice, so the time is $\Theta(n)$, and the stack takes $\Theta(n)$ extra space. A recursive version (dequeue one item, reverse the rest, enqueue the item) uses the call stack for the same space.

<Quiz id="q8" />

The next chapter, [deques and queue problems](/dsa-queues), lets both ends of the ring accept and release items, which takes one more use of the modulo trick: moving an index backwards with `(i + CAP - 1) % CAP`.
