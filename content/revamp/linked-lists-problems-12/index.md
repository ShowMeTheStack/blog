---
title: "Linked Lists, Round 2, 12: Swapping Adjacent Pairs and Reversing in Groups of K"
slug: "linked-lists-problems-12"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two list problems that both turn short stretches of a list around in place: swapping neighbouring nodes in pairs, and reversing the list in groups of a given size. The pair swap is the special case with groups of two."
tags: [data-structures, algorithms, interview-problems, linked-lists, c]
series: "Data Structures and Algorithms"
series_order: 226
teaches: [lc24-swap-nodes-in-pairs, lc25-reverse-nodes-in-k-group]
mentions: [sparse-matrix, triplet-representation, simple-vs-fast-transpose, sparse-matrix-addition]
prerequisites: [sparse-matrices-and-polynomials, linked-lists-problems-11]
merged_from: []
---

[Linked list techniques](/dsa-linked-lists) introduced the tools used here. Reversal rewires arrows one node at a time ([reversing a list](/dsa-linked-lists#reverse)), and a dummy node in front of the head means that the head is never a special case. The chapter on [reversing a sub-list and groups of even length](/linked-lists-problems-6) used one move over and over: a pointer `before` stands just in front of a stretch of nodes, `cur` stays on the first node of the stretch, and the node after `cur` is taken out and put at the front of the stretch. Repeating that move reverses the stretch, and `cur` ends as its tail.

Both problems below use that move on stretches of a fixed length. The first has length 2, so one move swaps a pair. The second has a general length `k`, so it first checks that a full stretch exists and then makes `k - 1` moves. The theory chapter also shows a [recursive version of reversal in groups](/dsa-linked-lists#reverse-groups); this chapter writes the loop version.

## Swap the nodes 2 by 2 {#lc24}

Practise it on LeetCode: 24. Swap Nodes in Pairs.

A singly linked list holds whole numbers. Swap every two nodes that stand next to each other: the first with the second, the third with the fourth, and so on. When the length is odd, the last node has no partner and stays where it is. The nodes themselves must move. Exchanging the values stored inside them is not allowed, since a node may carry a large record. The function returns the new head.

Our example is the list 10, 20, 30, 40, 50. It becomes 20, 10, 40, 30, 50. The two pairs (10, 20) and (30, 40) are swapped and 50 stays at the end.

### Brute force {#lc24-brute}

Copy the node pointers into an array while walking the list once. Exchange the array entries 2 by 2, then walk the array and set each node's `next` to the following entry, with `NULL` for the last. The result is correct and the time is $\Theta(n)$, but the array holds one pointer per node, so the extra space is $\Theta(n)$. A linked list exists to rearrange nodes without indexing, so using an array for this job is a sign that a better idea is available. For 100000 nodes the array holds 100000 pointers, which is 800000 bytes on a machine with 8-byte pointers.

<details><summary>Brute force program</summary>

```c title="swap_pairs_brute.c"
#include <stdio.h>

#define MAXN 100

struct node {
    int val;
    struct node *next;
};

/* Brute force with extra memory: collect the node pointers in an
   array, swap the array entries 2 by 2, then relink in array order.
   Same nodes, same result; O(n) extra space. */
struct node *swap_pairs_brute(struct node *head)
{
    struct node *arr[MAXN], *p, *tmp;
    int n = 0, i;

    for (p = head; p != NULL; p = p->next)
        arr[n++] = p;
    for (i = 0; i + 1 < n; i += 2) {
        tmp = arr[i];
        arr[i] = arr[i + 1];
        arr[i + 1] = tmp;
    }
    for (i = 0; i < n; i++)
        arr[i]->next = (i + 1 < n) ? arr[i + 1] : NULL;
    return n > 0 ? arr[0] : NULL;
}

static void show(const struct node *p)
{
    for (; p != NULL; p = p->next)
        printf("%d ", p->val);
    printf("\n");
}

static struct node pool[5] = {
    {10, &pool[1]}, {20, &pool[2]}, {30, &pool[3]},
    {40, &pool[4]}, {50, NULL}
};

int main(void)
{
    struct node *head = &pool[0];

    show(head);
    head = swap_pairs_brute(head);
    show(head);
    return 0;
}
```

```text output-of="swap_pairs_brute.c"
10 20 30 40 50 
20 10 40 30 50 
```

</details>

### The key observation {#lc24-idea}

Swapping two neighbouring nodes is a reversal of a stretch of length 2, so the move from the opener applies. Put a dummy node in front of the head and let `before` point to the node just in front of the current pair. Call the pair `first` and `second`. Three arrows change:

1. `first->next = second->next`: `first` now points past the pair.
2. `second->next = first`: `second` goes in front of `first`.
3. `before->next = second`: the node in front of the pair now leads to `second`.

After that `first` is the tail of the swapped pair, so `before = first` places `before` just in front of the next pair. The loop stops when fewer than two nodes follow `before`.

The order of the first two lines matters. If `second->next = first` were written first, the pointer to the rest of the list would be overwritten before it was saved, and every node after the pair would be lost. A good sentence to say aloud is: a swap of two nodes is a reversal of a stretch of length 2, and the dummy node makes the new head simply `dummy.next`.

### The solution in C {#lc24-code}

The function keeps the dummy node as an ordinary local structure. The loop condition tests `before->next` first and `before->next->next` second, so the second dereference happens only when the first pointer is not `NULL`. Inside the loop the first two lines name the pair, the next three lines are the three arrow changes in the order given above, and the last line moves `before`. The function returns `dummy.next`, which is the new head even when the first pair was swapped.

```c id="lc24-core"
struct node *swap_pairs(struct node *head)
{
    struct node dummy, *before = &dummy;
    struct node *first, *second;

    dummy.next = head;
    while (before->next != NULL
           && before->next->next != NULL) {
        first = before->next;
        second = first->next;
        first->next = second->next;
        second->next = first;
        before->next = second;
        before = first;
    }
    return dummy.next;
}
```

<details><summary>Full program</summary>

```c title="swap_pairs.c"
#include <stdio.h>

struct node {
    int val;
    struct node *next;
};

/* Swaps the nodes 2 by 2 (positions 1 and 2, 3 and 4, ...).
   An odd node at the end stays where it is.
   Moves the nodes, not the values. Returns the new head. */
struct node *swap_pairs(struct node *head)
{
    struct node dummy, *before = &dummy;
    struct node *first, *second;

    dummy.next = head;
    while (before->next != NULL
           && before->next->next != NULL) {
        first = before->next;
        second = first->next;
        first->next = second->next;
        second->next = first;
        before->next = second;
        before = first;
    }
    return dummy.next;
}

static void show(const struct node *p)
{
    for (; p != NULL; p = p->next)
        printf("%d ", p->val);
    printf("\n");
}

static struct node pool[5] = {
    {10, &pool[1]}, {20, &pool[2]}, {30, &pool[3]},
    {40, &pool[4]}, {50, NULL}
};

int main(void)
{
    struct node *head = &pool[0];

    show(head);
    head = swap_pairs(head);
    show(head);
    return 0;
}
```

</details>

```text id="lc24-out" output-of="swap_pairs.c"
10 20 30 40 50 
20 10 40 30 50 
```

<SeeLink src="verify/see/swap_pairs.c" output="lc24-out" label="Step through this in See" />

### Trace on our example {#lc24-trace}

Start with the list 10, 20, 30, 40, 50 and `before` at the dummy node. In round 1 the pair is `first` = 10 and `second` = 20. The first arrow makes 10 point to 30. The second makes 20 point to 10. The third makes the dummy node point to 20. The list reads 20, 10, 30, 40, 50, and `before` moves to 10, the tail of the swapped pair.

In round 2 the pair is `first` = 30 and `second` = 40. Now 30 points to 50, 40 points to 30, and 10 points to 40, so the list reads 20, 10, 40, 30, 50. The pointer `before` moves to 30. After 30 comes 50, and 50 has no node after it, so fewer than two nodes follow and the loop ends. The function returns `dummy.next`, which is the node holding 20.

<details><summary>Trace of the run</summary>

```text id="lc24-trace" output-of="trace_swap_pairs.c"
start: 10 20 30 40 50
  before = dummy  (dummy.next = head)
round 1: 2 nodes follow before.  first = node 0 (value 10)  second = node 1 (value 20)
  first->next = second->next:  first->next = node 2 (value 30)
  second->next = first
  before->next = second
  list: 20 10 30 40 50
  before = first:  before = node 0 (value 10)
round 2: 2 nodes follow before.  first = node 2 (value 30)  second = node 3 (value 40)
  first->next = second->next:  first->next = node 4 (value 50)
  second->next = first
  before->next = second
  list: 20 10 40 30 50
  before = first:  before = node 2 (value 30)
stop: after before  before->next = node 4 (value 50)  before->next->next = NULL
  fewer than 2 nodes follow, so the loop ends
result: 20 10 40 30 50
```

</details>

### Cost and edge cases {#lc24-cost}

Each round looks at two nodes and writes three arrows plus one move of `before`, which is a constant amount of work. A list of `n` nodes has $\lfloor n/2 \rfloor$ rounds, so the time is $\Theta(n)$. The extra memory is the dummy node and three pointers, so the space is $\Theta(1)$. The brute force has the same time but $\Theta(n)$ space. For our example $\lfloor 5/2 \rfloor = 2$ rounds happen, which matches the trace.

Edge cases:

- An empty list fails the loop test at once and the function returns `NULL`.
- A list with one node is returned unchanged, because `before->next->next` is `NULL`.
- A list with exactly 2 nodes changes its head. The dummy node handles this without extra code.
- With 3 nodes one pair is swapped and the last node stays. With 4 nodes there is no leftover.
- Repeated values cause no trouble, since nodes are moved and values are never compared.

> [!NOTE] Interview corner
> **What to say aloud.** Brute force copies the node pointers into an array, swaps neighbours there and relinks, which costs linear time and linear extra space. In place, I put a dummy node in front, keep `before` just ahead of the pair, change three arrows per pair, and move `before` to the pair's new tail. That is one pass, linear time and constant space. I move nodes and leave the values alone, and an odd last node stays.
>
> **Follow-ups.** A recursive version swaps the first pair and sets `first->next` to the result for the rest, using one stack frame per pair, so the loop is better for long lists. If swapping values were allowed, the problem would be trivial, so ask whether it is. For a doubly linked list the `prev` pointers must be fixed too. Groups of any size are the next problem.
>
> **Classic mistakes.** Writing `second->next = first` before saving `second->next` loses the rest of the list. Moving `before` to `second` instead of `first` skips nodes. Testing `before->next->next` before `before->next` crashes on a list of even length. Returning the old head, which is now the second node, instead of `dummy.next` is the last usual slip.

<Quiz id="q1" />

<Quiz id="q2" />

## Reverse the list k nodes at a time {#lc25}

Practise it on LeetCode: 25. Reverse Nodes in k-Group.

A singly linked list holds whole numbers, and a whole number `k` of at least 1 is given. Reverse the first `k` nodes, then the next `k` nodes, and so on. When fewer than `k` nodes remain at the end, they keep their order. The nodes move and the values stay inside them. The function returns the new head.

Our example is the list 10, 20, 30, 40, 50, 60, 70 with `k` = 3. It becomes 30, 20, 10, 60, 50, 40, 70. The groups (10, 20, 30) and (40, 50, 60) are reversed, and 70 is alone, fewer than 3 nodes, so it stays.

### Brute force {#lc25-brute}

Copy the node pointers into an array, reverse each full block of `k` entries with two indices moving towards each other, leave the short block at the end, and relink in array order. The time is $\Theta(n)$ and the extra space is $\Theta(n)$, with the same objection as before: an array does a job that pointer changes can do on their own.

<details><summary>Brute force program</summary>

```c title="reverse_groups_brute.c"
#include <stdio.h>

#define MAXN 100

struct node {
    int val;
    struct node *next;
};

/* Brute force with extra memory: collect the node pointers in an
   array, reverse every full block of k entries, relink in array
   order. A short block at the end is left alone. O(n) extra space. */
struct node *reverse_groups_brute(struct node *head, int k)
{
    struct node *arr[MAXN], *p, *tmp;
    int n = 0, g, i, j;

    for (p = head; p != NULL; p = p->next)
        arr[n++] = p;
    for (g = 0; g + k <= n; g += k) {
        for (i = g, j = g + k - 1; i < j; i++, j--) {
            tmp = arr[i];
            arr[i] = arr[j];
            arr[j] = tmp;
        }
    }
    for (i = 0; i < n; i++)
        arr[i]->next = (i + 1 < n) ? arr[i + 1] : NULL;
    return n > 0 ? arr[0] : NULL;
}

static void show(const struct node *p)
{
    for (; p != NULL; p = p->next)
        printf("%d ", p->val);
    printf("\n");
}

static struct node pool[7] = {
    {10, &pool[1]}, {20, &pool[2]}, {30, &pool[3]},
    {40, &pool[4]}, {50, &pool[5]}, {60, &pool[6]},
    {70, NULL}
};

int main(void)
{
    struct node *head = &pool[0];

    show(head);
    head = reverse_groups_brute(head, 3);
    show(head);
    return 0;
}
```

```text output-of="reverse_groups_brute.c"
10 20 30 40 50 60 70 
30 20 10 60 50 40 70 
```

</details>

### The key observation {#lc25-idea}

Two things happen per group.

First, look before reversing. Walk a probe pointer `k` steps from `before->next`. If the probe reaches `NULL` early, fewer than `k` nodes remain, so the loop stops and the rest of the list stays as it is. Probing first matters because a group cannot be un-reversed cheaply once it has been started.

Second, reverse the group with the move from the opener. The pointer `cur` stays on the first node of the group. Each round takes `moved = cur->next` out of its place and puts it at the front of the group, directly after `before`. Because `cur` never changes during the group, it ends as the tail of the reversed group, and `k - 1` rounds are enough: the first node is already in place relative to itself. Then `before = cur` places `before` in front of the next group.

The four assignments in a round are `moved = cur->next`, `cur->next = moved->next`, `moved->next = before->next` and `before->next = moved`. They are the same steps as in the pair swap, repeated. With `k` = 2 there is one round per group, and the function behaves exactly like `swap_pairs`.

### The solution in C {#lc25-code}

The outer loop runs once per group. The inner loop with the probe counts how many nodes it found in `i`, and `if (i < k) break;` stops when the group is short. After a successful probe, `cur` marks the first node, and the second loop makes `k - 1` moves. The last line of the outer loop sets `before = cur`. The pair `i < k && probe != NULL` in the probe loop stops at `k` steps or at the end of the list, whichever comes first.

```c id="lc25-core"
struct node *reverse_groups(struct node *head, int k)
{
    struct node dummy, *before = &dummy;
    struct node *cur, *moved, *probe;
    int i;

    dummy.next = head;
    for (;;) {
        probe = before->next;
        for (i = 0; i < k && probe != NULL; i++)
            probe = probe->next;
        if (i < k)
            break;
        cur = before->next;
        for (i = 1; i < k; i++) {
            moved = cur->next;
            cur->next = moved->next;
            moved->next = before->next;
            before->next = moved;
        }
        before = cur;
    }
    return dummy.next;
}
```

<details><summary>Full program</summary>

```c title="reverse_groups.c"
#include <stdio.h>

struct node {
    int val;
    struct node *next;
};

/* Reverses the list k nodes at a time, from the front.
   Fewer than k nodes left at the end stay as they are.
   k >= 1. Moves the nodes, not the values. Returns the new head. */
struct node *reverse_groups(struct node *head, int k)
{
    struct node dummy, *before = &dummy;
    struct node *cur, *moved, *probe;
    int i;

    dummy.next = head;
    for (;;) {
        probe = before->next;
        for (i = 0; i < k && probe != NULL; i++)
            probe = probe->next;
        if (i < k)
            break;
        cur = before->next;
        for (i = 1; i < k; i++) {
            moved = cur->next;
            cur->next = moved->next;
            moved->next = before->next;
            before->next = moved;
        }
        before = cur;
    }
    return dummy.next;
}

static void show(const struct node *p)
{
    for (; p != NULL; p = p->next)
        printf("%d ", p->val);
    printf("\n");
}

static struct node pool[7] = {
    {10, &pool[1]}, {20, &pool[2]}, {30, &pool[3]},
    {40, &pool[4]}, {50, &pool[5]}, {60, &pool[6]},
    {70, NULL}
};

int main(void)
{
    struct node *head = &pool[0];

    show(head);
    head = reverse_groups(head, 3);
    show(head);
    return 0;
}
```

</details>

```text id="lc25-out" output-of="reverse_groups.c"
10 20 30 40 50 60 70 
30 20 10 60 50 40 70 
```

<SeeLink src="verify/see/reverse_groups.c" output="lc25-out" label="Step through this in See" />

### Trace on our example {#lc25-trace}

Start with 10, 20, 30, 40, 50, 60, 70 and `k` = 3. In group 1, `before` is the dummy node. The probe walks over 10, 20 and 30 and finds 3 nodes, which is a full group. Then `cur` is 10, and it stays there. In round 1, `moved` is 20 and goes to the front of the group, so the list reads 20, 10, 30, 40, 50, 60, 70. In round 2, `moved` is 30 and goes to the front, giving 30, 20, 10, 40, 50, 60, 70. Now `before` moves to 10, the tail of the reversed group.

In group 2, the probe walks over 40, 50 and 60 and finds 3 nodes. Here `cur` is 40. Round 1 moves 50 to the front of the group, giving 30, 20, 10, 50, 40, 60, 70. Round 2 moves 60 to the front, giving 30, 20, 10, 60, 50, 40, 70. Then `before` moves to 40.

In group 3, the probe walks from 70 and finds only 1 node, fewer than 3, so the loop stops. The result is 30, 20, 10, 60, 50, 40, 70.

<details><summary>Trace of the run</summary>

```text id="lc25-trace" output-of="trace_reverse_groups.c"
start: 10 20 30 40 50 60 70
group 1:  before = dummy
  probe walks 3 steps from before->next: 10 20 30  -> 3 node(s) found, a full group
  cur = node 0 (value 10)  (cur stays on this node: it ends as the tail of the group)
  round 1:  moved = node 1 (value 20)  goes to the front of the group
    list: 20 10 30 40 50 60 70
  round 2:  moved = node 2 (value 30)  goes to the front of the group
    list: 30 20 10 40 50 60 70
  before = cur:  before = node 0 (value 10)
group 2:  before = node 0 (value 10)
  probe walks 3 steps from before->next: 40 50 60  -> 3 node(s) found, a full group
  cur = node 3 (value 40)  (cur stays on this node: it ends as the tail of the group)
  round 1:  moved = node 4 (value 50)  goes to the front of the group
    list: 30 20 10 50 40 60 70
  round 2:  moved = node 5 (value 60)  goes to the front of the group
    list: 30 20 10 60 50 40 70
  before = cur:  before = node 3 (value 40)
group 3:  before = node 3 (value 40)
  probe walks 3 steps from before->next: 70  -> 1 node(s) found, fewer than 3: stop, the rest stays
result: 30 20 10 60 50 40 70
```

</details>

### Cost and edge cases {#lc25-cost}

Each full group costs a probe that reads `k` nodes, then `k - 1` moves of four pointer writes, then one write for `before`. That is about `5k` operations for `k` nodes, a constant per node. The short group at the end is probed once and left alone. Every node is therefore touched a constant number of times, the time is $\Theta(n)$, and the extra space is $\Theta(1)$ whatever `k` is: four pointers, one counter and the dummy node. The brute force has the same time and $\Theta(n)$ space. Our example makes 2 full groups with 2 moves each, which is 4 moves in total.

Edge cases:

- With `k` = 1 every group of one node reverses to itself, so the list is unchanged.
- With `k` equal to the length, the whole list is reversed once.
- With `k` greater than the length, the first probe fails and nothing changes.
- With `k` = 2 the result equals the pair swap of the first problem.
- A length that is a multiple of `k` leaves no short group at the end.
- An empty list returns `NULL`, and two nodes with `k` = 2 change the head, which the dummy node handles.

> [!NOTE] Interview corner
> **What to say aloud.** Brute force stores the node pointers in an array, reverses each block of `k` and relinks, in linear time and linear space. In place, for each group I first probe `k` nodes ahead and stop if they are not there. Then I reverse the group by moving the next node to the front `k - 1` times, and step `before` to the group's tail. Each node is probed once and moved at most once, so the time is linear and the space is constant. With `k` = 2 this is the pair swap.
>
> **Follow-ups.** To reverse the short last group too, reverse however many nodes the probe found, or skip the probe. A recursive version reverses `k` nodes, then joins the tail to the result for the rest, with one stack frame per group. Reversing only every second group, or groups of growing size, uses the same engine with a different probe length. The three-pointer reversal with `prev`, `curr` and `next` also works but needs more bookkeeping to reconnect the group at both ends.
>
> **Classic mistakes.** Forgetting the probe reverses a short last group, and probing `k - 1` nodes instead of `k` has the same effect. Not setting `before = cur` after a group loses the rest of the list. Reusing the old `before` for the next group makes the groups overlap. A recursive version without a base case for fewer than `k` nodes fails on short lists. Swapping values instead of moving nodes is the shortcut an interviewer usually forbids.

<Quiz id="q3" />

## What the two problems share {#shared}

Both problems turn a stretch of nodes around while a pointer called `before` marks where the stretch starts. The dummy node in front of the head removes the special case for the first stretch. The pair swap has stretches of length 2, and reversal in groups has stretches of length `k`, so the first problem is the second one with `k` = 2.

Two checks keep the code safe. Before touching a stretch, make sure that all of its nodes exist, either with the two-step test `before->next` and `before->next->next` or with the probe. And after a stretch, move `before` to its tail, which is the node `first` or `cur` that never moved. A good exercise is to change `reverse_groups` so that the short last group is reversed as well: the probe then reports how many nodes it found, and the group is reversed with that many nodes minus one moves.

<Quiz id="q4" />
