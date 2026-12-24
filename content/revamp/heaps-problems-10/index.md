---
title: "Heaps, Round 2, 10: Picking Projects for Capital"
slug: "heaps-problems-10"
date: "2026-12-24"
updated: "2026-12-24"
description: "Finish at most k projects, each needing some capital to start and adding a profit when done, to end with the largest capital. Sorting by required capital and keeping the affordable profits in a max-heap solves it in O((n + k) log n)."
tags: [data-structures, algorithms, interview-problems, heaps, c]
series: "Data Structures and Algorithms"
series_order: 277
teaches: [lc502-ipo]
mentions: [binary-heap, shape-property, heap-order-property, array-index-math]
prerequisites: [heaps-priority-queues-and-heapsort, heaps-problems-9]
merged_from: []
---

A [max-heap](/heaps-priority-queues-and-heapsort#binary-heap) answers the question "which is the best of the choices I have right now?" in constant time, and it pays $O(\log n)$ to take that best choice out ([sift down](/heaps-priority-queues-and-heapsort#sift-down)) or to add a new choice ([sift up](/heaps-priority-queues-and-heapsort#sift-up)). The previous chapter, [Smallest Range Covering All Lists](/heaps-problems-9), kept the front values of several sorted lists in a min-heap. This chapter has one problem, and it uses a max-heap for a different purpose: the set of available choices grows as time passes, and at each step we want the best one.

## Growing capital with affordable projects {#lc502}

Practise it on LeetCode: 502. IPO.

You start with capital $w$. There are $n$ projects, and each one is a pair (cap, gain). Project $i$ can be started only when your capital is at least $cap_i$. Starting it costs nothing, because the capital is only a threshold, and when it is finished it adds $gain_i$ to your capital. Gains are never negative. You may finish at most $k$ projects, one after another, each at most once. What is the largest capital you can end with?

Take seven projects, written as (cap, gain): (4,6) (1,3) (7,9) (2,2) (30,50) (5,4) (3,1). We start with capital 2 and may finish at most 3 projects. The program below prints 20. One plan that reaches it is: finish (1,3) to reach capital 5, then (4,6) to reach 11, then (7,9) to reach 20. The project (30,50) is never affordable, because the capital never gets near 30.

Pause on the first move. With capital 2 only (1,3) and (2,2) can be started. Taking (1,3) gives capital 5, which makes (3,1), (4,6) and (5,4) available. Taking (2,2) gives capital 4, which makes (3,1) and (4,6) available but not yet (5,4). The larger gain is the better first move here, and the key observation explains why this is always so.

### Brute force {#lc502-brute}

The direct method tries every order of at most $k$ distinct projects. A recursion takes the current capital, tries each unused project whose cap is at most that capital, adds its gain, and recurses with one project fewer to finish. The best final capital over all branches is the answer. In the worst case every project is affordable at every step, so the recursion has $n (n-1) \cdots (n-k+1)$ leaves. For $n = k = 10$ that is $10! = 3628800$ orders, and for $n = k = 20$ it is about $2.4 \times 10^{18}$, which no computer finishes. The program in the box prints the same 20 on our example.

<details><summary>Brute force program</summary>

```c title="best_capital_brute.c"
#include <stdio.h>

/* Brute force: try every order of at most k
   affordable projects (a project at most once)
   and keep the largest final capital. cap[i] is
   what project i needs, gain[i] its profit. */
int brute(const int cap[], const int gain[], int n,
          int k, int w, int used[])
{
    int best = w, i, r;
    if (k == 0)
        return w;
    for (i = 0; i < n; i++) {
        if (used[i] || cap[i] > w)
            continue;
        used[i] = 1;
        r = brute(cap, gain, n, k - 1,
                  w + gain[i], used);
        if (r > best)
            best = r;
        used[i] = 0;
    }
    return best;
}

int best_capital_brute(const int cap[],
                       const int gain[],
                       int n, int k, int w)
{
    int used[64], i;
    for (i = 0; i < n; i++)
        used[i] = 0;
    return brute(cap, gain, n, k, w, used);
}

int main(void)
{
    int cap[7] = {4, 1, 7, 2, 30, 5, 3};
    int gain[7] = {6, 3, 9, 2, 50, 4, 1};
    printf("start 2, at most 3 projects: final %d\n",
           best_capital_brute(cap, gain, 7, 3, 2));
    return 0;
}
```

```text output-of="best_capital_brute.c"
start 2, at most 3 projects: final 20
```

</details>

### The key observation {#lc502-idea}

Gains are not negative, so the capital never goes down. A project that is affordable now stays affordable for the rest of the run, which means the set of affordable projects only grows. Among the affordable projects the best move is the one with the largest gain, and an exchange argument shows it.

Let $g$ be the largest affordable gain and take any optimal plan. If its first project is some $x$, replace $x$ by $g$. The capital after the first step is now at least as large as before, so every later project of the plan is still affordable, in the same order. If $g$ also appeared later in the plan, delete that second copy; the plan then has one project fewer and its capital is the same or better, because gains are not negative. The changed plan is still optimal and begins with $g$. Repeating the argument for the second step, the third step and so on shows that taking the largest affordable gain at each step reaches an optimal capital.

To find that gain quickly without scanning all projects at each step, sort the projects once by the capital they need and keep a pointer $i$ into the sorted order. Everything before $i$ has been pushed into a max-heap of gains. Before each pick, the pointer moves forward while the next project is affordable, pushing its gain. The root of the heap is then the best affordable gain, and we pop it and add it to the capital. If the heap is empty, nothing is affordable and the capital can never grow again, so we stop.

<Quiz id="q1" />

### The solution in C {#lc502-code}

The program has a struct with the two numbers of a project, a comparator for `qsort`, and a max-heap of ints with `push` and `pop`. These two are the sift up and sift down from the heap chapter and are shown in the Full program box. The function that carries the idea is `best_capital`.

`qsort` orders the projects by `cap`, and the comparator returns `(a->cap > b->cap) - (a->cap < b->cap)` instead of a subtraction, so that very large or negative values cannot overflow. This also means that `best_capital` reorders the caller's array; a caller who needs the original order sorts an array of indices instead. The heap count `hn` is reset to 0. The loop runs at most `k` times, once per project finished. The inner `while` pushes the gain of every project whose `cap` is at most `w`, and since `i` only moves forward, each project is pushed at most once during the whole run. If the heap is empty the loop stops early. Otherwise `pop` returns the largest gain and `w += pop()` finishes that project.

```c id="lc502-core"
/* The largest capital reachable with at most k
   projects, starting with capital w. Sorts p by
   cap; i walks the sorted projects once. */
int best_capital(struct proj p[], int n,
                 int k, int w)
{
    int i = 0, done;
    qsort(p, (size_t)n, sizeof p[0], by_cap);
    hn = 0;
    for (done = 0; done < k; done++) {
        while (i < n && p[i].cap <= w)
            push(p[i++].gain);
        if (hn == 0)
            break;
        w += pop();
    }
    return w;
}
```

<details><summary>Full program</summary>

```c title="best_capital.c"
#include <stdio.h>
#include <stdlib.h>

#define MAXP 64      /* at most MAXP projects */

struct proj {
    int cap;         /* capital needed to start it */
    int gain;        /* profit it adds when done */
};

static int by_cap(const void *x, const void *y)
{
    const struct proj *a = x;
    const struct proj *b = y;
    return (a->cap > b->cap) - (a->cap < b->cap);
}

/* a max-heap of the profits we can afford now */
static int h[MAXP];
static int hn;

void push(int x)
{
    int i = hn++, p, t;
    h[i] = x;
    while (i > 0) {
        p = (i - 1) / 2;
        if (h[p] >= h[i])
            break;
        t = h[p];
        h[p] = h[i];
        h[i] = t;
        i = p;
    }
}

int pop(void)
{
    int top = h[0], i = 0, c, t;
    h[0] = h[--hn];
    for (;;) {
        c = 2 * i + 1;
        if (c >= hn)
            break;
        if (c + 1 < hn && h[c + 1] > h[c])
            c++;
        if (h[i] >= h[c])
            break;
        t = h[i];
        h[i] = h[c];
        h[c] = t;
        i = c;
    }
    return top;
}

/* The largest capital reachable with at most k
   projects, starting with capital w. Sorts p by
   cap; i walks the sorted projects once. */
int best_capital(struct proj p[], int n,
                 int k, int w)
{
    int i = 0, done;
    qsort(p, (size_t)n, sizeof p[0], by_cap);
    hn = 0;
    for (done = 0; done < k; done++) {
        while (i < n && p[i].cap <= w)
            push(p[i++].gain);
        if (hn == 0)
            break;
        w += pop();
    }
    return w;
}

int main(void)
{
    struct proj p[7] = {{4, 6}, {1, 3}, {7, 9},
                        {2, 2}, {30, 50}, {5, 4},
                        {3, 1}};
    printf("start 2, at most 3 projects: final %d\n",
           best_capital(p, 7, 3, 2));
    return 0;
}
```

</details>

```text id="lc502-out" output-of="best_capital.c"
start 2, at most 3 projects: final 20
```

<SeeLink src="verify/see/best_capital.c" output="lc502-out" label="Step through this in See" />

### Trace on our example {#lc502-trace}

After sorting, the projects are (1,3) (2,2) (3,1) (4,6) (5,4) (7,9) (30,50). The loop starts with $w = 2$ and $i = 0$.

In round 1, the project (1,3) is affordable, so 3 is pushed. The project (2,2) is affordable too, so 2 is pushed below the 3. The next project needs 3, which is more than the capital 2, so the pushing stops with $i = 2$. The pop returns 3, the 2 moves to the root, and the capital becomes 5.

In round 2, the capital is 5 and $i = 2$. The gain 1 of (3,1) is pushed. Then the gain 6 of (4,6) is pushed, and it rises past the 2 to the root. The gain 4 of (5,4) is pushed and rises past the 1. The next project needs 7, more than 5, so the pushing stops with $i = 5$. The heap array is 6 4 2 1, the pop returns 6, and the capital becomes 11. The last value 1 moves to the root and sinks below the 4, which leaves the heap 4 1 2.

In round 3, the capital is 11. The gain 9 of (7,9) is pushed and rises to the root. The project (30,50) needs 30, more than 11, so it is left alone. The pop returns 9 and the capital becomes 20. Three projects are done, which equals $k$, so the loop ends and the function returns 20.

Notice that the project (3,1) with its gain of 1 was pushed in round 2 and never popped. The heap always held it, but a better gain was available each time.

<details><summary>Trace of the run</summary>

```text id="lc502-trace" output-of="best_capital_trace.c"
sorted by cap: (1,3) (2,2) (3,1) (4,6) (5,4) (7,9) (30,50)
round 1: w 2, i 0
  cap 1 <= 2, push gain 3: heap [3], i 1
  cap 2 <= 2, push gain 2: heap [3 2], i 2
  cap 3 > 2, stop adding
  pop 3, w becomes 5, heap [2]
round 2: w 5, i 2
  cap 3 <= 5, push gain 1: heap [2 1], i 3
  cap 4 <= 5, push gain 6: heap [6 1 2], i 4
  cap 5 <= 5, push gain 4: heap [6 4 2 1], i 5
  cap 7 > 5, stop adding
  pop 6, w becomes 11, heap [4 1 2]
round 3: w 11, i 5
  cap 7 <= 11, push gain 9: heap [9 4 2 1], i 6
  cap 30 > 11, stop adding
  pop 9, w becomes 20, heap [4 1 2]
final 20
```

</details>

<Quiz id="q2" />

### Cost and edge cases {#lc502-cost}

The sort costs $O(n \log n)$. The pointer $i$ never moves back, so over the whole run there are at most $n$ pushes, each $O(\log n)$. The loop pops at most $k$ times, each $O(\log n)$. The total time is $O((n + k) \log n)$ and the heap needs $O(n)$ memory. For $n = k = 100000$ the logarithm is about 17, so the three parts together are about $3 \times 100000 \times 17 = 5100000$ steps. Scanning all affordable projects for the largest gain in each round would cost about $n$ per round and $nk$ in all, which is ten billion for these sizes. The heap replaces that scan by an $O(\log n)$ pop.

Edge cases:

- $k = 0$: the loop does not run and the answer is the starting capital, 2 in our example.
- No projects: the answer is the starting capital.
- Nothing affordable: with capital 1 and the projects (5,10) and (7,20) the heap stays empty, the early `break` runs, and the answer is 1.
- $k$ larger than the number of projects: with capital 0, $k = 10$ and the projects (0,1) (1,2) (3,4), all three are finished and the answer is 7. After the third pop the heap is empty and the loop stops.
- Gains of 0: popping a 0 changes nothing, so the answer stays correct. With capital 1, $k = 3$ and the projects (0,0) (0,0) (1,0) the answer is 1.
- Equal projects: with capital 0, $k = 2$ and three copies of (0,5), the answer is 10.
- A small gain that makes a big one affordable: with capital 1 and the projects (1,1) and (2,100), $k = 1$ gives 2 and $k = 2$ gives 102.
- Overflow: `int` holds values up to 2147483647. The starting capital 2000000000 and the project (0,147483647) reach exactly that value. If the sum can be larger, keep `w` in a `long long`.

> [!NOTE] Interview corner
> **What to say aloud.** "The capital never decreases, so the set of affordable projects only grows. I sort the projects by the capital they need and sweep a pointer. Before each pick I push the gain of every newly affordable project into a max-heap, then I pop the largest gain and add it to the capital. I repeat this at most $k$ times and stop early when the heap is empty. The time is $O((n + k) \log n)$ and the memory is $O(n)$."
>
> **Usual follow-ups.** Prove the greedy choice with the exchange argument. Ask what changes if a project costs its capital, so that $w$ decreases by $cap$ before it grows by $gain$: the greedy choice then fails and the problem becomes a search over subsets, similar to a knapsack. If gains may be negative, stop as soon as the root of the heap is negative. When $k = 1$ one pass over the affordable projects finds the maximum and no heap is needed. The sort can be avoided with a min-heap of projects ordered by `cap` next to the max-heap of gains, with the same $O(n \log n)$ time.
>
> **Classic mistakes.** Pushing one new project per round instead of all of them, which needs a `while` and not an `if`. Comparing `cap < w` instead of `cap <= w`, which refuses a project that needs exactly the capital we have. Popping from an empty heap. Sorting by gain instead of by cap. Scanning all projects in every round, which costs $O(nk)$. Keeping the capital in an `int` when the sum can pass 2147483647.


<Quiz id="q3" />

<Quiz id="q4" />

## A growing set of choices and one heap {#sweep}

The problem has a threshold that only rises, so the set of choices only grows, and the best choice among them is always the largest gain. Sorting by the threshold lets a single pointer add each project to the heap exactly once, and the heap returns the best one in $O(\log n)$. The same shape appears whenever items become available over time and the best available one is taken at each step.

As a last exercise, solve the problem again without sorting the array of projects. Keep a min-heap of the projects ordered by `cap` next to the max-heap of gains, move every project whose `cap` is at most `w` from the first heap to the second, and pop the best gain. Then find three projects for which the greedy choice fails if a project costs its capital, so that finishing it changes $w$ to $w - cap + gain$.
