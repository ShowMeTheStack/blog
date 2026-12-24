---
title: "Linked Lists, Round 2, 11: Splicing One List into Another"
slug: "linked-lists-problems-11"
date: "2026-12-24"
updated: "2026-12-24"
description: "How to cut a stretch of nodes out of one linked list and put a whole second list in its place by rewiring two pointers, with a dummy node so that the head, the tail and an empty second list need no special code."
tags: [data-structures, algorithms, interview-problems, linked-lists, c]
series: "Data Structures and Algorithms"
series_order: 225
teaches: [lc1669-merge-in-between-linked-lists]
mentions: [linked-sparse-representation]
prerequisites: [sparse-matrices-and-polynomials, linked-lists-problems-10]
merged_from: []
---

The [earlier list chapters](/dsa-linked-lists) rest on one habit: a node can be reached only by walking from the head, so every change to a list starts with finding the node just before the place that changes. Inserting after a node and unlinking the node after a node take two pointer writes each, once that earlier node is in hand. A [dummy node in front of the head](/introduction-to-linked-lists#sentinel) makes the habit work for position 0 as well, because even the first node then has a node before it. The chapter on [reversing a sub-list](/linked-lists-problems-6#lc92) used the same three landmarks that appear here: the node before a range, the range itself, and the node after it.

This chapter has one problem, and it is a longer one than usual. Two lists are given, and a range of positions in the first is replaced by the whole second list. We take the general form, in which the range may start at the head, may end at the last node, and the second list may be empty.

## Splice one chain into another {#lc1669}

Practise it on LeetCode: 1669. Merge In Between Linked Lists.

Let `a` and `b` be two singly linked lists, and let `lo` and `hi` be two positions in `a`, counted from 0, with `lo <= hi` and `hi` smaller than the length of `a`. Remove the nodes of `a` at positions `lo`, `lo + 1`, ..., `hi`, and put the whole of `b` in their place. The result is the nodes of `a` before `lo`, then all of `b`, then the nodes of `a` after `hi`. The nodes of `b` are reused, not copied, and the removed nodes are freed.

Our example is `a` = 4, 8, 15, 16, 23, 42 with `lo` = 2 and `hi` = 3, and `b` = 70, 71, 72. Positions 2 and 3 hold 15 and 16. They go, and the three nodes of `b` take their place, so the answer is 4, 8, 70, 71, 72, 23, 42.

The version on LeetCode promises that the range lies strictly inside `a` and that `b` is not empty. Our version allows `lo` to be 0, which changes the head, `hi` to be the last position, which makes `b` the new tail, and `b` to be empty, which turns the operation into a plain cut. The dummy node below handles all of these at no extra cost.

### Brute force {#lc1669-brute}

Two tools from the chapter on [inserting and deleting at a position](/introduction-to-linked-lists#insert-position) are enough to solve the problem. Delete the node at position `lo`, and do that `hi - lo + 1` times, because after each deletion the next doomed node slides into position `lo`. Then insert a copy of each value of `b` at positions `lo`, `lo + 1`, `lo + 2`, and so on, and free `b`. The program below does exactly this, and it prints the expected chain.

The cost lies in the walking. Each call to `delete_at` or `insert_at` starts at the head and hops to the node before the position, which is `pos - 1` hops. On our example the two deletions walk 1 hop each, and the three insertions at positions 2, 3 and 4 walk 1, 2 and 3 hops, which is 8 hops in all. For two lists of 10,000 nodes with the range from position 1 to position 9998, the deletions walk nothing but the insertions walk 0, 1, 2, ..., 9999 hops, a total of 49,995,000. The sum of the first `m` numbers grows like $m^2$, so the brute force is quadratic in the length of `b`. It also makes `m` new nodes with `malloc` and copies the values, although the nodes of `b` already exist.

<details><summary>Brute force program</summary>

```c title="splice_list_brute.c"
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

/* removes the node at position pos (from 0), walking
   from the head each time; returns the head */
struct node *delete_at(struct node *head, int pos)
{
    struct node *p = head, *q;
    int i;
    if (pos == 0) {
        q = head->next;
        free(head);
        return q;
    }
    for (i = 0; i < pos - 1; i++)
        p = p->next;
    q = p->next;
    p->next = q->next;
    free(q);
    return head;
}

/* inserts a new node with value x at position pos,
   walking from the head each time; returns the head */
struct node *insert_at(struct node *head, int pos, int x)
{
    struct node *p = head, *c = malloc(sizeof *c);
    int i;
    if (c == NULL)
        exit(1);
    c->data = x;
    if (pos == 0) {
        c->next = head;
        return c;
    }
    for (i = 0; i < pos - 1; i++)
        p = p->next;
    c->next = p->next;
    p->next = c;
    return head;
}

/* brute force: delete position lo, hi - lo + 1 times,
   then insert copies of b's values one by one at
   positions lo, lo + 1, ...; every call walks from
   the head; b is freed */
struct node *splice_list_brute(struct node *a, int lo,
                               int hi, struct node *b)
{
    struct node *p;
    int i, pos = lo;
    for (i = lo; i <= hi; i++)
        a = delete_at(a, lo);
    for (p = b; p != NULL; p = p->next)
        a = insert_at(a, pos++, p->data);
    free_list(b);
    return a;
}

int main(void)
{
    int va[] = {4, 8, 15, 16, 23, 42};
    int vb[] = {70, 71, 72};
    struct node *a = build(va, 6), *b = build(vb, 3);
    print_list("chain a:", a);
    print_list("chain b:", b);
    a = splice_list_brute(a, 2, 3, b);
    print_list("spliced:", a);
    free_list(a);
    return 0;
}
```

```text output-of="splice_list_brute.c"
chain a: 4 8 15 16 23 42
chain b: 70 71 72
spliced: 4 8 70 71 72 23 42
```

</details>

### The key observation {#lc1669-idea}

The brute force walks again and again because it forgets where it was. Look at what the answer needs from `a`. Only two nodes of `a` matter: `prev`, the node before position `lo`, and `p`, the node after position `hi`. Everything before `prev` and everything from `p` onwards stays untouched. The picture is a chain with a gap, and `b` is a ready-made chain that fits into the gap.

One walk from the dummy node finds `prev` after `lo` hops. Continuing from `prev->next`, the walk passes over positions `lo` to `hi`, frees each node, and stops on `p`. Then the tail of `b` is found once by walking to the node whose `next` is NULL. Two pointer writes finish the job: `prev->next = b` and `tail->next = p`. No node is moved and no node is created.

Three situations need a sentence each. If `lo` is 0, `prev` is the dummy node, so the first write changes `dummy.next` and the function returns `dummy.next` as the new head. If `hi` is the last position, `p` is NULL, and the second write makes `tail->next` NULL, which is what the end of a list should hold. If `b` is empty there is no tail, and the two writes shrink to one: `prev->next = p`.

<Quiz id="q1" />

### The solution in C {#lc1669-code}

The function keeps a `struct node` called `dummy` on the stack, not a pointer, so no allocation is needed. The first part of the code finds `prev`, frees the range and leaves `p` on the node after the range.

```c id="lc1669-core"
/* removes the nodes of a at positions lo..hi (counted
   from 0, 0 <= lo <= hi < length) and puts the whole
   chain b in their place; b's nodes are reused;
   returns the head of the result */
struct node *splice_list(struct node *a, int lo,
                         int hi, struct node *b)
{
    struct node dummy, *prev = &dummy, *p, *q, *tail;
    int i;
    dummy.next = a;
    for (i = 0; i < lo; i++)      /* node before lo */
        prev = prev->next;
    p = prev->next;
    for (i = lo; i <= hi; i++) {  /* free lo..hi */
        q = p->next;
        free(p);
        p = q;
    }                             /* p: after hi */
```

The walk starts at `dummy`, not at `a`, so after `lo` hops `prev` is the node at position `lo - 1`, or the dummy itself when `lo` is 0. The first loop of the second kind frees a node only after reading its `next` into `q`, because the memory of a freed node must not be read. When it ends, `p` points to the node after position `hi`, or to NULL.

The second part handles `b`.

```c id="lc1669-core-b"
    if (b == NULL) {
        prev->next = p;           /* nothing to add */
        return dummy.next;
    }
    tail = b;
    while (tail->next != NULL)    /* last node of b */
        tail = tail->next;
    prev->next = b;               /* splice b in */
    tail->next = p;
    return dummy.next;
}
```

If `b` is empty, the early return closes the gap with `prev->next = p`. Otherwise the `while` loop walks to the last node of `b`, and the two writes at the end splice `b` in. The return value is `dummy.next`, which is `a` unless the range started at position 0. The complete program with `main` is in the Full program box below.


<details><summary>Full program</summary>

```c title="splice_list.c"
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

/* removes the nodes of a at positions lo..hi (counted
   from 0, 0 <= lo <= hi < length) and puts the whole
   chain b in their place; b's nodes are reused;
   returns the head of the result */
struct node *splice_list(struct node *a, int lo,
                         int hi, struct node *b)
{
    struct node dummy, *prev = &dummy, *p, *q, *tail;
    int i;
    dummy.next = a;
    for (i = 0; i < lo; i++)      /* node before lo */
        prev = prev->next;
    p = prev->next;
    for (i = lo; i <= hi; i++) {  /* free lo..hi */
        q = p->next;
        free(p);
        p = q;
    }                             /* p: after hi */
    if (b == NULL) {
        prev->next = p;           /* nothing to add */
        return dummy.next;
    }
    tail = b;
    while (tail->next != NULL)    /* last node of b */
        tail = tail->next;
    prev->next = b;               /* splice b in */
    tail->next = p;
    return dummy.next;
}

int main(void)
{
    int va[] = {4, 8, 15, 16, 23, 42};
    int vb[] = {70, 71, 72};
    struct node *a = build(va, 6), *b = build(vb, 3);
    print_list("chain a:", a);
    print_list("chain b:", b);
    a = splice_list(a, 2, 3, b);
    print_list("spliced:", a);
    free_list(a);
    return 0;
}
```

</details>

```text id="lc1669-out" output-of="splice_list.c"
chain a: 4 8 15 16 23 42
chain b: 70 71 72
spliced: 4 8 70 71 72 23 42
```

<SeeLink src="verify/see/splice_list.c" output="lc1669-out" label="Step through this in See" />

<Quiz id="q2" />

### Trace on our example {#lc1669-trace}

Here is the run on our example, step by step. The dummy node is in front of 4, so `dummy.next` is 4 and `prev` starts on the dummy.

- The first loop runs for `i` = 0 and `i` = 1, and `prev` moves to the node holding 4 and then to the node holding 8. With `lo` = 2 the loop ran 2 times, and `prev` stands just before position 2.
- `p` is set to `prev->next`, the node holding 15 at position 2.
- The second loop runs for `i` = 2 and `i` = 3. It frees 15 and moves `p` to 16, then frees 16 and moves `p` to 23. The range had `hi - lo + 1` = 2 nodes. At this moment the chain is cut: 8 still points to a freed node, and nothing may read through that pointer.
- `b` is not empty, so `tail` starts at 70 and walks to 71 and then to 72, where `next` is NULL.
- The first write, `prev->next = 70`, repairs the pointer of 8. The second write, `72->next = 23`, joins the end of `b` to the rest of `a`.

The last trace line shows the chain 4, 8, 70, 71, 72, 23, 42, which agrees with the brute force. The count of hops is 2 for `prev`, 2 for the frees and 2 for the tail walk, which is 6, against 8 for the brute force on this small example.

<Quiz id="q3" />

<details><summary>Trace of the run</summary>

```text id="lc1669-trace" output-of="splice_list_trace.c"
chain a: 4 8 15 16 23 42
chain b: 70 71 72
start: prev=dummy (dummy.next = 4)
walk: i=0 prev=4
walk: i=1 prev=8
before lo: prev=8, p=15 (position 2)
free: i=2 free 15, p=16
free: i=3 free 16, p=23
after hi: p=23
tail walk: tail=70
tail walk: tail=71
tail walk: tail=72
splice: prev->next = 70
splice: 72->next = 23 | chain: 4 8 70 71 72 23 42
spliced: 4 8 70 71 72 23 42
```

</details>

### Cost and edge cases {#lc1669-cost}

**Time.** The solution makes `lo` hops to reach `prev`, then `hi - lo + 1` steps to free the range, then `m - 1` hops to the tail of `b`, where `m` is the length of `b`, and then 2 writes. Adding up, $lo + (hi - lo + 1) + (m - 1) = hi + m$ steps. Because `hi` is below the length `n` of `a`, this is at most $n + m$, so the time is $\Theta(hi + m)$ and in the worst case $\Theta(n + m)$. On the two lists of 10,000 nodes mentioned earlier the walk is 1 + 9998 + 9999 = 19,998 steps, compared with 49,995,000 for the brute force.

**Space.** The function uses `dummy`, `prev`, `p`, `q`, `tail` and `i`, a fixed number of variables, so the extra space is $\Theta(1)$. It calls neither `malloc` nor a copy, and it frees exactly the removed nodes.

**Edge cases.** The five results below come from the same function and show that no special code is needed.

- The range starts at the head: positions 0 to 1 with the same `b` give 70, 71, 72, 15, 16, 23, 42. Here `prev` is the dummy, and the new head is 70.
- The range reaches the end: positions 4 to 5 give 4, 8, 15, 16, 70, 71, 72. Here `p` is NULL, and the last node of `b` becomes the tail of the result.
- The range is the whole list: positions 0 to 5 give 70, 71, 72, which is `b` itself.
- `b` is empty: positions 2 to 3 give 4, 8, 23, 42, a plain cut.
- A list of one node: `a` = 7 with positions 0 to 0 and `b` = 1, 2 gives 1, 2.

Repeated values and negative values change nothing, because the code never compares values. It follows positions and pointers only.

<Quiz id="q4" />

> [!NOTE] Interview corner
> **Say aloud.** "I put a dummy node in front of the list so that the head needs no special case. One walk finds the node before position `lo`. Continuing the walk, I free positions `lo` to `hi`, which leaves me on the node after `hi`. I find the tail of `b` once and make two pointer writes. The time is linear in the two lengths, the extra space is constant, and the nodes of `b` are reused."
>
> **Usual follow-ups.** What if `lo` is 0? The dummy's `next` is rewritten, and the function returns `dummy.next`. What if `hi` is the last node? Then `p` is NULL, and the tail of `b` ends the list. What if `b` is empty? Then `prev->next = p` is the only write. What if you are given pointers to the two boundary nodes instead of positions? Then the first walk is not needed, although the node after `hi` still has to be read. What changes for a doubly linked list? The `prev` fields need updates as well, so the splice makes four writes instead of two. Why not call `insert_at` in a loop? Each call walks from the head, which makes it quadratic, and it copies nodes that already exist. Can the walk to the tail of `b` be avoided? Only when the caller supplies the tail, because otherwise there is no way to find the last node without visiting every node.
>
> **Classic mistakes.** Walking `lo` hops from the head instead of from the dummy, which stops on position `lo` and not on the node before it. Calling `free(p)` before reading `p->next`. Writing `prev->next = b` but forgetting `tail->next = p`, which loses the rest of `a`. Returning `a` instead of `dummy.next`, which is wrong when `lo` is 0. Freeing `hi - lo` nodes instead of `hi - lo + 1`, since both ends of the range are included.

## What carries over to other list problems {#carry}

Splicing is the same surgery as inserting or deleting, applied to a whole range at once. The steps are always the same: find the node before the change, hold on to the node after it, and rewrite as few pointers as possible. A dummy node removes the head as a special case, and a walk that continues instead of restarting keeps the cost linear. A good exercise is the inverse operation, which cuts out positions `lo` to `hi` and returns them as a separate list instead of freeing them. A second exercise is to do the whole splice on a doubly linked list and count the pointer writes.

<Quiz id="q5" />
