---
title: "Linked Lists 1: Reversing a List, Removing Duplicates from a Sorted List and More"
slug: "linked-lists-problems-1"
date: "2026-12-24"
updated: "2026-12-24"
description: "Three classic linked list problems solved in place: reversing a chain, keeping one node of each value in a sorted chain, and merging two sorted chains. Each one compares the brute force with a single pass that only rewrites next pointers."
tags: [data-structures, algorithms, interview-problems, linked-lists, c]
series: "Data Structures and Algorithms"
series_order: 45
teaches: [lc206-reverse-linked-list, lc83-remove-duplicates-from-sorted-list, lc21-merge-two-sorted-lists]
mentions: [linked-sparse-representation]
prerequisites: [sparse-matrices-and-polynomials]
merged_from: []
---

A singly linked list gives you the first node and nothing else. There is no index, so reaching the third node means following two arrows, and the only way to change the order of the nodes is to rewrite the `next` fields. The chapter on [linked list techniques](/dsa-linked-lists) collected three moves that solve most list problems. The first turns arrows round with three pointers named `prev`, `curr` and `next` (see [reversing a list](/dsa-linked-lists#reverse)). The second walks two pointers at different speeds. The third puts a dummy node in front of the result, so that the first node of the answer is no longer a special case (see [merging with a dummy head](/dsa-linked-lists#merge)). Behind all three sits one habit: draw the chain, then draw every pointer write before you type it. The chapter on [sparse matrices and polynomials](/sparse-matrices-and-polynomials) already used a sorted merge to add two polynomials, and the third problem below is the same merge on plain lists.

## How to recognise this pattern {#recognise}

A problem belongs to this pattern when most of the following hold.

- The data is a singly linked chain, so you can only move forward, one node at a time, and you have no index.
- The statement asks for one pass or for constant extra memory. Copying the values into an array and working there is the first idea, and the problem is usually posed to rule it out.
- The answer is built by changing `next` fields. The nodes themselves are reused.
- The chain is sorted, so equal values and the next smallest value are always at the front.

If a problem asks for the k-th value by position again and again, an array serves better. If it needs to walk backwards, the right structure is a [doubly linked list](/doubly-linked-lists-one-step-at-a-time).

This chapter has three problems in the order of difficulty: reversing a chain, keeping one node of each value in a sorted chain, and merging two sorted chains into one.

## Turn a chain around {#lc206}

Practise it on LeetCode: 206. Reverse Linked List.

Given the first node of a singly linked chain, turn every arrow round and return the new first node. The nodes are reused: no node is created and no value is copied into another node. Our example is the chain `6 -> 2 -> 9 -> 4 -> 7`, which has to become `7 -> 4 -> 9 -> 2 -> 6`.

### Brute force {#lc206-brute}

The first idea is to copy the values into an array and write them back in the opposite order. That takes three passes over the chain: one to count the nodes, one to copy the values and one to write them back, last value first. On our chain of 5 nodes the passes make 15 node visits, and the array holds 5 extra values. For $n$ nodes the time is $\Theta(n)$ and the extra space is $\Theta(n)$.

The output is right, but this reverses the values and leaves the arrows where they were. Any other pointer into the chain now sees a different value in its node, and the extra array is exactly what an interviewer asks you to avoid.

<details><summary>Brute force program</summary>

```c title="reverse_chain_brute.c"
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

/* brute force: copy the values into an array, then
   walk the chain again writing them back, last first */
struct node *reverse_chain(struct node *head)
{
    int *copy;
    struct node *p;
    int n = 0, i;
    for (p = head; p != NULL; p = p->next)
        n++;
    if (n == 0)
        return head;
    copy = malloc(sizeof *copy * (size_t)n);
    if (copy == NULL)
        exit(1);
    for (p = head, i = 0; p != NULL;
         p = p->next, i++)
        copy[i] = p->data;
    for (p = head, i = n - 1; p != NULL;
         p = p->next, i--)
        p->data = copy[i];
    free(copy);
    return head;
}

int main(void)
{
    int v[] = {6, 2, 9, 4, 7};
    struct node *head = build(v, 5);
    print_list("chain:   ", head);
    head = reverse_chain(head);
    print_list("reversed:", head);
    free_list(head);
    return 0;
}
```

```text output-of="reverse_chain_brute.c"
chain:    6 2 9 4 7
reversed: 7 4 9 2 6
```

</details>

### The key observation {#lc206-idea}

Reversing a chain needs one change per node: its `next` must point at the node that used to come before it. Walk along the chain once and keep three pointers.

- `prev` is the front of the part that is already reversed. At the start it is `NULL`.
- `curr` is the node whose arrow is about to be turned.
- `next` is the rest of the chain after `curr`.

The arrow `curr->next` is the only link to the rest of the chain, so it has to be saved in `next` before it is overwritten. After that the order is fixed: save the rest, turn the arrow, move `prev` forward, move `curr` forward. When `curr` falls off the end, `prev` is the last node that was turned, which is the first node of the reversed chain.

### The solution in C {#lc206-code}

The function below is the whole algorithm. The complete program, with the helpers that build, print and free a chain, is in the box under it.

```c id="lc206-core"
/* turns every arrow round; returns the new head */
struct node *reverse_chain(struct node *head)
{
    struct node *prev = NULL, *curr = head, *next;
    while (curr != NULL) {
        next = curr->next;   /* save the rest */
        curr->next = prev;   /* turn the arrow */
        prev = curr;         /* step forward */
        curr = next;
    }
    return prev;
}
```

<details><summary>Full program</summary>

```c title="reverse_chain.c"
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
struct node *reverse_chain(struct node *head)
{
    struct node *prev = NULL, *curr = head, *next;
    while (curr != NULL) {
        next = curr->next;   /* save the rest */
        curr->next = prev;   /* turn the arrow */
        prev = curr;         /* step forward */
        curr = next;
    }
    return prev;
}

int main(void)
{
    int v[] = {6, 2, 9, 4, 7};
    struct node *head = build(v, 5);
    print_list("chain:   ", head);
    head = reverse_chain(head);
    print_list("reversed:", head);
    free_list(head);
    return 0;
}
```

</details>

```text id="lc206-out" output-of="reverse_chain.c"
chain:    6 2 9 4 7
reversed: 7 4 9 2 6
```

<SeeLink src="verify/see/reverse_chain.c" output="lc206-out" label="Step through this in See" />

### Trace on our example {#lc206-trace}

The trace follows `reverse_chain` on `6 -> 2 -> 9 -> 4 -> 7`. At the start `prev` is `NULL` and `curr` is the node holding `6`. In pass 1 the loop saves `next` as the node holding `2`, makes the arrow of `6` point at `NULL`, and then `prev` becomes `6` and `curr` becomes `2`. The reversed part is now just `6`, and `2 9 4 7` is still to do.

Pass 2 saves the node holding `9`, points the arrow of `2` back at `6` and moves on, so the reversed part reads `2 6`. Pass 3 turns the arrow of `9`, giving `9 2 6`, and pass 4 turns the arrow of `4`, giving `4 9 2 6`. In pass 5 `curr` is the last node, holding `7`. Its `next` is `NULL`, its arrow is pointed at `4`, and `curr` becomes `NULL`. The loop ends, and `prev` holds the node `7`, which heads the chain `7 4 9 2 6`.

Notice that the reversed part and the part still to do always add up to the whole chain, with no node lost and none counted twice. This is the loop invariant that makes the function correct.

<details><summary>Trace of the run</summary>

```text id="lc206-trace" output-of="reverse_chain_trace.c"
chain:    6 2 9 4 7
start: prev=NULL curr=6
pass 1: next=2, 6->next = NULL, prev=6 curr=2 | reversed: 6 | still to do: 2 9 4 7
pass 2: next=9, 2->next = 6, prev=2 curr=9 | reversed: 2 6 | still to do: 9 4 7
pass 3: next=4, 9->next = 2, prev=9 curr=4 | reversed: 9 2 6 | still to do: 4 7
pass 4: next=7, 4->next = 9, prev=4 curr=7 | reversed: 4 9 2 6 | still to do: 7
pass 5: next=NULL, 7->next = 4, prev=7 curr=NULL | reversed: 7 4 9 2 6 | still to do: -
reversed: 7 4 9 2 6
```

</details>

### Cost and edge cases {#lc206-cost}

The loop runs once for each node, and a pass is four assignments, so the time is $\Theta(n)$. Only three pointers are used, so the extra space is $\Theta(1)$. On 5 nodes the solution makes 5 passes, against 15 node visits for the brute force. On a chain of 1000 nodes the brute force makes 3000 visits and needs 1000 extra cells, while the solution still makes 1000 passes with 3 pointers. Both are linear in time, and the real gain is the constant memory and the reused arrows.

Edge cases:

- An empty chain: `curr` is `NULL` at once, the loop never runs and the function returns `prev`, which is `NULL`. No special case is needed.
- One node: one pass turns its arrow to `NULL` and returns the node itself.
- Duplicates and negative values: only links move, so values do not matter.
- A very long chain: the loop uses no stack. A recursive version needs one stack frame per node and can overflow the stack on a chain of a million nodes.

> [!NOTE] Interview corner
> **Say aloud:** "I reverse the arrows in place with three pointers. First I save `curr->next`, otherwise I lose the rest of the chain. Then I point `curr` back at `prev`, and then both pointers step forward. When `curr` is `NULL`, `prev` is the new head. It is $O(n)$ time and $O(1)$ space."
>
> **Follow-ups:** write it recursively and say that the stack costs $O(n)$; reverse only a section of the chain, or groups of k nodes (the same three moves on a section, see [reversing in groups](/dsa-linked-lists#reverse-groups)); reverse a doubly linked list, where every node swaps its `next` and `prev`.
>
> **Classic mistakes:** overwriting `curr->next` before saving it; returning `head` instead of `prev`, because the old head is now the last node; forgetting that the caller must assign the result back with `head = reverse_chain(head)`.

<Quiz id="q1" />

## One of each in a sorted chain {#lc83}

Practise it on LeetCode: 83. Remove Duplicates from Sorted List.

A singly linked chain is sorted from small to large and may repeat values. Remove nodes so that every value appears once, keeping the first node of each run of equal values, free the removed nodes and return the head. Our example is `2 -> 2 -> 4 -> 7 -> 7 -> 7 -> 9`, which becomes `2 -> 4 -> 7 -> 9`.

### Brute force {#lc83-brute}

Take each node and walk from the head up to it, looking for the same value. If the value was seen before, unlink and free the node. This also works on an unsorted chain, but node number $i$ is compared with the $i - 1$ nodes before it, so the work adds up to $1 + 2 + \dots + (n - 1) = n(n - 1)/2$ comparisons in the worst case, which is $\Theta(n^2)$. On our 7 nodes the program makes 13 comparisons, because the nodes that were already unlinked are no longer on the way. On a chain of 1000 different values it makes 499500. The extra space is $\Theta(1)$.

<details><summary>Brute force program</summary>

```c title="keep_one_brute.c"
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

/* brute force: every node is compared with all the
   nodes already kept; a value seen before is dropped */
struct node *keep_one(struct node *head)
{
    struct node *p = head, *k, *prev = NULL, *next;
    int seen;
    while (p != NULL) {
        next = p->next;
        seen = 0;
        for (k = head; k != p; k = k->next)
            if (k->data == p->data)
                seen = 1;
        if (seen) {
            prev->next = next;     /* drop p */
            free(p);
        } else {
            prev = p;
        }
        p = next;
    }
    return head;
}

int main(void)
{
    int v[] = {2, 2, 4, 7, 7, 7, 9};
    struct node *head = build(v, 7);
    print_list("sorted chain:", head);
    head = keep_one(head);
    print_list("one of each: ", head);
    free_list(head);
    return 0;
}
```

```text output-of="keep_one_brute.c"
sorted chain: 2 2 4 7 7 7 9
one of each:  2 4 7 9
```

</details>

### The key observation {#lc83-idea}

The chain is sorted, so equal values stand next to each other. A duplicate of a node `p` can therefore only be `p->next`, and comparing each node with its successor finds every duplicate.

- If `p->next` has the same value as `p`, unlink it, free it and stay on `p`. Another copy may follow, as in `7 7 7`.
- If the values differ, move `p` forward.

The rule to remember is that `p` does not move after a deletion. One pass is enough and no extra memory is needed. The head never changes, because the first node of every run is kept, so the function needs no pointer to the head pointer.

### The solution in C {#lc83-code}

In the code, the loop condition checks `p->next != NULL` before the body reads `p->next->data`. The unlinked node is saved in `dup` first, so that `free` can be called after the arrow has been moved past it.

```c id="lc83-core"
/* in a sorted chain keep the first node of every
   run of equal values; returns the head */
struct node *keep_one(struct node *head)
{
    struct node *p = head, *dup;
    while (p != NULL && p->next != NULL) {
        if (p->next->data == p->data) {
            dup = p->next;
            p->next = dup->next;   /* unlink the copy */
            free(dup);
        } else {
            p = p->next;           /* differs: move on */
        }
    }
    return head;
}
```

<details><summary>Full program</summary>

```c title="keep_one.c"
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

/* in a sorted chain keep the first node of every
   run of equal values; returns the head */
struct node *keep_one(struct node *head)
{
    struct node *p = head, *dup;
    while (p != NULL && p->next != NULL) {
        if (p->next->data == p->data) {
            dup = p->next;
            p->next = dup->next;   /* unlink the copy */
            free(dup);
        } else {
            p = p->next;           /* differs: move on */
        }
    }
    return head;
}

int main(void)
{
    int v[] = {2, 2, 4, 7, 7, 7, 9};
    struct node *head = build(v, 7);
    print_list("sorted chain:", head);
    head = keep_one(head);
    print_list("one of each: ", head);
    free_list(head);
    return 0;
}
```

</details>

```text id="lc83-out" output-of="keep_one.c"
sorted chain: 2 2 4 7 7 7 9
one of each:  2 4 7 9
```

<SeeLink src="verify/see/keep_one.c" output="lc83-out" label="Step through this in See" />

### Trace on our example {#lc83-trace}

The trace runs `keep_one` on `2 -> 2 -> 4 -> 7 -> 7 -> 7 -> 9`.

- Step 1: `p` is the first `2` and `p->next` is also `2`. The copy is unlinked and freed, `p` stays, and the chain is `2 4 7 7 7 9`.
- Step 2: `p` is `2` and its next is `4`. They differ, so `p` moves to `4`.
- Step 3: `p` is `4` and its next is `7`, so `p` moves to the first `7`.
- Step 4: `p` is `7` and its next is `7`. The copy is removed and the chain is `2 4 7 7 9`.
- Step 5: the same again, which leaves `2 4 7 9`. Here `p` staying where it is pays off, because a run of three copies of `7` needs two deletions at the same node.
- Step 6: `p` is `7` and its next is `9`, so `p` moves to `9`.

At the end `p` is `9` and `p->next` is `NULL`, so the loop stops with the chain `2 4 7 9`.

<details><summary>Trace of the run</summary>

```text id="lc83-trace" output-of="keep_one_trace.c"
sorted chain: 2 2 4 7 7 7 9
step 1: p=2 p->next=2 equal, unlink and free it, p stays | chain: 2 4 7 7 7 9
step 2: p=2 p->next=4 differ, p moves on | chain: 2 4 7 7 7 9
step 3: p=4 p->next=7 differ, p moves on | chain: 2 4 7 7 7 9
step 4: p=7 p->next=7 equal, unlink and free it, p stays | chain: 2 4 7 7 9
step 5: p=7 p->next=7 equal, unlink and free it, p stays | chain: 2 4 7 9
step 6: p=7 p->next=9 differ, p moves on | chain: 2 4 7 9
end: p=9 and p->next=NULL
one of each:  2 4 7 9
```

</details>

### Cost and edge cases {#lc83-cost}

Each pass of the loop either removes a node or moves `p` one node forward, and neither can happen more than $n - 1$ times in total. So the loop runs at most $n - 1$ passes, the time is $\Theta(n)$ and the extra space is $\Theta(1)$. On our 7 nodes the solution makes 6 passes, which are the 6 steps of the trace, against 13 comparisons for the brute force. On 1000 different values it makes 999 comparisons against 499500.

Edge cases:

- An empty chain or a single node: the loop condition fails at once and nothing changes.
- All values equal, as in `5 5 5 5 5`: `p` never moves, each pass unlinks one node, and the result is the single node `5`.
- No duplicates, as in `1 2 3 4`: `p` walks to the end and nothing is removed.
- Negative values and zero, as in `-3 -3 0 0 8`: only equality is tested, so the result is `-3 0 8`.
- An unsorted chain such as `2 7 2` is outside the problem, since the two equal values are not neighbours and would both be kept.

> [!NOTE] Interview corner
> **Say aloud:** "The chain is sorted, so equal values are neighbours and I only compare a node with the next one. If they are equal I unlink the next node and stay, because there may be more copies. If they differ I step forward." It is one pass with $O(1)$ extra space.
>
> **Follow-ups:** remove every value that appears more than once and keep none of them (a dummy head and a `prev` pointer, because the head may go); an unsorted chain (a set of values already seen gives expected $O(n)$ time at the price of $O(n)$ space); the same task on an array, with a read index and a write index, as in [two pointers on arrays](/array-problem-patterns#read-write).
>
> **Classic mistakes:** moving `p` forward after unlinking, so that a run of three copies keeps two; reading a node after it has been freed; testing `p->next->data` before checking that `p->next` is not `NULL`.

<Quiz id="q2" />

## Zip two sorted chains into one {#lc21}

Practise it on LeetCode: 21. Merge Two Sorted Lists.

Two singly linked chains are each sorted from small to large. Join all their nodes into one sorted chain by relinking the existing nodes, with no new nodes. When two values are equal, the node of the first chain comes first. Return the head of the result. Our example is `a = 2 -> 5 -> 8 -> 11` and `b = 3 -> 5 -> 9`, which give `2 -> 3 -> 5 -> 5 -> 8 -> 9 -> 11`.

### Brute force {#lc21-brute}

Put the values of both chains into one array, sort the array and build a brand new chain from it. The brute force program sorts by [insertion](/insertion-sort), which shifts every value past the larger values before it, and in the worst case that is $m + n$ values with about $(m + n)^2 / 2$ shifts, so the time is $\Theta((m + n)^2)$. A better sort lowers this to $\Theta((m + n)\log(m + n))$, but the method still allocates every node again and ignores that both inputs are already sorted. On our example it makes 6 shifts, which happens to be the same as the 6 comparisons of the solution. On two chains of 500 nodes whose values interleave, with the first chain holding the even values, it makes 124750 shifts, against 999 comparisons for the solution.

<details><summary>Brute force program</summary>

```c title="zip_sorted_brute.c"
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

/* brute force: put all the values of both chains in one
   array, sort it by insertion, build a new chain */
struct node *zip_sorted(struct node *a,
                        struct node *b)
{
    int *all, n = 0, i, j, key;
    struct node *p, *z;
    for (p = a; p != NULL; p = p->next)
        n++;
    for (p = b; p != NULL; p = p->next)
        n++;
    if (n == 0)
        return NULL;
    all = malloc(sizeof *all * (size_t)n);
    if (all == NULL)
        exit(1);
    for (i = 0, p = a; p != NULL; p = p->next)
        all[i++] = p->data;
    for (p = b; p != NULL; p = p->next)
        all[i++] = p->data;
    for (i = 1; i < n; i++) {
        key = all[i];
        for (j = i - 1; j >= 0 && all[j] > key; j--)
            all[j + 1] = all[j];
        all[j + 1] = key;
    }
    z = build(all, n);
    free(all);
    return z;
}

int main(void)
{
    int va[] = {2, 5, 8, 11}, vb[] = {3, 5, 9};
    struct node *a = build(va, 4), *b = build(vb, 3), *z;
    print_list("chain a:", a);
    print_list("chain b:", b);
    z = zip_sorted(a, b);
    print_list("zipped: ", z);
    free_list(z);
    free_list(a);
    free_list(b);
    return 0;
}
```

```text output-of="zip_sorted_brute.c"
chain a: 2 5 8 11
chain b: 3 5 9
zipped:  2 3 5 5 8 9 11
```

</details>

### The key observation {#lc21-idea}

Both chains are sorted, so the smallest node that is still unplaced is always one of the two front nodes. Compare the two fronts, take the smaller one and step forward in the chain it came from. Repeat until one chain is empty. The rest of the other chain is already in order, so it is attached with a single assignment.

A dummy node in front of the result removes the question of which node is first: `tail` starts at the dummy, every taken node is appended after `tail`, and the answer is `dummy.next`. Comparing with `<=` takes the node of `a` when the values are equal, so equal values keep their original order. A merge with this property is called stable.

### The solution in C {#lc21-code}

The function keeps `a` and `b` as the unplaced fronts and `tail` as the last node of the result. The dummy node lives in the stack frame of the function, which is fine because only `dummy.next` is returned.

```c id="lc21-core"
/* merges two sorted chains into one, reusing the nodes;
   on equal values the node of a goes first */
struct node *zip_sorted(struct node *a,
                        struct node *b)
{
    struct node dummy;
    struct node *tail = &dummy;
    dummy.next = NULL;
    while (a != NULL && b != NULL) {
        if (a->data <= b->data) {
            tail->next = a;
            a = a->next;
        } else {
            tail->next = b;
            b = b->next;
        }
        tail = tail->next;
    }
    tail->next = (a != NULL) ? a : b;   /* the rest, at once */
    return dummy.next;
}
```

<details><summary>Full program</summary>

```c title="zip_sorted.c"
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

/* merges two sorted chains into one, reusing the nodes;
   on equal values the node of a goes first */
struct node *zip_sorted(struct node *a,
                        struct node *b)
{
    struct node dummy;
    struct node *tail = &dummy;
    dummy.next = NULL;
    while (a != NULL && b != NULL) {
        if (a->data <= b->data) {
            tail->next = a;
            a = a->next;
        } else {
            tail->next = b;
            b = b->next;
        }
        tail = tail->next;
    }
    tail->next = (a != NULL) ? a : b;   /* the rest, at once */
    return dummy.next;
}

int main(void)
{
    int va[] = {2, 5, 8, 11}, vb[] = {3, 5, 9};
    struct node *a = build(va, 4), *b = build(vb, 3), *z;
    print_list("chain a:", a);
    print_list("chain b:", b);
    z = zip_sorted(a, b);
    print_list("zipped: ", z);
    free_list(z);
    return 0;
}
```

</details>

```text id="lc21-out" output-of="zip_sorted.c"
chain a: 2 5 8 11
chain b: 3 5 9
zipped:  2 3 5 5 8 9 11
```

<SeeLink src="verify/see/zip_sorted.c" output="lc21-out" label="Step through this in See" />

### Trace on our example {#lc21-trace}

The trace merges `a = 2 -> 5 -> 8 -> 11` and `b = 3 -> 5 -> 9`.

- Step 1: the fronts are `2` and `3`. The `2` is smaller and comes from `a`, so the result is `2`.
- Step 2: the fronts are `5` and `3`. The `3` comes from `b`, giving `2 3`.
- Step 3: the fronts are `5` and `5`. They are equal, so the node of `a` goes first, giving `2 3 5`.
- Step 4: now the front of `a` is `8` and the front of `b` is the other `5`, which is taken: `2 3 5 5`.
- Step 5: the fronts are `8` and `9`, so `8` is taken, giving `2 3 5 5 8`.
- Step 6: the fronts are `11` and `9`, so `9` is taken and `b` is empty.

The loop stops, and the rest of `a`, which is the single node `11`, is attached at once. The result is `2 3 5 5 8 9 11`, built with `6` comparisons.

<details><summary>Trace of the run</summary>

```text id="lc21-trace" output-of="zip_sorted_trace.c"
chain a: 2 5 8 11
chain b: 3 5 9
step 1: a=2 b=3, take 2 from a | zipped: 2 | a left: 5 8 11 | b left: 3 5 9
step 2: a=5 b=3, take 3 from b | zipped: 2 3 | a left: 5 8 11 | b left: 5 9
step 3: a=5 b=5, take 5 from a | zipped: 2 3 5 | a left: 8 11 | b left: 5 9
step 4: a=8 b=5, take 5 from b | zipped: 2 3 5 5 | a left: 8 11 | b left: 9
step 5: a=8 b=9, take 8 from a | zipped: 2 3 5 5 8 | a left: 11 | b left: 9
step 6: a=11 b=9, take 9 from b | zipped: 2 3 5 5 8 9 | a left: 11 | b left: -
one chain is empty: attach the rest at once | zipped: 2 3 5 5 8 9 11
zipped:  2 3 5 5 8 9 11
```

</details>

### Cost and edge cases {#lc21-cost}

Every comparison places one node in the result, and the loop ends when one chain is empty, so there are at most $m + n - 1$ comparisons. The final assignment is constant work. The time is $\Theta(m + n)$ and the extra space is $\Theta(1)$, because only pointers are rearranged. On two chains of 500 nodes the loop makes 999 comparisons, the largest possible number, which is $500 + 500 - 1$.

Edge cases:

- One chain empty: the loop does not run and the other chain is returned unchanged. Both empty gives `NULL`.
- All values of `a` smaller than all values of `b`: `a` is placed first, one comparison per node of `a`, and then `b` is attached whole.
- Equal values across the chains: the `<=` keeps the node of `a` first.
- Duplicates inside one chain and negative values need no special handling, because only comparisons are used.

> [!NOTE] Interview corner
> **Say aloud:** "Both lists are sorted, so the next node of the answer is one of the two fronts. I use a dummy node and a `tail` pointer, append the smaller front each time and advance that list. When one list runs out I attach the other one in a single step. It is $O(m + n)$ time and $O(1)$ extra space, and it is stable because I use `<=`."
>
> **Follow-ups:** the recursive version (clean but the stack grows to $O(m + n)$); merging k sorted lists (repeat this merge, or keep the k fronts in a heap); using the function as the merge step of [merge sort on a list](/dsa-linked-lists#merge-sort).
>
> **Classic mistakes:** forgetting the dummy node and special-casing the head; using `<` and losing stability; walking the leftover chain node by node when one assignment is enough; returning `dummy` instead of `dummy.next`.

<Quiz id="q3" />

## What the three loops have in common {#common}

Each of the three problems comes down to a short loop over `next` pointers with a simple rule about when to stop. In the reversal, the rule is to save the rest before an arrow is turned. In the duplicate removal, a node stays in place as long as its successor is a copy. In the merge, the smaller of the two fronts is always the next node of the answer.

All three run in linear time and constant extra space, while the brute force versions needed $\Theta(n)$ extra memory or quadratic time. The same moves return in harder list problems. Reversal of a section is the heart of palindrome checks, and the merge is the combining step of sorting a list. The next chapter moves the two pointers along the chain at different speeds, which finds the middle node and tests for a cycle.

<Quiz id="q4" />
