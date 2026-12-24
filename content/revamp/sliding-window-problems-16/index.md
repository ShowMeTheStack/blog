---
title: "Sliding Window, Round 2, 16: Window Median with Two Heaps"
slug: "sliding-window-problems-16"
date: "2026-12-24"
updated: "2026-12-24"
description: "Computing the median of every window of k values with two heaps, one holding the smaller half and one the larger half, and deleting the values that leave the window lazily."
tags: [data-structures, algorithms, interview-problems, sliding-window, c]
series: "Data Structures and Algorithms"
series_order: 217
teaches: [lc480-sliding-window-median]
mentions: [two-pointers, two-sum-sorted, sliding-window-fixed, sliding-window-variable]
prerequisites: [array-problem-patterns, sliding-window-problems-15]
merged_from: []
---

A sliding window of fixed length turns many questions into constant-time updates, as in [fixed-size sliding windows](/array-problem-patterns#fixed-window). A running sum or an average changes by adding the value that enters and subtracting the value that leaves. The window maximum needs a little more, a monotonic deque that throws away values which can never be the maximum again ([window maxima with a deque](/monotonic-stack-and-queue#window-max)). The median is the one common window statistic that neither trick gives, and this chapter solves it with two heaps built on [sift up and sift down](/heaps-priority-queues-and-heapsort#sift-up).

There is one problem: the median of every window.

## The median of every window {#lc480}

Practise it on LeetCode: 480. Sliding Window Median.

We are given an array of $n$ integers and a window length $k$. The window starts at the left end, covers $k$ consecutive values, and moves one position to the right at a time. For every position of the window we want its median. To find the median of a window, sort its $k$ values. If $k$ is odd the median is the middle value. If $k$ is even it is the mean of the two middle values, so it can end in .5. The answer is the list of all $n - k + 1$ medians, written as decimals.

Our example is the array 4, 2, 9, 7, 1, 6, 8 with $k = 4$. The first window holds 4, 2, 9, 7, which sorts to 2, 4, 7, 9, and the mean of the middle pair is $(4 + 7) / 2 = 5.5$. The four windows give 5.5, 4.5, 6.5 and 6.5. With $k = 3$ the same array gives five medians, 4.0, 7.0, 7.0, 6.0 and 6.0, and every one of them is a value that is actually in its window.

A deque cannot do this. The deque for the maximum keeps only the values that can still become the maximum, and it forgets the rest. The median may need any value of the window later: when 9 and 7 have left the first window, the values 1 and 2 are the ones in the middle. Nothing can be forgotten, so we need a structure that keeps all $k$ values and still reports the middle quickly.

### Brute force {#lc480-brute}

The direct method copies each window into a small array, sorts the copy and reads the middle. The program below does this with insertion sort. A window of $k$ values needs up to $k(k-1)/2$ comparisons for the sort, which is 6 comparisons for $k = 4$. There are 4 windows in our example, so at most 24 comparisons in all.

For large inputs the cost matters. There are $n - k + 1$ windows, each costs $k$ steps to copy and up to about $k^2/2$ to sort, so the worst case is $\Theta(nk^2)$. With a library sort it is $\Theta(nk \log k)$. Take $n = 100000$ and $k = 50000$. There are 50001 windows, and sorting one window of 50000 values takes roughly $50000 \times 16$ comparisons, because $\log_2 50000$ is about 16. The total is close to $4 \times 10^{10}$ steps, which is far too slow. The brute force remains useful as a reference to test a faster program against.

<details><summary>Brute force program</summary>

```c title="window_median_brute.c"
#include <stdio.h>

#define MAXK 64    /* windows of at most 64 values */

/* sorts b[0 .. k-1] by insertion */
static void isort(int b[], int k)
{
    int i, j, v;

    for (i = 1; i < k; i++) {
        v = b[i];
        for (j = i; j > 0 && b[j - 1] > v; j--)
            b[j] = b[j - 1];
        b[j] = v;
    }
}

/* Every window is copied and sorted, and the median
   is read from the middle of the sorted copy. */
int window_medians_brute(const int a[], int n, int k,
                         double out[])
{
    int b[MAXK], i, j, m = 0;

    if (k < 1 || k > n)
        return 0;
    for (i = 0; i + k <= n; i++) {
        for (j = 0; j < k; j++)
            b[j] = a[i + j];
        isort(b, k);
        if (k % 2 == 1)
            out[m++] = b[k / 2];
        else
            out[m++] = (b[k / 2 - 1]
                        + (double)b[k / 2]) / 2;
    }
    return m;
}

static void show(const int a[], int n, int k)
{
    double out[16];
    int m = window_medians_brute(a, n, k, out), j;

    printf("k = %d:", k);
    for (j = 0; j < m; j++)
        printf(" %.1f", out[j]);
    printf("\n");
}

int main(void)
{
    int a[] = {4, 2, 9, 7, 1, 6, 8};
    int n = (int)(sizeof a / sizeof a[0]);

    show(a, n, 4);
    show(a, n, 3);
    return 0;
}
```

```text output-of="window_median_brute.c"
k = 4: 5.5 4.5 6.5 6.5
k = 3: 4.0 7.0 7.0 6.0 6.0
```

</details>

### The key observation {#lc480-idea}

The median sits in the middle of the sorted window, so we only need to know the middle, and we can keep the window split into two halves around it. The smaller half is stored in a max-heap called `lo`, so its largest value is on top. The larger half is stored in a min-heap called `hi`, so its smallest value is on top. Every value in `lo` is at most every value in `hi`, which means that the two tops are exactly the two middle values of the sorted window.

We keep `lo` the same size as `hi`, or one larger. If `lo` has one more value, the median is the top of `lo`. If the sizes are equal, the median is the mean of the two tops. This is why odd $k$ gives a middle value and even $k$ gives a mean.

A new value $x$ joins `lo` when $x$ is at most the top of `lo`, and joins `hi` otherwise. The order between the halves survives. If $x$ goes to `lo`, it is at most the top of `lo`, which is at most everything in `hi`. If $x$ goes to `hi`, it is larger than the top of `lo`, so it is above every value of `lo`. After an insertion and a removal the sizes may be off by a little. Then one top moves across: the top of `lo` is below everything in `hi`, and the top of `hi` is above everything in `lo`, so moving a top never breaks the order either.

The harder part is the value that leaves the window. A heap can only remove its top cheaply, and the leaving value may sit anywhere inside either heap. The solution is lazy deletion. We do not remove the value. We only lower the count of live values on its side, and the entry stays in the heap until it reaches the top, where we pop it. To know whether an entry is dead, the heaps hold positions in the array instead of values. A position $p$ is dead exactly when $p \le i - k$, where $i$ is the position that just entered, so no hash map is needed. The balance is decided by the live counts and not by the heap sizes, because the heap sizes include dead entries.

<Quiz id="q1" />

### The solution in C {#lc480-code}

The program is longer than most in this series, because the heap is written out in full. It is split into small functions, and the complete file is in the box below. A `struct heap` holds an array of positions, how many it holds, and a sign that says whether the largest or the smallest value is on top. The function `above` compares two positions through the array. The functions `hpush` and `hpop` are the sift up and sift down of the heap chapter, applied to positions.

The remaining functions carry the idea of this chapter. `top` returns the position on top of a heap after popping every top that has left the window. `put` pushes a position onto a side and counts it as live. `shift` moves the top of one side to the other. `slide` handles one step of the window. `median` reads the answer from the tops. `window_medians` runs the loop. Read `slide` below in that order. First the new position goes to `lo` or `hi`. Then the leaving position, which is `i - k`, lowers its side's live count. Then at most one shift restores the balance, so that `lo` has as many live values as `hi` or one more. When the new value is compared with the top of `lo`, the leaving value still belongs to the old window, so the comparison prunes only the positions up to `i - k - 1`.

The excerpt below is `slide`, the function where the idea lives. The full program runs our example with $k = 4$ and then with $k = 3$.

```c id="lc480-core"
/* Position i enters the window and position i - k
   leaves it (when i >= k). The new value joins the
   smaller half when it is at most the half's largest
   value. Then the two halves are balanced again:
   live[LO] is live[HI] or live[HI] + 1. */
static void slide(struct halves *w, int i)
{
    const int *a = w->h[LO].a;
    int gone = i - w->k;

    if (w->live[LO] == 0
        || a[i] <= a[top(&w->h[LO], gone - 1)])
        put(w, LO, i);
    else
        put(w, HI, i);
    if (gone >= 0)
        w->live[w->side[gone]]--;
    if (w->live[LO] > w->live[HI] + 1)
        shift(w, LO, gone);
    else if (w->live[HI] > w->live[LO])
        shift(w, HI, gone);
}
```

<details><summary>Full program</summary>

```c title="window_median.c"
#include <stdio.h>
#include <stdlib.h>

#define LO 0    /* smaller half, largest on top */
#define HI 1    /* larger half, smallest on top */

/* A heap of positions into the array a. With sign 1
   the position of the largest value is on top, with
   sign -1 the position of the smallest value. */
struct heap {
    const int *a;
    int *at;        /* at[0..n-1]: positions in a */
    int n;
    int sign;
};

/* does the value at position p rank above q? */
static int above(const struct heap *h, int p, int q)
{
    if (h->sign > 0)
        return h->a[p] > h->a[q];
    return h->a[p] < h->a[q];
}

static void hpush(struct heap *h, int p)
{
    int i = h->n++, up;

    while (i > 0) {
        up = (i - 1) / 2;
        if (!above(h, p, h->at[up]))
            break;
        h->at[i] = h->at[up];
        i = up;
    }
    h->at[i] = p;
}

static void hpop(struct heap *h)
{
    int p = h->at[--h->n], i = 0, c;

    while ((c = 2 * i + 1) < h->n) {
        if (c + 1 < h->n
            && above(h, h->at[c + 1], h->at[c]))
            c++;
        if (!above(h, h->at[c], p))
            break;
        h->at[i] = h->at[c];
        i = c;
    }
    h->at[i] = p;
}

/* The position on top, after throwing away tops
   that have left the window (positions <= gone). */
static int top(struct heap *h, int gone)
{
    while (h->n > 0 && h->at[0] <= gone)
        hpop(h);
    return h->at[0];
}

struct halves {
    struct heap h[2];   /* h[LO] and h[HI] */
    int live[2];        /* in the window, per side */
    int *side;          /* side[p]: LO or HI */
    int k;
};

static void put(struct halves *w, int s, int p)
{
    hpush(&w->h[s], p);
    w->side[p] = s;
    w->live[s]++;
}

/* the top of side s moves to the other side */
static void shift(struct halves *w, int s, int gone)
{
    int p = top(&w->h[s], gone);

    hpop(&w->h[s]);
    w->live[s]--;
    put(w, 1 - s, p);
}

/* Position i enters the window and position i - k
   leaves it (when i >= k). The new value joins the
   smaller half when it is at most the half's largest
   value. Then the two halves are balanced again:
   live[LO] is live[HI] or live[HI] + 1. */
static void slide(struct halves *w, int i)
{
    const int *a = w->h[LO].a;
    int gone = i - w->k;

    if (w->live[LO] == 0
        || a[i] <= a[top(&w->h[LO], gone - 1)])
        put(w, LO, i);
    else
        put(w, HI, i);
    if (gone >= 0)
        w->live[w->side[gone]]--;
    if (w->live[LO] > w->live[HI] + 1)
        shift(w, LO, gone);
    else if (w->live[HI] > w->live[LO])
        shift(w, HI, gone);
}

/* The window's median: for odd k the top of the
   smaller half, for even k the mean of both tops. */
static double median(struct halves *w, int gone)
{
    const int *a = w->h[LO].a;
    int m = a[top(&w->h[LO], gone)];

    if (w->k % 2 == 1)
        return m;
    return (m + (double)a[top(&w->h[HI], gone)]) / 2;
}

/* Each heap gets room for 2n positions: every
   position is pushed once, and shifted at most once
   per slide, so no heap ever holds more. */
static void setup(struct halves *w, const int a[],
                  int n, int k)
{
    size_t cap = (size_t)(2 * n + 1);
    int s;

    for (s = 0; s < 2; s++) {
        w->h[s].a = a;
        w->h[s].at = malloc(cap * sizeof(int));
        w->h[s].n = 0;
        w->h[s].sign = s == LO ? 1 : -1;
        w->live[s] = 0;
    }
    w->side = malloc((size_t)(n + 1) * sizeof(int));
    w->k = k;
}

static void finish(struct halves *w)
{
    free(w->h[LO].at);
    free(w->h[HI].at);
    free(w->side);
}

/* out[j] = median of a[j .. j + k - 1] for every
   window of k values; returns how many windows. */
int window_medians(const int a[], int n, int k,
                   double out[])
{
    struct halves w;
    int i, m = 0;

    if (k < 1 || k > n)
        return 0;
    setup(&w, a, n, k);
    for (i = 0; i < n; i++) {
        slide(&w, i);
        if (i >= k - 1)
            out[m++] = median(&w, i - k);
    }
    finish(&w);
    return m;
}

static void show(const int a[], int n, int k)
{
    double out[16];
    int m = window_medians(a, n, k, out), j;

    printf("k = %d:", k);
    for (j = 0; j < m; j++)
        printf(" %.1f", out[j]);
    printf("\n");
}

int main(void)
{
    int a[] = {4, 2, 9, 7, 1, 6, 8};
    int n = (int)(sizeof a / sizeof a[0]);

    show(a, n, 4);
    show(a, n, 3);
    return 0;
}
```

</details>

```text id="lc480-out" output-of="window_median.c"
k = 4: 5.5 4.5 6.5 6.5
k = 3: 4.0 7.0 7.0 6.0 6.0
```

<SeeLink src="verify/see/window_median.c" output="lc480-out" label="Step through this in See" />

### Trace on our example {#lc480-trace}

The trace prints each heap in array order, with the top first. An entry `v@p` is the value $v$ at position $p$, and an `x` after it marks an entry that has left the window but is still inside the heap. It is worth opening the box and following along. We use $k = 4$.

The first four steps fill the window. At position 0 the value 4 enters, `lo` has no live value, so 4 goes to `lo`. At position 1 the value 2 is at most 4, so it goes to `lo` too, and now `lo` has 2 live values and `hi` has none. That is too unbalanced, so the top of `lo`, which is 4, shifts to `hi`. At position 2 the value 9 is larger than 2, so it goes to `hi`, which now has 2 live values against 1. The top of `hi`, which is 4, shifts back to `lo`. At position 3 the value 7 is larger than 4 and goes to `hi`. Both sides now have 2 values, the tops are 4 and 7, and the first median is $(4 + 7) / 2 = 5.5$.

At position 4 the value 1 enters and the value 4 leaves. Since 1 is at most 4, it goes to `lo`. The leaving 4 was in `lo`, so the live count of `lo` drops from 3 back to 2, but the entry 4@0 stays inside the heap, marked dead. It happens to be on top. When the median is read, `top` pops it, and the tops are 2 and 7, giving 4.5.

At position 5 the value 6 enters and the value 2 leaves. Now 6 is larger than 2, so 6 goes to `hi`, and the leaving 2 lowers the live count of `lo` to 1, while `hi` has 3. One shift is enough. The top of `hi`, which is 6, moves to `lo`. The dead entry 2@1 is now below 6 in `lo`, and it is never popped. The tops are 6 and 7, and the median is 6.5.

At position 6 the value 8 enters and the value 9 leaves. Since 8 is larger than 6, it goes to `hi`. The leaving 9 was in `hi`, so its side loses one live count, and the dead entry 9@2 stays deep inside `hi`. The counts are 2 and 2 again, the tops are still 6 and 7, and the median is 6.5. The final answer is 5.5, 4.5, 6.5, 6.5, as the program printed.

In this run the two dead entries that remain at the end were never touched. Lazy deletion only does work for a dead entry when it reaches a top.

<details><summary>Trace of the run</summary>

```text id="lc480-trace" output-of="trace_window_median.c"
k = 4 on [4 2 9 7 1 6 8]
== i = 0: a[0] = 4 comes in
   lo has no live value: 4 -> lo
   lo [4@0] live 1 | hi [] live 0
   balance: lo 1, hi 0: nothing to do
== i = 1: a[1] = 2 comes in
   2 <= 4 (largest of lo): 2 -> lo
   lo [4@0 2@1] live 2 | hi [] live 0
   balance: lo 2, hi 0: shift 4@0 from lo to hi
   lo [2@1] live 1 | hi [4@0] live 1
== i = 2: a[2] = 9 comes in
   9 > 2 (largest of lo): 9 -> hi
   lo [2@1] live 1 | hi [4@0 9@2] live 2
   balance: lo 1, hi 2: shift 4@0 from hi to lo
   lo [4@0 2@1] live 2 | hi [9@2] live 1
== i = 3: a[3] = 7 comes in
   7 > 4 (largest of lo): 7 -> hi
   lo [4@0 2@1] live 2 | hi [7@3 9@2] live 2
   balance: lo 2, hi 2: nothing to do
   median = (4 + 7) / 2 = 5.5
   lo [4@0 2@1] live 2 | hi [7@3 9@2] live 2
== i = 4: a[4] = 1 comes in, a[0] = 4 goes out
   1 <= 4 (largest of lo): 1 -> lo
   out 4@0 was in lo: its live count drops to 2, the entry waits in the heap
   lo [4@0x 2@1 1@4] live 2 | hi [7@3 9@2] live 2
   balance: lo 2, hi 2: nothing to do
   prune lo: 4@0 left the window, popped
   median = (2 + 7) / 2 = 4.5
   lo [2@1 1@4] live 2 | hi [7@3 9@2] live 2
== i = 5: a[5] = 6 comes in, a[1] = 2 goes out
   6 > 2 (largest of lo): 6 -> hi
   out 2@1 was in lo: its live count drops to 1, the entry waits in the heap
   lo [2@1x 1@4] live 1 | hi [6@5 9@2 7@3] live 3
   balance: lo 1, hi 3: shift 6@5 from hi to lo
   lo [6@5 1@4 2@1x] live 2 | hi [7@3 9@2] live 2
   median = (6 + 7) / 2 = 6.5
   lo [6@5 1@4 2@1x] live 2 | hi [7@3 9@2] live 2
== i = 6: a[6] = 8 comes in, a[2] = 9 goes out
   8 > 6 (largest of lo): 8 -> hi
   out 9@2 was in hi: its live count drops to 2, the entry waits in the heap
   lo [6@5 1@4 2@1x] live 2 | hi [7@3 9@2x 8@6] live 2
   balance: lo 2, hi 2: nothing to do
   median = (6 + 7) / 2 = 6.5
   lo [6@5 1@4 2@1x] live 2 | hi [7@3 9@2x 8@6] live 2
result: 5.5 4.5 6.5 6.5
```

</details>

<Quiz id="q2" />

### Cost and edge cases {#lc480-cost}

**Time.** We count heap operations. Every position is pushed once when it arrives. Each slide does at most one shift, which is one pop and one push, so over the whole run there are at most $n$ shifts. A dead entry is popped at most once, and every pop removes an entry that was pushed, so the number of pops never exceeds the number of pushes. In total there are at most $2n$ pushes and at most $2n$ pops. That also bounds the size of each heap by $2n$, so each operation costs $O(\log n)$. The total time is $\Theta(n \log n)$, independent of $k$. In our example there are 10 pushes (7 arrivals and 3 shifts) and 4 pops (the 3 shifts and 1 pruned dead top).

**Memory.** The heaps hold up to $2n$ positions in total, plus one array that remembers the side of each position, so the memory is $\Theta(n)$. The brute force needed only $\Theta(k)$. Lazy deletion is the reason for the difference: dead entries stay in the heaps until they surface. A balanced search tree could delete the leaving value directly and use $\Theta(k)$ memory with $O(\log k)$ per step, but C has no such tree in its library, so we would have to write it ourselves.

**Edge cases.**

- An empty array, or $k$ larger than $n$, has no window. The function returns 0 medians and does not touch the heaps. For $k = 2$ and the single value 5 the answer is empty.
- One value with $k = 1$ gives that value, 5.0. In general $k = 1$ makes every value its own median.
- $k = n$ gives exactly one window. For 1, 2, 3, 4, 5 with $k = 5$ the median is 3.0.
- All values equal, as in 2, 2, 2, 2 with $k = 2$, gives 2.0 each time. Ties go to `lo` because the test is "at most", and the balance rule is unaffected.
- A descending array such as 5, 4, 3, 2, 1 with $k = 2$ sends every new value to `lo` and forces a shift each time. The answer is 4.5, 3.5, 2.5, 1.5.
- Negative values need no special care. For $-3$, $-1$, $-2$ with $k = 3$ the median is $-2.0$.
- The mean of two integers can overflow. The values 2147483647 and 2147483647 add to more than an `int` can hold, and an integer division would also cut off the .5. The code converts one operand to `double` before adding, so the result for 2147483647, 2147483647 is 2147483647.0, and for $-2147483648$ and 2147483647 it is $-0.5$.

The random tester compares the program with the brute force on 40000 cases, 13628 of them with an even $k$ and 10000 over the whole range of `int`, and finds 0 differences.

> [!NOTE] Interview corner
> **What to say aloud.** "A window maximum has a deque, but a window median may need any value again, so nothing can be thrown away. I keep two heaps: the smaller half as a max-heap and the larger half as a min-heap, with the median at the tops. A new value goes to the smaller half if it is at most that heap's top. A leaving value cannot be removed from the middle of a heap, so I delete lazily: I lower the live count of its side and pop it when it reaches a top. The heaps store positions, so a dead entry is one with position at most $i - k$. One shift per slide keeps the halves balanced. The time is $O(n \log n)$ and the memory is $O(n)$."
>
> **Usual follow-ups.** The same two heaps with insertions only give the median of a stream, and then no deletion is needed. A balanced search tree or an order-statistic tree supports insert and delete in $O(\log k)$ with $O(k)$ memory. A sorted array of the window, updated with a binary search and a block move, costs $O(k)$ per slide, which is fine when $k$ is small. A heap that also stores each entry's slot allows a true deletion without dead entries. If the values lie in a small range, such as 0 to 100, a counting array gives the median in time that depends only on the range.
>
> **Classic mistakes.** Computing $(a + b) / 2$ in `int`, which overflows and truncates. Reading a top without first popping dead entries. Balancing by heap sizes instead of live counts. Comparing the new value with a dead top. Using the wrong prune bound when the new value is compared, since the leaving value still belongs to the old window at that moment. Forgetting that $k$ may be larger than $n$.

<Quiz id="q3" />

<Quiz id="q4" />

## Two halves and a live count {#lc480-close}

The median of a window can be read from the tops of two heaps when the smaller half and the larger half are kept apart. A value that leaves is deleted lazily by lowering a live count, and a shift of one top per slide keeps the two halves within one value of each other. Each position costs a constant number of heap operations, so the whole array takes $O(n \log n)$ time. Problems that ask for a rank in a moving window, such as the median or a percentile, can be handled with the same split. Try the program on the array with $k = 5$ and trace by hand which entries stay dead inside the heaps.
