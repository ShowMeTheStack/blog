---
title: "Linked Lists 2: Finding the Middle Node, Detecting a Cycle and More"
slug: "linked-lists-problems-2"
date: "2026-12-24"
updated: "2026-12-24"
description: "Three linked list problems solved with two pointers: the centre node of a chain, detecting a loop, and checking whether the values read the same from both ends in constant space."
tags: [data-structures, algorithms, interview-problems, linked-lists, c]
series: "Data Structures and Algorithms"
series_order: 46
teaches: [lc876-middle-of-the-linked-list, lc141-linked-list-cycle, lc234-palindrome-linked-list]
mentions: [linked-sparse-representation, multivariate-polynomial-node]
prerequisites: [sparse-matrices-and-polynomials, linked-lists-problems-1]
merged_from: []
---

The chapter on [linked list techniques](/dsa-linked-lists) introduced two tools for singly linked chains. The first is a pair of pointers that start together and move at different speeds, a slow one and a fast one, which was used there to [find the middle](/dsa-linked-lists#middle) and to [detect a cycle](/dsa-linked-lists#floyd). The second is the in-place [reversal](/dsa-linked-lists#reverse) of a chain, which the [previous practice chapter](/linked-lists-problems-1) applied to a whole list. This chapter uses the pair of pointers on three problems: finding the centre node of a chain, deciding whether a chain loops back on itself, and deciding whether the values read the same from both ends. The third problem uses both tools together.

## Find the centre of a chain {#lc876}

Practise it on LeetCode: 876. Middle of the Linked List.

Given the first node of a singly linked chain with at least one node, return the node in the middle. When the chain has an even number of nodes there are two middle nodes, and the problem asks for the second one. The length is not given.

Our examples are the chain 5, 3, 8, 1, 9, 6 with 6 nodes and the chain 5, 3, 8, 1, 9 with 5 nodes. Positions are counted from 0. The first chain has its centre at position 3, which holds the value 1. The second has its centre at position 2, which holds the value 8.

### Brute force {#lc876-brute}

The direct method has two passes. The first pass walks the whole chain and counts the nodes, which gives $n$. The second pass starts again at the head and moves $\lfloor n/2 \rfloor$ steps forward. On the 6-node chain this is 6 moves to count and 3 moves to walk, 9 pointer moves in total. In general the cost is $n + n/2 = 1.5n$ moves, so the running time is linear and the extra space is constant. The method is correct. Its only drawback is that it reads the chain twice, which matters when the chain arrives as a stream or when each step is expensive.

<details><summary>Brute force program</summary>

```c title="centre_node_brute.c"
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

/* brute force: pass 1 counts the nodes, pass 2 walks
   n / 2 steps from the head */
struct node *centre_node(struct node *head)
{
    struct node *p = head;
    int n = 0, i;
    for (; p != NULL; p = p->next)
        n++;
    p = head;
    for (i = 0; i < n / 2; i++)
        p = p->next;
    return p;
}

int main(void)
{
    int v6[] = {5, 3, 8, 1, 9, 6}, v5[] = {5, 3, 8, 1, 9};
    struct node *a = build(v6, 6), *b = build(v5, 5);
    print_list("chain:", a);
    printf("centre: %d\n", centre_node(a)->data);
    print_list("chain:", b);
    printf("centre: %d\n", centre_node(b)->data);
    free_list(a);
    free_list(b);
    return 0;
}
```

```text output-of="centre_node_brute.c"
chain: 5 3 8 1 9 6
centre: 1
chain: 5 3 8 1 9
centre: 8
```

</details>

### The key observation {#lc876-idea}

Let a slow pointer move one node per step and a fast pointer move two nodes per step, both starting at the first node. After $t$ steps the slow pointer is at position $t$ and the fast pointer is at position $2t$. The fast pointer reaches the end of the chain when $2t$ is about $n$, and at that moment the slow pointer has covered about half of the chain, so it stands at the middle. The chain length never has to be known.

The exact stopping rule decides which middle node is returned. The loop continues while `fast` is not NULL and `fast->next` is not NULL, which means that the fast pointer can still make a full double step. For $n = 6$ the loop stops after 3 steps because `fast` has fallen off the end, and for $n = 5$ it stops after 2 steps because `fast` stands on the last node. In both cases the number of steps is $\lfloor n/2 \rfloor$, so the slow pointer ends at position $\lfloor n/2 \rfloor$. For an odd length this is the true middle, and for an even length it is the second of the two middle nodes, as the problem requires.

### The solution in C {#lc876-code}

The function is short, and the order of the two tests in the loop condition carries the correctness. The test `fast != NULL` comes first so that `fast->next` is never read through a NULL pointer. The test `fast->next != NULL` comes second so that `fast->next->next` is never read through a NULL pointer. Inside the loop, `slow` moves one node and `fast` moves two. When the loop ends, `slow` is the answer. The complete program below builds both example chains, prints them and prints the centre of each.

```c id="lc876-core"
/* the middle node; the second one when the length is even */
struct node *centre_node(struct node *head)
{
    struct node *slow = head, *fast = head;
    while (fast != NULL && fast->next != NULL) {
        slow = slow->next;           /* 1 step */
        fast = fast->next->next;     /* 2 steps */
    }
    return slow;
}
```

<details><summary>Full program</summary>

```c title="centre_node.c"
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

/* the middle node; the second one when the length is even */
struct node *centre_node(struct node *head)
{
    struct node *slow = head, *fast = head;
    while (fast != NULL && fast->next != NULL) {
        slow = slow->next;           /* 1 step */
        fast = fast->next->next;     /* 2 steps */
    }
    return slow;
}

int main(void)
{
    int v6[] = {5, 3, 8, 1, 9, 6}, v5[] = {5, 3, 8, 1, 9};
    struct node *a = build(v6, 6), *b = build(v5, 5);
    print_list("chain:", a);
    printf("centre: %d\n", centre_node(a)->data);
    print_list("chain:", b);
    printf("centre: %d\n", centre_node(b)->data);
    free_list(a);
    free_list(b);
    return 0;
}
```

</details>

```text id="lc876-out" output-of="centre_node.c"
chain: 5 3 8 1 9 6
centre: 1
chain: 5 3 8 1 9
centre: 8
```

<SeeLink src="verify/see/centre_node.c" output="lc876-out" label="Step through this in See" />

### Trace on our example {#lc876-trace}

The trace shows the positions of both pointers after every step. On the 6-node chain both pointers start at the value 5, position 0. Step 1 moves `slow` to the value 3 at position 1 and `fast` to the value 8 at position 2. Step 2 moves `slow` to 8 at position 2 and `fast` to 9 at position 4. Step 3 moves `slow` to 1 at position 3, and `fast` makes its double step from position 4 over the last node and lands past the end, at position 6, where it is NULL. The loop stops, and `slow` points to the value 1, which is the answer.

On the 5-node chain the first two steps are the same. After step 2 the pointer `fast` stands on the value 9 at position 4, which is the last node. Its `next` is NULL, so the loop condition fails and `slow`, standing on the value 8 at position 2, is returned.

<details><summary>Trace of the run</summary>

```text id="lc876-trace" output-of="centre_node_trace.c"
chain: 5 3 8 1 9 6
start: slow=5 (position 0) fast=5 (position 0)
step 1: slow=3 (position 1) fast=8 (position 2)
step 2: slow=8 (position 2) fast=9 (position 4)
step 3: slow=1 (position 3) fast=NULL (position 6, past the end)
stop: fast is NULL
centre: 1
chain: 5 3 8 1 9
start: slow=5 (position 0) fast=5 (position 0)
step 1: slow=3 (position 1) fast=8 (position 2)
step 2: slow=8 (position 2) fast=9 (position 4)
stop: fast is on the last node
centre: 8
```

</details>

### Cost and edge cases {#lc876-cost}

**Time.** The fast pointer advances two positions per step and the loop stops after $\lfloor n/2 \rfloor$ steps, so the loop runs a number of times proportional to $n$. Counting every pointer move gives $\lfloor n/2 \rfloor$ moves of `slow` and about $n$ moves of `fast`, which is $1.5n$ moves, exactly the number of moves the two-pass method makes. For a chain of 1000 nodes both methods make 1500 moves. The gain is that the chain is read in a single pass and that no count has to be computed first. **Space.** Two pointers, so constant.

**Edge cases.**

- An empty chain: `fast` is NULL at once, the loop does not run and the function returns NULL. The problem promises at least one node, so the caller must not pass an empty chain and then use the result.
- One node: the loop does not run and the node itself is returned.
- Two nodes: one step is made, and the second node is returned, in agreement with the rule for even lengths.
- The values play no role. Only positions matter, so equal or negative values need no special treatment.
- If the first of the two middle nodes is wanted, as when a chain has to be cut into two halves, start `fast` at `head->next`, or stop the loop one step earlier. The palindrome problem below uses the second form.

> [!NOTE] Interview corner
> **What to say aloud.** "I do not know the length, so I use a slow and a fast pointer. Fast moves two nodes for every one node of slow, so when fast reaches the end, slow is at the middle. For an even length this gives the second middle. It is one pass with constant extra space."
>
> **Usual follow-ups.** How to get the first middle instead of the second; how to split a chain into two halves, which means cutting after the first middle; and the same pair of pointers on a cycle, which is the next problem.
>
> **Classic mistakes.** Testing `fast->next` before `fast`, which crashes on a chain of even length; testing only `fast != NULL`, which makes `fast->next->next` crash on a chain of odd length; and counting the nodes first while calling the solution one pass.

<Quiz id="q1" />

## Does the chain loop back? {#lc141}

Practise it on LeetCode: 141. Linked List Cycle.

A chain of nodes is given by its first node. Each node holds a value and a pointer `next`. In a healthy chain the last node's `next` is NULL. In a damaged chain the last node points back to an earlier node, so following `next` pointers never ends. The task is to return 1 when the chain is damaged and 0 when it is healthy, without changing the chain and with a constant number of extra pointers.

Our example has six nodes with values 4, 8, 15, 16, 23 and 42, at positions 0 to 5. The node holding 42 links back to the node holding 15, at position 2, so the answer is 1. When the link is replaced by NULL the answer is 0.

### Brute force {#lc141-brute}

The direct method remembers every node it has met. For each new node it compares the address with all remembered addresses. Meeting an address a second time means the chain loops, and reaching NULL means it does not. The $k$-th node is compared with the $k - 1$ nodes before it, so in the worst case there are $1 + 2 + \dots + (n - 1) = n(n-1)/2$ comparisons. For our 6 nodes that is 15 comparisons, and for 10000 nodes it is about 50 million. The time is quadratic and the space is linear, because the addresses are stored. A faster lookup structure for the seen addresses lowers the time to linear, but the memory still grows with $n$.

<details><summary>Brute force program</summary>

```c title="loop_check_brute.c"
#include <stdio.h>

struct node {
    int val;
    struct node *next;
};

#define MAXN 1000    /* at most 1000 nodes */

/* Remembers every node seen so far; meeting one
   twice means the chain loops. */
int has_loop_brute(const struct node *head)
{
    const struct node *seen[MAXN];
    const struct node *p;
    int count = 0, i;

    for (p = head; p != NULL; p = p->next) {
        for (i = 0; i < count; i++)
            if (seen[i] == p)
                return 1;
        seen[count++] = p;
    }
    return 0;
}

static struct node pool[6] = {
    {4, &pool[1]}, {8, &pool[2]}, {15, &pool[3]},
    {16, &pool[4]}, {23, &pool[5]}, {42, &pool[2]}
};

int main(void)
{
    int r = has_loop_brute(&pool[0]);

    printf("last node links back to 15: %s\n", r ? "loop" : "no loop");
    pool[5].next = NULL;
    r = has_loop_brute(&pool[0]);
    printf("last node links to nothing: %s\n", r ? "loop" : "no loop");
    return 0;
}
```

```text output-of="loop_check_brute.c"
last node links back to 15: loop
last node links to nothing: no loop
```

</details>

### The key observation {#lc141-idea}

Think of two runners on a track. If the track has an end, the faster runner reaches it first, and the answer is that there is no loop. If the track is a circle, both runners eventually run inside the circle, and the faster one keeps gaining on the slower one.

Here is the argument precisely. Let `slow` move one node and `fast` move two nodes in each round. Suppose both are inside a loop of $L$ nodes, and let $d$ be the number of steps `fast` still has to make to land on the node where `slow` stands. In one round `fast` advances 2 and `slow` advances 1, so $d$ decreases by exactly 1. The value $d$ goes through $\dots, 2, 1, 0$ and cannot jump over 0, so the pointers must land on the same node. Because the loop is a circle, $d$ is always between 0 and $L - 1$ once both pointers are inside it, so the meeting comes within $L - 1$ rounds. A speed of 2 against 1 is what makes the gap shrink by one step at a time.

Two details matter. The comparison is between pointers, which are node addresses, because two different nodes can hold the same value. And the comparison happens after the move, because both pointers start on the same node.

### The solution in C {#lc141-code}

The function keeps `slow` and `fast` at the head. As long as `fast` and `fast->next` exist, it moves `slow` one node and `fast` two nodes, and then tests `slow == fast`. If the loop ends because `fast` or `fast->next` is NULL, the chain has an end and the function returns 0. The example chain is declared as a static array of nodes whose `next` fields point to other elements of the array, which lets the example create a loop without allocating memory.

```c id="lc141-core"
struct node {
    int val;
    struct node *next;
};

/* 1 if walking next pointers from head never
   reaches NULL (the chain loops), else 0. */
int has_loop(const struct node *head)
{
    const struct node *slow = head, *fast = head;

    while (fast != NULL && fast->next != NULL) {
        slow = slow->next;
        fast = fast->next->next;
        if (slow == fast)
            return 1;
    }
    return 0;
}

static struct node pool[6] = {
    {4, &pool[1]}, {8, &pool[2]}, {15, &pool[3]},
    {16, &pool[4]}, {23, &pool[5]}, {42, &pool[2]}
};
```

<details><summary>Full program</summary>

```c title="loop_check.c"
#include <stdio.h>

struct node {
    int val;
    struct node *next;
};

/* 1 if walking next pointers from head never
   reaches NULL (the chain loops), else 0. */
int has_loop(const struct node *head)
{
    const struct node *slow = head, *fast = head;

    while (fast != NULL && fast->next != NULL) {
        slow = slow->next;
        fast = fast->next->next;
        if (slow == fast)
            return 1;
    }
    return 0;
}

static struct node pool[6] = {
    {4, &pool[1]}, {8, &pool[2]}, {15, &pool[3]},
    {16, &pool[4]}, {23, &pool[5]}, {42, &pool[2]}
};

int main(void)
{
    int r = has_loop(&pool[0]);

    printf("last node links back to 15: %s\n", r ? "loop" : "no loop");
    pool[5].next = NULL;
    r = has_loop(&pool[0]);
    printf("last node links to nothing: %s\n", r ? "loop" : "no loop");
    return 0;
}
```

</details>

```text id="lc141-out" output-of="loop_check.c"
last node links back to 15: loop
last node links to nothing: no loop
```

<SeeLink src="verify/see/loop_check.c" output="lc141-out" label="Step through this in See" />

### Trace on our example {#lc141-trace}

The trace lists the nodes by position. Both pointers start at position 0, the value 4. In step 1, `slow` moves to position 1 (the value 8) and `fast` to position 2 (the value 15). They differ. In step 2, `slow` is at position 2 and `fast` at position 4 (the value 23). In step 3, `slow` is at position 3 (the value 16), and `fast` has moved from 23 over 42 and back to 15, position 2. They still differ. In step 4, `slow` reaches position 4, the value 23, and `fast` moves from 15 to 16 and then to 23, so both stand on position 4 and the function returns 1.

Check this against the argument. After step 2, `slow` has just entered the loop at the node holding 15, and `fast` is at 23, so $d = 2$. After step 3, $d = 1$, and after step 4, $d = 0$.

Without the link back, the first two steps are the same. In step 3, `slow` moves to position 3 and `fast` makes its double step from position 4, over the last node, to NULL. The loop condition then fails and the function returns 0.

<details><summary>Trace of the run</summary>

```text id="lc141-trace" output-of="trace_loop_check.c"
start:
  slow = node 0 (value 4)  fast = node 0 (value 4)
step 1:  slow = node 1 (value 8)  fast = node 2 (value 15)  slow == fast: no
step 2:  slow = node 2 (value 15)  fast = node 4 (value 23)  slow == fast: no
step 3:  slow = node 3 (value 16)  fast = node 2 (value 15)  slow == fast: no
step 4:  slow = node 4 (value 23)  fast = node 4 (value 23)  slow == fast: yes
result: 1
without the link back:
start:
  slow = node 0 (value 4)  fast = node 0 (value 4)
step 1:  slow = node 1 (value 8)  fast = node 2 (value 15)  slow == fast: no
step 2:  slow = node 2 (value 15)  fast = node 4 (value 23)  slow == fast: no
step 3:  slow = node 3 (value 16)  fast = NULL  slow == fast: no
result: 0
```

</details>

### Cost and edge cases {#lc141-cost}

**Time.** If the chain has no loop, `fast` reaches NULL after about $n/2$ rounds. If it has a loop, let $m$ be the number of nodes before the loop and $L$ the number of nodes in it, so that $n = m + L$. After $m$ rounds `slow` stands at the loop entrance, and the gap $d$ is below $L$. It shrinks by 1 per round, so the pointers meet within $L - 1$ more rounds, fewer than $n$ rounds in total. Every round does constant work, so the time is linear. In our example $m = 2$ and $L = 4$, and the pointers meet in round 4. **Space.** Two pointers, so constant.

**Edge cases.**

- An empty chain has no loop. `fast` is NULL at once and the answer is 0.
- One node whose `next` is NULL gives 0. One node that points to itself gives 1, because after the first round both pointers are on that node.
- Two nodes whose last node links back to the first, or to itself, give 1.
- A loop through the whole chain, where the last node links to the first, is found just like any other loop, with $m = 0$.
- Many nodes can hold equal values. Comparing values instead of addresses would report loops that do not exist.

> [!NOTE] Interview corner
> **What to say aloud.** "Remembering every node costs memory proportional to the length, so I use a slow and a fast pointer. If fast reaches NULL there is no loop. Inside a loop the gap between them shrinks by one per round, so they must meet. It runs in linear time with constant extra space."
>
> **Usual follow-ups.** Where the loop starts; how long the loop is, which you get by walking one pointer around the loop after the meeting and counting; and why the fast pointer moves exactly 2 steps, namely that a relative speed of 1 cannot skip over the slow pointer. The [cycle start](/dsa-linked-lists#cycle-start) section of the techniques chapter shows where the loop begins.
>
> **Classic mistakes.** Reading `fast->next->next` without checking `fast->next` first; comparing values instead of addresses; and testing `slow == fast` before the first move, when it is always true.

<Quiz id="q2" />

<Quiz id="q3" />

## Reads the same from both ends {#lc234}

Practise it on LeetCode: 234. Palindrome Linked List.

A chain holds one number per node. Return 1 when the numbers read the same from the first node to the last and from the last node to the first, and 0 otherwise. The chain has to be left exactly as it was found, and the extra space should be constant.

Our example is the chain 3, 8, 6, 8, 3, which reads the same in both directions, so the answer is 1. After the fourth value is changed to 7 the chain is 3, 8, 6, 7, 3, and the answer is 0 because the second value 8 differs from the fourth value 7.

### Brute force {#lc234-brute}

A singly linked chain can only be walked forward, so the two ends cannot walk towards each other directly. The direct method copies the values into an array and compares `a[i]` with `a[n-1-i]` for the first $n/2$ positions. This takes one pass to copy and $n/2$ comparisons, so the time is linear. The array needs $n$ integers, so the space is also linear: a chain of 100000 nodes needs 100000 extra integers. The interviewer usually asks for constant extra space.

<details><summary>Brute force program</summary>

```c title="mirror_list_brute.c"
#include <stdio.h>

struct node {
    int val;
    struct node *next;
};

#define MAXN 1000    /* at most 1000 nodes */

/* Copies the values into an array, then compares
   the two ends walking towards each other. */
int is_mirror_brute(const struct node *head)
{
    int a[MAXN];
    int n = 0, i;
    const struct node *p;

    for (p = head; p != NULL; p = p->next)
        a[n++] = p->val;
    for (i = 0; i < n / 2; i++)
        if (a[i] != a[n - 1 - i])
            return 0;
    return 1;
}

static struct node pool[5] = {
    {3, &pool[1]}, {8, &pool[2]}, {6, &pool[3]},
    {8, &pool[4]}, {3, NULL}
};

int main(void)
{
    int r = is_mirror_brute(pool);

    printf("-> %s\n", r ? "mirror" : "not a mirror");
    pool[3].val = 7;
    r = is_mirror_brute(pool);
    printf("-> %s\n", r ? "mirror" : "not a mirror");
    return 0;
}
```

```text output-of="mirror_list_brute.c"
-> mirror
-> not a mirror
```

</details>

### The key observation {#lc234-idea}

Only the second half of the chain has to be read backwards. The chain can be prepared in three steps, all with tools that are already available.

1. Find the end of the first half with the slow and fast pointers. The loop runs while `fast->next` and `fast->next->next` both exist. This stops `slow` on the last node of the first half. For an odd length that is the exact middle, and for an even length it is the left one of the two middle nodes. This differs from the first problem, where `slow` ended on the second middle.
2. Reverse the part of the chain after `slow`, in place, with the reversal from the previous chapter.
3. Walk one pointer `p` from the head and another pointer `q` from the start of the reversed half, comparing values, until `q` reaches NULL. If every pair was equal, the chain is a mirror. For an odd length the middle node is never compared, which is correct, because it is its own partner.

At the end the reversed half has to be reversed again and attached back, so the caller finds the chain unchanged. The caller may still use the chain, so the function must not leave it half reversed.

### The solution in C {#lc234-code}

The solution has two functions. The helper `reverse` is the usual three-pointer reversal: it saves `head->next`, points `head->next` to `prev`, moves `prev` to `head` and moves `head` to the saved node, and it returns the new first node.

```c id="lc234-core"
static struct node *reverse(struct node *head)
{
    struct node *prev = NULL;

    while (head != NULL) {
        struct node *next = head->next;
        head->next = prev;
        prev = head;
        head = next;
    }
    return prev;
}
```

The function `is_mirror` first returns 1 for an empty chain, since `head->next` would be read through NULL otherwise. It then finds `slow` as described, reverses the chain after `slow` into `half`, runs the comparison loop, and records the answer in `same`, which is true exactly when `q` reached NULL. Finally it reverses `half` again and stores the result in `slow->next`.

```c id="lc234-core2"
/* 1 if the values read the same from both ends.
   The list is left exactly as it was found. */
int is_mirror(struct node *head)
{
    struct node *slow = head, *fast = head;
    struct node *half, *p, *q;
    int same;

    if (head == NULL)
        return 1;
    while (fast->next != NULL &&
           fast->next->next != NULL) {
        slow = slow->next;
        fast = fast->next->next;
    }
    half = reverse(slow->next);
    p = head;
    q = half;
    while (q != NULL && p->val == q->val) {
        p = p->next;
        q = q->next;
    }
    same = (q == NULL);
    slow->next = reverse(half);
    return same;
}
```

<details><summary>Full program</summary>

```c title="mirror_list.c"
#include <stdio.h>

struct node {
    int val;
    struct node *next;
};

static struct node *reverse(struct node *head)
{
    struct node *prev = NULL;

    while (head != NULL) {
        struct node *next = head->next;
        head->next = prev;
        prev = head;
        head = next;
    }
    return prev;
}

/* 1 if the values read the same from both ends.
   The list is left exactly as it was found. */
int is_mirror(struct node *head)
{
    struct node *slow = head, *fast = head;
    struct node *half, *p, *q;
    int same;

    if (head == NULL)
        return 1;
    while (fast->next != NULL &&
           fast->next->next != NULL) {
        slow = slow->next;
        fast = fast->next->next;
    }
    half = reverse(slow->next);
    p = head;
    q = half;
    while (q != NULL && p->val == q->val) {
        p = p->next;
        q = q->next;
    }
    same = (q == NULL);
    slow->next = reverse(half);
    return same;
}

static void show(const struct node *p)
{
    for (; p != NULL; p = p->next)
        printf("%d ", p->val);
}

static struct node pool[5] = {
    {3, &pool[1]}, {8, &pool[2]}, {6, &pool[3]},
    {8, &pool[4]}, {3, NULL}
};

int main(void)
{
    int r;

    show(pool);
    r = is_mirror(pool);
    printf("-> %s\n", r ? "mirror" : "not a mirror");
    pool[3].val = 7;
    show(pool);
    r = is_mirror(pool);
    printf("-> %s\n", r ? "mirror" : "not a mirror");
    show(pool);
    printf("(list unchanged)\n");
    return 0;
}
```

</details>

```text id="lc234-out" output-of="mirror_list.c"
3 8 6 8 3 -> mirror
3 8 6 7 3 -> not a mirror
3 8 6 7 3 (list unchanged)
```

<SeeLink src="verify/see/mirror_list.c" output="lc234-out" label="Step through this in See" />

### Trace on our example {#lc234-trace}

The trace of the chain 3, 8, 6, 8, 3 names the nodes n0 to n4 from the left. The search for the middle moves `slow` from n0 to n1 to n2, while `fast` moves from n0 to n2 to n4. Now `fast->next` is NULL, so the loop ends with `slow` on n2, the node holding 6.

The reversal of the part after n2 handles the two nodes n3 and n4. In the first round n3 is cut off, so its `next` becomes NULL. In the second round n4 is pointed to n3. The links then read n2 to n3, n3 to NULL and n4 to n3, so the node n3 is reachable from both n2 and n4 for the moment. The reversed half starts at n4. The comparison finds p at n0 and q at n4, both holding 3, and then p at n1 and q at n3, both holding 8. After that `q` is NULL, so the answer is 1.

To restore the chain, the half starting at n4 is reversed once more, which gives n3 to n4 and n4 to NULL, and n2 is linked to n3 again. The printed links are again n0 to n1 to n2 to n3 to n4.

For the chain 3, 8, 6, 7, 3 the first three phases are identical. The comparison finds 3 and 3 equal and then 8 against 7, which differ, so the answer is 0. The restoring step still runs before the function returns.

<details><summary>Trace of the run</summary>

```text id="lc234-trace" output-of="trace_mirror_list.c"
== list 3 8 6 8 3
find the middle:
 start: slow=n0(3) fast=n0(3)
 move: slow=n1(8) fast=n2(6)
 move: slow=n2(6) fast=n4(3)
reverse the second half (slow->next):
 reverse: prev=n3(8) head=n4(3)
  links: n0->n1 n1->n2 n2->n3 n3->NULL n4->NULL
 reverse: prev=n4(3) head=NULL
  links: n0->n1 n1->n2 n2->n3 n3->NULL n4->n3
second half now starts at: half=n4(3)
compare:
 equal: p=n0(3) q=n4(3)
 equal: p=n1(8) q=n3(8)
put the second half back:
 reverse: prev=n4(3) head=n3(8)
  links: n0->n1 n1->n2 n2->n3 n3->NULL n4->NULL
 reverse: prev=n3(8) head=NULL
  links: n0->n1 n1->n2 n2->n3 n3->n4 n4->NULL
  links: n0->n1 n1->n2 n2->n3 n3->n4 n4->NULL
result: 1
== list 3 8 6 7 3
find the middle:
 start: slow=n0(3) fast=n0(3)
 move: slow=n1(8) fast=n2(6)
 move: slow=n2(6) fast=n4(3)
reverse the second half (slow->next):
 reverse: prev=n3(7) head=n4(3)
  links: n0->n1 n1->n2 n2->n3 n3->NULL n4->NULL
 reverse: prev=n4(3) head=NULL
  links: n0->n1 n1->n2 n2->n3 n3->NULL n4->n3
second half now starts at: half=n4(3)
compare:
 equal: p=n0(3) q=n4(3)
 differ: p=n1(8) q=n3(7)
put the second half back:
 reverse: prev=n4(3) head=n3(7)
  links: n0->n1 n1->n2 n2->n3 n3->NULL n4->NULL
 reverse: prev=n3(7) head=NULL
  links: n0->n1 n1->n2 n2->n3 n3->n4 n4->NULL
  links: n0->n1 n1->n2 n2->n3 n3->n4 n4->NULL
result: 0
```

</details>

### Cost and edge cases {#lc234-cost}

**Time.** Finding the middle takes about $n/2$ rounds, the first reversal makes about $n/2$ steps, the comparison makes at most $n/2$ steps and the second reversal makes about $n/2$ steps again. The total is about $2n$ pointer moves, which is linear. **Space.** A few pointers, so constant, in contrast to the array of the brute force method. The brute force method has the same linear time.

**Edge cases.**

- An empty chain returns 1 through the explicit test at the top of the function.
- One node returns 1: the second half is empty, so `q` is NULL at once.
- Two different values, 1 and 2, return 0. Two equal values, 7 and 7, return 1.
- An even palindrome such as 1, 2, 2, 1 works because `slow` stops on the left middle, position 1.
- A chain of all equal values, such as 9, 9, 9, 9, 9, returns 1.
- The ends are equal but the inside differs, as in 1, 2, 3, 1: the comparison of the first pair succeeds, and the second pair 2 and 3 fails, so the answer is 0.

> [!NOTE] Interview corner
> **What to say aloud.** "Copying into an array costs linear extra space. For constant space I find the middle with slow and fast pointers, reverse the second half in place, compare it with the first half, and reverse it back so the caller's chain is unchanged."
>
> **Usual follow-ups.** How to avoid changing the chain even temporarily, which is possible with recursion at the price of linear stack space; why the chain must be restored, because other code may still hold it; and what changes for a doubly linked list, where two pointers can start at the two ends and no reversal is needed.
>
> **Classic mistakes.** Stopping `slow` on the second middle for an even length, so that 1, 2, 3, 1 is wrongly accepted; forgetting the empty chain, which crashes when `head->next` is read; and leaving the second half reversed.

<Quiz id="q4" />

## Choosing the right pointers {#pointers}

All three problems move two pointers over a chain, and each solution reads the end of the walk differently. In the centre problem the end of the fast pointer tells where the slow pointer stands. In the loop problem the fast pointer either reaches NULL or meets the slow one. In the mirror problem the slow pointer marks a split point, and a reversal turns the second half around so that one more pair of pointers can compare the halves. In every case the time is linear and the extra space is constant, and the safe order of the tests in the loop condition decides whether the code survives short chains.

As a last exercise, change the solution of the first problem so that it returns the first of the two middle nodes. Run it on the chains 5, 3, 8, 1, 9, 6 and 1, 2 and check that the answers are 8 and 1, which differ from the second middles only on the even-length chain.

<Quiz id="q5" />
