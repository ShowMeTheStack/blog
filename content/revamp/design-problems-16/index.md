---
title: "Design, Round 2, 16: Stack with Maximum Removal"
slug: "design-problems-16"
date: "2026-12-24"
updated: "2026-12-24"
description: "A stack that can also report and remove its largest value, built in logarithmic time. Two views of the same ids, a stack and a max heap, delete lazily: a removal only marks an id, and each view discards marked ids when it next reaches them."
tags: [data-structures, algorithms, interview-problems, design, c]
series: "Data Structures and Algorithms"
series_order: 255
teaches: [lc716-max-stack]
mentions: [deletion-with-tombstones]
prerequisites: [open-addressing, design-problems-15]
merged_from: []
---

Design problems ask for a small data structure whose operations are all fast at once. One plain structure is rarely enough, so the usual method is to pick two, give each the operation it handles best, and keep them consistent with one invariant. The [previous chapter](/design-problems-15) did this for a stack that pops its most frequent value. This chapter takes the same stack and adds an operation that reaches into the middle: remove the largest value, wherever it sits.

The tools are the array [stack](/introduction-to-stacks#array-stack), which pushes and pops at its end, and the [binary max heap](/heaps-priority-queues-and-heapsort#binary-heap), which keeps the largest value at the root and repairs itself by [sifting up](/heaps-priority-queues-and-heapsort#sift-up) and [sifting down](/heaps-priority-queues-and-heapsort#sift-down). The new idea is lazy deletion, the same trick that open addressing uses for its [tombstones](/open-addressing#deletion): a removal only leaves a mark, and the mark is honoured later. There is one problem, a single hard one.

## A stack that can also remove its largest value {#lc716}

Practise it on LeetCode: 716. Max Stack.

Build a stack of integers with five operations.

- `push(v)` puts `v` on top.
- `pop()` removes and returns the top value.
- `top()` returns the top value without removing it.
- `peekmax()` returns the largest value anywhere in the stack without removing it.
- `popmax()` removes and returns the largest value. If that value occurs several times, the copy nearest the top is the one removed.

The last three calls are made only on a non-empty stack. A stack gets at most 20 000 operations in all, so the structure should take $O(\log n)$ time per operation, amortized where it says so below.

Take the pushes 5, 1, 5, 9, 2, so that the stack reads 5 1 5 9 2 from the bottom to the top. Then the program calls `top`, `popmax`, `peekmax`, `pop`, `top`, `popmax`, `top`, `peekmax`, `popmax`, `top` and `pop`. By hand: `top` gives 2. `popmax` takes the 9 from inside the stack, which leaves 5 1 5 2. `peekmax` gives 5. `pop` returns 2 and leaves 5 1 5. `top` gives 5. The next `popmax` removes the 5 nearest the top, the third value pushed, and leaves 5 1. `top` gives 1, `peekmax` gives 5 because the first 5 is still there, and the next `popmax` removes it and leaves 1. A last `top` and `pop` both return 1.

### Brute force {#lc716-brute}

The brute force keeps one array. `push`, `pop` and `top` are the usual constant-time array operations. `peekmax` scans all the values for the largest, and `popmax` does the same scan, then shifts every value above the removed one down by one place so that the array stays closed. The scan uses `>=`, so on a tie it keeps the later index, which is the copy nearest the top.

Each `peekmax` or `popmax` costs $O(n)$ for a stack of $n$ values. With 10 000 values and 10 000 calls that is about 100 000 000 steps, which still runs within a time limit on a judge. An interviewer will ask for $O(\log n)$ anyway, and that is the real problem.

A well-known first answer is to move every value above the maximum into a second stack, remove the maximum, and move the values back. It is the same $O(n)$ work in a different form.

<details><summary>Brute force program</summary>

```c title="max_stack_brute.c"
/* Brute force for the max stack: one plain array. push, pop and top are the usual O(1);
   peekmax scans every value (O(n)); popmax scans for the largest value nearest the top and
   shifts everything above it down one place (O(n)). */
#include <stdio.h>

#define CAP 100

typedef struct {
    int a[CAP];
    int n;
} BStack;

void bs_init(BStack *s) { s->n = 0; }

void bs_push(BStack *s, int v) { s->a[s->n++] = v; }

/* pop, top, peekmax, popmax: the stack must not be empty */
int bs_pop(BStack *s) { return s->a[--s->n]; }

int bs_top(const BStack *s) { return s->a[s->n - 1]; }

static int where_max(const BStack *s)
{
    int i, best = 0;
    for (i = 1; i < s->n; i++)
        if (s->a[i] >= s->a[best])   /* >= : the copy nearest the top */
            best = i;
    return best;
}

int bs_peekmax(const BStack *s) { return s->a[where_max(s)]; }

int bs_popmax(BStack *s)
{
    int i = where_max(s), v = s->a[i];
    for (; i + 1 < s->n; i++)
        s->a[i] = s->a[i + 1];
    s->n--;
    return v;
}

int main(void)
{
    BStack s;
    bs_init(&s);
    bs_push(&s, 5);
    bs_push(&s, 1);
    bs_push(&s, 5);
    bs_push(&s, 9);
    bs_push(&s, 2);
    printf("top -> %d\n", bs_top(&s));
    printf("popmax -> %d\n", bs_popmax(&s));
    printf("peekmax -> %d\n", bs_peekmax(&s));
    printf("pop -> %d\n", bs_pop(&s));
    printf("top -> %d\n", bs_top(&s));
    printf("popmax -> %d\n", bs_popmax(&s));
    printf("top -> %d\n", bs_top(&s));
    printf("peekmax -> %d\n", bs_peekmax(&s));
    printf("popmax -> %d\n", bs_popmax(&s));
    printf("top -> %d\n", bs_top(&s));
    printf("pop -> %d\n", bs_pop(&s));
    return 0;
}
```

```text output-of="max_stack_brute.c"
top -> 2
popmax -> 9
peekmax -> 5
pop -> 2
top -> 5
popmax -> 5
top -> 1
peekmax -> 5
popmax -> 5
top -> 1
pop -> 1
```

</details>

### The key observation {#lc716-idea}

The [min stack](/introduction-to-stacks#min-stack) kept a parallel array holding, for each cell, the minimum from the bottom up to that cell. That works because `pop` only ever removes the top, so the cells below never change. Here `popmax` removes from the middle. In the stack 5 1 5 9 2 the parallel maximums are 5 5 5 9 9, and after removing the 9 every cell above it has to be recomputed. Repairing the array costs $O(n)$, so a parallel array cannot give $O(\log n)$.

What does give $O(\log n)$ is a max heap. A heap answers `peekmax` at its root and removes the root in $O(\log n)$. Its weakness is the opposite one: it cannot remove an arbitrary value cheaply, and `pop` removes a value that may sit anywhere in the heap. A plain stack has the mirror-image weakness, since `popmax` removes a value from the middle of it. Neither view alone can handle both kinds of removal.

The observation to say aloud has four parts.

1. Give every pushed value an id, numbered 0, 1, 2 and so on in push order. The value of an id never changes.
2. Keep two views of the same ids: a plain stack of ids for `push`, `pop` and `top`, and a max heap of ids for `peekmax` and `popmax`.
3. Order the heap by the pair (value, id). Among equal values the larger id, the newer push, wins, and that is exactly the rule that the copy nearest the top is removed first.
4. Do not delete from the view that is not at hand. A removal only marks the id as gone. Each view drops gone ids from its own top when it next looks there.

Each id enters each view once and leaves each view at most once, so the dropping done over all operations together is bounded by the number of pushes. This is lazy deletion.

The invariant is short. The ids on the stack that are not marked gone, read from the bottom to the top, are exactly the stack the caller sees. The heap holds every live id, possibly together with some gone ones, in heap order.

<Quiz id="q1" />

### The solution in C {#lc716-code}

The structure holds `val[id]` (the value pushed as that id), `gone[id]` (1 once removed), the id stack `st` with its size `sn`, the heap `heap` with its size `hn`, and the number of ids used so far, `n`. The `beats` function implements the heap order, and `sift_up` and `sift_down` are the usual heap repairs written with it, as in the [heap chapter](/heaps-priority-queues-and-heapsort#sift-down). The other helpers and `ms_top`, `ms_init` and `ms_free` are in the Full program box below. The functions that carry the idea are shown here: `ms_push`, the two cleaners that discard gone ids, and the three operations that mark ids.

```c id="lc716-core"
void ms_push(MaxStack *s, int v)
{
    int id = s->n++;
    if (id == s->cap) exit(1);
    s->val[id] = v;
    s->gone[id] = 0;
    s->st[s->sn++] = id;
    s->heap[s->hn++] = id;
    sift_up(s, s->hn - 1);
}
```

A new value takes the next id, goes on top of the id stack and into the heap at the last slot, and then sifts up to its place. Its `gone` flag starts at 0.

```c id="lc716-core2"
/* drop removed ids from the top of each view */
static void clean_stack(MaxStack *s)
{
    while (s->sn > 0 && s->gone[s->st[s->sn - 1]])
        s->sn--;
}

static void clean_heap(MaxStack *s)
{
    while (s->hn > 0 && s->gone[s->heap[0]]) {
        s->heap[0] = s->heap[--s->hn];
        sift_down(s, 0);
    }
}
```

`clean_stack` pops gone ids off the top of the id stack. `clean_heap` does the same at the heap root: while the root is gone, it moves the last entry to the root and sifts it down, which is the ordinary heap removal. Both stop at the first live id, so they never look below it. A gone id that sits deeper in a view stays there until the ids above it are removed and it reaches the top.

```c id="lc716-core3"
int ms_pop(MaxStack *s)
{
    int id;
    clean_stack(s);
    id = s->st[--s->sn];
    s->gone[id] = 1;             /* the heap learns later */
    return s->val[id];
}

int ms_peekmax(MaxStack *s)
{
    clean_heap(s);
    return s->val[s->heap[0]];
}

int ms_popmax(MaxStack *s)
{
    int id;
    clean_heap(s);
    id = s->heap[0];
    s->gone[id] = 1;             /* the stack learns later */
    s->heap[0] = s->heap[--s->hn];
    sift_down(s, 0);
    return s->val[id];
}
```

Each operation first cleans the view it is about to read, so that the top of that view is a live id. `ms_pop` cleans the stack, takes the top id, marks it gone and returns its value. The heap is not touched, so it still holds that id until the id reaches the root. `ms_popmax` cleans the heap, takes the root id, marks it gone and removes the root with the usual extraction, a move of the last entry to the root and a sift down. The id stack is not touched. `ms_peekmax` cleans the heap and reads the root. `ms_top` in the full program cleans the stack and reads its top.

<Quiz id="q2" />

<details><summary>Full program</summary>

```c title="max_stack.c"
/* A stack with push, pop, top, peekmax and popmax, where popmax removes the
   largest value (the one nearest the top if it repeats). Every pushed value
   gets an id. Two views share the ids: a plain stack of ids and a max heap
   of ids ordered by (value, id). A removal only marks the id gone; each view
   drops gone ids from its top when it next looks there (lazy deletion).
   push, popmax: O(log n); pop, top, peekmax: O(log n) amortized. */
#include <stdio.h>
#include <stdlib.h>

typedef struct {
    int *val;        /* val[id]: the value pushed as id */
    int *gone;       /* gone[id]: 1 once removed */
    int *st, sn;     /* ids bottom to top */
    int *heap, hn;   /* max heap of ids */
    int n, cap;      /* ids used, pushes allowed */
} MaxStack;

void ms_init(MaxStack *s, int cap)
{
    s->val = (int *)malloc(cap * sizeof(int));
    s->gone = (int *)malloc(cap * sizeof(int));
    s->st = (int *)malloc(cap * sizeof(int));
    s->heap = (int *)malloc(cap * sizeof(int));
    if (s->val == NULL || s->gone == NULL ||
        s->st == NULL || s->heap == NULL)
        exit(1);
    s->sn = s->hn = s->n = 0;
    s->cap = cap;
}

/* id a beats id b: larger value, or equal and newer */
static int beats(const MaxStack *s, int a, int b)
{
    return s->val[a] > s->val[b] ||
           (s->val[a] == s->val[b] && a > b);
}

static void sift_up(MaxStack *s, int i)
{
    int *h = s->heap, t;
    while (i > 0 && beats(s, h[i], h[(i - 1) / 2])) {
        t = h[i];
        h[i] = h[(i - 1) / 2];
        h[(i - 1) / 2] = t;
        i = (i - 1) / 2;
    }
}

static void sift_down(MaxStack *s, int i)
{
    int *h = s->heap, c, t;
    while (2 * i + 1 < s->hn) {
        c = 2 * i + 1;           /* the bigger child */
        if (c + 1 < s->hn && beats(s, h[c + 1], h[c]))
            c++;
        if (!beats(s, h[c], h[i]))
            break;
        t = h[i];
        h[i] = h[c];
        h[c] = t;
        i = c;
    }
}

/* drop removed ids from the top of each view */
static void clean_stack(MaxStack *s)
{
    while (s->sn > 0 && s->gone[s->st[s->sn - 1]])
        s->sn--;
}

static void clean_heap(MaxStack *s)
{
    while (s->hn > 0 && s->gone[s->heap[0]]) {
        s->heap[0] = s->heap[--s->hn];
        sift_down(s, 0);
    }
}

void ms_push(MaxStack *s, int v)
{
    int id = s->n++;
    if (id == s->cap) exit(1);
    s->val[id] = v;
    s->gone[id] = 0;
    s->st[s->sn++] = id;
    s->heap[s->hn++] = id;
    sift_up(s, s->hn - 1);
}

/* pop, top, peekmax, popmax: the stack must not be empty */
int ms_top(MaxStack *s)
{
    clean_stack(s);
    return s->val[s->st[s->sn - 1]];
}

int ms_pop(MaxStack *s)
{
    int id;
    clean_stack(s);
    id = s->st[--s->sn];
    s->gone[id] = 1;             /* the heap learns later */
    return s->val[id];
}

int ms_peekmax(MaxStack *s)
{
    clean_heap(s);
    return s->val[s->heap[0]];
}

int ms_popmax(MaxStack *s)
{
    int id;
    clean_heap(s);
    id = s->heap[0];
    s->gone[id] = 1;             /* the stack learns later */
    s->heap[0] = s->heap[--s->hn];
    sift_down(s, 0);
    return s->val[id];
}

void ms_free(MaxStack *s)
{
    free(s->val);
    free(s->gone);
    free(s->st);
    free(s->heap);
    s->val = s->gone = s->st = s->heap = NULL;
    s->sn = s->hn = s->n = s->cap = 0;
}

int main(void)
{
    MaxStack s;
    ms_init(&s, 8);
    ms_push(&s, 5);
    ms_push(&s, 1);
    ms_push(&s, 5);
    ms_push(&s, 9);
    ms_push(&s, 2);
    printf("top -> %d\n", ms_top(&s));
    printf("popmax -> %d\n", ms_popmax(&s));
    printf("peekmax -> %d\n", ms_peekmax(&s));
    printf("pop -> %d\n", ms_pop(&s));
    printf("top -> %d\n", ms_top(&s));
    printf("popmax -> %d\n", ms_popmax(&s));
    printf("top -> %d\n", ms_top(&s));
    printf("peekmax -> %d\n", ms_peekmax(&s));
    printf("popmax -> %d\n", ms_popmax(&s));
    printf("top -> %d\n", ms_top(&s));
    printf("pop -> %d\n", ms_pop(&s));
    ms_free(&s);
    return 0;
}
```

</details>

```text id="lc716-out" output-of="max_stack.c"
top -> 2
popmax -> 9
peekmax -> 5
pop -> 2
top -> 5
popmax -> 5
top -> 1
peekmax -> 5
popmax -> 5
top -> 1
pop -> 1
```

<SeeLink src="verify/see/max_stack.c" output="lc716-out" label="Step through this in See" />

### Trace on our example {#lc716-trace}

After the five pushes the values 5, 1, 5, 9 and 2 have the ids 0, 1, 2, 3 and 4. The id stack reads 0 1 2 3 4 from the bottom, and the heap, as an array, reads 3 2 0 1 4: the 9 at the root, with the newer 5 beneath it. Nothing is gone yet. The run below prints the same state after every call, and a star marks a gone id.

1. `top` finds no gone id on the stack and returns the value of id 4, which is 2.
2. `popmax` finds id 3 at the root, so it returns 9, marks id 3 gone and extracts it. The heap now reads 2 4 0 1. Id 3 is still on the id stack, buried under id 4, and nobody has looked at it.
3. `peekmax` finds id 2 at the root and returns 5.
4. `pop` takes id 4 from the top of the stack, marks it gone and returns 2. The heap still contains id 4, in its second slot.
5. `top` meets the gone id 3 on top of the stack and drops it. This is the point where the mark made in step 2 is honoured. The top is now id 2, so the answer is 5.
6. `popmax` finds id 2 at the root. It beats id 0 because it holds the same value and is newer. It returns 5, marks id 2 gone and leaves the heap reading 0 4 1, with the gone id 4 still inside.
7. `top` drops the gone id 2 and returns the value of id 1, which is 1.
8. `peekmax` finds id 0 at the root and returns 5.
9. `popmax` returns 5 from id 0 and marks it gone. The heap now reads 4 1, so a gone id is at its root, and the id stack reads 0 1 with id 0 gone at the bottom.
10. `top` returns the value of id 1, which is 1. Id 0 lies below it and is never examined.
11. `pop` returns 1 and marks id 1 gone. Every id is now gone and the live stack is empty.

Both views still hold some gone ids at the end. They would be dropped the next time `peekmax`, `popmax` or `top` reached them.

<details><summary>Trace of the run</summary>

```text id="lc716-trace" output-of="max_stack_trace.c"
init cap=8
  ids:
  st (bottom to top):   heap:
  live stack:
push(5): id 0, onto the id stack and into the heap (sift up)
  ids: 0=5
  st (bottom to top): 0   heap: 0
  live stack: 5
push(1): id 1, onto the id stack and into the heap (sift up)
  ids: 0=5 1=1
  st (bottom to top): 0 1   heap: 0 1
  live stack: 5 1
push(5): id 2, onto the id stack and into the heap (sift up)
  ids: 0=5 1=1 2=5
  st (bottom to top): 0 1 2   heap: 2 1 0
  live stack: 5 1 5
push(9): id 3, onto the id stack and into the heap (sift up)
  ids: 0=5 1=1 2=5 3=9
  st (bottom to top): 0 1 2 3   heap: 3 2 0 1
  live stack: 5 1 5 9
push(2): id 4, onto the id stack and into the heap (sift up)
  ids: 0=5 1=1 2=5 3=9 4=2
  st (bottom to top): 0 1 2 3 4   heap: 3 2 0 1 4
  live stack: 5 1 5 9 2
top(): drops 0 gone id(s) from the id stack, top id 4
top() -> 2
  ids: 0=5 1=1 2=5 3=9 4=2
  st (bottom to top): 0 1 2 3 4   heap: 3 2 0 1 4
  live stack: 5 1 5 9 2
popmax(): drops 0 gone id(s) from the heap root, root id 3 (value 9), mark it gone
popmax() -> 9
  ids: 0=5 1=1 2=5 3=9* 4=2
  st (bottom to top): 0 1 2 3* 4   heap: 2 4 0 1
  live stack: 5 1 5 2
peekmax(): drops 0 gone id(s) from the heap root, root id 2
peekmax() -> 5
  ids: 0=5 1=1 2=5 3=9* 4=2
  st (bottom to top): 0 1 2 3* 4   heap: 2 4 0 1
  live stack: 5 1 5 2
pop(): drops 0 gone id(s) from the id stack, then pops id 4 and marks it gone
pop() -> 2
  ids: 0=5 1=1 2=5 3=9* 4=2*
  st (bottom to top): 0 1 2 3*   heap: 2 4* 0 1
  live stack: 5 1 5
top(): drops 1 gone id(s) from the id stack, top id 2
top() -> 5
  ids: 0=5 1=1 2=5 3=9* 4=2*
  st (bottom to top): 0 1 2   heap: 2 4* 0 1
  live stack: 5 1 5
popmax(): drops 0 gone id(s) from the heap root, root id 2 (value 5, the newer 5), mark it gone
popmax() -> 5
  ids: 0=5 1=1 2=5* 3=9* 4=2*
  st (bottom to top): 0 1 2*   heap: 0 4* 1
  live stack: 5 1
top(): drops 1 gone id(s) from the id stack, top id 1
top() -> 1
  ids: 0=5 1=1 2=5* 3=9* 4=2*
  st (bottom to top): 0 1   heap: 0 4* 1
  live stack: 5 1
peekmax(): drops 0 gone id(s) from the heap root, root id 0
peekmax() -> 5
  ids: 0=5 1=1 2=5* 3=9* 4=2*
  st (bottom to top): 0 1   heap: 0 4* 1
  live stack: 5 1
popmax(): drops 0 gone id(s) from the heap root, root id 0 (value 5), mark it gone
popmax() -> 5
  ids: 0=5* 1=1 2=5* 3=9* 4=2*
  st (bottom to top): 0* 1   heap: 4* 1
  live stack: 1
top(): drops 0 gone id(s) from the id stack, top id 1
top() -> 1
  ids: 0=5* 1=1 2=5* 3=9* 4=2*
  st (bottom to top): 0* 1   heap: 4* 1
  live stack: 1
pop(): drops 0 gone id(s) from the id stack, then pops id 1 and marks it gone
pop() -> 1
  ids: 0=5* 1=1* 2=5* 3=9* 4=2*
  st (bottom to top): 0*   heap: 4* 1*
  live stack:
```

</details>

<Quiz id="q3" />

### Cost and edge cases {#lc716-cost}

**Time.** `push` appends to the id stack and to the heap and sifts up, which is $O(\log n)$ in a heap of at most $n$ entries. `popmax` removes the root with a sift down, also $O(\log n)$, plus the cleaning. A cleaning step removes one gone id from the top of a view: $O(1)$ for the stack and $O(\log n)$ for the heap, where the replacement entry sifts down. A single call can clean many ids, so the bound is shared over all calls. An id is pushed into each view once and can be dropped from each view at most once. Charge each drop to the push that created the id. Then a push pays for one extra drop from the stack and one from the heap, which adds $O(\log n)$ to its cost. Over $m$ operations the cleaning costs $O(m \log m)$ altogether, which is $O(\log m)$ for each operation on average. `pop`, `top` and `peekmax` are therefore $O(\log n)$ amortized, and `push` and `popmax` are $O(\log n)$ as well.

**Space.** The four arrays each have one entry per push allowed, so the space is $O(n)$ for $n$ pushes. Ids are never reused, so the arrays do not shrink when values are removed. The capacity given to `ms_init` limits the total number of pushes over the whole run, which can be far more than the number of values alive at one time. A structure that must run for ever would rebuild both views from the live ids whenever the gone ids outnumber the live ones.

**Edge cases.**

- Equal values: the heap compares ids when values tie, so the newer copy is removed first. If the tie rule is reversed, the first `popmax` of a 5 in our example removes the older 5 and the later `top` returns 5 where the answer is 1.
- All values equal: `popmax` then behaves exactly like `pop`, and the heap order is the push order.
- Negative values and zero need no special case, because the heap only compares values.
- Marks go on ids and not on values. Marking a value would remove every copy of it at once.

> [!NOTE] Interview corner
> **Say aloud.** "The min stack trick needs a removal only at the top, and `popmax` removes from the middle, so I need a heap for the maximum. A heap cannot delete an arbitrary item and a stack cannot either, so I give each value an id, keep the same ids in both views, and let a removal be a mark. Each view cleans marked ids from its top before it reads. Every id is dropped from each view at most once, so the cost is $O(\log n)$ amortized." Mention the brute force first and its $O(n)$ cost, then improve it.
>
> **Usual follow-ups.** Why does the heap compare ids as well as values? Which call can be slow, and why is that acceptable? What is the space, and how would you stop it growing? Could `peekmax` be $O(1)$? (It would need the heap root to be live at all times, which brings back the deletion problem.) What changes if `popmax` removed the copy nearest the bottom instead? (Only the comparison in `beats` changes.)
>
> **Classic mistakes.** Reading the top of a view without cleaning it first. Cleaning with `if` instead of `while`, which leaves a second gone id on top. Marking by value, so duplicates vanish together. Letting a gone heap entry stay at the root after `popmax` and reading it later. Using the stack position as the id, which changes when entries are dropped.

<Quiz id="q4" />

## Lazy deletion beyond this problem {#lazy}

Whenever two structures must stay in step and one of them cannot delete from the middle, lazy deletion offers a way out. Give every item an identity, let a removal write a mark on that identity, and let each structure discard marked items when they reach a place it examines anyway. The same pattern appears with tombstones in a hash table and with stale entries in a priority queue used for shortest paths. The price is memory that holds some dead entries until they are cleaned, and the gain is that no operation ever searches the inside of a structure.

For practice, rerun the example by hand with the pushes 4, 8, 8, 3 and the calls `popmax`, `top`, `popmax`, `top`, writing the id stack and the heap after each call. The answers are 8, 3, 8 and 3.

<Quiz id="q5" />
