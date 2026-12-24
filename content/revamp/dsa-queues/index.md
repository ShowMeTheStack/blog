---
title: "Deques, Monotonic Queues and Queue Problems"
slug: "dsa-queues"
date: "2024-05-19T22:23:54.365Z"
updated: "2026-12-14"
description: "A deque lets items enter and leave at both ends in O(1) time. This chapter builds one in a circular array and as a doubly linked list, uses a monotonic deque to find every sliding-window maximum in linear time, and solves the classic queue problems of exams and interviews."
tags: [data-structures, algorithms, deque, monotonic-deque, sliding-window, queue, bfs, c]
series: "Data Structures and Algorithms"
series_order: 22
teaches: [deque-adt, circular-array-deque, input-restricted-deque, output-restricted-deque, monotonic-deque, sliding-window-maximum, sliding-window-min-max-sum, amortized-analysis-of-monotonic-deque, first-non-repeating-character-stream, generate-binary-numbers, reverse-first-k, interleave-halves, multiple-queues-in-one-array, multi-source-bfs-on-grid]
mentions: [queue-adt, fifo, circular-queue, size-counter-convention, modulo-wraparound, linked-list-queue, doubly-linked-node, tail-pointer, stack-adt, lifo, error-signalling-vs-sentinel-values, next-greater-element-monotonic-stack, amortized-analysis, aggregate-method, sliding-window-fixed, prefix-sums, binary-heap, level-order, bfs, bfs-unweighted-shortest-paths, grid-bfs-multi-source, frequency-counting, circular-tour-gas-station, task-scheduler-with-cooldown, strux-workbench]
prerequisites: [introduction-to-queues, doubly-linked-lists-one-step-at-a-time, introduction-to-stacks, array-problem-patterns]
merged_from: [dsa-queues]
---

A queue lets items in at the back and out at the front. Many programs need a little more freedom than that. A text editor's undo history adds each edit at one end and, when the history grows too long, drops the oldest edit at the other end. A sliding window over an array takes in new values at one end and forgets old ones at the other, and sometimes it must also throw away values at the newer end. The **double-ended queue**, or **deque** (pronounced "deck"), allows insertion and removal at both ends, each in $O(1)$ time.

This chapter builds a deque twice, in a circular array and as a doubly linked list, and looks at the two restricted forms that exam questions like to ask about. It then uses a deque to find the maximum of every sliding window in linear time, which is the most asked deque question in interviews. The second half works through the classic queue problems, each with a short solution.

**Prerequisites:** [Queues and circular queues](/introduction-to-queues) for the circular array with a count, [doubly linked lists](/doubly-linked-lists-one-step-at-a-time), [stacks](/introduction-to-stacks), whose monotonic stack is the model for the monotonic deque, and [fixed-size sliding windows](/array-problem-patterns#fixed-window). The animations come from [Strux](/strux-the-dsa-workbench), which runs the same C code as this chapter.

## The deque ADT {#deque-adt}

A deque holds a sequence of items. The first item is at the **front** and the last item is at the **back**. The deque supports these operations:

- `push_front(x)` adds $x$ before the first item, and `push_back(x)` adds it after the last item;
- `pop_front` and `pop_back` remove and return the first or the last item;
- `peek_front` and `peek_back` return the first or the last item without removing it;
- `is_empty` and `size` report how many items there are.

Every operation takes $O(1)$ time in both implementations of this chapter. As everywhere in this series, an operation that can fail, such as a pop on an empty deque or a push on a full array, returns `true` or `false` and passes the value through a pointer. Returning -1 for "empty" would be ambiguous, because -1 can be a real item, as the chapter on [stacks](/introduction-to-stacks#error-signalling) explains.

A deque contains the two structures that came before it. If a program pushes and pops at the front only, the deque behaves as a stack. If it pushes at the back and pops at the front, the deque behaves as a queue. This is why libraries often provide one deque type and no separate stack or queue.

Here is a short example, used again in the next section. Starting from an empty deque, `push_front(10)`, `push_back(20)`, `push_front(30)` and `push_back(40)` give the order 30 10 20 40 from front to back. Then `pop_back` returns 40 and `pop_front` returns 30, which leaves 10 20. Finally `push_front(50)` and `push_back(60)` give 50 10 20 60.

A deque also checks palindromes naturally. Put the letters of a word into a deque, then repeatedly pop one letter from each end and compare the two. For "racecar" the pairs are r and r, a and a, c and c, and the single e left in the middle needs no partner, so the word is a palindrome. For "ranger" the second pair, a and e, already differs. A plain queue cannot do this alone: it gives the letters back only in their original order, and comparing them with the word read from the left compares every letter with itself.

![Three rows, each showing the items 30, 10 and 20 with the front on the left and the back on the right. First row, a deque: arrows show items going in and coming out at both ends. Second row, an input-restricted deque: items go in at the back only and come out at either end. Third row, an output-restricted deque: items go in at either end and come out at the front only.](figures/deque-ops.svg)

*Figure 1. A deque and its two restricted forms, which the section on restricted deques discusses.*

<Quiz id="q1" />

## A deque in a circular array {#circular-deque}

The circular queue of [the previous chapter](/introduction-to-queues#circular-queue) keeps its items in an array of `CAP` slots and records two numbers: `front`, the index of the first item, and `count`, the number of items. The last item is in slot $(\text{front} + \text{count} - 1) \bmod \text{CAP}$, and the first free slot after it is $(\text{front} + \text{count}) \bmod \text{CAP}$. A deque adds one new move: `push_front` steps `front` one slot back before it writes, and "one slot back" from slot 0 wraps round to slot $\text{CAP} - 1$. The code below is the version Strux animates, with a status return for each operation.

```c id="deque-key"
#define CAP 5

int items[CAP];
int front = 0;   // index of the first item
int count = 0;   // number of items; the last is at (front + count - 1) % CAP

bool push_front(int x) {
    if (count == CAP) return false;      // full
    front = (front - 1 + CAP) % CAP;     // one step back, from 0 to CAP - 1
    items[front] = x;
    count++;
    return true;
}

bool pop_back(int *out) {
    if (count == 0) return false;
    *out = items[(front + count - 1) % CAP];
    count--;
    return true;
}
```

The other two operations are those of the circular queue. `push_back` writes slot $(\text{front} + \text{count}) \bmod \text{CAP}$ and increments `count`. `pop_front` reads `items[front]`, moves `front` one slot forward with $(\text{front} + 1) \bmod \text{CAP}$, and decrements `count`. Neither pop needs to clear the slot it leaves, because a slot outside the range given by `front` and `count` is never read.

The `+ CAP` in `push_front` matters. In C the [`%` operator](/what-handles-operations-in-c#remainder) keeps the sign of its left operand, so $(0 - 1) \,\%\, 5$ is $-1$, an index before the start of the array. Adding `CAP` first keeps the left operand non-negative, and $(0 - 1 + 5) \,\%\, 5 = 4$.

Here is the example sequence with $\text{CAP} = 5$, starting from $\text{front} = 0$ and $\text{count} = 0$.

- `push_front(10)` moves `front` to $(0 - 1 + 5) \bmod 5 = 4$ and writes slot 4.
- `push_back(20)` writes slot $(4 + 1) \bmod 5 = 0$.
- `push_front(30)` moves `front` to 3 and writes slot 3.
- `push_back(40)` writes slot $(3 + 3) \bmod 5 = 1$. The four items now sit in slots 3, 4, 0 and 1, and slot 2 is the only free slot.
- `pop_back` reads slot $(3 + 4 - 1) \bmod 5 = 1$ and returns 40. `pop_front` reads slot 3, returns 30 and moves `front` to 4.
- `push_front(50)` moves `front` back to 3, and `push_back(60)` writes slot $(3 + 3) \bmod 5 = 1$.

![Two snapshots of an array of 5 slots numbered 0 to 4, with the occupied slots shaded. Step 1, after the four pushes: the slots hold 20, 40, nothing, 30 and 10; front is slot 3 and the last item is in slot 1; front = 3, count = 4, and the order from first to last is 30 10 20 40. Step 2, after two pops and two more pushes: the slots hold 20, 60, nothing, 50 and 10; front = 3, count = 4, and the order is 50 10 20 60.](figures/circular-deque.svg)

*Figure 2. The deque wraps round the end of the array. Read from `front` for `count` slots, going from slot 4 to slot 0, to get the items in order.*

<details><summary>Full program</summary>

```c title="deque.c"
#include <stdbool.h>
#include <stdio.h>

#define CAP 5

int items[CAP];
int front = 0;   // index of the first item
int count = 0;   // number of items; the last is at (front + count - 1) % CAP

bool push_front(int x) {
    if (count == CAP) return false;      // full
    front = (front - 1 + CAP) % CAP;     // one step back, from 0 to CAP - 1
    items[front] = x;
    count++;
    return true;
}

bool push_back(int x) {
    if (count == CAP) return false;
    items[(front + count) % CAP] = x;
    count++;
    return true;
}

bool pop_front(int *out) {
    if (count == 0) return false;        // empty
    *out = items[front];
    front = (front + 1) % CAP;
    count--;
    return true;
}

bool pop_back(int *out) {
    if (count == 0) return false;
    *out = items[(front + count - 1) % CAP];
    count--;
    return true;
}

void show(void) {
    printf("front = %d, count = %d, first to last:", front, count);
    for (int i = 0; i < count; i++)
        printf(" %d", items[(front + i) % CAP]);
    printf("\n");
}

int main(void) {
    int x;
    push_front(10);
    push_back(20);
    push_front(30);
    push_back(40);
    show();
    if (pop_back(&x)) printf("pop_back gives %d\n", x);
    if (pop_front(&x)) printf("pop_front gives %d\n", x);
    push_front(50);
    push_back(60);
    show();
    push_back(70);
    if (!push_front(80)) printf("push_front(80) refused: full\n");
    show();
    printf("slots 0 to %d:", CAP - 1);
    for (int i = 0; i < CAP; i++)
        printf(" %d", items[i]);
    printf("\n");
}
```

</details>

```text output-of="deque.c"
front = 3, count = 4, first to last: 30 10 20 40
pop_back gives 40
pop_front gives 30
front = 3, count = 4, first to last: 50 10 20 60
push_front(80) refused: full
front = 3, count = 5, first to last: 50 10 20 60 70
slots 0 to 4: 20 60 70 50 10
```

<StruxReplay input="verify/strux/deque-both-ends.json" label="Watch this deque in Strux" />

The program then calls `push_back(70)`, which fills slot 2, the last free slot. Now `count` equals `CAP`, and `push_front(80)` is refused. Because the count tells a full deque from an empty one, all 5 slots can be used; with the convention of leaving one slot empty, the same array would hold only 4 items. Strux's version of the code returns -1 from a pop on an empty deque instead of a status, which makes no difference on this sequence, since no pop fails.

> [!DEEPER] Going deeper
> **A deque that grows.** A fixed `CAP` is fine for a bounded buffer, but a general-purpose deque grows when it is full, as a [dynamic array](/dynamic-arrays-and-amortized-analysis) does. The copy must unwrap the ring: copy the `count` items in deque order, starting at `front`, into slots $0, 1, \dots$ of the new array, and set `front` to 0. Copying the slots in index order, which is what `realloc` does, would keep the wrapped layout, and the formula would then read the wrong slots. The [reusable queue](/introduction-to-queues#reusable-queue) of the previous chapter grows the same way, and with doubling each push costs $O(1)$ amortized.
>
> **In Java's library.** `ArrayDeque` is a resizable circular array with no capacity limit. It does not accept `null` items, and its documentation says that it is likely to be faster than `Stack` when used as a stack and faster than `LinkedList` when used as a queue. See [collections in Java](/collections-in-java#queues).

<Quiz id="q2" />

## A deque as a doubly linked list {#linked-deque}

A singly linked list with a tail pointer can add at either end in $O(1)$ time, but removing the last node needs the node before it, and finding that node takes a walk from the front. A [doubly linked list](/doubly-linked-lists-one-step-at-a-time) stores a `prev` pointer in every node, so both ends can be unhooked in $O(1)$ time. The deque keeps two pointers, `front` and `back`, which are both `NULL` when the deque is empty.

```c id="ldeque-key"
bool push_front(int x) {
    struct node *n = malloc(sizeof *n);
    if (n == NULL) return false;
    n->data = x;
    n->prev = NULL;
    n->next = front;
    if (front == NULL) back = n;     // the deque was empty
    else front->prev = n;
    front = n;
    return true;
}

bool pop_back(int *out) {
    if (back == NULL) return false;  // empty
    struct node *old = back;
    *out = old->data;
    back = old->prev;
    if (back == NULL) front = NULL;  // it was the only node
    else back->next = NULL;          // cut the link to the freed node
    free(old);
    return true;
}
```

`push_front` sets four pointers: the new node's `prev` and `next`, the old first node's `prev` (or `back`, when the deque was empty), and `front` itself. `pop_back` must cut the `next` pointer of the new last node, which still points at the node being freed. Without that line, the next walk along the list would follow the pointer into freed memory. When the only node goes, both `front` and `back` become `NULL`. The other two operations are mirror images of these: swap `front` with `back` and `next` with `prev`.

On the operations `push_front(20)`, `push_back(30)` and `push_front(10)` the deque reads 10 20 30. Then `pop_back` returns 30 and `pop_front` returns 10. After `push_back(40)`, a last `pop_front` returns 20 and leaves only 40. The 4 pushes allocate 4 nodes and the 3 pops free 3 of them.

<details><summary>Full program</summary>

```c title="ldeque.c"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

struct node {
    int data;
    struct node *prev;   // towards the front
    struct node *next;   // towards the back
};

struct node *front = NULL, *back = NULL;

bool push_front(int x) {
    struct node *n = malloc(sizeof *n);
    if (n == NULL) return false;
    n->data = x;
    n->prev = NULL;
    n->next = front;
    if (front == NULL) back = n;     // the deque was empty
    else front->prev = n;
    front = n;
    return true;
}

bool push_back(int x) {
    struct node *n = malloc(sizeof *n);
    if (n == NULL) return false;
    n->data = x;
    n->next = NULL;
    n->prev = back;
    if (back == NULL) front = n;
    else back->next = n;
    back = n;
    return true;
}

bool pop_front(int *out) {
    if (front == NULL) return false;
    struct node *old = front;
    *out = old->data;
    front = old->next;
    if (front == NULL) back = NULL;
    else front->prev = NULL;
    free(old);
    return true;
}

bool pop_back(int *out) {
    if (back == NULL) return false;  // empty
    struct node *old = back;
    *out = old->data;
    back = old->prev;
    if (back == NULL) front = NULL;  // it was the only node
    else back->next = NULL;          // cut the link to the freed node
    free(old);
    return true;
}

void show(void) {
    printf("first to last:");
    for (struct node *p = front; p != NULL; p = p->next)
        printf(" %d", p->data);
    printf("\n");
}

int main(void) {
    int x;
    push_front(20);
    push_back(30);
    push_front(10);
    show();
    if (pop_back(&x)) printf("pop_back gives %d\n", x);
    if (pop_front(&x)) printf("pop_front gives %d\n", x);
    push_back(40);
    if (pop_front(&x)) printf("pop_front gives %d\n", x);
    show();
    while (pop_front(&x)) {}         // free what is left
    if (!pop_back(&x)) printf("pop_back on an empty deque fails\n");
}
```

```text output-of="ldeque.c"
first to last: 10 20 30
pop_back gives 30
pop_front gives 10
pop_front gives 20
first to last: 40
pop_back on an empty deque fails
```

</details>

<StruxReplay input="verify/strux/deque-linked-default.json" label="Watch the linked deque in Strux" />

The two implementations make different trade-offs.

| | Circular array | Doubly linked list |
|---|---|---|
| Time per operation | $O(1)$ worst case | $O(1)$ worst case, plus a `malloc` or `free` |
| Capacity | fixed, or grown by copying | limited only by memory |
| Extra memory | the unused slots | two pointers in every node |
| Memory layout | items side by side, cache friendly | nodes scattered over the heap |

In practice the circular array is usually faster. The linked version is useful when a program must keep pointers to nodes in the middle of the deque and remove them later, as an [LRU cache](/hashing#lru-cache) does in the chapter on hashing.

> [!STRUX] Practice in Strux
> - [Deque in a circular array against deque as a doubly linked list](strux:compare/deque-array,deque-linked) runs both on the same operations; type `<1 <2 >3 < > <` into both and compare the work each one does.
> - [Deque in a circular array](strux:topic/deque-array) has the presets "Front only: a stack" and "Back in, front out: a queue"; predict the slot that each push writes before you press play.

## Input-restricted and output-restricted deques {#restricted-deques}

Two weaker forms of the deque appear in many exams. An **input-restricted deque** allows insertion at one end only, say the back, but deletion at both ends. An **output-restricted deque** allows insertion at both ends but deletion at one end only, say the front. Figure 1 shows both. Each is a full deque with one operation left out, so the circular array above implements an output-restricted deque with `push_front`, `push_back` and `pop_front`.

The classic question about them is which output orders they can produce. Suppose the items 1, 2, 3, 4 arrive in this order. Each item is inserted when it arrives, and items may be deleted at any time in between. Of the 24 possible orders, a stack can produce 14, and a deque can produce all 24. Each restricted deque produces 22, and the two it cannot produce are:

- for the input-restricted deque, 4 2 1 3 and 4 2 3 1;
- for the output-restricted deque, 4 1 3 2 and 4 2 3 1.

When 4 comes out first, the reasoning is short. Item 4 arrives last, so all four items must be inside before anything leaves. In the input-restricted deque they all entered at the back, so the deque holds 1 2 3 4 from front to back. After 4 leaves from the back, the next item must come from one of the two ends, so it is 1 or 3, and an order that starts 4 2 is impossible. In the output-restricted deque, 4 must have entered at the front, and the other three items will leave from the front in the order in which they stand. Each item went to one of the two ends when it arrived, so item 3, the last of them to arrive, stands at an end. The orders 1 3 2 and 2 3 1 put it in the middle.

**Problem.** The items 1, 2, 3, 4, 5 arrive in this order at an input-restricted deque that inserts at the back. Can it output 3 5 1 4 2? Can it output 3 5 2 1 4?

> [!SOLUTION] Show solution
>
> 1. For 3 5 1 4 2: insert 1, 2 and 3, so the deque holds 1 2 3. Delete 3 from the back. Insert 4 and 5, giving 1 2 4 5, and delete 5 from the back. The deque holds 1 2 4: delete 1 from the front, then 4 from the back, then 2. The output is 3 5 1 4 2, so this order is possible.
> 2. For 3 5 2 1 4: item 3 must leave before 4 arrives, while 1 and 2 are inside. The deque holds 1 2 3, and 3 leaves from the back, leaving 1 2.
> 3. Item 5 must leave next, so 4 and 5 are inserted at the back, giving 1 2 4 5, and 5 leaves from the back. The deque holds 1 2 4.
> 4. The next item out must be at an end, so it is 1 or 4. Item 2 is in the middle, so 3 5 2 1 4 is impossible.

<Quiz id="q3" />

## The monotonic deque and the sliding-window maximum {#monotonic-deque}

Here is the problem. Given an array $a$ of $n$ integers and a window size $k$, report the maximum of every window $a[i..i+k-1]$ of $k$ neighbours. There are $n - k + 1$ windows. For the array 1 3 -1 -3 5 3 6 7 and $k = 3$ there are 6 windows, and their maximums are 3 3 5 5 6 7.

The direct method finds each maximum from scratch with $k - 1$ comparisons, which gives $(n - k + 1)(k - 1)$ comparisons, which is $O(nk)$ and becomes $\Theta(n^2)$ when $k = n/2$. The usual [fixed-size sliding window](/array-problem-patterns#fixed-window) does not help here. A window sum can be updated in $O(1)$ by adding the value that enters and subtracting the value that leaves, but a maximum cannot be updated that way: when the maximum leaves, nothing tells us which value is the next largest.

The fix comes from one observation. Suppose $j < i$ and $a[j] \le a[i]$. Then $a[j]$ can never again be the answer for a window that contains $i$. Every later window that contains $j$ also contains $i$, because $j$ leaves first, and $a[i]$ is at least as large. So index $j$ can be forgotten as soon as $i$ arrives. The indices that survive have values that decrease from the oldest to the newest. A deque that keeps its values in sorted order like this is called a **monotonic deque**, and the maximum of the window is always at its front.

For each new index $i$ the algorithm does four things.

1. If the front index is $i - k$, it has left the window, so pop it from the front.
2. While the value at the back is at most $a[i]$, pop it from the back, because those values can never be the answer again.
3. Push $i$ at the back.
4. Once $i \ge k - 1$, the window $a[i-k+1..i]$ is complete, and its maximum is the value at the front.

The deque stores indices, because step 1 needs to know where the front value sits in the array. At most one index can expire per step: the indices in the deque increase from front to back, and the index $i - k$ is the only one that the window has just left, so an `if` is enough in step 1.

```c title="swmax.c"
#include <stdio.h>

#define MAXN 64

// Prints the largest value of every window of k neighbours in a[0..n-1].
void window_max(const int a[], int n, int k) {
    int dq[MAXN];                // indices; their values decrease front to back
    int head = 0, tail = 0;      // the deque is dq[head..tail-1]
    for (int i = 0; i < n; i++) {
        if (head < tail && dq[head] <= i - k)
            head++;              // the front index has left the window
        while (head < tail && a[dq[tail - 1]] <= a[i])
            tail--;              // a[i] outlives and outweighs them
        dq[tail++] = i;
        if (i >= k - 1)
            printf("%d%c", a[dq[head]], i == n - 1 ? '\n' : ' ');
    }
}

int main(void) {
    int a[] = {1, 3, -1, -3, 5, 3, 6, 7};
    window_max(a, 8, 3);
}
```

```text output-of="swmax.c"
3 3 5 5 6 7
```

<SeeLink src="verify/see/swmax.c" label="Step through this in See" />

The deque here is a plain array with two indices, `head` and `tail`, that only move right. Each index is pushed once, so $n$ slots are always enough and no wrap-around is needed. It is still a deque, because it pops at both ends.

Figure 3 follows the run. At $i = 4$ the value 5 arrives. First index 1, which holds 3, has left the window and expires at the front. Then 5 pops -3 and -1 from the back, because neither can ever be a maximum again, and the deque holds 5 alone. At $i = 5$ the value 3 is smaller than 5, so it waits behind it: when 5 leaves the window, 3 may become the maximum.

![A table with one row for each index i from 0 to 7. Columns: a[i]; the value that expired at the front; the values popped at the back; the deque values after the step; the maximum. i = 0, value 1, deque 1. i = 1, value 3 pops 1, deque 3. i = 2, value -1, deque 3 -1, maximum 3. i = 3, value -3, deque 3 -1 -3, maximum 3. i = 4, value 5: 3 expires, -3 and -1 are popped, deque 5, maximum 5. i = 5, value 3, deque 5 3, maximum 5. i = 6, value 6 pops 3 and 5, deque 6, maximum 6. i = 7, value 7 pops 6, deque 7, maximum 7.](figures/window-max.svg)

*Figure 3. The monotonic deque on 1 3 -1 -3 5 3 6 7 with $k = 3$. The values in the deque always decrease from front to back.*

The test `<=` in step 2 also pops an older value equal to $a[i]$. Keeping it with `<` would still give correct answers, but the deque would hold more items, because the newer copy of a value leaves the window later and makes the older one useless.

### Why the monotonic deque takes linear time {#amortized}

The `while` loop in step 2 can pop many items in a single step; at $i = 4$ it pops two, and in general one step can cost $\Theta(k)$. The total over the whole run is still linear.

> [!THEOREM] Linear time
> On an array of $n$ values, the sliding-window maximum makes $n$ pushes and at most $n$ pops in all, so it runs in $\Theta(n)$ time. The deque never holds more than $k$ indices, so it needs $O(k)$ extra space.

> [!PROOF]
> Every index is pushed exactly once, in step 3 of its own iteration. Every pop removes an index that was pushed earlier, and a popped index is never pushed again, so over the whole run there are at most as many pops as pushes, that is at most $n$. Apart from its pops, each iteration does a constant amount of work: one test at the front, one test at the back that ends the loop, and one push. The total is therefore $O(n)$, and since every value must be read, it is $\Theta(n)$. Every index in the deque lies in the current window $i - k + 1, \dots, i$, so the deque holds at most $k$ indices.

This is the [aggregate method](/dynamic-arrays-and-amortized-analysis#aggregate) of amortized analysis: the total cost of all the steps is bounded first, so each element costs $O(1)$ amortized, although one step may cost $\Theta(k)$. On the example, the run makes 8 pushes, 1 pop at the front and 6 pops at the back, and 1 index is left in the deque at the end. The same argument shows that the [monotonic stack](/introduction-to-stacks#monotonic-amortized) for the next greater element is linear.

A max-heap of (value, index) pairs would also work, removing an entry lazily when it reaches the top and its index has left the window. Buried old entries are never removed, so on an increasing array the heap grows to $n$ entries and the time is $O(n \log n)$. A structure that deletes the leaving value directly, such as a balanced search tree, gives $O(n \log k)$. The chapter on heaps builds a [binary heap](/heaps-priority-queues-and-heapsort#binary-heap). The deque is both simpler and faster.

> [!DEEPER] Going deeper
> **Shortest subarray with sum at least K.** When the array may hold negative numbers, the two-pointer [variable window](/array-problem-patterns#variable-window) of the array chapter fails, because extending a window can make its sum smaller. The solution uses [prefix sums](/prefix-sums-and-subarray-problems#prefix-sums) $P[0] = 0$ and $P[j] = a[0] + \dots + a[j-1]$, so that the subarray $a[i..j-1]$ has sum $P[j] - P[i]$. Keep a deque of indices whose prefix sums increase from front to back. For each $j$, first pop from the front while $P[j] - P[\text{front}] \ge K$, recording $j - \text{front}$ as a candidate length: no later $j$ can give that front a shorter subarray. Then pop from the back while $P[\text{back}] \ge P[j]$, because $j$ is a later start with a sum no larger, so it is a better start for every future end. Push $j$. Each index is pushed and popped at most once, so the whole search takes $\Theta(n)$ time.

<Quiz id="q4" />

### Sum of window minimum and maximum {#min-max-sum}

A variant asks, for every window of $k$ neighbours, for the minimum plus the maximum, and then for the total over all windows. Two monotonic deques run side by side. The deque for the maximum keeps decreasing values, as above. The deque for the minimum keeps increasing values, so it pops its back while the back value is at least $a[i]$. Each deque does linear work, so the total is still $\Theta(n)$.

**Problem.** Find the sum of the minimum and the maximum over all windows of size 3 of the array 2 5 -1 7 -3 -1 -2.

> [!SOLUTION] Show solution
>
> 1. The array has $n = 7$ values, so there are $7 - 3 + 1 = 5$ windows.
> 2. The windows, with their minimum and maximum:
>
>    $$
>    \begin{aligned}
>    [2, 5, -1]&: -1 + 5 = 4,\\
>    [5, -1, 7]&: -1 + 7 = 6,\\
>    [-1, 7, -3]&: -3 + 7 = 4,\\
>    [7, -3, -1]&: -3 + 7 = 4,\\
>    [-3, -1, -2]&: -3 + (-1) = -4.
>    \end{aligned}
>    $$
>
> 3. The total is $4 + 6 + 4 + 4 - 4 = 14$. In the third window, the 7 is still the maximum after the 5 has left; the deque for the maximum held 7 at its front since the second window.

<details><summary>Full program</summary>

```c title="minmax.c"
#include <stdio.h>

#define MAXN 64

// Sum of (minimum + maximum) over every window of k neighbours.
long window_min_max_sum(const int a[], int n, int k) {
    int lo[MAXN], hi[MAXN];      // lo: values increase front to back; hi: they decrease
    int lh = 0, lt = 0, hh = 0, ht = 0;
    long sum = 0;
    for (int i = 0; i < n; i++) {
        if (lh < lt && lo[lh] <= i - k) lh++;
        if (hh < ht && hi[hh] <= i - k) hh++;
        while (lh < lt && a[lo[lt - 1]] >= a[i]) lt--;
        while (hh < ht && a[hi[ht - 1]] <= a[i]) ht--;
        lo[lt++] = i;
        hi[ht++] = i;
        if (i >= k - 1) {
            printf("window ending at %d: min %d, max %d\n", i, a[lo[lh]], a[hi[hh]]);
            sum += a[lo[lh]] + a[hi[hh]];
        }
    }
    return sum;
}

int main(void) {
    int a[] = {2, 5, -1, 7, -3, -1, -2};
    printf("sum for k = 3: %ld\n", window_min_max_sum(a, 7, 3));
}
```

```text output-of="minmax.c"
window ending at 2: min -1, max 5
window ending at 3: min -1, max 7
window ending at 4: min -3, max 7
window ending at 5: min -3, max 7
window ending at 6: min -3, max -1
sum for k = 3: 14
```

</details>

<Quiz id="q5" />

## Queue problems {#queue-problems}

Each problem below uses a plain FIFO queue, sometimes with a stack or an array of counters beside it. They are short, and exams and interviews ask them because each one tests whether you can predict the order in which a queue releases its items. The circular-tour (gas station) and task-scheduler problems, which some books solve with queues, are greedy at heart and are solved in [greedy algorithms](/greedy-algorithms#gas-station).

### First non-repeating character in a stream {#first-unique}

Characters arrive one at a time. After each one, report the first character so far that has appeared exactly once, or `#` if there is none. Keep a count for every character and a queue of candidates in the order of their first appearance. When a character arrives for the first time, enqueue it. Then dequeue characters from the front for as long as their count is above 1. The front of the queue is the answer.

For the stream abcabd, the answer is a after each of a, b and c. The second a raises the count of a to 2, so a leaves the front and b becomes the answer. The second b removes b in the same way, and c becomes the answer. The d arrives behind c, so c stays the answer. The output is a a a b c c. For the stream aabc the output is a # b b, because after the second a no character has appeared exactly once.

Each character enters the queue at most once and leaves at most once, so a stream of $n$ characters costs $\Theta(n)$ time in all, $O(1)$ amortized per character. The queue holds at most one entry per distinct character, so at most 256 for bytes. The counts are indexed with an `unsigned char`. A plain `char` may be signed, and then a byte above 127, which UTF-8 text contains, would give a negative index.

<details><summary>Full program</summary>

```c title="firstuniq.c"
#include <stdio.h>

// After each character of s, print the first character seen exactly once so far, or #.
void first_unique(const char *s) {
    int freq[256] = {0};
    unsigned char q[256];        // each character enters at most once, so no wrap is needed
    int head = 0, tail = 0;
    for (int i = 0; s[i] != '\0'; i++) {
        unsigned char c = (unsigned char)s[i];   // a plain char may be negative
        if (++freq[c] == 1)
            q[tail++] = c;       // enqueue on the first sighting only
        while (head < tail && freq[q[head]] > 1)
            head++;              // dequeue characters that have repeated
        printf("%c%c", head < tail ? q[head] : '#', s[i + 1] ? ' ' : '\n');
    }
}

int main(void) {
    first_unique("abcabd");
    first_unique("aabc");
}
```

```text output-of="firstuniq.c"
a a a b c c
a # b b
```

</details>

### Generating binary numbers {#binary-numbers}

The task is to print the binary forms of the numbers 1 to $n$ in order, using a queue. Start with the string "1" in the queue. Then repeat $n$ times: dequeue a string $s$, print it, and enqueue $s$ followed by 0 and $s$ followed by 1.

```c title="binary.c"
#include <stdio.h>
#include <string.h>

#define CAP 64      // the queue receives 2n + 1 strings in all, so n <= 31 fits

int main(void) {
    char q[CAP][16];             // a queue of strings, stored in an array
    int head = 0, tail = 0, n = 10;
    strcpy(q[tail++], "1");
    for (int i = 0; i < n; i++) {
        const char *s = q[head++];                      // dequeue; slots are never reused
        printf("%s%c", s, i == n - 1 ? '\n' : ' ');
        strcpy(q[tail], s); strcat(q[tail++], "0");     // enqueue s0
        strcpy(q[tail], s); strcat(q[tail++], "1");     // enqueue s1
    }
    printf("left in the queue: %d\n", tail - head);
}
```

```text output-of="binary.c"
1 10 11 100 101 110 111 1000 1001 1010
left in the queue: 11
```

The method works because the strings form a binary tree in which the string $s$ has the two children $s0$ and $s1$, and a queue visits this tree level by level, a [level-order traversal](/binary-tree-traversals#level-order). Level $d$ holds the numbers with $d + 1$ bits in increasing order, and every number with fewer bits is smaller, so the strings come out as 1, 2, 3 and so on. Each iteration removes one string and adds two, so after $n$ iterations $n + 1$ strings are still waiting: 11 for $n = 10$. A version built on a linked queue must copy the string out of the front node before it frees the node. Returning a pointer into the node and using it after `free` is a use after free, which is undefined behaviour.

<Quiz id="q6" />

### Reversing the first k items {#reverse-first-k}

Given a queue and a number $k$, reverse the order of the first $k$ items and keep the others in their order. A stack does the reversal.

**Problem.** Reverse the first 3 items of the queue 10 20 30 40 50.

> [!SOLUTION] Show solution
>
> 1. Dequeue the first 3 items and push each onto a stack. The stack holds 10, 20, 30 with 30 on top, and the queue holds 40 50.
> 2. Pop the stack empty, enqueueing each item at the back. The queue becomes 40 50 30 20 10.
> 3. Move the first $n - k = 5 - 3 = 2$ items from the front to the back. The queue becomes 30 20 10 40 50.
> 4. Each item is moved a constant number of times, so the time is $\Theta(n)$ and the stack needs $\Theta(k)$ extra space. Forgetting step 3 leaves 40 50 30 20 10: the first three items are reversed but end up at the back.

### Interleaving the two halves {#interleave}

Given a queue of even length $n$, interleave its first half with its second half, so that 1 2 3 4 5 6 7 8 becomes 1 5 2 6 3 7 4 8. One extra queue is enough.

**Problem.** Interleave the queue 1 2 3 4 5 6 7 8 using one extra queue.

> [!SOLUTION] Show solution
>
> 1. Dequeue the first $n/2 = 4$ items into the extra queue. It holds 1 2 3 4, and the original queue holds 5 6 7 8.
> 2. Repeat 4 times: move the front item of the extra queue to the back of the original, then move the front item of the original to its own back.
> 3. After the first round the original holds 6 7 8 1 5, and after all four rounds it holds 1 5 2 6 3 7 4 8.
> 4. Every item moves a constant number of times: $\Theta(n)$ time and $n/2$ extra slots.
> 5. For odd $n$ the problem must say which half gets the extra item. If the first half gets it, move $\lceil n/2 \rceil$ items in step 1, repeat step 2 $\lfloor n/2 \rfloor$ times, and finish by moving the one item left in the extra queue: 1 2 3 4 5 becomes 1 4 2 5 3.

<details><summary>Full program</summary>

```c title="queueops.c"
#include <stdbool.h>
#include <stdio.h>

#define CAP 16

typedef struct { int items[CAP]; int front, count; } Queue;   // circular, with a count

bool enqueue(Queue *q, int x) {
    if (q->count == CAP) return false;
    q->items[(q->front + q->count) % CAP] = x;
    q->count++;
    return true;
}

bool dequeue(Queue *q, int *out) {
    if (q->count == 0) return false;
    *out = q->items[q->front];
    q->front = (q->front + 1) % CAP;
    q->count--;
    return true;
}

// Reverse the first k items with a stack, then rotate the other n - k to the back.
void reverse_first_k(Queue *q, int k) {
    int stack[CAP], top = 0, x, n = q->count;
    if (k < 0 || k > n) return;
    for (int i = 0; i < k; i++) { dequeue(q, &x); stack[top++] = x; }
    while (top > 0) enqueue(q, stack[--top]);
    for (int i = 0; i < n - k; i++) { dequeue(q, &x); enqueue(q, x); }
}

// 1 2 3 4 5 6 7 8 becomes 1 5 2 6 3 7 4 8 (even length).
void interleave(Queue *q) {
    Queue first = {.front = 0, .count = 0};
    int x, half = q->count / 2;
    for (int i = 0; i < half; i++) { dequeue(q, &x); enqueue(&first, x); }
    for (int i = 0; i < half; i++) {
        dequeue(&first, &x); enqueue(q, x);   // one from the first half
        dequeue(q, &x); enqueue(q, x);        // one from the second half
    }
}

void show(const char *label, const Queue *q) {
    printf("%s:", label);
    for (int i = 0; i < q->count; i++) printf(" %d", q->items[(q->front + i) % CAP]);
    printf("\n");
}

int main(void) {
    Queue a = {.front = 0, .count = 0}, b = {.front = 0, .count = 0};
    for (int v = 10; v <= 50; v += 10) enqueue(&a, v);
    reverse_first_k(&a, 3);
    show("reverse first 3", &a);
    for (int v = 1; v <= 8; v++) enqueue(&b, v);
    interleave(&b);
    show("interleaved", &b);
}
```

```text output-of="queueops.c"
reverse first 3: 30 20 10 40 50
interleaved: 1 5 2 6 3 7 4 8
```

</details>

### k queues in one array {#k-queues}

The task is to keep $k$ queues in one array of $n$ slots, so that an enqueue fails only when all $n$ slots are in use. Splitting the array into $k$ fixed parts of $n/k$ slots each is simple but wasteful, because one busy queue reports full while the others sit empty.

The standard solution builds linked lists inside arrays.

- `items[n]` holds the values. `next[n]` holds, for every slot, the next slot of the same chain, and -1 ends a chain.
- `front[k]` and `rear[k]` give the first and the last slot of each queue, or -1 for an empty queue.
- `free_head` is the first slot of the **free list**, a chain of all unused slots. At the start every slot is free, chained $0 \to 1 \to \dots \to n - 1$.

To enqueue $x$ into queue $j$, take the slot at the head of the free list, write $x$ there, and link the slot after `rear[j]`. To dequeue from queue $j$, unlink the slot `front[j]` and put it back at the head of the free list. Both are $O(1)$: a few array writes and no search. The links take $n + 2k$ integers besides the items, and the free list behaves as a stack of slots.

**Example.** Take $n = 6$ and $k = 3$. Enqueue 10 into queue 0, 20 into queue 1, 30 into queue 0 and 40 into queue 2; these take slots 0, 1, 2 and 3. A dequeue from queue 0 returns 10 and frees slot 0. Then 50 goes into queue 1 and takes slot 0 at once, so queue 1 now runs from slot 1 to slot 0. Figure 4 shows the final state.

![Two rows of 6 cells for slots 0 to 5. The items row holds 50, 20, 30 and 40 in slots 0 to 3; slots 4 and 5 are free. The next row holds -1, 0, -1, -1, 5, -1. Below: queue 0 has front 2 and rear 2 and holds 30; queue 1 has front 1 and rear 0 and holds 20, 50; queue 2 has front 3 and rear 3 and holds 40; the free list starts at 4, then 5.](figures/k-queues.svg)

*Figure 4. Three queues in 6 shared slots. Slot 0, freed by queue 0, now belongs to queue 1.*

<details><summary>Full program</summary>

```c title="kqueues.c"
#include <stdbool.h>
#include <stdio.h>

#define N 6     // slots shared by all the queues
#define K 3     // number of queues

int items[N];
int next[N];               // next slot in the same queue, or in the free list; -1 ends a chain
int front[K], rear[K];     // -1 when that queue is empty
int free_head;             // first free slot, -1 when every slot is in use

void init(void) {
    for (int i = 0; i < N; i++) next[i] = i + 1;
    next[N - 1] = -1;
    free_head = 0;
    for (int j = 0; j < K; j++) front[j] = rear[j] = -1;
}

bool enqueue(int j, int x) {
    if (free_head == -1) return false;     // all N slots are in use
    int i = free_head;
    free_head = next[i];                   // take slot i off the free list
    items[i] = x;
    next[i] = -1;
    if (rear[j] == -1) front[j] = i;       // queue j was empty
    else next[rear[j]] = i;
    rear[j] = i;
    return true;
}

bool dequeue(int j, int *out) {
    if (front[j] == -1) return false;      // queue j is empty
    int i = front[j];
    *out = items[i];
    front[j] = next[i];
    if (front[j] == -1) rear[j] = -1;
    next[i] = free_head;                   // give slot i back
    free_head = i;
    return true;
}

void show(int j) {
    printf("queue %d:", j);
    for (int i = front[j]; i != -1; i = next[i]) printf(" %d (slot %d)", items[i], i);
    printf("\n");
}

int main(void) {
    int x;
    init();
    enqueue(0, 10);
    enqueue(1, 20);
    enqueue(0, 30);
    enqueue(2, 40);
    if (dequeue(0, &x)) printf("dequeue from queue 0 gives %d\n", x);
    enqueue(1, 50);
    for (int j = 0; j < K; j++) show(j);
    printf("free list starts at slot %d\n", free_head);
}
```

```text output-of="kqueues.c"
dequeue from queue 0 gives 10
queue 0: 30 (slot 2)
queue 1: 20 (slot 1) 50 (slot 0)
queue 2: 40 (slot 3)
free list starts at slot 4
```

</details>

<Quiz id="q7" />

### Nearest 1 in a grid: multi-source BFS {#multi-source-bfs}

Given a grid of 0s and 1s, find for every cell the distance to the nearest cell that holds 1, counting steps up, down, left and right. A [breadth-first search](/graph-traversal#bfs) from one cell finds the distances from that cell in $O(RC)$ time on a grid of $R$ rows and $C$ columns. Running one search per cell, or one per 1, costs $O(RC)$ each time, which is $O((RC)^2)$ in the worst case.

**Multi-source BFS** needs only one search. Before the search starts, every 1 goes into the queue with distance 0. Then the search runs as usual: dequeue a cell, and give every neighbour that has not been reached yet the cell's distance plus one, then enqueue it. The queue releases all the cells at distance 0, then all the cells at distance 1, and so on, so the first time a cell is reached, it is reached from its nearest 1. One way to see this is to imagine an extra source cell joined to every 1: an ordinary search from it reaches each 1 after one step, and every other distance is one more than the multi-source search gives. Each cell is enqueued once and looks at its four neighbours once, so the search takes $\Theta(RC)$ time and space. [Graph traversal](/graph-traversal#multi-source) returns to multi-source BFS after [proving](/graph-traversal#bfs-shortest) that BFS finds shortest paths.

```c id="grid-key"
void nearest_one(void) {
    int qr[R * C], qc[R * C];        // each cell is enqueued at most once
    int head = 0, tail = 0;
    for (int r = 0; r < R; r++)
        for (int c = 0; c < C; c++) {
            dist[r][c] = -1;             // -1: not reached yet
            if (grid[r][c] == 1) {       // every source starts in the queue
                dist[r][c] = 0;
                qr[tail] = r; qc[tail++] = c;
            }
        }
    int dr[] = {-1, 1, 0, 0}, dc[] = {0, 0, -1, 1};
    while (head < tail) {
        int r = qr[head], c = qc[head++];
        for (int d = 0; d < 4; d++) {
            int nr = r + dr[d], nc = c + dc[d];
            if (nr < 0 || nr >= R || nc < 0 || nc >= C || dist[nr][nc] != -1)
                continue;
            dist[nr][nc] = dist[r][c] + 1;
            qr[tail] = nr; qc[tail++] = nc;
        }
    }
}
```

On a grid of 3 rows and 4 columns with 1s at row 0, column 3 and at row 1, column 1, the search starts with both 1s in the queue. The first wave reaches the 6 cells next to them, and the second wave reaches the remaining 4. Figure 5 shows the distances.

![Left: a grid of 3 rows and 4 columns with 1s at row 0, column 3 and row 1, column 1, and 0s elsewhere. Right: the distance from each cell to the nearest 1. Row 0 reads 2 1 1 0, row 1 reads 1 0 1 1, and row 2 reads 2 1 2 2. Cells at distance 0, 1 and 2 are shaded differently to show the two waves spreading from both sources at once.](figures/grid-bfs.svg)

*Figure 5. One search from both sources at once. Each wave is one step further from the nearest 1.*

<details><summary>Full program</summary>

```c title="grid.c"
#include <stdio.h>

#define R 3
#define C 4

int grid[R][C] = {
    {0, 0, 0, 1},
    {0, 1, 0, 0},
    {0, 0, 0, 0},
};
int dist[R][C];

void nearest_one(void) {
    int qr[R * C], qc[R * C];        // each cell is enqueued at most once
    int head = 0, tail = 0;
    for (int r = 0; r < R; r++)
        for (int c = 0; c < C; c++) {
            dist[r][c] = -1;             // -1: not reached yet
            if (grid[r][c] == 1) {       // every source starts in the queue
                dist[r][c] = 0;
                qr[tail] = r; qc[tail++] = c;
            }
        }
    int dr[] = {-1, 1, 0, 0}, dc[] = {0, 0, -1, 1};
    while (head < tail) {
        int r = qr[head], c = qc[head++];
        for (int d = 0; d < 4; d++) {
            int nr = r + dr[d], nc = c + dc[d];
            if (nr < 0 || nr >= R || nc < 0 || nc >= C || dist[nr][nc] != -1)
                continue;
            dist[nr][nc] = dist[r][c] + 1;
            qr[tail] = nr; qc[tail++] = nc;
        }
    }
}

int main(void) {
    nearest_one();
    for (int r = 0; r < R; r++)
        for (int c = 0; c < C; c++)
            printf("%d%c", dist[r][c], c == C - 1 ? '\n' : ' ');
}
```

```text output-of="grid.c"
2 1 1 0
1 0 1 1
2 1 2 2
```

</details>

On an open grid every distance is simply the smallest sum of row and column differences to a 1, which a careful reader can check in Figure 5. The search earns its keep when some cells are blocked: take a grid of oranges in which every fresh orange next to a rotten one rots each minute: the rotten oranges are the sources, empty cells stop the spread, and the answer is the largest distance reached (the number of minutes). If some fresh orange is never reached, the answer is -1. Besides the neighbour test, only that final check is new.

<Quiz id="q8" />

## Exercise and practice {#interview}

A last exercise ties the monotonic deque together. Change `window_max` so that it prints the minimum of every window instead. Which part of the code must change, and what does the new version print for the same array?

> [!SOLUTION] Show solution
>
> 1. The deque must now keep increasing values, so that the front holds the minimum. Only the test in step 2 changes: pop the back while its value is at least $a[i]$, that is, `<=` becomes `>=`.
> 2. The six windows of 1 3 -1 -3 5 3 6 7 with $k = 3$ have the minimums -1 -3 -3 -3 3 3.

The counts in the stream problem worked because characters are small integers that can index an array. For words, names or other large keys the same idea needs a table indexed by a key of any kind, which is what the next chapter, [hashing](/hashing#frequency-counting), builds.

> [!NOTE] Practice
> - [Do the brackets close properly?](/stacks-and-queues-problems-1#lc20); [Same text after the back key](/stacks-and-queues-problems-1#lc844); [Knock out equal neighbours](/stacks-and-queues-problems-1#lc1047); [A queue made of two stacks](/stacks-and-queues-problems-1#lc232)
> - [A stack made of one queue](/stacks-and-queues-problems-2#lc225); [Pings in a sliding time window](/stacks-and-queues-problems-2#lc933); [Average of the last k readings](/stacks-and-queues-problems-2#lc346)
> - [A stack that knows its minimum](/stacks-and-queues-problems-3#lc155); [Shortest form of a folder path](/stacks-and-queues-problems-3#lc71)
> - [Remove the fewest brackets](/stacks-and-queues-problems-4#lc1249); [Delete a pattern repeatedly](/stacks-and-queues-problems-4#lc1910)
> - [First larger value to the right](/monotonic-stack-problems-1#lc496); [Days until a warmer day](/monotonic-stack-problems-1#lc739)
> - [The next larger value in a circle](/monotonic-stack-problems-2#lc503); [Groups of cars at the finish line](/monotonic-stack-problems-2#lc853)
> - [Delete k digits, smallest number](/monotonic-stack-problems-3#lc402); [Smallest word, every letter once](/monotonic-stack-problems-3#lc316)
> - Harder: the all [12 Round 2 chapters](/stacks-and-queues-problems-5) of this pattern.
> - Elsewhere: [The largest value in every window](/sliding-window-problems-14#lc239); [When has every fruit spoiled?](/shortest-steps-by-bfs-problems-1#lc994); [The first letter that stands alone](/hash-maps-problems-1#lc387); [How far is the nearest zero?](/shortest-steps-by-bfs-problems-1#lc542)
