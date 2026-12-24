---
title: "Stacks and Queues 2: Stack from Queues, Counting Recent Requests and More"
slug: "stacks-and-queues-problems-2"
date: "2026-12-24"
updated: "2026-12-24"
description: "Three easy queue problems in C: build a stack from one queue, count the pings in a sliding time window, and keep a running average of the last k readings with a circular buffer."
tags: [data-structures, algorithms, interview-problems, stacks-and-queues, c]
series: "Data Structures and Algorithms"
series_order: 54
teaches: [lc225-implement-stack-using-queues, lc933-number-of-recent-calls, lc346-moving-average-from-data-stream]
mentions: [first-non-repeating-character-stream, multiple-queues-in-one-array]
prerequisites: [dsa-queues, stacks-and-queues-problems-1]
merged_from: []
---

A queue hands back its oldest item first, and a stack hands back its newest. The [circular queue](/introduction-to-queues#circular-queue) stores its items in an array with a `head` index and a `size`, and reaches cell $(\text{head} + \text{size}) \bmod \text{CAP}$ for the next free place, so enqueue, dequeue and front all take constant time and nothing is ever shifted. The [previous chapter](/stacks-and-queues-problems-1) went from stacks to a queue by pouring one stack into another once. This chapter uses queues in three more ways: a queue is rotated until it behaves like a stack, a queue forgets items because they have grown too old, and a queue of fixed size forgets items because newer ones have pushed them out.

The problems are a stack built from a single queue, a counter of pings that happened in the last few time units, and a running average of the last few readings of a data stream.

## A stack made of one queue {#lc225}

Practise it on LeetCode: 225. Implement Stack using Queues.

Build a last-in, first-out stack that offers `push`, `pop`, `top` and `empty`, using only the operations of a queue: enqueue at the back, dequeue from the front, read the front, and ask for the size. Calls to `pop` and `top` only come when the stack is not empty. The queue holds up to 100 values.

Our example is the sequence push 1, push 2, push 3, top, push 4, pop, pop, push 5, pop, pop, pop, empty. A stack answers with the newest value first, so `top` gives 3, then the three `pop` calls in the middle give 4, 3 and 5, and the last two give 2 and 1, after which the stack is empty.

### Brute force {#lc225-brute}

The most direct plan lets `push` be a plain enqueue and moves the work into `pop`. The newest value is at the back of the queue, and the queue only gives up its front, so `pop` rotates the first $m - 1$ values (dequeue one, enqueue it again) when the queue holds $m$ values, and then dequeues the last one, which is the newest. Every `pop` costs about $m$ steps. Popping a full queue of 100 values one by one takes $99 + 98 + \dots + 0 = 4950$ rotations in all, which grows like $n^2/2$ for $n$ values.

The program below is the reference that the solution is compared against. It is an ordinary array stack. It shows what the answers must be, and it does not use a queue at all.

<details><summary>Brute force program</summary>

```c title="queue_stack_brute.c"
#include <stdio.h>

#define CAP 100

/* Brute force: an ordinary array stack. */
typedef struct {
    int a[CAP];
    int n;
} BStack;

void bs_init(BStack *s)
{
    s->n = 0;
}

void bs_push(BStack *s, int x)
{
    s->a[s->n++] = x;
}

int bs_top(const BStack *s)
{
    return s->a[s->n - 1];
}

int bs_pop(BStack *s)
{
    return s->a[--s->n];
}

int bs_empty(const BStack *s)
{
    return s->n == 0;
}

int main(void)
{
    BStack s;
    bs_init(&s);
    bs_push(&s, 1);
    bs_push(&s, 2);
    bs_push(&s, 3);
    printf("top %d\n", bs_top(&s));
    bs_push(&s, 4);
    printf("pop %d\n", bs_pop(&s));
    printf("pop %d\n", bs_pop(&s));
    bs_push(&s, 5);
    printf("pop %d\n", bs_pop(&s));
    printf("pop %d\n", bs_pop(&s));
    printf("pop %d\n", bs_pop(&s));
    printf("empty %d\n", bs_empty(&s));
    return 0;
}
```

```text output-of="queue_stack_brute.c"
top 3
pop 4
pop 3
pop 5
pop 2
pop 1
empty 1
```

</details>

### The key observation {#lc225-idea}

The queue returns the oldest value first, so a new value is useful only if it can be brought to the front. Suppose the queue already holds the stack with its top at the front, for example 2 1 for a stack that has 1 at the bottom and 2 on top. To push 3, enqueue 3, which gives 2 1 3, and then rotate every older value (each one is dequeued and enqueued again, so it goes behind 3). After one rotation the queue is 1 3 2, and after the second it is 3 2 1. The new value is at the front and the older values follow in their old order.

This keeps an invariant: after every operation the front of the queue is the top of the stack and the values behind it are in stack order. With that invariant `top` is a read of the front, `pop` is a dequeue and `empty` is a test of the size, each in constant time. All the work sits in `push`.

The number of rotations has to be exactly the number of older values. After the enqueue the queue holds `size` values and $\text{size} - 1$ of them are older than the new one. Rotating `size` times would take the new value around as well and restore the old order.

### The solution in C {#lc225-code}

`push` is the only function that does anything beyond a single step. It enqueues `x`, and then the loop runs `size - 1` times, each time taking the front value out with `deq` and putting it back with `enq`. The value `x` itself is never rotated, because the loop stops one step short. The other three functions need one line each, and `st_empty` is shown here.

```c id="lc225-core"
int st_empty(const Queue *q)
{
    return q->size == 0;
}
```

<details><summary>Full program</summary>

```c title="queue_stack.c"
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
```

</details>

```text id="lc225-out" output-of="queue_stack.c"
top 3
pop 4
pop 3
pop 5
pop 2
pop 1
empty 1
```

<SeeLink src="verify/see/queue_stack.c" output="lc225-out" label="Step through this in See" />

### Trace on our example {#lc225-trace}

The run on our example is traced below. The queue is printed from front to back, and `head` is the array index of the front. It only grows by one with each dequeue and wraps to 0 after reaching `CAP`, which is why it reads 13 at the end, far beyond the number of values stored.

Push 1 finds the queue empty, so the enqueue is all there is. Push 2 gives 1 2, and one rotation moves the 1 to the back, giving 2 1. Push 3 gives 2 1 3, then 1 3 2, then 3 2 1, so the top is 3. Push 4 needs three rotations, going through 2 1 4 3 and 1 4 3 2 to 4 3 2 1. The first `pop` dequeues 4 and the second dequeues 3, leaving 2 1. Push 5 gives 2 1 5, and two rotations bring it to 5 2 1. The three final pops give 5, 2 and 1, and the last `empty` call sees size 0. The pushes made 0, 1, 2, 3 and 2 rotations, which is 8 rotations for 5 pushes.

<details><summary>Trace of the run</summary>

```text id="lc225-trace" output-of="queue_stack_trace.c"
push 1: enq    queue front->back = [1] head=0 size=1
push 2: enq    queue front->back = [1 2] head=0 size=2
  rotate 1     queue front->back = [2 1] head=1 size=2
push 3: enq    queue front->back = [2 1 3] head=1 size=3
  rotate 1     queue front->back = [1 3 2] head=2 size=3
  rotate 2     queue front->back = [3 2 1] head=3 size=3
push 4: enq    queue front->back = [3 2 1 4] head=3 size=4
  rotate 1     queue front->back = [2 1 4 3] head=4 size=4
  rotate 2     queue front->back = [1 4 3 2] head=5 size=4
  rotate 3     queue front->back = [4 3 2 1] head=6 size=4
pop=4          queue front->back = [3 2 1] head=7 size=3
pop=3          queue front->back = [2 1] head=8 size=2
push 5: enq    queue front->back = [2 1 5] head=8 size=3
  rotate 1     queue front->back = [1 5 2] head=9 size=3
  rotate 2     queue front->back = [5 2 1] head=10 size=3
pop=5          queue front->back = [2 1] head=11 size=2
pop=2          queue front->back = [1] head=12 size=1
pop=1          queue front->back = [] head=13 size=0
```

</details>

### Cost and edge cases {#lc225-cost}

A push into a stack of $m$ values enqueues once and rotates $m$ times, each rotation being one dequeue and one enqueue. A stack of 6 values therefore needs 6 rotations for the next push. Pushing $n$ values in a row costs $0 + 1 + \dots + (n - 1) = n(n - 1)/2$ rotations, so $O(n^2)$ in total, and $O(n)$ for a single push. For 100 pushes this is 4950 rotations, the same total as the plain plan, but now `pop`, `top` and `empty` are all $O(1)$. The space is $O(n)$ for the queue itself, and no second queue is needed.

One of the two operations has to be slow with this interface. It is natural to give the cost to the operation that is called less often, and either choice is correct.

Edge cases:

- A single push into an empty stack: the loop runs 0 times and the new value is already at the front.
- Push followed by pop: the queue returns to size 0, and `head` stays where it is, since the next enqueue writes at $(\text{head} + 0) \bmod \text{CAP}$.
- Repeated equal values need no special care, because the code never compares values.
- More than 100 values at once would overwrite the front of the array, so the size must stay within `CAP`.
- `pop` and `top` on an empty stack are outside the contract, and the function reads a stale cell.

> [!NOTE] Interview corner
> **What to say aloud.** "A queue gives the oldest item and a stack needs the newest. When I push, I enqueue the value and then rotate all older values behind it, which is `size - 1` rotations. Then the front is always the top: `top` reads it, `pop` dequeues it. Push is $O(n)$, the other operations are $O(1)$."
>
> **Usual follow-ups.** Use two queues, moving all but the last value to the second queue on each `pop`, which makes `pop` the expensive operation. Can all operations be $O(1)$? Not with only these queue operations, since a value has to wait behind every older one. Which operation should be slow? The one that is called less often. The reverse problem, a queue from two stacks, was in the [previous chapter](/stacks-and-queues-problems-1#lc232).
>
> **Classic mistakes.** Rotating `size` times instead of `size - 1`; reading the top from the back of the queue; forgetting `% CAP` when `head` moves; and calling `pop` on an empty stack.

<Quiz id="q1" />

## Pings in a sliding time window {#lc933}

Practise it on LeetCode: 933. Number of Recent Calls.

A counter receives pings. Every ping comes with its time $t$, and the times grow from ping to ping. After each ping we report how many pings have happened in the last $w$ time units, that is with a time from $t - w$ to $t$, both ends included, the current ping counted.

Our example has $w = 10$ and pings at times 1, 4, 9, 12, 20, 21 and 30. The answers are 1, 2, 3, 3, 2, 3 and 3. At time 12 the window is 2 to 12, so the ping at 1 has left. At time 20 the window is 10 to 20 and holds the pings at 12 and 20. At time 21 it holds 12, 20 and 21, and at time 30 it is 20 to 30 and holds 20, 21 and 30.

### Brute force {#lc933-brute}

Remember every ping. After a new one, scan the whole list and count the pings whose time is at least $t - w$. The $k$-th ping costs $k$ comparisons, so $n$ pings cost $n(n + 1)/2$ in total, which is 50005000 for $n = 10000$. The list also keeps growing even though most of its entries stopped mattering long ago.

<details><summary>Brute force program</summary>

```c title="recent_calls_brute.c"
#include <stdio.h>

#define MAXP 1000

/* Brute force: remember every ping and count, by a full scan, those with time >= t - w. */
typedef struct {
    int t[MAXP];
    int n;
} BRecent;

void brecent_init(BRecent *r)
{
    r->n = 0;
}

int brecent_ping(BRecent *r, int t, int w)
{
    int i, count = 0;
    r->t[r->n++] = t;
    for (i = 0; i < r->n; i++)
        if (r->t[i] >= t - w)
            count++;
    return count;
}

int main(void)
{
    int times[] = {1, 4, 9, 12, 20, 21, 30};
    BRecent r;
    int k;
    brecent_init(&r);
    for (k = 0; k < 7; k++)
        printf("ping at %d: %d in the last 10\n", times[k], brecent_ping(&r, times[k], 10));
    return 0;
}
```

```text output-of="recent_calls_brute.c"
ping at 1: 1 in the last 10
ping at 4: 2 in the last 10
ping at 9: 3 in the last 10
ping at 12: 3 in the last 10
ping at 20: 2 in the last 10
ping at 21: 3 in the last 10
ping at 30: 3 in the last 10
```

</details>

### The key observation {#lc933-idea}

Times only grow, so the pings that have left the window are exactly the oldest ones, and once a ping has left it never returns, because the window only moves forward. The pings still inside form a block at the end of the list. New pings join at the back and old pings leave from the front, which is a queue.

After adding the new time, remove from the front while the front time is smaller than $t - w$. What remains is the window, and the answer is the number of remaining entries. The test uses a strict "smaller than", because a ping at exactly $t - w$ is inside the window.

### The solution in C {#lc933-code}

`Recent` stores the times in an array with two indices. Entries from `head` up to (but not including) `tail` are the pings still inside the window. `recent_ping` writes the new time at `tail`, moves `head` forward while the front time is older than the cutoff $t - w$, and returns `tail - head`. No entry is moved or erased, since `head` only advances past it. The new time goes in before the loop, so the loop is certain to stop at it: the new time is not smaller than $t - w$ when $w \ge 0$.

```c id="lc933-core"
#define MAXP 1000

/* Counts pings in a sliding time window. recent_ping(r, t, w) records a ping
   at time t (always larger than every earlier time) and returns how many pings
   so far have a time in t - w .. t, this one included. The queue holds the
   times still inside the window: new ones join at tail, old ones leave at head. */
typedef struct {
    int t[MAXP];
    int head;
    int tail;
} Recent;

void recent_init(Recent *r)
{
    r->head = 0;
    r->tail = 0;
}

int recent_ping(Recent *r, int t, int w)
{
    r->t[r->tail++] = t;
    while (r->t[r->head] < t - w)
        r->head++;
    return r->tail - r->head;
}
```

<details><summary>Full program</summary>

```c title="recent_calls.c"
#include <stdio.h>

#define MAXP 1000

/* Counts pings in a sliding time window. recent_ping(r, t, w) records a ping
   at time t (always larger than every earlier time) and returns how many pings
   so far have a time in t - w .. t, this one included. The queue holds the
   times still inside the window: new ones join at tail, old ones leave at head. */
typedef struct {
    int t[MAXP];
    int head;
    int tail;
} Recent;

void recent_init(Recent *r)
{
    r->head = 0;
    r->tail = 0;
}

int recent_ping(Recent *r, int t, int w)
{
    r->t[r->tail++] = t;
    while (r->t[r->head] < t - w)
        r->head++;
    return r->tail - r->head;
}

int main(void)
{
    int times[] = {1, 4, 9, 12, 20, 21, 30};
    Recent r;
    int k;
    recent_init(&r);
    for (k = 0; k < 7; k++)
        printf("ping at %d: %d in the last 10\n", times[k], recent_ping(&r, times[k], 10));
    return 0;
}
```

</details>

```text id="lc933-out" output-of="recent_calls.c"
ping at 1: 1 in the last 10
ping at 4: 2 in the last 10
ping at 9: 3 in the last 10
ping at 12: 3 in the last 10
ping at 20: 2 in the last 10
ping at 21: 3 in the last 10
ping at 30: 3 in the last 10
```

### Trace on our example {#lc933-trace}

In the trace, each ping appends and then removes. The first three pings, at 1, 4 and 9, have negative cutoffs, so nothing leaves and the answers are 1, 2 and 3. At time 12 the cutoff is 2, the front time 1 is smaller and leaves, and the window is 4 9 12 with answer 3. At time 20 the cutoff is 10, so 4 and 9 leave, and the window 12 20 gives 2. At time 21 the cutoff is 11, the front time 12 is not smaller, nothing leaves, and the window 12 20 21 gives 3. At time 30 the cutoff is 20, so 12 leaves and 20 stays: it is exactly $t - w$ and counts. The window 20 21 30 gives 3.

<details><summary>Trace of the run</summary>

```text id="lc933-trace" output-of="recent_calls_trace.c"
ping t=1: appended, tail=1, cutoff t-w=-9
  window=[1] head=0 tail=1 answer=tail-head=1
ping t=4: appended, tail=2, cutoff t-w=-6
  window=[1 4] head=0 tail=2 answer=tail-head=2
ping t=9: appended, tail=3, cutoff t-w=-1
  window=[1 4 9] head=0 tail=3 answer=tail-head=3
ping t=12: appended, tail=4, cutoff t-w=2
  t[head=0]=1 < 2: leaves, head=1
  window=[4 9 12] head=1 tail=4 answer=tail-head=3
ping t=20: appended, tail=5, cutoff t-w=10
  t[head=1]=4 < 10: leaves, head=2
  t[head=2]=9 < 10: leaves, head=3
  window=[12 20] head=3 tail=5 answer=tail-head=2
ping t=21: appended, tail=6, cutoff t-w=11
  window=[12 20 21] head=3 tail=6 answer=tail-head=3
ping t=30: appended, tail=7, cutoff t-w=20
  t[head=3]=12 < 20: leaves, head=4
  window=[20 21 30] head=4 tail=7 answer=tail-head=3
```

</details>

### Cost and edge cases {#lc933-cost}

Each ping is appended once and removed at most once, because `head` only moves forward and never past `tail`. Over $n$ pings the loop therefore makes at most $n$ removals, and the total work is at most $3n$ steps: $n$ appends, $n$ removals and $n$ failed tests that end the loops. This is $O(1)$ amortised per ping, compared with $O(n)$ for the scan. The array in the program is a simple one that is never reused, so it holds at most 1000 pings. Because the times are whole numbers and strictly increasing, the window holds at most $w + 1$ times, and a circular queue of $w + 1$ cells, as in the [circular queue](/introduction-to-queues#circular-queue) chapter, would bound the memory by the window instead of by the number of pings.

Edge cases:

- The first ping: the window holds only itself and the answer is 1.
- $w = 0$: the cutoff is $t$, every older ping is smaller and leaves, so each answer is 1.
- A window longer than the whole history, for example $w = 100$ with times 1 to 5: nothing ever leaves and the answers count up 1, 2, 3, 4, 5.
- A ping exactly at $t - w$ stays. Writing `<=` in the loop would remove it.
- Times that are not in increasing order break the whole idea, because an old ping could hide behind a newer one.

> [!NOTE] Interview corner
> **What to say aloud.** "Brute force scans every earlier ping, which is $O(n^2)$ for $n$ pings. Times increase, so expired pings are at the front and a queue fits. I append the new time, remove from the front while it is smaller than $t - w$, and answer with the size. Each ping is added and removed at most once, so it is $O(1)$ amortised."
>
> **Usual follow-ups.** Pings that can arrive out of order need a different structure, such as a heap ordered by time. If memory matters, a circular buffer of $w + 1$ cells is enough. For many users, keep one queue per user in a hash map. For a window of the last $k$ pings instead of the last $w$ time units, the next problem applies.
>
> **Classic mistakes.** Using `<=` at the boundary; leaving the current ping out of the count; reading $w$ as a number of pings instead of time units; and removing before appending, which can empty the queue and read past the end.

<Quiz id="q2" />

<Quiz id="q3" />

## Average of the last k readings {#lc346}

Practise it on LeetCode: 346. Moving Average from Data Stream.

A sensor sends whole-number readings one at a time, and $k$ is fixed at the start. After every reading, report the average of the last $k$ readings, or the average of all readings while fewer than $k$ have arrived. The function is called `ma_next(&m, x)` after one call `ma_init(&m, k)`, and it returns a `double`. We assume the readings are small enough that $k$ of them add up without overflow.

Our example has $k = 3$ and the readings 3, 9, 4, 10, 2 and 7. The averages are $3/1 = 3.00$, then $(3 + 9)/2 = 6.00$, then $(3 + 9 + 4)/3 = 5.33$, then $(9 + 4 + 10)/3 = 7.67$, then $(4 + 10 + 2)/3 = 5.33$ and finally $(10 + 2 + 7)/3 = 6.33$.

### Brute force {#lc346-brute}

Keep every reading in an array. After each new reading, add up the last $k$ of them, or all of them while there are fewer, and divide by how many were added. For our example the additions are 1, 2, 3, 3, 3 and 3 numbers, which is 15 in total. For $k = 1000$ and a million readings it is about a billion additions, and the array also grows with the number of readings instead of staying at $k$ cells.

<details><summary>Brute force program</summary>

```c title="moving_avg_brute.c"
#include <stdio.h>

#define MAXR 1000

/* Brute force: remember every reading; after each one, add up
   the last k of them (or all of them while there are fewer). */
typedef struct {
    int all[MAXR];
    int n;
    int k;
} BAvg;

void bavg_init(BAvg *b, int k)
{
    b->n = 0;
    b->k = k;
}

double bavg_next(BAvg *b, int x)
{
    int i, from, sum = 0;

    b->all[b->n++] = x;
    from = b->n > b->k ? b->n - b->k : 0;
    for (i = from; i < b->n; i++)
        sum += b->all[i];
    return (double)sum / (b->n - from);
}

int main(void)
{
    int r[] = {3, 9, 4, 10, 2, 7};
    BAvg b;
    int i;

    bavg_init(&b, 3);
    for (i = 0; i < 6; i++)
        printf("reading %d: average of the last 3 is %.2f\n", r[i], bavg_next(&b, r[i]));
    return 0;
}
```

```text output-of="moving_avg_brute.c"
reading 3: average of the last 3 is 3.00
reading 9: average of the last 3 is 6.00
reading 4: average of the last 3 is 5.33
reading 10: average of the last 3 is 7.67
reading 2: average of the last 3 is 5.33
reading 7: average of the last 3 is 6.33
```

</details>

### The key observation {#lc346-idea}

The window moves by one reading at a time. A new reading joins, and when $k$ readings were already there, exactly one leaves: the oldest. The sum of the window then changes by a single subtraction and a single addition, so the new sum is the old sum minus the leaving reading plus the new reading, in constant time.

The last $k$ readings form a queue whose size is fixed at $k$, and a queue of fixed size lives in a circular buffer of $k$ cells. Let `next` be the cell that the next reading will use. While the buffer is filling, that cell is free. Once the buffer is full, that cell holds the oldest reading, which is exactly the one that must leave, so the new reading overwrites it and `next` moves on by one, wrapping with `% k`. No value is shifted.

This is the same expiry idea as in the pings problem, but the reading leaves because $k$ newer ones have arrived and not because it has grown too old. The memory is fixed at $k$ cells.

### The solution in C {#lc346-code}

`MovAvg` holds the buffer, `k`, the number of filled cells in `count`, the cell `next`, and the `sum` of the filled cells. In `ma_next` the first branch handles the two phases. When `count` equals `k` the buffer is full, and the cell at `next` holds the leaving reading, which is subtracted from `sum`. Otherwise the cell is free, and only `count` grows. Then the new reading is written into the cell, `next` advances with the modulo, and the reading is added to `sum`. The average is `sum` divided by `count`, and the cast to `double` comes before the division, so the division is not done on integers.

```c id="lc346-core"
double ma_next(MovAvg *m, int x)
{
    if (m->count == m->k)
        m->sum -= m->buf[m->next];
    else
        m->count++;
    m->buf[m->next] = x;
    m->next = (m->next + 1) % m->k;
    m->sum += x;
    return (double)m->sum / m->count;
}
```

<details><summary>Full program</summary>

```c title="moving_avg.c"
#include <stdio.h>

#define MAXK 100

/* The average of the last k readings of a stream. The
   last k readings sit in a circular buffer of k cells:
   the newest overwrites the oldest, and sum follows. */
typedef struct {
    int buf[MAXK];
    int k;
    int count;      /* filled cells, at most k */
    int next;       /* the cell the next reading uses */
    int sum;        /* the sum of the filled cells */
} MovAvg;

void ma_init(MovAvg *m, int k)
{
    m->k = k;
    m->count = 0;
    m->next = 0;
    m->sum = 0;
}

double ma_next(MovAvg *m, int x)
{
    if (m->count == m->k)
        m->sum -= m->buf[m->next];
    else
        m->count++;
    m->buf[m->next] = x;
    m->next = (m->next + 1) % m->k;
    m->sum += x;
    return (double)m->sum / m->count;
}

int main(void)
{
    int r[] = {3, 9, 4, 10, 2, 7};
    MovAvg m;
    int i;

    ma_init(&m, 3);
    for (i = 0; i < 6; i++)
        printf("reading %d: average of the last 3 is %.2f\n", r[i], ma_next(&m, r[i]));
    return 0;
}
```

</details>

```text id="lc346-out" output-of="moving_avg.c"
reading 3: average of the last 3 is 3.00
reading 9: average of the last 3 is 6.00
reading 4: average of the last 3 is 5.33
reading 10: average of the last 3 is 7.67
reading 2: average of the last 3 is 5.33
reading 7: average of the last 3 is 6.33
```

<SeeLink src="verify/see/moving_avg.c" output="lc346-out" label="Step through this in See" />

### Trace on our example {#lc346-trace}

The trace shows the cells after every reading. The first three readings fill cells 0, 1 and 2, so `count` grows from 1 to 3 and the sums are 3, 12 and 16, which give the averages 3.00, 6.00 and 5.33. After the third reading `next` has wrapped to 0. The reading 10 finds the buffer full and cell 0 holding 3, so the sum becomes $16 - 3 = 13$, then $13 + 10 = 23$, and the average is $23/3 = 7.67$. The reading 2 replaces the 9 in cell 1, giving $23 - 9 + 2 = 16$ and 5.33. The reading 7 replaces the 4 in cell 2, giving $16 - 4 + 7 = 19$ and 6.33. The buffer now reads 10 2 7, and `next` is back at cell 0.

<details><summary>Trace of the run</summary>

```text id="lc346-trace" output-of="moving_avg_trace.c"
k = 3: buf=[_ _ _] count=0 next=0 sum=0
reading 3: cell 0 was free, count becomes 1; 3 goes to cell 0; sum + 3 = 3; next cell 1
   buf=[3 _ _] count=1 next=1 sum=3   average = 3 / 1 = 3.00
reading 9: cell 1 was free, count becomes 2; 9 goes to cell 1; sum + 9 = 12; next cell 2
   buf=[3 9 _] count=2 next=2 sum=12   average = 12 / 2 = 6.00
reading 4: cell 2 was free, count becomes 3; 4 goes to cell 2; sum + 4 = 16; next cell 0
   buf=[3 9 4] count=3 next=0 sum=16   average = 16 / 3 = 5.33
reading 10: buffer full, cell 0 holds 3, it leaves: sum 16 - 3 = 13; 10 goes to cell 0; sum + 10 = 23; next cell 1
   buf=[10 9 4] count=3 next=1 sum=23   average = 23 / 3 = 7.67
reading 2: buffer full, cell 1 holds 9, it leaves: sum 23 - 9 = 14; 2 goes to cell 1; sum + 2 = 16; next cell 2
   buf=[10 2 4] count=3 next=2 sum=16   average = 16 / 3 = 5.33
reading 7: buffer full, cell 2 holds 4, it leaves: sum 16 - 4 = 12; 7 goes to cell 2; sum + 7 = 19; next cell 0
   buf=[10 2 7] count=3 next=0 sum=19   average = 19 / 3 = 6.33
```

</details>

### Cost and edge cases {#lc346-cost}

Each call does a fixed number of operations, so it takes $O(1)$ time against $O(k)$ for the brute force, and the memory is $k$ cells whatever the length of the stream. For $k = 1000$ and a million readings the work drops from about a billion additions to a few million simple steps.

Edge cases:

- Fewer than $k$ readings so far: `count` is smaller than `k` and the average covers only what has arrived.
- $k = 1$: every reading replaces the previous one, `next` stays at cell 0, and the average is the reading itself.
- Negative readings and repeated readings need no special handling, since the code only adds and subtracts.
- Overflow: with $k = 1000$ readings of at most 1000000 each, the sum is at most 1000000000, which is below the largest `int`, 2147483647. Larger inputs need a wider type for `sum`.
- $k = 0$ makes `% k` a division by zero, so $k$ must be at least 1.
- Keeping a running sum of `double` values instead of `int` values would slowly collect rounding errors, which an integer sum avoids.

> [!NOTE] Interview corner
> **What to say aloud.** "Recomputing the sum costs $O(k)$ per reading. The window changes by one reading each step, so I keep a running sum: subtract the reading that leaves, add the new one. The readings that stay are a queue of size $k$, so I store them in a circular buffer where the new reading overwrites the oldest. Each call is $O(1)$ and the memory is $O(k)$."
>
> **Usual follow-ups.** A moving maximum needs a monotonic deque, because a running sum has no inverse for the maximum. A moving median needs two heaps or an ordered structure. The sum can overflow, so ask about the range of the readings, or use a wider type. An exponential moving average needs no buffer at all, but it is a different statistic.
>
> **Classic mistakes.** Subtracting the old reading after overwriting its cell, which subtracts the new value; forgetting that `count` is smaller than `k` at the start; dividing by `k` before the buffer is full; integer division when the sum is divided by `count`; and using `%` with $k = 0$.

<Quiz id="q4" />

<Quiz id="q5" />

## What the three queues have in common {#common}

In each problem a queue decides who leaves. The stack from one queue changes who is at the front, by rotating the older values behind the new one. The ping counter drops the oldest entries when their time has run out, and the moving average drops the oldest entry when the buffer is full. In the last two the oldest entry is always at the front, so the leaving one is found without a search, and a pair of indices (or a circular buffer) is enough.

The cost argument is the same in the last two. Every item joins once and leaves at most once, so the total work over $n$ items is proportional to $n$, whatever the number of items that leave in a single step. The first problem has a different cost, since a single push may touch every stored value, and the interface allows no faster plan.

As a last exercise, rewrite the ping counter with a circular buffer of $w + 1$ cells. Run it on the example with $w = 10$ and check that the answers are the same as in the table of the problem. Then try $w = 3$ on the same pings and find the first ping for which the buffer wraps around.
