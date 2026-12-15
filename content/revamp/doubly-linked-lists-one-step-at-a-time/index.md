---
title: "Doubly Linked Lists"
slug: "doubly-linked-lists-one-step-at-a-time"
date: "2025-08-06T13:51:19.558Z"
updated: "2026-12-14"
description: "A doubly linked list gives every node a link to the node before it as well as the node after it. This chapter builds one step by step and shows how that extra link lets a program delete a node it holds, work at the tail and walk backwards without searching from the head."
tags: [data-structures, algorithms, linked-list, doubly-linked-list, c]
series: "Data Structures and Algorithms"
series_order: 15
teaches: [doubly-linked-node, prev-next-consistency-invariant, dll-insert-head, dll-insert-after, dll-insert-tail, dll-delete-given-node, backward-traversal, dll-reverse-by-swapping-links, tail-pointer, dll-sorted-insert]
mentions: [self-referential-struct, node-and-head, traversal, insert-at-head, insert-at-tail, delete-tail, delete-by-key, freeing-a-list, pointer-to-pointer-head-update, linked-list-vs-array, deque-adt, lru-cache-hash-plus-dll, lru, circular-doubly-list, flatten-multilevel-list, dangling-pointer, error-signalling-vs-sentinel-values, stability, insertion-sort, strux-workbench]
prerequisites: [introduction-to-linked-lists]
merged_from: [doubly-linked-lists-one-step-at-a-time]
---

A singly linked list can only be walked forwards. Each node knows the node after it and nothing about the node before it, so two everyday jobs turn into walks from the head: removing a node that the program already holds a pointer to, because its predecessor must be found first, and removing the last node, for the same reason. A **doubly linked list** gives every node a second pointer, to the node before it. With that field both jobs take constant time, and the program can walk the list backwards as easily as forwards. The price is one more pointer in every node and twice as many links to keep correct.

This chapter builds a doubly linked list one step at a time, in the same order as the chapter on singly linked lists: the node, building and walking, inserting, deleting, and then reversing and keeping the list sorted. The functions are written the way [Strux](/strux-the-dsa-workbench) animates them, so each replay button runs the same code on the same numbers.

**Prerequisites:** [Singly linked lists](/introduction-to-linked-lists) for nodes on the heap, traversal and updating `head`, and the C chapters on [structures](/you-need-structures) and [dynamic memory](/dynamic-memory-in-c).

## The node and its two links {#node}

A node holds its data and two pointers. `next` points to the node after it, as in a singly linked list, and `prev` points to the node before it. The first node has no predecessor, so its `prev` is `NULL`, and the last node has no successor, so its `next` is `NULL`. The program reaches the list through `head`, a pointer to the first node.

Suppose three nodes holding 10, 20 and 30 sit at addresses 1000, 2000 and 3000. The middle node stores 1000 in `prev` and 3000 in `next`. A link is the address where the whole neighbouring node begins. It does not point at one field inside the neighbour, even though pictures often draw the arrow ending at a field.

![Three boxes in a row at addresses 1000, 2000 and 3000, each with three rows: prev, data and next. The first holds prev NULL, data 10, next 2000; the second prev 1000, data 20, next 3000; the third prev 2000, data 30, next NULL. Arrows along the bottom row run forwards from each node to the next one, and arrows along the top row run backwards. A box labelled head, holding 1000, points down at the first node.](figures/dll-node.svg)

*Figure 1. A doubly linked list of three nodes. Every link holds the address of a whole node.*

The program below builds this list by hand and walks it in both directions.

```c title="node.c"
#include <stdio.h>
#include <stdlib.h>

struct node {
    int data;
    struct node *prev;   // the node before this one, or NULL
    struct node *next;   // the node after this one, or NULL
};

int main(void) {
    struct node *a = malloc(sizeof *a), *b = malloc(sizeof *b), *c = malloc(sizeof *c);
    if (a == NULL || b == NULL || c == NULL) return 1;
    a->data = 10;  a->prev = NULL;  a->next = b;
    b->data = 20;  b->prev = a;     b->next = c;
    c->data = 30;  c->prev = b;     c->next = NULL;

    printf("forwards:");
    for (struct node *p = a; p != NULL; p = p->next) printf(" %d", p->data);
    printf("\nbackwards:");
    for (struct node *p = c; p != NULL; p = p->prev) printf(" %d", p->data);
    printf("\nb->next->prev == b is %d\n", b->next->prev == b);
    printf("one node takes %zu bytes\n", sizeof(struct node));
    free(a);  free(b);  free(c);
    return 0;
}
```

<SeeLink src="verify/see/node.c" label="Step through this in See" />

It prints 10 20 30 forwards and 30 20 10 backwards, prints 1 for the test `b->next->prev == b`, and reports that one node takes 24 bytes. On a typical 64-bit machine an `int` takes 4 bytes and a pointer 8. A pointer must start at a multiple of 8, so the compiler puts 4 bytes of padding after `data`, and the node takes $4 + 4 + 8 + 8 = 24$ bytes. A singly linked node with one pointer takes $4 + 4 + 8 = 16$ bytes, so here the second pointer makes every node half as large again.

In See, a 32-bit machine where a pointer takes 4 bytes, the same node takes 12 bytes.

## The link invariant {#invariant}

Every operation in this chapter must leave the list in a state that satisfies one rule, the **link invariant**:

- `head->prev` is `NULL` when the list is not empty, and the last node's `next` is `NULL`;
- for every node `p` that has a successor, `p->next->prev == p`;
- for every node `p` that has a predecessor, `p->prev->next == p`.

In words, every forward link has a backward link to match it. The second and third lines describe the same pair of links from its two ends. A program that walks forwards from a `head` whose `prev` is `NULL` and checks only the second line has therefore checked the third as well: every node other than the first is reached as `p->next` from some node `p`, and the check found that its `prev` is that `p`. The function `links_ok` in this chapter's full program does exactly this walk, and the program calls it after every operation.

The invariant is why every update in this chapter comes in pairs. A singly linked insertion or deletion changes one link between two nodes, while a doubly linked one must change the links in both directions. A bug that updates only one direction leaves a list that prints correctly forwards and wrongly backwards, so printing in both directions is the cheapest test of any doubly linked list code.

<Quiz id="q1" />

## Building a list and walking it backwards {#build}

Building a list from an array uses a second pointer, `tail`, that remembers the last node so far. Each new node is linked to `tail` in both directions and then becomes the new `tail`. The first node is the exception, because there is no `tail` to link to yet, so it becomes `head`.

```c id="walk"
// build a list from an array; tail remembers the last node so far
struct node *build(const int *values, int count) {
    struct node *head = NULL, *tail = NULL;
    for (int i = 0; i < count; i++) {
        struct node *n = new_node(values[i]);
        if (head == NULL) {
            head = n;                   // the first node
        } else {
            tail->next = n;             // forward link from the old last node
            n->prev = tail;             // back link from the new one
        }
        tail = n;
    }
    return head;
}

// print from the last node to the first
void print_backward(const struct node *head) {
    if (head == NULL) return;
    const struct node *p = head;
    while (p->next != NULL)             // phase 1: run to the last node
        p = p->next;
    for (; p != NULL; p = p->prev)      // phase 2: come back along prev
        printf(" %d", p->data);
}
```

`new_node` allocates a node, stores the value and sets both links to `NULL`. If `malloc` fails, the chapter's programs print a message and stop; a library would return a status to its caller instead.

`print_backward` works in two phases. It first runs forwards to the last node, the one whose `next` is `NULL`, and then comes back along `prev`, printing as it goes. On the list 10, 20, 30, 40 it makes 3 hops out and prints 40, 30, 20, 10 on the way back. Both phases are linear, so the walk takes $\Theta(n)$ time for $n$ nodes and $\Theta(1)$ extra space. A singly linked list needs recursion or an [explicit stack](/introduction-to-stacks#reverse-with-stack), which take $\Theta(n)$ extra space, or reversing the list twice, or $\Theta(n^2)$ time, walking from the head to each position in turn, to print itself backwards. If the program keeps the `tail` pointer that `build` throws away, the first phase disappears, and [a later section](#tail) does keep it.

Freeing a doubly linked list works as for [a singly linked one](/introduction-to-linked-lists#freeing): read `next` into a local variable before calling `free`, because a freed node's fields may not be read. The `prev` links need no attention, since every node is freed.

## Inserting at the head {#insert-head}

Putting a new node `n` in front of the first node changes three pointers, where a singly linked list changes two:

1. `n->next = head`, so the new node points forwards at the old first node;
2. `head->prev = n`, so the old first node points back at the new one;
3. `head = n`, so the list now starts at the new node.

`n->prev` stays `NULL`, as `new_node` set it, because nothing comes before the first node. The second write needs a guard. In an empty list `head` is `NULL`, and `head->prev = n` would write through a null pointer, which is undefined behaviour and in practice a crash. Leaving the second write out is the other classic bug: the list prints correctly forwards, but a backward walk stops at the old first node and never reaches the new one.

The function `insert_at` in the next section begins with exactly these lines for position 0. It returns the new first node, and the caller stores it, as in `head = insert_at(head, 0, 5);`, which is the convention Strux uses. Passing `&head` and writing through a pointer to a pointer, as [the singly linked chapter shows](/introduction-to-linked-lists#insert-front), works equally well.

## Inserting in the middle: four writes and their order {#insert-after}

Inserting a node `n` between a node `p` and its successor changes four pointers: both of `n`'s links and one link in each neighbour. The order matters, because one write reaches the successor through `p->next` and another write changes `p->next`.

```c id="insert-at"
// insert value so that it ends up at position pos (0 is the front)
struct node *insert_at(struct node *head, int pos, int value) {
    struct node *n = new_node(value);
    struct node *p = head;
    if (pos == 0 || head == NULL) {     // a new first node: three writes
        n->next = head;
        if (head != NULL)
            head->prev = n;
        return n;                       // the caller stores this in head
    }
    for (int i = 0; i < pos - 1 && p->next != NULL; i++)
        p = p->next;                    // p is the node before the gap
    n->prev = p;                        // 1
    n->next = p->next;                  // 2
    if (p->next != NULL)
        p->next->prev = n;              // 3
    p->next = n;                        // 4
    return head;
}
```

![The node holding 20, labelled p, at the top left and the node holding 30 at the top right, joined by two dashed arrows, the old links. The new node holding 25, labelled n, sits below between them. Four numbered arrows: 1 from 25 back to 20, 2 from 25 forwards to 30, 3 from 30 back to 25, and 4 from 20 forwards to 25.](figures/insert-four-writes.svg)

*Figure 2. The four writes that put 25 between 20 and 30. Writes 3 and 4 replace the two dashed links.*

The two writes into `n` come first. Nothing in the list has changed yet, so nothing can be lost if the program stops between them. The third write, `p->next->prev = n`, reaches the successor through `p->next`, which still points at it. Only the fourth write changes `p->next`. If the fourth write ran before the third, `p->next` would already be `n`, so the third write would set `n->prev = n`, and the successor would keep pointing back at `p`. The full program contains this mistake in a function called `insert_after_wrong_order`. After it inserts 25 after 20 in 10, 20, 30, 40, the list reads 10, 20, 25, 30, 40 forwards, but 40, 30, 20, 10 backwards, and `links_ok` reports the links broken. Any order of the four writes is safe if the successor is first saved in a local variable such as `s = p->next`, because then no write depends on another. The order in `insert_at` is the one that needs no extra variable.

At the end of the list `p->next` is `NULL`. There is no successor, so the third write is skipped, and this is the only special case once the walk is over.

`insert_at` counts positions from 0, so the new node becomes node number `pos`, and `p` must stop on the node before the gap, which is $\text{pos} - 1$ hops from `head`. For position 2 in the list 10, 20, 30, 40, `p` makes 1 hop to 20, and the list becomes 10, 20, 25, 30, 40. If `pos` is larger than the length, the loop stops at the last node and the value goes at the end; a stricter version would return a failure status. The walk takes $\Theta(\text{pos})$ time and the four writes take $\Theta(1)$.

<StruxReplay input="verify/strux/dll-insert-pos-2.json" label="Watch the four writes in Strux" />

Inserting before a node `q` is the mirror image, with `p = q->prev`, and it also takes constant time once `q` is known. A singly linked list cannot link a node in before `q` without walking from `head` to find the node in front of it; the only shortcut is to insert after `q` and swap the two values, which moves data that other pointers may refer to.

<Quiz id="q2" />

## A tail pointer for the far end {#tail}

A second pointer, `tail`, to the last node makes both ends of the list equally cheap. The two pointers are kept together in a small structure, so that a function can update either of them.

```c id="tail-key"
struct list {
    struct node *head;   // first node, or NULL
    struct node *tail;   // last node, or NULL
};

void push_back(struct list *L, int value) {
    struct node *n = new_node(value);
    n->prev = L->tail;
    if (L->tail == NULL) L->head = n;     // the list was empty
    else L->tail->next = n;
    L->tail = n;
}

bool pop_back(struct list *L, int *out) {
    struct node *old = L->tail;
    if (old == NULL) return false;        // empty: nothing to remove
    *out = old->data;
    L->tail = old->prev;                  // the new last node, found in one step
    if (L->tail == NULL) L->head = NULL;  // it was the only node
    else L->tail->next = NULL;            // cut the link to the freed node
    free(old);
    return true;
}
```

`push_back` is the mirror image of inserting at the head: the new node's `prev` is the old tail, the old tail's `next` is the new node (or `head` is, when the list was empty), and `tail` moves. `pop_back` shows where the doubly linked list differs from the singly linked one. The node before the tail, which becomes the new tail, is `old->prev`, one step away. In a singly linked list with a tail pointer that node can be found only by walking from `head`, so there [deleting the last node](/introduction-to-linked-lists#delete) stays $\Theta(n)$ although appending is $\Theta(1)$. Cutting `L->tail->next` matters as much as moving `tail`, because without it the new last node would still point at freed memory, and the next forward walk would read it.

`pop_back` follows the [series convention](/introduction-to-stacks#error-signalling) for operations that can fail. It returns `false` on an empty list and passes the value out through a pointer, because no `int` could mean "empty" without also being a value the list might hold. Pushing 10, 20 and 30 and popping once gives 30. After pushing 40, the list reads 10, 20, 40 from head to tail and 40, 20, 10 from tail to head.

<details><summary>Full program</summary>

```c title="tail.c"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

struct node {
    int data;
    struct node *prev;
    struct node *next;
};

struct list {
    struct node *head;   // first node, or NULL
    struct node *tail;   // last node, or NULL
};

struct node *new_node(int value) {
    struct node *n = malloc(sizeof *n);
    if (n == NULL) {
        fputs("out of memory\n", stderr);
        exit(EXIT_FAILURE);
    }
    n->data = value;
    n->prev = NULL;
    n->next = NULL;
    return n;
}

void push_back(struct list *L, int value) {
    struct node *n = new_node(value);
    n->prev = L->tail;
    if (L->tail == NULL) L->head = n;     // the list was empty
    else L->tail->next = n;
    L->tail = n;
}

bool pop_back(struct list *L, int *out) {
    struct node *old = L->tail;
    if (old == NULL) return false;        // empty: nothing to remove
    *out = old->data;
    L->tail = old->prev;                  // the new last node, found in one step
    if (L->tail == NULL) L->head = NULL;  // it was the only node
    else L->tail->next = NULL;            // cut the link to the freed node
    free(old);
    return true;
}

void show(const struct list *L) {
    printf("head to tail:");
    for (const struct node *p = L->head; p != NULL; p = p->next) printf(" %d", p->data);
    printf("  tail to head:");
    for (const struct node *p = L->tail; p != NULL; p = p->prev) printf(" %d", p->data);
    printf("\n");
}

int main(void) {
    struct list L = {NULL, NULL};
    int x;
    push_back(&L, 10);
    push_back(&L, 20);
    push_back(&L, 30);
    show(&L);
    if (pop_back(&L, &x)) printf("pop_back gives %d\n", x);
    push_back(&L, 40);
    show(&L);
    while (pop_back(&L, &x))              // empty the list, freeing every node
        printf("pop_back gives %d\n", x);
    if (!pop_back(&L, &x)) printf("pop_back on an empty list returns false\n");
    show(&L);
    return 0;
}
```

```text output-of="tail.c"
head to tail: 10 20 30  tail to head: 30 20 10
pop_back gives 30
head to tail: 10 20 40  tail to head: 40 20 10
pop_back gives 40
pop_back gives 20
pop_back gives 10
pop_back on an empty list returns false
head to tail:  tail to head:
```

</details>

A list whose two ends both allow insertion and removal in $\Theta(1)$ time is a deque, and the [deque chapter](/dsa-queues#linked-deque) builds one in exactly this way.

> [!STRUX] Practice in Strux
> - [Insert at the front](strux:topic/dll-insert-front) has an "Empty list" preset; predict which of the three writes is skipped before you play it.
> - [Insert at the end against insert at the front](strux:compare/dll-insert-end,dll-insert-front) runs both on the same list; type a list of seven values and compare the hops, since this insert at the end has no tail pointer and must walk.

<Quiz id="q3" />

## Deleting a node you already hold {#delete}

Suppose `p` points at a node in the list. Removing it takes two repairs: the left neighbour's `next` must skip `p`, and the right neighbour's `prev` must skip `p`. In a singly linked list the left neighbour is unknown and has to be found by a walk from `head`, or remembered by a trailing pointer during the search. Here it is simply `p->prev`.

```c id="delete-key"
// remove the first node holding key; returns the head
struct node *delete_key(struct node *head, int key) {
    struct node *p = head;
    while (p != NULL && p->data != key) // walk with one pointer
        p = p->next;
    if (p == NULL)
        return head;                    // key not in the list
    if (p->prev != NULL)
        p->prev->next = p->next;        // left neighbour skips p
    else
        head = p->next;                 // p was first: head moves instead
    if (p->next != NULL)
        p->next->prev = p->prev;        // right neighbour skips p
    free(p);
    return head;
}
```

Each repair has its own end case. When `p` is the first node there is no left neighbour, and `head` moves instead. When `p` is the last node there is no right neighbour, so nothing needs fixing on that side except `tail`, if the list keeps one. Once `p` is known, unlinking it takes $\Theta(1)$ time. `delete_key` must first search for the key, so deleting by key is still $\Theta(n)$ in the worst case; what the `prev` link saves is the second, trailing pointer during the search. Exactly two links in other nodes change when a middle node is deleted. The deleted node's own `prev` and `next` need not be cleared, because the node is freed.

Deleting 30 from 10, 20, 30, 40 takes 3 key comparisons and 2 hops, repairs the `next` of 20 and the `prev` of 40, frees 1 node, and leaves 10, 20, 40.

<StruxReplay input="verify/strux/dll-delete-30.json" label="Watch the delete in Strux" />

![Four nodes 10, 20, 30 and 40 in a row. The node holding 30, labelled p, is grey and dashed. An arrow labelled 20->next arches over the top from 20 to 40, and an arrow labelled 40->prev arches underneath from 40 back to 20. Its own grey arrows still point at 20 and 40, but no arrow points at 30.](figures/delete-unlink.svg)

*Figure 3. Deleting 30. After the two repairs no link leads to the node, in either direction, and it can be freed.*

A classic exam question asks for the statements that delete the node `ptr` points to, an internal node, without using any other pointer variable. Both neighbours exist, so the two repairs need no tests: `ptr->prev->next = ptr->next;`, then `ptr->next->prev = ptr->prev;`, then `free(ptr);`. After `free`, `ptr` is a [dangling pointer](/an-introduction-to-pointers), and setting it to `NULL` prevents an accidental later use. For a node that may be first or last, the tests in `delete_key` come back.

<Quiz id="q4" />

## Reversing by swapping links {#reverse}

Reversing a doubly linked list moves no node and allocates nothing. In every node `prev` and `next` trade places, and at the end `head` points at what was the last node.

```c id="reverse"
// reverse in place by swapping prev and next in every node
struct node *reverse(struct node *head) {
    struct node *p = head;
    struct node *tmp;
    while (p != NULL) {
        tmp = p->prev;
        p->prev = p->next;
        p->next = tmp;
        head = p;                       // the last node visited is the new head
        p = p->prev;                    // prev now holds the old next
    }
    return head;
}
```

The loop steps with `p = p->prev`. That looks like a step backwards, but it moves forwards through the old list, because `prev` was just given the old `next`. The swap needs `tmp` for the same reason that swapping any two variables needs a third place. Each node gets two pointer writes, so a list of 4 nodes takes 8, and the reversal takes $\Theta(n)$ time and $\Theta(1)$ extra space. On 10, 20, 30, 40 the result is 40, 30, 20, 10, and a backward walk now prints 10, 20, 30, 40. A list that keeps a `tail` pointer must also swap `head` and `tail`.

<StruxReplay input="verify/strux/dll-reverse-4.json" label="Watch the reversal in Strux" />

![Two rows of the same four nodes 10, 20, 30 and 40, at the same places. In the row labelled before, head is above 10, solid next arrows point to the right and dashed prev arrows point to the left. In the row labelled after, head is above 40, solid next arrows point to the left and dashed prev arrows point to the right.](figures/reverse.svg)

*Figure 4. Reversal turns the arrows round and moves head. The nodes stay where they are in memory.*

> [!DEEPER] Going deeper
> A common version of this function keeps no `head = p` line and fixes the head after the loop with `*head = tmp->prev;` when `tmp` is not `NULL`. It works because `tmp` holds the old `prev` of the last node visited, the old second-to-last node, whose `prev` after its own swap is the old last node. For a list of one node `tmp` ends as `NULL` and the head correctly stays. Setting `head` on every pass gives the same result without the puzzle.
>
> Another way to reverse is to leave every link alone and swap the values, walking one pointer in from `head` and one in from `tail` until they meet. That takes about $n/2$ value swaps, but it is wrong whenever other code holds pointers to nodes and expects each node to keep its value, as an LRU cache's hash map does, and it copies whole records when the data is large.

The full program puts together every function so far, calls `links_ok` after each operation, and includes the wrong-order insertion from the middle-insertion section.

<details><summary>Full program</summary>

```c title="dll.c"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

struct node {
    int data;
    struct node *prev;
    struct node *next;
};

struct node *new_node(int value) {
    struct node *n = malloc(sizeof *n);
    if (n == NULL) {                    // out of memory: these demos simply stop
        fputs("out of memory\n", stderr);
        exit(EXIT_FAILURE);
    }
    n->data = value;
    n->prev = NULL;
    n->next = NULL;
    return n;
}

// build a list from an array; tail remembers the last node so far
struct node *build(const int *values, int count) {
    struct node *head = NULL, *tail = NULL;
    for (int i = 0; i < count; i++) {
        struct node *n = new_node(values[i]);
        if (head == NULL) {
            head = n;                   // the first node
        } else {
            tail->next = n;             // forward link from the old last node
            n->prev = tail;             // back link from the new one
        }
        tail = n;
    }
    return head;
}

// print from the last node to the first
void print_backward(const struct node *head) {
    if (head == NULL) return;
    const struct node *p = head;
    while (p->next != NULL)             // phase 1: run to the last node
        p = p->next;
    for (; p != NULL; p = p->prev)      // phase 2: come back along prev
        printf(" %d", p->data);
}

void print_forward(const struct node *head) {
    for (const struct node *p = head; p != NULL; p = p->next)
        printf(" %d", p->data);
}

// the invariant: every next link has a matching prev link, and head->prev is NULL
bool links_ok(const struct node *head) {
    if (head != NULL && head->prev != NULL) return false;
    for (const struct node *p = head; p != NULL; p = p->next)
        if (p->next != NULL && p->next->prev != p) return false;
    return true;
}

// insert value so that it ends up at position pos (0 is the front)
struct node *insert_at(struct node *head, int pos, int value) {
    struct node *n = new_node(value);
    struct node *p = head;
    if (pos == 0 || head == NULL) {     // a new first node: three writes
        n->next = head;
        if (head != NULL)
            head->prev = n;
        return n;                       // the caller stores this in head
    }
    for (int i = 0; i < pos - 1 && p->next != NULL; i++)
        p = p->next;                    // p is the node before the gap
    n->prev = p;                        // 1
    n->next = p->next;                  // 2
    if (p->next != NULL)
        p->next->prev = n;              // 3
    p->next = n;                        // 4
    return head;
}

// the same four writes with 3 and 4 swapped: a bug, kept to show what breaks
void insert_after_wrong_order(struct node *p, int value) {
    struct node *n = new_node(value);
    n->prev = p;
    n->next = p->next;
    p->next = n;                        // 4 too early: p->next is now n itself
    if (p->next != NULL)
        p->next->prev = n;              // so this sets n->prev = n
}

// remove the first node holding key; returns the head
struct node *delete_key(struct node *head, int key) {
    struct node *p = head;
    while (p != NULL && p->data != key) // walk with one pointer
        p = p->next;
    if (p == NULL)
        return head;                    // key not in the list
    if (p->prev != NULL)
        p->prev->next = p->next;        // left neighbour skips p
    else
        head = p->next;                 // p was first: head moves instead
    if (p->next != NULL)
        p->next->prev = p->prev;        // right neighbour skips p
    free(p);
    return head;
}

// reverse in place by swapping prev and next in every node
struct node *reverse(struct node *head) {
    struct node *p = head;
    struct node *tmp;
    while (p != NULL) {
        tmp = p->prev;
        p->prev = p->next;
        p->next = tmp;
        head = p;                       // the last node visited is the new head
        p = p->prev;                    // prev now holds the old next
    }
    return head;
}

void free_list(struct node *head) {
    while (head != NULL) {
        struct node *next = head->next;  // read next before the node is freed
        free(head);
        head = next;
    }
}

void show(const char *label, const struct node *head) {
    printf("%-16s", label);
    print_forward(head);
    printf("  |");
    print_backward(head);
    printf("  | links %s\n", links_ok(head) ? "ok" : "BROKEN");
}

int main(void) {
    int v[] = {10, 20, 30, 40};
    struct node *head = build(v, 4);
    show("built", head);
    head = insert_at(head, 2, 25);
    show("insert 25 at 2", head);
    head = insert_at(head, 0, 5);
    show("insert 5 at 0", head);
    free_list(head);

    head = build(v, 4);
    insert_after_wrong_order(head->next, 25);
    show("wrong order", head);
    free_list(head);

    head = delete_key(build(v, 4), 30);
    show("delete 30", head);
    head = delete_key(head, 10);
    show("delete 10", head);
    free_list(head);

    head = reverse(build(v, 4));
    show("reverse", head);
    free_list(head);
    return 0;
}
```

```text output-of="dll.c"
built            10 20 30 40  | 40 30 20 10  | links ok
insert 25 at 2   10 20 25 30 40  | 40 30 25 20 10  | links ok
insert 5 at 0    5 10 20 25 30 40  | 40 30 25 20 10 5  | links ok
wrong order      10 20 25 30 40  | 40 30 20 10  | links BROKEN
delete 30        10 20 40  | 40 20 10  | links ok
delete 10        20 40  | 40 20  | links ok
reverse          40 30 20 10  | 10 20 30 40  | links ok
```

</details>

> [!STRUX] Practice in Strux
> - [Walk backwards](strux:topic/dll-traverse-back) has "One node" and "Empty list" presets; predict how many hops each phase makes before you play them.
> - [Linked lists from scratch](strux:course/lists) reaches the doubly linked insert and delete right after the singly linked steps; replay them after the singly linked versions and count the pointer writes in each.

<Quiz id="q5" />

## Keeping the list sorted {#sorted-insert}

A typical exam task asks for student records, each with a roll number, a name and a CGPA, to be inserted one at a time into a doubly linked list so that the list stays in ascending order of CGPA. Each new record walks from `head` to the first record with a greater CGPA and goes just before it. The `prev` link makes "just before" a constant-time step, so the walk needs only one pointer. With a tail pointer, a record that belongs at the end needs no walk at all.

```c id="sorted-key"
// insert s so that CGPAs stay in ascending order; equal CGPAs keep arrival order
void insert_sorted(struct roster *r, struct student *s) {
    struct student *p = NULL;                // s goes just before p (NULL: at the end)
    if (r->tail != NULL && r->tail->cgpa > s->cgpa) {
        p = r->head;
        while (p->cgpa <= s->cgpa)           // stops in time: the tail is greater
            p = p->next;
    }
    s->next = p;
    s->prev = (p != NULL) ? p->prev : r->tail;
    if (s->prev != NULL) s->prev->next = s;
    else r->head = s;                        // s is the new first record
    if (p != NULL) p->prev = s;
    else r->tail = s;                        // s is the new last record
}
```

The first test decides whether the new record goes at the end. If it does not, the tail's CGPA is greater than the new one, so the walk is sure to stop at or before the tail, and the loop needs no `NULL` test. The tail works here as a [sentinel](/introduction-to-searching#sentinel). The lines after the walk link `s` in just before `p` with the four writes of a middle insertion, and `head` or `tail` takes the place of a neighbour that is missing.

Inserting Alice 8.5, Bob 7.8, Charlie 9.1, David 8.0 and Eve 8.5, in that order, gives Bob, David, Alice, Eve, Charlie, and the walk from the tail lists them highest first: Charlie, Eve, Alice, David, Bob. Alice and Eve have equal CGPAs, and the test `<=` lets Eve walk past Alice, so records with equal keys keep their arrival order. This makes the insertion [stable](/introduction-to-sorting); with `<` Eve would stop in front of Alice.

<details><summary>Full program</summary>

```c title="sorted.c"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct student {
    int roll;
    char name[16];
    double cgpa;
    struct student *prev;
    struct student *next;
};

struct roster {
    struct student *head;
    struct student *tail;
};

// insert s so that CGPAs stay in ascending order; equal CGPAs keep arrival order
void insert_sorted(struct roster *r, struct student *s) {
    struct student *p = NULL;                // s goes just before p (NULL: at the end)
    if (r->tail != NULL && r->tail->cgpa > s->cgpa) {
        p = r->head;
        while (p->cgpa <= s->cgpa)           // stops in time: the tail is greater
            p = p->next;
    }
    s->next = p;
    s->prev = (p != NULL) ? p->prev : r->tail;
    if (s->prev != NULL) s->prev->next = s;
    else r->head = s;                        // s is the new first record
    if (p != NULL) p->prev = s;
    else r->tail = s;                        // s is the new last record
}

struct student *new_student(int roll, const char *name, double cgpa) {
    struct student *s = malloc(sizeof *s);
    if (s == NULL) {
        fputs("out of memory\n", stderr);
        exit(EXIT_FAILURE);
    }
    s->roll = roll;
    snprintf(s->name, sizeof s->name, "%s", name);
    s->cgpa = cgpa;
    s->prev = s->next = NULL;
    return s;
}

int main(void) {
    struct roster r = {NULL, NULL};
    insert_sorted(&r, new_student(101, "Alice", 8.5));
    insert_sorted(&r, new_student(102, "Bob", 7.8));
    insert_sorted(&r, new_student(103, "Charlie", 9.1));
    insert_sorted(&r, new_student(104, "David", 8.0));
    insert_sorted(&r, new_student(105, "Eve", 8.5));
    for (const struct student *p = r.head; p != NULL; p = p->next)
        printf("%d %-8s %.1f\n", p->roll, p->name, p->cgpa);
    printf("highest first:");
    for (const struct student *p = r.tail; p != NULL; p = p->prev)
        printf(" %s", p->name);
    printf("\n");
    while (r.head != NULL) {
        struct student *next = r.head->next;
        free(r.head);
        r.head = next;
    }
    return 0;
}
```

```text output-of="sorted.c"
102 Bob      7.8
104 David    8.0
101 Alice    8.5
105 Eve      8.5
103 Charlie  9.1
highest first: Charlie Eve Alice David Bob
```

</details>

One insertion walks at most the whole list, so it takes $\Theta(n)$ time in the worst case, and building a list of $n$ records this way takes $\Theta(n^2)$ time in the worst case. It is close to [insertion sort](/insertion-sort) done on a list: no element is shifted, because the new node is linked in place. One difference is the direction. Array insertion sort scans backwards from the end, so nearly sorted input costs only $\Theta(n)$ in total. This walk starts at the head, so it does not get that benefit. Walking from `tail` along `prev` while the CGPA is greater would match insertion sort step for step. Records that arrive in ascending order cost $\Theta(1)$ each, thanks to the tail test, and records that arrive in strictly descending order cost $\Theta(1)$ each too, because each walk stops at the head.

<Quiz id="q6" />

## Two exam problems with one pointer {#one-pointer}

Exam questions on doubly linked lists often allow a single pointer variable and ask for the exact statements. Both problems below can be checked by drawing the links before and after each statement.

**Problem 1.** A doubly linked list of four nodes is stored as in the table, and `ptr` holds the address of Node I. Draw the list. Then, using no pointer variable other than `ptr`, add Node I's value to Nodes III and IV and subtract it from Node II.

| Node | Address | data | prev | next |
|---|---|---|---|---|
| I | 1000 | 10 | 2000 | 3000 |
| II | 2000 | 15 | NULL | 1000 |
| III | 3000 | -5 | 1000 | 4000 |
| IV | 4000 | 25 | 3000 | NULL |

> [!SOLUTION] Show solution
>
> 1. Node II has `prev` equal to `NULL`, so it is the first node, and Node IV, whose `next` is `NULL`, is the last. Following `next` from Node II gives the order II, I, III, IV, and every `prev` entry matches: the list is II ⇄ I ⇄ III ⇄ IV.
> 2. From `ptr`, Node III is `ptr->next`, Node IV is `ptr->next->next` and Node II is `ptr->prev`. The three statements are `ptr->next->data += ptr->data;`, then `ptr->next->next->data += ptr->data;`, then `ptr->prev->data -= ptr->data;`.
> 3. Node I's value does not change, so the order of the statements does not matter. The new values are
>
>    $$
>    \begin{aligned}
>    \text{III: } -5 + 10 &= 5,\\
>    \text{IV: } 25 + 10 &= 35,\\
>    \text{II: } 15 - 10 &= 5.
>    \end{aligned}
>    $$

**Problem 2.** A doubly linked list holds 20 nodes, and `ptr` points to the 5th. Swap the 5th and 6th nodes by changing links, using no other pointer variable and leaving `ptr` pointing at the node it points to now.

> [!SOLUTION] Show solution
>
> 1. Name the nodes around the pair: A is the 4th node, B the 5th (`ptr`), C the 6th and D the 7th. Before the swap the list reads A ⇄ B ⇄ C ⇄ D, and afterwards it must read A ⇄ C ⇄ B ⇄ D. Six links change: A's `next`, both links of B, both links of C, and D's `prev`.
> 2. Every node must be reached through `ptr`, so each statement must use a link before it is overwritten. Unlink B first, then hang it back in after C:
>
>    ```c id="swap-six"
>        ptr->prev->next = ptr->next;   // 1: node 4 now points forward to node 6
>        ptr->next->prev = ptr->prev;   // 2: node 6 points back to node 4
>        ptr->prev = ptr->next;         // 3: node 5's prev is node 6
>        ptr->next = ptr->prev->next;   // 4: node 5's next is node 7
>        ptr->prev->next = ptr;         // 5: node 6 points forward to node 5
>        ptr->next->prev = ptr;         // 6: node 7 points back to node 5
>    ```
>
> 3. Statements 1 and 2 take B out, and the list reads A ⇄ C ⇄ D. Statement 3 makes C reachable as `ptr->prev`. Statement 4 reads C's `next`, which is still D, before statement 5 overwrites it. Statement 6 reaches D through B's new `next`.
> 4. The statements rely on A and D existing, which holds here because the 5th node has a predecessor and the 6th node has a successor in a list of 20. If B were the first node, statement 1 would become `head = ptr->next;`, and if C were the last, statement 6 would be skipped and `tail`, if kept, would become `ptr`.
> 5. The program below runs the six statements on the list 1 to 20. Forwards the list begins 1 2 3 4 6 5 7, backwards it ends 7 5 6 4 3 2 1, and the link invariant holds.

<details><summary>Full program</summary>

```c title="swap.c"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

struct node {
    int data;
    struct node *prev;
    struct node *next;
};

int main(void) {
    struct node *head = NULL, *tail = NULL;
    for (int i = 1; i <= 20; i++) {           // the list 1 2 ... 20
        struct node *n = malloc(sizeof *n);
        if (n == NULL) return 1;
        n->data = i;
        n->next = NULL;
        n->prev = tail;
        if (tail == NULL) head = n;
        else tail->next = n;
        tail = n;
    }
    struct node *ptr = head->next->next->next->next;   // the 5th node

    ptr->prev->next = ptr->next;   // 1: node 4 now points forward to node 6
    ptr->next->prev = ptr->prev;   // 2: node 6 points back to node 4
    ptr->prev = ptr->next;         // 3: node 5's prev is node 6
    ptr->next = ptr->prev->next;   // 4: node 5's next is node 7
    ptr->prev->next = ptr;         // 5: node 6 points forward to node 5
    ptr->next->prev = ptr;         // 6: node 7 points back to node 5

    printf("forwards:");
    for (struct node *p = head; p != NULL; p = p->next) printf(" %d", p->data);
    printf("\nbackwards:");
    for (struct node *p = tail; p != NULL; p = p->prev) printf(" %d", p->data);
    bool ok = head->prev == NULL;
    for (struct node *p = head; p != NULL; p = p->next)
        if (p->next != NULL && p->next->prev != p) ok = false;
    printf("\nlinks %s, ptr still holds %d\n", ok ? "ok" : "BROKEN", ptr->data);
    while (head != NULL) {
        struct node *next = head->next;
        free(head);
        head = next;
    }
    return 0;
}
```

```text output-of="swap.c"
forwards: 1 2 3 4 6 5 7 8 9 10 11 12 13 14 15 16 17 18 19 20
backwards: 20 19 18 17 16 15 14 13 12 11 10 9 8 7 5 6 4 3 2 1
links ok, ptr still holds 5
```

</details>

## When the extra pointer pays for itself {#tradeoffs}

The table compares worst-case costs for a list of $n$ nodes. "Given a node" means the program already holds a pointer to it. Costs assume nodes are moved by changing links; the value-copying tricks of LeetCode 237 are discussed in the [interview section](#interview).

| Operation | Singly, head only | Singly, head and tail | Doubly, head and tail |
|---|---|---|---|
| Insert at the head | $\Theta(1)$ | $\Theta(1)$ | $\Theta(1)$ |
| Insert at the tail | $\Theta(n)$ | $\Theta(1)$ | $\Theta(1)$ |
| Delete the head | $\Theta(1)$ | $\Theta(1)$ | $\Theta(1)$ |
| Delete the tail | $\Theta(n)$ | $\Theta(n)$ | $\Theta(1)$ |
| Insert before a given node | $\Theta(n)$ | $\Theta(n)$ | $\Theta(1)$ |
| Delete a given node | $\Theta(n)$ | $\Theta(n)$ | $\Theta(1)$ |
| Walk backwards, list unchanged | $\Theta(n)$ time and $\Theta(n)$ space, or $\Theta(n^2)$ time and $\Theta(1)$ space | $\Theta(n)$ time and $\Theta(n)$ space, or $\Theta(n^2)$ time and $\Theta(1)$ space | $\Theta(n)$ time, $\Theta(1)$ space |
| Search for a key | $\Theta(n)$ | $\Theta(n)$ | $\Theta(n)$ |

The extra pointer costs memory. With the sizes from the first section, a million `int` values take 4 MB in an array, 16 MB as a singly linked list and 24 MB as a doubly linked list, before counting what `malloc` adds to every block. Every update also writes about twice as many links, which means twice as many chances to break the invariant.

The doubly linked list earns that cost when a program keeps pointers to nodes in the middle of the list and must remove or move those nodes quickly, or when it works at both ends:

- An **LRU cache** keeps its entries in a doubly linked list in order of use and a hash map from each key to its node. A hit moves the node to the front, and an eviction removes the last node, both in $\Theta(1)$, because the node's `prev` link is there. The [hashing chapter](/hashing#lru-cache) builds one, and operating systems approximate the same idea for [page replacement](/page-replacement#exact-lru).
- A **deque** pushes and pops at both ends, as in the tail section.
- A **browser history** or an editor's undo list moves backwards and forwards from a current position.

> [!DEEPER] Going deeper
> Java's `LinkedList` is a doubly linked list, which is why it can serve as both a `List` and a `Deque`; the [Java collections chapter](/collections-in-java#lists) compares it with `ArrayList`. The Linux kernel's `struct list_head` is a circular doubly linked list with a dummy head node: the dummy's `next` is the first entry and its `prev` the last, so no link is ever `NULL` and insertion and deletion need no special cases. That design is the subject of the [circular lists chapter](/circular-linked-lists-one-step-at-a-time#doubly).
>
> An **XOR linked list** stores a single field, the bitwise XOR of the previous and next addresses, and still walks in both directions: arriving at a node from `prev`, the program computes `next = field ^ prev`. It saves one pointer per node, but a node cannot be deleted or walked from without also knowing a neighbour, debuggers and garbage collectors cannot follow its links, and converting pointers to integers and back is implementation-defined in C. Interviewers like to ask about it, but production code almost never uses it.

<Quiz id="q7" />

## Interview questions {#interview}

These are the standard doubly linked list questions, with LeetCode numbers.

- **LRU Cache (LeetCode 146)** is a hash map plus a doubly linked list, as described above and built in the [hashing chapter](/hashing#lru-cache).
- **Design Linked List (LeetCode 707)** asks for get, add at head, add at tail, add at index and delete at index; a doubly linked list with a dummy head and a dummy tail removes every special case. The [singly linked chapter](/introduction-to-linked-lists#interview) solves the singly linked version.
- **Flatten a Multilevel Doubly Linked List (LeetCode 430)** adds a `child` pointer to each node and is solved in the [linked list techniques chapter](/dsa-linked-lists#practice).
- **Delete Node in a Linked List (LeetCode 237)** gives only the node to delete, in a singly linked list. With no `prev`, the answer copies the next node's value into the given node and deletes the next node instead, a trick that cannot delete the last node; the [singly linked chapter](/introduction-to-linked-lists#interview) solves it.
- **Which pointers change when a middle node is deleted?** Exactly two: the left neighbour's `next` and the right neighbour's `prev`.

**Problem 3 (Design Browser History, LeetCode 1472).** A browser starts on a home page. `visit(url)` opens a page and clears all forward history, `back(steps)` moves back at most `steps` pages, and `forward(steps)` moves forward at most `steps` pages; both return the current page. Describe a doubly linked list solution and its costs.

> [!SOLUTION] Show solution
>
> 1. Keep the pages in a doubly linked list in visiting order and a pointer `cur` to the current page.
> 2. `back(steps)` follows `prev` from `cur` until it has taken `steps` hops or reached the first node; `forward(steps)` does the same along `next`. Each takes $\Theta(\text{steps})$ time.
> 3. `visit(url)` frees every node after `cur`, which is the forward history, then appends a new node after `cur` and moves `cur` to it. It takes $\Theta(1)$ time apart from freeing the discarded nodes, and each node is freed at most once over the whole run.
> 4. An array with a current index and a logical end gives the same results with $\Theta(1)$ time for `back` and `forward`, because it can jump by index. The list is the natural first answer; the array is the better one when the interviewer asks for constant time per call.

<Quiz id="q8" />

A doubly linked list still has two ends that are different from the middle: `head->prev` and the last node's `next` are `NULL`, and almost every function above tests for them. The [next chapter](/circular-linked-lists-one-step-at-a-time) joins the two ends into a ring, which removes those tests and gives a list that a round-robin scheduler can walk forever.
