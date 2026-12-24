---
title: "Linked Lists 4: Deleting a Node Without the Head and Removing the Nth Node from the End"
slug: "linked-lists-problems-4"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two deletions in a singly linked list: removing a node when only that node is known and the head is missing, and removing the n-th node from the end in a single pass. Each comes with the brute force, the key observation, a trace and the interview points."
tags: [data-structures, algorithms, interview-problems, linked-lists, c]
series: "Data Structures and Algorithms"
series_order: 48
teaches: [lc237-delete-node-in-a-linked-list, lc19-remove-nth-node-from-end-of-list]
mentions: [linked-sparse-representation, multivariate-polynomial-node]
prerequisites: [sparse-matrices-and-polynomials, linked-lists-problems-3]
merged_from: []
---

Deleting a node from a singly linked list means changing the `next` field of the node in front of it. The [earlier chapters on linked lists](/dsa-linked-lists) and on [removing every node with a given value](/linked-lists-problems-3#lc203) gave three tools for that job. The first is the predecessor, the node whose `next` must change. The second is a dummy node placed before the head, so that the head has a predecessor like every other node. The third is a pair of pointers kept a fixed distance apart, so that one walk through the list does the work of two. Both problems below are deletions, and each one takes away a different ingredient. In the first, the head is not given, so the predecessor cannot be found. In the second, the head is given but the length is not, and the node to remove is described by its distance from the end.

The first problem is [deleting a node you hold](#lc237), the second is [dropping the n-th node from the end](#lc19).

## Delete a node without the head {#lc237}

Practise it on LeetCode: 237. Delete Node in a Linked List.

You hold a pointer `p` to one node of a singly linked chain. The head of the chain is not available, and `p` is not the last node. Make the chain read as if the value in `p` had been removed, with every other value still in its original order. The function returns nothing, because the caller keeps the head it already has.

Our chain is 12 7 25 3 18, and `p` points at the node holding 25. After the call the chain reads 12 7 3 18. If the function is then called again with the same `p`, which now sits one node before the last, the chain reads 12 7 18.

### Brute force {#lc237-brute}

The deletion from the earlier chapters starts at the head and walks until the node whose `next` is `p`, and then sets that node's `next` to `p->next`. If `p` is the head itself, the new head is `p->next`. In our chain the walk starts on 12, moves once to 7, and finds that the node after 7 is the one holding 25, so it takes one step. In a chain of 10000 nodes the walk can take up to 9999 steps for a single deletion, so the cost is $\Theta(n)$. The program below does exactly this, and it is shown for comparison only. The problem forbids it, because the head is not given.

<details><summary>Brute force program</summary>

```c title="delete_given_brute.c"
#include <stdio.h>

struct node {
    int val;
    struct node *next;
};

/* The ordinary deletion, which needs the head: walk
   to the node just before p and unlink p itself.
   Returns the (possibly new) head. O(n). */
struct node *delete_with_head(struct node *head,
                              struct node *p)
{
    struct node *q;

    if (head == p)
        return head->next;
    for (q = head; q->next != p; q = q->next)
        ;
    q->next = p->next;
    return head;
}

static void show(const struct node *p)
{
    for (; p != NULL; p = p->next)
        printf("%d ", p->val);
    printf("\n");
}

static struct node pool[5] = {
    {12, &pool[1]}, {7, &pool[2]}, {25, &pool[3]},
    {3, &pool[4]}, {18, NULL}
};

int main(void)
{
    struct node *head = &pool[0];

    show(head);
    head = delete_with_head(head, &pool[2]);   /* 25 */
    show(head);
    head = delete_with_head(head, &pool[3]);   /* 3 */
    show(head);
    return 0;
}
```

```text output-of="delete_given_brute.c"
12 7 25 3 18 
12 7 3 18 
12 7 18 
```

</details>

### The key observation {#lc237-idea}

Nobody that we can reach points at `p`, so `p` cannot be unlinked. The node after `p` can be reached, though, and its value is exactly what the chain should show in the place where `p` sits. So the function copies the value of the next node into `p` and unlinks the next node by setting `p->next` to `p->next->next`. Reading the chain from the head, the values are the same as if 25 had been removed: 12 7 3 18. Two assignments do the whole job, and no walk is needed.

The node that actually leaves the chain is the successor of `p`, and `p` stays where it was with a new value. This is also why the statement excludes the last node. The last node has no successor to copy from, so the trick has nothing to work with.

### The solution in C {#lc237-code}

The function keeps a pointer to the node that will leave, copies its value into `p`, and then makes `p` skip over it.

```c id="lc237-core"
struct node {
    int val;
    struct node *next;
};

/* Removes the value of node p from the chain when
   only p is known (no head) and p is not the last
   node: p takes over the value of its next node,
   and that next node is unlinked. O(1). */
void delete_given(struct node *p)
{
    struct node *gone = p->next;

    p->val = gone->val;
    p->next = gone->next;
}

static void show(const struct node *p)
{
    for (; p != NULL; p = p->next)
        printf("%d ", p->val);
    printf("\n");
}

static struct node pool[5] = {
    {12, &pool[1]}, {7, &pool[2]}, {25, &pool[3]},
    {3, &pool[4]}, {18, NULL}
};
```

<details><summary>Full program</summary>

```c title="delete_given.c"
#include <stdio.h>

struct node {
    int val;
    struct node *next;
};

/* Removes the value of node p from the chain when
   only p is known (no head) and p is not the last
   node: p takes over the value of its next node,
   and that next node is unlinked. O(1). */
void delete_given(struct node *p)
{
    struct node *gone = p->next;

    p->val = gone->val;
    p->next = gone->next;
}

static void show(const struct node *p)
{
    for (; p != NULL; p = p->next)
        printf("%d ", p->val);
    printf("\n");
}

static struct node pool[5] = {
    {12, &pool[1]}, {7, &pool[2]}, {25, &pool[3]},
    {3, &pool[4]}, {18, NULL}
};

int main(void)
{
    show(&pool[0]);
    delete_given(&pool[2]);     /* the node holding 25 */
    show(&pool[0]);
    delete_given(&pool[2]);     /* it now holds 3, one before the last */
    show(&pool[0]);
    return 0;
}
```

</details>

```text id="lc237-out" output-of="delete_given.c"
12 7 25 3 18 
12 7 3 18 
12 7 18 
```

<SeeLink src="verify/see/delete_given.c" output="lc237-out" label="Step through this in See" />

### Trace on our example {#lc237-trace}

The trace below prints the chain after each assignment. The first call has `p` on the node holding 25. The line `gone = p->next` makes `gone` point at the node holding 3. The assignment `p->val = gone->val` writes 3 into `p`, and at that moment the chain reads 12 7 3 3 18, because the value is copied and nothing is skipped yet. This intermediate state is the picture to keep in mind. The second assignment `p->next = gone->next` makes `p` point at the node holding 18, so the node that held 3 is no longer reachable from the head and the chain reads 12 7 3 18.

The second call uses the same `p`, which now holds 3. Here `gone` is the node holding 18, the last node. The value 18 is copied into `p`, giving 12 7 18 18, and `p->next` becomes `NULL`, so the chain ends at `p` and reads 12 7 18. In both calls `p` stays in its place in the chain and the node that disappears is the one after it.

<details><summary>Trace of the run</summary>

```text id="lc237-trace" output-of="trace_delete_given.c"
chain from the head: 12 7 25 3 18 
delete_given(p = node 2 (value 25)):
  gone = p->next = node 3 (value 3)
  p->val = gone->val = 3   chain from the head: 12 7 3 3 18 
  p->next = gone->next = node 4 (value 18)   chain from the head: 12 7 3 18 
  node 3 is out of the chain; p still sits where it was
delete_given(p = node 2 (value 3)):
  gone = p->next = node 4 (value 18)
  p->val = gone->val = 18   chain from the head: 12 7 18 18 
  p->next = gone->next = NULL   chain from the head: 12 7 18 
  node 4 is out of the chain; p still sits where it was
```

</details>

### Cost and edge cases {#lc237-cost}

The function reads one pointer and makes two assignments, with no loop, so it takes $\Theta(1)$ time and $\Theta(1)$ space whatever the length of the chain. The ordinary deletion walks up to $n - 1$ nodes, which is 9999 steps for 10000 nodes, against 2 assignments here.

The edge cases follow from the idea. A chain of two nodes with `p` on the first node leaves a chain with one node, and the caller's head pointer is still valid, because the head node is reused and now holds the old second value. A `p` on the head of a longer chain works the same way. A chain such as 5 5 5 with `p` on the middle node shows that it is the node and not the value that matters: `p` stays in the chain and its old successor leaves, even though all values are equal. The cases the statement rules out are the last node, which has no successor, an empty chain, and a null `p`. Calling the function on the last node would read `gone->val` through a null pointer and crash.

> [!NOTE] Interview corner
> **Say aloud.** Without the head I cannot reach the node before `p`, so I cannot unlink `p`. I can reach the node after `p`, so I copy its value into `p` and unlink that node. The chain reads the same as if `p` were gone, and it takes constant time. The price is that the node that leaves is the successor of `p`, and the last node cannot be deleted this way.
>
> **Usual follow-ups.** What if `p` is the last node? The trick cannot work, and with a head you would walk to the predecessor. What is freed in a chain built with `malloc`? The successor, because that is the node that left the chain, and not `p`. Does the trick change what other code sees? Yes: a pointer kept to the successor now refers to a node outside the chain. Would it work if nodes carry more than one field? Every field of the successor must be copied into `p`. What changes in a [doubly linked list](/doubly-linked-lists-one-step-at-a-time#delete)? Each node knows its predecessor, so `p` itself is unlinked and no copying is needed.
>
> **Classic mistakes.** Copying the value and forgetting `p->next = gone->next`, which leaves the chain reading 12 7 3 3 18. Freeing `p` instead of the successor. Writing `p = p->next`, which changes only the local variable. Calling the function on the last node.

<Quiz id="q1" />

<Quiz id="q2" />

## Drop the n-th from the end {#lc19}

Practise it on LeetCode: 19. Remove Nth Node From End of List.

A chain is given by its first node and a number $n$. Remove the node that is $n$-th from the end, where $n = 1$ means the last node, and return the first node of the chain after the removal. If the chain has fewer than $n$ nodes, or $n$ is less than 1, the chain stays as it is. The length is not given.

Our chain is 11 22 33 44 55 66. With $n = 2$ the node holding 55 is removed and the chain reads 11 22 33 44 66. A second call on that chain with $n = 5$ removes the first node, 11, and leaves 22 33 44 66. Removing the head is the case that needs care, because the caller must receive a new head.

### Brute force {#lc19-brute}

The end of a singly linked chain is easy to reach, but the position counted from the end is only known once the length is known. The direct plan therefore uses two passes. The first pass counts the nodes, which gives a length $L$. The node to remove has index $L - n$ counting from 0, so the second pass walks to the node at index $L - n - 1$ and unlinks the node after it. When $n = L$ the head itself goes, and the function returns `head->next`. For our chain with $n = 2$ the first pass takes 6 steps, the second takes 3, and 9 pointer moves are made in all. The time is $\Theta(n)$ and the extra space is constant, so the brute force is already optimal in the big-O sense. The better version does the same work in a single traversal, and that is what an interviewer asks for.

<details><summary>Brute force program</summary>

```c title="drop_nth_brute.c"
#include <stdio.h>

struct node {
    int val;
    struct node *next;
};

/* Pass 1 counts the nodes; pass 2 walks to the
   node just before the one to remove. */
struct node *drop_nth_brute(struct node *head,
                            int n)
{
    struct node *p;
    int len = 0, i;

    for (p = head; p != NULL; p = p->next)
        len++;
    if (n < 1 || n > len)
        return head;
    if (n == len)
        return head->next;
    p = head;
    for (i = 0; i < len - n - 1; i++)
        p = p->next;
    p->next = p->next->next;
    return head;
}

static void show(const struct node *p)
{
    for (; p != NULL; p = p->next)
        printf("%d ", p->val);
    printf("\n");
}

static struct node pool[6] = {
    {11, &pool[1]}, {22, &pool[2]}, {33, &pool[3]},
    {44, &pool[4]}, {55, &pool[5]}, {66, NULL}
};

int main(void)
{
    struct node *head = &pool[0];

    show(head);
    head = drop_nth_brute(head, 2);
    show(head);
    head = drop_nth_brute(head, 5);
    show(head);
    return 0;
}
```

```text output-of="drop_nth_brute.c"
11 22 33 44 55 66 
11 22 33 44 66 
22 33 44 66 
```

</details>

### The key observation {#lc19-idea}

Keep two pointers with exactly $n$ nodes between them, called `lead` and `lag`. First move `lead` forward $n$ nodes while `lag` waits. Then move both one node at a time until `lead` stands on the last node. Since the gap never changes, `lag` stands $n$ nodes behind the last node, which makes it the node just before the one to remove. The last node is the first from the end, so the node $n - 1$ places before it is the $n$-th from the end, and `lag` sits one place before that.

To remove the head with no special case, start both pointers on a dummy node placed in front of the head. Then `lag` can stand before the head, and the unlinking step is the same for every position.

### The solution in C {#lc19-code}

Reading the function below from the top: `dummy` is a local node whose `next` is the head, and both pointers start on it. The test `n < 1` returns early, because with $n = 0$ the pointers would end with `lag` on the last node, and `lag->next->next` would then be a null dereference. The first loop moves `lead` forward $n$ times, and if `lead` becomes `NULL` the chain has fewer than $n$ nodes, so the head is returned unchanged. The second loop runs while `lead->next` exists, so it stops with `lead` on the last node, and both pointers advance together. Finally `lag->next = lag->next->next` unlinks the target, and `dummy.next` is returned, which is the new head even when the old head was removed.

```c id="lc19-core"
struct node *drop_nth_from_end(struct node *head,
                               int n)
{
    struct node dummy;
    struct node *lead = &dummy, *lag = &dummy;
    int i;

    if (n < 1)
        return head;
    dummy.next = head;
    for (i = 0; i < n; i++) {
        lead = lead->next;
        if (lead == NULL)
            return head;
    }
    while (lead->next != NULL) {
        lead = lead->next;
        lag = lag->next;
    }
    lag->next = lag->next->next;
    return dummy.next;
}
```

<details><summary>Full program</summary>

```c title="drop_nth.c"
#include <stdio.h>

struct node {
    int val;
    struct node *next;
};

/* Removes the n-th node counted from the end
   (n = 1 is the last node). Returns the new
   head. If there are fewer than n nodes,
   nothing changes. */
struct node *drop_nth_from_end(struct node *head,
                               int n)
{
    struct node dummy;
    struct node *lead = &dummy, *lag = &dummy;
    int i;

    if (n < 1)
        return head;
    dummy.next = head;
    for (i = 0; i < n; i++) {
        lead = lead->next;
        if (lead == NULL)
            return head;
    }
    while (lead->next != NULL) {
        lead = lead->next;
        lag = lag->next;
    }
    lag->next = lag->next->next;
    return dummy.next;
}

static void show(const struct node *p)
{
    for (; p != NULL; p = p->next)
        printf("%d ", p->val);
    printf("\n");
}

static struct node pool[6] = {
    {11, &pool[1]}, {22, &pool[2]}, {33, &pool[3]},
    {44, &pool[4]}, {55, &pool[5]}, {66, NULL}
};

int main(void)
{
    struct node *head = &pool[0];

    show(head);
    head = drop_nth_from_end(head, 2);
    show(head);
    head = drop_nth_from_end(head, 5);
    show(head);
    return 0;
}
```

</details>

```text id="lc19-out" output-of="drop_nth.c"
11 22 33 44 55 66 
11 22 33 44 66 
22 33 44 66 
```

<SeeLink src="verify/see/drop_nth.c" output="lc19-out" label="Step through this in See" />

### Trace on our example {#lc19-trace}

In the run with $n = 2$ the first loop moves `lead` onto the node holding 11 and then onto the node holding 22, while `lag` stays on the dummy. The two pointers are now 2 links apart. The walk phase takes 4 steps: `lead` goes to 33, 44, 55 and 66, and `lag` goes to 11, 22, 33 and 44. When `lead` is on 66 the loop stops, `lag` is on 44, and the node after `lag` holds 55. That node is unlinked, and the chain reads 11 22 33 44 66.

In the second run the chain is 11 22 33 44 66 and $n = 5$. The first loop moves `lead` 5 times and it ends on the last node, 66, with `lag` still on the dummy. The walk phase has nothing to do, because `lead->next` is already `NULL`. The node after `lag` is the head, holding 11, and unlinking it gives 22 33 44 66. The dummy made this case look like all the others.

<details><summary>Trace of the run</summary>

```text id="lc19-trace" output-of="trace_drop_nth.c"
== n = 2 on 11 22 33 44 55 66 
start:  lead = dummy  lag = dummy
gap phase, lead moves 2 nodes:
move 1:  lead = node 0 (value 11)  lag = dummy
move 2:  lead = node 1 (value 22)  lag = dummy
walk phase, both move until lead is the last node:
step:  lead = node 2 (value 33)  lag = node 0 (value 11)
step:  lead = node 3 (value 44)  lag = node 1 (value 22)
step:  lead = node 4 (value 55)  lag = node 2 (value 33)
step:  lead = node 5 (value 66)  lag = node 3 (value 44)
unlink the node after lag (node 4, value 55)
result: 11 22 33 44 66 
== n = 5 on 11 22 33 44 66 
start:  lead = dummy  lag = dummy
gap phase, lead moves 5 nodes:
move 1:  lead = node 0 (value 11)  lag = dummy
move 2:  lead = node 1 (value 22)  lag = dummy
move 3:  lead = node 2 (value 33)  lag = dummy
move 4:  lead = node 3 (value 44)  lag = dummy
move 5:  lead = node 5 (value 66)  lag = dummy
walk phase, both move until lead is the last node:
unlink the node after lag (node 0, value 11)
result: 22 33 44 66 
```

</details>

### Cost and edge cases {#lc19-cost}

Let $L$ be the length. The pointer `lead` moves $n$ steps in the first loop and $L - n$ steps in the second, which is $L$ moves in total, and `lag` moves $L - n$ steps. For our chain with $n = 2$ that is 6 moves of `lead` and 4 of `lag`, in one traversal. The time is $\Theta(L)$. The only extra storage is the dummy node and two pointers, so the space is $\Theta(1)$. The brute force has the same order, but it traverses the chain twice, which matters when the chain is long or each step is slow.

The edge cases are the following. An empty chain is returned as it is, because the first move of `lead` gives `NULL`. A chain with one node and $n = 1$ becomes empty. A chain of two nodes with $n = 2$ loses its head, and with $n = 3$ it is unchanged, because there are fewer than 3 nodes. For $n = 0$ or a negative $n$ the chain is unchanged because of the early return. Equal values need no special treatment, because the function works with positions and never compares values.

> [!NOTE] Interview corner
> **Say aloud.** The length is not known, so I keep a gap of $n$ nodes between two pointers. When the front pointer is on the last node, the back pointer is just before the node to remove. A dummy node in front of the head removes the special case for the head. The traversal is a single pass and the extra space is constant.
>
> **Usual follow-ups.** Can it be done without a dummy node? Yes, with a pointer to the pointer that points at the target, or by treating the head separately. What if the node is only to be returned and not removed? The same gap works and nothing is unlinked. In a chain built with `malloc`, what is freed? The removed node, after it is unlinked. How does this connect to the first problem? The trick of copying the successor cannot help here, because for $n = 1$ the target is the last node, which has no successor, so a real predecessor is needed, and the gap provides it.
>
> **Classic mistakes.** Stopping `lead` at `NULL` instead of at the last node, which leaves `lag` standing on the target. Removing the head without a dummy, so that the caller keeps pointing at the old head. Not checking $n$ against the length and against 1.

<Quiz id="q3" />

<Quiz id="q4" />

## Two ways to take a node out {#closing}

Both problems delete one node, and each solves the missing-predecessor difficulty in a different way. Without the head, the function lets the node in hand take over the value of its successor and unlinks the successor, which takes constant time and cannot be used on the last node. With the head but without the length, two pointers a fixed gap apart find the predecessor in one pass, and a dummy node makes the head an ordinary case. The same pointer gap is used again whenever a position is measured from the end of a chain.

<Quiz id="q5" />
