---
title: "Heaps, Round 2, 9: Smallest Range Covering All Lists"
slug: "heaps-problems-9"
date: "2026-12-24"
updated: "2026-12-24"
description: "Finding the shortest range that contains at least one value from each of k sorted lists, with a min-heap that holds the front of every list and a running maximum."
tags: [data-structures, algorithms, interview-problems, heaps, c]
series: "Data Structures and Algorithms"
series_order: 276
teaches: [lc632-smallest-range-covering-elements-from-k-lists]
mentions: [top-k-with-min-heap, k-way-merge]
prerequisites: [heaps-priority-queues-and-heapsort, heaps-problems-8]
merged_from: []
---

A heap gives the smallest of a changing collection in $O(\log k)$ time. The chapter on [heaps and priority queues](/heaps-priority-queues-and-heapsort) showed how that works, and its section on [merging k sorted lists](/heaps-priority-queues-and-heapsort#k-way-merge) used a min-heap that holds the front value of every list. The previous chapter, [the running median](/heaps-problems-8), used two heaps at once. This chapter returns to the heap of list fronts and uses it for a different purpose: the merged values are never collected, and the heap serves a window that slides to the right.

The chapter has one problem. Given k sorted lists, find the shortest range of numbers that contains at least one value from every list.

## The shortest range that touches every list {#lc632}

Practise it on LeetCode: 632. Smallest Range Covering Elements from K Lists.

You are given $k$ lists of integers, and each list is sorted in increasing order. Find the shortest range $[lo, hi]$, with both ends included, that contains at least one value from every list. If two ranges have the same length, answer with the one that has the smaller $lo$. The function returns 1 and fills in $lo$ and $hi$, and it returns 0 when some list is empty, because then no range can touch every list.

Our example has three lists of four values each.

```text
A: 1 10 25 27
B: 5 12 24 30
C: 8 11 26 29
```

The first values 1, 5 and 8 span the range $[1, 8]$ of length 7, and the question is whether something shorter exists. It does. The range $[10, 12]$ has length 2 and contains 10 from A, 12 from B and 11 from C. The range $[24, 26]$ also has length 2, with 24 from B, 25 from A and 26 from C, and the tie rule prefers $[10, 12]$ because its left end is smaller. The real sizes in mind are large: 1,000 lists of 100 values each, so $N = 100{,}000$ values in all.

### Brute force {#lc632-brute}

The left end of the best range can always be taken to be one of the values in the lists. If the left end sits between two values, moving it up to the next value keeps every list covered and makes the range shorter. The brute force therefore tries every value $a$ as the left end. For each list it scans for the first value that is at least $a$, and the right end is the largest of those first values. If some list has no value of at least $a$, this $a$ fails. The best of all the candidates is the answer.

There are $N$ choices of $a$, and each choice scans up to $N$ values, so the cost is $\Theta(N^2)$. For $N = 100{,}000$ that is about 10,000,000,000 steps, too slow for an interview limit. A binary search inside each list would lower the cost per choice, but the number of choices stays at $N$.

<details><summary>Brute force program</summary>

```c title="small_range_brute.c"
#include <stdio.h>

/* The smallest right end b for the left end a:
   every list gives its first value >= a, and b
   is the largest of those. 0: a list has none. */
int right_end(int *lists[], const int len[],
              int k, int a, int *b)
{
    int t, p;
    *b = a;
    for (t = 0; t < k; t++) {
        p = 0;
        while (p < len[t] && lists[t][p] < a)
            p++;
        if (p == len[t])
            return 0;
        if (lists[t][p] > *b)
            *b = lists[t][p];
    }
    return 1;
}

/* Brute force: the left end of the best range is
   always some value of some list, so try every
   value a as the left end. Keep the shortest, and
   among equal lengths the smaller a. */
int small_range_brute(int *lists[], const int len[],
                      int k, int *lo, int *hi)
{
    int j, i, a, b, found = 0;
    for (j = 0; j < k; j++)
        for (i = 0; i < len[j]; i++) {
            a = lists[j][i];
            if (!right_end(lists, len, k, a, &b))
                continue;
            if (!found || b - a < *hi - *lo
                || (b - a == *hi - *lo && a < *lo)) {
                *lo = a;
                *hi = b;
                found = 1;
            }
        }
    return found;
}

int main(void)
{
    int a[] = {1, 10, 25, 27};
    int b[] = {5, 12, 24, 30};
    int c[] = {8, 11, 26, 29};
    int *lists[3];
    int len[3] = {4, 4, 4};
    int lo, hi;
    lists[0] = a;
    lists[1] = b;
    lists[2] = c;
    if (small_range_brute(lists, len, 3, &lo, &hi))
        printf("smallest range [%d, %d]\n", lo, hi);
    else
        printf("no range\n");
    return 0;
}
```

```text output-of="small_range_brute.c"
smallest range [10, 12]
```

</details>

### The key observation {#lc632-idea}

Imagine all $N$ values merged into one sorted sequence. A range is a window on that sequence, and the window covers every list exactly when it contains a value of each list. Now keep exactly one value per list: the smallest value of that list that is not yet used. These $k$ values always cover every list, so they form a candidate window. Its left end is the smallest of the $k$ values and its right end is the largest.

To move the window to the right, drop its left end and replace it with the next value of the same list. The smallest value is what a min-heap delivers. The largest value never decreases, because the lists are sorted and each new value is at least as large as the one it replaces, so a single variable `mx` can follow it. After every step the window is compared with the best one so far.

No range is missed. Let $[a, b]$ be the best range, and let $a$ be a value of list L. When the heap pops $a$, every other list is represented in the heap by its first unused value that is at least $a$, because smaller ones were popped earlier. The variable `mx` is then the smallest possible right end for this left end, so the candidate $[a, mx]$ is the best range that starts at $a$. The loop tries every value as the left end in increasing order, and a strict comparison keeps the first of equal lengths, which is the smaller $lo$.

The loop stops when the popped value is the last value of its list. After that the list has no value left to push, and no later window can contain a value of it.

<Quiz id="q1" />

### The solution in C {#lc632-code}

Each heap entry is a `struct ent` with the value, the list it came from and its position in that list. `push` and `pop` are the ordinary sift-up and sift-down of a min-heap that compare the `val` field, and they are in the Full program box below. The function `small_range` has two parts. The first part fills the heap with the front of every list and finds the first maximum.

```c id="lc632-core"
/* The shortest range [*lo, *hi] that holds at
   least one value of every sorted list; among
   equal lengths the smaller lo. Returns 0 when
   a list is empty (no range exists). */
int small_range(int *lists[], const int len[],
                int k, int *lo, int *hi)
{
    struct ent e;
    int mx = 0, j, best = -1;
    hn = 0;
    for (j = 0; j < k; j++) {
        if (len[j] == 0)
            return 0;
        e.val = lists[j][0];
        e.li = j;
        e.pos = 0;
        push(e);
        if (j == 0 || e.val > mx)
            mx = e.val;
    }
```

The variable `best` holds the length of the best range so far, and -1 means that none exists yet. A length of 0 is a valid answer, so 0 cannot serve as the "none yet" marker. The second part is the loop that slides the window.

```c id="lc632-core2"
    for (;;) {
        e = pop();
        if (best < 0 || mx - e.val < best) {
            best = mx - e.val;
            *lo = e.val;
            *hi = mx;
        }
        if (e.pos + 1 == len[e.li])
            return 1;
        e.pos++;
        e.val = lists[e.li][e.pos];
        push(e);
        if (e.val > mx)
            mx = e.val;
    }
}
```

The loop pops the smallest value `e`, and the window is $[e.val, mx]$. The strict test `<` replaces the best range only when the new one is shorter, which keeps the smaller $lo$ on ties. If `e` was the last value of its list, the function returns. Otherwise the next value of the same list is pushed, and `mx` grows if that value is larger. The whole `main` and the heap functions are in the Full program box.

<details><summary>Full program</summary>

```c title="small_range.c"
#include <stdio.h>

#define K 8          /* at most K lists */

/* one heap entry: the front of one list */
struct ent {
    int val;         /* the value at the front */
    int li;          /* which list it came from */
    int pos;         /* its position in that list */
};

/* a min-heap of list fronts, ordered by val */
static struct ent h[K];
static int hn;

void push(struct ent e)
{
    int i = hn++, p;
    struct ent t;
    h[i] = e;
    while (i > 0) {
        p = (i - 1) / 2;
        if (h[p].val <= h[i].val)
            break;
        t = h[p];
        h[p] = h[i];
        h[i] = t;
        i = p;
    }
}

struct ent pop(void)
{
    struct ent top = h[0], t;
    int i = 0, c;
    h[0] = h[--hn];
    for (;;) {
        c = 2 * i + 1;
        if (c >= hn)
            break;
        if (c + 1 < hn && h[c + 1].val < h[c].val)
            c++;
        if (h[i].val <= h[c].val)
            break;
        t = h[i];
        h[i] = h[c];
        h[c] = t;
        i = c;
    }
    return top;
}

/* The shortest range [*lo, *hi] that holds at
   least one value of every sorted list; among
   equal lengths the smaller lo. Returns 0 when
   a list is empty (no range exists). */
int small_range(int *lists[], const int len[],
                int k, int *lo, int *hi)
{
    struct ent e;
    int mx = 0, j, best = -1;
    hn = 0;
    for (j = 0; j < k; j++) {
        if (len[j] == 0)
            return 0;
        e.val = lists[j][0];
        e.li = j;
        e.pos = 0;
        push(e);
        if (j == 0 || e.val > mx)
            mx = e.val;
    }
    for (;;) {
        e = pop();
        if (best < 0 || mx - e.val < best) {
            best = mx - e.val;
            *lo = e.val;
            *hi = mx;
        }
        if (e.pos + 1 == len[e.li])
            return 1;
        e.pos++;
        e.val = lists[e.li][e.pos];
        push(e);
        if (e.val > mx)
            mx = e.val;
    }
}

int main(void)
{
    int a[] = {1, 10, 25, 27};
    int b[] = {5, 12, 24, 30};
    int c[] = {8, 11, 26, 29};
    int *lists[3];
    int len[3] = {4, 4, 4};
    int lo, hi;
    lists[0] = a;
    lists[1] = b;
    lists[2] = c;
    if (small_range(lists, len, 3, &lo, &hi))
        printf("smallest range [%d, %d]\n", lo, hi);
    else
        printf("no range\n");
    return 0;
}
```

</details>

```text id="lc632-out" output-of="small_range.c"
smallest range [10, 12]
```

<SeeLink src="verify/see/small_range.c" output="lc632-out" label="Step through this in See" />

### Trace on our example {#lc632-trace}

The three fronts 1, 5 and 8 go into the heap and `mx` is 8. The first pop returns 1 from A, and the window $[1, 8]$ has length 7, so it becomes the best. The next value of A, which is 10, goes into the heap and `mx` becomes 10.

The second pop returns 5 from B, and the window $[5, 10]$ has length 5. B continues with 12, and `mx` becomes 12. The third pop returns 8 from C, with the window $[8, 12]$ of length 4. C continues with 11, which is smaller than `mx`, so `mx` stays at 12. The fourth pop returns 10 from A, and the window $[10, 12]$ has length 2. This is the answer, and the later steps only confirm it. A continues with 25, so `mx` jumps to 25.

The fifth pop returns 11 from C, and the window $[11, 25]$ has length 14. The sixth pop returns 12 from B with the window $[12, 26]$, again of length 14, because C has brought in 26. The seventh pop returns 24 from B, and the window $[24, 26]$ has length 2. This equals the best length, and the strict comparison leaves $[10, 12]$ in place. The window moves on to 25 from A with $[25, 30]$ of length 5, then 26 from C with $[26, 30]$ of length 4, and then 27 from A with $[27, 30]$ of length 3. The value 27 is the last value of A, so the function returns the range $[10, 12]$ after 10 pops.

<details><summary>Trace of the run</summary>

```text id="lc632-trace" output-of="small_range_trace.c"
push front of A: 1, heap [1], mx 1
push front of B: 5, heap [1 5], mx 5
push front of C: 8, heap [1 5 8], mx 8
pop 1: 1 from A pos 0, window [1, 8] length 7, shorter: best [1, 8] length 7
  push next of A: 10, heap [5 8 10], mx 10
pop 2: 5 from B pos 0, window [5, 10] length 5, shorter: best [5, 10] length 5
  push next of B: 12, heap [8 10 12], mx 12
pop 3: 8 from C pos 0, window [8, 12] length 4, shorter: best [8, 12] length 4
  push next of C: 11, heap [10 12 11], mx 12
pop 4: 10 from A pos 1, window [10, 12] length 2, shorter: best [10, 12] length 2
  push next of A: 25, heap [11 12 25], mx 25
pop 5: 11 from C pos 1, window [11, 25] length 14, not shorter than 2, best stays [10, 12]
  push next of C: 26, heap [12 25 26], mx 26
pop 6: 12 from B pos 1, window [12, 26] length 14, not shorter than 2, best stays [10, 12]
  push next of B: 24, heap [24 26 25], mx 26
pop 7: 24 from B pos 2, window [24, 26] length 2, not shorter than 2, best stays [10, 12]
  push next of B: 30, heap [25 26 30], mx 30
pop 8: 25 from A pos 2, window [25, 30] length 5, not shorter than 2, best stays [10, 12]
  push next of A: 27, heap [26 30 27], mx 30
pop 9: 26 from C pos 2, window [26, 30] length 4, not shorter than 2, best stays [10, 12]
  push next of C: 29, heap [27 30 29], mx 30
pop 10: 27 from A pos 3, window [27, 30] length 3, not shorter than 2, best stays [10, 12]
  A is used up, stop: smallest range [10, 12]
```

</details>

<Quiz id="q2" />

### Cost and edge cases {#lc632-cost}

**Time.** The setup does $k$ pushes, which cost $O(k \log k)$. In the loop every value is popped at most once, and its successor is pushed at most once, so there are at most $N$ pops and $N$ pushes on a heap that holds exactly $k$ entries. Each costs $O(\log k)$, so the total is $O(N \log k)$. For 100,000 values in 1,000 lists, $\log_2 k$ is about 10, and the work is about $2 \times 100{,}000 \times 10 = 2{,}000{,}000$ heap steps, compared with 10,000,000,000 for the brute force. This is the same cost as merging $k$ lists. Only the loop body differs: the merge appends the popped value, and this problem compares `mx - e.val` with `best`.

**Space.** The heap holds $k$ entries, so the extra memory is $O(k)$. The listing fixes the heap at 8 entries to stay short, and real code sizes it by $k$.

**Edge cases.**
- One list, such as 4, 7, 9: every single value is a range of length 0, and the smallest wins, so the answer is $[4, 4]$.
- Lists of one value each, such as 5, 1 and 9: the range is forced to be $[1, 9]$.
- Identical lists, such as 2, 4, 6 twice: the answer is $[2, 2]$, with length 0.
- Duplicates inside a list are separate entries, and nothing special happens. For 1, 1, 1, 8 and 1, 8, 8 the answer is $[1, 1]$.
- Negative values need no special handling: the lists $-7, -3, 0$ and $-5, 2$ give $[-7, -5]$.
- Lists that do not overlap: for 1, 2, 3 and 10, 11 the answer is the gap $[3, 10]$.
- Ties: for 1, 10 and 2, 11 the ranges $[1, 2]$ and $[10, 11]$ both have length 1, and the answer is $[1, 2]$.
- An empty list means no range exists, and the function returns 0.
- Overflow: `mx - e.val` fits in an `int` when the values are at most a billion in size. For the full `int` range, compute the length in a wider type or compare the ends without subtracting.

The program was compared with the brute force on 30,000 random sets of sorted lists, and the ranges agreed every time.

<Quiz id="q3" />

> [!NOTE] Interview corner
> **What to say aloud.** "I keep a min-heap with one entry per list, the current front of that list, and a running maximum. The window from the heap's minimum to the maximum always contains a value of every list. I pop the minimum, compare the window with the best one so far, and push the next value of the same list, which slides the window to the right. I stop when a list has no next value. Every value enters the heap once, so the time is $O(N \log k)$ and the memory is $O(k)$."
>
> **Usual follow-ups.** Why the left end can be a list value: shrink any range until its left end meets a value, and it still covers every list. Why the stop rule is right: once a list is used up, no window can contain a value of it, and every left end has been tried in sorted order. What changes if the larger $lo$ is wanted on ties: use `<=`. Lists that are not sorted: sort each list first, which costs $O(N \log N)$ in total. The same question on one array where every value has a colour: a sliding window with a count per colour solves it in $O(N)$ without a heap.
>
> **Classic mistakes.** Setting `mx` only after the loop starts and forgetting it for the initial fronts. Comparing with `<=` and losing the smaller $lo$ on ties. Stopping when the heap is empty, which never happens, instead of when a list runs out. Using a max-heap, although the left end of the window is the minimum. Using 0 as the "none yet" length. Subtracting values near the ends of the `int` range.

## What to remember {#summary}

The shortest range that touches every list is found by sliding a window over the merged order of the lists. A min-heap keeps the smallest unused value of each list, and a variable follows the largest of them. Each step pops the minimum, measures the window and pushes the next value of the same list. The strict comparison keeps the smaller left end on ties, the loop ends when a list runs out, and the cost is $O(N \log k)$ against $\Theta(N^2)$ for trying every left end.

<Quiz id="q4" />
