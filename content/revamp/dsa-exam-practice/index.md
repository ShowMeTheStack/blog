---
title: "Exam Practice: Mixed Problems with Worked Solutions"
slug: "dsa-exam-practice"
date: "2024-08-23T11:23:09.849Z"
updated: "2026-12-14"
description: "Eighteen exam-style problems from across the series, from loop counting and address calculation to AVL rotations, probing and Dijkstra by hand, each with a worked solution, here or in the chapter that teaches it, and most with a short C program that confirms the answer."
tags: [data-structures, algorithms, exam-preparation, practice-problems, c, interview-preparation]
series: "Data Structures and Algorithms"
series_order: 52
teaches: [exam-style-problems, dsa-cumulative-review]
mentions: [nested-loop-analysis, amortized-loop-counting, address-calculation-1d-2d, column-major-order, non-zero-lower-bounds, dll-delete-given-node, circular-queue, modulo-wraparound, shunting-yard-infix-to-postfix, infix-to-prefix-by-reversal, right-associative-exponent, postfix-evaluation, reconstruct-from-inorder-preorder, level-order, bst-insert, bst-delete-three-cases, avl-insert, ll-rr-lr-rl-cases, build-heap-linear-time, extract-max, sift-up, sift-down, linear-probing, quadratic-probing, double-hashing, deletion-with-tombstones, bfs, dfs-recursive, dijkstra-array, prim, kruskal, minimum-spanning-tree]
prerequisites: [performance-of-algorithms, dsa-arrays, doubly-linked-lists-one-step-at-a-time, introduction-to-queues, infix-prefix-postfix-expressions, avl-trees, heaps-priority-queues-and-heapsort, open-addressing, shortest-paths, minimum-spanning-trees]
merged_from: [ds-midsem-prep]
---

This chapter is a mixed set of exam problems drawn from the whole series. Each problem is the kind a written exam or a technical interview asks: count the iterations of a loop, compute an address, rewrite pointers without a spare variable, trace a stack and a queue, convert an expression, rebuild a tree, insert into an AVL tree, run a heap, fill a hash table, and run BFS, DFS, Dijkstra, Prim and Kruskal by hand. Try each problem on paper before you open its solution. Most solutions end with a short C program that does the same work, so you can confirm a hand trace by running it.

**Prerequisites:** the topic chapters of the series. Each section links to the chapter that teaches its material, and that is the place to go back to when a solution step is unclear.

## How to answer a tracing question {#method}

Most marks in a data-structures exam go to traces, where you apply an operation by hand and show the state after each step. Three habits make such answers both correct and easy to mark.

First, state the convention before you start, whenever the problem leaves room for one. This chapter counts the height of a tree in nodes, so an empty tree has height 0 and a single node height 1. Arrays are indexed from 0, and a graph's neighbours are taken in alphabetical order. A BST deletion of a node with two children uses the in-order successor. When an examiner's convention differs, the answer differs, and a stated convention earns the marks.

Second, show one row per step: a table whose rows are the steps and whose columns are the variables, or a small drawing after each change. A wrong final answer with correct steps up to one slip usually keeps most of the marks.

Third, check the result against an invariant that is cheap to test.

- An in-order walk of a binary search tree gives the keys in increasing order.
- In an AVL tree, the heights of the two subtrees of every node differ by at most 1.
- In a max-heap stored in an array, every parent `a[(i - 1) / 2]` is at least its child `a[i]`.
- A spanning tree of a graph with $V$ vertices has exactly $V - 1$ edges.
- A doubly linked list read backwards gives the forward order reversed.
- A prefix or postfix expression with binary operators has one more operand than operators.

## Counting loop iterations {#loops}

Exams test complexity by giving a short function and asking how often its innermost statement runs. Write the count as a sum, evaluate the sum, and only then pass to the order of growth. Watch for a loop variable that is declared outside the loops, because then the inner loop does not start again from the beginning, and for a loop variable that doubles. [Asymptotic analysis](/performance-of-algorithms#loops) teaches the method.

**Problem 1.** Each function below increments the global `count`. For each one, find how many times `count++` runs as a function of $n$, exactly where you can, and give the worst-case order of growth. In `f2`, the array holds $n$ integers in any order.

```c id="loops-q"
long count = 0;

void f1(int n) {
    for (int i = 1; i <= n; i++)
        for (int j = 1; j * j <= n; j++)
            count++;
}

void f2(const int arr[], int n) {
    int j = 0;
    for (int i = 0; i < n; i++)
        while (j < n && arr[i] < arr[j]) {
            j++;
            count++;
        }
}

void f3(int n) {
    for (int i = 1; i < n; i *= 2)
        for (int j = 0; j < i; j++)
            count++;
}
```

> [!SOLUTION] Show solution
>
> 1. In `f1` the condition `j * j <= n` holds exactly when $j \le \sqrt{n}$, so the inner loop runs for $j = 1, 2, \dots, \lfloor \sqrt{n} \rfloor$. The outer loop runs $n$ times, independently of the inner one:
>
>    $$
>    \text{count} = n \lfloor \sqrt{n} \rfloor = \Theta(n^{3/2}).
>    $$
>
>    For $n = 100$ the count is $100 \times 10 = 1000$.
>
> 2. In `f2` the variable `j` is set to 0 once and never reset, so the inner loop continues where it stopped. While `j` is at most `i`, the inner loop stops at `j == i` at the latest, because `arr[i] < arr[i]` is false. So `j` never passes `i`, and since `i` is at most $n - 1$, the statement `j++` runs at most $n - 1$ times over the whole call. A decreasing array reaches that bound and an increasing array gives 0.
>
> 3. The total work of `f2` is the outer loop's $n$ iterations plus the inner loop's tests. Each test either increments `j`, at most $n - 1$ times in all, or ends one inner loop, once per value of `i`. So there are at most $2n - 1$ tests, and `f2` takes $\Theta(n)$ time although it has a loop inside a loop. Counting the work of the whole call instead of one inner loop at a time is the idea of [amortized analysis](/dynamic-arrays-and-amortized-analysis#loop-counting).
>
> 4. In `f3` the variable `i` takes the values $1, 2, 4, \dots, 2^{k-1}$, the powers of two below $n$, and the inner loop runs `i` times for each. The geometric sum is
>
>    $$
>    1 + 2 + 4 + \dots + 2^{k-1} = 2^k - 1,
>    $$
>
>    where $2^k$ is the first power of two that is at least $n$. Since $2^k < 2n$, the count is below $2n$ and the order is $\Theta(n)$, although the outer loop alone runs only about $\log_2 n$ times. For $n = 100$ the values of `i` stop at 64 and the count is $128 - 1 = 127$.
>
> <details><summary>Full program</summary>
>
> ```c title="loops.c"
> #include <stdio.h>
>
> long count = 0;
>
> void f1(int n) {
>     for (int i = 1; i <= n; i++)
>         for (int j = 1; j * j <= n; j++)
>             count++;
> }
>
> void f2(const int arr[], int n) {
>     int j = 0;
>     for (int i = 0; i < n; i++)
>         while (j < n && arr[i] < arr[j]) {
>             j++;
>             count++;
>         }
> }
>
> void f3(int n) {
>     for (int i = 1; i < n; i *= 2)
>         for (int j = 0; j < i; j++)
>             count++;
> }
>
> int main(void) {
>     int n = 100, arr[100];
>
>     f1(n);
>     printf("f1(100): count++ ran %ld times\n", count);
>
>     for (int k = 0; k < n; k++)
>         arr[k] = n - k;          /* 100, 99, ..., 1: j moves every time */
>     count = 0;
>     f2(arr, n);
>     printf("f2 on a decreasing array of 100: j++ ran %ld times\n", count);
>
>     count = 0;
>     f3(n);
>     printf("f3(100): count++ ran %ld times\n", count);
>     return 0;
> }
> ```
>
> ```text output-of="loops.c"
> f1(100): count++ ran 1000 times
> f2 on a decreasing array of 100: j++ ran 99 times
> f3(100): count++ ran 127 times
> ```
>
> </details>

<Quiz id="q1" />

## Address calculation {#address}

A two-dimensional array is stored in one block of memory, one row after another in C. To find an element, count the elements stored before it and multiply by the element size. The traps are the storage order and indices that start at 1. [Arrays as a data structure](/dsa-arrays#two-d) derives the formulas.

**Problem 2.** A program declares `int arr[6][7]`, an array of 6 rows and 7 columns with 4 bytes per element, stored in row-major order from address 1001.

1. Find the address of `arr[5][3]`.
2. Find it again for the same array stored in column-major order, as Fortran stores arrays.
3. Exam papers often write such an array as $A[1..6][1..7]$, with indices starting at 1. Find the address of $A[5][3]$ in row-major order when $A[1][1]$ is at 1001.

> [!SOLUTION] Show solution
>
> 1. In row-major order, 5 full rows of 7 elements come before row 5, and 3 elements come before column 3 in that row:
>
>    $$
>    \begin{aligned}
>    5 \times 7 + 3 &= 38 \text{ elements},\\
>    1001 + 38 \times 4 &= 1153.
>    \end{aligned}
>    $$
>
> 2. In column-major order, 3 full columns of 6 elements come first, then 5 elements of column 3:
>
>    $$
>    \begin{aligned}
>    3 \times 6 + 5 &= 23 \text{ elements},\\
>    1001 + 23 \times 4 &= 1093.
>    \end{aligned}
>    $$
>
> 3. With lower bounds of 1, subtract the lower bound from each index first. Element $A[5][3]$ has $5 - 1 = 4$ full rows before it and $3 - 1 = 2$ elements before it in its row:
>
>    $$
>    \begin{aligned}
>    4 \times 7 + 2 &= 30 \text{ elements},\\
>    1001 + 30 \times 4 &= 1121.
>    \end{aligned}
>    $$
>
> 4. In general, for an array with rows $l_r..u_r$ and columns $l_c..u_c$, $C = u_c - l_c + 1$ columns, element size $w$ and base address $B$, row-major order gives
>
>    $$
>    \begin{aligned}
>    \text{addr} &= B + w\,e,\\
>    e &= (i - l_r)\,C + (j - l_c),
>    \end{aligned}
>    $$
>
>    where addr is the address of $A[i][j]$ and $e$ counts the elements stored before it.
>
> The base address 1001 is an exam convention. On common machines a real `int` array starts at an address that is a multiple of 4, because the compiler aligns it to the alignment of `int`, but the offset from the start, 152 bytes for part 1, is the same on any machine with 4-byte `int`. The program below lets C compute that offset with pointer arithmetic.
>
> <details><summary>Full program</summary>
>
> ```c title="address.c"
> #include <stdio.h>
>
> int main(void) {
>     int arr[6][7];               /* 6 rows of 7 ints, stored row by row */
>     long base = 1001;            /* the address the problem gives to arr[0][0] */
>
>     long offset = (char *)&arr[5][3] - (char *)&arr[0][0];
>     printf("sizeof(int) = %zu\n", sizeof(int));
>     printf("&arr[5][3] is %ld bytes after &arr[0][0]\n", offset);
>     printf("so its address is %ld\n", base + offset);
>     return 0;
> }
> ```
>
> ```text output-of="address.c"
> sizeof(int) = 4
> &arr[5][3] is 152 bytes after &arr[0][0]
> so its address is 1153
> ```
>
> </details>

<Quiz id="q2" />

## Linked-list surgery {#lists}

List questions ask for the exact pointer writes, often with a restriction such as "use no other pointer variable". Draw the nodes before and after, number the links that must change, and order the writes so that no write destroys a pointer that a later write still has to read. The node type in the next two problems has the fields `data`, `prev` and `next`, as in [doubly linked lists](/doubly-linked-lists-one-step-at-a-time#node).

**Problem 3.** `ptr` points to an internal node of a doubly linked list, a node that has a node on each side. Write statements that delete this node and free it, without any other pointer variable. Then say what changes if the node may be the first or the last one.

> [!SOLUTION] Show solution
>
> 1. The left neighbour is `ptr->prev` and the right neighbour is `ptr->next`, and both stay readable through `ptr` until it is freed. Two writes link the neighbours to each other, and then the node can go. Written as a function whose only pointer is `ptr`:
>
>    ```c id="dll-delete"
>    void delete_node(struct node *ptr) {
>        ptr->prev->next = ptr->next;
>        ptr->next->prev = ptr->prev;
>        free(ptr);
>    }
>    ```
>
> 2. The two writes may come in either order, since neither changes a field of `ptr` itself. `free(ptr)` must come last, because after it `ptr->prev` and `ptr->next` may no longer be read.
>
> 3. For the first node, `ptr->prev` is `NULL` and the first write would dereference it. Instead the list's head pointer moves: `head = ptr->next`. For the last node, `ptr->next` is `NULL`, so the second write is skipped (and a tail pointer, if the list keeps one, moves to `ptr->prev`). A [complete delete function](/doubly-linked-lists-one-step-at-a-time#delete) tests both cases, and for a single-node list both apply.

**Problem 4.** A doubly linked list has 20 nodes, and `ptr` points to the 5th. Swap the 5th and 6th nodes by changing links (not by swapping the data), without any other pointer variable. `ptr` must keep pointing to the same node, which becomes the 6th.

The solution, six pointer writes ordered so that no write destroys a link that a later write reads, is worked with a program that checks it in [two exam problems with one pointer](/doubly-linked-lists-one-step-at-a-time#one-pointer).

**Problem 5.** The list holds 10, 20, 30, 40 and 50, in that order, and `start` points to its first node. What does `func(start)` print, how many numbers does it print, and how many calls of `func` are made, counting the first? How does the count grow with the length of the list?

```c id="twice-func"
void func(struct Node *start) {
    calls++;
    if (start == NULL) return;
    func(start->next);
    printf("%d ", start->data);
    func(start->next);
}
```

The output alone is traced in [the exam questions on linked list techniques](/dsa-linked-lists#exam); this problem adds the count of calls and the depth of the stack.

> [!SOLUTION] Show solution
>
> 1. Let $P(k)$ be the number of values printed for a list of $k$ nodes. An empty list prints nothing, and a longer list prints its first value once between two complete runs on the rest of the list:
>
>    $$
>    \begin{aligned}
>    P(0) &= 0,\\
>    P(k) &= 2P(k-1) + 1,
>    \end{aligned}
>    $$
>
>    whose solution is $P(k) = 2^k - 1$.
>
>    For 5 nodes that is $2^5 - 1 = 31$ values.
>
> 2. The calls satisfy the same recurrence with a different start: a call on an empty list is still one call, so $C(0) = 1$ and $C(k) = 2C(k-1) + 1$, which gives $C(k) = 2^{k+1} - 1$. For 5 nodes there are $2^6 - 1 = 63$ calls. The time grows as $\Theta(2^n)$ for a list of $n$ nodes, while the deepest chain of calls has only $n + 1$ frames, so the stack space is $\Theta(n)$.
>
> 3. The output is easiest to build from the end of the list. The call on the last node prints `50`. The call on 40 prints the 50-sequence, then 40, then the 50-sequence again: `50 40 50`. Each node in turn wraps the previous sequence around its own value, which gives
>
>    ```text
>    50 40 50 30 50 40 50 20
>    50 40 50 30 50 40 50 10
>    50 40 50 30 50 40 50 20
>    50 40 50 30 50 40 50
>    ```
>
>    (one line of output, split here into rows of eight). The value at 0-based position $d$ is printed $2^d$ times: 10 once, 20 twice, 30 four times, 40 eight times and 50 sixteen times, and $1 + 2 + 4 + 8 + 16 = 31$.
>
> <details><summary>Full program</summary>
>
> ```c title="twice.c"
> #include <stdio.h>
> #include <stdlib.h>
>
> struct Node {
>     int data;
>     struct Node *next;
> };
>
> static int calls = 0;
>
> void func(struct Node *start) {
>     calls++;
>     if (start == NULL) return;
>     func(start->next);
>     printf("%d ", start->data);
>     func(start->next);
> }
>
> int main(void) {
>     struct Node *head = NULL;
>     for (int v = 50; v >= 10; v -= 10) {     /* build 10 -> 20 -> 30 -> 40 -> 50 */
>         struct Node *n = malloc(sizeof *n);
>         if (n == NULL)
>             return 1;
>         n->data = v;
>         n->next = head;
>         head = n;
>     }
>     func(head);
>     printf("\ncalls: %d\n", calls);
>     while (head != NULL) {
>         struct Node *next = head->next;
>         free(head);
>         head = next;
>     }
>     return 0;
> }
> ```
>
> ```text output-of="twice.c"
> 50 40 50 30 50 40 50 20 50 40 50 30 50 40 50 10 50 40 50 30 50 40 50 20 50 40 50 30 50 40 50
> calls: 63
> ```
>
> </details>

<Quiz id="q3" />

## Stack and queue traces {#stack-queue}

A trace question gives a sequence of operations and asks for the contents after each one. Write a stack with its top on the right and a queue with its front on the left, and say so in the answer. [Stacks](/introduction-to-stacks#stack-adt) and [queues](/introduction-to-queues#queue-adt) define the operations, and [the circular queue](/introduction-to-queues#circular-queue) the wrap-around of Problem 7.

**Problem 6.** The seven elements A, B, C, D, E, F and G are pushed onto an empty stack in reverse order, starting with G. The stack is then popped five times, and each popped element is inserted into an empty queue. Two elements are deleted from the queue and pushed back onto the stack. Finally one element is popped from the stack. Show the stack and the queue after each stage.

> [!SOLUTION] Show solution
>
> 1. Pushing G first and A last leaves A on top. With the top on the right, the stack is G F E D C B A.
>
> 2. Five pops remove A, B, C, D and E, in that order, and each goes to the rear of the queue. The stack is G F and the queue, front on the left, is A B C D E.
>
> 3. The two deletions take A and then B from the front, and each is pushed. The stack is G F A B and the queue is C D E.
>
> 4. The last pop removes B, the most recent push. The stack ends as G F A and the queue as C D E.
>
> | Stage | Stack (top right) | Queue (front left) |
> |---|---|---|
> | after the pushes | G F E D C B A | empty |
> | after five pops | G F | A B C D E |
> | after two moves | G F A B | C D E |
> | after the last pop | G F A | C D E |

**Problem 7.** A circular queue of capacity 5 is stored in an array of 5 slots with a `front` index and a `count`; an enqueue writes at slot `(front + count) % 5`. Starting empty with `front` at 0, it performs: enqueue 10, 20, 30, 40; dequeue three times; enqueue 50, 60, 70. Give the contents of the five slots, `front`, `count`, the slot of the last item, and the queue from front to rear. Then explain what a linear queue in the same array, whose rear index only moves right, would report at the enqueue of 60.

> [!SOLUTION] Show solution
>
> 1. The four enqueues fill slots 0 to 3, so `count` is 4. The three dequeues move `front` from 0 to 3 and leave `count` at 1. A dequeue only moves the index, so slots 0 to 2 still hold 10, 20 and 30, but they no longer belong to the queue.
>
> 2. The next enqueues write at
>
>    $$
>    \begin{aligned}
>    50:&\ (3 + 1) \bmod 5 = 4,\\
>    60:&\ (3 + 2) \bmod 5 = 0,\\
>    70:&\ (3 + 3) \bmod 5 = 1.
>    \end{aligned}
>    $$
>
> 3. At the end the slots hold 60, 70, 30, 40, 50, with `front` at 3 and `count` 4. The last item is in slot $(3 + 4 - 1) \bmod 5 = 1$, and the queue from front to rear is 40, 50, 60, 70. Slot 2 still contains 30 from an earlier enqueue; it is free space, and the next enqueue will overwrite it.
>
> 4. A linear queue whose rear index only moves right puts 50 in slot 4, the last slot, and then has nowhere to put 60. It reports the queue as full although it holds only two items and three slots are free. The modulo wrap-around of the circular queue is the fix.

> [!STRUX] Practice in Strux
> - [Linked lists from scratch](strux:course/lists) builds, walks and edits lists one pointer write at a time; predict each write before Strux makes it.
> - [Stacks and queues](strux:course/stacks-queues) traces pushes, pops and the wrap-around of a circular queue.
> - [A naive queue against a circular one](strux:compare/queue-array-naive,circular-queue) runs both on the same operations; type `+10 +20 +30 +40 - - - +50 +60 +70` with capacity 5 to replay Problem 7.

## Converting and evaluating expressions {#expressions}

Conversion questions are marked on the final string and on the stack trace that produced it. Two rules decide most of the marks: an operator on the stack is popped before a new operator of equal precedence when the operators associate left to right, and `^` associates right to left. [Infix, prefix and postfix](/infix-prefix-postfix-expressions#precedence) explains both rules, and [the associativity trap](/infix-prefix-postfix-expressions#reversal-trap) the mistake in the last part of Problem 8.

**Problem 8.** Convert $(A+B)+C-(D-E)\wedge F$, where $\wedge$ is exponentiation, to postfix and to prefix. Then convert $A-B+C$ to prefix, and explain the mistake that turns its prefix form into `-A+BC`.

> [!SOLUTION] Show solution
>
> 1. Postfix by the operator-stack method, scanning left to right. Operands go straight to the output. An operator first pops every operator on the stack that binds at least as tightly, except that an incoming `^` pops only strictly higher precedence. A `)` pops back to its `(`.
>
>    | Read | Output so far | Stack |
>    |---|---|---|
>    | `(A+B)` | `AB+` | empty |
>    | `+C` | `AB+C` | `+` |
>    | `-` | `AB+C+` | `-` |
>    | `(D-E)` | `AB+C+DE-` | `-` |
>    | `^F` | `AB+C+DE-F` | `- ^` |
>    | end | `AB+C+DE-F^-` | empty |
>
>    The `-` after `C` pops the `+`, because they have equal precedence and associate left to right. The postfix form is `AB+C+DE-F^-`.
>
> 2. Prefix by reversal. Reverse the expression and swap the brackets, which gives $F\wedge(E-D)-C+(B+A)$. Convert that to postfix with the equal-precedence rule turned around: an operator now pops an equal one only when both are `^`, and otherwise pops only strictly higher precedence.
>
>    | Read | Output so far | Stack |
>    |---|---|---|
>    | `F` | `F` | empty |
>    | `^` | `F` | `^` |
>    | `(E-D)` | `FED-` | `^` |
>    | `-C` | `FED-^C` | `-` |
>    | `+` | `FED-^C` | `- +` |
>    | `(B+A)` | `FED-^CBA+` | `- +` |
>    | end | `FED-^CBA++-` | empty |
>
>    The `+` does not pop the `-`, because they are equal and neither is `^`. Reversing the result gives the prefix form `-++ABC^-DEF`.
>
> 3. The check by counting: the prefix form has 5 operators and 6 operands, one more operand than operators, as it should. Reading it back, `-` applies to `++ABC`, which is $(A+B)+C$, and to `^-DEF`, which is $(D-E)\wedge F$.
>
> 4. For $A-B+C$ the reversed expression is $C+B-A$. With the turned-around rule, the `-` does not pop the `+`, the postfix of the reversed expression is `CBA-+`, and the prefix is `+-ABC`, which means $(A-B)+C$. If the ordinary rule is used in the reversed pass instead, the `-` pops the `+`, the postfix becomes `CB+A-` and the prefix `-A+BC`, which means $A-(B+C)$. With $A = 5$, $B = 3$ and $C = 1$ the correct form gives 3 and the wrong one gives 1. In $(A+B)+C-(D-E)\wedge F$ the same mistake gives `++AB-C^-DEF`, which regroups the terms as $(A+B)+(C-(D-E)\wedge F)$. That has the same value only because the outer operators are a `+` followed by a `-`.

**Problem 9.** Evaluate the postfix expression `a b / c - d e * + a c * -` for $a = 10$, $b = 2$, $c = 3$, $d = 5$ and $e = 4$.

> [!SOLUTION] Show solution
>
> 1. Push operands. Each operator pops the right operand first and then the left one, and pushes the result.
>
>    | Op | Left | Right | Result | Stack |
>    |---|---|---|---|---|
>    | `/` | 10 | 2 | 5 | 5 |
>    | `-` | 5 | 3 | 2 | 2 |
>    | `*` | 5 | 4 | 20 | 2 20 |
>    | `+` | 2 | 20 | 22 | 22 |
>    | `*` | 10 | 3 | 30 | 22 30 |
>    | `-` | 22 | 30 | $-8$ | $-8$ |
>
> 2. The value is $-8$. The infix form is $(a/b - c + d \times e) - a \times c$, and directly $(5 - 3 + 20) - 30 = -8$.
>
> <details><summary>Full program</summary>
>
> ```c title="expr.c"
> #include <ctype.h>
> #include <stdbool.h>
> #include <stdio.h>
> #include <string.h>
>
> #define MAX 64
>
> static int prec(char op) {
>     switch (op) {
>     case '+': case '-': return 1;
>     case '*': case '/': return 2;
>     case '^': return 3;
>     }
>     return 0;
> }
>
> /* Infix to postfix with an operator stack. In the reversed pass used for
>    prefix, equal precedence pops only for ^ instead of for every other operator. */
> static void to_postfix(const char *in, char *out, bool reversed) {
>     char st[MAX];
>     int top = -1, k = 0;
>     for (const char *p = in; *p; p++) {
>         char c = *p;
>         if (isalnum((unsigned char)c)) {
>             out[k++] = c;
>         } else if (c == '(') {
>             st[++top] = c;
>         } else if (c == ')') {
>             while (st[top] != '(')
>                 out[k++] = st[top--];
>             top--;                                   /* drop the '(' */
>         } else {
>             while (top >= 0 && st[top] != '(') {
>                 char t = st[top];
>                 bool equal_pops = reversed ? (c == '^') : (c != '^');
>                 if (prec(t) > prec(c) || (prec(t) == prec(c) && equal_pops))
>                     out[k++] = st[top--];
>                 else
>                     break;
>             }
>             st[++top] = c;
>         }
>     }
>     while (top >= 0)
>         out[k++] = st[top--];
>     out[k] = '\0';
> }
>
> static void reverse(char *s) {
>     for (size_t i = 0, j = strlen(s); i + 1 < j; i++, j--) {
>         char t = s[i];
>         s[i] = s[j - 1];
>         s[j - 1] = t;
>     }
> }
>
> static void to_prefix(const char *in, char *out) {
>     char rev[MAX];
>     strcpy(rev, in);
>     reverse(rev);
>     for (char *p = rev; *p; p++)                     /* swap the brackets */
>         if (*p == '(') *p = ')';
>         else if (*p == ')') *p = '(';
>     to_postfix(rev, out, true);
>     reverse(out);
> }
>
> /* Evaluate a postfix string of single-letter operands a..z with integer values. */
> static bool eval_postfix(const char *s, const int val[26], int *result) {
>     int st[MAX], top = -1;
>     for (; *s; s++) {
>         if (islower((unsigned char)*s)) {
>             st[++top] = val[*s - 'a'];
>             continue;
>         }
>         if (top < 1) return false;                   /* too few operands */
>         int b = st[top--], a = st[top--];
>         if (*s == '/' && b == 0) return false;
>         st[++top] = *s == '+' ? a + b : *s == '-' ? a - b : *s == '*' ? a * b : a / b;
>     }
>     if (top != 0) return false;                      /* operands left over */
>     *result = st[0];
>     return true;
> }
>
> int main(void) {
>     const char *exprs[] = {"(A+B)+C-(D-E)^F", "A-B+C", "A^B^C"};
>     char post[MAX], pre[MAX];
>     for (int i = 0; i < 3; i++) {
>         to_postfix(exprs[i], post, false);
>         to_prefix(exprs[i], pre);
>         printf("%-16s postfix %-12s prefix %s\n", exprs[i], post, pre);
>     }
>     int val[26] = {0}, r;
>     val['a' - 'a'] = 10; val['b' - 'a'] = 2; val['c' - 'a'] = 3;
>     val['d' - 'a'] = 5;  val['e' - 'a'] = 4;
>     if (eval_postfix("ab/c-de*+ac*-", val, &r))
>         printf("ab/c-de*+ac*- = %d\n", r);
>     return 0;
> }
> ```
>
> ```text output-of="expr.c"
> (A+B)+C-(D-E)^F  postfix AB+C+DE-F^-  prefix -++ABC^-DEF
> A-B+C            postfix AB-C+        prefix +-ABC
> A^B^C            postfix ABC^^        prefix ^A^BC
> ab/c-de*+ac*- = -8
> ```
>
> </details>

<Quiz id="q4" />

> [!STRUX] Practice in Strux
> - [Infix to postfix against postfix evaluation](strux:compare/app-infix-postfix,app-postfix-eval) puts the two stacks side by side; type `(a+b)+c-(d-e)` into the first to replay the start of Problem 8 (Strux has no `^`).
> - [Evaluate postfix](strux:topic/app-postfix-eval) has a preset where the order of the operands matters; predict which operand is popped first.

## Building a tree from two traversals {#tree-build}

The preorder of a binary tree starts with the root, and the inorder lists the root's left subtree before it and the right subtree after it. One root from the preorder therefore splits the inorder into two smaller problems of the same kind. [Recursive tree problems](/binary-tree-problems#rebuild) builds the tree in C.

**Problem 10.** A binary tree with distinct keys has preorder A B D E G C F H and inorder D B G E A C H F. Draw the tree and give its postorder, its level order, its height in nodes and its leaves. Would the preorder and the postorder together have been enough to determine the tree?

> [!SOLUTION] Show solution
>
> 1. The first key of the preorder, A, is the root. In the inorder, D B G E lies left of A and C H F right of it, so the left subtree has 4 nodes and the right subtree 3.
>
> 2. Left subtree: its preorder is the next 4 keys, B D E G, so B is its root. In the inorder D B G E, D is left of B and G E right of it. The subtree G E has preorder E G, so E is its root and G, which comes before E in the inorder, is E's left child.
>
> 3. Right subtree: preorder C F H, inorder C H F. C is the root and has nothing on its left; F is C's right child, and H, before F in the inorder, is F's left child. Figure 1 shows the result.
>
> 4. Reading the tree: the postorder is D G E B H F C A and the level order is A B C D E F G H. The longest root-to-leaf paths, A B E G and A C F H, have 4 nodes, so the height is 4. The leaves are D, G and H.
>
> 5. Preorder and postorder are not enough in general. The tree with root A and left child B and the tree with root A and right child B both have preorder A B and postorder B A. Inorder is what separates left from right. The pair does determine a tree in which every node has 0 or 2 children, because there a node with any child has both.
>
> <details><summary>Full program</summary>
>
> ```c title="tree.c"
> #include <stdio.h>
> #include <stdlib.h>
> #include <string.h>
>
> struct tnode {
>     char key;
>     struct tnode *left, *right;
> };
>
> /* pre[0..n-1] and in[0..n-1] describe the same tree; keys are distinct */
> static struct tnode *build(const char *pre, const char *in, int n) {
>     if (n == 0)
>         return NULL;
>     struct tnode *t = malloc(sizeof *t);
>     if (t == NULL)
>         exit(EXIT_FAILURE);
>     t->key = pre[0];
>     int m = (int)(strchr(in, pre[0]) - in);      /* the root's place in the inorder */
>     t->left = build(pre + 1, in, m);
>     t->right = build(pre + 1 + m, in + m + 1, n - m - 1);
>     return t;
> }
>
> static void postorder(const struct tnode *t) {
>     if (t == NULL) return;
>     postorder(t->left);
>     postorder(t->right);
>     printf(" %c", t->key);
> }
>
> static int height(const struct tnode *t) {      /* in nodes: empty tree 0 */
>     if (t == NULL) return 0;
>     int l = height(t->left), r = height(t->right);
>     return 1 + (l > r ? l : r);
> }
>
> static void levelorder(struct tnode *root) {
>     struct tnode *q[32];
>     int head = 0, tail = 0;
>     q[tail++] = root;
>     while (head < tail) {
>         struct tnode *t = q[head++];
>         printf(" %c", t->key);
>         if (t->left) q[tail++] = t->left;
>         if (t->right) q[tail++] = t->right;
>     }
> }
>
> static void destroy(struct tnode *t) {
>     if (t == NULL) return;
>     destroy(t->left);
>     destroy(t->right);
>     free(t);
> }
>
> int main(void) {
>     const char *pre = "ABDEGCFH", *in = "DBGEACHF";
>     struct tnode *root = build(pre, in, (int)strlen(pre));
>     printf("postorder:");
>     postorder(root);
>     printf("\nlevel order:");
>     levelorder(root);
>     printf("\nheight: %d\n", height(root));
>     destroy(root);
>     return 0;
> }
> ```
>
> ```text output-of="tree.c"
> postorder: D G E B H F C A
> level order: A B C D E F G H
> height: 4
> ```
>
> </details>

![The binary tree rebuilt from its preorder and inorder. Root A has left child B and right child C. B has left child D and right child E, and E has left child G. C has only a right child F, and F has a left child H. Above the tree, the inorder D B G E A C H F is drawn as a row of letters split at A into the left part D B G E and the right part C H F.](figures/tree-build.svg)

*Figure 1. The tree of Problem 10. The root A from the preorder splits the inorder into the keys of the left and the right subtree.*

<Quiz id="q5" />

## Search trees: BST and AVL inserts {#bst-avl}

A binary search tree question asks for the tree after a sequence of inserts and deletes, and an AVL question also asks which rotation each insert causes. After an AVL insert, walk back up from the new node and stop at the first node whose subtree heights differ by 2. The case is named by the two steps from that node towards the new key: left then left is LL, left then right is LR, and so on. [Binary search trees](/binary-search-trees#delete) and [AVL trees](/avl-trees#four-cases) teach the operations.

**Problem 11.** Insert 45, 25, 65, 15, 35, 55, 75, 30, 40 and 60, in that order, into an empty binary search tree. Give its preorder and height, and the keys compared in a search for 40. Then delete 45, replacing it by its in-order successor, and give the new preorder. Which key takes the root if the predecessor is used instead?

> [!SOLUTION] Show solution
>
> 1. 45 is the root, with children 25 and 65. 15 and 35 become the children of 25, and 55 and 75 those of 65. Then 30 and 40 go below 35 (30 left, 40 right), and 60 becomes the right child of 55. The preorder is 45 25 15 35 30 40 65 55 60 75, and the longest path, 45 25 35 30, gives height 4.
>
> 2. A search for 40 compares 45, 25, 35 and 40: four comparisons, one per level.
>
> 3. 45 has two children. Its in-order successor is the smallest key of its right subtree: from 65 go left to 55, which has no left child. Copy 55 into the root and delete 55 from the right subtree; 55 has one child, 60, which takes its place below 65. The preorder becomes 55 25 15 35 30 40 65 60 75, and the in-order walk 15 25 30 35 40 55 60 65 75 is still sorted, as it must be.
>
> 4. With the predecessor, the largest key of the left subtree, 40 takes the root. 40 is a leaf, so it simply disappears from its old place.
>
> <details><summary>Full program</summary>
>
> ```c title="bst.c"
> #include <stdio.h>
> #include <stdlib.h>
>
> struct bnode {
>     int key;
>     struct bnode *left, *right;
> };
>
> static struct bnode *insert(struct bnode *t, int key) {
>     if (t == NULL) {
>         t = malloc(sizeof *t);
>         if (t == NULL)
>             exit(EXIT_FAILURE);
>         t->key = key;
>         t->left = t->right = NULL;
>     } else if (key < t->key) {
>         t->left = insert(t->left, key);
>     } else {
>         t->right = insert(t->right, key);
>     }
>     return t;
> }
>
> /* two children: copy the inorder successor's key, then delete the successor */
> static struct bnode *delete(struct bnode *t, int key) {
>     if (t == NULL) return NULL;
>     if (key < t->key) {
>         t->left = delete(t->left, key);
>     } else if (key > t->key) {
>         t->right = delete(t->right, key);
>     } else if (t->left == NULL || t->right == NULL) {
>         struct bnode *child = t->left ? t->left : t->right;
>         free(t);
>         return child;
>     } else {
>         struct bnode *s = t->right;
>         while (s->left) s = s->left;
>         t->key = s->key;
>         t->right = delete(t->right, s->key);
>     }
>     return t;
> }
>
> static void preorder(const struct bnode *t) {
>     if (t == NULL) return;
>     printf(" %d", t->key);
>     preorder(t->left);
>     preorder(t->right);
> }
>
> static int height(const struct bnode *t) {
>     if (t == NULL) return 0;
>     int l = height(t->left), r = height(t->right);
>     return 1 + (l > r ? l : r);
> }
>
> static void destroy(struct bnode *t) {
>     if (t == NULL) return;
>     destroy(t->left);
>     destroy(t->right);
>     free(t);
> }
>
> int main(void) {
>     int keys[] = {45, 25, 65, 15, 35, 55, 75, 30, 40, 60};
>     struct bnode *root = NULL;
>     for (int i = 0; i < 10; i++)
>         root = insert(root, keys[i]);
>     printf("preorder:");
>     preorder(root);
>     printf("\nheight: %d\n", height(root));
>     root = delete(root, 45);
>     printf("after deleting 45:");
>     preorder(root);
>     printf("\nheight: %d\n", height(root));
>     destroy(root);
>     return 0;
> }
> ```
>
> ```text output-of="bst.c"
> preorder: 45 25 15 35 30 40 65 55 60 75
> height: 4
> after deleting 45: 55 25 15 35 30 40 65 60 75
> height: 4
> ```
>
> </details>

**Problem 12.** Insert 30, 20, 10, 40, 50, 35, 33, 45 and 47, in that order, into an empty AVL tree. Name every rotation with its case and the node where it happens, and give the final tree in level order with its height.

> [!SOLUTION] Show solution
>
> 1. Insert 10: the path from 30 goes left to 20 and left again, and 30 has subtree heights 2 and 0. That is the LL case at 30: one right rotation makes 20 the root with children 10 and 30.
>
> 2. 40 goes to the right of 30. Insert 50: it lands right of 40, and 30 has heights 0 and 2 with the path right then right. The RR case at 30: one left rotation lifts 40, which gets 30 and 50 as children.
>
> 3. Insert 35: it goes 20, 40, 30 and lands right of 30. The root 20 now has heights 1 and 3. The path from 20 goes right to 40 and then left to 30, so this is the RL case at 20: a right rotation at 40 and then a left rotation at 20. The new root is 30, with 20 (left child 10) on the left and 40 (children 35 and 50) on the right.
>
> 4. Insert 33 (left of 35) and 45 (left of 50): every node stays within a height difference of 1. Insert 47: it goes 30, 40, 50, 45 and lands right of 45. Now 50 has subtree heights 2 and 0, and the path from 50 goes left then right, the LR case at 50: a left rotation at 45 and a right rotation at 50 make 47 the parent of 45 and 50.
>
> 5. The final level order is 30 20 40 10 35 47 33 45 50, and the height is 4. Each insert caused at most one rotation, single or double, which is always the case for insertion. Figure 2 shows the tree after each rotation.
>
> <details><summary>Full program</summary>
>
> ```c title="avl.c"
> #include <stdio.h>
> #include <stdlib.h>
>
> struct anode {
>     int key, height;                  /* height in nodes: a leaf has 1 */
>     struct anode *left, *right;
> };
>
> static int h(const struct anode *t) { return t ? t->height : 0; }
> static int max(int a, int b) { return a > b ? a : b; }
> static void fix(struct anode *t) { t->height = 1 + max(h(t->left), h(t->right)); }
>
> static struct anode *rotate_right(struct anode *y) {
>     struct anode *x = y->left;
>     y->left = x->right;
>     x->right = y;
>     fix(y);
>     fix(x);
>     return x;
> }
>
> static struct anode *rotate_left(struct anode *x) {
>     struct anode *y = x->right;
>     x->right = y->left;
>     y->left = x;
>     fix(x);
>     fix(y);
>     return y;
> }
>
> static struct anode *insert(struct anode *t, int key) {
>     if (t == NULL) {
>         t = malloc(sizeof *t);
>         if (t == NULL)
>             exit(EXIT_FAILURE);
>         t->key = key;
>         t->height = 1;
>         t->left = t->right = NULL;
>         return t;
>     }
>     if (key < t->key)
>         t->left = insert(t->left, key);
>     else
>         t->right = insert(t->right, key);
>     fix(t);
>     int balance = h(t->left) - h(t->right);
>     if (balance > 1 && key < t->left->key) {
>         printf("  LL case at %d\n", t->key);
>         return rotate_right(t);
>     }
>     if (balance < -1 && key > t->right->key) {
>         printf("  RR case at %d\n", t->key);
>         return rotate_left(t);
>     }
>     if (balance > 1) {
>         printf("  LR case at %d\n", t->key);
>         t->left = rotate_left(t->left);
>         return rotate_right(t);
>     }
>     if (balance < -1) {
>         printf("  RL case at %d\n", t->key);
>         t->right = rotate_right(t->right);
>         return rotate_left(t);
>     }
>     return t;
> }
>
> static void levelorder(struct anode *root) {
>     struct anode *q[32];
>     int head = 0, tail = 0;
>     q[tail++] = root;
>     while (head < tail) {
>         struct anode *t = q[head++];
>         printf(" %d", t->key);
>         if (t->left) q[tail++] = t->left;
>         if (t->right) q[tail++] = t->right;
>     }
>     printf("\n");
> }
>
> static void destroy(struct anode *t) {
>     if (t == NULL) return;
>     destroy(t->left);
>     destroy(t->right);
>     free(t);
> }
>
> int main(void) {
>     int keys[] = {30, 20, 10, 40, 50, 35, 33, 45, 47};
>     struct anode *root = NULL;
>     for (int i = 0; i < 9; i++) {
>         printf("insert %d\n", keys[i]);
>         root = insert(root, keys[i]);
>     }
>     printf("level order:");
>     levelorder(root);
>     printf("height: %d\n", h(root));
>     destroy(root);
>     return 0;
> }
> ```
>
> ```text output-of="avl.c"
> insert 30
> insert 20
> insert 10
>   LL case at 30
> insert 40
> insert 50
>   RR case at 30
> insert 35
>   RL case at 20
> insert 33
> insert 45
> insert 47
>   LR case at 50
> level order: 30 20 40 10 35 47 33 45 50
> height: 4
> ```
>
> </details>

![Four small trees, one after each rotation. After inserting 10, the LL case at 30: root 20 with children 10 and 30. After inserting 50, the RR case at 30: root 20 with left child 10 and right child 40, and 40 has children 30 and 50. After inserting 35, the RL case at 20: root 30, left child 20 with left child 10, right child 40 with children 35 and 50. After inserting 47, the LR case at 50: root 30, left child 20 with left child 10, right child 40 whose children are 35, with left child 33, and 47, with children 45 and 50.](figures/avl-steps.svg)

*Figure 2. The AVL tree of Problem 12 after each of its four rotations.*

> [!STRUX] Practice in Strux
> - [Binary trees](strux:course/trees) walks through traversals and tree properties with a note at each step.
> - [Build from preorder and inorder](strux:topic/bt-build-pre-in) rebuilds a tree from numbers; with A to H as 1 to 8, Problem 10 is preorder `1 2 4 5 7 3 6 8` and inorder `4 2 7 5 1 3 8 6`.
> - [Binary search trees](strux:course/bst) covers search, insert and the three cases of delete.
> - [Keeping trees balanced](strux:course/balanced) shows each rotation case as it happens.

## Heap operations {#heaps}

Heap questions give an array and ask for the array after a build, an extract or an insert. The array is the tree read level by level: the children of index $i$ are at $2i + 1$ and $2i + 2$, and its parent is at $\lfloor (i - 1)/2 \rfloor$. A bottom-up build sifts down every parent, starting with the last one. [Heaps and heapsort](/heaps-priority-queues-and-heapsort#build-linear) explains why the build takes linear time.

**Problem 13.** Build a max-heap from the array 4, 7, 9, 2, 8, 1, 5, 6 with the bottom-up method, counting swaps. Then extract the maximum, and then insert 10. Give the array after each operation and the number of swaps each one makes.

> [!SOLUTION] Show solution
>
> 1. The array has 8 elements, so the last parent is at index $8/2 - 1 = 3$. Sift down indices 3, 2, 1 and 0 in that order, each time swapping with the larger child while that child is larger.
>
>    | Sift down | Swaps | Array after |
>    |---|---|---|
>    | index 3 (key 2) | 2 with 6 | 4 7 9 6 8 1 5 2 |
>    | index 2 (key 9) | none | 4 7 9 6 8 1 5 2 |
>    | index 1 (key 7) | 7 with 8 | 4 8 9 6 7 1 5 2 |
>    | index 0 (key 4) | 4 with 9, then 4 with 5 | 9 8 5 6 7 1 4 2 |
>
>    The heap is 9 8 5 6 7 1 4 2, after 4 swaps.
>
> 2. Extract the maximum, 9. The last element, 2, moves to the root and sinks: it swaps with 8, the larger of 8 and 5, and then with 7, the larger of 6 and 7. The heap is 8 7 5 6 2 1 4, after 2 swaps.
>
> 3. Insert 10 at the end, index 7. Its parent is index 3 (key 6), then index 1 (key 7), then index 0 (key 8), and 10 is larger than each, so it climbs to the root in 3 swaps. The heap is 10 8 5 7 2 1 4 6.
>
> 4. The check: in 10 8 5 7 2 1 4 6, every element at index $i \ge 1$ is at most the one at $\lfloor (i-1)/2 \rfloor$.
>
> <details><summary>Full program</summary>
>
> ```c title="heap.c"
> #include <stdio.h>
>
> static int swaps;
>
> static void sift_down(int a[], int i, int n) {
>     for (;;) {
>         int l = 2 * i + 1, r = 2 * i + 2, big = i;
>         if (l < n && a[l] > a[big]) big = l;
>         if (r < n && a[r] > a[big]) big = r;
>         if (big == i) return;
>         int t = a[i]; a[i] = a[big]; a[big] = t;
>         swaps++;
>         i = big;
>     }
> }
>
> static void sift_up(int a[], int i) {
>     while (i > 0 && a[(i - 1) / 2] < a[i]) {
>         int p = (i - 1) / 2;
>         int t = a[i]; a[i] = a[p]; a[p] = t;
>         swaps++;
>         i = p;
>     }
> }
>
> static void show(const char *what, const int a[], int n) {
>     printf("%-14s", what);
>     for (int i = 0; i < n; i++)
>         printf(" %d", a[i]);
>     printf("   (%d swaps)\n", swaps);
>     swaps = 0;
> }
>
> int main(void) {
>     int a[16] = {4, 7, 9, 2, 8, 1, 5, 6};
>     int n = 8;
>
>     for (int i = n / 2 - 1; i >= 0; i--)        /* bottom-up build */
>         sift_down(a, i, n);
>     show("build:", a, n);
>
>     int top = a[0];                             /* extract the maximum */
>     a[0] = a[--n];
>     sift_down(a, 0, n);
>     printf("extracted %d\n", top);
>     show("after extract:", a, n);
>
>     a[n++] = 10;                                /* insert 10 */
>     sift_up(a, n - 1);
>     show("after insert:", a, n);
>     return 0;
> }
> ```
>
> ```text output-of="heap.c"
> build:         9 8 5 6 7 1 4 2   (4 swaps)
> extracted 9
> after extract: 8 7 5 6 2 1 4   (2 swaps)
> after insert:  10 8 5 7 2 1 4 6   (3 swaps)
> ```
>
> </details>

## Hashing with open addressing {#hashing}

A probing question gives a table size, a hash function and a sequence of keys, and asks for the final table and the probes each insert takes. Keep a row per key with its home slot and the slots it tries, and remember that every slot index is taken modulo the table size. [Open addressing](/open-addressing#linear-probing) defines the three probe sequences and [the tombstone rule](/open-addressing#deletion) for deletion.

**Problem 14.** A table has $m = 11$ slots and $h(k) = k \bmod 11$. Insert the keys 20, 31, 42, 9, 3 and 14, in that order, using (a) linear probing, slot $(h(k) + i) \bmod 11$ on the $i$-th retry; (b) quadratic probing, slot $(h(k) + i^2) \bmod 11$; and (c) double hashing, slot $(h(k) + i \cdot h_2(k)) \bmod 11$ with $h_2(k) = 1 + (k \bmod 10)$. Give each final table and the total number of probes, counting the slot where a key lands as a probe.

> [!SOLUTION] Show solution
>
> 1. The home slots are 9 for 20, 31, 42 and 9, and 3 for 3 and 14. Four keys share one home, so the schemes differ in where the second, third and fourth of them go.
>
> 2. Linear probing. 31 tries 9 and lands in 10. 42 tries 9 and 10 and wraps to 0. 9 tries 9, 10 and 0 and lands in 1. 3 lands in 3, and 14 tries 3 and lands in 4. Probes: 1, 2, 3, 4, 1, 2, a total of 13.
>
> 3. Quadratic probing tries offsets 0, 1, 4 and 9 from home. 31 lands in 10. 42 tries 9, 10 and $(9 + 4) \bmod 11 = 2$. 9 tries 9, 10, 2 and $(9 + 9) \bmod 11 = 7$. 3 lands in 3 and 14 in 4. Probes: 1, 2, 3, 4, 1, 2, again 13. Keys with the same home still follow the same sequence of slots, which is secondary clustering.
>
> 4. Double hashing gives each key its own step $h_2(k)$: 3 for 42, 2 for 31, 10 for 9 and 5 for 14. 31 tries 9 and then $(9 + 2) \bmod 11 = 0$. 42 tries 9 and then $(9 + 3) \bmod 11 = 1$. 9 tries 9 and then $(9 + 10) \bmod 11 = 8$. 3 lands in 3. 14 tries 3, then $(3 + 5) \bmod 11 = 8$, which 9 holds, then $(3 + 10) \bmod 11 = 2$. Probes: 1, 2, 2, 2, 1, 3, a total of 11.
>
> The final tables, with a dash for an empty slot:
>
> | Slot | Linear | Quadratic | Double |
> |---|---|---|---|
> | 0 | 42 | – | 31 |
> | 1 | 9 | – | 42 |
> | 2 | – | 42 | 14 |
> | 3 | 3 | 3 | 3 |
> | 4 | 14 | 14 | – |
> | 5 | – | – | – |
> | 6 | – | – | – |
> | 7 | – | 9 | – |
> | 8 | – | – | 9 |
> | 9 | 20 | 20 | 20 |
> | 10 | 31 | 31 | – |

**Problem 15.** In the linear-probing table of Problem 14, delete 31 and then search for 9. Count the probes of the search when the deleted slot is marked with a tombstone, and say what happens if the slot is simply marked empty.

> [!SOLUTION] Show solution
>
> 1. 31 is in slot 10. With a tombstone, the search for 9 starts at its home, slot 9 (holding 20), passes the tombstone in slot 10, continues to slot 0 (42) and finds 9 in slot 1, after 4 probes.
>
> 2. If slot 10 is marked empty, the search stops there after 2 probes and reports that 9 is missing, although 9 is in the table. Every key that passed slot 10 on its way in, here 42 and 9, becomes unreachable. An insert may reuse the first tombstone it passes, but only after it has followed the probe sequence to an empty slot and confirmed the key is not already further along; a search must step over every tombstone.
>
> <details><summary>Full program</summary>
>
> ```c title="hash.c"
> #include <stdbool.h>
> #include <stdio.h>
>
> #define M 11
> #define EMPTY (-1)
> #define DELETED (-2)
>
> enum kind { LINEAR, QUADRATIC, DOUBLE };
>
> static int slot(int key, int i, enum kind how) {
>     int home = key % M;
>     switch (how) {
>     case LINEAR:    return (home + i) % M;
>     case QUADRATIC: return (home + i * i) % M;
>     default:        return (home + i * (1 + key % (M - 1))) % M;
>     }
> }
>
> /* returns the number of probes, or 0 if no free slot was found */
> static int insert(int t[], int key, enum kind how) {
>     for (int i = 0; i < M; i++) {
>         int s = slot(key, i, how);
>         if (t[s] == EMPTY || t[s] == DELETED) {
>             t[s] = key;
>             return i + 1;
>         }
>     }
>     return 0;
> }
>
> static bool search(const int t[], int key, enum kind how, int *probes) {
>     for (int i = 0; i < M; i++) {
>         int s = slot(key, i, how);
>         *probes = i + 1;
>         if (t[s] == EMPTY) return false;     /* a DELETED slot does not stop the search */
>         if (t[s] == key) return true;
>     }
>     return false;
> }
>
> static bool delete(int t[], int key, enum kind how) {
>     for (int i = 0; i < M; i++) {
>         int s = slot(key, i, how);
>         if (t[s] == EMPTY) return false;
>         if (t[s] == key) {
>             t[s] = DELETED;                  /* a tombstone, not EMPTY */
>             return true;
>         }
>     }
>     return false;
> }
>
> static void show(const int t[]) {
>     for (int s = 0; s < M; s++) {
>         if (t[s] == EMPTY) printf("  .");
>         else if (t[s] == DELETED) printf("  D");
>         else printf(" %2d", t[s]);
>     }
>     printf("\n");
> }
>
> int main(void) {
>     const int keys[] = {20, 31, 42, 9, 3, 14};
>     const char *names[] = {"linear", "quadratic", "double"};
>     int lin[M];
>     for (int how = LINEAR; how <= DOUBLE; how++) {
>         int t[M], total = 0;
>         for (int s = 0; s < M; s++) t[s] = EMPTY;
>         printf("%s probes:", names[how]);
>         for (int k = 0; k < 6; k++) {
>             int p = insert(t, keys[k], (enum kind)how);
>             printf(" %d", p);
>             total += p;
>         }
>         printf("  (total %d)\n", total);
>         show(t);
>         if (how == LINEAR)
>             for (int s = 0; s < M; s++) lin[s] = t[s];
>     }
>     int p;
>     delete(lin, 31, LINEAR);
>     bool found = search(lin, 9, LINEAR, &p);
>     printf("after deleting 31: search 9 %s after %d probes\n", found ? "found" : "missed", p);
>     return 0;
> }
> ```
>
> ```text output-of="hash.c"
> linear probes: 1 2 3 4 1 2  (total 13)
>  42  9  .  3 14  .  .  .  . 20 31
> quadratic probes: 1 2 3 4 1 2  (total 13)
>   .  . 42  3 14  .  .  9  . 20 31
> double probes: 1 2 2 2 1 3  (total 11)
>  31 42 14  3  .  .  .  .  9 20  .
> after deleting 31: search 9 found after 4 probes
> ```
>
> </details>

<Quiz id="q6" />

> [!STRUX] Practice in Strux
> - [Heaps and tries](strux:course/heaps-tries) builds a heap bottom-up, extracts and inserts, one swap at a time.
> - [Hashing](strux:course/hashing) runs chaining and the three probe sequences on small tables.
> - [Linear against quadratic probing](strux:compare/oa-linear-insert,oa-quadratic) runs both on the same keys; set the table size to 11 and insert the keys of Problem 14.

## Graphs by hand: BFS, DFS, Dijkstra and spanning trees {#graphs}

Graph traces depend on the order in which neighbours are taken, so state it. In the problems below every vertex takes its neighbours in alphabetical order, and Dijkstra and Prim settle the lowest letter when two candidates tie. Figure 3 is the graph for all three problems. [Graph traversal](/graph-traversal#bfs), [shortest paths](/shortest-paths#dijkstra) and [minimum spanning trees](/minimum-spanning-trees#prim) teach the algorithms.

![An undirected weighted graph with six vertices A to F. Edges and weights: A–B 4, A–D 2, B–D 3, B–E 5, D–E 8, C–D 10, C–E 2, E–F 6 and C–F 7. A is at the top left, B at the top middle, D at the bottom left, E in the middle, C at the bottom right and F at the top right.](figures/graph.svg)

*Figure 3. The graph of the last three problems.*

**Problem 16.** Ignoring the weights, list the vertices of the graph in Figure 3 in the order a breadth-first search from A visits them, with the number of edges from A to each. Then list them in the order of a recursive depth-first search from A.

> [!SOLUTION] Show solution
>
> 1. BFS uses a queue. A's neighbours B and D join first. Taking B, the new neighbour is E. Taking D, the new neighbour is C. Taking E, the new neighbour is F. The order is A, B, D, E, C, F, at distances 0, 1, 1, 2, 2 and 3 edges.
>
> 2. DFS follows the first unvisited neighbour as deep as it can. From A it goes to B, and from B to D, because A is already visited. D's neighbours are A, B, C and E, so it goes to C, and from C, whose neighbour D is visited, to E. From E the only unvisited neighbour is F. The order is A, B, D, C, E, F.
>
> 3. Both searches visit every vertex once and examine each edge from both ends, so each takes $\Theta(V + E)$ time with adjacency lists. The orders differ because a queue finishes a whole level before the next one, while the recursion goes deep first.

**Problem 17.** Run Dijkstra's algorithm from A on the graph of Figure 3. Show the tentative distances after each vertex is settled, the final distances and the shortest-path tree.

> [!SOLUTION] Show solution
>
> 1. Each round settles the unsettled vertex with the smallest tentative distance, then relaxes the edges out of it. A dash means no path has been found yet.
>
>    | Settled | A | B | C | D | E | F |
>    |---|---|---|---|---|---|---|
>    | A | 0 | 4 | – | 2 | – | – |
>    | D | 0 | 4 | 12 | 2 | 10 | – |
>    | B | 0 | 4 | 12 | 2 | 9 | – |
>    | E | 0 | 4 | 11 | 2 | 9 | 15 |
>    | C | 0 | 4 | 11 | 2 | 9 | 15 |
>    | F | 0 | 4 | 11 | 2 | 9 | 15 |
>
> 2. Settling D offers B the distance $2 + 3 = 5$, worse than the direct 4, so B keeps the edge A–B. Settling B improves E from $2 + 8 = 10$ to $4 + 5 = 9$, and settling E improves C from 12 to $9 + 2 = 11$. F gets $9 + 6 = 15$ from E, and C's offer of $11 + 7 = 18$ is worse.
>
> 3. The vertices are settled in the order A, D, B, E, C, F. The final distances are A 0, B 4, C 11, D 2, E 9 and F 15, and the shortest-path tree uses the edges A–B, A–D, B–E, E–C and E–F.

**Problem 18.** Find a minimum spanning tree of the graph in Figure 3 with Prim's algorithm from A and with Kruskal's algorithm. Give the edges in the order each algorithm adds them and the total weight. Is the shortest-path tree of Problem 17 a minimum spanning tree?

> [!SOLUTION] Show solution
>
> 1. Prim grows one tree from A and always adds the cheapest edge leaving it. From A the cheaper edge is A–D (2). From A and D the cheapest leaving edge is D–B (3). Then B–E (5), since the alternatives are C–D (10) and D–E (8). From E come E–C (2) and finally E–F (6), which is cheaper than C–F (7).
>
> 2. Kruskal sorts all the edges by weight and accepts an edge unless its ends are already connected:
>
>    | Edge | Weight | Decision |
>    |---|---|---|
>    | A–D | 2 | accept |
>    | C–E | 2 | accept |
>    | B–D | 3 | accept |
>    | A–B | 4 | reject: A and B are joined through D |
>    | B–E | 5 | accept |
>    | E–F | 6 | accept |
>    | C–F | 7 | reject |
>    | D–E | 8 | reject |
>    | C–D | 10 | reject |
>
> 3. Both find the same tree, with the edges A–D, B–D, B–E, C–E and E–F and total weight
>
>    $$
>    2 + 3 + 5 + 2 + 6 = 18.
>    $$
>
>    It has $6 - 1 = 5$ edges, as every spanning tree of 6 vertices must. All the weights here are distinct except the two edges of weight 2, which are both in the tree, so this is the only minimum spanning tree.
>
> 4. The shortest-path tree of Problem 17 has weight $4 + 2 + 5 + 2 + 6 = 19$: it uses A–B (4) where the spanning tree uses B–D (3). The two trees answer different questions. Dijkstra keeps each vertex's distance from A small, and the edge A–B gives B its distance 4, while Prim and Kruskal keep the sum of all edge weights small, and in the minimum spanning tree the path from A to B costs $2 + 3 = 5$.
>
> <details><summary>Full program</summary>
>
> ```c title="graph.c"
> #include <limits.h>
> #include <stdbool.h>
> #include <stdio.h>
>
> #define N 6                                  /* vertices A..F are 0..5 */
> static int w[N][N];                          /* 0 means no edge */
>
> static void edge(char a, char b, int weight) {
>     w[a - 'A'][b - 'A'] = w[b - 'A'][a - 'A'] = weight;
> }
>
> static void bfs(int s) {
>     int q[N], head = 0, tail = 0, dist[N];
>     for (int v = 0; v < N; v++) dist[v] = -1;
>     dist[s] = 0;
>     q[tail++] = s;
>     printf("BFS:");
>     while (head < tail) {
>         int x = q[head++];
>         printf(" %c(%d)", 'A' + x, dist[x]);
>         for (int y = 0; y < N; y++)          /* neighbours in alphabetical order */
>             if (w[x][y] && dist[y] < 0) {
>                 dist[y] = dist[x] + 1;
>                 q[tail++] = y;
>             }
>     }
>     printf("\n");
> }
>
> static bool seen[N];
> static void dfs(int x) {
>     seen[x] = true;
>     printf(" %c", 'A' + x);
>     for (int y = 0; y < N; y++)
>         if (w[x][y] && !seen[y]) dfs(y);
> }
>
> /* Dijkstra (prim == false) and Prim (prim == true) differ in one line */
> static void grow(int s, bool prim) {
>     int key[N], parent[N];
>     bool done[N] = {false};
>     for (int v = 0; v < N; v++) { key[v] = INT_MAX; parent[v] = -1; }
>     key[s] = 0;
>     int total = 0;
>     printf("%s:", prim ? "Prim" : "Dijkstra");
>     for (int round = 0; round < N; round++) {
>         int u = -1;
>         for (int v = 0; v < N; v++)
>             if (!done[v] && (u < 0 || key[v] < key[u])) u = v;
>         done[u] = true;
>         total += key[u];
>         printf(" %c=%d", 'A' + u, key[u]);
>         if (parent[u] >= 0) printf("(%c)", 'A' + parent[u]);
>         for (int y = 0; y < N; y++) {
>             if (!w[u][y] || done[y]) continue;
>             int cand = prim ? w[u][y] : key[u] + w[u][y];
>             if (cand < key[y]) { key[y] = cand; parent[y] = u; }
>         }
>     }
>     if (prim) printf("  total %d", total);
>     printf("\n");
> }
>
> static int up[N];
> static int find(int x) { while (up[x] != x) x = up[x]; return x; }
>
> static void kruskal(void) {
>     int total = 0;
>     for (int v = 0; v < N; v++) up[v] = v;
>     printf("Kruskal:");
>     for (int weight = 1; weight <= 10; weight++)       /* edges by weight, then by name */
>         for (int a = 0; a < N; a++)
>             for (int b = a + 1; b < N; b++) {
>                 if (w[a][b] != weight) continue;
>                 int ra = find(a), rb = find(b);
>                 printf(" %c%c:%d%s", 'A' + a, 'A' + b, weight, ra == rb ? "x" : "");
>                 if (ra != rb) { up[ra] = rb; total += weight; }
>             }
>     printf("  total %d\n", total);
> }
>
> int main(void) {
>     edge('A', 'B', 4); edge('A', 'D', 2); edge('B', 'D', 3);
>     edge('B', 'E', 5); edge('D', 'E', 8); edge('C', 'D', 10);
>     edge('C', 'E', 2); edge('E', 'F', 6); edge('C', 'F', 7);
>     bfs(0);
>     printf("DFS:");
>     dfs(0);
>     printf("\n");
>     grow(0, false);
>     grow(0, true);
>     kruskal();
>     return 0;
> }
> ```
>
> In the output, `D=2(A)` means that D was settled with the value 2 by an edge from A; for Prim the value is the weight of that edge. An `x` after a Kruskal edge marks a rejected edge.
>
> ```text output-of="graph.c"
> BFS: A(0) B(1) D(1) E(2) C(2) F(3)
> DFS: A B D C E F
> Dijkstra: A=0 D=2(A) B=4(A) E=9(B) C=11(E) F=15(E)
> Prim: A=0 D=2(A) B=3(D) E=5(B) C=2(E) F=6(E)  total 18
> Kruskal: AD:2 CE:2 BD:3 AB:4x BE:5 EF:6 CF:7x DE:8x CD:10x  total 18
> ```
>
> </details>

<Quiz id="q7" />

> [!STRUX] Practice in Strux
> - [Graphs](strux:course/graphs) runs every algorithm of this section on small graphs, with a note on what to watch.
> - [Dijkstra against Prim](strux:compare/dijkstra,prim) runs both from the same start; enter Figure 3's graph with A to F as vertices 0 to 5 and compare the two trees.
> - [BFS against DFS](strux:compare/bfs,dfs) shows the queue and the recursion side by side on the same graph.

## More exam practice by topic {#more}

Several classic exam questions need a whole chapter's setting, and each is worked in the chapter that teaches its structure.

- A stack that grows downward from the end of its array, and what its empty state looks like: [stacks](/introduction-to-stacks#stack-growing-downward).
- Deleting vowels from a dynamically allocated character matrix by shifting the later elements: [arrays](/dsa-arrays).
- Searching a doubly linked list and printing a node's neighbours, and inserting student records in order of CGPA: [doubly linked lists](/doubly-linked-lists-one-step-at-a-time#sorted-insert).
- Concatenating two circular lists in constant time: [circular lists](/circular-linked-lists-one-step-at-a-time#convert-join).
- Deleting every odd value from a list: [singly linked lists](/introduction-to-linked-lists).
- Merging two lists alternately, splitting a list into alternate nodes, and reversing the values at even positions: [linked list techniques](/dsa-linked-lists#exam).
- Representing a sparse matrix as triplets, transposing it and adding two sparse matrices, and a list node for terms in $x$, $y$ and $z$: [sparse matrices and polynomials](/sparse-matrices-and-polynomials).
- An output-restricted deque, which inserts at both ends and deletes at one: [deques](/dsa-queues#restricted-deques).

For practice beyond written exams, [the LeetCode roadmap](/125-essential-problems-from-leetcode) groups interview problems by the pattern that solves them, and [the C practice workbook](/c-practice-workbook) drills the pointer and memory skills that every list and tree problem above depends on.
