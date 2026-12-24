---
title: "Design, Round 2, 18: Building a Skip List"
slug: "design-problems-18"
date: "2026-12-24"
updated: "2026-12-24"
description: "A skip list keeps a sorted linked list and gives some nodes extra forward pointers chosen by coin flips, so that add, erase and search take O(log n) steps on average. The chapter builds one in C, traces it on a small example, derives its cost and collects the interview points."
tags: [data-structures, algorithms, interview-problems, design, c]
series: "Data Structures and Algorithms"
series_order: 257
teaches: [lc1206-design-skiplist]
mentions: [open-addressing, linear-probing, primary-clustering, quadratic-probing]
prerequisites: [open-addressing, design-problems-17]
merged_from: []
---

A design problem asks for a small data structure with a few named operations. The routine from the earlier chapters of this group is the same each time: list the operations, find the one that is called most and costs most, pick the structure whose cheap operations match it, and then state the cost in time and memory. The earlier problems of the group used arrays, hash maps, stacks and linked lists in this way, and the previous one, a [text editor with a cursor](/design-problems-17), kept the text in two stacks.

This is the last problem of the group, and it is a classic. We want a sorted collection with `add`, `erase` and `search`, each in about $O(\log n)$ time, and we want to build it from a [linked list](/introduction-to-linked-lists) and a coin. A list is easy to update but has no index to jump to, so it cannot use the halving trick of [binary search](/binary-search). A balanced tree such as an [AVL tree](/avl-trees) does reach $O(\log n)$, at the price of rotations. The skip list reaches the same cost on average with no rotations at all. If you want the hash-based alternative, [open addressing](/open-addressing) gives constant expected time but keeps no order, so it cannot answer questions about neighbours.

There is one problem in this chapter: the skip list.


## A sorted list with express lanes {#lc1206}

Practise it on LeetCode: 1206. Design Skiplist.

Design a structure that holds whole numbers, repeats allowed, with three operations.

- `add(x)` puts one copy of `x` into the structure.
- `search(x)` returns 1 if `x` is present and 0 otherwise.
- `erase(x)` removes one copy of `x` and returns 1, or returns 0 if `x` is not present.

There can be up to 50000 calls, and the interviewer wants each operation in $O(\log n)$ time on average, where $n$ is the number of stored values, without a balanced tree.

Our example adds 3, 6, 7, 9, 12, 19 and 17 in this order. Then it searches for 19 (present) and 20 (absent), erases 7 twice (the first call succeeds and the second one finds nothing), searches for 7, adds a second 9, erases a 9 and searches for 9. After the second 9 is added and one 9 is erased, a 9 remains, so the last search must answer 1.

The sorted values 3, 6, 7, 9, 12, 17, 19 are easy to keep in a linked list. The question is how to search such a list without starting at the front every time. A pointer that jumps over several nodes at once would help, and the next sections show how to add such pointers.


### Brute force {#lc1206-brute}

The simplest design is one sorted singly linked list. Each operation walks from the head, one node at a time, until the next value is at least `x`.

- `search` stops there and compares the value with `x`.
- `add` links a new node into the gap it has found.
- `erase` unlinks the node after the gap if its value is `x`.

All three walk past up to $n$ nodes, so each costs $O(n)$. With 50000 operations on a list that grows to 50000 values, the average walk covers half the list, so the total is about $50000 \times 25000 = 1.25 \times 10^{9}$ node steps. A sorted array does not fix this: binary search finds the position in $O(\log n)$ steps, but `add` and `erase` must shift up to $n$ values, which is $O(n)$ again.


<details><summary>Brute force program</summary>

```c title="skip_list_brute.c"
#include <stdio.h>
#include <stdlib.h>

/* Brute force: one sorted singly linked list
   (lane 0 alone). Every operation walks
   from the head one node at a time: O(n). */
typedef struct SNode {
    int val;
    struct SNode *next;
} SNode;

typedef struct {
    SNode *head;        /* first real node */
} SList;

void slist_init(SList *s)
{
    s->head = NULL;
}

int slist_search(const SList *s, int x)
{
    const SNode *p = s->head;
    while (p != NULL && p->val < x)
        p = p->next;
    return p != NULL && p->val == x;
}

void slist_add(SList *s, int x)
{
    SNode *q = (SNode *)malloc(sizeof(SNode));
    SNode **pp = &s->head;
    if (q == NULL) exit(1);
    q->val = x;
    while (*pp != NULL && (*pp)->val < x)
        pp = &(*pp)->next;
    q->next = *pp;
    *pp = q;
}

/* removes one copy of x; 1 if it was there */
int slist_erase(SList *s, int x)
{
    SNode **pp = &s->head, *q;
    while (*pp != NULL && (*pp)->val < x)
        pp = &(*pp)->next;
    q = *pp;
    if (q == NULL || q->val != x)
        return 0;
    *pp = q->next;
    free(q);
    return 1;
}

void slist_free(SList *s)
{
    SNode *p = s->head, *q;
    while (p != NULL) {
        q = p->next;
        free(p);
        p = q;
    }
    s->head = NULL;
}

int main(void)
{
    SList s;
    slist_init(&s);
    slist_add(&s, 3);
    slist_add(&s, 6);
    slist_add(&s, 7);
    slist_add(&s, 9);
    slist_add(&s, 12);
    slist_add(&s, 19);
    slist_add(&s, 17);
    printf("search 19 -> %d\n", slist_search(&s, 19));
    printf("search 20 -> %d\n", slist_search(&s, 20));
    printf("erase 7 -> %d\n", slist_erase(&s, 7));
    printf("erase 7 -> %d\n", slist_erase(&s, 7));
    printf("search 7 -> %d\n", slist_search(&s, 7));
    slist_add(&s, 9);
    printf("erase 9 -> %d\n", slist_erase(&s, 9));
    printf("search 9 -> %d\n", slist_search(&s, 9));
    slist_free(&s);
    return 0;
}
```

```text output-of="skip_list_brute.c"
search 19 -> 1
search 20 -> 0
erase 7 -> 1
erase 7 -> 0
search 7 -> 0
erase 9 -> 1
search 9 -> 1
```

</details>

### The key observation {#lc1206-idea}

A list cannot use binary search because it has no index to jump to. The fix is to give some nodes extra forward pointers that skip ahead. Picture the nodes in a row and draw the pointers in lanes.

- Lane 0 links every node in sorted order. This is the ordinary list.
- Lane 1 links only some of the nodes, about half of them.
- Lane 2 links about a quarter of the nodes, and so on.

A search starts on the highest lane. On each lane it moves right while the next value is smaller than `x`. When the next value is not smaller, the search drops to the lane below, at the same node, and repeats. On lane 0 it stops at the node just before the first value that is at least `x`. The node after it is either `x` or a larger value, and that decides the answer. This is the same halving idea as binary search: the high lanes cover long stretches, and each drop to a lower lane refines the position.

Which nodes get the extra lanes? A coin decides. Every node is on lane 0. After that it gets one more lane for every head in a row, so it reaches lane 1 with probability $1/2$, lane 2 with probability $1/4$, and in general lane $i$ with probability $1/2^i$. Lane $i$ therefore holds about $n/2^i$ nodes, and the number of lanes in use is about $\log_2 n$. No input order can force a bad shape, because the heights come from the coin alone.

`add` and `erase` are a search that remembers where it dropped. For every lane $i$ they keep `upd[i]`, the last node on that lane whose value is smaller than `x`. Those are exactly the nodes whose pointers must change when a node enters or leaves the structure.

<Quiz id="q1" />


### The solution in C {#lc1206-code}

The program uses one `Node` per value and one `Skip` for the whole structure. This chapter shows the functions that carry the idea: the coin, `skip_search`, `skip_add` and `skip_erase`. The remaining functions, `skip_init`, `skip_free` and the `main` that runs our example, are in the Full program box below.


A node stores its value, its height `lvl` (the number of lanes it is on) and one forward pointer per lane. The structure stores a sentinel `head` that is on every lane, so an empty list and a new smallest value need no special cases, and `lvl`, the number of lanes currently in use. It also keeps the state of the coin.

```c id="lc1206-core"
#define MAXL 16          /* lanes 0..15 */

typedef struct Node {
    int val;
    int lvl;             /* in lanes 0..lvl-1 */
    struct Node *next[MAXL];
} Node;

typedef struct {
    Node *head;          /* sentinel node */
    int lvl;             /* lanes in use */
    unsigned long seed;  /* our coin */
} Skip;
```

The coin is a small linear congruential generator kept inside the structure, so that the same seed gives the same heights on every machine. `rand_level` starts at one lane and adds one for every head, up to `MAXL`.

```c id="lc1206-core2"
/* 1 = heads, 0 = tails; the same sequence
   on every machine (31 bit arithmetic) */
static int coin(Skip *s)
{
    s->seed = (s->seed * 1103515245UL
               + 12345UL) & 0x7fffffffUL;
    return (int)((s->seed >> 16) & 1UL);
}

/* 1 lane, plus 1 more for every heads */
static int rand_level(Skip *s)
{
    int l = 1;
    while (l < MAXL && coin(s))
        l++;
    return l;
}
```

`skip_search` is the rule from the previous section written as two loops. The outer loop goes from the top lane in use down to lane 0. The inner loop moves right while the next node exists and its value is smaller than `x`. The comparison must be strict: with `<=` the walk would pass `x` and every present value would be missed. After lane 0 the walk stands just before the first value that is at least `x`, so one more step right gives the candidate to compare with `x`.

```c id="lc1206-core3"
int skip_search(const Skip *s, int x)
{
    const Node *p = s->head;
    int i;
    for (i = s->lvl - 1; i >= 0; i--)
        while (p->next[i] != NULL
               && p->next[i]->val < x)
            p = p->next[i];
    p = p->next[0];
    return p != NULL && p->val == x;
}
```

`skip_add` runs the same walk and stores `upd[i]` for each lane. Then it draws a height `l` with the coin. If the new node is taller than every lane in use, the extra lanes are opened and their `upd` entry is the head. The last loop links the new node into lanes 0 to `l - 1`: its pointer takes over what `upd[i]` pointed to, and `upd[i]` points to the new node. Lanes above `l` are not touched.

```c id="lc1206-core4"
void skip_add(Skip *s, int x)
{
    Node *upd[MAXL], *p = s->head, *q;
    int i, l;
    for (i = s->lvl - 1; i >= 0; i--) {
        while (p->next[i] != NULL
               && p->next[i]->val < x)
            p = p->next[i];
        upd[i] = p;    /* last node < x */
    }
    l = rand_level(s);
    while (s->lvl < l)    /* open new lanes */
        upd[s->lvl++] = s->head;
    q = (Node *)malloc(sizeof(Node));
    if (q == NULL) exit(1);
    q->val = x;
    q->lvl = l;
    for (i = 0; i < l; i++) {
        q->next[i] = upd[i]->next[i];
        upd[i]->next[i] = q;
    }
}
```

`skip_erase` also records `upd[i]`. When the walk ends, `q` is the first node on lane 0 whose value is at least `x`. If it is missing or larger than `x`, there is nothing to erase and the function returns 0. Otherwise, on every lane that `q` is on, `upd[i]` is the last node before `q`, so its pointer is simply replaced by `q`'s pointer. The stored `lvl` tells the loop how many lanes that is. After the node is freed, empty top lanes are dropped so that later searches do not start on a lane with nothing on it.

```c id="lc1206-core5"
/* removes one copy of x; 1 if it was there */
int skip_erase(Skip *s, int x)
{
    Node *upd[MAXL], *p = s->head, *q;
    int i;
    for (i = s->lvl - 1; i >= 0; i--) {
        while (p->next[i] != NULL
               && p->next[i]->val < x)
            p = p->next[i];
        upd[i] = p;
    }
    q = p->next[0];
    if (q == NULL || q->val != x)
        return 0;
    for (i = 0; i < q->lvl; i++)
        upd[i]->next[i] = q->next[i];
    free(q);
    while (s->lvl > 1 &&
           s->head->next[s->lvl - 1] == NULL)
        s->lvl--;    /* drop empty lanes */
    return 1;
}
```

<details><summary>Full program</summary>

```c title="skip_list.c"
#include <stdio.h>
#include <stdlib.h>

/* A skip list: lane 0 is the whole sorted
   list; lane i is an express lane that
   holds a node only if a coin came up
   heads i times. A search starts on the
   top lane, drops a lane whenever the next
   value is too big, and walks about 2 nodes
   per lane: expected O(log n). */
#define MAXL 16          /* lanes 0..15 */

typedef struct Node {
    int val;
    int lvl;             /* in lanes 0..lvl-1 */
    struct Node *next[MAXL];
} Node;

typedef struct {
    Node *head;          /* sentinel node */
    int lvl;             /* lanes in use */
    unsigned long seed;  /* our coin */
} Skip;

void skip_init(Skip *s, unsigned long seed)
{
    int i;
    s->head = (Node *)malloc(sizeof(Node));
    if (s->head == NULL) exit(1);
    for (i = 0; i < MAXL; i++)
        s->head->next[i] = NULL;
    s->head->lvl = MAXL;
    s->lvl = 1;
    s->seed = seed;
}

/* 1 = heads, 0 = tails; the same sequence
   on every machine (31 bit arithmetic) */
static int coin(Skip *s)
{
    s->seed = (s->seed * 1103515245UL
               + 12345UL) & 0x7fffffffUL;
    return (int)((s->seed >> 16) & 1UL);
}

/* 1 lane, plus 1 more for every heads */
static int rand_level(Skip *s)
{
    int l = 1;
    while (l < MAXL && coin(s))
        l++;
    return l;
}

int skip_search(const Skip *s, int x)
{
    const Node *p = s->head;
    int i;
    for (i = s->lvl - 1; i >= 0; i--)
        while (p->next[i] != NULL
               && p->next[i]->val < x)
            p = p->next[i];
    p = p->next[0];
    return p != NULL && p->val == x;
}

void skip_add(Skip *s, int x)
{
    Node *upd[MAXL], *p = s->head, *q;
    int i, l;
    for (i = s->lvl - 1; i >= 0; i--) {
        while (p->next[i] != NULL
               && p->next[i]->val < x)
            p = p->next[i];
        upd[i] = p;    /* last node < x */
    }
    l = rand_level(s);
    while (s->lvl < l)    /* open new lanes */
        upd[s->lvl++] = s->head;
    q = (Node *)malloc(sizeof(Node));
    if (q == NULL) exit(1);
    q->val = x;
    q->lvl = l;
    for (i = 0; i < l; i++) {
        q->next[i] = upd[i]->next[i];
        upd[i]->next[i] = q;
    }
}

/* removes one copy of x; 1 if it was there */
int skip_erase(Skip *s, int x)
{
    Node *upd[MAXL], *p = s->head, *q;
    int i;
    for (i = s->lvl - 1; i >= 0; i--) {
        while (p->next[i] != NULL
               && p->next[i]->val < x)
            p = p->next[i];
        upd[i] = p;
    }
    q = p->next[0];
    if (q == NULL || q->val != x)
        return 0;
    for (i = 0; i < q->lvl; i++)
        upd[i]->next[i] = q->next[i];
    free(q);
    while (s->lvl > 1 &&
           s->head->next[s->lvl - 1] == NULL)
        s->lvl--;    /* drop empty lanes */
    return 1;
}

void skip_free(Skip *s)
{
    Node *p = s->head, *q;
    while (p != NULL) {
        q = p->next[0];
        free(p);
        p = q;
    }
    s->head = NULL;
}

int main(void)
{
    Skip s;
    skip_init(&s, 1614);
    skip_add(&s, 3);
    skip_add(&s, 6);
    skip_add(&s, 7);
    skip_add(&s, 9);
    skip_add(&s, 12);
    skip_add(&s, 19);
    skip_add(&s, 17);
    printf("search 19 -> %d\n", skip_search(&s, 19));
    printf("search 20 -> %d\n", skip_search(&s, 20));
    printf("erase 7 -> %d\n", skip_erase(&s, 7));
    printf("erase 7 -> %d\n", skip_erase(&s, 7));
    printf("search 7 -> %d\n", skip_search(&s, 7));
    skip_add(&s, 9);
    printf("erase 9 -> %d\n", skip_erase(&s, 9));
    printf("search 9 -> %d\n", skip_search(&s, 9));
    skip_free(&s);
    return 0;
}
```

</details>

```text id="lc1206-out" output-of="skip_list.c"
search 19 -> 1
search 20 -> 0
erase 7 -> 1
erase 7 -> 0
search 7 -> 0
erase 9 -> 1
search 9 -> 1
```

<SeeLink src="verify/see/skip_list.c" output="lc1206-out" label="Step through this in See" />

### Trace on our example {#lc1206-trace}

The seed 1614 makes the coin come out the same way every time, so the towers below are reproducible. The trace lists, for each operation, the lanes after it, top lane first. Lane 0 is always the whole sorted list.

**Adds.** Adding 3 into the empty structure draws tails at once, so 3 has height 1 and appears on lane 0 only. Adding 6 draws heads, heads, tails: height 3. Two new lanes are opened, and 6 is on lanes 0, 1 and 2. Adding 7 searches lane 2 (stops at 6, whose next is the end), lane 1 (stays at 6, because nothing follows it there) and lane 0 (6, then the end). The coin gives tails, so 7 is on lane 0 only. Adding 9 draws heads, tails: height 2, so 9 joins lane 1. After the first four adds the lanes are

```text
lane 2: head -> 6
lane 1: head -> 6 -> 9
lane 0: head -> 3 -> 6 -> 7 -> 9
```

Adding 12 gets height 1. Adding 19 gets height 2, so lane 1 becomes head, 6, 9, 19. Adding 17 gets height 1 and lands on lane 0 between 12 and 19. Here the search shows why the walk drops: on lane 1 it stands at 9 and the next value 19 is not smaller than 17, so it goes down. On lane 0 it moves from 9 to 12 and stops there because 19 is not smaller than 17. The seven values are now in sorted order on lane 0, and the towers are 6 (height 3), 9 and 19 (height 2), and 3, 7, 12 and 17 (height 1).

**Search for 19.** The walk starts on lane 2 and steps onto 6, which is the last node there. It drops to lane 1 and steps onto 9, because the next value 19 is not smaller than 19. It drops to lane 0 and steps onto 12 and 17. The next value is 19, which is not smaller than 19, so the walk stops, and the node after 17 holds 19. The result is 1. The walk stepped onto four nodes (6, 9, 12 and 17), while the plain list would have walked over six (3, 6, 7, 9, 12 and 17). The gap grows with $n$.

**Search for 20.** On lane 2 the walk reaches 6, on lane 1 it reaches 9 and then 19, and on lane 0 it stays at 19 because nothing follows. The node after it does not exist, so the result is 0.

**Erase 7.** The walk records `upd[2] = 6`, `upd[1] = 6` (the next value 9 is not smaller than 7) and `upd[0] = 6`. The node after `upd[0]` holds 7, so it is the node to remove. It has height 1, so only lane 0 changes: 6 now points to 9. The result is 1. A second `erase(7)` finds 9 after 6, which is larger than 7, so it returns 0, and `search(7)` returns 0 as well.

**Repeats.** Adding a second 9 records `upd[0] = 6`, the last node smaller than 9, so the new node is linked right after 6, before the old 9. Its coin gives tails, so it has height 1. Lane 0 reads 3, 6, 9, 9, 12, 17, 19, and lane 1 still contains only the old 9. The next `erase(9)` stops at the first node whose value is at least 9, which is the new copy, and removes it from lane 0. The old 9 is still on lanes 0 and 1, so `search(9)` returns 1. The structure never promises which copy leaves, only that exactly one does.

The program prints the seven lines shown above for this run.

<Quiz id="q2" />


<details><summary>Trace of the run</summary>

```text id="lc1206-trace" output-of="skip_list_trace.c"
init: head only, 1 lane
  lane 0: head
add 3:
  path: lane 0: stay (end)
  coin: tails -> level 1 (in lanes 0..0)
  lane 0: head -> 3
add 6:
  path: lane 0: 3 (end)
  coin: heads heads tails -> level 3 (in lanes 0..2)
  lanes in use 1 -> 3
  lane 2: head -> 6
  lane 1: head -> 6
  lane 0: head -> 3 -> 6
add 7:
  path: lane 2: 6 (end) | lane 1: stay (end) | lane 0: stay (end)
  coin: tails -> level 1 (in lanes 0..0)
  lane 2: head -> 6
  lane 1: head -> 6
  lane 0: head -> 3 -> 6 -> 7
add 9:
  path: lane 2: 6 (end) | lane 1: stay (end) | lane 0: 7 (end)
  coin: heads tails -> level 2 (in lanes 0..1)
  lane 2: head -> 6
  lane 1: head -> 6 -> 9
  lane 0: head -> 3 -> 6 -> 7 -> 9
add 12:
  path: lane 2: 6 (end) | lane 1: 9 (end) | lane 0: stay (end)
  coin: tails -> level 1 (in lanes 0..0)
  lane 2: head -> 6
  lane 1: head -> 6 -> 9
  lane 0: head -> 3 -> 6 -> 7 -> 9 -> 12
add 19:
  path: lane 2: 6 (end) | lane 1: 9 (end) | lane 0: 12 (end)
  coin: heads tails -> level 2 (in lanes 0..1)
  lane 2: head -> 6
  lane 1: head -> 6 -> 9 -> 19
  lane 0: head -> 3 -> 6 -> 7 -> 9 -> 12 -> 19
add 17:
  path: lane 2: 6 (end) | lane 1: 9 (next 19 >= 17, drop) | lane 0: 12 (next 19 >= 17)
  coin: tails -> level 1 (in lanes 0..0)
  lane 2: head -> 6
  lane 1: head -> 6 -> 9 -> 19
  lane 0: head -> 3 -> 6 -> 7 -> 9 -> 12 -> 17 -> 19
search 19:
  path: lane 2: 6 (end) | lane 1: 9 (next 19 >= 19, drop) | lane 0: 12 17 (next 19 >= 19)
  lane 0 next is 19: found, result 1
search 20:
  path: lane 2: 6 (end) | lane 1: 9 19 (end) | lane 0: stay (end)
  lane 0 ends: 20 is not there, result 0
erase 7:
  path: lane 2: 6 (end) | lane 1: stay (next 9 >= 7, drop) | lane 0: stay (next 7 >= 7)
  lane 0 next is 7: unlink it from lanes 0..0, free it, result 1
  lane 2: head -> 6
  lane 1: head -> 6 -> 9 -> 19
  lane 0: head -> 3 -> 6 -> 9 -> 12 -> 17 -> 19
erase 7:
  path: lane 2: 6 (end) | lane 1: stay (next 9 >= 7, drop) | lane 0: stay (next 9 >= 7)
  lane 0 next is bigger: nothing to erase, result 0
  lane 2: head -> 6
  lane 1: head -> 6 -> 9 -> 19
  lane 0: head -> 3 -> 6 -> 9 -> 12 -> 17 -> 19
search 7:
  path: lane 2: 6 (end) | lane 1: stay (next 9 >= 7, drop) | lane 0: stay (next 9 >= 7)
  lane 0 next is 9: not there, result 0
add 9:
  path: lane 2: 6 (end) | lane 1: stay (next 9 >= 9, drop) | lane 0: stay (next 9 >= 9)
  coin: tails -> level 1 (in lanes 0..0)
  lane 2: head -> 6
  lane 1: head -> 6 -> 9 -> 19
  lane 0: head -> 3 -> 6 -> 9 -> 9 -> 12 -> 17 -> 19
erase 9:
  path: lane 2: 6 (end) | lane 1: stay (next 9 >= 9, drop) | lane 0: stay (next 9 >= 9)
  lane 0 next is 9: unlink it from lanes 0..0, free it, result 1
  lane 2: head -> 6
  lane 1: head -> 6 -> 9 -> 19
  lane 0: head -> 3 -> 6 -> 9 -> 12 -> 17 -> 19
search 9:
  path: lane 2: 6 (end) | lane 1: stay (next 9 >= 9, drop) | lane 0: stay (next 9 >= 9)
  lane 0 next is 9: found, result 1
```

</details>

### Cost and edge cases {#lc1206-cost}

**Time.** Lane $i$ holds each node with probability $1/2^i$, so it holds about $n/2^i$ nodes and the top lane in use is about $\log_2 n$. To count the steps of one search, follow its path backwards from the final position. At each node on the path, the node either has a higher lane, in which case the path came down from above, or it has none, in which case the path came along the lane from the left. A fair coin makes these two cases equally likely, so on average the path makes one step along a lane for each step down. A search therefore makes about $\log_2 n$ drops and about the same number of steps to the right, which is $O(\log n)$ in expectation. `add` and `erase` are one such search plus at most `lvl` pointer updates, so they are $O(\log n)$ in expectation too. For $n = 50000$ there are about 16 lanes, which is why `MAXL` is 16, and a search makes roughly $2 \times 16 = 32$ steps instead of 25000.

The worst case is $O(n)$, when many coins in a row come up tails and one lane holds everything. This happens with probability that shrinks exponentially with the number of nodes involved, and it cannot be provoked by choosing the input.

**Memory.** A node is on lane $i$ with probability $1/2^i$, so the expected number of pointers per node is $1 + 1/2 + 1/4 + \dots = 2$, which is $O(n)$ in total. Our `Node` stores a fixed array of 16 pointers to keep the code short. A production version allocates only `lvl` pointers for each node.

<Quiz id="q3" />

**Edge cases.**

- An empty structure: `search` and `erase` return 0, because the head's pointers are all null and the walk ends at once.
- Repeats: `add` puts a copy before the existing ones, `erase` removes one copy at a time, and `search` answers 1 until the last copy is gone. Three copies of 4 need three successful erases and then the fourth returns 0.
- Negative values and 0 need no special handling, since only comparisons are used.
- Values added in falling order each go to the front of lane 0. The shape is still decided by the coin, so the lanes stay balanced.
- A different seed changes the towers but never the answers. The coin affects speed only.
- The lane count shrinks again: after the last tall node is erased, `skip_erase` lowers `lvl` until the top lane is non-empty.

> [!NOTE] Interview corner
> **What to say aloud.** "It is a sorted linked list with random express lanes. Every node is on lane 0 and gets one more lane for each head in a row. A search starts on the top lane, moves right while the next value is smaller than `x`, drops a lane otherwise, and ends on lane 0 just before the first value that is at least `x`. That is expected $O(\log n)$. `add` and `erase` are the same search, recording the last node before `x` on every lane, and then relinking those nodes. There are no rotations and no rebalancing."
>
> **Usual follow-ups.**
> - Why does randomness help? Any fixed input order can hurt a plain binary search tree, but no order can defeat a fair coin that does not look at the data.
> - What is the expected space, and how would you reduce it? Two pointers per node, by allocating only the lanes a node uses. A coin that comes up heads with probability 1/4 uses fewer pointers and makes the walks along a lane longer.
> - How do you turn it into a map or answer range queries? Store a value in the node, find the start of the range in $O(\log n)$ and walk along lane 0 for the $m$ items in the range, which costs $O(\log n + m)$.
> - Why do real systems use it? Updates touch only a few local pointers, which suits concurrent code. Sorted sets in Redis and the in-memory tables of LevelDB are built on skip lists.
> - How does it compare with a hash map? The hash map gives constant expected time but no order, so it cannot find the next larger value.
>
> **Classic mistakes.**
> - Walking with `<=` instead of `<`, which makes every present value look missing.
> - Unlinking an erased node from lane 0 only, which leaves dangling pointers on the upper lanes.
> - Opening a new lane with `upd` pointing at some node instead of the head.
> - Forgetting to free the node or to drop empty top lanes.
> - Using `rand()` with a time-based seed, which makes a bug impossible to reproduce.
> - Having no sentinel head, which forces special cases for an empty list and for a new smallest value.

<Quiz id="q4" />




## The design recipe, last time {#design-recipe}

Every problem in this group was solved by choosing a structure whose cheap operations match the operations that are called most. The skip list does that for ordered data: it takes the list, which is cheap to update, and adds random lanes, which make the search cheap. The checklist that carries over to any design question is short.

1. Write down the operations and what each must return.
2. Find the operation that is called most and costs most in the plain version. Here it is the walk from the head.
3. Choose the extra structure that makes that operation cheap and check what it costs the others. Here every node pays about two pointers, and updates have to maintain them.
4. State time and memory, say what the worst case is, and name the improvement you would make next.

As a last exercise, extend the program so that `skip_add` allocates a node with only `l` pointers instead of 16, and then add a function that counts how many stored values are smaller than `x`. The counting function needs each pointer to remember how many nodes it jumps over, which you can store beside the pointer and update during `add` and `erase`.

<Quiz id="q5" />

