---
title: "Heaps 1: Smashing the Heaviest Stones and Kth Largest as Data Arrives"
slug: "heaps-problems-1"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two heap problems: smashing the two heaviest stones again and again, and reporting the k-th largest value after every number of a stream."
tags: [data-structures, algorithms, interview-problems, heaps, c]
series: "Data Structures and Algorithms"
series_order: 93
teaches: [lc1046-last-stone-weight, lc703-kth-largest-element-in-a-stream]
mentions: [binary-heap, shape-property, heap-order-property, array-index-math]
prerequisites: [heaps-priority-queues-and-heapsort]
merged_from: []
---

A [heap](/heaps-priority-queues-and-heapsort#binary-heap) keeps the most extreme value of a changing collection at the front. It is stored in an array: the parent of index `i` is `(i - 1) / 2` and the children are `2i + 1` and `2i + 2`. A new value is added at the end and moved up with [sift up](/heaps-priority-queues-and-heapsort#sift-up). The root is removed by moving the last value to the front and pushing it down with [sift down](/heaps-priority-queues-and-heapsort#sift-down). Each of these takes $O(\log n)$ time, while reading the root takes constant time.

This chapter solves two problems with that structure. The first uses a max-heap inside the input array to find the two heaviest stones in every round. The second uses a min-heap of limited size to follow the k-th largest value of a stream.

## How to recognise this pattern {#recognise}

Several signs in a problem statement point to a heap.

- The task asks again and again for the largest or the smallest item of a collection, and the collection changes between the questions.
- The answer is the k-th largest or k-th smallest item, or the k best items, of data that arrives over time or is too big to sort.
- Items have priorities, and the next item to process is always the one with the best priority.
- The statement describes a repeated step of the form "take the two (or the k) extreme items, combine them, put the result back".

The first design decision is the direction of the heap. A task that repeatedly removes the maximum needs a max-heap. A task that keeps the k largest values needs a min-heap, because the item that must be thrown out when a better one arrives is the smallest of the kept values, and that is the root of a min-heap.

A heap is the wrong tool when the whole data is sorted once and only read afterwards, because sorting is simpler. It is also the wrong tool when the questions are about arbitrary values, such as "is 17 present?" or "how many values lie between 5 and 9?", because a heap orders only the root and cannot search.

## Smash the two heaviest stones {#lc1046}

Practise it on LeetCode: 1046. Last Stone Weight.

A pile holds stones with positive integer weights. In every round the two heaviest stones are taken out, with weights $x \ge y$. If $x = y$ both stones are destroyed. Otherwise the stone of weight $x - y$ goes back into the pile. The game stops when at most one stone is left, and the answer is the weight of that stone, or 0 if no stone is left.

Take the pile 6 3 9 4 7 2. The two heaviest stones are 9 and 7. They leave a stone of weight 2, so the pile has 5 stones after the first round, and the game continues until one stone of weight 1 remains.

### Brute force {#lc1046-brute}

The direct method scans the whole pile in every round to find the two heaviest stones. The scan visits every position, so a round costs $\Theta(n)$ time. Every round removes at least one stone, so there are at most $n - 1$ rounds, and the total is $O(n^2)$. For 1000 stones this is about 1000 rounds of 1000 looks, roughly a million operations. The program below marks destroyed stones with weight 0 and returns the same answer as the heap solution.

<details><summary>Brute force program</summary>

```c title="last_stone_brute.c"
#include <stdio.h>

/* Brute force: every round scans the whole array
   for the two heaviest stones. Weights of
   destroyed stones are set to 0. */
int last_stone_brute(int a[], int n)
{
    int i, b1, b2, x, y;
    for (;;) {
        b1 = -1;
        b2 = -1;
        for (i = 0; i < n; i++) {
            if (a[i] == 0)
                continue;
            if (b1 < 0 || a[i] > a[b1]) {
                b2 = b1;
                b1 = i;
            } else if (b2 < 0 ||
                       a[i] > a[b2]) {
                b2 = i;
            }
        }
        if (b1 < 0)
            return 0;
        if (b2 < 0)
            return a[b1];
        x = a[b1];
        y = a[b2];
        a[b2] = 0;
        a[b1] = x - y;
    }
}

int main(void)
{
    int a[] = {6, 3, 9, 4, 7, 2};
    printf("last stone: %d\n",
           last_stone_brute(a, 6));
    return 0;
}
```

```text output-of="last_stone_brute.c"
last stone: 1
```

</details>

### The key observation {#lc1046-idea}

The only question asked of the pile is "which stone is the heaviest?", and the pile changes after every round: two stones leave and at most one comes back. A max-heap answers that question in constant time by reading the root, removes the root in $O(\log n)$ time and inserts the new stone in $O(\log n)$ time. The heap can live inside the input array itself, so no extra memory is needed.

An interviewer wants to hear the three steps: "I always need the maximum of a changing collection, so I keep the stones in a max-heap, pop twice, and push the difference when it is not zero."


### The solution in C {#lc1046-code}

The solution first builds the heap by pushing the stones one at a time, then plays the rounds. The helpers `sift_up` and `sift_down` are the max-heap versions of the operations from the chapter on heaps; their code is in the full program below the listing.

In `last_stone`, the variable `m` is the current size of the heap, which occupies `a[0..m-1]`. The first loop copies `a[i]` to position `m` and moves it up. Because `m` equals `i` at that moment, the copy changes nothing, and the loop turns the array into a heap one stone at a time. In every round, `x = a[0]` is the heaviest stone. The last stone `a[--m]` takes its place and sinks, so the new root is the second heaviest stone, which is read as `y`. The same step removes it. If the weights differ, the difference `x - y` is placed at position `m` and moved up. It is positive because `x >= y` and the two are different, so no zero weight ever enters the heap. The loop ends when at most one stone remains, and the function returns that stone or 0.

```c id="lc1046-build"
/* Smashes the two heaviest stones again and
   again; returns the last weight, or 0.
   The array a is used as the heap. */
int last_stone(int a[], int n)
{
    int m = 0, i, x, y;
    for (i = 0; i < n; i++) {
        a[m] = a[i];
        sift_up(a, m);
        m++;
    }
```

The second part plays the rounds on the finished heap.

```c id="lc1046-rounds"
    while (m > 1) {
        x = a[0];
        a[0] = a[--m];
        sift_down(a, m, 0);
        y = a[0];
        a[0] = a[--m];
        sift_down(a, m, 0);
        if (x != y) {
            a[m] = x - y;
            sift_up(a, m);
            m++;
        }
    }
    return m == 1 ? a[0] : 0;
}
```

<details><summary>Full program</summary>

```c title="last_stone.c"
#include <stdio.h>

/* Max-heap kept in h[0..n-1]: the parent of i is
   (i - 1) / 2, the children are 2i + 1, 2i + 2. */
void sift_up(int h[], int i)
{
    int p, t;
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

void sift_down(int h[], int n, int i)
{
    int c, t;
    for (;;) {
        c = 2 * i + 1;
        if (c >= n)
            break;
        if (c + 1 < n && h[c + 1] > h[c])
            c++;
        if (h[i] >= h[c])
            break;
        t = h[i];
        h[i] = h[c];
        h[c] = t;
        i = c;
    }
}

/* Smashes the two heaviest stones again and
   again; returns the last weight, or 0.
   The array a is used as the heap. */
int last_stone(int a[], int n)
{
    int m = 0, i, x, y;
    for (i = 0; i < n; i++) {
        a[m] = a[i];
        sift_up(a, m);
        m++;
    }
    while (m > 1) {
        x = a[0];
        a[0] = a[--m];
        sift_down(a, m, 0);
        y = a[0];
        a[0] = a[--m];
        sift_down(a, m, 0);
        if (x != y) {
            a[m] = x - y;
            sift_up(a, m);
            m++;
        }
    }
    return m == 1 ? a[0] : 0;
}

int main(void)
{
    int a[] = {6, 3, 9, 4, 7, 2};
    printf("last stone: %d\n", last_stone(a, 6));
    return 0;
}
```

</details>

```text id="lc1046-out" output-of="last_stone.c"
last stone: 1
```

<SeeLink src="verify/see/last_stone.c" output="lc1046-out" label="Step through this in See" />

### Trace on our example {#lc1046-trace}

The trace starts with the six pushes. Position numbers start at 0, so a new value goes to the index equal to the current size, and moves up while it is larger than its parent.

- Pushing 6 and 3 gives the heap `[6 3]`, because 3 is smaller than its parent 6.
- The stone 9 arrives at index 2, its parent is the 6 at index 0, and the two swap: `[9 3 6]`.
- The stone 4 arrives at index 3 below the 3 at index 1 and swaps with it: `[9 4 6 3]`.
- The stone 7 arrives at index 4, swaps with the 4 at index 1, and stops below the 9: `[9 7 6 3 4]`.
- The stone 2 arrives at index 5 below the 6 at index 2 and stays: `[9 7 6 3 4 2]`.

Round 1 removes `x = 9`. The last stone, 2, moves to the root and sinks past the larger child 7 and then past the larger child 4, which leaves `[7 4 6 3 2]`. The next removal gives `y = 7`, and the last stone 2 sinks once past the 6, leaving `[6 4 2 3]`. The two weights differ, so the difference 2 is added at index 4 and stays, giving `[6 4 2 3 2]` with 5 stones.

Round 2 removes 6 and 4 and pushes 2, round 3 removes 3 and 2 and pushes 1, and the heap becomes `[2 2 1]`. In round 4 the two heaviest stones are 2 and 2. They are equal, so both are destroyed and nothing is pushed. One stone, of weight 1, remains, and the function returns it.

<details><summary>Trace of the run</summary>

```text id="lc1046-trace" output-of="last_stone_trace.c"
push 6: heap [6], m 1
push 3: heap [6 3], m 2
push 9: heap [9 3 6], m 3
push 4: heap [9 4 6 3], m 4
push 7: heap [9 7 6 3 4], m 5
push 2: heap [9 7 6 3 4 2], m 6
round 1: x 9, y 7, x != y, push 2, heap [6 4 2 3 2], m 5
round 2: x 6, y 4, x != y, push 2, heap [3 2 2 2], m 4
round 3: x 3, y 2, x != y, push 1, heap [2 2 1], m 3
round 4: x 2, y 2, x == y, both gone, heap [1], m 1
m is 1: the last stone is 1
last stone: 1
```

</details>

### Cost and edge cases {#lc1046-cost}

Building the heap takes $n$ pushes of $O(\log n)$ each. A round makes two removals and at most one push, three heap operations in all, and there are at most $n - 1$ rounds because every round removes at least one stone. The total time is $O(n \log n)$. For 1000 stones a heap has at most 10 levels, so the work is about 3 operations of 10 steps for each of 1000 rounds, roughly 30000 steps, against the million of the brute force. The heap sits inside the input array, so the extra space is $O(1)$. The input array is overwritten, which is worth saying aloud; a caller who needs the original weights passes a copy.

Edge cases:

- No stones: the loop does not run, `m` is 0 and the answer is 0.
- One stone: the loop does not run and the answer is that weight, such as 7 for the pile `[7]`.
- Two equal stones, as in `[3 3]`: both are destroyed and the answer is 0.
- All stones equal: four stones of weight 5 are destroyed in pairs, so the answer is 0, while three stones of weight 1 leave one of weight 1.
- Large weights: the difference of two positive weights never exceeds the larger one, so there is no overflow, even for weights near 100000 as in `[100000 1 100000 2]`, which gives 1.

> [!NOTE] Interview corner
> **What to say aloud.** "I need the two heaviest stones in every round, and the pile changes after each round, so I use a max-heap. I pop twice, and if the weights differ I push the difference. Each round is three heap operations of $O(\log n)$, and there are fewer than $n$ rounds, so the total is $O(n \log n)$."
>
> **Usual follow-ups.** C has no heap in its library, so the helpers `sift_up` and `sift_down` must be written. Python's `heapq` is a min-heap, so it stores negated weights. Sorting once is not enough because the new stone must be inserted in order after each round. When the weights are small integers, a counting array indexed by weight is another option.
>
> **Classic mistakes.** Using a min-heap; writing a `sift_down` that looks at only one child; forgetting to subtract and pushing the weight `x` or a 0; and using `2i` and `2i + 1` as the children in a zero-based array.

<Quiz id="q1" />

<Quiz id="q2" />

## The k-th largest so far {#lc703}

Practise it on LeetCode: 703. Kth Largest Element in a Stream.

Numbers arrive one at a time, and an integer k is fixed in advance. After each number, report the k-th largest value among all numbers seen so far, counting repeated values separately. While fewer than k numbers have arrived, there is no answer yet.

With k = 3 and the stream 4 5 8 2 3 6 10 9 1 the answers are: none, none, 4, 4, 4, 5, 6, 8, 8. After the third number the seen values are 4, 5 and 8, and the third largest of them is 4. After 6 the seen values are 4, 5, 8, 2, 3 and 6, whose three largest are 8, 6 and 5, so the answer is 5.

### Brute force {#lc703-brute}

The direct method keeps every value seen so far in an array sorted from the largest down. Each new value is inserted by shifting the smaller values one place to the right, and the k-th largest is the element at position k - 1. An insertion shifts up to $n$ values, so $n$ values cost $\Theta(n^2)$ time, and the memory grows with the number of values. For a stream of 100000 values this is about five billion shifts, and the array has to hold all of them.

<details><summary>Brute force program</summary>

```c title="kth_stream_brute.c"
#include <stdio.h>

#define MAXV 1024

/* Brute force: keep every value in a sorted array
   (largest first); the k-th largest is a[k - 1]. */
struct kb {
    int k;
    int n;
    int a[MAXV];
};

void kb_init(struct kb *s, int k)
{
    s->k = k;
    s->n = 0;
}

int kb_add(struct kb *s, int v, int *ans)
{
    int i = s->n;
    while (i > 0 && s->a[i - 1] < v) {
        s->a[i] = s->a[i - 1];
        i--;
    }
    s->a[i] = v;
    s->n++;
    if (s->n < s->k)
        return 0;
    *ans = s->a[s->k - 1];
    return 1;
}

int main(void)
{
    struct kb s;
    int in[] = {4, 5, 8, 2, 3, 6, 10, 9, 1};
    int i, ans;
    kb_init(&s, 3);
    for (i = 0; i < 9; i++) {
        if (kb_add(&s, in[i], &ans))
            printf("add %d: 3rd largest is %d\n", in[i], ans);
        else
            printf("add %d: fewer than 3 values\n", in[i]);
    }
    return 0;
}
```

```text output-of="kth_stream_brute.c"
add 4: fewer than 3 values
add 5: fewer than 3 values
add 8: 3rd largest is 4
add 2: 3rd largest is 4
add 3: 3rd largest is 4
add 6: 3rd largest is 5
add 10: 3rd largest is 6
add 9: 3rd largest is 8
add 1: 3rd largest is 8
```

</details>

### The key observation {#lc703-idea}

Only the k largest values seen so far can ever matter. A value that is smaller than the current k-th largest has k larger values above it, and later arrivals only add more values, so it can never become the k-th largest. It can be forgotten at once.

The k largest values are stored in a min-heap of size k. Its root is the smallest of them, which is exactly the k-th largest of everything seen. The root is also the value to throw away when a better one arrives. A new value $v$ is handled in three ways: while the heap holds fewer than k values, $v$ is pushed; when the heap is full and $v$ is larger than the root, $v$ replaces the root and sinks to its place; otherwise $v$ is ignored.

### The solution in C {#lc703-code}

The program keeps the heap in a small structure with the capacity `k`, the current size `n` and the array `h`. The function `kth_add` follows the three cases above. It returns 0 while fewer than k values have arrived, and otherwise returns 1 and stores the root in `*ans`. The helpers `sift_up` and `sift_down` are the min-heap versions: a parent must not be larger than its children, so the smaller child is the one chosen in `sift_down`.

When a value equals the root, it is ignored by the test `v > s->h[0]`. This is correct with repeated values: if the k-th largest is 4 and another 4 arrives, the k-th largest is still 4.

```c id="lc703-core"
/* Adds v. Returns 1 and stores the k-th
   largest in *ans, or returns 0 if fewer than
   k values have been seen so far. */
int kth_add(struct kth *s, int v, int *ans)
{
    if (s->n < s->k) {
        s->h[s->n] = v;
        sift_up(s->h, s->n);
        s->n++;
    } else if (v > s->h[0]) {
        s->h[0] = v;
        sift_down(s->h, s->n, 0);
    }
    if (s->n < s->k)
        return 0;
    *ans = s->h[0];
    return 1;
}
```

<details><summary>Full program</summary>

```c title="kth_stream.c"
#include <stdio.h>

#define MAXK 64

/* Min-heap of the k largest values seen so far.
   Its root h[0] is the k-th largest overall. */
struct kth {
    int k;
    int n;
    int h[MAXK];
};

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

void kth_init(struct kth *s, int k)
{
    s->k = k;
    s->n = 0;
}

/* Adds v. Returns 1 and stores the k-th
   largest in *ans, or returns 0 if fewer than
   k values have been seen so far. */
int kth_add(struct kth *s, int v, int *ans)
{
    if (s->n < s->k) {
        s->h[s->n] = v;
        sift_up(s->h, s->n);
        s->n++;
    } else if (v > s->h[0]) {
        s->h[0] = v;
        sift_down(s->h, s->n, 0);
    }
    if (s->n < s->k)
        return 0;
    *ans = s->h[0];
    return 1;
}

int main(void)
{
    struct kth s;
    int in[] = {4, 5, 8, 2, 3, 6, 10, 9, 1};
    int i, ans;
    kth_init(&s, 3);
    for (i = 0; i < 9; i++) {
        if (kth_add(&s, in[i], &ans))
            printf("add %d: 3rd largest is %d\n", in[i], ans);
        else
            printf("add %d: fewer than 3 values\n", in[i]);
    }
    return 0;
}
```

</details>

```text id="lc703-out" output-of="kth_stream.c"
add 4: fewer than 3 values
add 5: fewer than 3 values
add 8: 3rd largest is 4
add 2: 3rd largest is 4
add 3: 3rd largest is 4
add 6: 3rd largest is 5
add 10: 3rd largest is 6
add 9: 3rd largest is 8
add 1: 3rd largest is 8
```

### Trace on our example {#lc703-trace}

The trace shows the heap after every call, with k = 3.

- The values 4, 5 and 8 fill the heap. After the third push the heap is `[4 5 8]`, whose root 4 is the first answer.
- The values 2 and 3 are not larger than the root 4, so they are ignored, and the answer stays 4.
- The value 6 is larger than 4, so it replaces the root, giving `[6 5 8]`. The 6 sinks: the smaller child is 5, which is below 6, so the two swap, and the heap is `[5 6 8]`. The answer is 5.
- The value 10 replaces the root 5, and sinks below the smaller child 6: `[6 10 8]`. The answer is 6.
- The value 9 replaces the root 6 and sinks below the smaller child 8: `[8 10 9]`. The answer is 8.
- The value 1 is smaller than the root 8 and is ignored, so the final answer is 8.

In this run three values were pushed, three replaced the root and three were ignored.

<details><summary>Trace of the run</summary>

```text id="lc703-trace" output-of="kth_stream_trace.c"
add 4: heap not full, push; heap [4], n 1, answer: not yet
add 5: heap not full, push; heap [4 5], n 2, answer: not yet
add 8: heap not full, push; heap [4 5 8], n 3, answer: 4
add 2: 2 <= root 4, ignore; heap [4 5 8], n 3, answer: 4
add 3: 3 <= root 4, ignore; heap [4 5 8], n 3, answer: 4
add 6: 6 > root 4, replace the root; heap [5 6 8], n 3, answer: 5
add 10: 10 > root 5, replace the root; heap [6 10 8], n 3, answer: 6
add 9: 9 > root 6, replace the root; heap [8 10 9], n 3, answer: 8
add 1: 1 <= root 8, ignore; heap [8 10 9], n 3, answer: 8
```

</details>

### Cost and edge cases {#lc703-cost}

A value that is ignored costs one comparison, which is $O(1)$. A push or a replacement moves one value along one path of the heap, and a heap of size k has height $\lfloor \log_2 k \rfloor$, so it costs $O(\log k)$. For $n$ values the total time is $O(n \log k)$, and the memory is $O(k)$, independent of the length of the stream. For k = 3 the heap has two levels, and a sift down makes at most one swap. For k = 10 the height is 3, so no value costs more than 3 swaps, however long the stream is.

Edge cases:

- k = 1: the heap holds one value, the maximum so far. The stream 5 2 9 gives 5, 5 and 9.
- Fewer than k values so far: no answer. For k = 3 and the stream 5 2 9 the first two answers are missing and the third is 2. With k = 4 there is no answer at all.
- Repeated values count separately: for k = 2 and the stream 4 4 4 4 the answers are none, 4, 4 and 4.
- Negative values and extreme values such as the smallest and largest `int` work, because the program only compares values and never subtracts them.
- An empty stream produces no answers.
- The structure has room for 64 values, so k must be between 1 and 64. A general version allocates k integers.

> [!NOTE] Interview corner
> **What to say aloud.** "Only the k largest values matter, so I keep them in a min-heap of size k. The root is the k-th largest, and it is also the value that has to leave when a larger one arrives. Each value costs $O(\log k)$ and the memory is $O(k)$."
>
> **Usual follow-ups.** The k-th smallest uses the mirror image, a max-heap of size k. The k-th largest of a whole array is the same loop run once over the array, and quickselect answers it once without a heap. A sorted array would make each insertion $O(n)$, which is the brute force. If the stream is huge, the heap size k is the only memory needed.
>
> **Classic mistakes.** Using a max-heap of size k, whose root is the largest value and not the answer; reading the root before k values have arrived; letting the heap grow beyond k; and forgetting the `sift_down` after a replacement, which leaves the heap order broken.

<Quiz id="q3" />

<Quiz id="q4" />

<Quiz id="q5" />

## Choosing the direction of the heap {#directions}

Both problems ask for an extreme value of a collection that changes, and both are answered by reading the root of a heap in constant time. The stones need the maximum of everything that is left, so the heap is a max-heap with all the stones inside, and its size changes with every round. The stream needs the k-th largest, so the heap is a min-heap that holds only the k best values, and its size never exceeds k. In both cases the cost is a logarithm per operation: $O(n \log n)$ for the stones and $O(n \log k)$ for the stream.

As a last exercise, compute the sum of the k largest values of an array with the same min-heap of size k. Then try joining ropes of given lengths into one rope at the smallest total cost, where joining two ropes costs the sum of their lengths: the two shortest ropes are always joined first, which calls for a min-heap that holds all the ropes.
