---
title: "Circular Linked Lists"
slug: "circular-linked-lists-one-step-at-a-time"
date: "2025-08-06T13:58:24.804Z"
updated: "2026-12-14"
description: "A circular linked list links its last node back to the first, so the list becomes a ring. This chapter keeps the ring by its tail pointer, builds every operation in C with its cost, closes a doubly linked list into a ring, and uses rings for round-robin scheduling and the Josephus problem."
tags: [data-structures, algorithms, linked-list, circular-linked-list, doubly-linked-list, josephus-problem, c]
series: "Data Structures and Algorithms"
series_order: 16
teaches: [circular-singly-list, tail-pointer-representation, do-while-traversal, circular-insert-front-via-tail, circular-insert-end, delete-first, delete-by-value-with-tail-update, count-nodes, circular-doubly-list, convert-singly-circular, concatenate-circular-lists, round-robin-josephus-application]
mentions: [node-and-head, self-referential-struct, traversal, insert-at-head, insert-at-tail, delete-by-key, pointer-to-pointer-head-update, freeing-a-list, header-sentinel-node, doubly-linked-node, prev-next-consistency-invariant, dll-delete-given-node, tail-pointer, circular-queue, round-robin, floyd-cycle-detection, middle-node, big-theta, strux-workbench]
prerequisites: [introduction-to-linked-lists, doubly-linked-lists-one-step-at-a-time]
merged_from: [circular-linked-lists-one-step-at-a-time]
---

In an ordinary singly linked list the last node's `next` pointer is NULL, and the list ends there. A circular linked list links the last node back to the first one instead. Following `next` from any node then visits every node and returns to the starting point, which suits anything that takes turns, such as processes that share a processor or players who sit round a table.

That one change also moves the special cases. With no NULL at the end, a traversal needs a different stopping test, and the most useful pointer to keep turns out to be the one to the last node rather than the first. This chapter builds a circular singly linked list in C one operation at a time, then closes a doubly linked list into a ring, and ends with two classic uses of rings: round-robin scheduling and the Josephus problem.

**Prerequisites:** [Singly linked lists](/introduction-to-linked-lists) for nodes on the heap, traversal and deleting by key, and [doubly linked lists](/doubly-linked-lists-one-step-at-a-time) for nodes with two links. The animations come from [Strux](/strux-the-dsa-workbench), which runs the same C code as this chapter.

## A ring of nodes {#ring}

The node of a circular list is the same struct as in a singly linked list: a value and a pointer to the next node. Only the way the nodes are linked changes.

> [!DEFINITION] Circular singly linked list
> A singly linked list in which the `next` field of the last node points to the first node. In a non-empty circular list every `next` field holds the address of a node, so following `next` pointers goes round the list for ever.

Figure 1 shows the list 10, 20, 30, 40. Starting at 10 and following `next` four times passes through 20, 30 and 40 and arrives back at 10. The links no longer say which node is first: the ring 10, 20, 30, 40 is also the ring 20, 30, 40, 10, read from a different place. The program decides where the list starts by the pointer it keeps. This chapter keeps a pointer to the last node, called `tail`, and the first node is then `tail->next`.

![A circular singly linked list of four nodes holding 10, 20, 30 and 40, drawn in a row with arrows from each node to the next and a long arrow from 40 back to 10. The pointer tail points to 40, and a label marks 10 as the first node, reached as tail->next. Below, a single node holding 7 whose next arrow loops back to itself, labelled a ring of one, and the empty list, where tail is NULL.](figures/ring.svg)

*Figure 1. A circular list held by its tail. The first node is one step from the tail. A ring of one node points to itself.*

Two small cases fix the conventions used in every function below.

- The empty list has no nodes, and `tail` is NULL. This is the only NULL pointer the structure ever contains.
- A list with one node is a ring of one. The node's `next` points to the node itself, so it is both the first and the last node, and `tail->next == tail`.

The same idea of wrapping round appears in circular buffers, such as the one shared by the producer and consumer in the [bounded-buffer problem](/bounded-buffer-problem). There an array index wraps round to 0 instead of a pointer; circular buffers are covered with [circular queues](/introduction-to-queues#circular-queue).

## Holding the ring by its tail {#tail-pointer}

With an ordinary list the natural handle is `head`, a pointer to the first node. For a ring, `head` is the weaker choice. Inserting a new first node changes two pointers: the new node's `next`, and the `next` of the last node, which must now point to the new node instead of the old first node. If the program keeps only `head`, it finds the last node by walking round all $n$ nodes, so inserting at the front costs $\Theta(n)$. If it keeps `tail`, the last node is `tail` itself and the first node is `tail->next`, so both ends are one step away.

| Operation | Held by `head` | Held by `tail` |
|---|---|---|
| Reach the first node | $O(1)$ | $O(1)$, `tail->next` |
| Reach the last node | $\Theta(n)$ | $O(1)$, `tail` |
| Insert at the front | $\Theta(n)$ | $O(1)$ |
| Insert at the end | $\Theta(n)$ | $O(1)$ |
| Delete the first node | $\Theta(n)$ | $O(1)$ |
| Delete the last node | $\Theta(n)$ | $\Theta(n)$ |

The costs are worst-case times for a ring of $n$ nodes. Deleting the last node stays slow even with `tail`, because the node before the tail becomes the new tail, and in a singly linked ring that node is found only by walking round from `tail->next`.

These costs assume each value stays in its node. A head-held ring can insert at the front in $O(1)$ by splicing the new node in after `head` and then swapping the two data fields, and can delete the first node of a ring of two or more by copying the second node's data into `head` and unlinking the second node. Both tricks move values between nodes, so any outside pointer to a node now sees a different value, and copying large records is expensive; holding the ring by its tail avoids them.

Here are the node and the two insertions. Each function takes the current tail and returns the new one, so the caller writes `tail = insert_front(tail, 5);`, in the same way that functions on singly linked lists [return the new head](/introduction-to-linked-lists#insert-front). The helper `new_node` allocates a node and sets its fields; it is in the full program [below](#convert-join).

```c id="ring-insert"
struct node {
    int data;
    struct node *next;          // the last node's next is the first node
};

// put value in a new node at the front; returns the tail
struct node *insert_front(struct node *tail, int value) {
    struct node *n = new_node(value);
    if (tail == NULL) {         // empty list: a ring of one
        n->next = n;
        return n;
    }
    n->next = tail->next;       // 1. point at the old first node
    tail->next = n;             // 2. the tail points at the new first node
    return tail;                // tail does not move
}

// the same splice, and then the new node becomes the tail
struct node *insert_end(struct node *tail, int value) {
    tail = insert_front(tail, value);
    return tail->next;
}
```

Inserting 5 at the front of 10, 20, 30, 40 makes two pointer writes and visits no other node. Write 1 points the new node, 5, at 10, the old first node, and write 2 points 40 at 5. Reading from `tail->next` now gives 5, 10, 20, 30, 40, and `tail` still points to 40. The order of the two writes matters. If `tail->next = n` ran first, the address of 10 would be lost, and `n->next = tail->next` would then point the new node at itself.

![Two rows of nodes. Top, before: 10, 20, 30, 40 with tail at 40 and an arrow from 40 back to 10. Bottom, after: 5, 10, 20, 30, 40 with tail still at 40; the arrow from 5 to 10 is marked write 1 and the arrow from 40 back to 5 is marked write 2.](figures/insert-front.svg)

*Figure 2. Inserting 5 at the front: two writes, and the tail does not move.*

<StruxReplay input="verify/strux/csll-front-5.json" label="Watch this insertion in Strux" />

Inserting at the end needs the same splice. In a ring the new last node also sits between the old last node and the first node; the only difference is which node `tail` points to afterwards. So `insert_end` calls `insert_front` and then moves `tail` one step forward, to the new node, which is `tail->next` right after the splice. Inserting 50 into 10, 20, 30, 40 this way gives 10, 20, 30, 40, 50 with `tail` at 50. On an empty list `insert_front` returns a ring of one, whose `next` is the node itself, so `insert_end` returns that node too. Strux shows `insert_end` written out in full, with `return n;` in place of the extra step; the two writes are the same. Inserting after any other node `p` uses the same two writes with `p` in place of `tail`, and when `p` is the tail the new node becomes the tail.

<Quiz id="q1" />

## Going once round with do-while {#traversal}

A traversal of a NULL-terminated list runs `while (p != NULL)`. A ring has no NULL, so the loop must instead stop when `p` comes back to the node it started from. The natural start is the first node, `tail->next`, and the natural stopping test is `p != tail->next`.

```c id="ring-traverse"
// print every value once, starting at the first node
void print_all(struct node *tail) {
    if (tail == NULL)
        return;
    struct node *p = tail->next;
    do {
        printf("%d ", p->data);
        p = p->next;
    } while (p != tail->next);
    printf("\n");
}

int count_nodes(struct node *tail) {
    if (tail == NULL)
        return 0;
    int count = 0;
    struct node *p = tail->next;
    do {
        count++;
        p = p->next;
    } while (p != tail->next);
    return count;
}
```

The test `p != tail->next` is false before the walk starts, because `p` starts at `tail->next`. A `while` loop tests its condition before the body and would print nothing at all. A `do`-`while` loop runs its body once before the first test; the body moves `p` off the starting node, and the loop then stops exactly when `p` returns. On the ring 10, 20, 30, 40 the body runs 4 times. The test after printing 10, 20 and 30 is true, and the test after printing 40, when `p` is back at 10, is false.

<StruxReplay input="verify/strux/csll-traverse-4.json" label="Watch this lap in Strux" />

The check for the empty list must come first. With `tail` NULL, the expression `tail->next` dereferences a null pointer, which is undefined behaviour. An equivalent loop stops after the tail instead: it visits `p`, and breaks out if `p == tail`. Both forms visit each node exactly once.

Counting the nodes is the same lap with a counter, so it costs $\Theta(n)$. Searching for a key is the same lap with a comparison: it returns the node as soon as it finds the key, and NULL once the lap is complete. A program that needs the length often can keep a count next to `tail` and update it in every insertion and deletion, which makes the length $O(1)$.

Freeing a ring needs the same care. The usual `while (p != NULL)` loop would go round for ever, and a loop that frees the first node and later tests against `tail->next` reads freed memory. The full program's `free_all` breaks the ring with `tail->next = NULL` first, and then frees an ordinary NULL-terminated list.

<Quiz id="q2" />

## Deleting the first node and deleting by value {#deleting}

Both deletions follow the rule of every linked list: change the predecessor's `next` so that it skips the node, then free the node. In a ring every node has a predecessor, and the first node's predecessor is the tail.

```c id="ring-delete"
struct node *delete_first(struct node *tail) {
    if (tail == NULL) return NULL;
    struct node *first = tail->next;
    if (first == tail) tail = NULL;      // it was the only node
    else tail->next = first->next;       // the tail skips over it
    free(first);
    return tail;
}

struct node *delete_key(struct node *tail, int key) {
    if (tail == NULL) return NULL;
    struct node *prev = tail, *curr = tail->next;
    while (curr->data != key) {
        if (curr == tail) return tail;   // a full lap: key is not here
        prev = curr;
        curr = curr->next;
    }
    if (curr == prev) tail = NULL;       // the only node
    else {
        prev->next = curr->next;         // close the ring over curr
        if (curr == tail) tail = prev;   // the tail went: move tail back
    }
    free(curr);
    return tail;
}
```

**Deleting the first node.** The first node is `tail->next`, so one write, `tail->next = first->next`, closes the ring over it, and the tail does not move. The one exception is a ring of one, where the first node is the tail itself. Deleting it empties the list, so `tail` becomes NULL. The test `first == tail` recognises this case. The deletion costs $O(1)$, which is why a ring held by its tail works as a [queue](/introduction-to-queues#linked-queue): insert at the end, delete the first node.

**Deleting by value.** The walk keeps `prev` one step behind `curr`, as in [a singly linked list](/introduction-to-linked-lists#delete). Because `prev` starts at `tail`, the first node already has a predecessor, and deleting it needs no special case: `prev->next = curr->next` then writes `tail->next`. Three details make the function correct.

- **The walk stops after the tail.** When `curr` is the tail and does not hold the key, all $n$ nodes have been compared, and one more step would start a second lap. The test `curr == tail` replaces the test for NULL.
- **Deleting the tail moves the tail.** If the node removed is the tail, `tail` must move back to `prev`. Otherwise it would point to freed memory, and the next operation on the list would use that memory, which is undefined behaviour.
- **A ring of one empties.** If the node is its own predecessor (`curr == prev`), it is the only node, and the list becomes empty.

Deleting 40 from 10, 20, 30, 40 shows the second case. The key is compared with 10, 20, 30 and 40, so the walk makes 4 key comparisons and `prev` stops at 30. Then 30's `next` becomes 10, `tail` moves to 30 and the node holding 40 is freed, which leaves the ring 10, 20, 30.

<StruxReplay input="verify/strux/csll-delete-tail.json" label="Watch the tail being deleted in Strux" />

A key held by the tail, or a key that is missing, costs $n$ key comparisons, so deleting by value takes $\Theta(n)$ time in the worst case. The function returns the same tail whether or not it found the key. A caller that needs to know can use a variant that returns a `bool` and updates the tail through a `struct node **` parameter, as [singly linked lists](/introduction-to-linked-lists#insert-front) do with the head.

<Quiz id="q3" />

## Converting and joining lists {#convert-join}

Turning an ordinary NULL-terminated list into a ring means finding its last node and pointing it at the first node. Finding the last node takes a walk of $\Theta(n)$. The opposite direction is $O(1)$: given the tail of a ring, `head = tail->next` followed by `tail->next = NULL` gives back an ordinary list.

Joining two rings is where the tail pointer pays off most. The joined ring must run through the nodes of the first ring, then those of the second, and back. So the last node of the first ring must point to the first node of the second, and the last node of the second must point to the first node of the first. With tails `a` and `b`, both last nodes are known and both first nodes are one step away.

```c id="ring-join"
// make a NULL-terminated list circular; returns its tail
struct node *to_circular(struct node *head) {
    if (head == NULL) return NULL;
    struct node *p = head;
    while (p->next != NULL)              // walk to the last node: O(n)
        p = p->next;
    p->next = head;
    return p;
}

// join ring b after ring a in O(1); returns the tail of the result
struct node *concat(struct node *a, struct node *b) {
    if (a == NULL) return b;
    if (b == NULL) return a;
    struct node *a_first = a->next;
    a->next = b->next;                   // a's last node -> b's first node
    b->next = a_first;                   // b's last node -> a's first node
    return b;
}
```

The first write overwrites `a->next`, which is the only pointer to the first node of `a`, so `concat` saves that node in `a_first` before the write. The tail of the joined ring is `b`, the last node of the second ring. Figure 3 shows the two writes for the rings 10, 20, 30 and 1, 2, 3.

![Top: two separate rings, 10, 20, 30 with tail a at 30, and 1, 2, 3 with tail b at 3, each with an arrow from its last node back to its first. Bottom: one ring 10, 20, 30, 1, 2, 3; the arrow from 30 to 1 is marked write 1 and the arrow from 3 back to 10 is marked write 2, and the tail of the result is b, which points to 3.](figures/concat.svg)

*Figure 3. Joining two rings held by their tails: two writes, whatever the lengths.*

If the two rings were held by their first nodes, the same join would have to walk both of them to find the last nodes, which takes $\Theta(n + m)$ time for rings of $n$ and $m$ nodes. After the join `a` and `b` point into one ring, so only the returned tail should be kept. Freeing the two old rings separately would free every node twice.

The complete program builds the ring 10, 20, 30, 40, runs each operation of this chapter so far, and joins a second ring made from the ordinary list 1, 2, 3.

<details><summary>Full program</summary>

```c title="ring.c"
#include <stdio.h>
#include <stdlib.h>

struct node {
    int data;
    struct node *next;          // the last node's next is the first node
};

// a new node on the heap, linked to nothing yet
struct node *new_node(int value) {
    struct node *n = malloc(sizeof *n);
    if (n == NULL) {
        perror("malloc");
        exit(1);
    }
    n->data = value;
    n->next = NULL;
    return n;
}

// put value in a new node at the front; returns the tail
struct node *insert_front(struct node *tail, int value) {
    struct node *n = new_node(value);
    if (tail == NULL) {         // empty list: a ring of one
        n->next = n;
        return n;
    }
    n->next = tail->next;       // 1. point at the old first node
    tail->next = n;             // 2. the tail points at the new first node
    return tail;                // tail does not move
}

// the same splice, and then the new node becomes the tail
struct node *insert_end(struct node *tail, int value) {
    tail = insert_front(tail, value);
    return tail->next;
}

// print every value once, starting at the first node
void print_all(struct node *tail) {
    if (tail == NULL)
        return;
    struct node *p = tail->next;
    do {
        printf("%d ", p->data);
        p = p->next;
    } while (p != tail->next);
    printf("\n");
}

int count_nodes(struct node *tail) {
    if (tail == NULL)
        return 0;
    int count = 0;
    struct node *p = tail->next;
    do {
        count++;
        p = p->next;
    } while (p != tail->next);
    return count;
}

struct node *delete_first(struct node *tail) {
    if (tail == NULL) return NULL;
    struct node *first = tail->next;
    if (first == tail) tail = NULL;      // it was the only node
    else tail->next = first->next;       // the tail skips over it
    free(first);
    return tail;
}

struct node *delete_key(struct node *tail, int key) {
    if (tail == NULL) return NULL;
    struct node *prev = tail, *curr = tail->next;
    while (curr->data != key) {
        if (curr == tail) return tail;   // a full lap: key is not here
        prev = curr;
        curr = curr->next;
    }
    if (curr == prev) tail = NULL;       // the only node
    else {
        prev->next = curr->next;         // close the ring over curr
        if (curr == tail) tail = prev;   // the tail went: move tail back
    }
    free(curr);
    return tail;
}

// make a NULL-terminated list circular; returns its tail
struct node *to_circular(struct node *head) {
    if (head == NULL) return NULL;
    struct node *p = head;
    while (p->next != NULL)              // walk to the last node: O(n)
        p = p->next;
    p->next = head;
    return p;
}

// join ring b after ring a in O(1); returns the tail of the result
struct node *concat(struct node *a, struct node *b) {
    if (a == NULL) return b;
    if (b == NULL) return a;
    struct node *a_first = a->next;
    a->next = b->next;                   // a's last node -> b's first node
    b->next = a_first;                   // b's last node -> a's first node
    return b;
}

// break the ring, then free it as an ordinary list
void free_all(struct node *tail) {
    if (tail == NULL)
        return;
    struct node *p = tail->next;
    tail->next = NULL;
    while (p != NULL) {
        struct node *next = p->next;
        free(p);
        p = next;
    }
}

int main(void) {
    struct node *tail = NULL;
    for (int v = 10; v <= 40; v += 10)
        tail = insert_end(tail, v);
    printf("start:          "); print_all(tail);
    printf("count:          %d\n", count_nodes(tail));
    tail = insert_front(tail, 5);
    printf("insert_front 5: "); print_all(tail);
    tail = insert_end(tail, 50);
    printf("insert_end 50:  "); print_all(tail);
    tail = delete_first(tail);
    printf("delete_first:   "); print_all(tail);
    tail = delete_key(tail, 50);
    printf("delete_key 50:  "); print_all(tail);
    tail = delete_key(tail, 99);
    printf("delete_key 99:  "); print_all(tail);
    printf("tail %d, first %d\n", tail->data, tail->next->data);

    struct node *head = new_node(1);     // an ordinary list 1 -> 2 -> 3 -> NULL
    head->next = new_node(2);
    head->next->next = new_node(3);
    struct node *other = to_circular(head);
    printf("other ring:     "); print_all(other);
    tail = concat(tail, other);
    printf("joined:         "); print_all(tail);
    printf("count:          %d\n", count_nodes(tail));
    free_all(tail);
    return 0;
}
```

</details>

```text output-of="ring.c"
start:          10 20 30 40
count:          4
insert_front 5: 5 10 20 30 40
insert_end 50:  5 10 20 30 40 50
delete_first:   10 20 30 40 50
delete_key 50:  10 20 30 40
delete_key 99:  10 20 30 40
tail 40, first 10
other ring:     1 2 3
joined:         10 20 30 40 1 2 3
count:          7
```

Deleting 50 removes the tail, and the line `tail 40, first 10` shows that the tail moved back to 40 while the first node stayed 10. Deleting 99 goes once round the ring, finds nothing and leaves it unchanged. The joined ring holds the 4 nodes of the first ring followed by the 3 nodes of the second.

<Quiz id="q4" />

> [!STRUX] Practice in Strux
> - [Insert at the front against insert at the end](strux:compare/csll-insert-front,csll-insert-end) runs both insertions side by side; type the list 10 20 30 40 and the value 5 into both, and watch which one moves the tail.
> - [Delete a key with a sentinel](strux:topic/sentinel-delete) deletes from an ordinary list that starts with a [dummy node](/introduction-to-linked-lists#sentinel); compare how the dummy node, like the tail in a ring, gives the first node a predecessor.

## Circular doubly linked lists {#doubly}

> [!DEFINITION] Circular doubly linked list
> A doubly linked list in which the `next` field of the last node points to the first node and the `prev` field of the first node points to the last node. Every node has two neighbours, and no link is NULL.

In this list a pointer to the first node is enough, because `head->prev` is the last node, the node that an ordinary doubly linked list keeps in a separate [tail pointer](/doubly-linked-lists-one-step-at-a-time#tail). Both ends are one step from `head`. Since every node also knows its predecessor, deleting the last node takes $O(1)$ time as well, the one end operation the singly linked ring could not do quickly.

![A circular doubly linked list of four nodes 10, 20, 30, 40, each drawn with a prev cell, a value and a next cell. Forward arrows run from each node to the next and backward arrows from each node to the previous one. A long next arrow runs from 40 back to 10 below the row, and a long prev arrow runs from 10 to 40 above the row. The pointer head points to 10.](figures/cdll.svg)

*Figure 4. A circular doubly linked list. The last node is head->prev, one step from the head.*

```c id="cdll-insert"
struct node {
    int data;
    struct node *prev, *next;    // head->prev is the last node
};

// put value in a new node after the last one; returns the head
struct node *insert_end(struct node *head, int value) {
    struct node *n = new_node(value);
    if (head == NULL) {          // a ring of one: its own neighbour twice
        n->next = n->prev = n;
        return n;
    }
    struct node *last = head->prev;   // one step back, no walk
    n->next = head;              // 1
    n->prev = last;              // 2
    last->next = n;              // 3
    head->prev = n;              // 4
    return head;
}

// the same four writes; then the new node becomes the head
struct node *insert_front(struct node *head, int value) {
    head = insert_end(head, value);
    return head->prev;
}
```

Inserting at the end makes four pointer writes. Writes 1 and 2 set the new node's own links, which changes nothing in the ring yet. Writes 3 and 4 take the new node in: the old last node's `next` and the head's `prev` now point to it. For 10, 20, 30, 40 and the value 50, `last` points to 40, and the four writes point 50 forward to 10, 50 back to 40, 40 forward to 50 and 10 back to 50. The list reads 10, 20, 30, 40, 50 forwards and 50, 40, 30, 20, 10 backwards.

<StruxReplay input="verify/strux/cdll-insert-50.json" label="Watch the four writes in Strux" />

Inserting at the front is the same splice followed by one more step. After `insert_end` the new node is `head->prev`, and making it the head puts it first. This is the mirror image of `insert_end` in the singly linked ring, which spliced in front and then moved the tail forward.

Deleting a node `p` takes [two writes](/doubly-linked-lists-one-step-at-a-time#delete), `p->prev->next = p->next` and `p->next->prev = p->prev`, and neither needs a NULL check, because both neighbours always exist. Two cases remain. If `p` is the only node (`p->next == p`), the list becomes empty; if `p` is the head, the head moves to `p->next`. The full program below inserts 50 at the end and 5 at the front, deletes the first node, the last node and then 30 from the middle, and then deletes the rest one by one. Each line prints one lap forwards, a bar, and one lap backwards.

<details><summary>Full program</summary>

```c title="cdll.c"
#include <stdio.h>
#include <stdlib.h>

struct node {
    int data;
    struct node *prev, *next;    // head->prev is the last node
};

struct node *new_node(int value) {
    struct node *n = malloc(sizeof *n);
    if (n == NULL) {
        perror("malloc");
        exit(1);
    }
    n->data = value;
    n->prev = n->next = NULL;
    return n;
}

// put value in a new node after the last one; returns the head
struct node *insert_end(struct node *head, int value) {
    struct node *n = new_node(value);
    if (head == NULL) {          // a ring of one: its own neighbour twice
        n->next = n->prev = n;
        return n;
    }
    struct node *last = head->prev;   // one step back, no walk
    n->next = head;              // 1
    n->prev = last;              // 2
    last->next = n;              // 3
    head->prev = n;              // 4
    return head;
}

// the same four writes; then the new node becomes the head
struct node *insert_front(struct node *head, int value) {
    head = insert_end(head, value);
    return head->prev;
}

// unlink node p from the ring; returns the head
struct node *delete_node(struct node *head, struct node *p) {
    if (p->next == p) {          // the only node
        free(p);
        return NULL;
    }
    p->prev->next = p->next;
    p->next->prev = p->prev;
    if (p == head)
        head = p->next;
    free(p);
    return head;
}

// one lap forwards from head, then one lap backwards from the last node
void print_both(struct node *head) {
    if (head == NULL) {
        printf("(empty)\n");
        return;
    }
    struct node *p = head;
    do {
        printf("%d ", p->data);
        p = p->next;
    } while (p != head);
    printf("| ");
    p = head->prev;
    do {
        printf("%d ", p->data);
        p = p->prev;
    } while (p != head->prev);
    printf("\n");
}

int main(void) {
    struct node *head = NULL;
    for (int v = 10; v <= 40; v += 10)
        head = insert_end(head, v);
    head = insert_end(head, 50);
    printf("insert_end 50:  "); print_both(head);
    head = insert_front(head, 5);
    printf("insert_front 5: "); print_both(head);
    head = delete_node(head, head);              // the first node
    head = delete_node(head, head->prev);        // the last node
    head = delete_node(head, head->next->next);  // 30, in the middle
    printf("three deleted:  "); print_both(head);
    while (head != NULL)
        head = delete_node(head, head);
    printf("all deleted:    "); print_both(head);
    return 0;
}
```

```text output-of="cdll.c"
insert_end 50:  10 20 30 40 50 | 50 40 30 20 10
insert_front 5: 5 10 20 30 40 50 | 50 40 30 20 10 5
three deleted:  10 20 40 | 40 20 10
all deleted:    (empty)
```

</details>

> [!DEEPER] Going deeper
> The standard list type of the Linux kernel is a circular doubly linked list with a [sentinel](/introduction-to-linked-lists#sentinel). A `struct list_head` has only `next` and `prev`, and it is embedded inside the structure being listed. The list itself is one extra `list_head`, the sentinel, which holds no data; an empty list is a sentinel whose `next` and `prev` both point to itself. `list_add` inserts right after the sentinel, which gives a stack, and `list_add_tail` inserts right before it, which is the end of the list and gives a queue. Because the sentinel is always there, no insertion or deletion has to handle an empty list or move a head pointer: every node, including the first and the last, has two real neighbours.
>
> Reversing a ring is simpler than reversing an ordinary list, because no end needs special treatment. In a singly linked ring, walk once round with `prev`, `curr` and `next` as in [an ordinary list](/dsa-linked-lists#reverse), starting with `prev = tail` and `curr = tail->next`. When the lap ends every `next` points backwards, and the old first node is the new tail. Reversing a circular doubly linked list needs one lap that [swaps `next` and `prev`](/doubly-linked-lists-one-step-at-a-time#reverse) in every node. Afterwards the old last node comes first, and since the head's fields have been swapped, that node is the new `head->next`. A sort that only swaps the data fields of nodes leaves every link as it was, so nothing needs repairing afterwards.

<Quiz id="q5" />

> [!STRUX] Practice in Strux
> - [Delete a key from a circular doubly linked list](strux:topic/cdll-delete) has presets for a middle node, the head, the only node and a missing key; before playing each one, predict whether the head moves.
> - [Circular against ordinary doubly linked deletion](strux:compare/cdll-delete,dll-delete) runs the two deletions side by side; type the list 10 20 30 40 and the key 10 into both, and count the NULL tests the ring does not need.

## Round robin and the Josephus problem {#applications}

**Round robin.** A round-robin scheduler gives each ready process a fixed time slice, the quantum, in turn. Keep the ready processes in a ring held by `tail`; the process to run next is `tail->next`. When its quantum ends, one of two things happens.

- If the process still has work left, it goes to the back of the line. In a ring that is one assignment, `tail = tail->next`: the process that just ran becomes the tail, and its successor becomes the first node. No node moves and no link changes.
- If the process has finished, `delete_first` removes it.

Take three processes that need A 5, B 2 and C 4 units of processor time, with a quantum of 2 units, starting at time 0 with the ring A, B, C. The table lists the ring after each quantum from its first node to its tail.

| Time | Runs | Left | Ring after |
|---|---|---|---|
| 0 to 2 | A | 3 | B, C, A |
| 2 to 4 | B | 0 | C, A |
| 4 to 6 | C | 2 | A, C |
| 6 to 8 | A | 1 | C, A |
| 8 to 10 | C | 0 | A |
| 10 to 11 | A | 0 | empty |

B finishes at time 4, C at 10 and A at 11. Each step costs $O(1)$ list work whatever the number of processes. Scheduling itself, with the choice of quantum and the cost of switching between processes, is covered in [round-robin scheduling](/priority-and-round-robin-scheduling) in the operating systems series, which builds on the overview in [process scheduling](/process-scheduling).

**The Josephus problem.** $n$ people stand in a circle, numbered 1 to $n$. Counting starts at person 1, and every $k$-th person counted leaves the circle; the count then goes on with the next person. The problem asks which position is the last one left. A ring of $n$ nodes simulates it directly, and deleting the node after a known node costs $O(1)$.

```c title="josephus.c"
#include <stdio.h>
#include <stdlib.h>

struct node { int data; struct node *next; };

int main(void) {
    int n = 7, k = 3;
    struct node *tail = NULL;
    for (int i = 1; i <= n; i++) {       // the ring 1, 2, ..., n
        struct node *p = malloc(sizeof *p);
        if (p == NULL) return 1;
        p->data = i;
        p->next = tail ? tail->next : p;
        if (tail) tail->next = p;
        tail = p;
    }
    while (tail->next != tail) {         // more than one person left
        for (int c = 1; c < k; c++)      // pass over k - 1 people
            tail = tail->next;
        struct node *out = tail->next;   // the k-th person leaves
        printf("%d ", out->data);
        tail->next = out->next;
        free(out);
    }
    printf("\nsurvivor: %d\n", tail->data);
    free(tail);
}
```

```text output-of="josephus.c"
3 6 2 7 5 1
survivor: 4
```

The program uses `tail` as the node just before the person who counts "one". At the start that is the tail, since the first person is `tail->next`. Each round moves `tail` forward $k - 1$ times, so that the $k$-th person is `tail->next`, unlinks that node and frees it. The next count then starts at the node after the one removed, which is the new `tail->next`, so `tail` is again in the right place. The loop ends when the last node is its own successor. For $n = 7$ and $k = 3$ the people leave in the order 3, 6, 2, 7, 5, 1, and person 4 survives.

![Seven positions numbered 1 to 7 placed round a circle. Next to each position is the round in which it leaves: position 3 in round 1, 6 in round 2, 2 in round 3, 7 in round 4, 5 in round 5, 1 in round 6. Position 4 is highlighted as the survivor.](figures/josephus.svg)

*Figure 5. The Josephus problem for n = 7 and k = 3: the round in which each position leaves.*

The simulation makes $n - 1$ rounds of $k - 1$ steps and one deletion each, so it takes $\Theta(nk)$ time and $\Theta(n)$ space for the nodes. The [interview questions](#interview) below show how to find the survivor in $\Theta(n)$ time without building the ring.

<Quiz id="q6" />

## Interview questions {#interview}

**Find the survivor without a list.** The Josephus problem has $n$ people and count $k$. Compute the winner in $\Theta(n)$ time and $O(1)$ extra space.

> [!SOLUTION] Show solution
>
> 1. Number the people from 0 to $i - 1$ and let $J(i)$ be the 0-based position of the survivor in a circle of $i$ people when counting starts at position 0. With one person, $J(1) = 0$.
> 2. In a circle of $i$ people the first person to leave is at position $(k - 1) \bmod i$. The count then restarts at the next position, $k \bmod i$. Renumber the $i - 1$ people who remain so that this position becomes 0: the survivor of the smaller circle, $J(i - 1)$, is the same person, and in the old numbering it stands at
>
>    $$
>    J(i) = \bigl(J(i - 1) + k\bigr) \bmod i .
>    $$
>
> 3. For $n = 7$ and $k = 3$ the values $J(1), \dots, J(7)$ are 0, 1, 1, 0, 3, 0, 3. The survivor is position $J(7) + 1 = 4$ in the 1-based numbering, as in the simulation.
> 4. The loop keeps one value, so it takes $\Theta(n)$ time and $O(1)$ extra space.

**Detect whether a list is circular.** Given `head`, decide whether the list is circular (the last node points back to `head`) or NULL-terminated.

> [!SOLUTION] Show solution
>
> 1. An empty list is usually counted as circular, since no node points to NULL. Otherwise start at `head->next` and step forward.
> 2. Reaching NULL means the list ends, so it is not circular. Reaching `head` again means the list is circular.
> 3. Each node is visited at most once, so the test takes $\Theta(n)$ time and $O(1)$ space.
> 4. The test relies on the promise that a circular list returns to `head`. If the last node may point to any node, for example 1, 2, 3, 4 with 4 pointing back to 2, the walk meets neither NULL nor `head` and loops for ever. That general question is cycle detection, solved in $O(1)$ space by Floyd's fast and slow pointers in [linked list techniques](/dsa-linked-lists#floyd).

**Split a circular list into two halves.** Split a ring of $n$ nodes into two rings, the first with $\lceil n/2 \rceil$ nodes and the second with $\lfloor n/2 \rfloor$.

> [!SOLUTION] Show solution
>
> 1. Assume $n \ge 2$. Start `slow` and `fast` at the first node; these are the [fast and slow pointers](/dsa-linked-lists#middle) that find the middle of an ordinary list. While `fast` can take two more steps without returning to the first node, move `slow` one step and `fast` two.
> 2. When the loop stops, `slow` is the last node of the first half, and `fast` is the last node of the ring or the one before it; in the second case move `fast` one more step.
> 3. The second half starts at `slow->next`. Close the halves with `fast->next = slow->next` (the second ring) and `slow->next = first` (the first ring).
> 4. For 1, 2, 3, 4, 5 the halves are 1, 2, 3 and 4, 5; for 1 to 6 they are 1, 2, 3 and 4, 5, 6. One pass, so $\Theta(n)$ time and $O(1)$ space. If the ring keeps its length, a single pointer can instead walk $\lceil n/2 \rceil - 1$ steps from the first node.

**Insert into a sorted circular list.** Given a node of a sorted ring, which need not be the smallest, and a value, insert the value so that the ring stays sorted.

> [!SOLUTION] Show solution
>
> 1. Walk with `prev` and `curr = prev->next` for at most one lap.
> 2. Insert between them if `prev->data <= x <= curr->data`.
> 3. Insert between them as well if `prev->data > curr->data`, the place where the largest value wraps round to the smallest, and $x$ is at least the largest or at most the smallest value.
> 4. If a full lap finds neither place, all values are equal, and any position keeps the ring sorted. An empty ring becomes a ring of one. The walk takes $\Theta(n)$ time in the worst case.

<Quiz id="q7" />

> [!NOTE] Practice
> - Elsewhere: [The last friend left in a circle](/math-and-number-theory-problems-6#lc1823); [Does the chain loop back?](/linked-lists-problems-2#lc141)

A ring is a cycle on purpose, and the code in this chapter always knows where the lap ends. The next chapter, [linked list techniques](/dsa-linked-lists), deals with lists that may contain a cycle by mistake: Floyd's fast and slow pointers detect one without any extra memory, and the same two pointers find the middle of a list.
