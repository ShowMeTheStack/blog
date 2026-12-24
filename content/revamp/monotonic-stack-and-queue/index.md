---
title: "Monotonic Stacks and Queues: Next Greater Elements, Spans and Window Maxima"
slug: "monotonic-stack-and-queue"
date: "2026-12-24"
updated: "2026-12-24"
description: "A stack or a deque whose values stay in sorted order answers nearest-neighbour and window questions in one pass. This chapter states the invariant behind both, proves the linear bound, and uses them for next and previous greater and smaller elements, spans, the largest rectangle under a histogram, window maxima and a queue that reports its maximum."
tags: [data-structures, algorithms, stack, deque, monotonic-stack, monotonic-deque, amortized-analysis, c]
series: "Data Structures and Algorithms"
series_order: 57
teaches: [monotonic-stack-invariant, monotonic-stack-amortized-analysis, nearest-greater-and-smaller-both-sides, monotonic-stack-tie-rules, stock-span, largest-rectangle-in-histogram, monotonic-deque-invariant, max-queue, monotonic-pattern-recognition]
mentions: [next-greater-element-monotonic-stack, monotonic-deque, sliding-window-maximum, amortized-analysis-of-monotonic-deque, aggregate-method, potential-method, fixed-size-sliding-window, variable-size-sliding-window, circular-next-greater, contribution-counting, two-stack-queue, binary-heap, cartesian-tree]
prerequisites: [introduction-to-stacks, dsa-queues]
merged_from: []
---

A weather log asks, for every day, how many days pass until a warmer one. A trading screen shows, for every price, how many days in a row the price has been at or below today's. A dashboard plots the highest reading of the last ten minutes and updates it every second. Each question compares every element with its neighbours, and the direct answers rescan part of the array for every element, which takes quadratic time. A stack or a deque whose contents stay in sorted order answers all of them in a single pass.

The stacks chapter introduced the [monotonic stack](/introduction-to-stacks#monotonic-stack) for the next greater element, and the deques chapter introduced the [monotonic deque](/dsa-queues#monotonic-deque) for the sliding-window maximum. This chapter takes both further: the invariant that both structures keep, the counting argument that makes them linear, nearest greater and smaller elements on both sides with their tie rules, spans, the largest rectangle under a histogram, a queue that reports its maximum, and how to recognise a problem that needs one of these structures. Every program in the chapter checks itself against a brute-force version on 2000 random inputs.

**Prerequisites:** [Stacks](/introduction-to-stacks#monotonic-stack) for the next greater element with a stack of indices, [deques](/dsa-queues#monotonic-deque) for the sliding-window maximum, and [amortized analysis](/dynamic-arrays-and-amortized-analysis#aggregate) for the aggregate method.

## The invariant of a monotonic stack {#invariant}

Every algorithm in this chapter is the same loop with a different comparison, and the loop is correct because of one property of what the stack holds. Once that property is clear, the variants stop being separate tricks to memorise.

Scan the array from left to right and keep a stack of indices. Before index $i$ is pushed, pop every index whose value is smaller than $a[i]$. The indices that survive have values at least $a[i]$, so after the push the values on the stack never increase from bottom to top. A stack whose values stay sorted in this way is a **monotonic stack**.

Books disagree on whether to call this stack increasing or decreasing. This chapter names a stack by the order of its values from bottom to top, so the stack above is decreasing. In an interview it is clearer to say which comparison you pop on, because that settles the matter.

> [!THEOREM] The invariant
> After step $i$ of the scan that pops smaller values, the stack holds, from bottom to top, exactly the indices $j \le i$ for which no later index $m$ with $j < m \le i$ has $a[m] > a[j]$. These are the elements that are still waiting for a larger element to their right.

> [!PROOF]
> By induction on $i$. Before the first step the stack is empty. Suppose the statement holds after step $i - 1$. An index $j < i$ waits after step $i$ exactly when it waited after step $i - 1$ and $a[i] \le a[j]$. The waiting indices on the stack have values that never increase from bottom to top, so the ones with values smaller than $a[i]$ form a block at the top, and the loop pops exactly that block. Index $i$ itself waits, because nothing comes after it yet, and it is pushed.

Two facts follow, and they are the two answers every monotonic stack gives.

1. When $a[i]$ pops index $j$, the value $a[i]$ is the first one after $j$ that is larger than $a[j]$, because $j$ was still waiting at step $i - 1$. So $i$ is the **next greater** index of $j$.
2. After the pops, the index left on top is the nearest $j < i$ with $a[j] \ge a[i]$. Any index between that $j$ and $i$ with a value of at least $a[i]$ could only have left the stack by being popped by something larger still, and the larger element would then be on the stack above $j$.

Take the array 3, 7, 4, 2, 5, 1, 6. After index 3 the stack holds the values 7, 4, 2, the elements that are still waiting. The 3 was answered by the 7 at step 1. Then 5 arrives at index 4. It pops 2 and 4, so both get 5 as their next greater element, and it stops at 7, which is the nearest earlier value at least 5. After the push the stack holds 7, 5.

![Two panels of bars for the array 3, 7, 4, 2, 5, 1, 6 with indices 0 to 6 below. Top panel, before index 4: 7, 4 and 2 are dark because they are on the stack, 3 is pale with "next 7" under it, and 5, 1 and 6 are dashed outlines not yet read. Bottom panel, after index 4: 7 and 5 are dark on the stack; 3, 4 and 2 are pale with "next 7", "next 5" and "next 5" under them; a dashed line at the height of 5 runs back to the 7 and is labelled "previous greater".](figures/invariant.svg)

*Figure 1. The stack before and after 5 arrives. The dark bars are on the stack; their heights decrease from left to right.*

<Quiz id="q1" />

## Each index is pushed once and popped once {#amortized}

The inner `while` loop can pop many indices in one step. On 5, 4, 3, 2, 1, 9 the final 9 pops all five earlier indices, so a single step can cost $\Theta(n)$. A quick look at the two nested loops suggests $\Theta(n^2)$ in total, but the total is linear. The stacks chapter [showed why](/introduction-to-stacks#monotonic-amortized): each index is pushed once and popped at most once. The theorem below makes the counts exact.

> [!THEOREM] Linear time
> On an array of $n$ values the scan makes exactly $n$ pushes, at most $n - 1$ pops inside the loop and at most $2n - 2$ value comparisons. It runs in $\Theta(n)$ time and uses $O(n)$ extra space.

> [!PROOF]
> Every index is pushed once, in its own step, and a popped index is never pushed again, so each index is popped at most once. The last index cannot be popped inside the loop, because no step follows it, which gives at most $n - 1$ pops. In step $i$ every comparison that succeeds pops an index, and at most one comparison fails and ends the loop; step 0 makes no comparison, since the stack is empty. The comparisons therefore number at most $(n - 1) + (n - 1) = 2n - 2$. The rest of each step is constant work. On a non-increasing array nothing is ever popped, so the stack can hold all $n$ indices.

On 3, 7, 4, 2, 5, 1, 6 the scan makes 7 pushes, 5 pops and 10 comparisons, within the bounds of 6 pops and 12 comparisons. The indices of 7 and 6 are still on the stack at the end; nothing larger comes after them.

Counting the total work and only then dividing it among the steps is the [aggregate method](/dynamic-arrays-and-amortized-analysis#aggregate). Each step costs $O(1)$ amortized even though one step may cost $\Theta(n)$. The bound depends on one rule of the loop: an index leaves the stack for good. A variant that pushes popped indices back, or that rescans the stack without popping, loses the argument and can become quadratic.

> [!DEEPER] Going deeper
> The [potential method](/dynamic-arrays-and-amortized-analysis#potential) gives the same bound step by step. Take the potential $\Phi$ to be the number of indices on the stack. A step that pops $p$ indices costs $p + 2$ units of actual work (the pops, the comparison that fails and the push), and it changes $\Phi$ by $1 - p$. Its amortized cost is $(p + 2) + (1 - p) = 3$, a constant. Since $\Phi$ starts at 0 and never goes negative, the actual total is at most $3n$. The same accounting works for every structure in this chapter, because each of them pushes every element once and pops it at most once.
>
> The stack also builds a **Cartesian tree** in linear time: the tree in which every element's parent is the smaller of its previous greater and next greater elements, so that the maximum is the root. Several structures for range-maximum queries start from it.

<Quiz id="q2" />

## Nearest greater and smaller on both sides {#four-directions}

Interview questions ask for the nearest larger or smaller element, on the left or on the right, which makes four questions. One left-to-right scan answers two of them at once: the popped indices get their answer on the right, and the index being pushed reads its answer on the left from the top of the stack. Changing the comparison from larger to smaller gives the other two.

| Pop while | A popped index gets | Index $i$ gets |
|:--|:--|:--|
| $a[\text{top}] < a[i]$ | next greater: $i$ | previous $\ge$: the top |
| $a[\text{top}] > a[i]$ | next smaller: $i$ | previous $\le$: the top |

In the table, "previous $\ge$" is the nearest earlier element that is greater than or equal to $a[i]$, and "previous $\le$" the nearest earlier element that is smaller than or equal to it. The function below takes a flag that picks the comparison and fills both answer arrays. "None" is stored as $-1$ on the left and as $n$ on the right, two values that no index can have.

```c id="nearest-core"
// One left-to-right pass. An index is popped as soon as a later value beats
// it, where "beats" means larger (greater = 1) or smaller (greater = 0).
// right[j] = first index after j whose value beats a[j], or n if none
// left[i]  = nearest index before i whose value a[i] does not beat, or -1
void nearest(const int a[], int n, int greater, int left[], int right[]) {
    int st[MAXN], top = -1;
    for (int i = 0; i < n; i++) {
        while (top >= 0 && (greater ? a[i] > a[st[top]] : a[i] < a[st[top]]))
            right[st[top--]] = i;        // a[i] answers every index it beats
        left[i] = top >= 0 ? st[top] : -1;   // the survivor below i
        st[++top] = i;
    }
    while (top >= 0)
        right[st[top--]] = n;            // nothing after them beats them
}
```

The program runs both passes on 3, 7, 4, 2, 5, 1, 6 and prints the four answers as indices, with a dash for "none". It then compares both passes with a brute-force version that scans outward from every index, on random arrays of up to 20 values drawn from 0 to 4, so that equal values are common.

```text id="nearest-out"
 i  a[i] prev>=  next> prev<=  next<
 0     3      -      1      -      3
 1     7      -      -      0      2
 2     4      1      4      0      3
 3     2      2      4      -      5
 4     5      1      6      3      5
 5     1      4      6      -      -
 6     6      1      -      5      -
random tests: 2000 arrays, 0 mismatches
```

<details><summary>Full program</summary>

```c title="nearest.c"
#include <stdio.h>

#define MAXN 64

// One left-to-right pass. An index is popped as soon as a later value beats
// it, where "beats" means larger (greater = 1) or smaller (greater = 0).
// right[j] = first index after j whose value beats a[j], or n if none
// left[i]  = nearest index before i whose value a[i] does not beat, or -1
void nearest(const int a[], int n, int greater, int left[], int right[]) {
    int st[MAXN], top = -1;
    for (int i = 0; i < n; i++) {
        while (top >= 0 && (greater ? a[i] > a[st[top]] : a[i] < a[st[top]]))
            right[st[top--]] = i;        // a[i] answers every index it beats
        left[i] = top >= 0 ? st[top] : -1;   // the survivor below i
        st[++top] = i;
    }
    while (top >= 0)
        right[st[top--]] = n;            // nothing after them beats them
}

// The same answers by scanning outward from every index: Theta(n^2).
void brute(const int a[], int n, int greater, int left[], int right[]) {
    for (int i = 0; i < n; i++) {
        left[i] = -1;
        for (int j = i - 1; j >= 0; j--)
            if (!(greater ? a[i] > a[j] : a[i] < a[j])) { left[i] = j; break; }
        right[i] = n;
        for (int j = i + 1; j < n; j++)
            if (greater ? a[j] > a[i] : a[j] < a[i]) { right[i] = j; break; }
    }
}

static unsigned seed = 1;
static int rnd(int m) { seed = seed * 1103515245u + 12345u; return (int)((seed >> 16) % (unsigned)m); }

static void show(int x, int none) {
    if (x == none) printf("%7s", "-"); else printf("%7d", x);
}

int main(void) {
    int a[] = {3, 7, 4, 2, 5, 1, 6};
    int n = 7, gl[MAXN], gr[MAXN], sl[MAXN], sr[MAXN];
    nearest(a, n, 1, gl, gr);
    nearest(a, n, 0, sl, sr);
    printf(" i  a[i] prev>=  next> prev<=  next<\n");
    for (int i = 0; i < n; i++) {
        printf("%2d  %4d", i, a[i]);
        show(gl[i], -1); show(gr[i], n); show(sl[i], -1); show(sr[i], n);
        printf("\n");
    }
    int bad = 0, tests = 2000;
    for (int t = 0; t < tests; t++) {
        int m = 1 + rnd(20), b[MAXN], l1[MAXN], r1[MAXN], l2[MAXN], r2[MAXN];
        for (int i = 0; i < m; i++) b[i] = rnd(5);    // small values force ties
        for (int g = 0; g <= 1; g++) {
            nearest(b, m, g, l1, r1);
            brute(b, m, g, l2, r2);
            for (int i = 0; i < m; i++)
                if (l1[i] != l2[i] || r1[i] != r2[i]) { bad++; break; }
        }
    }
    printf("random tests: %d arrays, %d mismatches\n", tests, bad);
    return 0;
}
```

</details>

<SeeLink src="verify/see/nearest.c" label="Watch the stack in See" />

Read the row for index 2, the value 4. Its previous greater element is at index 1 (the 7) and its next greater at index 4 (the 5). So 4 is the largest value of the stretch from index 2 to index 3, and that stretch cannot grow in either direction without taking in a larger value. With distinct values, every pair of left and right answers marks such a stretch: the largest range in which the element is the maximum, or the minimum for the second pair. With repeated values one side stops at an equal value, as the next subsection shows. Spans and rectangles later in the chapter are built from these stretches.

![Boxes for 3, 7, 4, 2, 5, 1, 6 with indices 0 to 6. Arcs above the boxes run from each element to its next greater element: 3 to 7, 4 to 5, 2 to 5, 5 to 6 and 1 to 6. Arcs below the boxes run from each element back to its previous greater element: 4 to 7, 2 to 4, 5 to 7, 1 to 5 and 6 to 7. 7 and 6 have no arc above, and 3 and 7 have no arc below.](figures/nearest.svg)

*Figure 2. Next greater elements (above) and previous greater elements (below) for the same array, both found in one pass.*

Many solutions scan from right to left instead. The stack then holds candidates for the answer to the right of $i$: pop while $a[\text{top}] \le a[i]$, because a value that is not larger than $a[i]$ can never be the next greater element of anything to the left of $i$, and then the top is the next greater element of $i$. The two scans give the same answers, so the choice is a matter of taste. For a circular array, in which the search may wrap round to the start, scan the indices $0, 1, \dots, 2n - 1$ taken modulo $n$ and push only during the first round.

### Ties and strictness {#ties}

With equal values the two answers of one pass differ in strictness. Popping on $a[\text{top}] < a[i]$ gives the next strictly greater element on the right, but the survivor on top is only greater or equal. To get the previous strictly greater element, pop on $a[\text{top}] \le a[i]$ instead, and then the right-hand answer becomes the next greater-or-equal element. The right-hand answer satisfies the comparison you pop on, and the left-hand answer satisfies its negation: popping on $<$ gives next $>$ and previous $\ge$, and popping on $\le$ gives next $\ge$ and previous $>$.

Take 4, 2, 4. Popping on $<$, the second 4 pops the 2 and stops at the first 4, so the second 4's previous greater-or-equal element is index 0, and the first 4 has no next greater element. Popping on $\le$, the second 4 pops the first 4 as well: the first 4 now has a next greater-or-equal element at index 2, and the second 4 has no previous strictly greater element. Pick the rule from the wording of the question, and test with repeated values, as the random test above does.

The rule matters most when you count. Take the pass that pops on $a[\text{top}] > a[i]$, the second row of the table. It gives $L$, the previous smaller-or-equal index (or $-1$), and $R$, the next strictly smaller index (or $n$). Then $a[i]$ is the minimum of every subarray that contains $i$, starts after $L$ and ends before $R$. Such a subarray can start at any of the $i - L$ positions $L + 1, \dots, i$ and end at any of the $R - i$ positions $i, \dots, R - 1$, which makes $(i - L)(R - i)$ subarrays. When a subarray holds its minimum twice, the left stop at an equal value leaves it to the leftmost copy, so it is counted once. On 2, 2, index 0 has $L = -1$ and $R = 2$, which gives $1 \cdot 2$, and index 1 has $L = 0$ and $R = 2$, which gives $1 \cdot 1$. The total is 3, the right count for the subarrays [2], [2] and [2, 2]. Stopping only at strictly smaller values on both sides gives index 1 the left boundary $-1$ and the total $2 + 2 = 4$, which counts [2, 2] twice.

<Quiz id="q3" />

## Spans: how far back a value reaches {#spans}

The **span** of day $i$ in a list of daily prices is the number of consecutive days ending with day $i$ on which the price was at most the price of day $i$. Day $i$ itself always counts, so every span is at least 1. For the prices 30, 20, 10, 15, 10, 25, 35 the spans are 1, 1, 1, 2, 1, 5, 7. The 25 on day 5 covers days 1 to 5, and the 30 on day 0 stops it.

The run stops at the nearest earlier day with a strictly greater price, so the span is $i$ minus that day's index, or $i + 1$ when no earlier price is greater. That is the left answer of a pass that pops on $\le$, as the [section on ties](#ties) showed. Prices usually arrive one at a time, though, and the loop can then keep, for each day on the stack, the span it already found. When today's price pops a day, today takes over that day's span, because those days were all at most that day's price and therefore at most today's.

```c id="span-core"
typedef struct { int price, span; } Day;

static Day st[MAXN];     // earlier days still visible; prices decrease bottom to top
static int top = -1;

// Called once per day. Returns the span: today plus the run of consecutive
// days just before it whose price is at most today's price.
int next_span(int price) {
    int span = 1;
    while (top >= 0 && st[top].price <= price)
        span += st[top--].span;          // take over the days that day covered
    st[++top] = (Day){price, span};
    return span;
}
```

```text id="span-out"
price:  30  20  10  15  10  25  35
span:    1   1   1   2   1   5   7
random tests: 2000 streams, 0 mismatches
```

<details><summary>Full program</summary>

```c title="span.c"
#include <stdio.h>

#define MAXN 64

typedef struct { int price, span; } Day;

static Day st[MAXN];     // earlier days still visible; prices decrease bottom to top
static int top = -1;

// Called once per day. Returns the span: today plus the run of consecutive
// days just before it whose price is at most today's price.
int next_span(int price) {
    int span = 1;
    while (top >= 0 && st[top].price <= price)
        span += st[top--].span;          // take over the days that day covered
    st[++top] = (Day){price, span};
    return span;
}

static unsigned seed = 1;
static int rnd(int m) { seed = seed * 1103515245u + 12345u; return (int)((seed >> 16) % (unsigned)m); }

int main(void) {
    int p[] = {30, 20, 10, 15, 10, 25, 35};
    printf("price:");
    for (int i = 0; i < 7; i++) printf(" %3d", p[i]);
    printf("\nspan: ");
    for (int i = 0; i < 7; i++) printf(" %3d", next_span(p[i]));
    printf("\n");
    int bad = 0, tests = 2000;
    for (int t = 0; t < tests; t++) {
        int m = 1 + rnd(30), q[MAXN];
        top = -1;
        for (int i = 0; i < m; i++) {
            q[i] = rnd(6);
            int s = next_span(q[i]), b = 1;
            while (i - b >= 0 && q[i - b] <= q[i]) b++;   // count backwards
            if (s != b) bad++;
        }
    }
    printf("random tests: %d streams, %d mismatches\n", tests, bad);
    return 0;
}
```

</details>

Follow day 5. Before it, the stack holds the pairs (30, 1), (20, 1), (15, 2) and (10, 1): the 15 had already absorbed the 10 of day 2. The 25 pops (10, 1), (15, 2) and (20, 1), adding their spans to its own 1 to get $1 + 1 + 2 + 1 = 5$, and stops at the 30. It pushes (25, 5). On day 6 the 35 pops (25, 5) and (30, 1) and gets $1 + 5 + 1 = 7$, the whole list. Each day is pushed once and popped at most once, so a stream of $n$ prices costs $\Theta(n)$ time in total and each call costs $O(1)$ amortized. The stack holds only the days that can still stop a later span, and no array of past prices is needed.

![Seven bars for the prices 30, 20, 10, 15, 10, 25 and 35 on days 0 to 6, with each span written under its bar: 1, 1, 1, 2, 1, 5, 7. A bracket over days 1 to 5 is labelled "span of day 5 = 5", and the bar of day 0 is marked as the price that stops it. Under the axis, the stack after day 5 is shown as the pairs (30, 1) and (25, 5).](figures/span.svg)

*Figure 3. Spans of daily prices. The 25 on day 5 reaches back over four days and is stopped by the 30 on day 0.*

The mirror question, how many consecutive earlier values are at least as large as today's, swaps the comparison: pop while the top is greater than or equal to today's value. On a bar chart it measures how far a bar can stretch to the left at its own height, which is the first half of the next problem.

<Quiz id="q4" />

## The largest rectangle under a histogram {#histogram}

A histogram has $n$ bars of width 1 standing side by side, with heights $h[0], \dots, h[n-1]$. The task is the area of the largest rectangle that fits inside the bars, with its base on the axis. For the heights 2, 4, 5, 3, 1, 3 the answer is 9: a rectangle of height 3 over the bars at indices 1, 2 and 3. The [stacks chapter](/introduction-to-stacks#monotonic-stack) introduced the monotonic stack; this section derives the one-pass method from the nearest smaller elements and tests it against a brute force.

Trying every pair of ends, with the lowest bar between them kept as a running minimum, takes $\Theta(n^2)$ time. The faster method starts from the lowest bar of the best rectangle. Call it bar $t$. The rectangle's height is $h[t]$, and with that height it should be as wide as possible, so it stretches left until just after the nearest bar lower than $h[t]$ and right until just before the next bar lower than $h[t]$. If those bars are at $L$ and $R$, with $-1$ and $n$ meaning none, the width is $R - L - 1$. The answer is therefore

$$
\max_{0 \le t < n} \; h[t] \cdot (R_t - L_t - 1),
$$

and $L_t$ and $R_t$ are the nearest smaller elements on both sides from the previous section.

A single pass finds both at once. Keep a stack whose heights increase from bottom to top, and pop while the top is at least the new height. When bar $i$ pops bar $t$, bar $i$ is the first bar to the right of $t$ that is not taller, and the index left below $t$ on the stack is its nearest strictly lower bar on the left. So the popped bar's rectangle is known at the moment it is popped. A bar of height 0 added after the last real bar pops everything that remains.

```c id="hist-core"
// Largest rectangle under bars of heights h[0..n-1], each bar 1 wide.
long largest_rectangle(const int h[], int n) {
    int st[MAXN + 1], top = -1;        // indices; heights increase bottom to top
    long best = 0;
    for (int i = 0; i <= n; i++) {
        int cur = (i == n) ? 0 : h[i]; // a final bar of height 0 empties the stack
        while (top >= 0 && h[st[top]] >= cur) {
            int t = st[top--];         // bar t can reach no further right
            int left = top >= 0 ? st[top] : -1;   // nearest lower bar on its left
            long area = (long)h[t] * (i - left - 1);
            if (trace)
                printf("bar %d (height %d): width %d, area %ld\n",
                       t, h[t], i - left - 1, area);
            if (area > best)
                best = area;
        }
        st[++top] = i;
    }
    return best;
}
```

The program prints each bar's rectangle at the moment the bar is popped, then compares the result with the pair-of-ends method on random histograms.

```text id="hist-out"
bar 2 (height 5): width 1, area 5
bar 1 (height 4): width 2, area 8
bar 3 (height 3): width 3, area 9
bar 0 (height 2): width 4, area 8
bar 5 (height 3): width 1, area 3
bar 4 (height 1): width 6, area 6
largest rectangle: 9
random tests: 2000 histograms, 0 mismatches
```

<details><summary>Full program</summary>

```c title="hist.c"
#include <stdio.h>

#define MAXN 64

int trace = 0;

// Largest rectangle under bars of heights h[0..n-1], each bar 1 wide.
long largest_rectangle(const int h[], int n) {
    int st[MAXN + 1], top = -1;        // indices; heights increase bottom to top
    long best = 0;
    for (int i = 0; i <= n; i++) {
        int cur = (i == n) ? 0 : h[i]; // a final bar of height 0 empties the stack
        while (top >= 0 && h[st[top]] >= cur) {
            int t = st[top--];         // bar t can reach no further right
            int left = top >= 0 ? st[top] : -1;   // nearest lower bar on its left
            long area = (long)h[t] * (i - left - 1);
            if (trace)
                printf("bar %d (height %d): width %d, area %ld\n",
                       t, h[t], i - left - 1, area);
            if (area > best)
                best = area;
        }
        st[++top] = i;
    }
    return best;
}

// Every pair of ends l..r, with the lowest bar between them: Theta(n^2).
long brute(const int h[], int n) {
    long best = 0;
    for (int l = 0; l < n; l++) {
        int low = h[l];
        for (int r = l; r < n; r++) {
            if (h[r] < low) low = h[r];
            if ((long)low * (r - l + 1) > best) best = (long)low * (r - l + 1);
        }
    }
    return best;
}

static unsigned seed = 1;
static int rnd(int m) { seed = seed * 1103515245u + 12345u; return (int)((seed >> 16) % (unsigned)m); }

int main(void) {
    int h[] = {2, 4, 5, 3, 1, 3};
    trace = 1;
    printf("largest rectangle: %ld\n", largest_rectangle(h, 6));
    trace = 0;
    int bad = 0, tests = 2000;
    for (int t = 0; t < tests; t++) {
        int m = 1 + rnd(25), b[MAXN];
        for (int i = 0; i < m; i++) b[i] = rnd(6);
        if (largest_rectangle(b, m) != brute(b, m)) bad++;
    }
    printf("random tests: %d histograms, %d mismatches\n", tests, bad);
    return 0;
}
```

</details>

Bar 3 arrives with height 3 and pops the 5 and the 4. The 5 reaches only its own column, and the 4 reaches back to index 1 and forward to index 2, so its rectangle is 2 wide. Bar 3 then stays on the stack above bar 0, which is lower. When the bar of height 1 arrives, bar 3 is popped with bar 0 below it, so its rectangle runs from index 1 to index 3: width $4 - 0 - 1 = 3$ and area $3 \cdot 3 = 9$, the largest.

![Six bars of heights 2, 4, 5, 3, 1 and 3 at indices 0 to 5. A shaded rectangle of height 3 covers the bars at indices 1, 2 and 3 and is labelled "shaded: 3 × 3 = 9". The bar at index 0, of height 2, is outlined in red and marked L, the nearest lower bar on the left of bar 3, and the bar at index 4, of height 1, is marked R, the next lower bar on the right.](figures/histogram.svg)

*Figure 4. The largest rectangle has the height of bar 3 and stretches until the lower bars at indices 0 and 4 stop it.*

Equal heights need one more look. The loop pops a bar when a bar of the same height arrives, so the earlier of two equal bars gets a rectangle that ends too soon. The later bar of the pair reaches back over the earlier one, because the earlier one has left the stack, and so the run of equal bars still produces its full rectangle once. The maximum is correct, and the random test, with heights drawn from 0 to 5, contains many such ties.

Every index is pushed once and popped once, so the method takes $\Theta(n)$ time and $O(n)$ extra space, against $\Theta(n^2)$ for trying every pair of ends.

<Quiz id="q5" />

## Window maxima with a monotonic deque {#window-max}

The deques chapter computed the [maximum of every window](/dsa-queues#monotonic-deque) of $k$ consecutive values with a deque of indices: the front index is dropped once it leaves the window, and the back pops every value at most the new one. The deque is easier to understand once it is seen as the stack of this chapter with a second exit. Its back does exactly what the stack does, so the deque holds the elements of the window that are still waiting for a larger element, with values decreasing from front to back. The front is the oldest of them.

> [!THEOREM] The deque invariant
> After step $i$, the deque holds, from front to back, exactly the indices $j$ of the window $i - k + 1, \dots, i$ for which every later value in the window is smaller than $a[j]$. Their values decrease from front to back, and the front holds the maximum of the window.

> [!PROOF]
> The back pops are the pops of the monotonic stack, with $\le$ in place of $<$, so by the invariant of the stack the deque holds the window indices with no later value at least as large, apart from indices that have left the window; the front check removes those, and only the front can be one of them, because the indices increase from front to back. Let $j$ be the last position of the window's maximum. No later value in the window is as large, so $j$ is in the deque. Every index before $j$ in the window has a later value, $a[j]$, at least as large, so none of them is in the deque. So $j$ is at the front.

The window minimum flips both comparisons, and the minimum and maximum together need two deques side by side, as in the deques chapter's [sum of window minimum and maximum](/dsa-queues#min-max-sum). Each index enters a deque once and leaves at most once, so $n$ values cost $\Theta(n)$ time however large $k$ is. A max-heap of (value, index) pairs that discards an entry when it surfaces with an expired index also works, but it can grow to $n$ entries and takes $O(n \log n)$ time.

### A queue that reports its maximum {#max-queue}

A fixed window always drops the index $i - k$. In a window whose two ends move separately, as in the [variable-size window](/array-problem-patterns#variable-window) of two-pointer methods, the right end grows the window and the left end shrinks it whenever a condition fails. What the window needs is a queue with three operations: push at the back, pop the oldest item, and report the maximum of what is inside. Each runs in $O(1)$ amortized time if the queue keeps a monotonic deque of candidates beside it.

- **Push** $x$: append $x$ to the queue; pop candidates from the back while they are smaller than $x$; append $x$ to the candidates.
- **Pop**: remove the oldest item from the queue; if it equals the front candidate, remove that candidate too.
- **Max**: the front candidate.

This version stores values, so equal values need care. The back pops only candidates strictly smaller than $x$, and an equal value stays behind as a candidate of its own. Each copy then leaves the candidates when its own copy leaves the queue.

```c id="mq-core"
typedef struct {
    int q[MAXN], qh, qt;    // the queue itself, oldest first: q[qh..qt-1]
    int d[MAXN], dh, dt;    // candidates for the maximum, decreasing: d[dh..dt-1]
} MaxQueue;

void mq_push(MaxQueue *m, int x) {
    m->q[m->qt++] = x;
    while (m->dh < m->dt && m->d[m->dt - 1] < x)  // strict: equal values stay
        m->dt--;
    m->d[m->dt++] = x;
}

int mq_pop(MaxQueue *m) {          // the caller makes sure the queue is not empty
    int x = m->q[m->qh++];
    if (m->d[m->dh] == x)          // the oldest value was the front candidate
        m->dh++;
    return x;
}

int mq_max(const MaxQueue *m) { return m->d[m->dh]; }
```

The program pushes 2, 5, 1, 5, 3 and pops four times, then uses the same queue for windows of 3 over the array of the earlier sections, and finally compares the maximum after every operation with a scan of the whole queue on random sequences of pushes and pops.

```text id="mq-out"
push 2 5 1 5 3: max 5
pop 2: max 5
pop 5: max 5
pop 1: max 5
pop 5: max 3
window maxima, k = 3: 7 7 5 5 6
random tests: 2000 sequences, 0 mismatches
```

<details><summary>Full program</summary>

```c title="maxqueue.c"
#include <stdio.h>

#define MAXN 64

typedef struct {
    int q[MAXN], qh, qt;    // the queue itself, oldest first: q[qh..qt-1]
    int d[MAXN], dh, dt;    // candidates for the maximum, decreasing: d[dh..dt-1]
} MaxQueue;

void mq_push(MaxQueue *m, int x) {
    m->q[m->qt++] = x;
    while (m->dh < m->dt && m->d[m->dt - 1] < x)  // strict: equal values stay
        m->dt--;
    m->d[m->dt++] = x;
}

int mq_pop(MaxQueue *m) {          // the caller makes sure the queue is not empty
    int x = m->q[m->qh++];
    if (m->d[m->dh] == x)          // the oldest value was the front candidate
        m->dh++;
    return x;
}

int mq_max(const MaxQueue *m) { return m->d[m->dh]; }

static unsigned seed = 1;
static int rnd(int m) { seed = seed * 1103515245u + 12345u; return (int)((seed >> 16) % (unsigned)m); }

int main(void) {
    MaxQueue m = {.qh = 0};
    int in[] = {2, 5, 1, 5, 3};
    for (int i = 0; i < 5; i++) mq_push(&m, in[i]);
    printf("push 2 5 1 5 3: max %d\n", mq_max(&m));
    for (int i = 0; i < 4; i++) {
        int x = mq_pop(&m);
        printf("pop %d: max %d\n", x, mq_max(&m));
    }
    int a[] = {3, 7, 4, 2, 5, 1, 6}, k = 3;
    MaxQueue w = {.qh = 0};
    printf("window maxima, k = %d:", k);
    for (int i = 0; i < 7; i++) {
        mq_push(&w, a[i]);
        if (i >= k) mq_pop(&w);              // a[i - k] leaves the window
        if (i >= k - 1) printf(" %d", mq_max(&w));
    }
    printf("\n");
    int bad = 0, tests = 2000;
    for (int t = 0; t < tests; t++) {
        MaxQueue r = {.qh = 0};
        for (int s = 0; s < 40; s++) {
            if (r.qh == r.qt || (r.qt < MAXN && rnd(3) > 0)) mq_push(&r, rnd(5));
            else mq_pop(&r);
            if (r.qh == r.qt) continue;
            int best = r.q[r.qh];             // brute force: scan the whole queue
            for (int j = r.qh + 1; j < r.qt; j++) if (r.q[j] > best) best = r.q[j];
            if (best != mq_max(&r)) bad++;
        }
    }
    printf("random tests: %d sequences, %d mismatches\n", tests, bad);
    return 0;
}
```

</details>

<SeeLink src="verify/see/maxqueue.c" label="Step through the queue and its candidates in See" />

After the five pushes the candidates are 5, 5, 3: the 2 and the 1 were popped by later, larger values, and the second 5 did not pop the first. Popping the oldest 5 then removes one candidate 5 and leaves the other, which still stands for the 5 in the queue. Had the back popped on $\le$, the second 5 would have removed the first, the first pop of a 5 would have removed the only candidate 5, and the queue 1, 5, 3 would report a maximum of 3. The window code of the deques chapter can use $\le$ safely because it stores indices and removes the front when its position leaves the window.

![Two traces of the same operations, one above the other. Top, popping on "<": after push 2 5 1 5 3 the queue is 2 5 1 5 3 and the candidates are 5 5 3; after pop 2, candidates 5 5 3 and max 5; after pop 5, candidates 5 3 and max 5; after pop 1, candidates 5 3 and max 5; after pop 5, candidates 3 and max 3. Bottom, popping on "<=": the candidates after the pushes are 5 3, and after the first pop of 5 they are 3, so the maximum shows 3 while the queue still holds 1 5 3 and then 5 3; those two rows are marked wrong.](figures/maxqueue.svg)

*Figure 5. The queue and its candidates. Keeping equal values as separate candidates keeps the maximum right when one copy leaves.*

The arrays here only grow, which is enough for a demonstration; a long stream needs a circular buffer as large as the largest window ($k$ for a fixed window of $k$) for both the queue and the candidates, as in the [circular deque](/dsa-queues#circular-deque).

> [!DEEPER] Going deeper
> **A queue from two stacks.** A queue can also be built from two stacks, pushing into one and popping from the other, and refilling the second from the first when it runs empty. If every stack entry stores its value together with the maximum of itself and the entries below it, the maximum of the queue is the larger of the maxima stored at the two stack tops. Each item moves between the stacks at most once, so every operation is $O(1)$ amortized. The two-stack queue works for any associative operation, such as the [greatest common divisor](/math-and-number-theory#euclid) or a [sum modulo a prime](/math-and-number-theory#modular), while the monotonic deque needs an operation in which a newer, better value makes an older one useless, which holds for maximum and minimum.
>
> **Dynamic programming over a window.** A recurrence such as $dp[i] = a[i] + \max(dp[i-k], \dots, dp[i-1])$ takes $\Theta(nk)$ time if the maximum is found by scanning. Pushing each $dp[i]$ into a max-queue as soon as it is known, and popping $dp[i-k]$ as it leaves the range, gives $\Theta(n)$. The [shortest subarray with sum at least K](/dsa-queues#amortized) uses the same idea on prefix sums, with an increasing deque.

<Quiz id="q6" />

## Recognising the pattern {#recognise}

A monotonic structure fits when, for every element, the answer depends on the nearest element that beats it, or when a newer, better element makes older ones useless for every later question. The wording of such problems uses next, previous, nearest, until, span, visible, how many days, or the maximum or minimum of the last $k$ items. The table matches the question to the structure.

| The question | The structure | Pop rule |
|:--|:--|:--|
| next larger or smaller on the right | stack, answer when popped | pop what the new value beats |
| previous larger or smaller on the left | stack, answer from the top | the same pass |
| span, how many in a row before | stack of (value, span) pairs | pop while at most today's |
| how many subarrays have each element as their minimum | boundaries on both sides, $(i - L)(R - i)$ | strict on one side only |
| widest range where an element is the minimum | nearest smaller on both sides | strictly smaller on both sides (or rely on the later equal bar, as in the histogram) |
| maximum or minimum of every window of $k$ | deque of indices | expire the front by index |
| maximum of a window whose ends move separately | max-queue | keep equal values |

Four checks settle the details before any code is written. Does the answer need a position, a distance or a value? Store indices whenever a distance or a position is needed, which is almost always. Is the comparison strict? Decide from the question, and test with repeated values. Which side is the answer on? Answers on the right are written when an index is popped, answers on the left are read from the top after the pops. What happens at the end? Whatever stays on the stack has no answer on that side, and a sentinel value, such as the bar of height 0 in the histogram, can empty the stack with the same code.

Some questions look similar but have no dominance. The median or the second largest value of a window cannot drop an older, smaller value, because that value may still be needed after the larger one leaves; such windows need two heaps or a balanced search tree. Many maximum queries over arbitrary ranges of a fixed array, asked in any order, have no scan direction to follow, and they need a sparse table or a segment tree instead.

The problem chapters on monotonic stacks and on sliding windows that follow apply these rules to next greater elements in a second array and in a circle, days until a warmer day, car fleets, digit removal, subarray minimums, the largest rectangle in a grid and window bounds.

<Quiz id="q7" />

## Exercise: a histogram with equal bars {#exercise}

**Problem.** The bars of a histogram have heights 3, 1, 3, 2, 2. Trace the one-pass method with a final bar of height 0, giving the rectangle computed for each bar when it is popped, and find the largest area. Which bar's computed rectangle is shorter than its true reach?

> [!SOLUTION] Show solution
>
> 1. Index 0 is pushed. Bar 1, of height 1, pops bar 0 with nothing below it, so bar 0's rectangle has width $1 - (-1) - 1 = 1$ and area 3. Bar 1 is pushed.
> 2. Bar 2, of height 3, is pushed. Bar 3, of height 2, pops bar 2 with bar 1 below: width $3 - 1 - 1 = 1$, area 3. Bar 3 is pushed above bar 1.
> 3. Bar 4, of height 2, pops bar 3 because $2 \ge 2$, with bar 1 below: width $4 - 1 - 1 = 2$, area 4. Bar 4 is pushed.
> 4. The final bar of height 0 pops bar 4 with bar 1 below, which gives width $5 - 1 - 1 = 3$ and area 6, and then pops bar 1 with nothing below, which gives width 5 and area 5.
> 5. The areas are 3, 5, 3, 4 and 6 for bars 0 to 4, so the largest rectangle has area 6: height 2 over indices 2, 3 and 4.
> 6. Bar 3 truly reaches from index 2 to index 4, but it was popped by the equal bar 4 and computed only width 2. Bar 4 reached back over it and found the full rectangle, so the maximum is still correct.

## Practice {#practice}

> [!NOTE] Practice
> - [First larger value to the right](/monotonic-stack-problems-1#lc496); [Days until a warmer day](/monotonic-stack-problems-1#lc739)
> - [The next larger value in a circle](/monotonic-stack-problems-2#lc503); [Groups of cars at the finish line](/monotonic-stack-problems-2#lc853)
> - [Delete k digits, smallest number](/monotonic-stack-problems-3#lc402); [Smallest word, every letter once](/monotonic-stack-problems-3#lc316)
> - Harder: [The longest stretch where every letter present appears at least k times](/sliding-window-problems-9#lc395); [The largest value in every window](/sliding-window-problems-14#lc239); [Counting the windows whose smallest value is lo and largest value is hi](/sliding-window-problems-15#lc2444); [Adding up subarray minimums](/monotonic-stack-problems-4#lc907); [Widest ramp in an array](/monotonic-stack-problems-5#lc962); [Largest rectangle under bars](/monotonic-stack-problems-6#lc84); [Biggest rectangle of ones](/monotonic-stack-problems-7#lc85); [How many people ahead can each person see?](/monotonic-stack-problems-8#lc1944)
