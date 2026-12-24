---
title: "Linked Lists, Round 2, 10: Weaving the Two Halves and Dropping All Duplicated Values"
slug: "linked-lists-problems-10"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two linked-list problems solved with tools from earlier chapters. Weaving the first and last nodes together uses the middle, a reversal and a merge. Dropping every repeated value from a sorted chain uses a dummy node and a lagging pointer."
tags: [data-structures, algorithms, interview-problems, linked-lists, c]
series: "Data Structures and Algorithms"
series_order: 224
teaches: [lc143-reorder-list, lc82-remove-duplicates-from-sorted-list-ii]
mentions: [sparse-matrix, triplet-representation, simple-vs-fast-transpose, sparse-matrix-addition]
prerequisites: [sparse-matrices-and-polynomials, linked-lists-problems-9]
merged_from: []
---

The [linked list techniques](/dsa-linked-lists) chapter built a small toolbox for singly linked chains. A slow and a fast pointer find the [middle node](/dsa-linked-lists#middle), a three-pointer loop [reverses a chain](/dsa-linked-lists#reverse) in place, and a dummy node in front of the head removes the special case for the first node, as in the [merge of two sorted lists](/dsa-linked-lists#merge). The [previous chapter](/linked-lists-problems-9) in this series applied them to grouping odd and even positions and to rotation. This chapter has two problems. The first weaves the front and the back of a chain together and needs three of the tools in sequence. The second removes every value that occurs more than once from a sorted chain, a harder sibling of [keeping one copy of each value](/linked-lists-problems-1#lc83).

## Weave the two halves {#lc143}

Practise it on LeetCode: 143. Reorder List.

A singly linked chain holds the nodes $a_1, a_2, \dots, a_n$ in this order. Reorder it so that it reads first node, last node, second node, second-last node, third node, and so on until all nodes are used. The nodes themselves are relinked. No values are copied and no array is allowed.

Our example is the chain 10, 20, 30, 40, 50, 60, 70, which has 7 nodes. The woven chain is 10, 70, 20, 60, 30, 50, 40. The values are chosen so that the pattern is visible at a glance, but the problem is about positions and works for any values.

### Brute force {#lc143-brute}

The direct method builds the answer from the front. Let `a` be the current node. Walk from `a` to the second-last node, detach the last node, insert it right after `a`, and let `a` jump over the pair that now sits at its front. Then repeat for the next node.

On our chain, the first round walks 5 hops to find the end, the second round walks 3 hops and the third walks 1 hop, which makes 9 hops in total. Each round shortens the remaining chain by two nodes, so the walks have lengths $n-2, n-4, n-6, \dots$ and their sum is about $n^2/4$. The running time is $\Theta(n^2)$ and the extra space is constant. The problem allows up to 50000 nodes, and then the walks add up to about 625 million hops, which is far too many.

<details><summary>Brute force program</summary>

```c title="weave_halves_brute.c"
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

/* brute force: for each node a in turn, walk to the
   end, detach the last node and put it right after
   a; a walk of the rest for every second node */
struct node *weave_halves_brute(struct node *head)
{
    struct node *a = head, *p, *last;
    while (a != NULL && a->next != NULL
           && a->next->next != NULL) {
        p = a;
        while (p->next->next != NULL)  /* second last */
            p = p->next;
        last = p->next;
        p->next = NULL;                /* detach last */
        last->next = a->next;          /* put it after a */
        a->next = last;
        a = last->next;                /* skip the pair */
    }
    return head;
}

int main(void)
{
    int v[] = {10, 20, 30, 40, 50, 60, 70};
    struct node *head = build(v, 7);
    print_list("chain: ", head);
    head = weave_halves_brute(head);
    print_list("woven: ", head);
    free_list(head);
    return 0;
}
```

```text output-of="weave_halves_brute.c"
chain:  10 20 30 40 50 60 70
woven:  10 70 20 60 30 50 40
```

</details>

### The key observation {#lc143-idea}

Look at the answer 10, 70, 20, 60, 30, 50, 40. The nodes at the odd positions, 10, 20, 30, 40, are the first half of the chain read forward. The nodes at the even positions, 70, 60, 50, are the second half read backward. So the answer is an alternating merge of the first half with the reversed second half.

Each part of that sentence is a tool we already have. Slow and fast pointers find where the first half ends. The second half is cut off and reversed in place, so that its last node comes first. A loop then takes one node from each half in turn until the second half is empty. Every step touches each node a constant number of times, so the three passes together are linear.

One detail decides whether the loop is simple. When $n$ is even, the chain has two middle nodes, and we need `slow` to stop on the first of them, so that the first half is the longer one by at most one node. Then the second half is never longer than the first, and when it runs out, the one leftover node of the first half is already linked at the end of the result.

<Quiz id="q1" />

### The solution in C {#lc143-code}

The function uses `reverse`, the in-place reversal from the earlier chapters, which is part of the full program below. The first block finds the middle. After the empty-chain test, `slow` and `fast` both start at the head, and the loop moves `slow` one node and `fast` two nodes. The loop runs while `fast->next` and `fast->next->next` are both different from `NULL`. It stops `slow` on the first middle node for an even length, as required above. On our chain, `slow` makes 3 moves and ends on the node holding 40.

```c id="lc143-core"
/* first, last, second, second last, ...; the same
   nodes, relinked; returns the head */
struct node *weave_halves(struct node *head)
{
    struct node *slow = head, *fast = head;
    struct node *a, *b, *an, *bn;
    if (head == NULL)
        return NULL;
    while (fast->next != NULL
           && fast->next->next != NULL) {
        slow = slow->next;        /* 1. find the middle */
        fast = fast->next->next;
    }
```

The second block does the cutting, the reversal and the weaving. The call `reverse(slow->next)` reverses everything after the middle and returns the new front of that half. The assignment `slow->next = NULL` ends the first half. Without it, the last node of the first half would still point into the reversed half, and the finished chain would contain a cycle. In the weaving loop, `an` and `bn` save the successors of `a` and `b` before any pointer changes. Then `a->next = b` and `b->next = an` put the node from the second half between `a` and its old successor, and the last two assignments step both pointers forward. The loop ends when `b` is `NULL`, which is the moment the second half is used up.

```c id="lc143-core-b"
    b = reverse(slow->next);      /* 2. second half, */
    slow->next = NULL;            /*    cut and reversed */
    a = head;
    while (b != NULL) {           /* 3. weave */
        an = a->next;
        bn = b->next;
        a->next = b;
        b->next = an;
        a = an;
        b = bn;
    }
    return head;
}
```

<details><summary>Full program</summary>

```c title="weave_halves.c"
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

/* turns every arrow round; returns the new head */
struct node *reverse(struct node *p)
{
    struct node *prev = NULL, *next;
    while (p != NULL) {
        next = p->next;
        p->next = prev;
        prev = p;
        p = next;
    }
    return prev;
}

/* first, last, second, second last, ...; the same
   nodes, relinked; returns the head */
struct node *weave_halves(struct node *head)
{
    struct node *slow = head, *fast = head;
    struct node *a, *b, *an, *bn;
    if (head == NULL)
        return NULL;
    while (fast->next != NULL
           && fast->next->next != NULL) {
        slow = slow->next;        /* 1. find the middle */
        fast = fast->next->next;
    }
    b = reverse(slow->next);      /* 2. second half, */
    slow->next = NULL;            /*    cut and reversed */
    a = head;
    while (b != NULL) {           /* 3. weave */
        an = a->next;
        bn = b->next;
        a->next = b;
        b->next = an;
        a = an;
        b = bn;
    }
    return head;
}

int main(void)
{
    int v[] = {10, 20, 30, 40, 50, 60, 70};
    struct node *head = build(v, 7);
    print_list("chain: ", head);
    head = weave_halves(head);
    print_list("woven: ", head);
    free_list(head);
    return 0;
}
```

</details>

```text id="lc143-out" output-of="weave_halves.c"
chain:  10 20 30 40 50 60 70
woven:  10 70 20 60 30 50 40
```

<SeeLink src="verify/see/weave_halves.c" output="lc143-out" label="Step through this in See" />

### Trace on our example {#lc143-trace}

The trace shows the three phases. In the first phase, the pair (`slow`, `fast`) starts at 10 and 10, moves to 20 and 30, then to 30 and 50, and then to 40 and 70. Now `fast->next` is `NULL`, so the loop stops with `slow` on 40. The chain is cut after 40, which leaves the first half 10, 20, 30, 40 and the second half 50, 60, 70.

In the second phase, three passes of the reversal turn the arrows of the second half. After the first pass the reversed part is 50, after the second it is 60, 50, and after the third it is 70, 60, 50.

In the third phase, `a` starts at 10 and `b` at 70. Weave step 1 links 10 to 70 and 70 to 20, so the chain reads 10, 70, 20, 30, 40, and moves to `a` = 20 and `b` = 60. Step 2 links 20 to 60 and 60 to 30, which gives 10, 70, 20, 60, 30, 40. Step 3 links 30 to 50 and 50 to 40, and `bn` is `NULL`, so `b` becomes `NULL` and the loop stops. The chain is now 10, 70, 20, 60, 30, 50, 40.

<details><summary>Trace of the run</summary>

```text id="lc143-trace" output-of="weave_halves_trace.c"
chain:  10 20 30 40 50 60 70
middle: slow=10 fast=10
middle: slow=20 fast=30
middle: slow=30 fast=50
middle: slow=40 fast=70
stop: fast->next is NULL, slow=40 is the middle
cut after 40: first half 10 20 30 40, second half 50 60 70
reverse pass 1: prev=50 p=60 | reversed so far: 50
reverse pass 2: prev=60 p=70 | reversed so far: 60 50
reverse pass 3: prev=70 p=NULL | reversed so far: 70 60 50
weave start: a=10 b=70
weave 1: an=20 bn=60, 10->next = 70, 70->next = 20, a=20 b=60 | chain: 10 70 20 30 40
weave 2: an=30 bn=50, 20->next = 60, 60->next = 30, a=30 b=50 | chain: 10 70 20 60 30 40
weave 3: an=40 bn=NULL, 30->next = 50, 50->next = 40, a=40 b=NULL | chain: 10 70 20 60 30 50 40
stop: b is NULL
woven:  10 70 20 60 30 50 40
```

</details>

### Cost and edge cases {#lc143-cost}

Each phase makes at most one pass over half of the chain. The pointer `fast` makes about $n/2$ jumps, the reversal handles the $n/2$ nodes of the second half once each, and the weaving loop runs once per node of the second half. Every step is a constant number of pointer operations, so the total is $\Theta(n)$. The extra space is a handful of pointer variables, so it is $\Theta(1)$, and no node is allocated. Compared with the brute force, the 50000-node chain needs on the order of a hundred thousand steps instead of 625 million hops.

Edge cases:

- An empty chain: the function returns `NULL` at once, which is why the test comes before `fast->next` is read.
- One node: `slow` and `fast` stay on the head, the second half is empty, the weaving loop does not run and the chain is unchanged.
- Two nodes: the second half is one node, and 1, 2 stays 1, 2. Three nodes: 1, 2, 3 becomes 1, 3, 2.
- An even length such as 1, 2, 3, 4, 5, 6: `slow` stops on 3, the halves are 1, 2, 3 and 4, 5, 6 reversed to 6, 5, 4, and the result is 1, 6, 2, 5, 3, 4.
- Equal or negative values need no handling, because only links move.

> [!NOTE] Interview corner
> **Say aloud:** "The answer alternates the first half with the second half read backward. I find the middle with slow and fast pointers, cut the chain there, reverse the second half in place, and merge the two halves alternately. That is three passes, $O(n)$ time and $O(1)$ space, and the same nodes are relinked."
>
> **Follow-ups:** why not copy the node pointers into an array (it works, but costs $O(n)$ extra space, which the interviewer wants to avoid); a recursive version that walks to the end and weaves on the way back (it needs $O(n)$ stack); which middle is used for an even length (the first one, so the leftover node is in the first half); how to restore the original order afterwards (split the woven chain at alternate nodes, reverse the second part and append it). The first two phases are also the first two steps of the [palindrome check](/linked-lists-problems-2#lc234).
>
> **Classic mistakes:** forgetting `slow->next = NULL`, which leaves a cycle; reversing the whole chain instead of the second half; using the loop test `fast != NULL && fast->next != NULL`, which stops on the second middle for an even length; weaving with `while (a != NULL && b != NULL)` and then dropping the leftover node.

<Quiz id="q2" />

## Drop every value that repeats {#lc82}

Practise it on LeetCode: 82. Remove Duplicates from Sorted List II.

A sorted chain, in non-decreasing order, is given. Remove every node whose value occurs more than once, all of its copies, so that only the values that occur exactly once remain, in their original order. The removed nodes are freed. In the earlier problem on [keeping one copy of each value](/linked-lists-problems-1#lc83), one copy stayed. Here a repeated value disappears completely.

Our example is the chain 2, 3, 3, 5, 7, 7, 7, 9. The value 3 occurs twice and 7 occurs three times, so both vanish and the answer is 2, 5, 9.

### Brute force {#lc82-brute}

For every node, walk the whole chain and count how often its value occurs. Copy the value into a new chain only when the count is 1, and free the old chain at the end. On our chain of 8 nodes this makes 8 walks of 8 comparisons each, 64 comparisons. For $n$ nodes it makes $n^2$, which is 90000 for a chain of 300 nodes. The method also needs a second chain of up to $n$ nodes, and it does not use the fact that the chain is sorted.

<details><summary>Brute force program</summary>

```c title="drop_repeated_brute.c"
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

/* brute force: for every node count, over the whole
   chain, how often its value occurs; copy it into a
   new chain only when the count is 1; n walks of n
   steps, then the old chain is freed */
struct node *drop_repeated_brute(struct node *head)
{
    struct node dummy, *tail = &dummy, *p, *q, *c;
    int count;
    dummy.next = NULL;
    for (p = head; p != NULL; p = p->next) {
        count = 0;
        for (q = head; q != NULL; q = q->next)
            if (q->data == p->data)
                count++;
        if (count == 1) {
            c = malloc(sizeof *c);
            if (c == NULL)
                exit(1);
            c->data = p->data;
            c->next = NULL;
            tail->next = c;
            tail = c;
        }
    }
    free_list(head);
    return dummy.next;
}

int main(void)
{
    int v[] = {2, 3, 3, 5, 7, 7, 7, 9};
    struct node *head = build(v, 8);
    print_list("sorted chain: ", head);
    head = drop_repeated_brute(head);
    print_list("once only:    ", head);
    free_list(head);
    return 0;
}
```

```text output-of="drop_repeated_brute.c"
sorted chain:  2 3 3 5 7 7 7 9
once only:     2 5 9
```

</details>

### The key observation {#lc82-idea}

Because the chain is sorted, equal values are neighbours. A repeated value is therefore a run of two or more equal nodes in a row, and a single left-to-right pass can recognise it by comparing a node with its successor.

The pass keeps two pointers. The pointer `p` is the node under inspection and `prev` is the last kept node before it. If `p` and `p->next` hold equal values, the whole run starting at `p` must go: free nodes while they still hold that value, then set `prev->next` to the first node after the run. The pointer `prev` stays where it is, because the node after the run may start another run. If the two values differ, `p` is kept and `prev` moves up to it.

A dummy node in front of the head gives `prev` somewhere to stand before the first node, so a run at the very start of the chain needs no special code. The answer is `dummy.next`, which is `NULL` when nothing survives.

<Quiz id="q3" />

### The solution in C {#lc82-code}

The dummy node is an ordinary local `struct node` on the stack, so nothing is allocated for it. The condition first checks that `p->next` is not `NULL` and only then compares `p->next->data` with `p->data`, so no missing successor is ever read. Inside the run, the variable `v` remembers the repeated value, the inner loop frees every node holding `v`, and `q` saves the next node before each `free`. After the loop `p` is the first node past the run, and `prev->next = p` links around it. In the other branch the node is kept, so `prev` and `p` both step forward.

```c id="lc82-core"
/* sorted chain: removes every value that appears
   more than once, all its copies; returns the head */
struct node *drop_repeated(struct node *head)
{
    struct node dummy, *prev = &dummy, *p = head, *q;
    dummy.next = head;
    while (p != NULL) {
        if (p->next != NULL
            && p->next->data == p->data) {
            int v = p->data;      /* a run of v */
            while (p != NULL && p->data == v) {
                q = p->next;
                free(p);
                p = q;
            }
            prev->next = p;       /* drop the run */
        } else {
            prev = p;             /* keep p */
            p = p->next;
        }
    }
    return dummy.next;
}
```

<details><summary>Full program</summary>

```c title="drop_repeated.c"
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

/* sorted chain: removes every value that appears
   more than once, all its copies; returns the head */
struct node *drop_repeated(struct node *head)
{
    struct node dummy, *prev = &dummy, *p = head, *q;
    dummy.next = head;
    while (p != NULL) {
        if (p->next != NULL
            && p->next->data == p->data) {
            int v = p->data;      /* a run of v */
            while (p != NULL && p->data == v) {
                q = p->next;
                free(p);
                p = q;
            }
            prev->next = p;       /* drop the run */
        } else {
            prev = p;             /* keep p */
            p = p->next;
        }
    }
    return dummy.next;
}

int main(void)
{
    int v[] = {2, 3, 3, 5, 7, 7, 7, 9};
    struct node *head = build(v, 8);
    print_list("sorted chain: ", head);
    head = drop_repeated(head);
    print_list("once only:    ", head);
    free_list(head);
    return 0;
}
```

</details>

```text id="lc82-out" output-of="drop_repeated.c"
sorted chain:  2 3 3 5 7 7 7 9
once only:     2 5 9
```

<SeeLink src="verify/see/drop_repeated.c" output="lc82-out" label="Step through this in See" />

### Trace on our example {#lc82-trace}

The pointer `prev` starts on the dummy node and `p` on the first node, 2. In step 1, 2 and its successor 3 differ, so 2 is kept, `prev` moves to 2 and `p` to 3. In step 2, 3 and 3 are equal, so this is a run of 3. Two nodes are freed, `prev->next` becomes the 5 after the run, and the chain reads 2, 5, 7, 7, 7, 9. Note that `prev` stays on 2.

In step 3, 5 and 7 differ, so 5 is kept and `p` moves to 7. In step 4, 7 and 7 are equal, so this is a run of 7. Three nodes are freed and `prev->next` becomes 9, which gives 2, 5, 9. In step 5, `p` is 9 and has no successor, so 9 is kept and `p` becomes `NULL`. The loop stops and the function returns `dummy.next`, the chain 2, 5, 9.

<details><summary>Trace of the run</summary>

```text id="lc82-trace" output-of="drop_repeated_trace.c"
sorted chain:  2 3 3 5 7 7 7 9
start: prev=dummy p=2
step 1: p=2 p->next=3 differ, keep 2, prev=2 p=3 | chain: 2 3 3 5 7 7 7 9
step 2: p=3 p->next=3 equal, a run of 3: free 3 free 3; prev->next = (2) 5 | chain: 2 5 7 7 7 9
step 3: p=5 p->next=7 differ, keep 5, prev=5 p=7 | chain: 2 5 7 7 7 9
step 4: p=7 p->next=7 equal, a run of 7: free 7 free 7 free 7; prev->next = (5) 9 | chain: 2 5 9
step 5: p=9 p->next=NULL differ, keep 9, prev=9 p=NULL | chain: 2 5 9
stop: p is NULL
once only:     2 5 9
```

</details>

### Cost and edge cases {#lc82-cost}

Every node is looked at by `p` once. A kept node costs one comparison with its successor and one step. A freed node costs one test in the inner loop and one `free`. The work per node is constant, so the time is $\Theta(n)$ in one pass, against the $n^2$ comparisons of the brute force. The extra space is the dummy node and four pointer variables, so it is $\Theta(1)$.

Edge cases:

- An empty chain: `p` is `NULL`, the loop does not run and `dummy.next` is `NULL`.
- One node: `p->next` is `NULL`, the node is kept.
- Everything repeated, such as 3, 3 or 4, 4, 4, 4: every node is freed and the function returns `NULL`. The caller must be ready for an empty result.
- A run at the head, 1, 1, 2: the dummy node makes `prev->next = p` set the new head, and the answer is 2.
- A run at the tail, 1, 2, 2: `prev` is on 1 and `p` becomes `NULL`, so `prev->next` is set to `NULL` and the answer is 1.
- All values distinct, such as 1, 2, 3, 4: nothing is removed.
- Negative values need no handling, because only equality is tested.

> [!NOTE] Interview corner
> **Say aloud:** "The chain is sorted, so repeated values are adjacent runs. I put a dummy node in front and keep `prev` on the last kept node. When `p` and `p->next` are equal, I free the whole run and link `prev` past it. Otherwise `prev` advances. It is one pass, $O(n)$ time and $O(1)$ space, and I free what I drop."
>
> **Follow-ups:** an unsorted chain (count the values in a hash table in one pass and filter in a second, $O(n)$ expected time, or sort first); keep one copy of each value instead (compare with the next node and unlink the copy); solve it without the dummy (skip the run at the head in a separate loop first, then run the same code); a recursive version (if the head's value repeats, skip its run and recurse on the rest, otherwise link the head to the recursive answer for its tail).
>
> **Classic mistakes:** keeping the first node of each run, which solves the easier problem; moving `prev` forward after a run is dropped, so that a run right after it is missed; reading `p->next->data` without testing `p->next` for `NULL`; returning `head` instead of `dummy.next` when the head was removed; forgetting to free the removed nodes.

<Quiz id="q4" />

## Three passes and one pass {#shared}

The first solution applies three small tools one after another: the middle by two speeds, the reversal of the second half, and an alternating merge. Each tool is correct on its own, so the combined function is easy to trust, and the single cut `slow->next = NULL` is the one line that joins them. The second solution is a single pass in which a lagging pointer decides whether to link around a run or to move on, and the dummy node removes the case of a run at the head.

Both replace a quadratic search for the end or for a count by a linear walk that uses a property of the chain. In the first problem the property is that two pointers at different speeds find the middle. In the second it is that sorting puts equal values side by side. The next chapter cuts a range of positions out of one chain and splices a whole second chain into its place, which uses the same careful ordering of pointer assignments.

<Quiz id="q5" />
