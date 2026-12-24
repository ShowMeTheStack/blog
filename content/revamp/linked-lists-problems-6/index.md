---
title: "Linked Lists, Round 2, 6: Reversing a Sub-List and Reversing Groups of Even Length"
slug: "linked-lists-problems-6"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two linked list problems solved with the move-to-front step: reversing the nodes between two positions, and reversing every group of even length when a list is cut into groups of 1, 2, 3, ... nodes. Both run in one pass with constant extra memory."
tags: [data-structures, algorithms, interview-problems, linked-lists, c]
series: "Data Structures and Algorithms"
series_order: 220
teaches: [lc92-reverse-linked-list-ii, lc2074-reverse-nodes-in-even-length-groups]
mentions: [linked-sparse-representation]
prerequisites: [sparse-matrices-and-polynomials, linked-lists-problems-5]
merged_from: []
---

Round 1 of this pattern reversed a whole list with three pointers, removed nodes with a dummy node placed before the head, and found the middle with two pointers that move at different speeds. The details are in [the chapter on linked list techniques](/dsa-linked-lists#reverse). This chapter reuses the reversal inside a list, first on one stretch and then on a series of groups, and it adds one new tool: counting how many nodes a group really has by walking at most a given number of steps and stopping at the end of the list.

The first problem reverses the nodes at positions 3 to 6 of a list. The second cuts a list into groups of 1, 2, 3, ... nodes and reverses every group that has an even number of nodes. Both are solved in one pass with a constant amount of extra memory, and the second problem is the first one placed inside a loop.

## Flip a stretch of the list {#lc92}

Practise it on LeetCode: 92. Reverse Linked List II.

A list is given by its first node, together with two positions `left` and `right` counted from 1. The task is to reverse the nodes at positions `left` to `right`, both included, to leave every other node where it is, and to return the first node of the result. The nodes must be relinked, so exchanging the stored values is not allowed. The quantity to keep small is the extra memory.

Our example is the list 10 20 30 40 50 60 70 with `left` = 3 and `right` = 6. The stretch is 30 40 50 60. After the reversal the list reads 10 20 60 50 40 30 70. The two nodes outside the stretch, 20 before it and 70 after it, must end up joined to the new ends of the stretch: 20 now points at 60, and 30 now points at 70. The difficulty of the problem is to keep hold of these two joints while the arrows inside the stretch are turned.

### Brute force {#lc92-brute}

The direct method copies the addresses of all nodes into an array `slot`. The stretch occupies the cells `left - 1` to `right - 1`, because the array starts at index 0. Two indices start at the ends of the stretch and move towards each other, exchanging the cells they point at. For our example this is $(6 - 3 + 1)/2 = 2$ exchanges. Finally every cell is linked to its right neighbour and the last cell gets the null pointer.

The array is filled in one pass, at most half the stretch is exchanged, and the relinking is another pass, so the time is $O(n)$ for a list of $n$ nodes. The array needs one pointer per node, so the extra memory is also $O(n)$. The answer is correct, but a list exists so that nodes can be rearranged without a second copy of the structure, and an interviewer expects a solution that uses only a few pointers.

<details><summary>Brute force program</summary>

```c title="reverse_between_brute.c"
#include <stdio.h>

struct node {
    int val;
    struct node *next;
};

#define MAXN 1000    /* at most 1000 nodes */

/* Puts the node addresses in an array, reverses
   the stretch left..right inside the array and
   links the array again. */
struct node *reverse_between_brute(struct node *head,
                                   int left,
                                   int right)
{
    struct node *slot[MAXN];
    struct node *t;
    int n = 0, i, j;

    for (t = head; t != NULL; t = t->next)
        slot[n++] = t;
    i = left - 1;
    j = right - 1;
    for (; i < j; i++, j--) {
        t = slot[i];
        slot[i] = slot[j];
        slot[j] = t;
    }
    for (i = 0; i + 1 < n; i++)
        slot[i]->next = slot[i + 1];
    slot[n - 1]->next = NULL;
    return slot[0];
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
    head = reverse_between_brute(head, 3, 6);
    show(head);
    return 0;
}
```

```text output-of="reverse_between_brute.c"
10 20 30 40 50 60 70 
10 20 60 50 40 30 70 
```

</details>

### The key observation {#lc92-idea}

Put a dummy node in front of the head, so that the first real node also has a node before it. Let `before` point to the node just before the stretch and let `cur` point to the first node of the stretch. In our example `before` is 20 and `cur` is 30.

Now repeat the following step once for every node of the stretch except the first. Take the node that follows `cur`, cut it out of the list and insert it right after `before`. The node `cur` never moves. It sinks to the back of the stretch while the nodes that follow it are taken one by one to the front. After the first step the list is 10 20 40 30 50 60 70. After the second it is 10 20 50 40 30 60 70.

This works because `cur->next` always points at the part of the list that has not been handled yet. When the last node of the stretch has been moved to the front, `cur` is the tail of the reversed stretch and its `next` already points at 70. The joint after the stretch is made without any extra pointer, and the joint before the stretch is `before->next`, which every step updates. The stretch has $6 - 3 + 1 = 4$ nodes, so $6 - 3 = 3$ steps are needed.

One step is four assignments, and their order matters, because each assignment must not destroy a pointer that a later one still needs.

1. `moved = cur->next;` remembers the node to move.
2. `cur->next = moved->next;` cuts it out, so `cur` now points at the node after `moved`.
3. `moved->next = before->next;` points `moved` at the current first node of the stretch.
4. `before->next = moved;` hooks `moved` in right after `before`.

### The solution in C {#lc92-code}

The function `reverse_between` follows this plan. Its lines do the following.

- `dummy.next = head;` puts the dummy node in front of the list, and `before` starts on the dummy.
- The first loop, `for (i = 1; i < left; i++)`, runs `before = before->next` and moves `before` forward `left - 1` times. For `left` = 3 it moves twice and stops on 20. If `left` is 1 it does not move, and `before` stays on the dummy, which is how a change of the head is handled without a special case.
- `cur = before->next;` is the first node of the stretch.
- `for (i = left; i < right; i++)` runs `right - left` times. The body is the four assignments listed above, and `before` and `cur` are not changed inside the loop.
- `return dummy.next;` returns the head, which differs from the old head only when `left` is 1.

The function is shown below. The complete program in the box after it adds the seven nodes of the example, linked through their `next` fields, and a `main` that prints the list before and after the call.

```c id="lc92-core"
struct node *reverse_between(struct node *head,
                             int left, int right)
{
    struct node dummy, *before = &dummy;
    struct node *cur, *moved;
    int i;

    dummy.next = head;
    for (i = 1; i < left; i++)
        before = before->next;
    cur = before->next;
    for (i = left; i < right; i++) {
        moved = cur->next;
        cur->next = moved->next;
        moved->next = before->next;
        before->next = moved;
    }
    return dummy.next;
}
```

<details><summary>Full program</summary>

```c title="reverse_between.c"
#include <stdio.h>

struct node {
    int val;
    struct node *next;
};

/* Reverses the nodes at positions left..right
   (counted from 1; 1 <= left <= right <= length).
   Returns the new head. */
struct node *reverse_between(struct node *head,
                             int left, int right)
{
    struct node dummy, *before = &dummy;
    struct node *cur, *moved;
    int i;

    dummy.next = head;
    for (i = 1; i < left; i++)
        before = before->next;
    cur = before->next;
    for (i = left; i < right; i++) {
        moved = cur->next;
        cur->next = moved->next;
        moved->next = before->next;
        before->next = moved;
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
    head = reverse_between(head, 3, 6);
    show(head);
    return 0;
}
```

</details>

```text id="lc92-out" output-of="reverse_between.c"
10 20 30 40 50 60 70 
10 20 60 50 40 30 70 
```

<SeeLink src="verify/see/reverse_between.c" output="lc92-out" label="Step through this in See" />

### Trace on our example {#lc92-trace}

The trace below was produced by a copy of the program that prints its state after each step. The nodes are numbered by their position in the array of seven nodes, starting at 0, so index 2 holds the value 30.

First `before` walks from the dummy to index 0 (value 10) and then to index 1 (value 20). These are the `left - 1` = 2 steps. Then `cur` becomes index 2 (value 30), and it stays there until the end.

In round 1 the node after `cur` is index 3 (value 40). Cutting it out gives 10 20 30 50 60 70 for a moment, and inserting it after 20 gives 10 20 40 30 50 60 70. In round 2 the node after `cur` is index 4 (value 50), which goes to the front and gives 10 20 50 40 30 60 70. In round 3 it is index 5 (value 60), and the list becomes 10 20 60 50 40 30 70. After three rounds the loop ends. The value 30 sits at position 6, the tail of the reversed stretch, and its `next` is the node holding 70, as required.

Throughout, `before` is index 1 and `cur` is index 2. Only `moved` changes from round to round.

<details><summary>Trace of the run</summary>

```text id="lc92-trace" output-of="trace_reverse_between.c"
start: 10 20 30 40 50 60 70
walk before to position 2:
  before = dummy
  before = node 0 (value 10)
  before = node 1 (value 20)
  cur = node 2 (value 30)  (cur stays on this node: it ends as the tail of the reversed stretch)
round 1:  before = node 1 (value 20)  cur = node 2 (value 30)  moved = node 3 (value 40)
  list: 10 20 40 30 50 60 70
round 2:  before = node 1 (value 20)  cur = node 2 (value 30)  moved = node 4 (value 50)
  list: 10 20 50 40 30 60 70
round 3:  before = node 1 (value 20)  cur = node 2 (value 30)  moved = node 5 (value 60)
  list: 10 20 60 50 40 30 70
result: 10 20 60 50 40 30 70
```

</details>

### Cost and edge cases {#lc92-cost}

The walk to `before` takes `left - 1` steps and the loop runs `right - left` times with four assignments each. Both are at most $n$, so the time is $O(n)$ and the list is traversed once. The only extra memory is the dummy node and a few pointers, so the space is $O(1)$. For our example the walk is 2 steps and the loop is 3 rounds, which is 12 assignments, compared with a copy of 7 pointers and 2 exchanges for the brute force.

Edge cases to test:

- `left` = `right`. The loop runs zero times and the list stays as it is. For `left` = `right` = 4 in our example nothing changes.
- `left` = 1. The head changes. With `left` = 1 and `right` = 2 on our list the result starts with 20. The dummy node makes this case run through the same code.
- `right` equal to the length. The stretch reaches the end, and `cur->next` becomes the null pointer after the last round. With `left` = 1 and `right` = 7 the whole list is reversed, which is the whole-list reversal of Round 1 done in another way.
- A list of one node, with `left` = `right` = 1.
- Repeated values do not matter, because the code never compares values.

The code assumes that `1 <= left <= right <= length`. If `right` could exceed the length, `moved` would be null and `moved->next` would crash, so a robust version checks `cur->next` before each round.

> [!NOTE] Interview corner
> **What to say aloud.** I put a dummy node before the head, so `before` always exists. I walk `before` to position `left - 1`, so `cur` is the first node of the stretch. Then I repeat `right - left` times: take the node after `cur` and insert it right after `before`. `cur` ends as the tail of the reversed stretch and already points at the rest of the list. This is one pass with constant extra memory.
>
> **Usual follow-ups.**
> - Another method: reverse the stretch with the three-pointer reversal, then join `before` to the new first node and the old first node to the node after the stretch. This needs two more pointers and care when `left` is 1.
> - Reverse in groups of a fixed size $k$ (the next problem uses the same step).
> - What if `right` is larger than the length? Check `cur->next` before each round.
> - A recursive version uses stack space proportional to the length of the stretch.
>
> **Classic mistakes.**
> - Writing the four assignments in another order and losing the rest of the list.
> - Handling `left` = 1 as a special case, or forgetting that the head changes.
> - Running the loop `right - left + 1` times. That one extra round moves a node from outside the stretch.
> - Moving `before` inside the loop.
> - Exchanging values, which is not allowed when the nodes carry other data.

<Quiz id="q1" />

<Quiz id="q2" />

## Flip the groups of even length {#lc2074}

Practise it on LeetCode: 2074. Reverse Nodes in Even Length Groups.

A list is given by its first node. Cut it from the head into groups: the first group has 1 node, the second has 2, the third has 3, and so on. The last group holds whatever is left, so it can be shorter than planned. Reverse every group whose real number of nodes is even, leave the other groups as they are, and return the first node. Nodes must be relinked, and the extra memory must be constant.

Our example is the list 5 9 2 10 12 16 8 3, which has 8 nodes. The groups are [5], [9 2], [10 12 16] and [8 3]. The first has 1 node and stays. The second has 2 nodes and is reversed. The third has 3 nodes and stays. The fourth was planned to have 4 nodes but only 2 are left, so its real length is even and it is reversed. The result is 5 2 9 10 12 16 3 8.

The last group is the trap of the problem. The parity that counts is the number of nodes the group really has. The number the plan asked for does not matter.

### Brute force {#lc2074-brute}

The array method works here as well. Copy the node addresses into an array `slot`. Walk the groups by index: the group number `k` starts at 1 and the real length is `len`, the smaller of `k` and the number of cells that remain. If `len` is even, exchange the cells of the group from both ends. Then move the start by `len` and increase `k`. At the end link every cell to its right neighbour.

The cost is one pass to fill the array, at most $n/2$ exchanges in total and one pass to relink, so the time is $O(n)$. The array holds one pointer per node, so the extra memory is $O(n)$. For our example the array has 8 cells and 2 groups are exchanged. The program below prints the correct answer, but it uses memory that the problem asks us to avoid.

<details><summary>Brute force program</summary>

```c title="even_groups_brute.c"
#include <stdio.h>

struct node {
    int val;
    struct node *next;
};

#define MAXN 1000    /* at most 1000 nodes */

/* Puts the node addresses in an array, walks the
   groups 1, 2, 3 ... by index, reverses every
   group of even length inside the array and
   links the array again. */
struct node *reverse_even_groups_brute(
    struct node *head)
{
    struct node *slot[MAXN];
    struct node *t;
    int n = 0, start = 0, k = 1, len, i, j;

    for (t = head; t != NULL; t = t->next)
        slot[n++] = t;
    while (start < n) {
        len = (n - start < k) ? n - start : k;
        if (len % 2 == 0) {
            i = start;
            j = start + len - 1;
            for (; i < j; i++, j--) {
                t = slot[i];
                slot[i] = slot[j];
                slot[j] = t;
            }
        }
        start += len;
        k++;
    }
    for (i = 0; i + 1 < n; i++)
        slot[i]->next = slot[i + 1];
    if (n == 0)
        return NULL;
    slot[n - 1]->next = NULL;
    return slot[0];
}

static void show(const struct node *p)
{
    for (; p != NULL; p = p->next)
        printf("%d ", p->val);
    printf("\n");
}

static struct node pool[8] = {
    {5, &pool[1]}, {9, &pool[2]}, {2, &pool[3]},
    {10, &pool[4]}, {12, &pool[5]}, {16, &pool[6]},
    {8, &pool[7]}, {3, NULL}
};

int main(void)
{
    struct node *head = &pool[0];

    show(head);
    head = reverse_even_groups_brute(head);
    show(head);
    return 0;
}
```

```text output-of="even_groups_brute.c"
5 9 2 10 12 16 8 3 
5 2 9 10 12 16 3 8 
```

</details>

### The key observation {#lc2074-idea}

This is the first problem with a loop around it. Keep `before`, the node just before the current group, and start it on a dummy node. For group number `k` move a pointer `last` forward from `before` by up to `k` steps, and stop early if the list ends. The number of steps that were made is the real length `len` of the group, so the short last group needs no special treatment: the walk reports what is really there.

- If `len` is odd, the group stays. Moving `before` to `last` makes it the node before the next group.
- If `len` is even, set `cur` to the first node of the group and do `len - 1` steps of the move-to-front step from the previous problem. Then `cur` is the last node of the reversed group, so `before = cur` makes it the node before the next group. The pointer `last` must not be used for this, because after the reversal it is the first node of the group.
- When `before->next` is the null pointer no group is left, and the loop ends.

### The solution in C {#lc2074-code}

The function `reverse_even_groups` has one outer loop, and each round of it handles one group. The first block below sets up the scan, counts the real length of the group and skips odd groups.

- `dummy.next = head;` and `before = &dummy` start the scan in front of the first node. The head stays the same in the end, since the first group has one node, but the dummy keeps the code uniform.
- `for (k = 1; before->next != NULL; k++)` makes one round per group. `k` is the planned size and the loop stops when no node follows `before`.
- `last = before;` and the inner `for (len = 0; len < k; len++)` advance `last` one node at a time. The `break` leaves the loop early when `last->next` is null, so `len` ends as the real length of the group.
- The test `if (len % 2 == 1)` with `before = last` and `continue` inside skips an odd group and moves `before` to its last node.
- `cur = before->next;` and the loop `for (i = 1; i < len; i++)` perform `len - 1` times the four assignments of the previous problem: `moved = cur->next;`, `cur->next = moved->next;`, `moved->next = before->next;` and `before->next = moved;`.
- `before = cur;` moves `before` to the last node of the reversed group.

```c id="lc2074-core"
struct node *reverse_even_groups(
    struct node *head)
{
    struct node dummy, *before = &dummy;
    struct node *last, *cur, *moved;
    int k, len, i;

    dummy.next = head;
    for (k = 1; before->next != NULL; k++) {
        last = before;
        for (len = 0; len < k; len++) {
            if (last->next == NULL)
                break;
            last = last->next;
        }
        if (len % 2 == 1) {
            before = last;
            continue;
        }
```

The rest of the loop reverses an even group with the move-to-front step and moves `before` to the last node of the group. The full program, with the eight nodes of the example and `main`, is in the box after it.

```c id="lc2074-core2"
        cur = before->next;
        for (i = 1; i < len; i++) {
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

```c title="even_groups.c"
#include <stdio.h>

struct node {
    int val;
    struct node *next;
};

/* Groups of 1, 2, 3 ... nodes from the head; the
   last group holds whatever is left. Every group
   with an even number of nodes is reversed in
   place. Returns the head. */
struct node *reverse_even_groups(
    struct node *head)
{
    struct node dummy, *before = &dummy;
    struct node *last, *cur, *moved;
    int k, len, i;

    dummy.next = head;
    for (k = 1; before->next != NULL; k++) {
        last = before;
        for (len = 0; len < k; len++) {
            if (last->next == NULL)
                break;
            last = last->next;
        }
        if (len % 2 == 1) {
            before = last;
            continue;
        }
        cur = before->next;
        for (i = 1; i < len; i++) {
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

static struct node pool[8] = {
    {5, &pool[1]}, {9, &pool[2]}, {2, &pool[3]},
    {10, &pool[4]}, {12, &pool[5]}, {16, &pool[6]},
    {8, &pool[7]}, {3, NULL}
};

int main(void)
{
    struct node *head = &pool[0];

    show(head);
    head = reverse_even_groups(head);
    show(head);
    return 0;
}
```

</details>

```text id="lc2074-out" output-of="even_groups.c"
5 9 2 10 12 16 8 3 
5 2 9 10 12 16 3 8 
```

<SeeLink src="verify/see/even_groups.c" output="lc2074-out" label="Step through this in See" />

### Trace on our example {#lc2074-trace}

The trace numbers the nodes by their position in the array of eight nodes, so index 1 holds 9 and index 7 holds 3.

- Group 1 plans 1 node, and `last` walks 1 step to index 0 (value 5). The length 1 is odd, so the group stays and `before` moves to index 0.
- Group 2 plans 2 nodes, and `last` walks 2 steps, over 9 and then 2. The length 2 is even. `cur` is index 1 (value 9). One round takes index 2 (value 2) and puts it after `before`, which is index 0, giving 5 2 9 10 12 16 8 3. Then `before` moves to `cur`, which is index 1.
- Group 3 plans 3 nodes, and `last` walks over 10, 12 and 16, which is index 5. The length 3 is odd, so `before` jumps to index 5 without any change.
- Group 4 plans 4 nodes, but `last` walks over 8 and 3 and then finds the null pointer, so it stops after 2 steps. The real length is 2, which is even. `cur` is index 6 (value 8). One round moves index 7 (value 3) in front of it, giving 5 2 9 10 12 16 3 8. Then `before` is index 6, its `next` is null, and the loop ends.

The result is 5 2 9 10 12 16 3 8, the same as the output of the program. In total `last` made 1 + 2 + 3 + 2 = 8 steps, one for every node, and the rounds of the inner loop made 1 + 1 = 2 moves.

<details><summary>Trace of the run</summary>

```text id="lc2074-trace" output-of="trace_even_groups.c"
start: 5 9 2 10 12 16 8 3
group 1: wanted 1 node, got 1 (odd, stays)  before = dummy
  group: 5
  before moves to the group's last node:  before = node 0 (value 5)
group 2: wanted 2 nodes, got 2 (even, flip)  before = node 0 (value 5)
  group: 9 2
  cur = node 1 (value 9)  (cur stays: it ends as the group's last node)
  round 1:  moved = node 2 (value 2)
    list: 5 2 9 10 12 16 8 3
  before moves to cur:  before = node 1 (value 9)
group 3: wanted 3 nodes, got 3 (odd, stays)  before = node 1 (value 9)
  group: 10 12 16
  before moves to the group's last node:  before = node 5 (value 16)
group 4: wanted 4 nodes, got 2 (even, flip)  before = node 5 (value 16)
  group: 8 3
  cur = node 6 (value 8)  (cur stays: it ends as the group's last node)
  round 1:  moved = node 7 (value 3)
    list: 5 2 9 10 12 16 3 8
  before moves to cur:  before = node 6 (value 8)
before's next is NULL: no more groups
result: 5 2 9 10 12 16 3 8
```

</details>

### Cost and edge cases {#lc2074-cost}

Every node is passed once by `last`, and `last` always starts at `before`, which is the node just before the group. Over all groups the counting walks therefore add up to $n$ steps. The moving rounds add up to fewer than $n$, because a group of `len` nodes needs `len - 1` rounds. The total is at most $2n$ steps of constant work, so the time is $O(n)$. Only a few pointers and counters are used, so the space is $O(1)$. The number of groups $g$ satisfies $1 + 2 + \dots + g = g(g+1)/2 \approx n$, which means $g$ is about $\sqrt{2n}$. The number of groups never enters the cost. Only the number of nodes does.

Edge cases to test:

- The empty list. The outer loop does not run and the null pointer is returned.
- One node: the only group has 1 node and stays.
- Two nodes, such as 5 9. The second group is planned for 2 but has 1 node, so it is odd and nothing changes. A version that trusts the planned size 2 would try to move a node that does not exist, and this list shows the mistake.
- Three nodes, such as 5 9 2. The second group is complete, so the result is 5 2 9.
- A list that ends exactly at a group boundary. For the values 1 to 10 the groups are 1, 2, 3 and 4 nodes. Groups 2 and 4 are reversed, giving 1 3 2 4 5 6 10 9 8 7.
- A last group that is short and even. For the values 1 to 12 the last group is planned for 5 nodes and has 2, so it is reversed, giving 1 3 2 4 5 6 10 9 8 7 12 11.
- All values equal. The code never compares values, so the answer is the same list.

> [!NOTE] Interview corner
> **What to say aloud.** The groups grow 1, 2, 3, ... and the last one is whatever is left, so I count the real length of each group by walking at most `k` steps. If it is odd I skip it by moving `before` to the end of the group. If it is even I reverse it in place with the move-to-front step, `len - 1` times, keeping `before` fixed. `cur` ends as the last node of the group, so it becomes the new `before`. Every node is walked over once, so the time is $O(n)$, and the extra memory is constant.
>
> **Usual follow-ups.**
> - What if the parity used the planned size `k`? The code would try to reverse a group of one node as if it had two, and read past the end of the list.
> - Reverse every group of a fixed size $k$ instead. The same rounds are used with `len` equal to $k$, and a short last group usually stays as it is.
> - Reverse the odd groups instead of the even ones. Only the parity test changes.
> - Use the three-pointer reversal in place of move-to-front: reverse the group, then join `before` to the new first node and the old first node to the node after the group.
> - A recursive version uses stack space proportional to the number of groups.
>
> **Classic mistakes.**
> - Testing the planned size instead of the counted length.
> - Setting `before = last` after a flip. Then `last` is the group's first node, and the next group starts at the wrong place.
> - Running the inner loop `len` times instead of `len - 1`, which moves a node of the next group into this one.
> - Moving `before` during the rounds.
> - Writing the four assignments in the wrong order and losing the rest of the list.

<Quiz id="q3" />

<Quiz id="q4" />

## What both problems keep still {#shared}

In both problems one node stays fixed while the nodes after `cur` come to the front one at a time, and the dummy node lets the same code work when the stretch or the group starts at the head. The second problem adds the walk that counts a group's real length before anything is changed, which lets the short last group follow the same rule as all the others.

As a last exercise, change `reverse_even_groups` so that it reverses every group of a fixed size $k$ and leaves a short last group alone. Only the counted length and the test on it need to change.

<Quiz id="q5" />
