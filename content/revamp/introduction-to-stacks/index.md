---
title: "Stacks: ADT, Implementations and Applications"
slug: "introduction-to-stacks"
date: "2024-08-09T15:24:05.353Z"
updated: "2026-12-14"
description: "A stack hands back the item added most recently. This chapter builds it in C with an array and with a linked list, settles how a pop should report an empty stack, and uses it for bracket matching, undo and redo, the call stack, the monotonic stack and the min stack."
tags: [data-structures, algorithms, stack, lifo, monotonic-stack, min-stack, linked-list, c]
series: "Data Structures and Algorithms"
series_order: 19
teaches: [stack-adt, lifo, array-stack, linked-stack, overflow-underflow, error-signalling-vs-sentinel-values, balanced-brackets, reverse-with-stack, undo-redo-two-stacks, next-greater-element-monotonic-stack, min-stack, stack-growing-downward]
mentions: [adt-concept, node-and-head, dynamic-array, growth-by-doubling, aggregate-method, call-stack, stack-frame, recursion-depth-and-stack-space, queue-adt, in-place-reverse, hash-map, strux-workbench, infix-prefix-postfix-notation]
prerequisites: [introduction-to-linked-lists, dynamic-arrays-and-amortized-analysis, how-do-functions-work-in-c]
merged_from: [introduction-to-stacks]
---

A text editor undoes the most recent edit first. A compiler that reads `{ ( ) }` must close the bracket that was opened last before it can close the one opened earlier. A running program returns from the function it called most recently before it can return from the caller. Each of these keeps a pile in which the item added last is the first one taken off, and that pile is a **stack**.

This chapter defines the stack, builds it in C twice, with an array and with a linked list, and settles how a pop should report that the stack is empty. It then uses the stack for bracket matching, reversal, undo and redo and the call stack, and ends with two techniques that interviews ask for again and again: the monotonic stack and the min stack.

**Prerequisites:** [Singly linked lists](/introduction-to-linked-lists) for nodes and `malloc`, [dynamic arrays](/dynamic-arrays-and-amortized-analysis) for growth by doubling and amortized cost, and [how functions work in C](/how-do-functions-work-in-c#call-stack) for stack frames. The animations come from [Strux](/strux-the-dsa-workbench), which runs the same algorithms as this chapter's programs.

## The stack ADT {#stack-adt}

A data structure is a concrete way of laying data out in memory. An [abstract data type](/why-and-what-of-dsa) (ADT) is defined only by its operations and what they promise, and leaves the layout open. The stack ADT has these operations.

- `push(x)` puts `x` on the **top** of the stack.
- `pop()` removes the top item and returns it. It requires a non-empty stack.
- `peek()`, also called `top()`, returns the top item without removing it. It also requires a non-empty stack.
- `isEmpty()` and `size()` report how many items the stack holds.
- `isFull()` exists only for a stack with a fixed capacity.

The rule that ties them together is **LIFO**, last in, first out: a pop always returns the item pushed most recently among those still on the stack. Equivalently, if `x` was pushed before `y` and both are still there, `y` comes off first. A pile of plates works the same way, since a plate can be taken only from the top.

Start with an empty stack and push 10, 20 and 30. The 30 is on top, so a pop returns 30. A peek now returns 20 and leaves the stack holding 10 and 20, bottom to top. No operation reaches below the top: there is no search and no access by position. That restriction is the point of a stack, because the top item is always the one most recently started and not yet finished, which is exactly what bracket matching, undo and function calls need.

Two operations can fail. A pop or a peek on an empty stack is an **underflow**, and a push onto a full fixed-capacity stack is an **overflow**. Underflow breaks the ADT's own precondition; overflow is a limit of one implementation, since the abstract stack has no capacity.

<Quiz id="q1" />

## A stack in an array {#array-stack}

The simplest storage is an array and one index. This chapter and Strux use the same convention: `top` is the index of the top item, and -1 means the stack is empty. A push moves `top` up one slot and writes there; a pop reads the top slot and moves `top` down. The stack is full when `top` is `CAP - 1`, the last slot, and it holds `top + 1` items.

```c id="array-core"
#define CAP 4

typedef struct {
    int items[CAP];
    int top;          // index of the top item; -1 when empty
} Stack;

bool push(Stack *s, int x) {
    if (s->top == CAP - 1)
        return false;             // overflow: no slot above top
    s->top++;
    s->items[s->top] = x;
    return true;
}

bool pop(Stack *s, int *out) {
    if (s->top == -1)
        return false;             // underflow: nothing to pop
    *out = s->items[s->top];
    s->top--;                     // the value stays in the array
    return true;
}
```

<details><summary>Full program</summary>

```c title="array.c"
#include <stdbool.h>
#include <stdio.h>

#define CAP 4

typedef struct {
    int items[CAP];
    int top;          // index of the top item; -1 when empty
} Stack;

bool push(Stack *s, int x) {
    if (s->top == CAP - 1)
        return false;             // overflow: no slot above top
    s->top++;
    s->items[s->top] = x;
    return true;
}

bool pop(Stack *s, int *out) {
    if (s->top == -1)
        return false;             // underflow: nothing to pop
    *out = s->items[s->top];
    s->top--;                     // the value stays in the array
    return true;
}

int main(void) {
    Stack s = {.top = -1};
    int ops[] = {10, 20, 30, 0, 40, 50, 60, 0, 0, 0, 0, 0};   // 0 stands for a pop
    int used = 0;                 // slots ever written, for printing only
    char label[24];
    printf("op            top  slots (garbage in brackets)\n");
    for (int i = 0; i < 12; i++) {
        int x = ops[i];
        if (x == 0 && pop(&s, &x))
            snprintf(label, sizeof label, "pop -> %d", x);
        else if (x == 0)
            snprintf(label, sizeof label, "pop: empty");
        else if (push(&s, x))
            snprintf(label, sizeof label, "push %d", x);
        else
            snprintf(label, sizeof label, "push %d: full", x);
        if (s.top + 1 > used)
            used = s.top + 1;
        printf("%-13s%4d ", label, s.top);
        for (int k = 0; k < used; k++)
            printf(k <= s.top ? " %d" : " (%d)", s.items[k]);
        printf("\n");
    }
    return 0;
}
```

</details>

The program runs twelve operations on a stack with `CAP` 4: push 10, 20 and 30, pop once, push 40, 50 and 60, then pop five times. The last column lists every slot written so far, with the slots above `top` in brackets.

```text output-of="array.c"
op            top  slots (garbage in brackets)
push 10         0  10
push 20         1  10 20
push 30         2  10 20 30
pop -> 30       1  10 20 (30)
push 40         2  10 20 40
push 50         3  10 20 40 50
push 60: full   3  10 20 40 50
pop -> 50       2  10 20 40 (50)
pop -> 40       1  10 20 (40) (50)
pop -> 20       0  10 (20) (40) (50)
pop -> 10      -1  (10) (20) (40) (50)
pop: empty     -1  (10) (20) (40) (50)
```

### Overflow and underflow {#overflow-underflow}

The push of 60 finds `top` equal to `CAP - 1`, which is 3, and refuses: 60 is stored nowhere. The last pop finds `top` equal to -1 and refuses as well. In both cases the function returns `false` and leaves the stack exactly as it was.

The two tests are what keep a stack from corrupting memory. Without the first, the push of 60 would write `items[4]`, one slot past the end of the array; C does not check array bounds, so the behaviour is undefined, and in practice the write lands on whatever lies next in memory. Without the second, a pop of an empty stack would read `items[-1]`. Every array stack needs both tests, and so does every function that indexes the array directly.

### Popped values stay behind {#garbage}

The pop of 30 only moved `top` from 2 to 1. The 30 is still in `items[2]`, shown in brackets, until the push of 40 writes over it. After the last pop the array still holds 10, 20, 40 and 50, but `top` is -1, so none of them is on the stack. Values above `top` are **garbage**: they are not part of the stack, and the next push overwrites them. Clearing them would cost a write and buy nothing, as long as every access goes through `top`.

Two things follow. A function that prints the whole array instead of `items[0..top]` shows stale values. And in a stack of pointers in a language with a garbage collector, a stale pointer above `top` keeps its object alive, so library stacks in such languages clear the slot on every pop.

![Three columns of four slots each, slot 0 at the bottom. Left, after pushing 10, 20 and 30: slots 0 to 2 hold them, slot 3 is empty, and top is 2. Middle, after a pop returns 30: top is 1 and the 30 still sits in slot 2, shaded as garbage. Right, after the last pop: top is -1, and the slots still hold 10, 20, 40 and 50, all shaded as garbage.](figures/array-stack.svg)

*Figure 1. An array stack with capacity 4. A pop moves top down and leaves the value in the array.*

<StruxReplay input="verify/strux/stack-array-cap4.json" label="Watch this stack in Strux" />

Strux runs the same twelve operations, and its last sentence lists the pops in order, 30, 50, 40, 20, 10. Its `pop` returns -1 for an empty stack to keep the animation short; the next section explains why this chapter's `pop` returns a status instead.

<Quiz id="q2" />

## Reporting an empty stack {#error-signalling}

Many textbook stacks declare `int pop(Stack *s)` and return -1 when the stack is empty. The trouble is that -1 is an ordinary `int`. A stack of temperatures, account balances or differences can hold -1, and then the caller cannot tell an empty stack from a stack whose top item is -1. Returning `INT_MIN` or `INT_MAX` instead changes nothing, because any value of the item type can be data. A value that stands for "no result" is called a **sentinel** (the same word also names the [dummy node](/introduction-to-linked-lists#sentinel) of a linked list, a different idea), and a sentinel is safe only when it lies outside the set of values the stack can ever hold.

There are three sound ways to report an empty stack.

1. **A status and an out-parameter.** `bool pop(Stack *s, int *out)` returns whether it succeeded and writes the item through `out` only on success. This is the convention of this chapter and of the whole series; the doubly linked list's [`pop_back`](/doubly-linked-lists-one-step-at-a-time#tail) already follows it. It also gives a natural loop: `while (pop(&s, &x))` pops until the stack is empty.
2. **A precondition.** The ADT says pop requires a non-empty stack, so the caller must test `isEmpty()` first, and a pop of an empty stack is a bug in the caller. A C implementation can check it with `assert`. C++'s `std::stack` takes this view: popping an empty one is undefined behaviour.
3. **An exception.** Languages that have them, such as Java and Python, throw one from a pop of an empty stack.

A sentinel is still fine where the values exclude it. A stack of array indices never holds a negative index, so -1 can mean "none" there, and the next-greater-element program below uses the index `n`, which is one past the last valid index, in the same way.

<Quiz id="q3" />

## A linked stack {#linked-stack}

An array stack has a fixed capacity. A linked list grows one node at a time, and a stack needs only one end of it. The top of the stack must be the **head** of the list: inserting and removing the first node both take constant time, whereas [removing the last node](/introduction-to-linked-lists#delete) of a singly linked list needs the node before it, which only a walk from the head can find. So the stack keeps one pointer, `top`, which is `NULL` when the stack is empty.

```c id="linked-core"
bool push(LinkedStack *s, int x) {
    struct node *n = malloc(sizeof *n);
    if (n == NULL)
        return false;             // out of memory: the only kind of overflow
    n->data = x;
    n->next = s->top;             // the old top goes below the new node
    s->top = n;
    return true;
}

bool pop(LinkedStack *s, int *out) {
    struct node *old = s->top;
    if (old == NULL)
        return false;             // underflow
    *out = old->data;
    s->top = old->next;
    free(old);
    return true;
}
```

<details><summary>Full program</summary>

```c title="linked.c"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

struct node {
    int data;
    struct node *next;    // the node below this one
};

typedef struct {
    struct node *top;     // NULL when the stack is empty
} LinkedStack;

bool push(LinkedStack *s, int x) {
    struct node *n = malloc(sizeof *n);
    if (n == NULL)
        return false;             // out of memory: the only kind of overflow
    n->data = x;
    n->next = s->top;             // the old top goes below the new node
    s->top = n;
    return true;
}

bool pop(LinkedStack *s, int *out) {
    struct node *old = s->top;
    if (old == NULL)
        return false;             // underflow
    *out = old->data;
    s->top = old->next;
    free(old);
    return true;
}

static void show(const char *what, const LinkedStack *s) {
    printf("%-11s top ->", what);
    for (const struct node *p = s->top; p != NULL; p = p->next)
        printf(" %d ->", p->data);
    printf(" NULL\n");
}

int main(void) {
    LinkedStack s = {.top = NULL};
    int ops[] = {10, 20, 30, 0, 40, 0, 0, 0, 0};   // 0 stands for a pop
    char label[24];
    for (int i = 0; i < 9; i++) {
        int x = ops[i];
        if (x == 0 && pop(&s, &x))
            snprintf(label, sizeof label, "pop -> %d", x);
        else if (x == 0)
            snprintf(label, sizeof label, "pop: empty");
        else if (push(&s, x))
            snprintf(label, sizeof label, "push %d", x);
        else
            snprintf(label, sizeof label, "push %d: no memory", x);
        show(label, &s);
    }
    printf("each node takes %zu bytes\n", sizeof(struct node));
    return 0;
}
```

```text output-of="linked.c"
push 10     top -> 10 -> NULL
push 20     top -> 20 -> 10 -> NULL
push 30     top -> 30 -> 20 -> 10 -> NULL
pop -> 30   top -> 20 -> 10 -> NULL
push 40     top -> 40 -> 20 -> 10 -> NULL
pop -> 40   top -> 20 -> 10 -> NULL
pop -> 20   top -> 10 -> NULL
pop -> 10   top -> NULL
pop: empty  top -> NULL
each node takes 16 bytes
```

</details>

A push links the new node above the old top and then moves `top` to it. The same two lines handle the empty stack, since the first node's `next` simply becomes `NULL`. A pop saves the old top, moves `top` to the node below, and only then frees the saved node; freeing first and reading `old->next` afterwards would read freed memory. The program pushes 10, 20 and 30, pops once, pushes 40 and pops four times, and its last pop finds `top` equal to `NULL` and is refused.

![Four nodes in a row. Three of them hold 30, 20 and 10, joined by next arrows, and the last next field holds NULL. A pointer labelled top before points at the 30 node. A new node holding 40, drawn dashed, sits to the left with its next arrow pointing at the 30 node, and a dashed pointer labelled top after push 40 points at it. Notes below: push sets n->next = top and then top = n; pop sets top = top->next and then frees the old top.](figures/linked-stack.svg)

*Figure 2. A linked stack: push links a node above the old top, pop unlinks the top node and frees it.*

<StruxReplay input="verify/strux/stack-linked.json" label="Watch the linked stack in Strux" />

Strux runs the same nine operations and counts 4 mallocs and 4 frees: every node that was allocated is freed, and the fifth pop is refused. Strux's machine has 4-byte pointers, so its nodes take 8 bytes; on a typical 64-bit machine a node takes 16 bytes, made of 4 bytes of data, 4 of padding and an 8-byte pointer.

### Array or linked list {#array-vs-linked}

Both versions do every operation in $\Theta(1)$ time. They differ in capacity, memory and speed per item, and a third version, an array that doubles when it is full, combines the advantages of both.

| Stack | push | pop | Capacity | Memory per `int` item |
|---|---|---|---|---|
| Fixed array | $\Theta(1)$ | $\Theta(1)$ | fixed | 4 bytes, but every slot is reserved |
| Linked list | $\Theta(1)$ plus a `malloc` | $\Theta(1)$ plus a `free` | until memory runs out | 16 bytes plus the allocator's overhead |
| Growable array | $\Theta(1)$ amortized | $\Theta(1)$ | until memory runs out | 4 bytes per slot, some slots spare |

The growable array is the usual choice in practice. Its items sit side by side in memory, it calls the allocator only when it grows, and doubling makes each push $\Theta(1)$ amortized by the [aggregate argument for dynamic arrays](/dynamic-arrays-and-amortized-analysis#aggregate). A stack can grow with a plain `realloc`, because its items always start at slot 0; a [circular queue](/introduction-to-queues#circular-queue) cannot, since its items may wrap round the end. The linked stack wins when no single push may ever take long, because a doubling copies every item at once, or when the nodes already exist and only need to be linked.

<details><summary>Full program</summary>

```c title="stack.c"
// A reusable stack of ints: an array on the heap that doubles when it is full.
#include <limits.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

typedef struct {
    int *items;
    int cap;     // number of slots
    int top;     // index of the top item; -1 when empty
} Stack;

bool stack_init(Stack *s, int cap) {
    if (cap < 1)
        cap = 1;
    s->items = malloc((size_t)cap * sizeof *s->items);
    s->cap = cap;
    s->top = -1;
    return s->items != NULL;
}

void stack_free(Stack *s) {
    free(s->items);
    s->items = NULL;
    s->cap = 0;
    s->top = -1;
}

bool stack_is_empty(const Stack *s) { return s->top == -1; }
int stack_size(const Stack *s) { return s->top + 1; }

bool push(Stack *s, int x) {
    if (s->top == s->cap - 1) {                       // full: double the array
        if (s->cap > INT_MAX / 2)
            return false;                             // doubling would overflow cap
        int *bigger = realloc(s->items, 2 * (size_t)s->cap * sizeof *bigger);
        if (bigger == NULL)
            return false;                             // the old array is still valid
        s->items = bigger;
        s->cap *= 2;
    }
    s->items[++s->top] = x;
    return true;
}

bool pop(Stack *s, int *out) {
    if (s->top == -1)
        return false;
    *out = s->items[s->top--];
    return true;
}

bool peek(const Stack *s, int *out) {
    if (s->top == -1)
        return false;
    *out = s->items[s->top];
    return true;
}

int main(void) {
    Stack s;
    int x;
    if (!stack_init(&s, 2))
        return 1;
    for (int v = 1; v <= 5; v++) {
        push(&s, v);
        printf("push %d: size %d, capacity %d\n", v, stack_size(&s), s.cap);
    }
    if (peek(&s, &x))
        printf("top item %d\n", x);
    printf("pop:");
    while (pop(&s, &x))
        printf(" %d", x);
    printf("\nempty: %s\n", stack_is_empty(&s) ? "yes" : "no");
    stack_free(&s);
    return 0;
}
```

```text output-of="stack.c"
push 1: size 1, capacity 2
push 2: size 2, capacity 2
push 3: size 3, capacity 4
push 4: size 4, capacity 4
push 5: size 5, capacity 8
top item 5
pop: 5 4 3 2 1
empty: yes
```

</details>

This file is the reusable stack of the series: it starts with capacity 2 here, doubles to 4 at the third push and to 8 at the fifth, and later chapters paste it whenever they need a stack of integers.

> [!STRUX] Practice in Strux
> - [Linked stack against array stack](strux:compare/stack-linked,stack-array) runs both on the same operations; type `+1 +2 +3 +4 +5 - -` with capacity 4 and watch only the array refuse the 5.
> - [Push and pop in an array](strux:topic/stack-array) has a "Popped values stay behind" preset; predict which slots hold garbage before pressing play.

## Stacks that grow downward {#stack-growing-downward}

Nothing requires the bottom of an array stack to be slot 0. A stack can just as well start at the last slot, `N - 1`, and grow toward slot 0. With `top` again the index of the top item, the empty stack has `top` equal to `N`, one past the last slot; a push first decrements `top` and then writes, and the stack is full when `top` is 0.

The main reason to do this is to let two stacks share one array. Stack 1 grows up from slot 0 and stack 2 grows down from slot `N - 1`, so the free slots always lie between the two tops. Either stack may use any free slot, and the array is full only when `top1 + 1 == top2`, that is, when no slot is left at all. Splitting the array into two fixed halves instead would let one stack overflow while the other half stands empty. Implementing two stacks in one array is a classic interview question for exactly this reason.

![An array of 10 slots numbered 0 to 9. Slots 0, 1 and 2 hold 11, 12 and 13, the items of stack 1, with top1 = 2 pointing at slot 2; an arrow below says stack 1 grows up. Slots 9 and 8 hold 91 and 92, the items of stack 2, with top2 = 8 pointing at slot 8; an arrow below says stack 2 grows down. Slots 3 to 7 are empty. A heading says the array is full when top1 + 1 == top2.](figures/two-stacks.svg)

*Figure 3. Two stacks in one array of 10 slots. The 5 free slots between the tops belong to whichever stack needs them.*

The same layout appears in the classic picture of a running process: the heap grows toward higher addresses, and on most machines, including x86-64, ARM and RISC-V, the call stack starts near the top of the address space and grows toward lower addresses, so the free space between them serves both. Modern 64-bit systems place other mappings in that gap as well, but the two growth directions are the same.

The downward direction also changes the empty and full tests, and the convention for `top` changes them again: `top` may mark the top item, as in this chapter, or the next free slot. Exam questions mix these, so trace one push before answering.

**Problem.** A stack uses an array `st[N]` and an integer `pos`. A push stores `st[pos] = x` and then sets `pos = pos - 1`; a pop sets `pos = pos + 1` and then returns `st[pos]`. To what must `pos` be initialised for an empty stack of capacity $N$, and what are the empty and full tests?

> [!SOLUTION] Show solution
>
> 1. A push writes at `st[pos]` before it moves `pos`, so `pos` is the index of the next free slot, and a push moves it down. The stack grows downward.
> 2. The first push must write the first slot of a downward stack, the highest index, so the empty stack has
>
>    $$
>    \text{pos} = N - 1.
>    $$
>
> 3. After $k$ pushes and no pops, $\text{pos} = N - 1 - k$. The stack holds $N$ items when $\text{pos} = -1$, so it is full when `pos == -1` and empty when `pos == N - 1`. A pop of the empty stack would read `st[N]`, past the end, so the pop needs the test as well.
> 4. A check with $N = 4$: the pushes of 7 and 8 write `st[3]` and `st[2]` and leave `pos` at 1, and a pop moves `pos` back to 2 and returns 8, the item pushed last.

<Quiz id="q4" />

## Matching brackets {#balanced-brackets}

A compiler, a JSON parser and an editor that highlights the partner of a bracket all solve the same problem. Given a string with the brackets `()`, `[]` and `{}` among other characters, decide whether it is **balanced**: every closing bracket must match the most recent opening bracket that is still unmatched, and none may be left open at the end.

The phrase "most recent still unmatched" is LIFO, so a stack fits. Scan the string from left to right. Push every opening bracket. At a closing bracket, the stack must not be empty and its top must be the matching opener; if so, pop it. At the end of the string the stack must be empty. That gives three ways to fail: a closer of the wrong kind, a closer with nothing open, and an opener left open at the end.

```c id="brackets-core"
bool balanced(const char *s, size_t *where) {
    char stack[MAXDEPTH];
    int top = -1;
    size_t i;
    for (i = 0; s[i] != '\0'; i++) {
        char c = s[i];
        if (c == '(' || c == '[' || c == '{') {
            if (top == MAXDEPTH - 1)
                break;                    // nested too deeply for this stack
            stack[++top] = c;
        } else if (c == ')' || c == ']' || c == '}') {
            if (top == -1 || stack[top] != opener(c))
                break;                    // nothing open, or the wrong kind
            top--;
        }
    }
    *where = i;
    return s[i] == '\0' && top == -1;     // the end, with nothing left open
}
```

<details><summary>Full program</summary>

```c title="brackets.c"
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

#define MAXDEPTH 64

static char opener(char closer) {
    return closer == ')' ? '(' : closer == ']' ? '[' : '{';
}

// true if every bracket in s is closed by the right kind, in the right order;
// *where is the index at which the scan stopped
bool balanced(const char *s, size_t *where) {
    char stack[MAXDEPTH];
    int top = -1;
    size_t i;
    for (i = 0; s[i] != '\0'; i++) {
        char c = s[i];
        if (c == '(' || c == '[' || c == '{') {
            if (top == MAXDEPTH - 1)
                break;                    // nested too deeply for this stack
            stack[++top] = c;
        } else if (c == ')' || c == ']' || c == '}') {
            if (top == -1 || stack[top] != opener(c))
                break;                    // nothing open, or the wrong kind
            top--;
        }
    }
    *where = i;
    return s[i] == '\0' && top == -1;     // the end, with nothing left open
}

int main(void) {
    const char *tests[] = {"{()}[]", "([)]", "((a + b) * c) - d", "(()", "())("};
    for (int t = 0; t < 5; t++) {
        size_t where;
        if (balanced(tests[t], &where))
            printf("%-18s balanced\n", tests[t]);
        else if (tests[t][where] == '\0')
            printf("%-18s not balanced: still open at the end\n", tests[t]);
        else
            printf("%-18s not balanced: '%c' at index %zu\n", tests[t], tests[t][where], where);
    }
    return 0;
}
```

</details>

The function stops at the first problem and reports where it stopped; `opener` maps each closer to its partner. The program checks five strings, one for each outcome.

```text output-of="brackets.c"
{()}[]             balanced
([)]               not balanced: ')' at index 2
((a + b) * c) - d  balanced
(()                not balanced: still open at the end
())(               not balanced: ')' at index 2
```

In `([)]` the `)` at index 2 finds `[` on top, a mismatch, although the string holds one of each pair. Counting brackets would accept it; only the order of the stack catches the crossing. In `())(` the second `)` finds the stack empty. In `(()` the scan reaches the end with one `(` still on the stack.

![Two rows of small stacks, one per character read. Top row, a string of a brace pair around a round pair, followed by a square pair: the brace and the round opener are pushed, the round closer pops the round opener, the brace closer pops the brace and leaves the stack empty, then the square opener is pushed and the square closer pops it, so the stack ends empty and the string is balanced. Bottom row, the crossed string round open, square open, round close, square close: both openers are pushed, the round closer finds the square opener on top, which is marked as a mismatch, and the last square closer is never read.](figures/brackets.svg)

*Figure 4. The stack after each character. A closer must find its own opener on top.*

<StruxReplay input="verify/strux/brackets-crossed.json" label="Watch the crossed brackets in Strux" />

Each character is pushed and popped at most once, so the check takes $\Theta(n)$ time for a string of length $n$, and the stack needs $\Theta(n)$ space in the worst case, a string of openers only. With a single kind of bracket the stack would hold only copies of `(`, so its size is all that matters, and a counter can replace it: add 1 at `(`, subtract 1 at `)`, fail if the counter goes negative, and require 0 at the end. With several kinds the counter loses the order, which is why `([)]` needs the stack.

<Quiz id="q5" />

## Reversal, undo and the call stack {#more-uses}

Three more uses show the same idea from different sides: a stack turns an order around, it remembers what to take back, and it records which unfinished work must be resumed first.

### Reversing with a stack {#reverse-with-stack}

Push every item, then pop every item, and the items come out in reverse order, since the last one pushed is the first one popped. Pushing the letters of `STACK` and popping them gives `KCATS`, and `stressed` becomes `desserts`. Both loops make $n$ steps, so reversal takes $\Theta(n)$ time and $\Theta(n)$ extra space.

<details><summary>Full program</summary>

```c title="reverse.c"
#include <stdio.h>
#include <string.h>

#define CAP 64

// Reverses s in place by pushing every character and popping them back.
void reverse(char *s) {
    char stack[CAP];
    int top = -1;
    size_t n = strlen(s);
    if (n > CAP)
        return;                           // too long for this stack: leave s alone
    for (size_t i = 0; i < n; i++)
        stack[++top] = s[i];              // push: the last character ends on top
    for (size_t i = 0; i < n; i++)
        s[i] = stack[top--];              // pop: it comes out first
}

int main(void) {
    char word[] = "STACK";
    char line[] = "stressed";
    reverse(word);
    reverse(line);
    printf("%s\n%s\n", word, line);
    return 0;
}
```

```text output-of="reverse.c"
KCATS
desserts
```

</details>

For an array already in memory, swapping from both ends toward the middle reverses it with $\Theta(1)$ extra space, which is better ([reversal in place](/dsa-arrays#reverse)). The stack earns its place when the items can be visited only once and only forward. A singly linked list can be printed backwards by pushing its values during one walk. Converting 13 to binary by repeated division by 2 produces the remainders 1, 0, 1, 1, lowest bit first, and popping them prints 1101.

### Undo and redo with two stacks {#undo-redo}

An editor keeps two stacks of edits. Every new edit is pushed onto the **undo** stack. Undo pops the newest edit, reverses it in the document and pushes it onto the **redo** stack; redo pops from the redo stack, applies the edit again and pushes it back onto the undo stack. A new edit empties the redo stack, because the undone edits belonged to a version of the document that the new edit has replaced. Each entry must record enough to reverse the edit: what was inserted or deleted, and where.

Here the edits are typed letters. Type `c`, `a`, `t`, undo twice, redo once, and type `s`.

| Step | Text | Undo stack (bottom to top) | Redo stack (bottom to top) |
|---|---|---|---|
| type c, a, t | cat | c a t | empty |
| undo | ca | c a | t |
| undo | c | c | t a |
| redo | ca | c a | t |
| type s | cas | c a s | empty |

The redo replays `a`, the edit undone last, and the new `s` throws away the `t` that could still have been redone.

<details><summary>Full program</summary>

```c title="undo.c"
#include <stdio.h>
#include <string.h>

#define CAP 32

char text[CAP + 1];               // the document
int len = 0;
char undo_st[CAP], redo_st[CAP]; // each entry: a character that was typed
int nundo = 0, nredo = 0;         // number of entries on each stack

void type(char c) {
    if (len == CAP)
        return;
    text[len++] = c;
    undo_st[nundo++] = c;         // remember the edit
    nredo = 0;                    // a new edit makes the redo history invalid
}

void undo(void) {
    if (nundo == 0)
        return;                   // nothing to undo
    char c = undo_st[--nundo];
    len--;                        // reverse the edit: remove the typed character
    redo_st[nredo++] = c;
}

void redo(void) {
    if (nredo == 0)
        return;                   // nothing to redo
    char c = redo_st[--nredo];
    text[len++] = c;              // do the edit again
    undo_st[nundo++] = c;
}

static void show(const char *what) {
    char u[CAP + 3], r[CAP + 3];  // each stack, bottom to top, in brackets
    snprintf(u, sizeof u, "[%.*s]", nundo, undo_st);
    snprintf(r, sizeof r, "[%.*s]", nredo, redo_st);
    text[len] = '\0';
    printf("%-7s text %-4s undo %-6s redo %s\n", what, text, u, r);
}

int main(void) {
    type('c'); show("type c");
    type('a'); show("type a");
    type('t'); show("type t");
    undo();    show("undo");
    undo();    show("undo");
    redo();    show("redo");
    type('s'); show("type s");
    return 0;
}
```

```text output-of="undo.c"
type c  text c    undo [c]    redo []
type a  text ca   undo [ca]   redo []
type t  text cat  undo [cat]  redo []
undo    text ca   undo [ca]   redo [t]
undo    text c    undo [c]    redo [ta]
redo    text ca   undo [ca]   redo [t]
type s  text cas  undo [cas]  redo []
```

</details>

A browser's back and forward buttons follow the same two-stack scheme, with pages in place of edits; the doubly linked lists chapter solves the same problem [with a list and a current pointer](/doubly-linked-lists-one-step-at-a-time#interview). Some editors, Vim among them, keep every undone branch in an undo tree instead of discarding it.

### The call stack {#call-stack}

Every running C program uses a stack without asking for one. Each function call pushes a [stack frame](/how-do-functions-work-in-c#stack-frame) holding the call's parameters, its local variables and the address to return to, and each return pops it. The discipline is LIFO because a function always returns before the function that called it.

A recursive `fact(4)` calls `fact(3)`, which calls `fact(2)`, which calls `fact(1)`. At the deepest point 4 frames of `fact` are on the stack, each with its own `n`. Then they come off in reverse order: `fact(1)` returns 1, and the waiting calls return 2, 6 and finally 24.

<StruxReplay input="verify/strux/call-stack-fact4.json" label="Watch fact(4) on the call stack in Strux" />

The call stack has a fixed size, so a recursion that goes too deep exhausts it and the program crashes with a **stack overflow** ([when the stack runs out](/recursion-in-c#stack-overflow)); the [recursive list reversal](/dsa-linked-lists#reverse-recursive) runs into it on a long list. Any recursion can be rewritten as a loop over an explicit stack of pending work, which lives on the heap and can grow; [depth-first search](/graph-traversal#dfs-iterative) and the [iterative tree traversals](/binary-tree-traversals#iterative-inorder) are written that way.

> [!STRUX] Practice in Strux
> - [Undo and redo](strux:topic/app-undo) has the preset "Undo, redo, new edit", the sequence traced above; predict both stacks before each step.
> - [Matching brackets](strux:topic/app-brackets) has presets for a string left open and one closed too soon; say where each check stops before playing it.

## The monotonic stack: next greater element {#monotonic-stack}

For each element of an array, the **next greater element** is the first element to its right that is larger, or none if no larger element follows. For 3, 1, 4, 1, 5, 9, 2, 6 the answers are 4, 4, 5, 5, 9, none, 6, none. The question comes up in many forms: the next warmer day, the next higher price, the next taller building.

The direct method scans right from every element until it meets a larger one. On an array in decreasing order every scan runs to the end, which makes $n(n-1)/2$ comparisons, so the method takes $\Theta(n^2)$ time in the worst case.

A stack does it in one pass. Scan from left to right and keep on a stack the indices of the elements that are still waiting for their answer. When `a[i]` arrives, every waiting element smaller than `a[i]` has found its answer, which is `a[i]`. These elements are all at the top of the stack, because the waiting values decrease from bottom to top: if a waiting element were smaller than one pushed after it, that later element would already have answered it. So pop while the top's value is smaller than `a[i]`, record `a[i]` as the answer of each popped index, then push `i`. Whatever remains at the end has no greater element. A stack whose values stay sorted in this way is called a **monotonic stack**.

```c id="nge-core"
void next_greater(const int a[], int n, int nxt[]) {
    int stack[MAXN];              // indices still waiting for an answer
    int top = -1;
    for (int i = 0; i < n; i++) {
        while (top >= 0 && a[stack[top]] < a[i]) {
            nxt[stack[top]] = i;  // a[i] answers the index on top
            top--;
            pops++;
        }
        stack[++top] = i;         // i waits for its own answer
        pushes++;
    }
    while (top >= 0)
        nxt[stack[top--]] = n;    // nothing larger came
}
```

<details><summary>Full program</summary>

```c title="nge.c"
#include <stdio.h>

#define MAXN 64

int pushes = 0, pops = 0;

// nxt[i] = index of the first element right of i that is larger than a[i],
// or n if there is none (n is not a valid index, so it cannot be mistaken)
void next_greater(const int a[], int n, int nxt[]) {
    int stack[MAXN];              // indices still waiting for an answer
    int top = -1;
    for (int i = 0; i < n; i++) {
        while (top >= 0 && a[stack[top]] < a[i]) {
            nxt[stack[top]] = i;  // a[i] answers the index on top
            top--;
            pops++;
        }
        stack[++top] = i;         // i waits for its own answer
        pushes++;
    }
    while (top >= 0)
        nxt[stack[top--]] = n;    // nothing larger came
}

int main(void) {
    int a[] = {3, 1, 4, 1, 5, 9, 2, 6};
    int n = 8, nxt[MAXN];
    next_greater(a, n, nxt);
    printf("value  next greater\n");
    for (int i = 0; i < n; i++) {
        if (nxt[i] == n)
            printf("%5d  none\n", a[i]);
        else
            printf("%5d  %d\n", a[i], a[nxt[i]]);
    }
    printf("pushes %d, pops %d\n", pushes, pops);
    return 0;
}
```

</details>

```text output-of="nge.c"
value  next greater
    3  4
    1  4
    4  5
    1  5
    5  9
    9  none
    2  6
    6  none
pushes 8, pops 6
```

<SeeLink src="verify/see/nge.c" label="Step through this in See" />

The stack holds indices instead of values for two reasons. The answer of a popped element must be written at its position, `nxt[stack[top]]`, and only an index says where that is. And many variants want a distance instead of a value: the number of days until a warmer day is `nxt[i] - i`. The answer "none" is stored as the index `n`, which no element has, so it cannot be confused with a real answer.

![Eight columns, one per element of 3, 1, 4, 1, 5, 9, 2, 6, with i = 0 to 7 above them. Under each element, the stack after that element is processed, drawn bottom to top as values: 3; 3, 1; 4; 4, 1; 5; 9; 9, 2; 9, 6. Under the columns, the answers found at that step: at 4, 1→4 and 3→4; at 5, 1→5 and 4→5; at 9, 5→9; at 6, 2→6. The values in each stack decrease from bottom to top.](figures/monotonic.svg)

*Figure 5. The monotonic stack on 3, 1, 4, 1, 5, 9, 2, 6. Each arrival pops the smaller values waiting on top and answers them.*

### Why the monotonic stack is linear {#monotonic-amortized}

One step can pop many items: in Figure 5 the 4 pops two, and in an array that decreases and then ends with its largest value, the last element pops all the others. So a single iteration of the outer loop can cost $\Theta(n)$. The total is still small, because each index is pushed exactly once and popped at most once. Over the whole run the inner loop therefore pops at most $n$ times, and it ends once per outer iteration with a failed test, so the algorithm does at most

$$
n + n + n = 3n
$$

push, pop and failed-test steps, and takes $\Theta(n)$ time. The program confirms the count for its 8 elements: 8 pushes and 6 pops in the loop, and the last 2 indices, those of 9 and 6, are drained at the end. Charging the total work to the items instead of to the loop iterations is the [aggregate method](/dynamic-arrays-and-amortized-analysis#aggregate) of amortized analysis, the same argument that makes the [monotonic deque](/dsa-queues#amortized) linear.

The same loop answers the related questions with small changes. Popping while the top is greater than `a[i]` gives the next smaller element, and scanning from right to left gives the previous greater or smaller element. For a circular array, where the search may wrap round to the start, scan the indices twice and push only during the first pass.

<Quiz id="q6" />

<Quiz id="q7" />

## The min stack {#min-stack}

A **min stack** supports push, pop, peek and `getMin`, which returns the smallest item on the stack, all in $\Theta(1)$ time. A single variable that remembers the minimum is not enough: when the minimum is popped, the new minimum is some item further down, and finding it would take a scan.

The fix is to store, next to each item, the minimum of that item and everything below it. A second array `mins` runs parallel to `items`, with `mins[k]` the smallest of `items[0..k]`. A push stores the smaller of the new item and the previous minimum; a pop needs no extra work, because the minimum of what remains is already stored one slot down.

```c id="minstack-core"
typedef struct {
    int items[CAP];
    int mins[CAP];    // mins[k] = smallest of items[0..k]
    int top;          // -1 when empty
} MinStack;

bool push(MinStack *s, int x) {
    if (s->top == CAP - 1)
        return false;
    s->top++;
    s->items[s->top] = x;
    if (s->top == 0 || x < s->mins[s->top - 1])
        s->mins[s->top] = x;                      // x is the new minimum
    else
        s->mins[s->top] = s->mins[s->top - 1];    // the old minimum stays
    return true;
}

bool get_min(const MinStack *s, int *out) {
    if (s->top == -1)
        return false;
    *out = s->mins[s->top];
    return true;
}
```

<details><summary>Full program</summary>

```c title="minstack.c"
#include <stdbool.h>
#include <stdio.h>

#define CAP 64

typedef struct {
    int items[CAP];
    int mins[CAP];    // mins[k] = smallest of items[0..k]
    int top;          // -1 when empty
} MinStack;

bool push(MinStack *s, int x) {
    if (s->top == CAP - 1)
        return false;
    s->top++;
    s->items[s->top] = x;
    if (s->top == 0 || x < s->mins[s->top - 1])
        s->mins[s->top] = x;                      // x is the new minimum
    else
        s->mins[s->top] = s->mins[s->top - 1];    // the old minimum stays
    return true;
}

bool pop(MinStack *s, int *out) {
    if (s->top == -1)
        return false;
    *out = s->items[s->top--];    // mins[top] goes with it
    return true;
}

bool get_min(const MinStack *s, int *out) {
    if (s->top == -1)
        return false;
    *out = s->mins[s->top];
    return true;
}

int main(void) {
    MinStack s = {.top = -1};
    int ops[] = {10, 20, 5, 5, 0, 0, 0};   // 0 stands for a pop
    for (int i = 0; i < 7; i++) {
        int x = ops[i], m;
        if (x != 0) {
            push(&s, x);
            printf("push %-3d", x);
        } else if (pop(&s, &x)) {
            printf("pop %-4d", x);
        }
        if (get_min(&s, &m))
            printf(" min %d\n", m);
        else
            printf(" empty\n");
    }
    return 0;
}
```

```text output-of="minstack.c"
push 10  min 10
push 20  min 10
push 5   min 5
push 5   min 5
pop 5    min 5
pop 5    min 10
pop 20   min 10
```

</details>

The program pushes 10, 20, 5 and 5 and then pops three times. The minimum is 10, 10, 5 and 5 after the pushes. The first pop removes one 5 and the minimum stays 5, because the other 5 is still there; the second pop removes it and the minimum returns to 10, read straight from `mins` without a scan. Every operation takes $\Theta(1)$ time, and the `mins` array costs $\Theta(n)$ extra space.

A common way to save space keeps a separate, shorter stack of minima: push `x` onto it only when `x` is at most its top, and pop it only when the popped item equals its top. The comparison must be "at most", with equality included. If only strictly smaller items were recorded, a repeated minimum would be recorded once, and popping one copy would remove the minimum while the other copy is still on the stack.

<Quiz id="q8" />

> [!DEEPER] Going deeper
> The min stack can even run with $O(1)$ extra space: one stack and one variable `mn`. When `x` is at least `mn`, push `x` itself. When `x < mn`, push the encoded value $2x - \text{mn}$ and set `mn` to `x`. The encoded value is below the new minimum, since $2x - \text{mn} < x$ exactly when $x < \text{mn}$, so a popped value `y` smaller than `mn` marks an encoded entry. The real item is then `mn` itself, and the previous minimum is $2\,\text{mn} - y$.
>
> Push 5, 3, 7 and 2. The 5 is stored as it is and `mn` becomes 5. The 3 is a new minimum, stored as $2 \cdot 3 - 5 = 1$, and `mn` becomes 3. The 7 is stored as it is. The 2 is stored as $2 \cdot 2 - 3 = 1$, and `mn` becomes 2. Now pop: the 1 on top is below `mn`, so the item is 2 and the old minimum is $2 \cdot 2 - 1 = 3$. The 7 comes off unchanged. The next 1 is below 3, so the item is 3 and the minimum becomes $2 \cdot 3 - 1 = 5$.
>
> The catch is overflow: $2x - \text{mn}$ can leave the range of `int` (with `x` near `INT_MIN`), so the stored values need a wider type such as `long long`, which already costs as much as the second array of minima would. The parallel-array version above is the one to write in an interview, with this trick as the follow-up answer to "can you do it with constant extra space?"

## Interview questions {#interview}

The stack questions that interviews ask most test whether the candidate sees the LIFO structure behind the problem. Two have been solved above: Valid Parentheses (LeetCode 20) is the [bracket check](#balanced-brackets), and Min Stack (LeetCode 155) is the [min stack](#min-stack). Implement Queue using Stacks (LeetCode 232) is worked in the [queues chapter](/introduction-to-queues#interview).

**Backspace String Compare (LeetCode 844).** Two strings are typed into an editor in which `#` deletes the previous character, if any. Decide whether they produce the same text; for example, `ab#c` and `ad#c` do.

> [!SOLUTION] Show solution
>
> 1. Build each result with a stack of characters: push every letter, and at `#` pop if the stack is not empty. Then compare the two stacks.
> 2. For `ab#c` the stack goes a, ab, a, ac, and for `ad#c` it goes a, ad, a, ac. Both end as `ac`, so the answer is true.
> 3. Time and space are $\Theta(n + m)$ for strings of lengths $n$ and $m$. The follow-up asks for $O(1)$ space: scan both strings from the right, keeping a count of pending `#` deletions in each, and compare the characters that survive one pair at a time.

**Next Greater Element I (LeetCode 496).** The queries are the values of a smaller array `nums1`, each of which occurs in `nums2`; for each, return its next greater element in `nums2`. Run the monotonic stack once over `nums2` and store each popped value's answer in a [hash map](/hashing#in-practice) from value to answer, then answer every query with one lookup. The work is linear in the lengths of the two arrays.

**Daily Temperatures (LeetCode 739).** For each day, return how many days pass until a warmer day, or 0 if none comes. For the temperatures 73, 74, 75, 71, 69, 72, 76, 73 the answer is 1, 1, 4, 2, 1, 1, 0, 0.

> [!SOLUTION] Show solution
>
> 1. This is the next greater element with a distance as the answer. Run `next_greater` and return `nxt[i] - i`, or 0 when `nxt[i]` is `n`.
> 2. Take the 75 on day 2. The days after it are colder until day 6, which has 76, so its answer is $6 - 2 = 4$. The 71 on day 3 waits until the 72 on day 5, which gives $5 - 3 = 2$. The 76 and the last 73 never see a warmer day, so they get 0.
> 3. Each day is pushed once and popped at most once, so the time is $\Theta(n)$, and the stack takes $\Theta(n)$ space in the worst case, a run of falling temperatures.

**Decode String (LeetCode 394).** A string such as `3[a2[c]]` means: repeat the part in brackets 3 times, where the part itself contains `c` repeated 2 times. Decode it.

> [!SOLUTION] Show solution
>
> 1. Keep two stacks, one of repeat counts and one of partial strings, and a current string `cur` and current number `k`. A digit extends `k` (numbers can have several digits). At `[`, push `k` and `cur`, then reset both. A letter is appended to `cur`. At `]`, pop a count and a string, and set `cur` to the popped string followed by `cur` repeated that many times.
> 2. For `3[a2[c]]`: at the first `[` the stacks receive 3 and the empty string. The `a` makes `cur` equal to `a`. At the second `[` they receive 2 and `a`, and the `c` makes `cur` equal to `c`. The first `]` gives $\texttt{a} + \texttt{cc} = \texttt{acc}$. The second `]` gives the empty string followed by `acc` three times, `accaccacc`.
> 3. Each bracket pair is pushed and popped once. Every `]` builds a new string from the saved prefix and the repeated part, so it copies everything built so far at that level. The time is at least the length of the decoded output and can be far more: in `1[1[1[abc]]]` the `abc` is copied once per level, and in a string of n copies of `1[a]` each `]` copies the whole prefix again, about n squared over 2 characters in all.

> [!DEEPER] Going deeper
> **Largest Rectangle in Histogram (LeetCode 84)** is the hardest classic monotonic-stack problem. Bars of width 1 have heights such as 2, 1, 5, 6, 2, 3, and the task is the largest rectangle that fits under them; here it is 10, two bars wide at height 5. Keep a stack of indices whose heights increase from bottom to top. When a bar lower than the top arrives, the top bar can extend no further right, and it can extend left exactly to the index now below it on the stack, so pop it and compute its rectangle as its height times the width between those two limits. Appending a bar of height 0 at the end empties the stack. Each index is pushed and popped once, so the time is $\Theta(n)$, against $\Theta(n^2)$ for trying every pair of ends.

The [next chapter](/infix-prefix-postfix-expressions) puts two stacks to work on arithmetic: an [operator stack](/infix-prefix-postfix-expressions#infix-to-postfix) turns `a + b * c` into postfix, and a [value stack](/infix-prefix-postfix-expressions#postfix-evaluation) evaluates the postfix form without any brackets.
