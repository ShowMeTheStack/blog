---
title: "Heaps, Round 2, 8: Running Median with Two Heaps"
slug: "heaps-problems-8"
date: "2026-12-24"
updated: "2026-12-24"
description: "Reporting the median after every value of a stream with two heaps: a max-heap for the smaller half and a min-heap for the larger half."
tags: [data-structures, algorithms, interview-problems, heaps, c]
series: "Data Structures and Algorithms"
series_order: 275
teaches: [lc295-find-median-from-data-stream]
mentions: [top-k-with-min-heap, median-with-two-heaps]
prerequisites: [heaps-priority-queues-and-heapsort, heaps-problems-7]
merged_from: []
---

A heap gives fast access to the largest or the smallest of a changing collection. The chapter on [heaps and priority queues](/heaps-priority-queues-and-heapsort) built the structure, and its section on [problems that heaps solve](/heaps-priority-queues-and-heapsort#patterns) outlined the [median of a stream](/heaps-priority-queues-and-heapsort#median). The earlier problem chapters used one heap at a time, for example a heap of size k for the [k largest values](/heaps-priority-queues-and-heapsort#top-k), and the [previous chapter](/heaps-problems-7) merged sorted lists with a heap of list heads.

This chapter has one problem, and it uses two heaps together. Values arrive one at a time, and after each value the median of everything seen so far has to be reported. A heap alone reaches only one end of the data, while the median sits in the middle. Two heaps that face each other reach the middle from both sides.

## The running median of a stream {#lc295}

Practise it on LeetCode: 295. Find Median from Data Stream.

Values arrive one at a time. After each value, report the median of all values received so far: the middle value when the count is odd, and the average of the two middle values when the count is even. For example, the values 2, 6, 8, 10 have the median $(6 + 8)/2 = 7.0$. The program offers two operations, `median_add` to receive a value and `median_get` to read the current median, and `median_get` is called only after at least one value has been added.

Our example stream is 6, 10, 2, 8, 4, 12. After 6 the median is 6.0. After 10 the two values 6 and 10 are the middle ones, so the median is 8.0. After 2 the sorted values are 2, 6, 10 and the median is 6.0. The program output below gives all six medians.

### Brute force {#lc295-brute}

The direct method keeps all values in one sorted array. A new value is inserted by shifting every larger value one place to the right, which is one step of insertion sort, and the median is read from the middle of the array in constant time. The insertion of the $i$-th value shifts up to $i$ entries, so $n$ values cost about $n^2/2$ shifts in total. For 100,000 values that is about 5,000,000,000 shifts. Sorting the whole array again after every value is worse, at $O(n \log n)$ per value.

<details><summary>Brute force program</summary>

```c title="median_stream_brute.c"
#include <stdio.h>

#define MAXV 128

/* Brute force: keep all values in a sorted
   array (insertion sort); the median is read
   from the middle. */
struct mb {
    int a[MAXV];
    int n;
};

void mb_init(struct mb *s)
{
    s->n = 0;
}

void mb_add(struct mb *s, int x)
{
    int i = s->n;
    while (i > 0 && s->a[i - 1] > x) {
        s->a[i] = s->a[i - 1];
        i--;
    }
    s->a[i] = x;
    s->n++;
}

double mb_get(const struct mb *s)
{
    int n = s->n;
    if (n % 2 == 1)
        return s->a[n / 2];
    return ((double)s->a[n / 2 - 1] + s->a[n / 2]) / 2.0;
}

int main(void)
{
    struct mb s;
    int in[] = {6, 10, 2, 8, 4, 12};
    int i;
    mb_init(&s);
    for (i = 0; i < 6; i++) {
        mb_add(&s, in[i]);
        printf("add %d: median %.1f\n", in[i], mb_get(&s));
    }
    return 0;
}
```

```text output-of="median_stream_brute.c"
add 6: median 6.0
add 10: median 8.0
add 2: median 6.0
add 8: median 7.0
add 4: median 6.0
add 12: median 7.0
```

</details>

### The key observation {#lc295-idea}

The median is the border between the smaller half of the values and the larger half. To read the border quickly, keep each half in the kind of heap that exposes the border value:

- `lo` is a max-heap holding the smaller half. Its root is the largest of the small values.
- `hi` is a min-heap holding the larger half. Its root is the smallest of the large values.

Two rules hold after every added value. First, every value in `lo` is at most every value in `hi`. Second, the sizes are equal, or `lo` has exactly one more value than `hi`. With these rules the median is at the roots: when `lo` is bigger the median is the root of `lo`, and when the sizes are equal it is the average of the two roots.

The rules are kept by three moves for each new value $x$:

1. Push $x$ into `lo`.
2. Pop the largest value of `lo` and push it into `hi`. The value that crosses is the border value of the enlarged lower half, so the first rule holds again, and $x$ has landed in the correct half whichever half it belongs to.
3. If `hi` now has more values than `lo`, pop the smallest value of `hi` and push it back into `lo`.

The first two moves move one value across and the third moves at most one value back, so the sizes change by at most one and the second rule is restored. The code needs no comparison of $x$ with the roots.

This idea applies when the values arrive one at a time and the median has to be known after each one. If all values are given at once, sorting them once is enough, and if the values come from a small known range, counting how often each value occurs is simpler than two heaps.

<Quiz id="q1" />

### The solution in C {#lc295-code}

The program keeps the two heaps in one structure, `struct median`, with an array and a size for each. `max_push` and `max_pop` are the heap operations from the [heap chapter](/heaps-priority-queues-and-heapsort#sift-up), and `min_push` and `min_pop` are the same functions with the three comparisons turned round. Both are in the Full program box. The two functions below carry the idea. `median_add` is the three moves written as code, and `median_get` reads the median from the roots.

```c id="lc295-core"
/* The new value goes through lo into hi, and if
   hi got bigger than lo, its smallest comes back. */
void median_add(struct median *m, int x)
{
    int t;
    max_push(m->lo, &m->nlo, x);
    t = max_pop(m->lo, &m->nlo);
    min_push(m->hi, &m->nhi, t);
    if (m->nhi > m->nlo) {
        t = min_pop(m->hi, &m->nhi);
        max_push(m->lo, &m->nlo, t);
    }
}

/* the median of the values added so far
   (at least one) */
double median_get(const struct median *m)
{
    if (m->nlo > m->nhi)
        return m->lo[0];
    return ((double)m->lo[0] + m->hi[0]) / 2.0;
}
```

<details><summary>Full program</summary>

```c title="median_stream.c"
#include <stdio.h>

#define HALF 64

/* lo is a max-heap holding the smaller half of
   the values, hi a min-heap holding the larger
   half. Always nlo == nhi or nlo == nhi + 1. */
struct median {
    int lo[HALF];
    int nlo;
    int hi[HALF];
    int nhi;
};

void max_push(int h[], int *n, int x)
{
    int i = (*n)++, p, t;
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

int max_pop(int h[], int *n)
{
    int top = h[0], i = 0, c, t;
    h[0] = h[--(*n)];
    for (;;) {
        c = 2 * i + 1;
        if (c >= *n)
            break;
        if (c + 1 < *n && h[c + 1] > h[c])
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

/* the same two functions for a min-heap: only
   the three comparisons are turned round */
void min_push(int h[], int *n, int x)
{
    int i = (*n)++, p, t;
    h[i] = x;
    while (i > 0) {
        p = (i - 1) / 2;
        if (h[p] <= h[i])
            break;
        t = h[p];
        h[p] = h[i];
        h[i] = t;
        i = p;
    }
}

int min_pop(int h[], int *n)
{
    int top = h[0], i = 0, c, t;
    h[0] = h[--(*n)];
    for (;;) {
        c = 2 * i + 1;
        if (c >= *n)
            break;
        if (c + 1 < *n && h[c + 1] < h[c])
            c++;
        if (h[i] <= h[c])
            break;
        t = h[i];
        h[i] = h[c];
        h[c] = t;
        i = c;
    }
    return top;
}

void median_init(struct median *m)
{
    m->nlo = 0;
    m->nhi = 0;
}

/* The new value goes through lo into hi, and if
   hi got bigger than lo, its smallest comes back. */
void median_add(struct median *m, int x)
{
    int t;
    max_push(m->lo, &m->nlo, x);
    t = max_pop(m->lo, &m->nlo);
    min_push(m->hi, &m->nhi, t);
    if (m->nhi > m->nlo) {
        t = min_pop(m->hi, &m->nhi);
        max_push(m->lo, &m->nlo, t);
    }
}

/* the median of the values added so far
   (at least one) */
double median_get(const struct median *m)
{
    if (m->nlo > m->nhi)
        return m->lo[0];
    return ((double)m->lo[0] + m->hi[0]) / 2.0;
}

int main(void)
{
    struct median m;
    int in[] = {6, 10, 2, 8, 4, 12};
    int i;
    median_init(&m);
    for (i = 0; i < 6; i++) {
        median_add(&m, in[i]);
        printf("add %d: median %.1f\n", in[i], median_get(&m));
    }
    return 0;
}
```

</details>

```text id="lc295-out" output-of="median_stream.c"
add 6: median 6.0
add 10: median 8.0
add 2: median 6.0
add 8: median 7.0
add 4: median 6.0
add 12: median 7.0
```

<SeeLink src="verify/see/median_stream.c" output="lc295-out" label="Step through this in See" />

### Trace on our example {#lc295-trace}

The trace shows both heaps as arrays, with the root first. In the first run of the three moves, the value 6 is pushed into `lo`, which gives `lo` = [6]. It is popped at once and pushed into `hi`, so `hi` has one value and `lo` none. The third move sees that `hi` is bigger, so 6 returns to `lo`. Now `lo` has one value, `hi` has none, and the median is the root of `lo`, which is 6.

The value 10 goes into `lo` and is the largest there, so it is popped and pushed into `hi`. Now each heap has one value and no move back is needed. The sizes are equal, and the median is $(6 + 10)/2 = 8.0$.

The value 2 shows the third move at work. After the push `lo` holds 6 and 2, and 6 is popped and pushed into `hi`, which then holds 6 and 10. This makes `hi` bigger than `lo`, which holds only the 2. The smallest of `hi`, which is 6, moves back to `lo`. The halves are now 2, 6 and 10, with `lo` = [6 2] and `hi` = [10], and the median is 6.

The value 8 is pushed into `lo` and is the largest there, so it crosses into `hi`. Now `lo` = [6 2] and `hi` = [8 10], the sizes are equal, and the median is $(6 + 8)/2 = 7.0$.

The value 4 enters `lo`, and the largest of `lo` is now 6, so 6 crosses into `hi`. This makes `hi` bigger again, and the smallest of `hi`, 6, moves back. The result is `lo` = [6 2 4] and `hi` = [8 10], with the median 6. The last value, 12, crosses straight from `lo` into `hi`, and the sizes are three and three. The median is $(6 + 8)/2 = 7.0$, as in the output above.

In several steps the same value, 6, goes into `hi` and comes back. This is the normal behaviour of the three moves when the new value belongs to the lower half. The detour costs two extra heap operations and keeps the code free of cases.

<details><summary>Trace of the run</summary>

```text id="lc295-trace" output-of="median_stream_trace.c"
add 6:
  push 6 into lo: lo [6]
  pop the biggest of lo, t 6: lo []
  push 6 into hi: hi [6]
  hi has more than lo, move its smallest 6 back to lo
  lo [6] nlo 1, hi [] nhi 0, lo is bigger, median is lo[0] = 6
add 10:
  push 10 into lo: lo [10 6]
  pop the biggest of lo, t 10: lo [6]
  push 10 into hi: hi [10]
  sizes are fine, nothing moves back
  lo [6] nlo 1, hi [10] nhi 1, sizes equal, median is (6 + 10) / 2 = 8.0
add 2:
  push 2 into lo: lo [6 2]
  pop the biggest of lo, t 6: lo [2]
  push 6 into hi: hi [6 10]
  hi has more than lo, move its smallest 6 back to lo
  lo [6 2] nlo 2, hi [10] nhi 1, lo is bigger, median is lo[0] = 6
add 8:
  push 8 into lo: lo [8 2 6]
  pop the biggest of lo, t 8: lo [6 2]
  push 8 into hi: hi [8 10]
  sizes are fine, nothing moves back
  lo [6 2] nlo 2, hi [8 10] nhi 2, sizes equal, median is (6 + 8) / 2 = 7.0
add 4:
  push 4 into lo: lo [6 2 4]
  pop the biggest of lo, t 6: lo [4 2]
  push 6 into hi: hi [6 10 8]
  hi has more than lo, move its smallest 6 back to lo
  lo [6 2 4] nlo 3, hi [8 10] nhi 2, lo is bigger, median is lo[0] = 6
add 12:
  push 12 into lo: lo [12 6 4 2]
  pop the biggest of lo, t 12: lo [6 2 4]
  push 12 into hi: hi [8 10 12]
  sizes are fine, nothing moves back
  lo [6 2 4] nlo 3, hi [8 10 12] nhi 3, sizes equal, median is (6 + 8) / 2 = 7.0
```

</details>

<Quiz id="q2" />

### Cost and edge cases {#lc295-cost}

**Time.** One call to `median_add` does at most five heap operations: a push and a pop on `lo`, a push on `hi`, and in some calls a pop on `hi` and a push on `lo`. Each heap holds at most about half of the values, and a heap operation walks along one root-to-leaf path, so each costs $O(\log n)$. Hence one add costs $O(\log n)$ and the whole stream costs $O(n \log n)$. Reading the median looks at the roots only and costs $O(1)$. For 100,000 values $\log_2 n$ is about 17, so one add takes about 85 steps and the whole stream about 8,500,000, which compares with about 5,000,000,000 shifts for the sorted array.

**Space.** Every value is stored once, so the memory is $O(n)$. The program fixes the size of each heap at 64 values to keep the listing short, and real code would size the arrays by $n$.

**Edge cases.**

- One value: the first add leaves it in `lo`, and the median is that value.
- Equal values, such as 4, 4, 4, 4, 4: all comparisons are ties, the halves split arbitrarily, and every median is 4.0.
- Increasing or decreasing streams, such as 1, 2, 3, 4, 5, 6, 7 with the medians 1.0, 1.5, 2.0, 2.5, 3.0, 3.5, 4.0: each new value is the largest or the smallest so far, and values cross the border all the time. The result is still correct.
- Negative values need no special handling: the stream $-1$, $-2$, $-3$, $-4$ has the medians $-1.0$, $-1.5$, $-2.0$, $-2.5$.
- Overflow: for the two values $-2147483648$ and $2147483647$ the sum does not fit in an `int`. `median_get` converts the first root to `double` before the addition, so the median is $-0.5$.
- An empty stream has no median, so `median_get` must be called after at least one add. Reading `lo[0]` of an empty heap gives garbage.

The program was also compared with the sorted-array method on 30,000 random streams, with the two heap rules checked after every add, and it agreed every time.

> [!NOTE] Interview corner
> **What to say aloud.** "I keep the smaller half in a max-heap and the larger half in a min-heap. Every value of the lower heap is at most every value of the upper heap, and the lower heap has the same number of values or one more. Then the median is at the roots. To add a value I push it into the lower heap, move the lower heap's largest into the upper heap, and if the upper heap became bigger I move its smallest back. Adding costs $O(\log n)$, reading the median costs $O(1)$, and the memory is $O(n)$."
>
> **Usual follow-ups.** All values lie between 0 and 100: keep a count for each value and walk to the middle, with no heap. A sliding window: old values must leave, which needs lazy deletion (mark the value as removed and discard it when it reaches a root) or a balanced search tree. A percentile other than the median: keep the heap sizes in the matching ratio. The version that compares $x$ with the root of `lo` first and pushes into the correct heap directly: it costs the same and has more cases. Removing an arbitrary value: a heap cannot do this quickly.
>
> **Classic mistakes.** Using a min-heap for the smaller half. Letting `hi` grow bigger than `lo`, or pushing $x$ without moving the border value. Taking the average with integer division, where 7 / 2 gives 3. Adding the two roots in `int`, which can overflow. Copying `max_pop` into `min_pop` without turning all three comparisons round.

<Quiz id="q3" />

## The border between two halves {#closing}

The median of a stream is the border between a smaller half and a larger half. A max-heap holds the smaller half, a min-heap holds the larger half, and the sizes differ by at most one, so the median is read from the roots. Each new value goes through three moves that keep both rules without any comparison on the value. An add costs $O(\log n)$, a read costs $O(1)$, and the sorted-array method costs about $n^2/2$ shifts for $n$ values.

<Quiz id="q4" />
