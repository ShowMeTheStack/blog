---
title: "Linked Lists 3: Finding Where Two Lists Meet, Removing All Nodes with a Value and More"
slug: "linked-lists-problems-3"
date: "2026-12-24"
updated: "2026-12-24"
description: "Three linked-list problems solved in one pass with constant extra space: the first node two chains share, deleting every node that holds a value, and reading a chain of bits as a binary number. Each comes with its brute force, a trace and the interview points."
tags: [data-structures, algorithms, interview-problems, linked-lists, c]
series: "Data Structures and Algorithms"
series_order: 47
teaches: [lc160-intersection-of-two-linked-lists, lc203-remove-linked-list-elements, lc1290-convert-binary-number-in-a-linked-list-to-integer]
mentions: [linked-sparse-representation]
prerequisites: [sparse-matrices-and-polynomials, linked-lists-problems-2]
merged_from: []
---

Most linked-list problems come down to three moves from the [chapter on list techniques](/dsa-linked-lists): turn the arrows around, run two pointers, or put a dummy node in front of the head. The habit that goes with them is to draw the chain first and then write down every pointer assignment in the order it happens. This chapter uses two pointers and the dummy node again, and adds a plain walk that does arithmetic along the way. The earlier places where the same moves appear are [reversing a list](/dsa-linked-lists#reverse) and [merging with a dummy head](/dsa-linked-lists#merge).

The three problems are finding the first node that two chains share, deleting every node that holds a given value, and reading a chain of bits as a binary number. Each problem follows the same routine: a brute force, the observation that improves it, the C code, a trace on a small example, the cost, and the edge cases that break careless code.

## Where do two chains meet? {#lc160}

Practise it on LeetCode: 160. Intersection of Two Linked Lists.

Two chains are given by their first nodes. From some node on they may use the same nodes, meaning the same addresses in memory and not merely equal values. A node has only one `next`, so once two chains share a node they share everything after it, and the picture is the letter Y. The task is to return the first shared node, or `NULL` when the chains never meet. The chains must not be changed, and only a constant amount of extra memory is allowed.

Our example has chain a with the nodes 3, 6, 9, followed by the shared nodes 20 and 25. Chain b has the single node holding 15 followed by the same nodes 20 and 25. The answer is the node holding 20. In a second run we cut chain a after the node holding 9, so the chains no longer meet and the answer is `NULL`.

The [theory chapter](/dsa-linked-lists#intersection) shows the same problem with a different example and a different second method. Here the focus is on why the pointer-switching loop is correct.

### Brute force {#lc160-brute}

Compare every node of a with every node of b by address, and return the first match. For chains of m and n nodes that is up to $m \times n$ comparisons. Our chains have 5 and 3 nodes, so the worst case is 15 comparisons, which is nothing. For two chains of 10000 nodes each it is 100 million comparisons. The extra space is constant.

Two cheaper methods are common. Storing the addresses of chain a in a hash set gives $O(m + n)$ time, but it needs $O(m)$ memory, which the problem does not allow. Counting both lengths, skipping the extra nodes at the front of the longer chain and then walking both chains together also gives $O(m + n)$ time with constant space, at the price of an extra pass. The solution below needs neither the counts nor the set.

<details><summary>Brute force program</summary>

```c title="chain_meet_brute.c"
#include <stdio.h>

struct node {
    int val;
    struct node *next;
};

/* Tries every node of a against every node
   of b. */
struct node *chain_meet_brute(struct node *a,
                              struct node *b)
{
    struct node *p, *q;

    for (p = a; p != NULL; p = p->next)
        for (q = b; q != NULL; q = q->next)
            if (p == q)
                return p;
    return NULL;
}

static struct node pool[6] = {
    {3, &pool[1]}, {6, &pool[2]}, {9, &pool[4]},
    {15, &pool[4]}, {20, &pool[5]}, {25, NULL}
};

static void report(const struct node *m)
{
    if (m != NULL)
        printf("meet at node %d, value %d\n", (int)(m - pool), m->val);
    else
        printf("no meeting node\n");
}

int main(void)
{
    struct node *m = chain_meet_brute(&pool[0], &pool[3]);

    report(m);
    pool[2].next = NULL;
    m = chain_meet_brute(&pool[0], &pool[3]);
    report(m);
    return 0;
}
```

```text output-of="chain_meet_brute.c"
meet at node 4, value 20
no meeting node
```

</details>

### The key observation {#lc160-idea}

The difficulty is that the chains may have different lengths, so two pointers started together arrive at the shared part at different times. The fix is to make both pointers walk the same total distance.

Write x for the nodes only in a, y for the nodes only in b and c for the shared nodes. Pointer p walks chain a and, when it falls off the end, continues from the head of b. Pointer q walks chain b and then continues from the head of a. Pointer p reaches the first shared node of b after it has walked x nodes, c nodes and one hop over `NULL` in a, followed by y nodes of b. Pointer q reaches the first shared node of a after y nodes, c nodes and the same hop in b, followed by x nodes of a. Both totals are $x + c + 1 + y$, so the two pointers arrive on the first shared node on the same move, whatever the individual lengths are.

In our example x is 3, y is 1, c is 2 and the hop is 1, so the pointers meet after 7 moves. When the chains share nothing, c is 0 and each pointer walks both chains completely. They reach `NULL` together after $m + n + 1$ moves, and since `NULL == NULL` the same loop ends and returns `NULL` with no special case.

### The solution in C {#lc160-code}

The loop moves each pointer one node at a time and runs while the two pointers differ. A pointer that is `NULL` has just fallen off the end of its chain, so it jumps to the head of the other chain. The switch happens at `NULL` and not at the last node, because the hop over `NULL` is what makes the two walks equal in length in the no-meeting case. The function returns `p`, which is the shared node or `NULL`.

The listing shows the helper that prints the answer. The full program holds the function and our example: the nodes sit in a small array, the first run uses the shared tail, and the second run cuts chain a after the node holding 9.

```c id="lc160-core"
static void report(const struct node *m)
{
    if (m != NULL)
        printf("meet at node %d, value %d\n", (int)(m - pool), m->val);
    else
        printf("no meeting node\n");
}
```

<details><summary>Full program</summary>

```c title="chain_meet.c"
#include <stdio.h>

struct node {
    int val;
    struct node *next;
};

/* The first node both chains share, or NULL.
   Each pointer walks its own chain, then the
   other one. */
struct node *chain_meet(struct node *a,
                        struct node *b)
{
    struct node *p = a, *q = b;

    while (p != q) {
        p = (p != NULL) ? p->next : b;
        q = (q != NULL) ? q->next : a;
    }
    return p;
}

static struct node pool[6] = {
    {3, &pool[1]}, {6, &pool[2]}, {9, &pool[4]},
    {15, &pool[4]}, {20, &pool[5]}, {25, NULL}
};

static void report(const struct node *m)
{
    if (m != NULL)
        printf("meet at node %d, value %d\n", (int)(m - pool), m->val);
    else
        printf("no meeting node\n");
}

int main(void)
{
    struct node *m = chain_meet(&pool[0], &pool[3]);

    report(m);
    pool[2].next = NULL;
    m = chain_meet(&pool[0], &pool[3]);
    report(m);
    return 0;
}
```

</details>

```text id="lc160-out" output-of="chain_meet.c"
meet at node 4, value 20
no meeting node
```

<SeeLink src="verify/see/chain_meet.c" output="lc160-out" label="Step through this in See" />

### Trace on our example {#lc160-trace}

Pointer p starts on the head of a, which holds 3, and q starts on the head of b, which holds 15. After step 1, p is on 6 and q is already on the shared node holding 20, but p is not. After step 2, p is on 9 and q is on 25. In step 3, p moves onto the shared node holding 20 while q falls off the end of b and becomes `NULL`. The pointers differ, so the loop goes on.

In step 4, p moves to 25 and q, which was `NULL`, jumps to the head of a, the node holding 3. In step 5, p falls off the end of a and becomes `NULL`, while q moves to 6. In step 6, p jumps to the head of b, the node holding 15, and q moves to 9. In step 7, p moves to 20 and q moves from 9 to the node holding 20 of chain a. These are the same node, so the loop stops and returns it. That agrees with the count of 7 moves from the key observation.

The second run, with chain a cut after 9, ends sooner. Chain a now has 3 nodes and chain b has 3 nodes, 15, 20 and 25, so both pointers fall off the end in step 3. At that moment both are `NULL`, and the function returns `NULL`.

<details><summary>Trace of the run</summary>

```text id="lc160-trace" output-of="trace_chain_meet.c"
start:  p = node 0 (value 3)  q = node 3 (value 15)
step 1:  p = node 1 (value 6)  q = node 4 (value 20)
step 2:  p = node 2 (value 9)  q = node 5 (value 25)
step 3:  p = node 4 (value 20)  q = NULL
step 4:  p = node 5 (value 25)  q = node 0 (value 3)
step 5:  p = NULL  q = node 1 (value 6)
step 6:  p = node 3 (value 15)  q = node 2 (value 9)
step 7:  p = node 4 (value 20)  q = node 4 (value 20)
result: node 4
== no shared node
start:  p = node 0 (value 3)  q = node 3 (value 15)
step 1:  p = node 1 (value 6)  q = node 4 (value 20)
step 2:  p = node 2 (value 9)  q = node 5 (value 25)
step 3:  p = NULL  q = NULL
result: NULL
```

</details>

### Cost and edge cases {#lc160-cost}

Each pointer walks chain a once and chain b once, at most $m + n + 1$ moves in all, with one comparison per move. The time is $\Theta(m + n)$. Only the two pointers are stored, so the space is $\Theta(1)$. For our chains the loop runs 7 times where the brute force may need 15 comparisons, and the gap grows quickly with the length.

Edge cases that apply:

- Both chains empty: p and q are `NULL` from the start, the loop never runs and the result is `NULL`.
- One chain empty: the empty chain's pointer jumps to the other head at once, and the walks still have equal length, so the result is `NULL`.
- Chain b starts inside chain a, or both heads are the same node: the pointers are equal at the start or after a few moves, and the first shared node is the head of b (or of both).
- Chains of equal length that share a tail: the pointers meet before either has switched.
- Equal values in different nodes: the test compares addresses, so two separate chains 1 2 3 and 1 2 3 never meet.

> [!NOTE] Interview corner
> **Say aloud.** "The brute force compares every pair of nodes, which is m times n. A hash set of addresses gives linear time with linear memory. Instead, p walks a and then b, and q walks b and then a. Both cover the same total distance, so they stand on the first shared node together, or both reach `NULL` together."
>
> **Follow-ups.** How long is the shared part? Keep walking from the meeting node and count. What if a chain contains a loop? Detect it first with the [cycle check](/dsa-linked-lists#floyd), because the pointers would never reach `NULL`. Prove the loop: the sum of the two walks is the same for p and q.
>
> **Classic mistakes.** Comparing `val` instead of the node addresses. Switching at the last node instead of at `NULL`, so that with no shared node the loop never ends. Sending p to chain a again instead of chain b.

<Quiz id="q1" />

<Quiz id="q2" />

## Drop every node holding x {#lc203}

Practise it on LeetCode: 203. Remove Linked List Elements.

A chain is given by its first node, together with a value x. Remove every node whose value is x, free those nodes, and return the first node of what is left. The first node itself may go, several copies of x may sit side by side, and the whole chain may disappear, in which case the result is `NULL`. The other nodes keep their order and are the very same nodes and no copies are made.

Our example is the chain 6, 1, 6, 6, 3, 6 with x equal to 6. It becomes 1, 3: four nodes are freed, the head is one of them, two of them sit side by side, and the last node goes too.

### Brute force {#lc203-brute}

The obvious routine for deleting a key walks from the head to the first node holding x, using a `prev` pointer so that it can unlink the node, and frees it. When the node is the head, there is no `prev` and the head pointer itself changes. To remove every copy, the brute force starts again from the head after each removal and stops when a whole pass finds no copy.

Each pass is a walk from the head up to the next copy. In our example the five passes visit 1, 2, 2, 3 and 2 nodes, which is 10 visits. Worst case: 500 other nodes followed by 500 copies of x. Each of the 500 removals walks past the 500 other nodes and then the copy, which is 501 visits, and a final pass walks the 500 remaining nodes. That is $500 \times 501 + 500 = 251000$ visits for 1000 nodes, about $n^2 / 4$ in general, so the time is $\Theta(n^2)$ and the space is $\Theta(1)$.

<details><summary>Brute force program</summary>

```c title="drop_value_brute.c"
#include <stdio.h>
#include <stdlib.h>

struct node {
    int val;
    struct node *next;
};

/* a chain holding v[0], v[1], ..., v[n-1] */
static struct node *build(const int v[], int n)
{
    struct node *head = NULL, *p;
    int i;

    for (i = n - 1; i >= 0; i--) {
        p = malloc(sizeof *p);
        if (p == NULL)
            exit(1);
        p->val = v[i];
        p->next = head;
        head = p;
    }
    return head;
}

static void print_list(const char *label, const struct node *p)
{
    printf("%s", label);
    for (; p != NULL; p = p->next)
        printf(" %d", p->val);
    printf("\n");
}

static void free_list(struct node *p)
{
    struct node *next;

    while (p != NULL) {
        next = p->next;
        free(p);
        p = next;
    }
}

/* brute force: walk from the head to the first node
   holding x, unlink and free it, and start again
   from the head; stop when a whole pass finds none */
struct node *drop_value_brute(struct node *head, int x)
{
    struct node *p, *prev;
    int found = 1;

    while (found) {
        found = 0;
        prev = NULL;
        for (p = head; p != NULL; p = p->next) {
            if (p->val == x) {
                if (prev == NULL)
                    head = p->next;
                else
                    prev->next = p->next;
                free(p);
                found = 1;
                break;
            }
            prev = p;
        }
    }
    return head;
}

int main(void)
{
    int v[] = {6, 1, 6, 6, 3, 6};
    struct node *head = build(v, 6);

    print_list("chain:    ", head);
    head = drop_value_brute(head, 6);
    print_list("without 6:", head);
    free_list(head);
    return 0;
}
```

```text output-of="drop_value_brute.c"
chain:     6 1 6 6 3 6
without 6: 1 3
```

</details>

### The key observation {#lc203-idea}

A single pass is enough if the walk never moves past a node it has not checked. Keep a pointer `prev` and always look at `prev->next`. If that node holds x, unlink it with `prev->next = gone->next` and free it, and leave `prev` where it is, because the node that now follows `prev` may be another copy. This is why two copies side by side, as in 6, 6, are both removed. If `prev->next` does not hold x, move `prev` forward by one node.

The head is the only node with nobody in front of it, so a plain `prev` has no place to start. A dummy node in front of the head removes the problem: set `dummy.next = head` and start `prev` on the dummy. Now the head has a predecessor like every other node, and the answer is `dummy.next`, which is `NULL` when every node was removed. The dummy lives on the stack and only its `next` field is used.

Every pass of the loop either frees one node or moves `prev` over one node, and both consume one node of the original chain, so the loop runs exactly once per original node.

### The solution in C {#lc203-code}

The listing is the whole function. The `if` branch saves the node in `gone`, links its predecessor to its successor and only then frees it, so the pointer is read before the memory is released. The `else` branch is the only place where `prev` moves. The full program also holds the helpers that build the chain with `malloc`, print it and free what is left.

```c id="lc203-core"
/* removes and frees every node holding x; returns
   the new head, NULL when no node is left */
struct node *drop_value(struct node *head, int x)
{
    struct node dummy;
    struct node *prev = &dummy, *gone;

    dummy.next = head;
    while (prev->next != NULL) {
        if (prev->next->val == x) {
            gone = prev->next;
            prev->next = gone->next;
            free(gone);
        } else {
            prev = prev->next;
        }
    }
    return dummy.next;
}
```

<details><summary>Full program</summary>

```c title="drop_value.c"
#include <stdio.h>
#include <stdlib.h>

struct node {
    int val;
    struct node *next;
};

/* a chain holding v[0], v[1], ..., v[n-1] */
static struct node *build(const int v[], int n)
{
    struct node *head = NULL, *p;
    int i;

    for (i = n - 1; i >= 0; i--) {
        p = malloc(sizeof *p);
        if (p == NULL)
            exit(1);
        p->val = v[i];
        p->next = head;
        head = p;
    }
    return head;
}

static void print_list(const char *label, const struct node *p)
{
    printf("%s", label);
    for (; p != NULL; p = p->next)
        printf(" %d", p->val);
    printf("\n");
}

static void free_list(struct node *p)
{
    struct node *next;

    while (p != NULL) {
        next = p->next;
        free(p);
        p = next;
    }
}

/* removes and frees every node holding x; returns
   the new head, NULL when no node is left */
struct node *drop_value(struct node *head, int x)
{
    struct node dummy;
    struct node *prev = &dummy, *gone;

    dummy.next = head;
    while (prev->next != NULL) {
        if (prev->next->val == x) {
            gone = prev->next;
            prev->next = gone->next;
            free(gone);
        } else {
            prev = prev->next;
        }
    }
    return dummy.next;
}

int main(void)
{
    int v[] = {6, 1, 6, 6, 3, 6};
    struct node *head = build(v, 6);

    print_list("chain:    ", head);
    head = drop_value(head, 6);
    print_list("without 6:", head);
    free_list(head);
    return 0;
}
```

</details>

```text id="lc203-out" output-of="drop_value.c"
chain:     6 1 6 6 3 6
without 6: 1 3
```

<SeeLink src="verify/see/drop_value.c" output="lc203-out" label="Step through this in See" />

### Trace on our example {#lc203-trace}

The trace lists the state at the start of each loop pass. At the start `prev` is on the dummy and the chain is 6, 1, 6, 6, 3, 6.

Step 1: `prev->next` is the head, 6, which equals x. The node is unlinked and freed, and `prev` stays on the dummy. The chain is now 1, 6, 6, 3, 6. Step 2: `prev->next` holds 1, which differs, so `prev` moves onto the node holding 1. Step 3: `prev->next` holds 6, so that node is removed and `prev` stays on 1. Step 4: the next node also holds 6, which is why `prev` must not have moved, and it is removed as well. The chain is 1, 3, 6. Step 5: `prev->next` holds 3, so `prev` moves onto 3. Step 6: `prev->next` holds the last 6, which is removed and leaves the chain 1, 3.

Now `prev->next` is `NULL` and the loop ends after 6 steps for 6 nodes. The function returns `dummy.next`, the node holding 1, and the program prints 1 3.

<details><summary>Trace of the run</summary>

```text id="lc203-trace" output-of="trace_drop_value.c"
chain:     6 1 6 6 3 6
start: prev=dummy, dummy->next=6, x=6
step 1: prev=dummy prev->next=6 equal to x, unlink and free it, prev stays | chain: 1 6 6 3 6
step 2: prev=dummy prev->next=1 differs, prev moves to 1 | chain: 1 6 6 3 6
step 3: prev=1 prev->next=6 equal to x, unlink and free it, prev stays | chain: 1 6 3 6
step 4: prev=1 prev->next=6 equal to x, unlink and free it, prev stays | chain: 1 3 6
step 5: prev=1 prev->next=3 differs, prev moves to 3 | chain: 1 3 6
step 6: prev=3 prev->next=6 equal to x, unlink and free it, prev stays | chain: 1 3
end: prev=3 and prev->next=NULL, return dummy.next
without 6: 1 3
```

</details>

### Cost and edge cases {#lc203-cost}

The loop runs once for every original node, and each pass does a constant amount of work, so the time is $\Theta(n)$. The space is $\Theta(1)$: a dummy node and two pointers. In our example the brute force makes 10 visits and the solution makes 6. For the chain of 1000 nodes from the brute-force analysis the solution makes 1000 visits where the brute force makes 251000.

Edge cases that apply:

- Empty chain: `dummy.next` is `NULL`, the loop never runs and `NULL` comes back.
- One node equal to x: it is freed and the result is `NULL`, with no special code for the head.
- One node that differs from x, or x absent from the chain: `prev` walks to the end and nothing is freed.
- All nodes equal to x, such as 4, 4, 4, 4: every node is removed and the result is `NULL`.
- A run of copies at the head (7, 7, 1, 2) or at the tail (1, 2, 7, 7): both work, because the head needs no special case and `prev` stays after each removal.
- Negative values and zero, such as -3, 0, -3, 5 with x equal to -3: the code only tests equality, so nothing special happens and the result is 0, 5.

The caller must use the returned pointer. A variable that still points to the old head may now point to freed memory.

> [!NOTE] Interview corner
> **Say aloud.** "I put a dummy node in front so the head is not special. I keep `prev` and look at `prev->next`. If it holds x, I unlink and free it and stay, because the next node may hold x as well. Otherwise I step forward. The answer is `dummy.next`. It is one pass with constant extra space."
>
> **Follow-ups.** Remove only the first copy: stop after the first free. Remove every value that occurs more than once, keeping none: the same dummy and `prev` shape with a look-ahead at the next node. Do it recursively: `head->next` becomes the answer for the rest, and the head is freed and skipped when it holds x, at the price of $O(n)$ stack. What if the caller must not free anything: collect the removed nodes in a second chain.
>
> **Classic mistakes.** Moving `prev` after a removal, which keeps one of two adjacent copies. Forgetting that the head may go, so that the first copy stays. Reading `gone->next` after `free(gone)`. Returning `head` instead of `dummy.next`, which hands back a freed node when the old head was removed.

<Quiz id="q3" />

<Quiz id="q4" />

## A chain of bits as a number {#lc1290}

Practise it on LeetCode: 1290. Convert Binary Number in a Linked List to Integer.

Every node of a chain holds a 0 or a 1. Read from the first node to the last, the chain is a number written in binary, and the first node is the most significant bit. Return the number as an `int`. The chain has between 1 and 30 nodes, so the value fits in an `int`.

Our example is the chain 1, 0, 1, 1, 0, 1. It is the binary number 101101, which is $32 + 8 + 4 + 1 = 45$. A second example, 0, 0, 1, 1, shows that leading zeros do no harm: its value is 3. The difficulty is that the weight of the first bit depends on the length of the chain, and the length is not known in advance.

### Brute force {#lc1290-brute}

The first pass counts the bits and gives n. In the second pass, bit number i, counting from 0 at the head, gets the weight $2^{n-1-i}$, computed by repeated doubling from 1, and the bit times its weight is added to the total. Bit i needs $n - 1 - i$ doublings, so all bits together need $(n - 1) + (n - 2) + \dots + 0 = n(n - 1)/2$ doublings, which is $\Theta(n^2)$ arithmetic, plus the two passes. For our 6 bits that is 15 doublings, and for 30 bits it is 435.

With at most 30 bits, 435 doublings is a small number, so the speed is not the point of this problem. The interviewer is looking for the one-pass idea that needs no count.

<details><summary>Brute force program</summary>

```c title="bits_to_int_brute.c"
#include <stdio.h>

struct node {
    int val;
    struct node *next;
};

/* brute force: pass 1 counts the bits, pass 2 gives
   every bit its own weight 2^(n-1-i), computed by
   repeated doubling, and adds bit times weight */
int bits_to_int_brute(const struct node *head)
{
    const struct node *p;
    int n = 0, i, k, weight, total = 0;

    for (p = head; p != NULL; p = p->next)
        n++;
    for (p = head, i = 0; p != NULL; p = p->next, i++) {
        weight = 1;
        for (k = 0; k < n - 1 - i; k++)
            weight = weight * 2;
        total = total + p->val * weight;
    }
    return total;
}

static void show(const char *label, const struct node *p)
{
    printf("%s", label);
    for (; p != NULL; p = p->next)
        printf(" %d", p->val);
    printf("\n");
}

static struct node pool[6] = {
    {1, &pool[1]}, {0, &pool[2]}, {1, &pool[3]},
    {1, &pool[4]}, {0, &pool[5]}, {1, NULL}
};

static struct node small[4] = {
    {0, &small[1]}, {0, &small[2]}, {1, &small[3]}, {1, NULL}
};

int main(void)
{
    show("bits: ", pool);
    printf("value: %d\n", bits_to_int_brute(pool));
    show("bits: ", small);
    printf("value: %d\n", bits_to_int_brute(small));
    return 0;
}
```

```text output-of="bits_to_int_brute.c"
bits:  1 0 1 1 0 1
value: 45
bits:  0 0 1 1
value: 3
```

</details>

### The key observation {#lc1290-idea}

Read the number the way you read a decimal number aloud, digit by digit. After each digit, the value so far is multiplied by the base and the new digit is added. For the digits 4, 7, 2 the value goes 4, then $4 \times 10 + 7 = 47$, then $47 \times 10 + 2 = 472$. The same works in base 2: after the bits 1, 0, 1, 1, 0, 1 the value goes 1, 2, 5, 11, 22, 45.

So the rule is $\text{value} = \text{value} \times 2 + \text{bit}$ for every node, starting from 0. No length is needed and no weights are computed. The rule works because every earlier bit is doubled once more for each bit that follows it, so a bit with k bits after it is doubled k times and ends with the weight $2^k$, which is exactly its weight in the binary number. This way of evaluating a number is known as Horner's rule.

### The solution in C {#lc1290-code}

The function is a single loop. It starts with `value` equal to 0 and, for each node, replaces `value` by `value * 2 + p->val`. The listing shows it: `p` walks the chain, and because `value` is doubled before each bit is added, the first bit ends up with the largest weight. The full program adds the helper that prints a chain, the two example chains stored in static arrays of nodes, and a `main` that prints each chain and its value.

```c id="lc1290-core"
int bits_to_int(const struct node *head)
{
    const struct node *p;
    int value = 0;

    for (p = head; p != NULL; p = p->next)
        value = value * 2 + p->val;
    return value;
}
```

<details><summary>Full program</summary>

```c title="bits_to_int.c"
#include <stdio.h>

struct node {
    int val;
    struct node *next;
};

/* the nodes hold the bits of a number, the first
   node the most significant one; returns the number */
int bits_to_int(const struct node *head)
{
    const struct node *p;
    int value = 0;

    for (p = head; p != NULL; p = p->next)
        value = value * 2 + p->val;
    return value;
}

static void show(const char *label, const struct node *p)
{
    printf("%s", label);
    for (; p != NULL; p = p->next)
        printf(" %d", p->val);
    printf("\n");
}

static struct node pool[6] = {
    {1, &pool[1]}, {0, &pool[2]}, {1, &pool[3]},
    {1, &pool[4]}, {0, &pool[5]}, {1, NULL}
};

static struct node small[4] = {
    {0, &small[1]}, {0, &small[2]}, {1, &small[3]}, {1, NULL}
};

int main(void)
{
    show("bits: ", pool);
    printf("value: %d\n", bits_to_int(pool));
    show("bits: ", small);
    printf("value: %d\n", bits_to_int(small));
    return 0;
}
```

</details>

```text id="lc1290-out" output-of="bits_to_int.c"
bits:  1 0 1 1 0 1
value: 45
bits:  0 0 1 1
value: 3
```

<SeeLink src="verify/see/bits_to_int.c" output="lc1290-out" label="Step through this in See" />

### Trace on our example {#lc1290-trace}

The value starts at 0. Step 1: the bit is 1, so the value is $0 \times 2 + 1 = 1$. Step 2: the bit is 0 and the value becomes $1 \times 2 + 0 = 2$. Step 3: the bit is 1 and the value is $2 \times 2 + 1 = 5$. Step 4: another 1 gives $5 \times 2 + 1 = 11$. Step 5: a 0 gives $11 \times 2 + 0 = 22$. Step 6: the last bit 1 gives $22 \times 2 + 1 = 45$. Now `p` is `NULL` and the function returns 45, the number that the weights 32, 8, 4 and 1 gave above.

For the second chain 0, 0, 1, 1 the value stays at 0 for two steps, since doubling 0 gives 0, and then becomes 1 and 3.

<details><summary>Trace of the run</summary>

```text id="lc1290-trace" output-of="trace_bits_to_int.c"
== bits 1 0 1 1 0 1
start: value=0
step 1: bit 1, value = 0 * 2 + 1 = 1
step 2: bit 0, value = 1 * 2 + 0 = 2
step 3: bit 1, value = 2 * 2 + 1 = 5
step 4: bit 1, value = 5 * 2 + 1 = 11
step 5: bit 0, value = 11 * 2 + 0 = 22
step 6: bit 1, value = 22 * 2 + 1 = 45
end: p is NULL, return 45
result: 45
```

</details>

### Cost and edge cases {#lc1290-cost}

The loop does one multiplication and one addition per node, so the time is $\Theta(n)$ and the space is $\Theta(1)$: one `int` and one pointer. The brute force needs $n(n - 1)/2$ doublings on top of its two passes, which is 15 for our chain.

The largest allowed input is 30 ones, which is $2^{30} - 1 = 1073741823$, and it fits in an `int`. A chain with 32 bits whose first bit is 1 would overflow a signed 32-bit `int`, which is undefined behaviour, so longer chains need an `unsigned long` or an overflow check.

Edge cases that apply:

- A single node: the chain 0 gives 0 and the chain 1 gives 1.
- All zeros, such as 0, 0, 0, 0: the value stays 0.
- Leading zeros, such as 0, 0, 1, 1: they change nothing and the value is 3.
- All ones: 8 ones give 255, and 30 ones give 1073741823.
- A 1 followed by 29 zeros gives $2^{29} = 536870912$.
- An empty chain: the loop never runs and the result is 0. The statement promises at least one node, but the code is still safe.

> [!NOTE] Interview corner
> **Say aloud.** "I do not need the length. I read the bits like the digits of a decimal number: value times 2 plus the bit, in one pass. Thirty bits fit in an `int`; beyond that I would use `unsigned long` or report an overflow."
>
> **Follow-ups.** The least significant bit first: keep a weight that starts at 1 and doubles at every node, and add bit times weight. Digits in base 10 in a chain: the same loop with 10 in place of 2. The bits in a string: the same loop over characters. More than 31 bits: `unsigned long`, or detect the overflow. With shifts: `(value << 1) | bit` is the same step, and it shows why the new bit lands in the lowest position.
>
> **Classic mistakes.** Computing a power of two for every node with `pow()`, which uses floating point and is slow. Reversing the chain first to get the least significant bit at the front, which changes the input and costs a second pass. Overflow on chains longer than 31 bits. Counting the weight from the head, as if the first node were the least significant bit.

<Quiz id="q5" />

## Three habits for list problems {#habits}

The three problems rest on the same habits. Draw the chain and decide what each pointer stands for before writing code. Look for the loop that treats every node alike, which is why the dummy node removed the special case for the head and why the switching pointers need no case for chains that never meet. Finally, derive the cost from the loop: the pointer-switching walk takes $m + n + 1$ moves at most, the deletion loop runs once per node and the bit loop runs once per node.

As a last exercise, change `drop_value` so that it removes only the first node holding x and stops. Decide which line leaves the loop and what the function returns in that case. Then try the same chain with x equal to 1 and with x absent.
