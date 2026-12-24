---
title: "Linked Lists, Round 2, 9: Grouping Odd and Even Positions and Rotating a List by K"
slug: "linked-lists-problems-9"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two relinking problems on singly linked lists: grouping the nodes at odd positions before those at even positions, and rotating a list to the right by k places even when k is huge."
tags: [data-structures, algorithms, interview-problems, linked-lists, c]
series: "Data Structures and Algorithms"
series_order: 223
teaches: [lc328-odd-even-linked-list, lc61-rotate-list]
mentions: [linked-sparse-representation]
prerequisites: [sparse-matrices-and-polynomials, linked-lists-problems-8]
merged_from: []
---

The [linked list techniques](/dsa-linked-lists) rest on three habits. A pointer that lags one node behind makes it possible to unlink a node or insert after one. A dummy node in front of the head removes the special case for the first node. Most important, a list problem is solved by relinking: the `next` fields change and the nodes stay where they are. The [previous chapter](/linked-lists-problems-8) copied a list with extra links and sorted a list by merging. Both problems here are pure relinking. No value is copied and no node is allocated, so the time is linear and the extra space is a few pointers.

The first problem moves the nodes at odd positions in front of the nodes at even positions. The second rotates a list to the right by `k` places, where `k` may be far larger than the list.

## Odd positions, then even ones {#lc328}

Practise it on LeetCode: 328. Odd Even Linked List.

A chain has `n` nodes, and positions are counted from 1. Rearrange it so that the nodes at positions 1, 3, 5 and so on come first, in their old order, followed by the nodes at positions 2, 4, 6 and so on, also in their old order. The rule is about positions, so the stored values can be anything, including repeated values. The same nodes must be reused: no new nodes and no array.

Our example is the chain 5, 3, 8, 1, 9, 6, 7 with `n` = 7. The odd positions hold 5, 8, 9, 7 and the even positions hold 3, 1, 6, so the answer is 5, 8, 9, 7, 3, 1, 6.

### Brute force {#lc328-brute}

The simplest plan copies every value into an array of `n` cells, then walks the chain again and writes the values at array indices 0, 2, 4 and so on into the first nodes, followed by the values at indices 1, 3, 5 and so on into the rest. The program below does this and prints the expected answer. It makes three passes over the chain (count, copy, write back), which is 21 node visits for our 7 nodes, and it needs `n` extra cells. The time is $\Theta(n)$ and the extra space is $\Theta(n)$. It also moves values between nodes instead of relinking, which an interviewer rules out when the question says to reuse the nodes.

<details><summary>Brute force program</summary>

```c title="odd_even_group_brute.c"
#include <stdio.h>
#include <stdlib.h>

struct node {
    int data;
    struct node *next;
};

/* a chain holding v[0], v[1], ..., v[n-1] */
struct node *build(const int v[], int n)
{
    struct node *head = NULL, *p;
    int i;
    for (i = n - 1; i >= 0; i--) {
        p = malloc(sizeof *p);
        if (p == NULL)
            exit(1);
        p->data = v[i];
        p->next = head;
        head = p;
    }
    return head;
}

void print_list(const char *label, const struct node *p)
{
    printf("%s", label);
    for (; p != NULL; p = p->next)
        printf(" %d", p->data);
    printf("\n");
}

void free_list(struct node *p)
{
    struct node *next;
    while (p != NULL) {
        next = p->next;
        free(p);
        p = next;
    }
}

/* brute force: copy every value into an array, then
   write the odd positions back first and the even
   positions after them; n extra cells */
struct node *odd_even_group_brute(struct node *head)
{
    struct node *p;
    int n = 0, i, *v;
    for (p = head; p != NULL; p = p->next)
        n++;
    if (n == 0)
        return head;
    v = malloc(sizeof *v * (unsigned long)n);
    if (v == NULL)
        exit(1);
    for (p = head, i = 0; p != NULL; p = p->next)
        v[i++] = p->data;
    p = head;
    for (i = 0; i < n; i += 2) {   /* positions 1, 3, ... */
        p->data = v[i];
        p = p->next;
    }
    for (i = 1; i < n; i += 2) {   /* positions 2, 4, ... */
        p->data = v[i];
        p = p->next;
    }
    free(v);
    return head;
}

int main(void)
{
    int v[] = {5, 3, 8, 1, 9, 6, 7};
    struct node *head = build(v, 7);
    print_list("chain:    ", head);
    head = odd_even_group_brute(head);
    print_list("regrouped:", head);
    free_list(head);
    return 0;
}
```

```text output-of="odd_even_group_brute.c"
chain:     5 3 8 1 9 6 7
regrouped: 5 8 9 7 3 1 6
```

</details>

### The key observation {#lc328-idea}

Two chains are built at the same time. Keep a pointer `odd` at the last node of the odd group and a pointer `even` at the last node of the even group. The next odd node is always `even->next`, because the node after an even-position node sits at an odd position. After `odd` takes that node, the next even node is `odd->next`. So one round of the loop is

1. `odd->next = even->next`, then `odd = odd->next`;
2. `even->next = odd->next`, then `even = even->next`.

Each round moves both groups one node forward, and nothing is lost: the node that one pointer skips is exactly the node the other pointer holds. The head of the even group is saved in `even_head` at the start, because at the end the odd tail must be linked to it.

The loop runs while `even` and `even->next` both exist. If `even` is `NULL` the chain has an odd length and the last node was taken by `odd`. If `even->next` is `NULL`, the last node is an even one and no odd node is left to take. In both cases the two groups are complete.

### The solution in C {#lc328-code}

The function first returns `NULL` for an empty chain, so that `head->next` is never read. It then sets up `odd`, `even` and `even_head`, runs the two-step round described above, and joins the groups with the last line. The first block is the whole function; the full program with `main` is in the box below it, together with its output.

```c id="lc328-core"
/* nodes at positions 1, 3, 5, ... first, then the
   nodes at positions 2, 4, 6, ...; each group keeps
   its old order; the same nodes, relinked */
struct node *odd_even_group(struct node *head)
{
    struct node *odd, *even, *even_head;
    if (head == NULL)
        return NULL;
    odd = head;
    even = even_head = head->next;
    while (even != NULL && even->next != NULL) {
        odd->next = even->next;   /* skip over even */
        odd = odd->next;
        even->next = odd->next;   /* skip over odd */
        even = even->next;
    }
    odd->next = even_head;        /* join the groups */
    return head;
}
```

<details><summary>Full program</summary>

```c title="odd_even_group.c"
#include <stdio.h>
#include <stdlib.h>

struct node {
    int data;
    struct node *next;
};

/* a chain holding v[0], v[1], ..., v[n-1] */
struct node *build(const int v[], int n)
{
    struct node *head = NULL, *p;
    int i;
    for (i = n - 1; i >= 0; i--) {
        p = malloc(sizeof *p);
        if (p == NULL)
            exit(1);
        p->data = v[i];
        p->next = head;
        head = p;
    }
    return head;
}

void print_list(const char *label, const struct node *p)
{
    printf("%s", label);
    for (; p != NULL; p = p->next)
        printf(" %d", p->data);
    printf("\n");
}

void free_list(struct node *p)
{
    struct node *next;
    while (p != NULL) {
        next = p->next;
        free(p);
        p = next;
    }
}

/* nodes at positions 1, 3, 5, ... first, then the
   nodes at positions 2, 4, 6, ...; each group keeps
   its old order; the same nodes, relinked */
struct node *odd_even_group(struct node *head)
{
    struct node *odd, *even, *even_head;
    if (head == NULL)
        return NULL;
    odd = head;
    even = even_head = head->next;
    while (even != NULL && even->next != NULL) {
        odd->next = even->next;   /* skip over even */
        odd = odd->next;
        even->next = odd->next;   /* skip over odd */
        even = even->next;
    }
    odd->next = even_head;        /* join the groups */
    return head;
}

int main(void)
{
    int v[] = {5, 3, 8, 1, 9, 6, 7};
    struct node *head = build(v, 7);
    print_list("chain:    ", head);
    head = odd_even_group(head);
    print_list("regrouped:", head);
    free_list(head);
    return 0;
}
```

</details>

```text id="lc328-out" output-of="odd_even_group.c"
chain:     5 3 8 1 9 6 7
regrouped: 5 8 9 7 3 1 6
```

<SeeLink src="verify/see/odd_even_group.c" output="lc328-out" label="Step through this in See" />

### Trace on our example {#lc328-trace}

The trace shows the pointers after each round of the loop, together with the two groups built so far.

1. At the start `odd` is at 5, `even` and `even_head` are both at 3.
2. Round 1: 5 is linked to 8 and `odd` moves to 8; then 3 is linked to 1 and `even` moves to 1. The odd group is 5, 8 and the even group is 3, 1.
3. Round 2: 8 is linked to 9 and 1 is linked to 6. The groups are 5, 8, 9 and 3, 1, 6.
4. Round 3: 9 is linked to 7, and then 6 is linked to what follows 7, which is `NULL`. Now `even` is `NULL`, and the loop stops.
5. The join sets `7->next = 3`, so the odd group continues into the even group, and the chain reads 5, 8, 9, 7, 3, 1, 6.

The even group already ends with `NULL`, because the last even node was linked to whatever came after the last odd node. No extra step is needed to terminate the chain.

<details><summary>Trace of the run</summary>

```text id="lc328-trace" output-of="odd_even_group_trace.c"
chain:     5 3 8 1 9 6 7
start: odd=5 even=3 even_head=3
step 1: 5->next = 8, odd=8, 3->next = 1, even=1 | odd group: 5 8 | even group: 3 1
step 2: 8->next = 9, odd=9, 1->next = 6, even=6 | odd group: 5 8 9 | even group: 3 1 6
step 3: 9->next = 7, odd=7, 6->next = NULL, even=NULL | odd group: 5 8 9 7 | even group: 3 1 6
stop: even=NULL
join: 7->next = 3
regrouped: 5 8 9 7 3 1 6
```

</details>

### Cost and edge cases {#lc328-cost}

**Time.** Each round advances `even` by two nodes and does two writes and two moves of a pointer. The loop runs about $n/2$ times, which is 3 rounds for $n = 7$, so the work is proportional to $n$ and the time is $\Theta(n)$ in a single pass. **Space.** Three pointers are used, so the extra space is $\Theta(1)$. There is no `malloc` and no value is copied.

**Edge cases.**

- An empty chain returns `NULL` immediately.
- With one node `even` is `NULL`, the loop is skipped, and `odd->next` is set to `NULL`, which it already was.
- With two nodes the loop is skipped because `even->next` is `NULL`, and the join gives the same chain again: 1, 2 stays 1, 2.
- With three nodes 1, 2, 3 the answer is 1, 3, 2.
- Equal values such as 4, 4, 4, 4 stay the same, because only positions matter.
- Negative values behave like any others: -1, -2, -3, -4, -5 becomes -1, -3, -5, -2, -4.

> [!NOTE] Interview corner
> **What to say aloud.** The rule is about positions, so I keep two tails, `odd` and `even`, and let them skip over each other. The first even node is saved so that the odd tail can be joined to it at the end. The same nodes are reused, with one pass and constant space.
>
> **Follow-ups.** Why does the loop test `even` and `even->next` and not `odd`? Because `even` is always one node ahead, and when it or its successor is missing there is no odd node left to take. For groups of three positions, use three tails and three saved heads. To put the even group first, join the other way and return `even_head`. The method is stable, since each group keeps its order.
>
> **Classic mistakes.** Forgetting `even_head`, so the odd tail has nothing to join. Testing only `even->next` and crashing on a one-node chain, where `even` itself is `NULL`. Joining before the loop ends. Copying values when the interviewer asked for relinking.

<Quiz id="q1" />

<Quiz id="q2" />

## Rotate a chain right by k places {#lc61}

Practise it on LeetCode: 61. Rotate List.

A chain has `n` nodes and a number `k` of at least 0 is given. Rotating to the right by `k` places moves every node `k` places towards the end, and the nodes that fall off the end come round to the front in their order. Equivalently, the last `k` nodes move to the front. The number `k` may be larger than the length: a chain of 500 nodes may be asked to rotate by 2,000,000,000 places. The same nodes must be reused.

Our example is 2, 7, 1, 8, 4 with `k` = 2. The last two nodes, 8 and 4, move to the front, and the result is 8, 4, 2, 7, 1. Rotating that result by 8 places gives 2, 7, 1, 8, 4 again, and the reason is worked out below.

### Brute force {#lc61-brute}

Rotate by one place `k` times. Each rotation walks to the second last node, which takes $n - 2$ hops, detaches the last node and puts it in front. The cost is about $k(n-2)$ hops, which is $\Theta(nk)$. For our 5 nodes and `k` = 2 that is 6 hops, which is fine. For 500 nodes and `k` = 2,000,000,000 it is 996,000,000,000 hops, far too many. The program below gives the right answer on our example and serves as a reference.

<details><summary>Brute force program</summary>

```c title="rotate_right_brute.c"
#include <stdio.h>
#include <stdlib.h>

struct node {
    int data;
    struct node *next;
};

/* a chain holding v[0], v[1], ..., v[n-1] */
struct node *build(const int v[], int n)
{
    struct node *head = NULL, *p;
    int i;
    for (i = n - 1; i >= 0; i--) {
        p = malloc(sizeof *p);
        if (p == NULL)
            exit(1);
        p->data = v[i];
        p->next = head;
        head = p;
    }
    return head;
}

void print_list(const char *label, const struct node *p)
{
    printf("%s", label);
    for (; p != NULL; p = p->next)
        printf(" %d", p->data);
    printf("\n");
}

void free_list(struct node *p)
{
    struct node *next;
    while (p != NULL) {
        next = p->next;
        free(p);
        p = next;
    }
}

/* brute force: k times, walk to the last node,
   detach it and put it in front; k walks of n steps */
struct node *rotate_right_brute(struct node *head,
                                int k)
{
    struct node *p;
    int t;
    if (head == NULL || head->next == NULL)
        return head;
    for (t = 0; t < k; t++) {
        p = head;
        while (p->next->next != NULL)   /* second last */
            p = p->next;
        p->next->next = head;           /* last -> front */
        head = p->next;
        p->next = NULL;
    }
    return head;
}

int main(void)
{
    int v[] = {2, 7, 1, 8, 4};
    struct node *head = build(v, 5);
    print_list("chain:        ", head);
    head = rotate_right_brute(head, 2);
    print_list("rotated by 2: ", head);
    head = rotate_right_brute(head, 8);
    print_list("then by 8:    ", head);
    free_list(head);
    return 0;
}
```

```text output-of="rotate_right_brute.c"
chain:         2 7 1 8 4
rotated by 2:  8 4 2 7 1
then by 8:     2 7 1 8 4
```

</details>

### The key observation {#lc61-idea}

Rotating by `n` places changes nothing, because every node has gone all the way round. So only `k` mod `n` matters, and a single walk finds both `n` and the last node. A rotation by `k` moves the last `k` nodes to the front. The new last node is therefore at position $n - k$ counted from 1, and the new head is the node after it.

The ring trick does this with three pointer writes. Link the old last node to the head, which closes the chain into a ring. Walk to the new last node. Take the node after it as the new head and set its `next` to `NULL`, which opens the ring at the right place. No node is moved or copied.

### The solution in C {#lc61-code}

The code follows the three steps. The counting loop finds `last` and `n`, starting with `n` = 1 because the head itself is already counted. The remainder `k % n` comes next, and a remainder of 0 returns at once, since the ring would otherwise be closed and never opened. The loop with `cut` makes $n - k - 1$ hops, so `cut` ends on position $n - k$. The three lines at the end close the ring, take the new head and open the ring. Reducing `k` first also keeps the arithmetic safe: `k % n` is a single division and cannot overflow an `int`. The output below is from the full program, which rotates the example by 2 and then the result by 8.

```c id="lc61-core"
/* moves the last k nodes to the front, k >= 0;
   returns the new head */
struct node *rotate_right(struct node *head,
                          int k)
{
    struct node *last = head, *cut;
    int n = 1, i;
    if (head == NULL || head->next == NULL)
        return head;
    while (last->next != NULL) {  /* count, find last */
        last = last->next;
        n++;
    }
    k = k % n;                    /* n turns = no turn */
    if (k == 0)
        return head;
    cut = head;                   /* the new last node */
    for (i = 1; i < n - k; i++)
        cut = cut->next;
    last->next = head;            /* close the ring */
    head = cut->next;             /* new head */
    cut->next = NULL;             /* open the ring */
    return head;
}
```

<details><summary>Full program</summary>

```c title="rotate_right.c"
#include <stdio.h>
#include <stdlib.h>

struct node {
    int data;
    struct node *next;
};

/* a chain holding v[0], v[1], ..., v[n-1] */
struct node *build(const int v[], int n)
{
    struct node *head = NULL, *p;
    int i;
    for (i = n - 1; i >= 0; i--) {
        p = malloc(sizeof *p);
        if (p == NULL)
            exit(1);
        p->data = v[i];
        p->next = head;
        head = p;
    }
    return head;
}

void print_list(const char *label, const struct node *p)
{
    printf("%s", label);
    for (; p != NULL; p = p->next)
        printf(" %d", p->data);
    printf("\n");
}

void free_list(struct node *p)
{
    struct node *next;
    while (p != NULL) {
        next = p->next;
        free(p);
        p = next;
    }
}

/* moves the last k nodes to the front, k >= 0;
   returns the new head */
struct node *rotate_right(struct node *head,
                          int k)
{
    struct node *last = head, *cut;
    int n = 1, i;
    if (head == NULL || head->next == NULL)
        return head;
    while (last->next != NULL) {  /* count, find last */
        last = last->next;
        n++;
    }
    k = k % n;                    /* n turns = no turn */
    if (k == 0)
        return head;
    cut = head;                   /* the new last node */
    for (i = 1; i < n - k; i++)
        cut = cut->next;
    last->next = head;            /* close the ring */
    head = cut->next;             /* new head */
    cut->next = NULL;             /* open the ring */
    return head;
}

int main(void)
{
    int v[] = {2, 7, 1, 8, 4};
    struct node *head = build(v, 5);
    print_list("chain:        ", head);
    head = rotate_right(head, 2);
    print_list("rotated by 2: ", head);
    head = rotate_right(head, 8);
    print_list("then by 8:    ", head);
    free_list(head);
    return 0;
}
```

</details>

```text id="lc61-out" output-of="rotate_right.c"
chain:         2 7 1 8 4
rotated by 2:  8 4 2 7 1
then by 8:     2 7 1 8 4
```

<SeeLink src="verify/see/rotate_right.c" output="lc61-out" label="Step through this in See" />

### Trace on our example {#lc61-trace}

First call, `k` = 2.

1. The counting walk ends with `last` at 4 and `n` = 5.
2. $2 \bmod 5 = 2$, so the new last node is at position $5 - 2 = 3$. The walk makes two hops, from 2 to 7 to 1, and `cut` is at 1.
3. The ring is closed with `4->next = 2`.
4. The new head is `cut->next`, which is 8.
5. The ring is opened with `1->next = NULL`. The chain is 8, 4, 2, 7, 1.

Second call, `k` = 8, on the chain 8, 4, 2, 7, 1. The counting walk gives `n` = 5 again, and $8 \bmod 5 = 3$. The new last node is at position $5 - 3 = 2$, so `cut` makes one hop, from 8 to 4. The ring is closed with `1->next = 8`, the new head is 2 and `4->next = NULL` opens it. The chain is 2, 7, 1, 8, 4, as at the start. This is the earlier remark: the two calls rotated by $2 + 8 = 10$ places in all, which is a multiple of 5.

<details><summary>Trace of the run</summary>

```text id="lc61-trace" output-of="rotate_right_trace.c"
chain:         2 7 1 8 4
count: last=2 n=1
count: last=7 n=2
count: last=1 n=3
count: last=8 n=4
count: last=4 n=5
k = 2 mod 5 = 2
cut walk: cut=2 (i=1), target n - k = 3 steps
cut walk: i=2 cut=7
cut walk: i=3 cut=1
close: 4->next = 2 (a ring)
new head = cut->next = 8
open: 1->next = NULL
rotated by 2:  8 4 2 7 1
count: last=8 n=1
count: last=4 n=2
count: last=2 n=3
count: last=7 n=4
count: last=1 n=5
k = 8 mod 5 = 3
cut walk: cut=8 (i=1), target n - k = 2 steps
cut walk: i=2 cut=4
close: 1->next = 8 (a ring)
new head = cut->next = 2
open: 4->next = NULL
then by 8:     2 7 1 8 4
```

</details>

### Cost and edge cases {#lc61-cost}

**Time.** The counting walk makes $n - 1$ hops and the walk to `cut` makes at most $n - 2$ hops, so there are fewer than $2n$ hops and 3 pointer writes. The time is $\Theta(n)$ and does not depend on `k`, because of the remainder. For 500 nodes and `k` = 2,000,000,000 the remainder is 0, and the work is the 499 hops of the counting walk. **Space.** `last`, `cut`, `n` and `i` give $\Theta(1)$.

**Edge cases.**

- An empty chain or a single node is returned unchanged, whatever `k` is.
- With `k` = 0, or with `k` equal to the length, the remainder is 0 and the chain is unchanged: 1, 2, 3 rotated by 0 or by 3 stays 1, 2, 3.
- With two nodes, 1, 2 rotated by 1 gives 2, 1.
- A huge `k` is reduced first: 2, 7, 1, 8, 4 rotated by 2,000,000,000 is unchanged, and by 2,000,000,001 it becomes 4, 2, 7, 1, 8.
- Repeated or negative values need no special handling: -4, 0, -4 rotated by 1 gives -4, -4, 0.

> [!NOTE] Interview corner
> **What to say aloud.** First I reduce `k` modulo `n`, which I get from the same walk that finds the last node. Then I close the chain into a ring and cut it at position `n` minus `k`. That is three writes, and no node is moved or copied.
>
> **Follow-ups.** Rotating left by `k` is rotating right by `n - k` after the remainder, so the cut falls at position `k`. A negative `k` can be read as a left rotation and normalised with `((k % n) + n) % n`. One walk is not enough unless `n` is given, because the cut position depends on `n`. In a circular list the rotation is only a move of the head pointer.
>
> **Classic mistakes.** Forgetting the remainder and walking billions of steps round the ring. An off-by-one error in the cut position. Forgetting `cut->next = NULL`, which leaves an endless ring that no print loop ever leaves. Returning the old head. Closing the ring before the test for `k` = 0.

<Quiz id="q3" />

## What the two problems share {#shared}

Both solutions change only `next` fields. The odd and even problem keeps two growing chains and lets each tail skip over the node held by the other, with one saved head for the final join. The rotation problem reduces `k`, closes the chain into a ring and opens it at the right node. In both, the brute force copies values or repeats a walk, and the better version touches each node a small number of times.

As practice, group the nodes by three positions (1, 4, 7 first, then 2, 5, 8, then 3, 6, 9). Rotate to the left by `k` with the same ring trick. Test each version against its brute force on random chains of length 0 to 40.

<Quiz id="q4" />
