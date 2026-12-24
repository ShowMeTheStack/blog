---
title: "Heaps 2: Kth Largest Element and K Closest Points"
slug: "heaps-problems-2"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two heap problems: finding the k-th largest value of an array, and finding the k points nearest the origin. Both keep only k candidates in a heap of size k."
tags: [data-structures, algorithms, interview-problems, heaps, c]
series: "Data Structures and Algorithms"
series_order: 94
teaches: [lc215-kth-largest-element-in-an-array, lc973-k-closest-points-to-origin]
mentions: [array-index-math, top-k-with-min-heap, k-way-merge]
prerequisites: [heaps-priority-queues-and-heapsort, heaps-problems-1]
merged_from: []
---

The [binary heap](/heaps-priority-queues-and-heapsort#binary-heap) keeps its extreme value at the root of an array, with the parent of index `i` at `(i - 1) / 2` and the children at `2i + 1` and `2i + 2`. [Sift up](/heaps-priority-queues-and-heapsort#sift-up) and [sift down](/heaps-priority-queues-and-heapsort#sift-down) restore the order in $O(\log n)$ time. The [previous chapter](/heaps-problems-1) kept the k largest values of a stream in a min-heap of size k, and the section on the [k largest with a min-heap](/heaps-priority-queues-and-heapsort#top-k) explains why the root of that heap is the value to beat.

The rule from there carries over to both problems of this chapter. A task that wants the k largest values needs a min-heap, and a task that wants the k smallest or k nearest needs a max-heap. In both cases the root is the weakest of the k kept items, and it is the one a better newcomer has to push out.

The first problem finds the k-th largest value of an array. The second problem mirrors it: it finds the k points of a plane that lie nearest the origin, so it keeps a max-heap ordered by distance.

## The k-th largest in an array {#lc215}

Practise it on LeetCode: 215. Kth Largest Element in an Array.

An array holds n integers, and k is a number from 1 to n. The task is to return the k-th largest value, counting repeated values separately, so the array 4 4 4 4 with k = 2 has the answer 4. Sorting solves it, but the problem asks for something faster.

Our example is the array 7 2 9 4 11 5 8 3 with k = 3. In sorted order from the largest the values are 11 9 8 7 5 4 3 2, so the 3rd largest value is 8.

### Brute force {#lc215-brute}

The direct method sorts a copy of the array from the largest value to the smallest and reads the element at position k - 1. The program below uses insertion sort, which costs $\Theta(n^2)$ time here. A good sort such as merge sort or heapsort brings this to $O(n \log n)$. In both cases the copy needs $\Theta(n)$ extra memory. Another direct method finds the maximum k times and removes it each time, which costs $O(nk)$.

All of these order far more than the question needs. For an array of 1000000 values and k = 10, a sort puts every value in its place, although only the ten largest matter.

<details><summary>Brute force program</summary>

```c title="kth_largest_brute.c"
#include <stdio.h>

/* Brute force: sort a copy of the array,
   largest first (insertion sort), read
   position k - 1. w holds n values. */
int kth_largest_brute(const int a[], int n,
                      int k, int w[])
{
    int i, j, v;
    for (i = 0; i < n; i++) {
        v = a[i];
        j = i;
        while (j > 0 && w[j - 1] < v) {
            w[j] = w[j - 1];
            j--;
        }
        w[j] = v;
    }
    return w[k - 1];
}

int main(void)
{
    int a[] = {7, 2, 9, 4, 11, 5, 8, 3};
    int w[8];
    printf("3rd largest: %d\n",
           kth_largest_brute(a, 8, 3, w));
    return 0;
}
```

```text output-of="kth_largest_brute.c"
3rd largest: 8
```

</details>

### The key observation {#lc215-idea}

The k-th largest value has exactly k - 1 values above it, so only the k largest values of the array can influence the answer. Everything smaller can be forgotten as soon as k better values are known.

The k best values so far are kept in a min-heap of size k. Its root is the smallest of them, which makes the root the k-th largest value seen so far. A new value that is not larger than the root cannot belong to the k largest, so it is ignored after one comparison. A larger value beats the root: it replaces the root and sinks to its place with a sift down, and the old root leaves the heap. After one pass the root is the k-th largest value of the whole array. An interviewer wants to hear exactly this: "only the top k matter, the weakest of them is the root of a min-heap, and anything below the root is irrelevant".

### The solution in C {#lc215-code}

The function receives a work array `h` with room for k values, which becomes the heap. The variable `m` is the current size of the heap, and the loop looks at the array values one by one. While `m < k`, the value is appended at position `m` and moved up with `sift_up`, so the heap grows to k values. After that, a value `a[i]` is compared with the root `h[0]`. A larger value is written over the root and `sift_down` moves it down until the min-heap order holds again. A value equal to the root changes nothing, so the strict comparison `>` is enough. At the end `h[0]` is the answer.

The helper functions are the min-heap versions of the operations from the chapter on heaps, and they appear in the full program below the listing.

```c id="lc215-core"
/* The k-th largest of a[0..n-1], k <= n.
   h is a work array for k values. */
int kth_largest(const int a[], int n, int k,
                int h[])
{
    int m = 0, i;
    for (i = 0; i < n; i++) {
        if (m < k) {
            h[m] = a[i];
            sift_up(h, m);
            m++;
        } else if (a[i] > h[0]) {
            h[0] = a[i];
            sift_down(h, m, 0);
        }
    }
    return h[0];
}
```

<details><summary>Full program</summary>

```c title="kth_largest.c"
#include <stdio.h>

/* Min-heap in h[0..m-1]: the parent of i is
   (i - 1) / 2, children 2i + 1 and 2i + 2. */
void sift_up(int h[], int i)
{
    int p, t;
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

void sift_down(int h[], int n, int i)
{
    int c, t;
    for (;;) {
        c = 2 * i + 1;
        if (c >= n)
            break;
        if (c + 1 < n && h[c + 1] < h[c])
            c++;
        if (h[i] <= h[c])
            break;
        t = h[i];
        h[i] = h[c];
        h[c] = t;
        i = c;
    }
}

/* The k-th largest of a[0..n-1], k <= n.
   h is a work array for k values. */
int kth_largest(const int a[], int n, int k,
                int h[])
{
    int m = 0, i;
    for (i = 0; i < n; i++) {
        if (m < k) {
            h[m] = a[i];
            sift_up(h, m);
            m++;
        } else if (a[i] > h[0]) {
            h[0] = a[i];
            sift_down(h, m, 0);
        }
    }
    return h[0];
}

int main(void)
{
    int a[] = {7, 2, 9, 4, 11, 5, 8, 3};
    int h[3];
    printf("3rd largest: %d\n",
           kth_largest(a, 8, 3, h));
    return 0;
}
```

</details>

```text id="lc215-out" output-of="kth_largest.c"
3rd largest: 8
```

### Trace on our example {#lc215-trace}

The heap holds three values, so it is full after the first three array values. The first three values 7, 2 and 9 are pushed, and the heap in array order is 2 7 9 with the smallest value 2 at the root. The value 4 is larger than the root 2, so it replaces the root and the heap becomes 4 7 9. The value 11 beats the root 4, and after the sift down the root is 7, with 11 and 9 below it. The value 5 is not larger than the root 7, so it is ignored. The value 8 beats 7, replaces it, and the root becomes 8. The last value 3 is not larger than 8 and is ignored as well. The heap holds 11, 9 and 8, the three largest values, and its root 8 is the third largest. Three values entered by replacing the root (4, 11 and 8), and two values were ignored (5 and 3).

<details><summary>Trace of the run</summary>

```text id="lc215-trace" output-of="kth_largest_trace.c"
i 0, a[i] 7: heap not full, push; heap [7], m 1
i 1, a[i] 2: heap not full, push; heap [2 7], m 2
i 2, a[i] 9: heap not full, push; heap [2 7 9], m 3
i 3, a[i] 4: 4 > root 2, replace the root; heap [4 7 9], m 3
i 4, a[i] 11: 11 > root 4, replace the root; heap [7 11 9], m 3
i 5, a[i] 5: 5 <= root 7, ignore; heap [7 11 9], m 3
i 6, a[i] 8: 8 > root 7, replace the root; heap [8 11 9], m 3
i 7, a[i] 3: 3 <= root 8, ignore; heap [8 11 9], m 3
answer: root 8
```

</details>

### Cost and edge cases {#lc215-cost}

A value that is ignored costs one comparison. A push or a replacement moves one value along one path of the heap, and a heap of size k has height $\lfloor \log_2 k \rfloor$, so it costs $O(\log k)$. The first k values cost $O(k \log k)$ in total, and each of the other $n - k$ values costs one comparison plus at most $O(\log k)$ for the sift down. The total time is $O(n \log k)$. The heap is the only extra memory, so the space is $O(k)$.

For n = 1000000 and k = 10 the heap height is 3, so no value moves down more than 3 levels. Sorting the same array needs about $n \log_2 n$, which is 20 million comparisons, while the heap needs about one million comparisons and a few swaps. When k is close to n the heap is as large as the array, and sorting is just as good. The k-th largest is also the $(n - k + 1)$-th smallest, so a max-heap of size $n - k + 1$ is an alternative for large k.

Edge cases:

- k = 1: the heap has one value, the maximum. With k = n the answer is the minimum, and the 5 values 1 2 3 4 5 with k = 5 give 1.
- Repeated values count separately: 4 4 4 4 with k = 2 gives 4.
- Negative values work without change, and so do the smallest and largest `int`, because the program only compares values and never subtracts or adds them. The array -3 -1 -7 -1 with k = 2 gives -1.
- A one-element array has only k = 1, and the answer is that element. An empty array has no answer, and the problem excludes it with $k \ge 1$.

> [!NOTE] Interview corner
> **What to say aloud.** "Sorting costs $O(n \log n)$, but only the k largest values matter. I keep them in a min-heap of size k. Its root is the weakest of the top k, so a value that is not larger than the root is ignored, and a larger one replaces it. That is $O(n \log k)$ time and $O(k)$ memory."
>
> **Usual follow-ups.** Quickselect finds the k-th largest in $O(n)$ average time, and it changes the array order. The k-th smallest uses the mirror image, a max-heap of size k. If the data is too large for memory and arrives as a stream, the heap solution still works, because it reads each value once. For k close to n, use the mirror image with the smaller side.
>
> **Classic mistakes.** Using a max-heap of size k, whose root is the largest of the kept values and not the answer; pushing all n values into a heap, which costs $O(n \log n)$ and $O(n)$ memory; and forgetting the sift down after replacing the root, which leaves the heap order broken.

<Quiz id="q1" />

<Quiz id="q2" />

## The k points nearest the origin {#lc973}

Practise it on LeetCode: 973. K Closest Points to Origin.

There are n points in the plane, each with integer coordinates (x, y), and k is a number from 1 to n. The task is to return the k points that lie nearest the origin (0, 0) by straight-line distance, nearest first. Points with equal distance may come in any order.

Our example has the seven points (3, 3), (5, -1), (-2, 4), (1, 1), (6, 0), (-1, 2) and (2, -2), with k = 3. The squared distances $x^2 + y^2$ are 18, 26, 20, 2, 36, 5 and 8. The three smallest are 2, 5 and 8, so the answer is (1, 1), (-1, 2) and (2, -2).

### Brute force {#lc973-brute}

The direct method sorts a copy of all n points by distance and takes the first k. The program below uses insertion sort, which costs $\Theta(n^2)$ time, and a good sort gives $O(n \log n)$. The copy needs $\Theta(n)$ memory. The whole order of the n points is computed although the answer needs only k of them.

<details><summary>Brute force program</summary>

```c title="k_closest_brute.c"
#include <stdio.h>

struct point {
    int x;
    int y;
};

int d2(struct point p)
{
    return p.x * p.x + p.y * p.y;
}

/* Brute force: sort a copy of all n points
   by distance (insertion sort), take the
   first k. w has room for n points. */
void k_closest_brute(const struct point p[],
                     int n, int k,
                     struct point out[],
                     struct point w[])
{
    int i, j;
    struct point v;
    for (i = 0; i < n; i++) {
        v = p[i];
        j = i;
        while (j > 0 &&
               d2(w[j - 1]) > d2(v)) {
            w[j] = w[j - 1];
            j--;
        }
        w[j] = v;
    }
    for (i = 0; i < k; i++)
        out[i] = w[i];
}

int main(void)
{
    struct point p[] = {{3, 3}, {5, -1}, {-2, 4}, {1, 1},
                        {6, 0}, {-1, 2}, {2, -2}};
    struct point out[3], w[7];
    int i;
    k_closest_brute(p, 7, 3, out, w);
    for (i = 0; i < 3; i++)
        printf("(%d, %d) distance squared %d\n",
               out[i].x, out[i].y, d2(out[i]));
    return 0;
}
```

```text output-of="k_closest_brute.c"
(1, 1) distance squared 2
(-1, 2) distance squared 5
(2, -2) distance squared 8
```

</details>

### The key observation {#lc973-idea}

There are two ideas. First, the distance $\sqrt{x^2 + y^2}$ and the squared distance $x^2 + y^2$ order the points in the same way, because the square root grows with its argument. The program compares squared distances, which are integers, so it needs no square root and no floating-point rounding.

Second, the best points here are the ones with the smallest distance, so the kept points live in a max-heap of size k ordered by squared distance. The root is the farthest of the k kept points, and it is the one a closer newcomer has to beat. A point whose squared distance is not smaller than the root is ignored. A closer point replaces the root and sinks with a sift down. This is the mirror image of the first problem.

### The solution in C {#lc973-code}

The function receives the points `p` and writes the answer into `out`, which first serves as the heap. The helper `d2` returns the squared distance of a point, and the helpers `sift_up` and `sift_down` are the max-heap versions of the heap operations, ordered by `d2`. Their code is in the full program below the listing. The first loop is the same as in the first problem: the first k points are pushed, and a later point replaces the root when `d2(p[i]) < d2(out[0])`.

The second loop sorts the k kept points, so the answer comes out nearest first. It is the second phase of heapsort. The root of the max-heap is the farthest point, so it is swapped with the last place of the heap, the heap shrinks by one, and `sift_down` restores the order. When the heap has shrunk to one point, that point is the nearest, and it already sits at position 0.

```c id="lc973-keep"
/* Puts the k points nearest the origin into
   out[0..k-1], nearest first. 1 <= k <= n. */
void k_closest(const struct point p[],
               int n, int k,
               struct point out[])
{
    int m = 0, i;
    struct point t;
    for (i = 0; i < n; i++) {
        if (m < k) {
            out[m] = p[i];
            sift_up(out, m);
            m++;
        } else if (d2(p[i]) < d2(out[0])) {
            out[0] = p[i];
            sift_down(out, m, 0);
        }
    }
```

The second part sorts the kept points, nearest first.

```c id="lc973-sort"
    while (m > 1) {
        m--;
        t = out[0];
        out[0] = out[m];
        out[m] = t;
        sift_down(out, m, 0);
    }
}
```

<details><summary>Full program</summary>

```c title="k_closest.c"
#include <stdio.h>

struct point {
    int x;
    int y;
};

/* squared distance: no sqrt needed */
int d2(struct point p)
{
    return p.x * p.x + p.y * p.y;
}

/* Max-heap by d2: the farthest kept point
   is the root. */
void sift_up(struct point h[], int i)
{
    int p;
    struct point t;
    while (i > 0) {
        p = (i - 1) / 2;
        if (d2(h[p]) >= d2(h[i]))
            break;
        t = h[p];
        h[p] = h[i];
        h[i] = t;
        i = p;
    }
}

void sift_down(struct point h[],
               int n, int i)
{
    int c;
    struct point t;
    for (;;) {
        c = 2 * i + 1;
        if (c >= n)
            break;
        if (c + 1 < n &&
            d2(h[c + 1]) > d2(h[c]))
            c++;
        if (d2(h[i]) >= d2(h[c]))
            break;
        t = h[i];
        h[i] = h[c];
        h[c] = t;
        i = c;
    }
}

/* Puts the k points nearest the origin into
   out[0..k-1], nearest first. 1 <= k <= n. */
void k_closest(const struct point p[],
               int n, int k,
               struct point out[])
{
    int m = 0, i;
    struct point t;
    for (i = 0; i < n; i++) {
        if (m < k) {
            out[m] = p[i];
            sift_up(out, m);
            m++;
        } else if (d2(p[i]) < d2(out[0])) {
            out[0] = p[i];
            sift_down(out, m, 0);
        }
    }
    while (m > 1) {
        m--;
        t = out[0];
        out[0] = out[m];
        out[m] = t;
        sift_down(out, m, 0);
    }
}

int main(void)
{
    struct point p[] = {{3, 3}, {5, -1}, {-2, 4}, {1, 1},
                        {6, 0}, {-1, 2}, {2, -2}};
    struct point out[3];
    int i;
    k_closest(p, 7, 3, out);
    for (i = 0; i < 3; i++)
        printf("(%d, %d) distance squared %d\n",
               out[i].x, out[i].y, d2(out[i]));
    return 0;
}
```

</details>

```text id="lc973-out" output-of="k_closest.c"
(1, 1) distance squared 2
(-1, 2) distance squared 5
(2, -2) distance squared 8
```

<SeeLink src="verify/see/k_closest.c" output="lc973-out" label="Step through this in See" />

### Trace on our example {#lc973-trace}

After two points the heap holds the squared distances 26 and 18, and after the third point (-2, 4) it holds 26 18 20 with the farthest, 26, at the root. The point (1, 1) has squared distance 2, which is smaller than 26, so it replaces the root and the heap becomes 20 18 2. The point (6, 0) has squared distance 36, which is not smaller than 20, so it is ignored. The point (-1, 2) with squared distance 5 beats the root 20, and the heap becomes 18 5 2. The last point (2, -2) with squared distance 8 beats the root 18, and the heap becomes 8 5 2. The three kept points are the three nearest.

The final loop then moves the root, the point (2, -2) with squared distance 8, to the last place, and the heap of two points has 5 at the root. The next move puts (-1, 2) with squared distance 5 in place 1. The point (1, 1) stays at position 0, and the output reads (1, 1), (-1, 2), (2, -2).

<details><summary>Trace of the run</summary>

```text id="lc973-trace" output-of="k_closest_trace.c"
i 0, point (3, 3), d2 18: heap not full, push; heap [18], m 1
i 1, point (5, -1), d2 26: heap not full, push; heap [26 18], m 2
i 2, point (-2, 4), d2 20: heap not full, push; heap [26 18 20], m 3
i 3, point (1, 1), d2 2: 2 < root 26, replace the root; heap [20 18 2], m 3
i 4, point (6, 0), d2 36: 36 >= root 20, ignore; heap [20 18 2], m 3
i 5, point (-1, 2), d2 5: 5 < root 20, replace the root; heap [18 5 2], m 3
i 6, point (2, -2), d2 8: 8 < root 18, replace the root; heap [8 5 2], m 3
move the root (2, -2), d2 8, to place 2; heap [5 2], m 2
move the root (-1, 2), d2 5, to place 1; heap [2], m 1
nearest first: (1, 1) (-1, 2) (2, -2)
```

</details>

### Cost and edge cases {#lc973-cost}

Each point costs one computation of `d2` and one comparison, and a point that enters the heap costs $O(\log k)$ for the sift. The first loop takes $O(n \log k)$ time, and the final sort of the k kept points takes $O(k \log k)$, which is at most $O(n \log k)$ because $k \le n$. The memory is $O(k)$ besides the output.

The squared distance must fit in an `int`. With coordinates up to 32767 in absolute value, the largest squared distance is $2 \cdot 32767^2 = 2147352578$, which is below the largest `int`. For larger coordinates the squares need a wider type.

Edge cases:

- k = n: every point is kept, and the result is the full list sorted by distance.
- k = 1: the heap has one point, the nearest.
- Points with equal distance at the boundary: the points (0, 1) and (1, 0) are equally far, and either can fill the last place. The comparison `<` keeps the first one that arrived.
- Duplicate points, and the origin itself with squared distance 0, need no special treatment.
- Negative coordinates work, because squaring removes the sign.

> [!NOTE] Interview corner
> **What to say aloud.** "The k nearest points are the k smallest distances, so I keep a max-heap of size k by distance. Its root is the farthest kept point, the one to beat. I compare squared distances, so there is no square root and no floating point. The time is $O(n \log k)$ and the memory is $O(k)$, and I would check that $x \cdot x + y \cdot y$ fits in an `int`."
>
> **Usual follow-ups.** Nearest to a point (a, b) instead of the origin: subtract (a, b) from every point first. Many queries with different k on the same points: sort once by distance and answer each query from the prefix. An average $O(n)$ solution uses quickselect on the distances.
>
> **Classic mistakes.** Using a min-heap, whose root is the nearest point and not the one to beat; computing the distance with `sqrt` and doubles, which adds rounding for no gain; letting $x \cdot x$ overflow for large coordinates; and storing only the distance in the heap, which loses the point that belongs to it.

<Quiz id="q3" />

<Quiz id="q4" />

<Quiz id="q5" />

## Which way the heap points {#directions}

Both problems keep k candidates and read one number, the root, to decide about each newcomer. The array problem wants the largest values, so the weakest candidate is the smallest one, and the heap is a min-heap. The point problem wants the smallest distances, so the weakest candidate is the farthest one, and the heap is a max-heap. In both cases the heap has size k, so each of the n items costs $O(\log k)$ at most, and the memory is $O(k)$.

As a last exercise, sort an array in which every element lies at most k places from its sorted place. A min-heap of size k + 1 does it: push the first k + 1 elements, then repeatedly remove the root into the output and push the next element. Then try the k-th smallest value of an array with a max-heap of size k.
