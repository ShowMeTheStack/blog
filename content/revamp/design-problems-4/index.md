---
title: "Design 4: Fixed-Size Circular Queue and Browser History with Back and Forward"
slug: "design-problems-4"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two designs built on one array and a few moving indices: a fixed-size circular queue and a browser history with back and forward, each with constant-time operations."
tags: [data-structures, algorithms, interview-problems, design, c]
series: "Data Structures and Algorithms"
series_order: 70
teaches: [lc622-design-circular-queue, lc1472-design-browser-history]
mentions: [table-size-prime, deletion-with-tombstones]
prerequisites: [open-addressing, design-problems-3]
merged_from: []
---

A design problem hands you a list of operations and asks for a structure in which each of them is cheap. The routine from the earlier chapters is the same every time. Write down the operations and what each one returns, find the one that is called most, pick the structure whose cheap operations match it, and state the cost of every operation together with the memory. The previous chapter, [Design 3](/design-problems-3), used a hash map and a queue of time stamps for that; this chapter has two designs that need no pointers at all, only one array and one or two integer indices.

The first problem is a queue that lives in a fixed array and reuses its slots, the circular queue of [Introduction to queues](/introduction-to-queues#circular-queue) turned into a complete interface. The second is the back and forward history of a browser. In both, no stored value is ever moved or deleted: an index moves instead.

## A queue in a ring of fixed size {#lc622}

Practise it on LeetCode: 622. Design Circular Queue.

Design a queue that holds at most $k$ whole numbers in an array of exactly $k$ slots. It offers six operations. `enqueue(x)` puts x at the back and returns 1, or returns 0 when the queue is full. `dequeue()` removes the front and returns 1, or returns 0 when the queue is empty. `front()` and `rear()` return the first and the last value, or -1 when the queue is empty. `empty()` and `full()` answer yes or no. Every operation should take constant time, and the $k$ slots are the only memory for values.

Our example uses $k = 4$. We enqueue 10, 20 and 30, dequeue once (10 leaves), then enqueue 40, 50 and 60. After the dequeue, slot 0 is free, but 40 and 50 are still to come. Where do they go? Slot 3 is free for 40, and 50 has to go to slot 0, the slot that 10 left. The array is used as a ring: after the last slot comes the first one again. The final enqueue of 60 is refused because four values are already inside.

### Brute force {#lc622-brute}

The simplest design keeps the queue at the start of the array: the values always occupy slots 0 up to count - 1. Enqueue writes at slot count. Dequeue removes slot 0, so every other value has to shift one slot to the left to close the gap. That shift costs count - 1 moves, which is up to $k - 1$ for a full queue. If a queue of 1000 values serves 3000 dequeues, the shifting alone costs about 3 million moves. Front, rear, empty and full are constant-time already; dequeue is the only slow operation. The program below prints the same 18 lines as the ring.

<details><summary>Brute force program</summary>

```c title="ring_queue_brute.c"
#include <stdio.h>

#define MAXK 64

/* Brute force: the values always start at
   slot 0. Every dequeue shifts the whole
   queue one slot left: cost up to cap. */
typedef struct {
    int a[MAXK];
    int cap, count;
} Lin;

void lin_init(Lin *q, int cap)
{
    q->cap = cap;
    q->count = 0;
}

int lin_empty(const Lin *q)
{
    return q->count == 0;
}

int lin_full(const Lin *q)
{
    return q->count == q->cap;
}

int lin_enqueue(Lin *q, int x)
{
    if (q->count == q->cap)
        return 0;
    q->a[q->count] = x;
    q->count++;
    return 1;
}

int lin_dequeue(Lin *q)
{
    int i;
    if (q->count == 0)
        return 0;
    for (i = 1; i < q->count; i++)
        q->a[i - 1] = q->a[i];
    q->count--;
    return 1;
}

int lin_front(const Lin *q)
{
    if (q->count == 0)
        return -1;
    return q->a[0];
}

int lin_rear(const Lin *q)
{
    if (q->count == 0)
        return -1;
    return q->a[q->count - 1];
}

int main(void)
{
    Lin q;
    lin_init(&q, 4);
    printf("enqueue 10 -> %d\n", lin_enqueue(&q, 10));
    printf("enqueue 20 -> %d\n", lin_enqueue(&q, 20));
    printf("enqueue 30 -> %d\n", lin_enqueue(&q, 30));
    printf("dequeue -> %d\n", lin_dequeue(&q));
    printf("enqueue 40 -> %d\n", lin_enqueue(&q, 40));
    printf("enqueue 50 -> %d\n", lin_enqueue(&q, 50));
    printf("enqueue 60 -> %d\n", lin_enqueue(&q, 60));
    printf("front -> %d\n", lin_front(&q));
    printf("rear -> %d\n", lin_rear(&q));
    printf("full -> %d\n", lin_full(&q));
    printf("dequeue -> %d\n", lin_dequeue(&q));
    printf("dequeue -> %d\n", lin_dequeue(&q));
    printf("front -> %d\n", lin_front(&q));
    printf("dequeue -> %d\n", lin_dequeue(&q));
    printf("dequeue -> %d\n", lin_dequeue(&q));
    printf("empty -> %d\n", lin_empty(&q));
    printf("dequeue -> %d\n", lin_dequeue(&q));
    printf("rear -> %d\n", lin_rear(&q));
    return 0;
}
```

```text output-of="ring_queue_brute.c"
enqueue 10 -> 1
enqueue 20 -> 1
enqueue 30 -> 1
dequeue -> 1
enqueue 40 -> 1
enqueue 50 -> 1
enqueue 60 -> 0
front -> 20
rear -> 50
full -> 1
dequeue -> 1
dequeue -> 1
front -> 40
dequeue -> 1
dequeue -> 1
empty -> 1
dequeue -> 0
rear -> -1
```

</details>

### The key observation {#lc622-idea}

Moving the values is the waste, so the ring never moves one. It keeps two integers: head, the slot of the front value, and count, the number of values inside. The values occupy count consecutive slots starting at head, and when the run reaches the end of the array it continues at slot 0. The next free slot, where an enqueue writes, is therefore $(\text{head} + \text{count}) \bmod k$, and a dequeue only advances head to $(\text{head} + 1) \bmod k$ and lowers count. The remainder operator performs the wrap-around, as in [the modulo section of the queue chapter](/introduction-to-queues#modulo).

Storing count also settles the old question of how to tell a full queue from an empty one (see [Telling a full queue from an empty one](/introduction-to-queues#full-empty)). When only front and rear indices are kept, both situations can show the same pair of indices. With count the queue is empty exactly when count is 0 and full exactly when count equals the capacity, and all $k$ slots can hold values.

What to say aloud in an interview: I never move a value; I keep head and count, the back is at head plus count modulo the capacity, so the array behaves like a ring.

### The solution in C {#lc622-code}

The two operations that carry the idea are below; the full program, with the structure, `ring_init` and the rest, is under the heading after them. `ring_enqueue` first refuses when count equals cap. Otherwise it computes the slot as `(head + count) % cap`, writes x there and increases count. `ring_dequeue` refuses on an empty queue, then moves head one slot forward with the same wrap and lowers count; the old value stays in the array, but no operation reads a slot outside the live run.

```c id="lc622-core"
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
```

`ring_front` returns `a[head]`. `ring_rear` needs the last live slot, which is one before the next free one, so it uses `head + count - 1` and applies the modulo to that. Both return -1 on an empty queue before touching the array.

```c id="lc622-core2"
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
```

<details><summary>Full program</summary>

```c title="ring_queue.c"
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
```

</details>

```text id="lc622-out" output-of="ring_queue.c"
enqueue 10 -> 1
enqueue 20 -> 1
enqueue 30 -> 1
dequeue -> 1
enqueue 40 -> 1
enqueue 50 -> 1
enqueue 60 -> 0
front -> 20
rear -> 50
full -> 1
dequeue -> 1
dequeue -> 1
front -> 40
dequeue -> 1
dequeue -> 1
empty -> 1
dequeue -> 0
rear -> -1
```

<SeeLink src="verify/see/ring_queue.c" output="lc622-out" label="Step through this in See" />

### Trace on our example {#lc622-trace}

The output above comes from the following steps, with slot numbers counted from 0.

1. The three enqueues of 10, 20 and 30 find head 0 and count 0, 1 and 2, so they write slots 0, 1 and 2. The ring now reads 10, 20, 30 and a free slot, with count 3.
2. The dequeue moves head from 0 to 1 and count from 3 to 2. Slot 0 still holds 10, but it lies before head and is ignored.
3. Enqueue 40 writes at slot $(1 + 2) \bmod 4 = 3$. Enqueue 50 writes at slot $(1 + 3) \bmod 4 = 0$, the wrap-around: the value lands in the slot freed by the dequeue, and count becomes 4.
4. Enqueue 60 finds count 4 equal to the capacity 4 and returns 0 without writing anything.
5. `front` is `a[1]`, which is 20. `rear` is `a[(1 + 4 - 1) % 4]`, which is `a[0]`, so 50. The queue is full, so `full` prints 1.
6. Two dequeues move head from 1 to 2 and then to 3, and count from 4 to 2. The front is now `a[3]`, which is 40. Two more dequeues bring head to 0 and then to 1, and count to 0. The queue is empty, so `empty` prints 1, one more `dequeue` prints 0, and `rear` prints -1.

The full trace is in the box below, with the contents of the slots after every call.

<details><summary>Trace of the run</summary>

```text id="lc622-trace" output-of="ring_queue_trace.c"
ring of cap 4: head=0 count=0
enqueue 10: slot = (head 0 + count 0) % 4 = 0, a[0] = 10, count -> 1, result 1
  slots [10 . . .] head=0 count=1 front=a[0]=10 rear=a[0]=10
enqueue 20: slot = (head 0 + count 1) % 4 = 1, a[1] = 20, count -> 2, result 1
  slots [10 20 . .] head=0 count=2 front=a[0]=10 rear=a[1]=20
enqueue 30: slot = (head 0 + count 2) % 4 = 2, a[2] = 30, count -> 3, result 1
  slots [10 20 30 .] head=0 count=3 front=a[0]=10 rear=a[2]=30
dequeue: head = (0 + 1) % 4 = 1, count -> 2, result 1
  slots [. 20 30 .] head=1 count=2 front=a[1]=20 rear=a[2]=30
enqueue 40: slot = (head 1 + count 2) % 4 = 3, a[3] = 40, count -> 3, result 1
  slots [. 20 30 40] head=1 count=3 front=a[1]=20 rear=a[3]=40
enqueue 50: slot = (head 1 + count 3) % 4 = 0, a[0] = 50, count -> 4, result 1
  slots [50 20 30 40] head=1 count=4 front=a[1]=20 rear=a[0]=50
enqueue 60: count 4 == cap 4, full, result 0
  slots [50 20 30 40] head=1 count=4 front=a[1]=20 rear=a[0]=50
front: a[head] = a[1] = 20
rear: a[(head + count - 1) % cap] = a[0] = 50
dequeue: head = (1 + 1) % 4 = 2, count -> 3, result 1
  slots [50 . 30 40] head=2 count=3 front=a[2]=30 rear=a[0]=50
dequeue: head = (2 + 1) % 4 = 3, count -> 2, result 1
  slots [50 . . 40] head=3 count=2 front=a[3]=40 rear=a[0]=50
front: a[head] = a[3] = 40
dequeue: head = (3 + 1) % 4 = 0, count -> 1, result 1
  slots [50 . . .] head=0 count=1 front=a[0]=50 rear=a[0]=50
dequeue: head = (0 + 1) % 4 = 1, count -> 0, result 1
  slots [. . . .] head=1 count=0
empty: count == 0 -> 1
dequeue: count 0, empty, result 0
  slots [. . . .] head=1 count=0
rear on empty -> -1
```

</details>

<Quiz id="q1" />

### Cost and edge cases {#lc622-cost}

Every operation performs a fixed number of comparisons, at most one addition, one remainder and one assignment. There is no loop, so each one costs $O(1)$ for every $k$. The memory is the $k$ ints of the array plus the three integers cap, head and count. With a queue of 1000 values and 3000 dequeues, the shifting version costs about 3 million moves, and the ring performs 3000 remainder operations instead.

Edge cases worth testing:

- Capacity 1: the queue is full after one value, and front and rear are the same slot. A second enqueue returns 0.
- Wrapping many times: with capacity 2, six enqueues each separated by a dequeue travel around the ring three times, and the front and rear are still correct.
- Operations on an empty ring: dequeue returns 0, front and rear return -1, empty returns 1.
- Equal values and negative values are stored like any other. A stored -1 is returned as -1 by front, which is also the answer for an empty queue; the return values of enqueue and dequeue and the `empty` operation tell the two cases apart.
- A refused enqueue leaves no trace in the array and does not change head or count.

> [!NOTE] Interview corner
> **Say aloud.** "A fixed array of $k$ slots with head and count. The back slot is head plus count, modulo $k$, so the array wraps into a ring. Every operation is $O(1)$ and no value ever moves. Count makes full and empty unambiguous."
>
> **Follow-ups.** The other convention keeps front and rear indices and leaves one slot unused so that full and empty differ; count is simpler and uses every slot. To make a deque, add at the front with head becoming $(\text{head} - 1 + k) \bmod k$. To grow the queue when it is full, copy the values in order starting at head into a new array of twice the size and set head to 0, which is the doubling idea of [dynamic arrays](/dynamic-arrays-and-amortized-analysis#growth-factor). A ring buffer with one producer and one consumer is also how pipes and sound buffers work.
>
> **Classic mistakes.** Computing the back slot as head plus count without the remainder writes past the array. Reading the rear from head plus count instead of head plus count - 1 returns a stale slot. Forgetting to update count or head in dequeue. Reading front or rear on an empty queue. Using the shifting version and calling it constant time.

<Quiz id="q2" />

## Back and forward in a browser {#lc1472}

Practise it on LeetCode: 1472. Design Browser History.

A browser starts on a home page. `visit(url)` opens a new page from the page on screen and throws away every page that was ahead of it. `back(steps)` goes back by up to the given number of pages, but stops at the first page, and returns the page now shown. `forward(steps)` goes forward by up to the given number of pages, but stops at the newest page, and returns the page shown. There are at most 5000 calls, steps is at least 1, and a page name has at most 20 characters.

Our example: start at home, visit news, mail and shop. Then back 1 shows mail, back 1 shows news and forward 1 shows mail again. Visit blog from mail: shop was ahead, so it disappears. Forward 2 has nothing to go to and stays on blog. Back 2 shows news, and back 7 can only go as far as home. After visiting blog, can forward ever show shop again? It cannot, because a visit cuts the pages ahead.

### Brute force {#lc1472-brute}

The straightforward design is a doubly linked list of pages with a pointer to the current one, as in [doubly linked lists](/doubly-linked-lists-one-step-at-a-time). Back follows the prev link once per step, forward follows next once per step, and a visit frees every node after the current one and links a new node. Back and forward therefore cost as many steps as the argument asks for, a visit costs one free per forward page and one allocation, and the code has to free the nodes carefully. It is correct, and it is what most people write first. The program below prints the same six lines as the final version.

<details><summary>Brute force program</summary>

```c title="history_brute.c"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LEN 21

/* Brute force: a doubly linked list of pages.
   back and forward walk one node per step
   (cost steps), a visit frees every node
   after the current one (cost the forward
   pages) and links a new node. */
typedef struct Page {
    char url[LEN];
    struct Page *prev, *next;
} Page;

typedef struct {
    Page *cur;
} HistB;

static Page *new_page(const char *url)
{
    Page *p = (Page *)malloc(sizeof(Page));
    if (p == NULL) exit(1);
    strcpy(p->url, url);
    p->prev = NULL;
    p->next = NULL;
    return p;
}

void histb_init(HistB *h, const char *home)
{
    h->cur = new_page(home);
}

void histb_visit(HistB *h, const char *url)
{
    Page *p = h->cur->next, *nx, *q;
    while (p != NULL) {         /* drop forward */
        nx = p->next;
        free(p);
        p = nx;
    }
    q = new_page(url);
    q->prev = h->cur;
    h->cur->next = q;
    h->cur = q;
}

const char *histb_back(HistB *h, int steps)
{
    while (steps > 0 && h->cur->prev != NULL) {
        h->cur = h->cur->prev;
        steps--;
    }
    return h->cur->url;
}

const char *histb_forward(HistB *h, int steps)
{
    while (steps > 0 && h->cur->next != NULL) {
        h->cur = h->cur->next;
        steps--;
    }
    return h->cur->url;
}

void histb_free(HistB *h)
{
    Page *p = h->cur, *nx;
    while (p->prev != NULL)
        p = p->prev;
    while (p != NULL) {
        nx = p->next;
        free(p);
        p = nx;
    }
    h->cur = NULL;
}

int main(void)
{
    HistB h;
    histb_init(&h, "home");
    histb_visit(&h, "news");
    histb_visit(&h, "mail");
    histb_visit(&h, "shop");
    printf("back 1 -> %s\n", histb_back(&h, 1));
    printf("back 1 -> %s\n", histb_back(&h, 1));
    printf("forward 1 -> %s\n", histb_forward(&h, 1));
    histb_visit(&h, "blog");
    printf("forward 2 -> %s\n", histb_forward(&h, 2));
    printf("back 2 -> %s\n", histb_back(&h, 2));
    printf("back 7 -> %s\n", histb_back(&h, 7));
    histb_free(&h);
    return 0;
}
```

```text output-of="history_brute.c"
back 1 -> mail
back 1 -> news
forward 1 -> mail
forward 2 -> blog
back 2 -> news
back 7 -> home
```

</details>

### The key observation {#lc1472-idea}

The history is a straight line of pages, so an array in visit order is enough. Two indices describe the state: cur, the page on screen, and last, the newest page that forward can reach. Back is `cur = max(cur - steps, 0)` and forward is `cur = min(cur + steps, last)`: one comparison and one arithmetic operation, whatever the step count. A visit writes the new page at slot cur + 1 and sets last to cur + 1. The old forward pages are still in the array, but last no longer reaches them, and the next visit will overwrite their slots. Nothing has to be deleted.

What to say aloud: the history is linear, so I keep the pages in an array with the indices cur and last; back and forward clamp cur in constant time, and a visit resets last, which drops the forward pages for free.

### The solution in C {#lc1472-code}

The function below is forward, which shows the clamping; the full program with the structure, `hist_init`, `hist_visit` and `hist_back` follows. `hist_init` stores the home page at slot 0 and sets cur and last to 0. `hist_visit` increases cur, copies the name into that slot and sets last equal to cur. `hist_back` compares steps with cur before subtracting: if steps is larger the result is slot 0, and otherwise cur decreases by steps. `hist_forward` is symmetric and compares cur plus steps with last. Every function returns the name stored at the new cur.

The structure holds 5001 names of 21 bytes each (20 characters and the terminating zero), about 105 thousand bytes. The main function declares it `static` so that it sits in static storage instead of on the stack, which is usually limited to a few megabytes.

```c id="lc1472-core"
/* go forward up to steps pages, stop at
   the last page; returns the page shown */
const char *hist_forward(History *h,
                         int steps)
{
    if (h->cur + steps > h->last)
        h->cur = h->last;
    else
        h->cur += steps;
    return h->page[h->cur];
}
```

<details><summary>Full program</summary>

```c title="history.c"
#include <stdio.h>
#include <string.h>

#define MAXP 5001   /* at most 5000 visits */
#define LEN 21      /* a page name, 20 chars */

/* All pages ever visited sit in one array.
   cur is the page on screen, last is the
   newest page that forward can reach. A
   visit writes at cur + 1 and makes it the
   last: the old forward pages are simply
   out of reach, no deleting needed. */
typedef struct {
    char page[MAXP][LEN];
    int cur, last;
} History;

void hist_init(History *h, const char *home)
{
    strcpy(h->page[0], home);
    h->cur = 0;
    h->last = 0;
}

void hist_visit(History *h, const char *url)
{
    h->cur++;
    strcpy(h->page[h->cur], url);
    h->last = h->cur;
}

/* go back up to steps pages, stop at the
   first page; returns the page now shown */
const char *hist_back(History *h,
                      int steps)
{
    if (steps > h->cur)
        h->cur = 0;
    else
        h->cur -= steps;
    return h->page[h->cur];
}

/* go forward up to steps pages, stop at
   the last page; returns the page shown */
const char *hist_forward(History *h,
                         int steps)
{
    if (h->cur + steps > h->last)
        h->cur = h->last;
    else
        h->cur += steps;
    return h->page[h->cur];
}

int main(void)
{
    static History h;
    hist_init(&h, "home");
    hist_visit(&h, "news");
    hist_visit(&h, "mail");
    hist_visit(&h, "shop");
    printf("back 1 -> %s\n", hist_back(&h, 1));
    printf("back 1 -> %s\n", hist_back(&h, 1));
    printf("forward 1 -> %s\n", hist_forward(&h, 1));
    hist_visit(&h, "blog");
    printf("forward 2 -> %s\n", hist_forward(&h, 2));
    printf("back 2 -> %s\n", hist_back(&h, 2));
    printf("back 7 -> %s\n", hist_back(&h, 7));
    return 0;
}
```

</details>

```text id="lc1472-out" output-of="history.c"
back 1 -> mail
back 1 -> news
forward 1 -> mail
forward 2 -> blog
back 2 -> news
back 7 -> home
```

<SeeLink src="verify/see/history.c" output="lc1472-out" label="Step through this in See" />

### Trace on our example {#lc1472-trace}

We follow cur and last through the example. Slots are counted from 0.

1. Init puts home in slot 0, with cur and last both 0. The three visits write news, mail and shop in slots 1, 2 and 3 and each time move cur and last up together, so after them cur and last are both 3 and the screen shows shop.
2. Back 1 gives cur = 3 - 1 = 2, the page mail. Back 1 again gives cur 1, the page news. Last stays at 3, because the pages ahead are still reachable. Forward 1 gives cur 2, mail.
3. Visit blog from cur 2 writes slot 3, which held shop, and sets last to 3. The array reads home, news, mail, blog. The page shop is gone, and the trace notes that one forward page went out of reach.
4. Forward 2 would reach slot 5, but cur 3 plus 2 exceeds last 3, so cur becomes last, 3, and the answer is blog.
5. Back 2 gives cur 1, news. Back 7 asks for more steps than cur 1 allows, so cur becomes 0 and the answer is home.

The trace box below lists the pages and both indices after every call.

<details><summary>Trace of the run</summary>

```text id="lc1472-trace" output-of="history_trace.c"
init home: page[0] = home, cur=0 last=0
  pages [home] cur=0 last=0 on screen: home
visit news: cur 0 -> 1, page[1] = news, last 0 -> 1
  pages [home news] cur=1 last=1 on screen: news
visit mail: cur 1 -> 2, page[2] = mail, last 1 -> 2
  pages [home news mail] cur=2 last=2 on screen: mail
visit shop: cur 2 -> 3, page[3] = shop, last 2 -> 3
  pages [home news mail shop] cur=3 last=3 on screen: shop
back 1: cur = 3 - 1 = 2, result mail
  pages [home news mail shop] cur=2 last=3 on screen: mail
back 1: cur = 2 - 1 = 1, result news
  pages [home news mail shop] cur=1 last=3 on screen: news
forward 1: cur = 1 + 1 = 2, result mail
  pages [home news mail shop] cur=2 last=3 on screen: mail
visit blog: cur 2 -> 3, page[3] = blog, last 3 -> 3 (1 forward page out of reach now)
  pages [home news mail blog] cur=3 last=3 on screen: blog
forward 2: cur 3 + 2 > last 3, cur = last = 3, result blog
  pages [home news mail blog] cur=3 last=3 on screen: blog
back 2: cur = 3 - 2 = 1, result news
  pages [home news mail blog] cur=1 last=3 on screen: news
back 7: steps 7 > cur 1, cur = 0, result home
  pages [home news mail blog] cur=0 last=3 on screen: home
```

</details>

<Quiz id="q3" />

### Cost and edge cases {#lc1472-cost}

Back and forward each do one comparison and one addition or subtraction, so they are $O(1)$ regardless of the number of steps. The linked-list version walks the steps, so with 100 steps per call it is up to 100 times slower on those calls. A visit copies at most 20 characters, which is also constant. The memory is one slot per visit made, at most 5001 names. A dropped page's slot is reused by the next visit.

Edge cases:

- Only the home page: every back and forward stays on home.
- Steps much larger than the history, such as back 100 on a short history: the clamp keeps cur between 0 and last.
- A visit right after going back: with pages a, b, c, going back 2 and visiting d leaves a and d, and forward 5 stays on d.
- Visiting the same name again creates a new page; names are not compared.
- Going back to the first page and then visiting starts a new line from there.
- The comparison in forward is `cur + steps > last`; with `>=` the move would stop one page too early.

> [!NOTE] Interview corner
> **Say aloud.** "History is linear, so an array in visit order with two indices is enough. Back and forward clamp cur in $O(1)$. A visit writes at cur plus 1 and resets last, so the forward pages are dropped without deleting. Each operation is $O(1)$ and the memory is one slot per visit."
>
> **Follow-ups.** The two-stack version keeps a back stack and a forward stack and moves one page per step between them, so it costs as many steps as asked. The linked-list version is the earlier design. With unbounded visits the array can double when full, as in [dynamic arrays](/dynamic-arrays-and-amortized-analysis#growth-factor). For URLs of any length, store pointers to separately allocated names. Tabs get one structure each. If steps can be as large as the biggest int, write the test as `steps > last - cur` so that the addition cannot overflow.
>
> **Classic mistakes.** Forgetting to set last on a visit, so that the old forward pages come back. An off-by-one in forward. Returning the page before moving. Walking one page at a time when constant time was asked for. Using a single stack, which loses the forward pages on every back.

<Quiz id="q4" />

## Moving an index instead of data {#indices}

Both designs rest on the same idea. The data sits in one plain array, an index says where the interesting part begins, and an operation changes an index instead of moving data. In the ring, head and count describe a run of slots that wraps around; in the history, cur and last mark the page on screen and the end of the reachable pages. Each gives constant time per operation with memory fixed in advance, and the stale values left behind are never read, so nothing needs cleaning.

The same recipe works for later design problems: list the operations, name the index that makes each of them a single arithmetic step, and then check the boundaries, which here are the wrap at the end of the ring and the clamps at the first and the last page.

<Quiz id="q5" />
