---
title: "Linked Lists, Round 2, 5: Finding the Cycle Start and Duplicate Value by Cycle Detection on an Array"
slug: "linked-lists-problems-5"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two problems solved by the same two-pointer walk: finding the node where a loop in a linked list begins, and finding the repeated number in an array by reading the array as a linked list."
tags: [data-structures, algorithms, interview-problems, linked-lists, c]
series: "Data Structures and Algorithms"
series_order: 219
teaches: [lc142-linked-list-cycle-ii, lc287-find-the-duplicate-number]
mentions: [linked-sparse-representation, polynomial-as-array]
prerequisites: [sparse-matrices-and-polynomials, linked-lists-problems-4]
merged_from: []
---

Round 1 of the linked-list chapters ended with a loop test. Two pointers walk the chain, `slow` one node per step and `fast` two, and a chain with a loop makes them meet, as the section on [Floyd's cycle detection](/dsa-linked-lists#floyd) explains. This chapter opens Round 2 with the two questions that come next. Where does the loop start? And how does the same walk find a repeated number in an array, where no node and no pointer exists?

## How to recognise this pattern {#recognise}

Round 2 problems are longer than the Round 1 problems, and a few signs tell you which tool to reach for.

- The chain has a loop and the question asks for a node or a value rather than for yes or no: where the loop starts, which value repeats. The memory limit is still $O(1)$. This chapter solves that case with the two-phase walk of Floyd's algorithm.
- A hidden list: an array whose values are positions, or a function applied again and again to its own result. Reading `a[i]` as "the link from position `i`" turns the array into a chain, and the same walk applies.
- A part of a list has to be turned round, or neighbours swapped. Those problems keep three pointers and often a dummy node in front of the head.
- Two lists are walked together, as when numbers stored as digit lists are added or two lists are merged, with one pointer per list.
- The list is split at its middle and the halves are reversed or woven together. Slow and fast pointers find the middle.

When $O(n)$ extra memory is allowed and the question only concerns values, a [hash set](/hashing#in-practice) or a copy of the data is simpler. It is worth saying so to an interviewer before giving the pointer version.

The two problems below are the first and the second sign: the start of a loop in a chain of nodes, and the start of a loop in an array.

## Where does the loop start? {#lc142}

Practise it on LeetCode: 142. Linked List Cycle II.

A chain of nodes is given by its first node. Following the `next` pointers either ends at NULL or runs into a loop, where the last node points back to an earlier node. If there is a loop, return the first node of the loop, which is the node where the walk enters it. If the chain ends, return NULL. The chain must not be changed and only $O(1)$ extra space is allowed.

Our example has seven nodes at positions 0 to 6 holding 3, 8, 1, 6, 9, 4 and 7. The last node, 7, links back to the node holding 1 at position 2. Two nodes lead in to the loop and the loop has five nodes, so the answer is position 2 with value 1. When the link back is removed the chain ends and the answer is NULL.

### Brute force {#lc142-brute}

The direct method remembers every node it has met, in an array of pointers, and for each new node it compares the node with all the remembered ones. The first node that is met a second time is the start of the loop. The $j$-th new node costs up to $j$ comparisons, so the total is about $1 + 2 + \dots + n$, which is $\Theta(n^2)$ time, and the array of pointers takes $\Theta(n)$ space. For $n = 10000$ nodes this is about 50 million comparisons. A hash set brings the time down to $O(n)$ but keeps the $O(n)$ space.

<details><summary>Brute force program</summary>

```c title="loop_entry_brute.c"
#include <stdio.h>

struct node {
    int val;
    struct node *next;
};

#define MAXN 1000    /* at most 1000 nodes */

/* Remembers every node seen; the first node met a
   second time is where the loop starts. */
struct node *loop_entry_brute(struct node *head)
{
    struct node *seen[MAXN];
    struct node *p;
    int count = 0, i;

    for (p = head; p != NULL; p = p->next) {
        for (i = 0; i < count; i++)
            if (seen[i] == p)
                return p;
        seen[count++] = p;
    }
    return NULL;
}

static struct node pool[7] = {
    {3, &pool[1]}, {8, &pool[2]}, {1, &pool[3]},
    {6, &pool[4]}, {9, &pool[5]}, {4, &pool[6]},
    {7, &pool[2]}
};

int main(void)
{
    struct node *e = loop_entry_brute(&pool[0]);

    if (e != NULL)
        printf("loop starts at node %d, value %d\n", (int)(e - pool), e->val);
    else
        printf("no loop\n");
    pool[6].next = NULL;
    e = loop_entry_brute(&pool[0]);
    if (e != NULL)
        printf("loop starts at node %d, value %d\n", (int)(e - pool), e->val);
    else
        printf("no loop\n");
    return 0;
}
```

```text output-of="loop_entry_brute.c"
loop starts at node 2, value 1
no loop
```

</details>

### The key observation {#lc142-idea}

Round 1 showed that `slow` and `fast` meet when there is a loop. The meeting node is usually not the start of the loop, so the question is how to get from the meeting node to the start.

Let $m$ be the number of nodes before the loop and $L$ the number of nodes in the loop. Suppose the two pointers meet at a node that is $k$ steps past the start of the loop. At that moment `slow` has made $m + k$ steps and `fast` has made $2(m + k)$ steps. Both stand on the same node, so `fast` has gone round the loop some whole number of extra times, and the extra steps $2(m + k) - (m + k) = m + k$ are a multiple of $L$. Write

$$
\begin{aligned}
m + k &= cL \quad\text{for some whole number } c,\\
m &= cL - k.
\end{aligned}
$$

Starting at the meeting node, $m$ more steps cost $k + m = cL$ steps from the start of the loop, which is $c$ whole laps, so they end at the start of the loop. Starting at the head, $m$ steps also end at the start of the loop. The plan follows. When the pointers meet, move one of them back to the head, leave the other at the meeting node, and move both one node per step. They meet at the start of the loop. The [chapter on linked-list techniques](/dsa-linked-lists#cycle-start) proves the same fact with the letters $\mu$ and $\lambda$.

In our example $m = 2$ and $L = 5$. The pointers meet at position 5, the node holding 4, which is $k = 3$ steps past the start. Then $m + k = 5 = 1 \cdot 5$, so $c = 1$.

### The solution in C {#lc142-code}

The function runs the walk of Round 1 first. When `slow` and `fast` are equal, it moves `slow` back to `head` and runs the second walk, in which both pointers move one node per step, and returns the node where they meet. If `fast` reaches the end of the chain, the loop test fails and the function returns NULL.

The visible part below holds the function and the array of nodes that main uses; the full program is underneath it.

```c id="lc142-core"
/* The first node of the loop, or NULL when the
   chain ends. */
struct node *loop_entry(struct node *head)
{
    struct node *slow = head, *fast = head;

    while (fast != NULL && fast->next != NULL) {
        slow = slow->next;
        fast = fast->next->next;
        if (slow == fast) {
            slow = head;
            while (slow != fast) {
                slow = slow->next;
                fast = fast->next;
            }
            return slow;
        }
    }
    return NULL;
}

static struct node pool[7] = {
    {3, &pool[1]}, {8, &pool[2]}, {1, &pool[3]},
    {6, &pool[4]}, {9, &pool[5]}, {4, &pool[6]},
    {7, &pool[2]}
};
```

<details><summary>Full program</summary>

```c title="loop_entry.c"
#include <stdio.h>

struct node {
    int val;
    struct node *next;
};

/* The first node of the loop, or NULL when the
   chain ends. */
struct node *loop_entry(struct node *head)
{
    struct node *slow = head, *fast = head;

    while (fast != NULL && fast->next != NULL) {
        slow = slow->next;
        fast = fast->next->next;
        if (slow == fast) {
            slow = head;
            while (slow != fast) {
                slow = slow->next;
                fast = fast->next;
            }
            return slow;
        }
    }
    return NULL;
}

static struct node pool[7] = {
    {3, &pool[1]}, {8, &pool[2]}, {1, &pool[3]},
    {6, &pool[4]}, {9, &pool[5]}, {4, &pool[6]},
    {7, &pool[2]}
};

int main(void)
{
    struct node *e = loop_entry(&pool[0]);

    if (e != NULL)
        printf("loop starts at node %d, value %d\n", (int)(e - pool), e->val);
    else
        printf("no loop\n");
    pool[6].next = NULL;
    e = loop_entry(&pool[0]);
    if (e != NULL)
        printf("loop starts at node %d, value %d\n", (int)(e - pool), e->val);
    else
        printf("no loop\n");
    return 0;
}
```

</details>

```text id="lc142-out" output-of="loop_entry.c"
loop starts at node 2, value 1
no loop
```

<SeeLink src="verify/see/loop_entry.c" output="lc142-out" label="Step through this in See" />

### Trace on our example {#lc142-trace}

The first run follows the loop test of the code on our chain, and the second run follows the chain without the link back. Positions count from 0.

In phase 1 both pointers start at position 0. After step 1 `slow` is at position 1 and `fast` at position 2. After step 2 they are at positions 2 and 4, after step 3 at positions 3 and 6, and after step 4 at positions 4 and 3, because `fast` went from 6 back to 2 and on to 3. After step 5 both are at position 5, the node holding 4, so the pointers meet. That is $m + k = 2 + 3 = 5$ steps for `slow` and 10 for `fast`.

In phase 2 `slow` goes back to position 0 and `fast` stays at position 5. After step 1 they are at positions 1 and 6. After step 2 both are at position 2, the node holding 1, which is the answer.

With the link back removed, the last node has `next` equal to NULL. After step 3 `slow` is at position 3 and `fast` at position 6, the last node. The next double step cannot be made, since `fast->next` is NULL, so the loop stops and the function returns NULL.

<details><summary>Trace of the run</summary>

```text id="lc142-trace" output-of="trace_loop_entry.c"
phase 1, slow 1 node and fast 2 nodes per step:
start:  slow = node 0 (value 3)  fast = node 0 (value 3)
step 1:  slow = node 1 (value 8)  fast = node 2 (value 1)
step 2:  slow = node 2 (value 1)  fast = node 4 (value 9)
step 3:  slow = node 3 (value 6)  fast = node 6 (value 7)
step 4:  slow = node 4 (value 9)  fast = node 3 (value 6)
step 5:  slow = node 5 (value 4)  fast = node 5 (value 4)
they meet. phase 2: slow goes back to head, both move 1 node per step:
start:  slow = node 0 (value 3)  fast = node 5 (value 4)
step 1:  slow = node 1 (value 8)  fast = node 6 (value 7)
step 2:  slow = node 2 (value 1)  fast = node 2 (value 1)
result: node 2, value 1
== without the link back
phase 1, slow 1 node and fast 2 nodes per step:
start:  slow = node 0 (value 3)  fast = node 0 (value 3)
step 1:  slow = node 1 (value 8)  fast = node 2 (value 1)
step 2:  slow = node 2 (value 1)  fast = node 4 (value 9)
step 3:  slow = node 3 (value 6)  fast = node 6 (value 7)
result: NULL
```

</details>

### Cost and edge cases {#lc142-cost}

Phase 1 takes fewer than $m + L = n$ steps. After $m$ steps `slow` stands on the start of the loop, and from then on `fast` is at most $L - 1$ nodes ahead of it. Each further step makes the gap one node shorter, so the gap closes within another $L - 1$ steps. Phase 2 takes exactly $m$ steps. Together the walks take at most about $2n$ steps, which is $\Theta(n)$ time, and the only extra memory is two pointers, which is $\Theta(1)$ space. On our chain the walks take 5 and 2 steps, which is 7 in all, against 24 comparisons for the brute force.

Edge cases:

- An empty chain: `fast` is NULL at once, the loop does not run and the answer is NULL.
- A single node whose `next` is itself: after the first step both pointers are on that node, phase 2 stops at once and the answer is the node.
- The whole chain is one loop, so $m = 0$: phase 2 starts with both pointers on the same node and the head is returned.
- No loop: `fast` or `fast->next` becomes NULL and the answer is NULL.
- Equal values in different nodes: the pointers must be compared as addresses, never as the values stored in the nodes.


> [!NOTE] Interview corner
> **What to say aloud.** "Slow and fast tell me there is a loop when they meet. At the meeting node slow has walked $m + k$ steps and fast twice that, so $m + k$ is a whole number of laps, and $m$ more steps from the meeting node reach the start of the loop. A pointer restarted at the head also reaches it in $m$ steps. So I restart one pointer at the head and move both one node at a time. That is $O(n)$ time and $O(1)$ space."
>
> **Usual follow-ups.** The length of the loop: walk once round from the meeting node. Removing the loop: stop at the node whose `next` is the start of the loop and set that `next` to NULL. A chain that is one big loop, where the answer is the head.
>
> **Classic mistakes.** Restarting both pointers at the head. Moving `fast` two nodes in phase 2. Returning the meeting node instead of the start of the loop. Comparing values where addresses must be compared.

<Quiz id="q1" />

<Quiz id="q2" />

## The repeated number as a loop {#lc287}

Practise it on LeetCode: 287. Find the Duplicate Number.

An array `a` holds $n + 1$ integers, each between 1 and $n$. Because there are more numbers than possible values, some value must repeat. Exactly one value repeats, and it may appear more than twice. Return that value without changing the array and with $O(1)$ extra memory.

Our example is `a` = 4, 5, 1, 1, 6, 3, 2 with $n = 6$, which holds seven numbers from 1 to 6. The value 1 stands at positions 2 and 3, so the answer is 1. A second array, 1, 3, 4, 2, 2, 2 with $n = 5$, repeats the value 2 three times, and the value 5 is missing; its answer is 2.

### Brute force {#lc287-brute}

The direct method compares every pair of positions and returns the value of the first equal pair. With $n + 1$ numbers there are $(n + 1) \cdot n / 2$ pairs, which is 21 for $n = 6$ and about $5 \times 10^9$ for $n = 10^5$, so the time is $\Theta(n^2)$.

Other routes break one of the rules. Sorting a copy takes $\Theta(n \log n)$ time but $\Theta(n)$ extra memory, and sorting the array itself changes it. A table of $n + 1$ flags that marks the values already seen takes $\Theta(n)$ time and $\Theta(n)$ memory. A [binary search](/binary-search) on the value range, which counts how many numbers are at most `mid`, takes $\Theta(n \log n)$ time and $O(1)$ memory and is a valid answer. The walk below is faster.

<details><summary>Brute force program</summary>

```c title="repeated_brute.c"
#include <stdio.h>

/* Every pair of positions is compared; the first
   equal pair gives the repeated value, or -1. */
int repeated_brute(const int a[], int len)
{
    int i, j;

    for (i = 0; i < len; i++)
        for (j = i + 1; j < len; j++)
            if (a[i] == a[j])
                return a[i];
    return -1;
}

int main(void)
{
    int a[] = {4, 5, 1, 1, 6, 3, 2};
    int b[] = {1, 3, 4, 2, 2, 2};

    printf("repeated value: %d\n", repeated_brute(a, 7));
    printf("repeated value: %d\n", repeated_brute(b, 6));
    return 0;
}
```

```text output-of="repeated_brute.c"
repeated value: 1
repeated value: 2
```

</details>

### The key observation {#lc287-idea}

Read `a[i]` as a link: from position `i` the link goes to position `a[i]`. The positions are 0 to $n$ and the values are 1 to $n$, so every link points to a position from 1 to $n$ and no link points to position 0. Start a walk at position 0. It cannot return to 0, and it cannot go on for ever with only $n + 1$ positions, so after at most $n + 1$ links it visits a position for the second time. The array has become a chain with a lead-in and a loop, without a single node struct.

A repeated value is a position with two links pointing to it. If `a[j]` and `a[k]` both equal $v$, then $j \to v$ and $k \to v$. The start of the loop is such a position: one link enters it from the lead-in, since no link enters position 0 and so the start is not position 0, and one link closes the loop. Since exactly one value is repeated, the start of the loop is that value. Problem 1's two-phase walk finds it, with `a[slow]` in place of `slow->next`.

In our example the links are 0 to 4, 4 to 6, 6 to 2, 2 to 1, 1 to 5, 5 to 3 and 3 to 1. The lead-in is the four positions 0, 4, 6 and 2, so $m = 4$. The loop is 1, 5, 3, so $L = 3$. The start of the loop is position 1, and the two links into it come from positions 2 and 3, which are the two places where the value 1 is stored. If a value appears three times, three links enter its position and the start of the loop is still that position.

The walk starts at position 0 for a reason. Position 0 has no link into it, so it lies outside every loop, and phase 2 can restart there and walk exactly $m$ steps.

### The solution in C {#lc287-code}

The function never needs $n$, because it only reads the array. Both pointers hold positions. The first walk uses a `do` loop because `slow` and `fast` are equal before the first step, so a `while` would never run. In each round `slow` follows one link and `fast` follows two. When they meet, `slow` goes back to position 0 and the second walk moves both one link per step. The position where they meet is the start of the loop, and it is also the repeated value.

```c id="lc287-core"
int repeated(const int a[])
{
    int slow = 0, fast = 0;

    do {
        slow = a[slow];
        fast = a[a[fast]];
    } while (slow != fast);
    slow = 0;
    while (slow != fast) {
        slow = a[slow];
        fast = a[fast];
    }
    return slow;
}
```

<details><summary>Full program</summary>

```c title="repeated.c"
#include <stdio.h>

/* a holds n + 1 numbers from 1 to n, and exactly one
   value appears more than once. Returns that value
   without changing the array and without extra
   memory: a[i] is read as a link from position i to
   position a[i]. */
int repeated(const int a[])
{
    int slow = 0, fast = 0;

    do {
        slow = a[slow];
        fast = a[a[fast]];
    } while (slow != fast);
    slow = 0;
    while (slow != fast) {
        slow = a[slow];
        fast = a[fast];
    }
    return slow;
}

int main(void)
{
    int a[] = {4, 5, 1, 1, 6, 3, 2};
    int b[] = {1, 3, 4, 2, 2, 2};

    printf("repeated value: %d\n", repeated(a));
    printf("repeated value: %d\n", repeated(b));
    return 0;
}
```

</details>

```text id="lc287-out" output-of="repeated.c"
repeated value: 1
repeated value: 2
```

<SeeLink src="verify/see/repeated.c" output="lc287-out" label="Step through this in See" />

### Trace on our example {#lc287-trace}

The trace lists each pointer as a position with the value stored there, which is the position of the next step.

In phase 1 `slow` visits positions 4, 6, 2, 1, 5 and 3, and `fast` visits 6, 1, 3, 5, 1 and 3, two links at a time. For example, the first double step of `fast` goes from 0 to 4 and then to 6. They are both at position 3 after step 6, so they meet there. The start of the loop is position 1, and position 3 is $k = 2$ steps past it, since the links go from 1 to 5 to 3. Then $m + k = 4 + 2 = 6$ steps for `slow`, which is two laps of the loop of 3 positions.

In phase 2 `slow` restarts at position 0 and `fast` stays at position 3. After step 1 they are at positions 4 and 1. After step 2 they are at 6 and 5, after step 3 at 2 and 3, and after step 4 both are at position 1. That is $m = 4$ steps, and the answer is 1.

<details><summary>Trace of the run</summary>

```text id="lc287-trace" output-of="trace_repeated.c"
a = [4 5 1 1 6 3 2], n = 6, links i -> a[i]: 0->4 1->5 2->1 3->1 4->6 5->3 6->2
phase 1, slow 1 link and fast 2 links per step:
start:  slow = 0 (a[0] = 4)  fast = 0 (a[0] = 4)
step 1:  slow = 4 (a[4] = 6)  fast = 6 (a[6] = 2)
step 2:  slow = 6 (a[6] = 2)  fast = 1 (a[1] = 5)
step 3:  slow = 2 (a[2] = 1)  fast = 3 (a[3] = 1)
step 4:  slow = 1 (a[1] = 5)  fast = 5 (a[5] = 3)
step 5:  slow = 5 (a[5] = 3)  fast = 1 (a[1] = 5)
step 6:  slow = 3 (a[3] = 1)  fast = 3 (a[3] = 1)
they meet at position 3. phase 2: slow goes back to 0, both move 1 link per step:
start:  slow = 0 (a[0] = 4)  fast = 3 (a[3] = 1)
step 1:  slow = 4 (a[4] = 6)  fast = 1 (a[1] = 5)
step 2:  slow = 6 (a[6] = 2)  fast = 5 (a[5] = 3)
step 3:  slow = 2 (a[2] = 1)  fast = 3 (a[3] = 1)
step 4:  slow = 1 (a[1] = 5)  fast = 1 (a[1] = 5)
result: 1 (position 1 is reached from 2 positions, so the value 1 is stored twice)
```

</details>

### Cost and edge cases {#lc287-cost}

Phase 1 makes at most $n + 1$ steps and phase 2 makes $m$ steps. Each step reads the array once or twice, so the time is $\Theta(n)$. The extra memory is two integers, which is $\Theta(1)$, and the array is only read. Our example takes 6 and 4 steps, 10 in all, against 21 comparisons for the pairs. For $n = 10^5$ the walk reads the array about $2 \times 10^5$ times where the pairs need about $5 \times 10^9$ comparisons.

Edge cases:

- The smallest input, 1, 1 with $n = 1$: the links are 0 to 1 and 1 to 1, a loop of one position, and the answer is 1.
- A value repeated four times, as in 2, 2, 2, 2 with $n = 3$: four links enter position 2, and the answer is 2.
- The repeated value in the last position, as in 1, 2, 3, 4, 4 with $n = 4$: position 4 links to itself, and the answer is 4.
- The repeated value in the first position, as in 4, 4, 1, 2, 3: the walk goes 0 to 4 to 3 to 2 to 1 to 4, so $m = 1$ and the answer is 4.
- A missing value, as in the second array of the example: the position 5 is never reached and nothing else changes.


> [!NOTE] Interview corner
> **What to say aloud.** "I read `a[i]` as a pointer from position `i` to position `a[i]`. The values are 1 to $n$, so nothing points to position 0, and the walk from 0 must enter a loop. The start of the loop has two links into it, so it is the repeated value. I run slow and fast, restart slow at 0 and move both one link at a time. That is $O(n)$ time and $O(1)$ memory, and the array is not changed."
>
> **Usual follow-ups.** If the array may be changed, mark each value seen by making the number at that position negative, or sort. If $O(n)$ memory is allowed, a table of flags finds the value in one pass. Binary search on the value range uses $O(1)$ memory and $O(n \log n)$ time. If several values repeat, the walk from 0 finds the loop on its own path only, and the statement promises exactly one.
>
> **Classic mistakes.** Treating the values as 0-based positions, since they run from 1 to $n$ and the positions from 0 to $n$. Starting the two pointers at different places. Moving `fast` two links in phase 2. Returning the meeting position instead of the start of the loop. Writing a `while` where a `do` loop is needed.

<Quiz id="q3" />

<Quiz id="q4" />

## One walk, two shapes {#walk}

Both problems run the same two walks. The first walk finds a meeting point inside the loop. The second walk moves one pointer from the start and one from the meeting point, one step at a time, and they meet where the loop begins, because the steps from the start to the loop's entry equal the steps from the meeting point to the entry, up to whole laps. In a chain of nodes the entry is a node. In an array that is read as links, the entry is the repeated value. The time is linear and the extra space is two variables in both cases.

As a last exercise, take the array 3, 1, 3, 4, 2 with $n = 4$, draw the links from each position to the position stored in it, and find where the walk from position 0 enters its loop. Then add a few lines to the second problem that count the positions in the loop by walking once round from the meeting point.

<Quiz id="q5" />
