---
title: "Linked List Techniques: Reversal, Fast and Slow Pointers, Merging"
slug: "dsa-linked-lists"
date: "2024-05-09T10:44:08.435Z"
updated: "2026-12-14"
description: "Most linked-list problems in exams and interviews are solved with a handful of techniques: turning the arrows round, two pointers that move at different speeds, and a dummy node that gives a new list a place to start. This chapter builds each one in C, proves why Floyd's cycle algorithm finds the start of a loop, and applies them to a set of classic problems."
tags: [data-structures, linked-list, algorithms, fast-and-slow-pointers, floyd-cycle-detection, c, interview-preparation]
series: "Data Structures and Algorithms"
series_order: 17
teaches: [reverse-iterative-and-recursive, reverse-in-groups, floyd-cycle-detection, cycle-start-proof, middle-node, nth-from-end-one-pass, merge-two-sorted-lists-dummy-head, merge-sort-on-list, palindrome-list, intersection-point, rotate-list, remove-duplicates-list, clone-random-pointer-interleaving, add-numbers-as-lists, partition-list, reorder-list, flatten-multilevel-list]
mentions: [two-pointers, recursion-stack-space, merge-sort-on-linked-lists, merge-procedure, stability-of-merge, header-sentinel-node, pointer-to-pointer-head-update, doubly-linked-node, hash-set-hash-map-applications, lru-cache-hash-plus-dll, auxiliary-vs-total-space]
prerequisites: [introduction-to-linked-lists, doubly-linked-lists-one-step-at-a-time, recursion-in-c, merge-sort, array-problem-patterns]
merged_from: [dsa-linked-lists]
---

[Singly linked lists](/introduction-to-linked-lists) built a list one operation at a time: insert, delete, search, free. Exam and interview problems on lists ask for more, such as reversing a list, finding its middle, detecting a loop or merging two lists, and nearly all of them are solved by a small set of techniques. Reversal turns every arrow of a list round with three pointers. Two pointers that move at different speeds find the middle, the n-th node from the end and a cycle without counting the nodes first. A dummy node gives a list under construction a fixed place to start, which keeps merging and partitioning short. The practice problems at the end combine two or three of these techniques each.

**Prerequisites:** [Singly linked lists](/introduction-to-linked-lists) for nodes, `head` and [the dummy node](/introduction-to-linked-lists#sentinel), [doubly linked lists](/doubly-linked-lists-one-step-at-a-time) for one practice problem, [recursion](/recursion-in-c) for the recursive reversal, and [two pointers on arrays](/array-problem-patterns), whose ideas carry over to lists. The animations come from [Strux](/strux-the-dsa-workbench).

## The node and three helpers {#setup}

Every program in this chapter uses the node from the previous chapters, a `struct node` with an `int data` and a pointer `next`, and three small helpers. `build` makes a list holding the values of an array in order, `print` writes a list on one line, and `free_list` [returns every node to the heap](/introduction-to-linked-lists#freeing). Positions are counted from 0, so "the node at position 2" is the third node, and a list is written as its values in order, such as 10 20 30 40.

List code goes wrong in ways that print nothing: a node read after it was freed, a link that skips a node and leaks it. While practising, compile with `-fsanitize=address,undefined`. The program then stops at the first use of freed memory and, at exit on Linux, lists every node that was never freed (Apple's compilers on macOS leave out this leak check) ([sanitizers](/secure-coding-in-c) explains both). Every program in this chapter runs clean that way.

## Reversing a list {#reverse}

Reversing a list (LeetCode 206) is the most common linked-list question, and later techniques reuse it: the palindrome check and the reorder problem both reverse half a list. No node moves and no value is copied. Each node's `next` pointer is turned round to point at the node before it, and the old last node becomes the new head.

The loop keeps three pointers. `prev` is the first node of the part already reversed (NULL at the start), `curr` is the next node to turn round, and `next` saves the rest of the list. For 10 20 30 40 the loop makes four passes:

| Pass | Turns the arrow of | Reversed part | Still to do |
|:--|:--|:--|:--|
| 1 | 10 | 10 | 20 30 40 |
| 2 | 20 | 20 10 | 30 40 |
| 3 | 30 | 30 20 10 | 40 |
| 4 | 40 | 40 30 20 10 | none |

![Two rows of four nodes, 10, 20, 30 and 40. Top row, before the third pass: 20 points to 10 and 10 points to NULL, while 30 still points to 40 and 40 to NULL; prev is on 20 and curr on 30. Bottom row, after the third pass: 30 now points to 20; prev is on 30, and curr and next are both on 40.](figures/reverse-step.svg)

*Figure 1. One pass of the reversal loop. Saving `next` comes first, because turning the arrow of 30 destroys the only link to 40.*

Each pass makes three moves in a fixed order. First `next = curr->next` saves the rest of the list. Then `curr->next = prev` turns the arrow. Last, `prev` and `curr` step forward. The order of the first two matters: once `curr->next` has been overwritten, nothing points to the rest of the list any more, and it is lost.

<StruxReplay input="verify/strux/sll-reverse-4.json" label="Watch this reversal in Strux" />

```c id="reverse-core"
// turn the list round and return its new first node
struct node *reverse(struct node *head)
{
    struct node *prev = NULL;
    struct node *curr = head;
    struct node *next;
    while (curr != NULL) {
        next = curr->next;      // 1. remember the rest of the list
        curr->next = prev;      // 2. turn this node's arrow round
        prev = curr;            // 3. step both pointers forward
        curr = next;
    }
    return prev;
}

// the same, by recursion: reverse the rest, then hang head at its end
struct node *reverse_rec(struct node *head)
{
    if (head == NULL || head->next == NULL)
        return head;
    struct node *first = reverse_rec(head->next);
    head->next->next = head;    // the old second node points back
    head->next = NULL;          // head is now the last node
    return first;
}
```

A list of n nodes takes n passes, so the time is $\Theta(n)$, and the three pointers are $\Theta(1)$ auxiliary space. The empty list needs no special case: the loop never runs and `reverse` returns NULL. The caller must store the result, as in `head = reverse(head)`. A caller that forgets keeps pointing at the old first node, which is now the last node, and the list appears to hold one value.

<Quiz id="q1" />

### Reversing recursively {#reverse-recursive}

The recursive version reverses everything after the head first. For 10 20 30 40, the call on 10 calls itself on 20, which calls itself on 30, which calls itself on 40. A list of one node is already reversed, so that call returns 40. Back in the call on 30, the rest is now 40 alone, and `head->next` still points at 40, which is the last node of the reversed rest. `head->next->next = head` makes 40 point to 30, and `head->next = NULL` makes 30 the end. The call on 20 then hangs 20 after 30 in the same way, and the call on 10 hangs 10 after 20. Every call returns 40, the new first node, unchanged.

The time is again $\Theta(n)$, but the space is different. All n calls are active at once when the deepest one runs, so the [call stack](/performance-of-algorithms#stack-space) holds n frames and the auxiliary space is $\Theta(n)$. Interviewers ask for the space of the recursive version for exactly this reason, and on a long list the recursion can overflow the stack.

> [!REALRUN] On a real machine
>
> The program below builds a list of a million nodes, reverses it with the loop, and then calls `reverse_rec` on it. On x86-64 Linux with gcc, the run printed:
>
> ```text output-of="deep.c"
> stack limit: 8192 KiB
> iterative: 1000000 nodes reversed, first is now 1000000
> ```
>
> The second line from the recursive call never appears. A million nested calls need more stack than the 8192 KiB the process is given, and the operating system ends the program with a segmentation fault. The loop reversed the same list without trouble.

<details><summary>Full program</summary>

```c title="deep.c"
#include <stdio.h>
#include <stdlib.h>
#include <sys/resource.h>

struct node {
    int data;
    struct node *next;
};

struct node *reverse(struct node *head)
{
    struct node *prev = NULL;
    struct node *curr = head;
    struct node *next;
    while (curr != NULL) {
        next = curr->next;
        curr->next = prev;
        prev = curr;
        curr = next;
    }
    return prev;
}

struct node *reverse_rec(struct node *head)
{
    if (head == NULL || head->next == NULL)
        return head;
    struct node *first = reverse_rec(head->next);
    head->next->next = head;
    head->next = NULL;
    return first;
}

int main(int argc, char *argv[])
{
    int n = (argc > 1) ? atoi(argv[1]) : 1000000;
    struct rlimit rl;
    if (getrlimit(RLIMIT_STACK, &rl) == 0 && rl.rlim_cur != RLIM_INFINITY)
        printf("stack limit: %lu KiB\n", (unsigned long)(rl.rlim_cur / 1024));
    struct node *head = NULL;
    for (int i = n; i >= 1; i--) {
        struct node *p = malloc(sizeof *p);
        if (p == NULL)
            return 1;
        p->data = i;
        p->next = head;
        head = p;
    }
    head = reverse(head);
    printf("iterative: %d nodes reversed, first is now %d\n", n, head->data);
    fflush(stdout);
    head = reverse_rec(head);
    printf("recursive: first is now %d\n", head->data);
    while (head != NULL) {
        struct node *next = head->next;
        free(head);
        head = next;
    }
    return 0;
}
```

</details>

<Quiz id="q2" />

### Reversing in groups of k {#reverse-groups}

LeetCode 25 reverses a list in blocks of k nodes and leaves a last block shorter than k as it is. For 1 2 3 4 5 6 7 8 and k = 3, the blocks 1 2 3 and 4 5 6 are reversed and 7 8 stays, giving 3 2 1 6 5 4 7 8.

The function first walks k steps to check that a full block exists. The node it stops on, `end`, is the first node after the block. If the list runs out sooner, the block is short and the function returns it unchanged. Otherwise a recursive call handles everything from `end` on and returns the new first node of that part. The block is then reversed with the usual loop, with one change: `prev` starts at the result of the recursive call instead of NULL. The block's old first node, which becomes its last, therefore points straight at the reversed rest, and no separate step joins the pieces.

```c id="groups-core"
// reverse every full group of k nodes; a shorter last group stays as it is
struct node *reverse_k(struct node *head, int k)
{
    if (k < 2)
        return head;
    struct node *end = head;
    for (int i = 0; i < k; i++) {        // is there a full group?
        if (end == NULL)
            return head;
        end = end->next;
    }
    struct node *prev = reverse_k(end, k);   // everything after the group
    struct node *curr = head;
    while (curr != end) {                // turn the group round onto it
        struct node *next = curr->next;
        curr->next = prev;
        prev = curr;
        curr = next;
    }
    return prev;
}
```

Each node is visited twice, once by the check and once by the reversal, so the time is $\Theta(n)$. There is one call per block, so the stack holds about $n/k$ frames. With k = 8 the whole list is one block, and the function becomes a plain reversal.

<details><summary>Full program</summary>

```c title="reverse.c"
#include <stdio.h>
#include <stdlib.h>

struct node {
    int data;
    struct node *next;
};

// a new list holding v[0], v[1], ..., v[n-1] in that order
struct node *build(const int v[], int n)
{
    struct node *head = NULL;
    for (int i = n - 1; i >= 0; i--) {
        struct node *p = malloc(sizeof *p);
        if (p == NULL)
            exit(1);
        p->data = v[i];
        p->next = head;
        head = p;
    }
    return head;
}

void print(const char *label, const struct node *p)
{
    printf("%s", label);
    for (; p != NULL; p = p->next)
        printf(" %d", p->data);
    printf("\n");
}

void free_list(struct node *p)
{
    while (p != NULL) {
        struct node *next = p->next;
        free(p);
        p = next;
    }
}

// turn the list round and return its new first node
struct node *reverse(struct node *head)
{
    struct node *prev = NULL;
    struct node *curr = head;
    struct node *next;
    while (curr != NULL) {
        next = curr->next;      // 1. remember the rest of the list
        curr->next = prev;      // 2. turn this node's arrow round
        prev = curr;            // 3. step both pointers forward
        curr = next;
    }
    return prev;
}

// the same, by recursion: reverse the rest, then hang head at its end
struct node *reverse_rec(struct node *head)
{
    if (head == NULL || head->next == NULL)
        return head;
    struct node *first = reverse_rec(head->next);
    head->next->next = head;    // the old second node points back
    head->next = NULL;          // head is now the last node
    return first;
}

// reverse every full group of k nodes; a shorter last group stays as it is
struct node *reverse_k(struct node *head, int k)
{
    if (k < 2)
        return head;
    struct node *end = head;
    for (int i = 0; i < k; i++) {        // is there a full group?
        if (end == NULL)
            return head;
        end = end->next;
    }
    struct node *prev = reverse_k(end, k);   // everything after the group
    struct node *curr = head;
    while (curr != end) {                // turn the group round onto it
        struct node *next = curr->next;
        curr->next = prev;
        prev = curr;
        curr = next;
    }
    return prev;
}

int main(void)
{
    int v[] = {10, 20, 30, 40};
    struct node *head = build(v, 4);
    print("list:       ", head);
    head = reverse(head);
    print("reversed:   ", head);
    head = reverse_rec(head);
    print("and back:   ", head);
    free_list(head);
    print("empty list: ", reverse(NULL));

    int w[] = {1, 2, 3, 4, 5, 6, 7, 8};
    head = build(w, 8);
    head = reverse_k(head, 3);
    print("groups of 3:", head);
    head = reverse_k(head, 8);
    print("group of 8: ", head);
    free_list(head);
    return 0;
}
```

```text output-of="reverse.c"
list:        10 20 30 40
reversed:    40 30 20 10
and back:    10 20 30 40
empty list:
groups of 3: 3 2 1 6 5 4 7 8
group of 8:  8 7 4 5 6 1 2 3
```

</details>

> [!DEEPER] Going deeper: reversal without recursion, and a part of a list
>
> The group reversal can run in $\Theta(1)$ space. Keep a pointer `before` to the node just before the current block (a dummy node before the head at the start). Reverse the block with the loop, starting `prev` at the node after the block, then set `before->next` to the block's new first node and move `before` to its new last node, which is the block's old first node. LeetCode 92 (Reverse Linked List II) uses the same steps once: walk to the node before position `left`, reverse the next `right − left + 1` nodes, and reconnect both ends.

> [!STRUX] Practice in Strux
> - [Reverse (recursive)](strux:topic/sll-reverse-rec) shows one stack frame per node; predict which arrow turns first on the way back up.
> - [Reverse in groups of k](strux:topic/sll-reverse-groups) has a preset with a short last group; watch the block's old first node link to the reversed rest.

## Fast and slow pointers: the middle node {#middle}

An array knows its length, and its middle is one division away. A list does not, and counting the nodes first costs a whole extra pass. Two pointers that start together and move at different speeds find the middle in one pass. They are the list form of the [two-pointer patterns](/array-problem-patterns) on arrays.

`slow` moves one node per step and `fast` moves two. When `fast` can no longer make a double step, it has covered the list and `slow` has covered half of it. For 10 20 30 40 50 60, after three steps `slow` is on 40 and `fast` has run past the end to NULL. For 3 1 4 1 5, after two steps `slow` is on 4 and `fast` is on the last node, which has no node after it. In general `slow` takes $\lfloor n/2 \rfloor$ steps and stops at position $\lfloor n/2 \rfloor$.

<StruxReplay input="verify/strux/middle-even.json" label="Watch slow and fast in Strux" />

```c id="middle-core"
// the middle node (the second of the two middles when the length is even)
struct node *middle(struct node *head)
{
    struct node *slow = head;
    struct node *fast = head;
    while (fast != NULL && fast->next != NULL) {
        slow = slow->next;
        fast = fast->next->next;
    }
    return slow;
}
```

A list of even length has two middles, and this loop returns the second one: 40 rather than 30 in the six-node list. LeetCode 876 asks for exactly that. Splitting a list into halves needs the first middle instead, the last node of the left half. Starting `fast` one node ahead, at `head->next`, stops `slow` one node earlier on even lengths and at the same node on odd lengths, at position $\lfloor (n-1)/2 \rfloor$. Merge sort and the palindrome check below use that version.

The loop tests `fast != NULL` before `fast->next != NULL`. The `&&` operator evaluates its right side only when the left side is true, so the second test never reads through a NULL pointer. Both tests are needed, because the step `fast->next->next` reads the `next` field of `fast->next`.

<Quiz id="q3" />

## The n-th node from the end in one pass {#nth-from-end}

Removing the n-th node from the end (LeetCode 19, with n = 1 for the last node) is easy in two passes: count the length L, then remove the node at position $L - n$. The one-pass method uses a fixed gap instead of a speed difference. A pointer `lead` first moves n nodes ahead of a pointer `lag`. Then both move one node at a time until `lead` is on the last node, and the gap guarantees that `lag` is then just before the node to remove.

Both pointers start at a dummy node placed before the head. The dummy makes `lag` stop one node before the target, which is where the unlinking happens, and it gives the head a node before it, so removing the head needs no special case. For 1 2 3 4 5 and n = 2, `lead` moves two nodes ahead to 2, the two pointers then move three times together, `lead` ends on 5 and `lag` on 3, and the 4 after it is unlinked: 1 2 3 5.

```c id="nth-core"
// unlink and free the n-th node from the end (n = 1 is the last); 0 if there is none
int remove_nth_from_end(struct node **head, int n)
{
    if (n < 1)
        return 0;
    struct node dummy = {0, *head};
    struct node *lead = &dummy, *lag = &dummy;
    for (int i = 0; i < n; i++) {        // lead goes n nodes ahead
        if (lead->next == NULL)
            return 0;                    // fewer than n nodes
        lead = lead->next;
    }
    while (lead->next != NULL) {         // walk together until lead is last
        lead = lead->next;
        lag = lag->next;
    }
    struct node *gone = lag->next;       // lag stops just before it
    lag->next = gone->next;
    free(gone);
    *head = dummy.next;
    return 1;
}
```

When n equals the length, `lead` reaches the last node during its head start, `lag` never leaves the dummy, and the head itself is unlinked and freed; `*head = dummy.next` then hands the caller the new first node. This is why the function takes [a pointer to the head](/introduction-to-linked-lists#insert-front). When n is larger than the length, the function reports failure through its return value and changes nothing.

The time is $\Theta(L)$ and the space $\Theta(1)$. "One pass" means that the list is read once from front to back. The two pointers together make about as many moves as counting and walking would, and `lag` reads again every node that `lead` has passed, so the one-pass version does no less work; interviewers ask for it because it shows the fixed-gap idea, which reappears in other problems.

<Quiz id="q4" />

## Detecting a cycle with Floyd's algorithm {#floyd}

In a list with a cycle, the last node's `next` points back to an earlier node instead of NULL, so a traversal never ends. A wrong link in an insertion can create one. One way to detect it remembers the address of every node visited in a [hash set](/hashing#in-practice) and stops at the first address seen twice, which costs $\Theta(n)$ extra space. Floyd's algorithm, also called the tortoise and the hare, uses the two pointers of `middle` and $\Theta(1)$ space.

The two pointers move exactly as in `middle`, and after each step the loop also checks `if (slow == fast)` and reports a cycle when it holds. If the list ends, `fast` reaches NULL and the function reports that there is no cycle. If there is a cycle, both pointers eventually enter it and can never leave. From then on, every step moves `fast` two nodes and `slow` one, so the distance from `fast` forward to `slow` along the loop shrinks by exactly one per step. It reaches zero, and the pointers stand on the same node. They cannot jump past each other, because the distance falls one node at a time.

![A list drawn as the letter rho. The nodes 10 and 20 lead in from the left; 20 points to 30, the first node of a ring of five nodes, 30, 40, 50, 60 and 70, and 70 points back to 30. Labels: mu = 2 nodes before the loop, lambda = 5 nodes in the loop. The meeting point, 60, is marked after 5 steps. A note below says that from 60 two steps, to 70 and then 30, reach the start, and from the head two steps, to 20 and then 30, reach it too.](figures/rho.svg)

*Figure 2. The list 10 to 70 with 70 linked back to 30. Slow and fast first meet at 60, which is as far from the loop's start as the head is.*

Take 10 20 30 40 50 60 70 with the last node linked back to 30, as in Figure 2. Two nodes lead in to the loop and the loop has five nodes. After 5 steps `slow` has moved 5 nodes and `fast` 10, and both are on 60.

## Where the cycle starts, and why {#cycle-start}

LeetCode 142 asks for the node where the cycle begins. After the meeting, move one pointer back to the head and leave the other at the meeting point. Then move both one node at a time. They meet again exactly at the start of the loop.

> [!THEOREM] The restart finds the loop's start
> Let $\mu$ be the number of nodes before the loop and $\lambda$ the number of nodes in it. If slow and fast first meet after slow has taken $t$ steps, then a pointer from the head and a pointer from the meeting point, moving one node per step, first meet at the loop's start, after $\mu$ steps.

> [!PROOF]
> When they meet, slow has taken $t$ steps and fast $2t$, and both are in the loop. Count positions in the loop from its start: slow is at $(t - \mu) \bmod \lambda$ and fast at $(2t - \mu) \bmod \lambda$. The two positions are equal, so their difference is a whole number of laps:
>
> $$
> (2t - \mu) - (t - \mu) = t \equiv 0 \pmod{\lambda}.
> $$
>
> So $t$ is a multiple of $\lambda$. A pointer at the meeting point that moves $\mu$ more nodes reaches position
>
> $$
> (t - \mu + \mu) \bmod \lambda = t \bmod \lambda = 0,
> $$
>
> the loop's start. A pointer from the head also needs exactly $\mu$ steps to reach the loop's start, and before that it is outside the loop, so the two cannot meet earlier.

In Figure 2, $t = 5$ is a multiple of $\lambda = 5$. The meeting point 60 is $t - \mu = 3$ nodes into the loop, so two more steps, 60 to 70 to 30, reach the start, and a pointer from the head reaches 30 in $\mu = 2$ steps as well. The same holds when $\mu$ is longer than the loop: the pointer at the meeting point then goes round several whole laps while the other walks in.

The pointers first meet when $t$ is the smallest positive multiple of $\lambda$ that is at least $\mu$, since slow must be in the loop. That is at most $\mu + \lambda$ steps, the number of nodes, so finding the meeting point and then the start takes $\Theta(n)$ time and $\Theta(1)$ space. The loop's length follows too: from the meeting point, one pointer goes round until it is back, which takes $\lambda$ steps.

<Quiz id="q5" />

<Quiz id="q6" />

## Removing the loop {#remove-loop}

To break the cycle, find the node whose `next` is the loop's start (the last node of the list) and set that `next` to NULL. The function below does this in three phases: Floyd's detection, the restart that finds the start, and a walk round the loop from the start to the node just before it.

```c id="loop-core"
// find where the loop begins and break it there; 1 if there was a loop
int remove_loop(struct node *head)
{
    struct node *slow = head, *fast = head;
    while (fast != NULL && fast->next != NULL) {
        slow = slow->next;
        fast = fast->next->next;
        if (slow == fast)
            break;
    }
    if (fast == NULL || fast->next == NULL)
        return 0;
    slow = head;
    while (slow != fast) {
        slow = slow->next;
        fast = fast->next;
    }
    while (fast->next != slow)
        fast = fast->next;
    fast->next = NULL;
    return 1;
}
```

The case to test is a loop that starts at the head, so that the whole list is [a ring](/circular-linked-lists-one-step-at-a-time#ring). For 4 8 15 16 23 with 23 linked back to 4, $\mu = 0$ and $\lambda = 5$, and slow and fast meet on 4 itself after 5 steps. The restart loop ends at once, because `slow` is already equal to `fast`, and the last loop walks `fast` four nodes round to 23 and cuts its link. A tempting shortcut finds the node before the start in the second phase, by moving both pointers until `slow->next == fast->next`. On a ring that condition already holds at the head, and the shortcut sets `head->next` to NULL, which loses every node after the head.

<StruxReplay input="verify/strux/floyd-whole-loop.json" label="Watch the whole-ring case in Strux" />

<details><summary>Full program</summary>

```c title="runners.c"
#include <stdio.h>
#include <stdlib.h>

struct node {
    int data;
    struct node *next;
};

// a new list holding v[0], v[1], ..., v[n-1] in that order
struct node *build(const int v[], int n)
{
    struct node *head = NULL;
    for (int i = n - 1; i >= 0; i--) {
        struct node *p = malloc(sizeof *p);
        if (p == NULL)
            exit(1);
        p->data = v[i];
        p->next = head;
        head = p;
    }
    return head;
}

void print(const char *label, const struct node *p)
{
    printf("%s", label);
    for (; p != NULL; p = p->next)
        printf(" %d", p->data);
    printf("\n");
}

void free_list(struct node *p)
{
    while (p != NULL) {
        struct node *next = p->next;
        free(p);
        p = next;
    }
}

// the middle node (the second of the two middles when the length is even)
struct node *middle(struct node *head)
{
    struct node *slow = head;
    struct node *fast = head;
    while (fast != NULL && fast->next != NULL) {
        slow = slow->next;
        fast = fast->next->next;
    }
    return slow;
}

// 1 if following next from head never reaches NULL
int has_cycle(struct node *head)
{
    struct node *slow = head;
    struct node *fast = head;
    while (fast != NULL && fast->next != NULL) {
        slow = slow->next;
        fast = fast->next->next;
        if (slow == fast)
            return 1;
    }
    return 0;
}

// unlink and free the n-th node from the end (n = 1 is the last); 0 if there is none
int remove_nth_from_end(struct node **head, int n)
{
    if (n < 1)
        return 0;
    struct node dummy = {0, *head};
    struct node *lead = &dummy, *lag = &dummy;
    for (int i = 0; i < n; i++) {        // lead goes n nodes ahead
        if (lead->next == NULL)
            return 0;                    // fewer than n nodes
        lead = lead->next;
    }
    while (lead->next != NULL) {         // walk together until lead is last
        lead = lead->next;
        lag = lag->next;
    }
    struct node *gone = lag->next;       // lag stops just before it
    lag->next = gone->next;
    free(gone);
    *head = dummy.next;
    return 1;
}

// find where the loop begins and break it there; 1 if there was a loop
int remove_loop(struct node *head)
{
    struct node *slow = head, *fast = head;
    while (fast != NULL && fast->next != NULL) {
        slow = slow->next;
        fast = fast->next->next;
        if (slow == fast)
            break;
    }
    if (fast == NULL || fast->next == NULL)
        return 0;
    slow = head;
    while (slow != fast) {
        slow = slow->next;
        fast = fast->next;
    }
    while (fast->next != slow)
        fast = fast->next;
    fast->next = NULL;
    return 1;
}

// link the last node back to the node at 0-based position pos
void make_loop(struct node *head, int pos)
{
    struct node *target = head, *last = head;
    for (int i = 0; i < pos; i++)
        target = target->next;
    while (last->next != NULL)
        last = last->next;
    last->next = target;
}

// phase 1 of Floyd's algorithm, reporting where and when the pointers meet
void trace_meeting(struct node *head)
{
    struct node *slow = head, *fast = head;
    int steps = 0;
    do {
        slow = slow->next;
        fast = fast->next->next;
        steps++;
    } while (slow != fast);
    printf("slow and fast meet at %d after %d steps\n", slow->data, steps);
}

int main(void)
{
    int six[] = {10, 20, 30, 40, 50, 60}, five[] = {3, 1, 4, 1, 5};
    struct node *a = build(six, 6), *b = build(five, 5);
    printf("middle of 10..60: %d\n", middle(a)->data);
    printf("middle of 3 1 4 1 5: %d\n", middle(b)->data);
    printf("cycle in 10..60: %d\n", has_cycle(a));
    free_list(a);
    free_list(b);

    int one_to_five[] = {1, 2, 3, 4, 5};
    struct node *h = build(one_to_five, 5);
    remove_nth_from_end(&h, 2);
    print("2nd from end removed:", h);
    remove_nth_from_end(&h, 4);
    print("4th from end removed:", h);
    printf("9th from end: %d\n", remove_nth_from_end(&h, 9));
    free_list(h);

    int seven[] = {10, 20, 30, 40, 50, 60, 70};
    h = build(seven, 7);
    make_loop(h, 2);                                 // 70 -> 30
    printf("cycle after 70 -> 30: %d\n", has_cycle(h));
    trace_meeting(h);
    printf("loop removed: %d\n", remove_loop(h));
    print("list now:", h);
    free_list(h);

    int ring[] = {4, 8, 15, 16, 23};
    h = build(ring, 5);
    make_loop(h, 0);                                 // 23 -> 4, the whole list
    trace_meeting(h);
    printf("loop removed: %d\n", remove_loop(h));
    print("list now:", h);
    free_list(h);
    return 0;
}
```

```text output-of="runners.c"
middle of 10..60: 40
middle of 3 1 4 1 5: 4
cycle in 10..60: 0
2nd from end removed: 1 2 3 5
4th from end removed: 2 3 5
9th from end: 0
cycle after 70 -> 30: 1
slow and fast meet at 60 after 5 steps
loop removed: 1
list now: 10 20 30 40 50 60 70
slow and fast meet at 4 after 5 steps
loop removed: 1
list now: 4 8 15 16 23
```

</details>

> [!DEEPER] Going deeper: Brent's algorithm
>
> Richard Brent's cycle detection moves only one pointer. It parks a pointer at a node and lets the other run ahead up to a power-of-two number of steps; if the runner comes back to the parked node, the number of steps it took is the loop's length $\lambda$. Otherwise the parked pointer jumps to the runner and the limit doubles. With $\lambda$ known, a pointer sent $\lambda$ nodes ahead of another from the head meets it at the loop's start. It makes fewer pointer moves than Floyd's algorithm on average, with the same $\Theta(1)$ space.

> [!STRUX] Practice in Strux
> - [Pointer puzzles](strux:course/pointer-tricks) walks through the middle, the k-th node from the end, both Floyd topics, merging, intersection and the palindrome check in order.
> - [K-th node from the end](strux:topic/sll-kth-end) has presets for k = 1, k equal to the length and a list that is too short; predict where the trailer stops.
> - [Detect a loop (Floyd)](strux:topic/sll-floyd-detect) draws the rho; try the preset without a loop and watch fast reach NULL.

## Merging two sorted lists with a dummy head {#merge}

Merging two sorted lists (LeetCode 21) works like the [merge of two sorted arrays](/merge-sort#merge), with one difference: nothing is copied. The merged list is made of the same nodes, relinked.

A pointer `tail` marks the last node of the merged list so far. It starts at a dummy node declared on the stack, so attaching the first real node is the same assignment as attaching any other, `tail->next = a`. Without the dummy, the code would need a separate step to choose the first node and set the head. Each step compares the two front nodes, attaches the smaller one after `tail`, and moves that list on. When one list runs out, a single assignment attaches the whole rest of the other. The result is `dummy.next`. The dummy itself disappears with the function's stack frame and was never part of the list.

For 1 4 7 9 and 2 3 8, the comparisons take 1, 2, 3, 4, 7 and 8 in turn. After the sixth comparison the second list is empty, and 9 is attached without a comparison, giving 1 2 3 4 7 8 9. A merge of lists with m and n nodes makes at most $m + n - 1$ comparisons, which is 6 here, takes $\Theta(m + n)$ time and needs $\Theta(1)$ extra space. On equal values the `<=` takes the node from the first list, so equal values keep their order and the merge is stable.

<StruxReplay input="verify/strux/merge-lists.json" label="Watch the merge in Strux" />

```c id="merge-core"
// merge two sorted lists into one sorted list, reusing their nodes
struct node *merge(struct node *a, struct node *b)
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
    tail->next = (a != NULL) ? a : b;
    return dummy.next;
}
```

## Merge sort on a list {#merge-sort}

With `merge` and a split, a list can be sorted in $\Theta(n \log n)$ time without any buffer (LeetCode 148). [Merge sort](/merge-sort#linked-lists) develops the algorithm and its analysis; the list version needs one detail that is easy to get wrong.

The split must cut after the first middle. Suppose it used `middle` from above, which returns the second middle, and cut after that node. For the two-node list 5 1, the second middle is 1, the left half is still 5 1 and the right half is empty, so the recursive call on the left half is the same call again, and the recursion never ends. Starting `fast` at `head->next` makes `slow` stop at the first middle, the left half gets $\lceil n/2 \rceil$ nodes and the right half $\lfloor n/2 \rfloor$, and every call works on a shorter list. Sorting 38 27 43 3 9 82 10 this way gives 3 9 10 27 38 43 82. The recursion uses $\Theta(\log n)$ stack, and the merges keep the sort stable.

<details><summary>Full program</summary>

```c title="merge.c"
#include <stdio.h>
#include <stdlib.h>

struct node {
    int data;
    struct node *next;
};

// a new list holding v[0], v[1], ..., v[n-1] in that order
struct node *build(const int v[], int n)
{
    struct node *head = NULL;
    for (int i = n - 1; i >= 0; i--) {
        struct node *p = malloc(sizeof *p);
        if (p == NULL)
            exit(1);
        p->data = v[i];
        p->next = head;
        head = p;
    }
    return head;
}

void print(const char *label, const struct node *p)
{
    printf("%s", label);
    for (; p != NULL; p = p->next)
        printf(" %d", p->data);
    printf("\n");
}

void free_list(struct node *p)
{
    while (p != NULL) {
        struct node *next = p->next;
        free(p);
        p = next;
    }
}

// merge two sorted lists into one sorted list, reusing their nodes
struct node *merge(struct node *a, struct node *b)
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
    tail->next = (a != NULL) ? a : b;
    return dummy.next;
}

// cut a list of two or more nodes after its first middle; return the second half
struct node *split(struct node *head)
{
    struct node *slow = head;
    struct node *fast = head->next;      // one ahead: slow stops at the first middle
    while (fast != NULL && fast->next != NULL) {
        slow = slow->next;
        fast = fast->next->next;
    }
    struct node *second = slow->next;
    slow->next = NULL;
    return second;
}

struct node *merge_sort(struct node *head)
{
    if (head == NULL || head->next == NULL)
        return head;                     // zero or one node: already sorted
    struct node *second = split(head);
    return merge(merge_sort(head), merge_sort(second));
}

int main(void)
{
    int va[] = {1, 4, 7, 9}, vb[] = {2, 3, 8};
    struct node *merged = merge(build(va, 4), build(vb, 3));
    print("merged:", merged);
    free_list(merged);

    int vc[] = {38, 27, 43, 3, 9, 82, 10};
    struct node *h = merge_sort(build(vc, 7));
    print("sorted:", h);
    free_list(h);

    int vd[] = {5, 1};
    h = merge_sort(build(vd, 2));
    print("two nodes:", h);
    free_list(h);
    print("empty:", merge_sort(NULL));
    return 0;
}
```

```text output-of="merge.c"
merged: 1 2 3 4 7 8 9
sorted: 3 9 10 27 38 43 82
two nodes: 1 5
empty:
```

</details>

<Quiz id="q7" />

## Checking for a palindrome {#palindrome}

A list is a palindrome if its values read the same in both directions, as 1 2 3 2 1 and 1 2 2 1 do (LeetCode 234). Copying the values into an array and comparing from both ends is simple but takes $\Theta(n)$ extra space. Without extra space, the method combines the two techniques so far: find the last node of the first half with the first-middle loop, reverse the second half, compare the two halves node by node, and reverse the second half back.

For 1 2 3 2 1 the first half is 1 2 3 and the second half 2 1, which reversed reads 1 2. The comparison walks the reversed second half and the start of the list together, compares 1 with 1 and 2 with 2, and stops when the reversed half ends. With an odd length the middle node, 3 here, ends the first half and is never compared, which is right, because it is its own mirror image. For 1 2 2 1 the halves are 1 2 and 2 1.

```c id="palindrome-core"
// 1 if the values read the same both ways; the list is left as it was
int is_palindrome(struct node *head)
{
    if (head == NULL)
        return 1;
    struct node *mid = head, *fast = head->next;   // mid: last node of the first half
    while (fast != NULL && fast->next != NULL) {
        mid = mid->next;
        fast = fast->next->next;
    }
    struct node *back = reverse(mid->next);        // the second half, reversed
    int same = 1;
    for (struct node *p = head, *q = back; q != NULL; p = p->next, q = q->next)
        if (p->data != q->data) {
            same = 0;
            break;
        }
    mid->next = reverse(back);                     // put the second half back
    return same;
}
```

The time is $\Theta(n)$ and the extra space $\Theta(1)$. Restoring the second half matters: a function that answers a yes-or-no question should not leave the caller's list changed, and while the second half is reversed, `mid->next` still points at the old first node of that half, which is now its last node. A recursive version that compares on the way back from the end is shorter to write, but it uses $\Theta(n)$ stack, like the recursive reversal.

## Where two lists meet {#intersection}

Two singly linked lists can share their tail: from some node on, both lists use the same nodes, which gives the shape of the letter Y. Once they share one node they share every node after it, because a node has only one `next`. LeetCode 160 asks for the first shared node. The test compares addresses, because two different nodes may hold the same value.

Take a = 3 6 9 15 30 and b = 10 15 30, where 15 and 30 are the same two nodes in both lists. One method counts the lengths, 5 and 3, moves a pointer 2 nodes into the longer list so that both pointers are the same distance from the end, and then steps both together until they stand on the same node.

![Two lists that merge into one tail. List a has the nodes 3, 6 and 9 of its own; list b has a single node, 10, of its own; both continue into the shared nodes 15 and 30, which end in NULL. Braces mark x = 3 nodes only in a, y = 1 node only in b, and c = 2 shared nodes.](figures/y-lists.svg)

*Figure 3. Two lists sharing a tail. Pointer p walks a and then b, pointer q walks b and then a, and both reach 15 after 7 moves.*

A shorter method needs no counting. Pointer `p` walks list a and, when it falls off the end, continues from the head of b; pointer `q` walks b and then a. Write x and y for the nodes only in a and only in b, and c for the shared nodes. Pointer `p` reaches the end of a after $x + c$ moves, takes one move to the head of b, and reaches the junction $y$ moves later; `q` makes the same total in the other order:

$$
x + c + 1 + y = 3 + 2 + 1 + 1 = 7.
$$

Both arrive at 15 on the same move. In C the whole method is a loop that runs while `p != q` and moves the pointers with `p = (p == NULL) ? b : p->next` and the same line for `q` with a in place of b; `meeting_node` in the full program below is exactly that. If the lists share no node, the same count with $c = 0$ brings both pointers to NULL on the same move, the loop stops because NULL equals NULL, and the function returns NULL.

Both methods take $\Theta(m + n)$ time for lists of m and n nodes and $\Theta(1)$ space. Freeing two lists that share a tail needs care: free one list completely and only the private nodes of the other, or the shared nodes are freed twice.

<Quiz id="q8" />

## Rotating a list and removing duplicates {#rotate-dedup}

Rotating a list right by k places (LeetCode 61) moves the last k nodes to the front: 1 2 3 4 5 rotated by 2 is 4 5 1 2 3. One walk finds both the length n and the last node. Rotating by n changes nothing, so only $k \bmod n$ matters, and a rotation by 13 on five nodes is a rotation by 3. The node at position $n - k - 1$ becomes the new last node: the code cuts the list after it, links the old last node to the old head, and returns the node after the cut as the new head. The time is $\Theta(n)$ and only links change.

Removing duplicates from a sorted list (LeetCode 83) uses the fact that equal values sit next to each other. The loop compares each node with the next one. When they are equal, it unlinks and frees the next node and stays where it is; only when they differ does it move on. Staying put matters: in 1 1 2 3 3 3 4 the first 3 must be compared with its next node again after the second 3 goes, or the third 3 survives. The result is 1 2 3 4 in $\Theta(n)$ time. In an unsorted list, duplicates can be anywhere. Checking each node against all later nodes takes $\Theta(n^2)$ time and no extra space, and remembering the values seen in a [hash set](/hashing#in-practice) takes expected $\Theta(n)$ time and $\Theta(n)$ space.

<details><summary>Full program</summary>

```c title="checks.c"
#include <stdio.h>
#include <stdlib.h>

struct node {
    int data;
    struct node *next;
};

// a new list holding v[0], v[1], ..., v[n-1] in that order
struct node *build(const int v[], int n)
{
    struct node *head = NULL;
    for (int i = n - 1; i >= 0; i--) {
        struct node *p = malloc(sizeof *p);
        if (p == NULL)
            exit(1);
        p->data = v[i];
        p->next = head;
        head = p;
    }
    return head;
}

void print(const char *label, const struct node *p)
{
    printf("%s", label);
    for (; p != NULL; p = p->next)
        printf(" %d", p->data);
    printf("\n");
}

void free_list(struct node *p)
{
    while (p != NULL) {
        struct node *next = p->next;
        free(p);
        p = next;
    }
}

struct node *reverse(struct node *head)
{
    struct node *prev = NULL;
    struct node *curr = head;
    struct node *next;
    while (curr != NULL) {
        next = curr->next;
        curr->next = prev;
        prev = curr;
        curr = next;
    }
    return prev;
}

// 1 if the values read the same both ways; the list is left as it was
int is_palindrome(struct node *head)
{
    if (head == NULL)
        return 1;
    struct node *mid = head, *fast = head->next;   // mid: last node of the first half
    while (fast != NULL && fast->next != NULL) {
        mid = mid->next;
        fast = fast->next->next;
    }
    struct node *back = reverse(mid->next);        // the second half, reversed
    int same = 1;
    for (struct node *p = head, *q = back; q != NULL; p = p->next, q = q->next)
        if (p->data != q->data) {
            same = 0;
            break;
        }
    mid->next = reverse(back);                     // put the second half back
    return same;
}

// the first node the two lists share, or NULL if they share none
struct node *meeting_node(struct node *a, struct node *b)
{
    struct node *p = a, *q = b;
    while (p != q) {
        p = (p == NULL) ? b : p->next;   // at the end of a, carry on along b
        q = (q == NULL) ? a : q->next;   // at the end of b, carry on along a
    }
    return p;
}

// move the last k nodes to the front
struct node *rotate_right(struct node *head, int k)
{
    if (head == NULL || k <= 0)
        return head;
    int n = 1;
    struct node *tail = head;
    while (tail->next != NULL) {
        tail = tail->next;
        n++;
    }
    k = k % n;
    if (k == 0)
        return head;
    struct node *cut = head;             // becomes the new last node, at position n - k - 1
    for (int i = 0; i < n - k - 1; i++)
        cut = cut->next;
    struct node *new_head = cut->next;
    cut->next = NULL;
    tail->next = head;
    return new_head;
}

// in a sorted list, keep the first node of every run of equal values
void remove_dups(struct node *head)
{
    struct node *p = head;
    while (p != NULL && p->next != NULL) {
        if (p->next->data == p->data) {
            struct node *dup = p->next;
            p->next = dup->next;
            free(dup);
        } else {
            p = p->next;
        }
    }
}

int main(void)
{
    int odd[] = {1, 2, 3, 2, 1}, even[] = {1, 2, 2, 1}, no[] = {1, 2, 3};
    struct node *x = build(odd, 5), *y = build(even, 4), *z = build(no, 3);
    printf("palindromes: %d %d %d\n", is_palindrome(x), is_palindrome(y), is_palindrome(z));
    print("still intact:", x);
    free_list(x);
    free_list(y);
    free_list(z);

    int va[] = {3, 6, 9}, vb[] = {10}, vs[] = {15, 30};
    struct node *shared = build(vs, 2), *a = build(va, 3), *b = build(vb, 1);
    a->next->next->next = shared;                  // 3 6 9 15 30
    b->next = shared;                              // 10 15 30
    printf("lists meet at: %d\n", meeting_node(a, b)->data);
    b->next = NULL;                                // b's own node is freed on its own
    free_list(b);
    printf("no shared node: %s\n", meeting_node(a, NULL) == NULL ? "NULL" : "?");
    free_list(a);

    int vr[] = {1, 2, 3, 4, 5};
    struct node *r = rotate_right(build(vr, 5), 2);
    print("rotated by 2:", r);
    r = rotate_right(r, 5);
    print("then by 5:", r);
    r = rotate_right(r, 13);
    print("then by 13:", r);
    free_list(r);

    int vd[] = {1, 1, 2, 3, 3, 3, 4};
    struct node *d = build(vd, 7);
    remove_dups(d);
    print("without duplicates:", d);
    free_list(d);
    return 0;
}
```

```text output-of="checks.c"
palindromes: 1 1 0
still intact: 1 2 3 2 1
lists meet at: 15
no shared node: NULL
rotated by 2: 4 5 1 2 3
then by 5: 4 5 1 2 3
then by 13: 1 2 3 4 5
without duplicates: 1 2 3 4
```

</details>

> [!STRUX] Practice in Strux
> - [Is it a palindrome?](strux:topic/sll-palindrome) has odd, even and failing presets; check that the list is whole again at the end.
> - [Where two lists meet](strux:topic/sll-intersection) uses the counting method; predict how many nodes the longer list skips.
> - [Rotate by k places](strux:topic/sll-rotate) has a preset with k larger than the length; work out k mod n before playing it.

## Practice problems {#practice}

The five problems below are interview classics, and each combines the techniques above. Try each one before opening the solution; the programs follow the solutions.

**Problem 1 (LeetCode 2, Add Two Numbers).** Two non-negative numbers are stored as lists of digits, least significant digit first, so 2 4 3 is 342. Return their sum in the same form. What is 2 4 3 plus 5 6 4?

> [!SOLUTION] Show solution
>
> 1. Storing the least significant digit first is what makes the problem easy: the lists are read in the same order in which written addition works, from the units up.
> 2. Walk both lists together with a carry that starts at 0. At each step add the two digits (0 for a list that has ended) and the carry, append a node holding the sum mod 10 after a dummy node, and keep the sum divided by 10 as the new carry.
> 3. Continue while either list has digits left or the carry is not zero. The last condition matters for 99 + 1: the digits 9 9 and 1 give 0 0 and a carry of 1, which needs a third node, 0 0 1.
> 4. For 342 + 465: the units give $2 + 5 = 7$, the tens $4 + 6 = 10$, digit 0 and carry 1, and the hundreds $3 + 4 + 1 = 8$. The result is 7 0 8, which is 807. The time is $\Theta(m + n)$ for numbers of m and n digits.

**Problem 2 (LeetCode 86, Partition List).** Rearrange a list so that all nodes with values less than x come before all other nodes, keeping the original order within each group. For 1 4 3 2 5 2 and x = 3 the answer is 1 2 2 4 3 5.

> [!SOLUTION] Show solution
>
> 1. Build two lists while walking the original once, each with its own dummy node and tail pointer: one for values less than x, one for the rest. Append each node to the end of its list, so each group keeps its order.
> 2. For 1 4 3 2 5 2 and x = 3, the small list becomes 1 2 2 and the large list 4 3 5.
> 3. Set the large list's last `next` to NULL. This step is easy to forget: the last large node, 5, still points to the final 2, which now belongs to the small list, and leaving that link creates a cycle.
> 4. Link the small list's tail to the first large node and return the first small node. The time is $\Theta(n)$ and no node is created.

**Problem 3 (LeetCode 143, Reorder List).** Reorder $L_0, L_1, \ldots, L_n$ into $L_0, L_n, L_1, L_{n-1}, L_2, \ldots$ by relinking, so that 1 2 3 4 5 becomes 1 5 2 4 3.

> [!SOLUTION] Show solution
>
> 1. Find the last node of the first half with the first-middle loop: for 1 2 3 4 5 it is 3.
> 2. Cut the list after it and reverse the second half: 4 5 becomes 5 4.
> 3. Weave the two lists: after 1 put 5, after 2 put 4, and 3 ends the list. The result is 1 5 2 4 3, and for six nodes 1 2 3 4 5 6 it is 1 6 2 5 3 4.
> 4. The three steps each take $\Theta(n)$ time, and the space is $\Theta(1)$. Middle, reversal and a merge-like weave are the three techniques of this chapter in one problem.

<details><summary>Full program</summary>

```c title="practice.c"
#include <stdio.h>
#include <stdlib.h>

struct node {
    int data;
    struct node *next;
};

struct node *new_node(int data)
{
    struct node *p = malloc(sizeof *p);
    if (p == NULL)
        exit(1);
    p->data = data;
    p->next = NULL;
    return p;
}

// a new list holding v[0], v[1], ..., v[n-1] in that order
struct node *build(const int v[], int n)
{
    struct node *head = NULL;
    for (int i = n - 1; i >= 0; i--) {
        struct node *p = new_node(v[i]);
        p->next = head;
        head = p;
    }
    return head;
}

void print(const char *label, const struct node *p)
{
    printf("%s", label);
    for (; p != NULL; p = p->next)
        printf(" %d", p->data);
    printf("\n");
}

void free_list(struct node *p)
{
    while (p != NULL) {
        struct node *next = p->next;
        free(p);
        p = next;
    }
}

struct node *reverse(struct node *head)
{
    struct node *prev = NULL;
    struct node *curr = head;
    struct node *next;
    while (curr != NULL) {
        next = curr->next;
        curr->next = prev;
        prev = curr;
        curr = next;
    }
    return prev;
}

// digits stored least significant first: 2 4 3 is 342
struct node *add_lists(const struct node *a, const struct node *b)
{
    struct node dummy = {0, NULL};
    struct node *tail = &dummy;
    int carry = 0;
    while (a != NULL || b != NULL || carry != 0) {
        int sum = carry;
        if (a != NULL) {
            sum += a->data;
            a = a->next;
        }
        if (b != NULL) {
            sum += b->data;
            b = b->next;
        }
        carry = sum / 10;
        tail->next = new_node(sum % 10);
        tail = tail->next;
    }
    return dummy.next;
}

// nodes below x first, then the rest; each group keeps its order
struct node *partition(struct node *head, int x)
{
    struct node small = {0, NULL}, large = {0, NULL};
    struct node *s = &small, *l = &large;
    for (; head != NULL; head = head->next) {
        if (head->data < x) {
            s->next = head;
            s = head;
        } else {
            l->next = head;
            l = head;
        }
    }
    l->next = NULL;                  // the last large node may still point into the small group
    s->next = large.next;
    return small.next;
}

// L0 L1 ... Ln becomes L0 Ln L1 Ln-1 L2 ...
void reorder(struct node *head)
{
    if (head == NULL || head->next == NULL)
        return;
    struct node *mid = head, *fast = head->next;
    while (fast != NULL && fast->next != NULL) {
        mid = mid->next;
        fast = fast->next->next;
    }
    struct node *back = reverse(mid->next);   // second half, reversed
    mid->next = NULL;
    for (struct node *p = head; back != NULL; ) {
        struct node *p_next = p->next, *b_next = back->next;
        p->next = back;                       // weave one node of back after p
        back->next = p_next;
        p = p_next;
        back = b_next;
    }
}

int main(void)
{
    int a1[] = {2, 4, 3}, b1[] = {5, 6, 4}, a2[] = {9, 9}, b2[] = {1};
    struct node *a = build(a1, 3), *b = build(b1, 3), *s = add_lists(a, b);
    print("342 + 465, digits reversed:", s);
    free_list(a);
    free_list(b);
    free_list(s);
    a = build(a2, 2);
    b = build(b2, 1);
    s = add_lists(a, b);
    print("99 + 1, digits reversed:", s);
    free_list(a);
    free_list(b);
    free_list(s);

    int vp[] = {1, 4, 3, 2, 5, 2};
    struct node *p = partition(build(vp, 6), 3);
    print("partitioned around 3:", p);
    free_list(p);

    int vr[] = {1, 2, 3, 4, 5}, vs[] = {1, 2, 3, 4, 5, 6};
    struct node *r = build(vr, 5), *t = build(vs, 6);
    reorder(r);
    reorder(t);
    print("reordered:", r);
    print("reordered:", t);
    free_list(r);
    free_list(t);
    return 0;
}
```

```text output-of="practice.c"
342 + 465, digits reversed: 7 0 8
99 + 1, digits reversed: 0 0 1
partitioned around 3: 1 2 2 4 3 5
reordered: 1 5 2 4 3
reordered: 1 6 2 5 3 4
```

</details>

**Problem 4 (LeetCode 138, Copy List with Random Pointer).** Each node has a `next` pointer and a `random` pointer to any node of the same list, or NULL. Make a deep copy: new nodes whose `next` and `random` pointers point only to new nodes. Use $\Theta(1)$ extra space besides the copy.

> [!SOLUTION] Show solution
>
> 1. The difficulty is the `random` pointer: when a copy is made, the copy of its random target may not exist yet, and there is no index to find it by. A hash map from each original to its copy solves this in $\Theta(n)$ extra space; interleaving does it without one.
> 2. First pass: put the copy of each node right after it, so A B C becomes A A′ B B′ C C′. Now every original's copy is its `next`.
> 3. Second pass: for each original p with a random target, set `p->next->random = p->random->next`, the copy of the target. Set the copy's random to NULL where the original's is NULL.
> 4. Third pass: unweave. Link each copy to the next copy and each original back to the next original. The original list is restored, and the copies form the new list. The time is $\Theta(n)$ in three passes.

![Three rows. Top: the original list A, B, C linked by next, with random pointers from A to C and from B to A, and C's random pointer NULL. Middle: the interleaved list A, A prime, B, B prime, C, C prime; a curved arrow shows A prime's random pointer going to C prime, the node right after C. Bottom: the two lists separated again, A B C and A prime, B prime, C prime.](figures/interleave.svg)

*Figure 4. Copying a list with random pointers by interleaving. In the middle row the copy of any node X is the node right after X, so the copy of A's random target C is C′.*

**Problem 5 (LeetCode 430, Flatten a Multilevel Doubly Linked List).** Each node of a doubly linked list has `prev`, `next` and a `child` pointer that may lead to another doubly linked list, whose nodes may have children too. Flatten it into one level, with each child list inserted right after its parent. The list 1 2 3 4 5 6, where 3 has the child list 7 8 9 10 and 8 has the child list 11 12, becomes 1 2 3 7 8 11 12 9 10 4 5 6.

> [!SOLUTION] Show solution
>
> 1. Walk the top level with a pointer p. When p has a child, find the last node t of the child list by following `next`.
> 2. Splice the child list between p and `p->next`: set `t->next` to `p->next` and, if that node exists, its `prev` to t; then set `p->next` to the child, the child's `prev` to p, and `p->child` to NULL. Four `next` and `prev` writes keep the [doubly linked invariant](/doubly-linked-lists-one-step-at-a-time#invariant) that `p->next->prev == p`.
> 3. Continue the walk from p's new `next`, the child's first node. Deeper children, such as 8's child 11 12, are spliced when the walk reaches their parent.
> 4. Each node is passed once by the main walk and at most once by a search for a last node, so the time is $\Theta(n)$ and the extra space $\Theta(1)$. Walking the result backwards along `prev` gives 6 5 4 10 9 12 11 8 7 3 2 1, which confirms the `prev` links.

<details><summary>Full program</summary>

```c title="puzzles.c"
#include <stdio.h>
#include <stdlib.h>

// ---------------------------------------------------------------- copy a list with random pointers
struct rnode {
    int data;
    struct rnode *next;
    struct rnode *random;           // any node of the same list, or NULL
};

struct rnode *clone(struct rnode *head)
{
    // pass 1: put a copy right after every node, A A' B B' C C'
    for (struct rnode *p = head; p != NULL; p = p->next->next) {
        struct rnode *c = malloc(sizeof *c);
        if (c == NULL)
            exit(1);
        c->data = p->data;
        c->next = p->next;
        c->random = NULL;
        p->next = c;
    }
    // pass 2: the copy of p->random is the node right after p->random
    for (struct rnode *p = head; p != NULL; p = p->next->next)
        if (p->random != NULL)
            p->next->random = p->random->next;
    // pass 3: unweave the copies, restoring the original list
    struct rnode dummy = {0, NULL, NULL};
    struct rnode *t = &dummy;
    for (struct rnode *p = head; p != NULL; p = p->next) {
        t->next = p->next;
        t = t->next;
        p->next = t->next;
    }
    return dummy.next;
}

void print_random(const char *label, const struct rnode *p)
{
    printf("%s", label);
    for (; p != NULL; p = p->next) {
        if (p->random != NULL)
            printf(" %d(%d)", p->data, p->random->data);
        else
            printf(" %d(-)", p->data);
    }
    printf("\n");
}

// ---------------------------------------------------------------- flatten a multilevel doubly linked list
struct mnode {
    int data;
    struct mnode *prev, *next;
    struct mnode *child;            // first node of a lower level, or NULL
};

void flatten(struct mnode *head)
{
    for (struct mnode *p = head; p != NULL; p = p->next) {
        if (p->child == NULL)
            continue;
        struct mnode *t = p->child;
        while (t->next != NULL)      // last node of the child level
            t = t->next;
        t->next = p->next;           // child level goes between p and p->next
        if (p->next != NULL)
            p->next->prev = t;
        p->next = p->child;
        p->child->prev = p;
        p->child = NULL;
    }
}

// one level of a multilevel list, holding v[0..n-1] (each node in a separate block)
struct mnode *level(const int v[], int n, struct mnode *node_at[])
{
    struct mnode *head = NULL, *last = NULL;
    for (int i = 0; i < n; i++) {
        struct mnode *p = calloc(1, sizeof *p);
        if (p == NULL)
            exit(1);
        p->data = v[i];
        p->prev = last;
        if (last != NULL)
            last->next = p;
        else
            head = p;
        last = p;
        node_at[v[i]] = p;
    }
    return head;
}

int main(void)
{
    // the list 7 13 11 10 1; random pointers to positions -, 0, 4, 2, 0
    int vals[] = {7, 13, 11, 10, 1}, rnd[] = {-1, 0, 4, 2, 0};
    struct rnode *n[5];
    for (int i = 0; i < 5; i++) {
        n[i] = malloc(sizeof *n[i]);
        if (n[i] == NULL)
            exit(1);
        n[i]->data = vals[i];
    }
    for (int i = 0; i < 5; i++) {
        n[i]->next = (i < 4) ? n[i + 1] : NULL;
        n[i]->random = (rnd[i] >= 0) ? n[rnd[i]] : NULL;
    }
    struct rnode *copy = clone(n[0]);
    print_random("original:", n[0]);
    print_random("copy:    ", copy);
    int shared = 0;
    for (struct rnode *c = copy; c != NULL; c = c->next)
        for (int i = 0; i < 5; i++)
            if (c == n[i] || c->random == n[i])
                shared++;
    printf("copy nodes or random pointers into the original: %d\n", shared);
    while (copy != NULL) {
        struct rnode *next = copy->next;
        free(copy);
        copy = next;
    }
    for (int i = 0; i < 5; i++)
        free(n[i]);

    // 1 2 3 4 5 6, 3 has the child level 7 8 9 10, 8 has the child level 11 12
    struct mnode *at[13] = {0};
    int top[] = {1, 2, 3, 4, 5, 6}, mid[] = {7, 8, 9, 10}, low[] = {11, 12};
    struct mnode *head = level(top, 6, at);
    at[3]->child = level(mid, 4, at);
    at[8]->child = level(low, 2, at);
    flatten(head);
    struct mnode *p = head, *last = NULL;
    printf("flattened:");
    for (; p != NULL; p = p->next) {
        printf(" %d", p->data);
        last = p;
    }
    printf("\nbackwards:");
    for (p = last; p != NULL; p = p->prev)
        printf(" %d", p->data);
    printf("\n");
    while (head != NULL) {
        struct mnode *next = head->next;
        free(head);
        head = next;
    }
    return 0;
}
```

The copy of the list 7 13 11 10 1, whose random pointers go to the nodes at positions none, 0, 4, 2 and 0, prints each value with the value of its random target:

```text output-of="puzzles.c"
original: 7(-) 13(7) 11(1) 10(11) 1(7)
copy:     7(-) 13(7) 11(1) 10(11) 1(7)
copy nodes or random pointers into the original: 0
flattened: 1 2 3 7 8 11 12 9 10 4 5 6
backwards: 6 5 4 10 9 12 11 8 7 3 2 1
```

</details>

## Exam questions {#exam}

University exams ask shorter questions on the same techniques. The four below come from a mid-semester paper.

**Question 1.** Merge two lists by taking nodes alternately, one from each; when one list runs out, take the rest of the other. For 1 3 5 7 9 and 2 4 the result is 1 2 3 4 5 7 9.

> [!SOLUTION] Show solution
>
> 1. Use a dummy node and a tail pointer, as in the sorted merge. While both lists have nodes, attach the front of the first list and then the front of the second, moving each list on.
> 2. When either list is empty, attach the rest of the other with one assignment, just as the sorted merge does. For 1 3 5 7 9 and 2 4 the loop attaches 1 2 3 4 and then the rest 5 7 9. The time is $\Theta(m + n)$.

**Question 2.** Create a new list from the nodes at positions 0, 2, 4, ... of a given list, removing them from it, and print both lists. For 2 5 3 7 8 the old list becomes 5 7 and the new list 2 3 8.

> [!SOLUTION] Show solution
>
> 1. Walk the list once with a position counter and two dummy-headed lists, one for the nodes taken and one for the nodes kept. Append each node to one of them by the parity of its position.
> 2. Set both tails' `next` to NULL, return the taken list and make the kept list the old list's new head through a pointer to the head. Even positions give 2 3 8 and odd positions 5 7.
> 3. A common wrong answer links each kept node past the next one and makes the new list's head the old head. Both lists then start at the same node, so both print 2 3 8, and the removed nodes 5 and 7 are no longer reachable from either list, which leaks them.

**Question 3.** Reverse the order of the 2nd, 4th, 6th, ... nodes of a list and leave the others where they are. For 1 2 3 4 5 6 7 8 the result is 1 8 3 6 5 4 7 2.

> [!SOLUTION] Show solution
>
> 1. Detach every second node into a separate list, as in Question 2: 1 3 5 7 stays and 2 4 6 8 is taken out.
> 2. Reverse the taken list to 8 6 4 2.
> 3. Weave it back, one taken node after each remaining node, as in the reorder problem: 1 8 3 6 5 4 7 2. With seven nodes the last remaining node, 7, gets nothing after it: 1 6 3 4 5 2 7.
> 4. Each step is one pass, so the time is $\Theta(n)$ and the space $\Theta(1)$. A version that swaps values instead, walking from the head to each node it needs, takes $\Theta(n^2)$ time, and its index arithmetic at the far end is easy to get wrong.

**Question 4.** What does this function print for the list 10 20 30 40 50, and how many values does it print for a list of n nodes?

```c id="func-print"
void func(struct node *start)
{
    if (start == NULL)
        return;
    func(start->next);
    printf("%d ", start->data);
    func(start->next);
}
```

> [!SOLUTION] Show solution
>
> 1. On a list of one node, 50, the function prints 50. On 40 50 it prints what the call on 50 prints, then 40, then the same again: 50 40 50.
> 2. Each node's call prints its value between two copies of what the rest prints, so for the whole list the output is
>
>    50 40 50 30 50 40 50 20 50 40 50 30 50 40 50 10 50 40 50 30 50 40 50 20 50 40 50 30 50 40 50
>
> 3. A list of n nodes prints $P(n) = 2P(n-1) + 1$ values with $P(0) = 0$, so $P(n) = 2^n - 1$, which is 31 for five nodes. The running time is $\Theta(2^n)$: each call makes two calls on the same rest of the list, so the number of calls doubles with every node.

<details><summary>Full program</summary>

```c title="exam.c"
#include <stdio.h>
#include <stdlib.h>

struct node {
    int data;
    struct node *next;
};

// a new list holding v[0], v[1], ..., v[n-1] in that order
struct node *build(const int v[], int n)
{
    struct node *head = NULL;
    for (int i = n - 1; i >= 0; i--) {
        struct node *p = malloc(sizeof *p);
        if (p == NULL)
            exit(1);
        p->data = v[i];
        p->next = head;
        head = p;
    }
    return head;
}

void print(const char *label, const struct node *p)
{
    printf("%s", label);
    for (; p != NULL; p = p->next)
        printf(" %d", p->data);
    printf("\n");
}

void free_list(struct node *p)
{
    while (p != NULL) {
        struct node *next = p->next;
        free(p);
        p = next;
    }
}

struct node *reverse(struct node *head)
{
    struct node *prev = NULL;
    struct node *curr = head;
    struct node *next;
    while (curr != NULL) {
        next = curr->next;
        curr->next = prev;
        prev = curr;
        curr = next;
    }
    return prev;
}

// one node from a, one from b, ...; the longer list's rest goes at the end
struct node *merge_alternately(struct node *a, struct node *b)
{
    struct node dummy = {0, NULL};
    struct node *tail = &dummy;
    while (a != NULL && b != NULL) {
        tail->next = a;
        a = a->next;
        tail = tail->next;
        tail->next = b;
        b = b->next;
        tail = tail->next;
    }
    tail->next = (a != NULL) ? a : b;
    return dummy.next;
}

// move the nodes at positions 0, 2, 4, ... to a new list; *head keeps the others
struct node *split_alternate(struct node **head)
{
    struct node taken = {0, NULL}, kept = {0, NULL};
    struct node *t = &taken, *k = &kept;
    int i = 0;
    for (struct node *p = *head; p != NULL; p = p->next, i++) {
        if (i % 2 == 0) {
            t->next = p;
            t = p;
        } else {
            k->next = p;
            k = p;
        }
    }
    t->next = NULL;
    k->next = NULL;
    *head = kept.next;
    return taken.next;
}

// reverse the order of the 2nd, 4th, 6th, ... nodes, leaving the others in place
void reverse_every_second(struct node *head)
{
    struct node dummy = {0, NULL};
    struct node *e = &dummy;
    for (struct node *p = head; p != NULL && p->next != NULL; p = p->next) {
        e->next = p->next;          // take the node after p
        e = e->next;
        p->next = e->next;          // and close the gap
    }
    e->next = NULL;
    struct node *q = reverse(dummy.next);
    for (struct node *p = head; q != NULL; p = p->next->next) {
        struct node *q_next = q->next;
        q->next = p->next;          // weave q back in after p
        p->next = q;
        q = q_next;
    }
}

void func(struct node *start)
{
    if (start == NULL)
        return;
    func(start->next);
    printf("%d ", start->data);
    func(start->next);
}

int main(void)
{
    int va[] = {1, 3, 5, 7, 9}, vb[] = {2, 4};
    struct node *m = merge_alternately(build(va, 5), build(vb, 2));
    print("alternately:", m);
    free_list(m);

    int vs[] = {2, 5, 3, 7, 8};
    struct node *old = build(vs, 5);
    struct node *taken = split_alternate(&old);
    print("old list:", old);
    print("new list:", taken);
    free_list(old);
    free_list(taken);

    int v8[] = {1, 2, 3, 4, 5, 6, 7, 8}, v7[] = {1, 2, 3, 4, 5, 6, 7};
    struct node *h8 = build(v8, 8), *h7 = build(v7, 7);
    reverse_every_second(h8);
    reverse_every_second(h7);
    print("eight nodes:", h8);
    print("seven nodes:", h7);
    free_list(h8);
    free_list(h7);

    int v5[] = {10, 20, 30, 40, 50};
    struct node *h5 = build(v5, 5);
    func(h5);
    printf("\n");
    free_list(h5);
    return 0;
}
```

```text output-of="exam.c"
alternately: 1 2 3 4 5 7 9
old list: 5 7
new list: 2 3 8
eight nodes: 1 8 3 6 5 4 7 2
seven nodes: 1 6 3 4 5 2 7
50 40 50 30 50 40 50 20 50 40 50 30 50 40 50 10 50 40 50 30 50 40 50 20 50 40 50 30 50 40 50
```

</details>

## Further practice {#further-practice}

The problems of this chapter on LeetCode, grouped by technique:

- reversal: 206 (Reverse Linked List), 92 (Reverse Linked List II), 25 (Reverse Nodes in k-Group);
- fast and slow pointers: 876 (Middle of the Linked List), 19 (Remove Nth Node From End of List), 141 (Linked List Cycle), 142 (Linked List Cycle II);
- merging with a dummy node: 21 (Merge Two Sorted Lists), 148 (Sort List), 86 (Partition List), 2 (Add Two Numbers);
- combinations: 234 (Palindrome Linked List), 143 (Reorder List), 160 (Intersection of Two Linked Lists), 61 (Rotate List), 83 (Remove Duplicates from Sorted List), 138 (Copy List with Random Pointer), 430 (Flatten a Multilevel Doubly Linked List).

One more classic, LeetCode 146 (LRU Cache), needs a doubly linked list together with a hash map, and [hashing](/hashing#lru-cache) builds it. The next chapter, [sparse matrices and polynomials](/sparse-matrices-and-polynomials), puts linked nodes to work in a different way: a polynomial becomes a list of terms, and adding two polynomials is the sorted merge of this chapter with like terms combined.
