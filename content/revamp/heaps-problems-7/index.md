---
title: "Heaps, Round 2, 7: Merging K Sorted Lists"
slug: "heaps-problems-7"
date: "2026-12-24"
updated: "2026-12-24"
description: "Merging k sorted linked lists into one sorted list with a min-heap that holds the front node of every list. The chapter shows why the brute force is slow, builds the heap of node pointers, traces a run on three lists and works out the cost."
tags: [data-structures, algorithms, interview-problems, heaps, c]
series: "Data Structures and Algorithms"
series_order: 274
teaches: [lc23-merge-k-sorted-lists]
mentions: [top-k-with-min-heap, k-way-merge]
prerequisites: [heaps-priority-queues-and-heapsort, heaps-problems-6]
merged_from: []
---

A [min-heap](/heaps-priority-queues-and-heapsort#binary-heap) gives the smallest of its values at the root in constant time and repairs itself in $O(\log n)$ time after a change. The [chapter on heaps](/heaps-priority-queues-and-heapsort#k-way-merge) used this to merge several sorted lists, and the [previous problem chapter](/heaps-problems-6#lc1353) used a heap of end days to pick the open event that finishes first. This chapter takes the merge of k sorted linked lists as a full problem, from the brute force to the interview answer.

Merging two sorted lists is easy: compare the two front nodes, take the smaller one and move on in its list. With k lists the same idea needs the smallest of k front nodes again and again, and after each step only one of the fronts changes. A heap of the k fronts answers exactly that question.

## Merge k sorted lists into one {#lc23}

Practise it on LeetCode: 23. Merge k Sorted Lists.

Three lists are sorted in increasing order. List A is 1, 4, 9, list B is 2, 6, and list C is 3, 5, 7, 8. Join them into one sorted list, 1, 2, 3, 4, 5, 6, 7, 8, 9, by re-linking the existing nodes. A list may also be empty, and k may be 0.

The lists have 9 nodes in total. Write $N$ for that total and $k$ for the number of lists, so here $N = 9$ and $k = 3$. The answer is the sequence of all $N$ values in order, and the question is how much work it takes to find it.

### Brute force {#lc23-brute}

The simplest method builds the answer one node at a time. For every position of the output, look at the front node of each of the $k$ lists and take the smallest. The lists shrink from the front as nodes are taken. This is correct, and it makes $k$ looks for each of the $N$ nodes, so the cost is $N \times k$ looks. For our example that is 9 × 3 = 27 looks.

The cost grows quickly with $k$. With 1,000 lists of 1,000 nodes each, $N$ is 1,000,000 and the brute force makes 1,000,000 × 1,000 = 1,000,000,000 looks. Most of those looks repeat work: between two steps only one front node changed, but the loop compares all of them again.

<details><summary>Brute force program</summary>

```c title="merge_k_brute.c"
#include <stdio.h>

struct node {
    int val;
    struct node *next;
};

/* Brute force: for every output node, look at
   the head of all k lists and take the smallest.
   The lists array is used up as cursors. */
struct node *merge_k_brute(struct node *lists[],
                           int k)
{
    struct node head, *tail = &head, *x;
    int i, best;
    head.next = NULL;
    for (;;) {
        best = -1;
        for (i = 0; i < k; i++)
            if (lists[i] != NULL &&
                (best < 0 ||
                 lists[i]->val < lists[best]->val))
                best = i;
        if (best < 0)
            break;
        x = lists[best];
        lists[best] = x->next;
        tail->next = x;
        tail = x;
    }
    tail->next = NULL;
    return head.next;
}

struct node *build(const int v[], int n,
                   struct node pool[])
{
    int i;
    for (i = 0; i < n; i++) {
        pool[i].val = v[i];
        pool[i].next = i + 1 < n ?
                       &pool[i + 1] : NULL;
    }
    return n > 0 ? &pool[0] : NULL;
}

int main(void)
{
    int v0[] = {1, 4, 9}, v1[] = {2, 6}, v2[] = {3, 5, 7, 8};
    struct node pool[9], *lists[3], *res, *p;
    lists[0] = build(v0, 3, pool);
    lists[1] = build(v1, 2, pool + 3);
    lists[2] = build(v2, 4, pool + 5);
    res = merge_k_brute(lists, 3);
    printf("merged:");
    for (p = res; p != NULL; p = p->next)
        printf(" %d", p->val);
    printf("\n");
    return 0;
}
```

```text output-of="merge_k_brute.c"
merged: 1 2 3 4 5 6 7 8 9
```

</details>

<Quiz id="q1" />

### The key observation {#lc23-idea}

Say it the way an interviewer would like to hear it: "At every step I need the smallest of the k front nodes. Only one front changes per step, because I take one node and its successor becomes the new front of that list. A min-heap holds the fronts, gives the smallest in constant time and costs $O(\log k)$ to repair after the change."

Three design points follow from this.

- The heap stores pointers to nodes, ordered by the `val` field. A heap never holds more than one node of each list, so its size is at most $k$ however long the lists are.
- Taking a node and replacing it by its successor is a change of the root. The code overwrites the root with the successor and sifts it down, which is cheaper than a removal followed by an insertion. When the list has no successor, the last heap entry moves to the root and the heap shrinks by one.
- A dummy head node and a `tail` pointer build the output. The first real node is appended in the same way as every other node, so no special case is needed for the first node.

<Quiz id="q3" />

### The solution in C {#lc23-code}

The heap is an array of node pointers `h`, and its order is decided by `h[i]->val`. A [min-heap](/heaps-priority-queues-and-heapsort#sift-up) needs two repair functions. `sift_up` moves a new entry towards the root while its parent is larger.

```c id="lc23-up-core"
/* Min-heap of node pointers, ordered by val:
   the root h[0] is the smallest head. */
void sift_up(struct node *h[], int i)
{
    int p;
    struct node *t;
    while (i > 0) {
        p = (i - 1) / 2;
        if (h[p]->val <= h[i]->val)
            break;
        t = h[p];
        h[p] = h[i];
        h[i] = t;
        i = p;
    }
}
```

`sift_down` moves an entry at index `i` towards the leaves. It picks the smaller child (the line with `c++` switches to the right child when that one is smaller), stops if the entry is not larger than that child, and swaps otherwise.

```c id="lc23-down-core"
void sift_down(struct node *h[], int n, int i)
{
    int c;
    struct node *t;
    for (;;) {
        c = 2 * i + 1;
        if (c >= n)
            break;
        if (c + 1 < n &&
            h[c + 1]->val < h[c]->val)
            c++;
        if (h[i]->val <= h[c]->val)
            break;
        t = h[i];
        h[i] = h[c];
        h[c] = t;
        i = c;
    }
}
```

`merge_k` first puts the front node of every non-empty list into the heap. Each insertion places the new entry at index `m` and calls `sift_up`, so the heap order holds after every insertion. Empty lists are skipped, because a null pointer in the heap would be dereferenced by the comparisons.

```c id="lc23-core"
/* Merges the k sorted lists into one sorted
   list, re-linking the same nodes.
   h is a work array with room for k pointers. */
struct node *merge_k(struct node *lists[],
                     int k, struct node *h[])
{
    struct node head, *tail = &head, *x;
    int m = 0, i;
    head.next = NULL;
    for (i = 0; i < k; i++) {
        if (lists[i] != NULL) {
            h[m] = lists[i];
            sift_up(h, m);
            m++;
        }
    }
```

The main loop takes the root, appends it to the output and refills the root. If the node has a successor, the successor takes the root's place. Otherwise that list is finished: the last entry of the heap moves to the root and `m` decreases. Either way the root may now be too large, so `sift_down` restores the order. The loop ends when the heap is empty, and the final `tail->next = NULL` closes the output list.

```c id="lc23-loop-core"
    while (m > 0) {
        x = h[0];
        tail->next = x;
        tail = x;
        if (x->next != NULL) {
            h[0] = x->next;
        } else {
            m--;
            h[0] = h[m];
        }
        sift_down(h, m, 0);
    }
    tail->next = NULL;
    return head.next;
}
```

The other parts of the program, `build` and `main`, create the example lists and print the result; they are in the Full program box.

<Quiz id="q4" />

<details><summary>Full program</summary>

```c title="merge_k.c"
#include <stdio.h>

struct node {
    int val;
    struct node *next;
};

/* Min-heap of node pointers, ordered by val:
   the root h[0] is the smallest head. */
void sift_up(struct node *h[], int i)
{
    int p;
    struct node *t;
    while (i > 0) {
        p = (i - 1) / 2;
        if (h[p]->val <= h[i]->val)
            break;
        t = h[p];
        h[p] = h[i];
        h[i] = t;
        i = p;
    }
}

void sift_down(struct node *h[], int n, int i)
{
    int c;
    struct node *t;
    for (;;) {
        c = 2 * i + 1;
        if (c >= n)
            break;
        if (c + 1 < n &&
            h[c + 1]->val < h[c]->val)
            c++;
        if (h[i]->val <= h[c]->val)
            break;
        t = h[i];
        h[i] = h[c];
        h[c] = t;
        i = c;
    }
}

/* Merges the k sorted lists into one sorted
   list, re-linking the same nodes.
   h is a work array with room for k pointers. */
struct node *merge_k(struct node *lists[],
                     int k, struct node *h[])
{
    struct node head, *tail = &head, *x;
    int m = 0, i;
    head.next = NULL;
    for (i = 0; i < k; i++) {
        if (lists[i] != NULL) {
            h[m] = lists[i];
            sift_up(h, m);
            m++;
        }
    }
    while (m > 0) {
        x = h[0];
        tail->next = x;
        tail = x;
        if (x->next != NULL) {
            h[0] = x->next;
        } else {
            m--;
            h[0] = h[m];
        }
        sift_down(h, m, 0);
    }
    tail->next = NULL;
    return head.next;
}

/* builds a list of the n values in v, using the
   nodes pool[0..n-1] */
struct node *build(const int v[], int n,
                   struct node pool[])
{
    int i;
    for (i = 0; i < n; i++) {
        pool[i].val = v[i];
        pool[i].next = i + 1 < n ?
                       &pool[i + 1] : NULL;
    }
    return n > 0 ? &pool[0] : NULL;
}

int main(void)
{
    int v0[] = {1, 4, 9}, v1[] = {2, 6}, v2[] = {3, 5, 7, 8};
    struct node pool[9], *lists[3], *h[3], *res, *p;
    lists[0] = build(v0, 3, pool);
    lists[1] = build(v1, 2, pool + 3);
    lists[2] = build(v2, 4, pool + 5);
    res = merge_k(lists, 3, h);
    printf("merged:");
    for (p = res; p != NULL; p = p->next)
        printf(" %d", p->val);
    printf("\n");
    return 0;
}
```

</details>

```text id="lc23-out" output-of="merge_k.c"
merged: 1 2 3 4 5 6 7 8 9
```

<SeeLink src="verify/see/merge_k.c" output="lc23-out" label="Step through this in See" />

### Trace on our example {#lc23-trace}

The trace prints the heap contents after every step, starting with the three insertions. The heap is written as the array `h`, so the first number is the root.

The three fronts are 1, 2 and 3, and the heap is [1 2 3]. In step 1 the root 1 goes to the output. List A continues with 4, which replaces the root; the array is [4 2 3] and `sift_down` swaps 4 with its smaller child 2, which gives [2 4 3]. In step 2 the root 2 leaves, list B continues with 6, and the heap becomes [3 4 6]. Step 3 outputs 3, list C continues with 5, and the heap is [4 5 6]. Steps 4 and 5 output 4 and 5; the heaps are [5 9 6] and [6 9 7].

Step 6 outputs 6, and list B has no node after it. The last entry 7 moves to the root, `m` falls to 2, and the heap is [7 9]. Step 7 outputs 7 and list C continues with 8, so the heap is [8 9]. Step 8 outputs 8, list C is finished, and the heap is [9] with `m` equal to 1. Step 9 outputs 9, the last list is finished, and `m` is 0. The output is 1 2 3 4 5 6 7 8 9, and the heap held at most 3 entries during the whole run.

<details><summary>Trace of the run</summary>

```text id="lc23-trace" output-of="merge_k_trace.c"
push head 1 of list 0: heap [1], m 1
push head 2 of list 1: heap [1 2], m 2
push head 3 of list 2: heap [1 2 3], m 3
step 1: x = 1 from list 0, output gets 1; list 0 goes on with 4, it replaces the root; heap [2 4 3], m 3
step 2: x = 2 from list 1, output gets 2; list 1 goes on with 6, it replaces the root; heap [3 4 6], m 3
step 3: x = 3 from list 2, output gets 3; list 2 goes on with 5, it replaces the root; heap [4 5 6], m 3
step 4: x = 4 from list 0, output gets 4; list 0 goes on with 9, it replaces the root; heap [5 9 6], m 3
step 5: x = 5 from list 2, output gets 5; list 2 goes on with 7, it replaces the root; heap [6 9 7], m 3
step 6: x = 6 from list 1, output gets 6; list 1 is finished, the last heap entry moves to the root; heap [7 9], m 2
step 7: x = 7 from list 2, output gets 7; list 2 goes on with 8, it replaces the root; heap [8 9], m 2
step 8: x = 8 from list 2, output gets 8; list 2 is finished, the last heap entry moves to the root; heap [9], m 1
step 9: x = 9 from list 0, output gets 9; list 0 is finished, the last heap entry moves to the root; heap [], m 0
done: m is 0, the output list is complete
```

</details>

<Quiz id="q2" />

### Cost and edge cases {#lc23-cost}

**Time.** Every node is taken from the heap once, so the loop runs $N$ times. Each round does one `sift_down` on a heap of at most $k$ entries. A heap of $k$ entries has $\lfloor \log_2 k \rfloor$ levels, so a `sift_down` swaps at most that many times and the cost of one round is $O(\log k)$. The initial insertions cost $O(k \log k)$ in total, and $k \le N$ whenever all lists are non-empty, so the whole merge costs $O(N \log k)$. For our lists the heap has $\lfloor \log_2 3 \rfloor = 1$ level above the leaves, and each `sift_down` swaps at most once.

For 1,000 lists of 1,000 nodes the heap has $\lfloor \log_2 1000 \rfloor = 9$ levels. The merge then needs about 1,000,000 × 9 = 9,000,000 steps, against 1,000,000,000 looks for the brute force, which is more than a hundred times less.

**Space.** The heap holds at most $k$ pointers, so the extra memory is $O(k)$. The nodes are re-linked, and no node is copied.

Edge cases:

- No lists at all ($k = 0$): the heap stays empty, the loop does not run, and the result is the empty list.
- Every list is empty: the setup loop skips all of them and the result is empty.
- One list with a single node, say 7: the heap holds that node, the node is output and the list is finished, so the result is 7.
- Equal values, such as two lists 5, 5 and 5, 5: the comparisons use `<=` and `<`, so equal nodes never loop; the result is 5 5 5 5.
- Negative values and the extreme values of `int`: the code only compares values and never subtracts them, so the smallest and the largest `int` merge correctly.
- Lists of very different lengths: a short list leaves the heap early and the heap shrinks, as list B did in step 6.

> [!NOTE] Interview corner
> **What to say aloud.** "I need the smallest of the k fronts at every step, and only one front changes per step. A min-heap of node pointers, ordered by value, gives me the smallest in constant time and costs $O(\log k)$ to repair. Every node passes through the heap once, so the time is $O(N \log k)$ and the extra space is $O(k)$."
>
> **Usual follow-ups.** Merging the lists one by one into a growing result costs about $O(N k)$ in the worst case, because the early nodes are copied past again and again. Merging the lists in pairs, round after round, also reaches $O(N \log k)$ without a heap, because there are about $\log_2 k$ rounds and each round touches every node once. With arrays instead of lists, the heap entries also carry the index of the list and the position in it. For a stream of lists that is too large for memory, the heap approach reads each list once from the front.
>
> **Classic mistakes.** Putting null pointers of empty lists into the heap; forgetting to move the last entry to the root when a list ends; letting the heap grow to $N$ entries, which turns $O(N \log k)$ into $O(N \log N)$; comparing pointers instead of the `val` fields; and not terminating the output with a null `next`, which can leave a link to an old node.

<Quiz id="q5" />

## One heap entry per list {#one-entry}

Merging $k$ sorted lists needs the smallest of $k$ fronts at every step, and only one front changes between two steps. A min-heap of node pointers, never larger than $k$, answers this in $O(\log k)$ per node, which gives $O(N \log k)$ time and $O(k)$ extra space, against $O(N k)$ for the brute force. The details to get right are skipping empty lists, replacing the root by its successor, moving the last entry to the root when a list ends, and closing the output list with a null pointer. The same pattern of a heap that holds one candidate per source appears in the merging of sorted files and of sorted streams. The next problem chapter keeps the median of a stream with two heaps.
