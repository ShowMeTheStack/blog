---
title: "Greedy Algorithms: Exchange Arguments, Intervals and Huffman Codes"
slug: "greedy-algorithms"
date: "2026-12-14"
updated: "2026-12-14"
description: "A greedy algorithm builds its answer one locally best choice at a time and never takes a choice back. This chapter shows how to prove such an algorithm right with an exchange argument, applies the method to intervals, knapsacks, Huffman codes and three interview classics, and shows where it fails."
tags: [data-structures, algorithms, greedy, exchange-argument, intervals, huffman-coding]
series: "Data Structures and Algorithms"
series_order: 45
teaches: [greedy-choice-property, greedy-correctness, exchange-argument, activity-selection, merge-intervals, fractional-knapsack, huffman-coding, jump-game, circular-tour-gas-station, task-scheduler-with-cooldown, greedy-failure-coin-change]
mentions: [optimal-substructure, greedy-vs-dp, minimum-spanning-tree, cut-property, prim, kruskal, binary-heap, priority-queue-adt, sjf, zero-one-knapsack, coin-change-min-coins]
prerequisites: [introduction-to-sorting, heaps-priority-queues-and-heapsort, minimum-spanning-trees]
merged_from: []
---

A cashier who pays out 63 cents in US coins of 25, 10, 5 and 1 cents does not search through all combinations. She takes the largest coin that still fits, again and again: 25, 25, 10, 1, 1 and 1, six coins in all, and no combination uses fewer. This way of working is called **greedy**. Each step makes the choice that looks best at that moment, and no choice is ever taken back.

Greedy algorithms are short and fast, usually a sort followed by one pass. The difficult part is knowing when they are correct, since the same cashier's rule gives wrong answers for other coin systems. This chapter proves greedy algorithms correct with the exchange argument, applies it to intervals, knapsacks, Huffman codes and three interview classics, and ends with the coin systems where greedy breaks.

**Prerequisites:** [Sorting](/introduction-to-sorting) for the sort that starts most greedy algorithms, [Heaps](/heaps-priority-queues-and-heapsort) for the priority queue used for meeting rooms and Huffman codes, and [Minimum spanning trees](/minimum-spanning-trees) for Prim's algorithm.

## What makes an algorithm greedy {#greedy-idea}

A greedy algorithm builds a solution piece by piece. At each step it looks at the candidates that are still allowed, takes the one that is best by a fixed rule, and commits to it. Most greedy algorithms follow one template:

1. Sort the candidates by a key, or keep them in a priority queue.
2. Scan them in that order.
3. Take each candidate that still fits with what was taken before, and skip the others.

The design lies in the key: activity selection sorts by finish time, the fractional knapsack by value per kilogram, Huffman coding by frequency. Another key usually gives a wrong algorithm.

A greedy algorithm returns an optimal answer when the problem has two properties.

- **The greedy-choice property.** Some optimal solution contains the first choice the greedy rule makes. Committing to it therefore never rules out every optimal answer.
- **Optimal substructure.** After the first choice, what remains is a smaller instance of the same problem, and an optimal solution of that smaller instance, together with the first choice, is optimal for the whole. [Dynamic programming](/dynamic-programming#two-properties) relies on the same property.

Together they give a proof by induction: the first choice is safe, and the rest is the same problem again, so every choice is safe.

[Prim's algorithm](/minimum-spanning-trees#prim) grows a spanning tree by always adding the cheapest edge that leaves the tree, and the [cut property](/minimum-spanning-trees#cut-property) is exactly its greedy-choice property. On the six-city graph of that chapter, starting from city 0, Prim adds roads of weight 7, 9, 2, 9 and 6, in that order, and stops with a minimum spanning tree of weight 33. [Dijkstra's algorithm](/shortest-paths#dijkstra-proof) is greedy too: it settles the closest unsettled vertex and never revisits it.

<StruxReplay input="verify/strux/greedy-prim-city.json" label="Watch Prim's greedy choices in Strux" />

<Quiz id="q1" />

> [!STRUX] Practice in Strux
> - [Dijkstra's algorithm against Prim's algorithm](strux:compare/dijkstra,prim) runs both greedy rules side by side; type the same small graph into both and see where their choices differ.
> - [Kruskal's algorithm](strux:topic/kruskal) is the other greedy MST rule, cheapest edge first anywhere in the graph; predict which edge the cycle test skips before you play each preset.
> - [The k largest with a min-heap](strux:topic/heap-kth) shows the heap that the meeting-rooms and Huffman programs below rely on.

## Proving a greedy algorithm correct {#exchange-argument}

A greedy rule that works on every example you try can still be wrong, so it needs a proof. The usual tool is the **exchange argument**.

1. Take any optimal solution $O$. If it agrees with the greedy solution $G$, there is nothing to show.
2. Otherwise, look at the first place where $O$ differs from $G$.
3. Change $O$ there to make the greedy choice instead, and show that the result is still a valid solution and is no worse.
4. Repeat. Each exchange makes $O$ agree with $G$ in one more place without making it worse, so $G$ is optimal too.

[Shortest job first](/process-scheduling#sjf-optimality) was proved optimal this way: two adjacent jobs with the longer one first are swapped, and the total waiting time never goes up.

A related method is **greedy stays ahead**: show by induction that after $k$ steps the greedy solution is at least as good as any other solution after $k$ steps, by whatever measure matters. Both methods need the precise rule. To show that a greedy rule is wrong, a single input on which it loses is enough, and the next section finds such inputs for two tempting rules.

## Activity selection {#activity-selection}

One lecture hall and many requests to use it. Each activity $i$ wants the hall during a half-open interval $[s_i, f_i)$, from its start $s_i$ up to its finish $f_i$. Two activities are **compatible** if their intervals do not overlap, so an activity that ends at 4 and one that starts at 4 are compatible. The goal is to schedule as many compatible activities as possible.

The running example has eight activities:

| Activity | Start | Finish |
|:--|--:|--:|
| A | 1 | 4 |
| B | 3 | 5 |
| C | 0 | 6 |
| D | 5 | 7 |
| E | 6 | 10 |
| F | 8 | 11 |
| G | 9 | 12 |
| H | 2 | 13 |

![Eight activities A to H drawn as horizontal bars over a time axis from 0 to 13, sorted by finish time from top to bottom: A from 1 to 4, B from 3 to 5, C from 0 to 6, D from 5 to 7, E from 6 to 10, F from 8 to 11, G from 9 to 12 and H from 2 to 13. The three activities chosen by earliest finish first, A, D and F, are drawn dark; the others are drawn light.](figures/activities.svg)

*Figure 1. The eight activities, sorted by finish time. Earliest finish first chooses A, D and F, which leave the hall free as early as possible after each choice.*

**Rules that fail.** Three keys look reasonable.

- **Earliest start first.** On the example it takes C [0, 6), then E [6, 10), and nothing else fits: 2 activities. In Figure 2, one long activity that starts first blocks two short ones.
- **Shortest first.** On the example it happens to find 3. In Figure 2, a short activity that overlaps two longer ones is taken and both are lost.
- **Fewest overlaps first.** It also fails; the box after the proof gives an example.

![Two small counter-examples drawn as bars on a time line. Top, earliest start first: the long interval from 0 to 10 starts first and is taken, which blocks the intervals from 1 to 2 and from 3 to 4; greedy keeps 1 activity, while 2 are possible. Bottom, shortest first: the short interval from 4 to 7 is taken and overlaps both the interval from 0 to 5 and the one from 6 to 11; greedy keeps 1, while 2 are possible.](figures/bad-rules.svg)

*Figure 2. Two greedy rules that fail. The rule's choice is drawn dark, and the activities it blocks are drawn dashed.*

**Earliest finish first.** Sort by finish time, take the first activity, and then take each activity that starts no earlier than the last chosen one finishes. On the example, A [1, 4) comes first. B and C start before 4 and are skipped, D [5, 7) is taken, E starts at 6 and is skipped, F [8, 11) is taken, and G and H start before 11. The result is A, D and F, three activities, drawn dark in Figure 1.

**Why earliest finish is safe.** Let $g$ be the activity that finishes first, and let $O$ be any optimal schedule, with its activities in order of finish time and $o_1$ first. Since $g$ finishes first overall, $f_g \le f_{o_1}$. Every other activity of $O$ starts at or after $f_{o_1}$, so also at or after $f_g$. Replacing $o_1$ by $g$ therefore keeps the schedule compatible and keeps its size. So some optimal schedule contains $g$, which is the greedy-choice property.

After $g$ is chosen, the remaining problem is the same problem on the activities that start at or after $f_g$, so optimal substructure holds as well, and induction finishes the proof.

The function below sorts with the library's `qsort` and keeps the chosen activities in an array.

```c id="select-activities"
static int by_finish(const void *p, const void *q)
{
    const Activity *a = p, *b = q;
    return (a->finish > b->finish) - (a->finish < b->finish);
}

/* Puts a largest set of non-overlapping activities in chosen[]; returns its size. */
int select_activities(Activity a[], int n, Activity chosen[])
{
    qsort(a, n, sizeof a[0], by_finish);
    int count = 0;
    for (int i = 0; i < n; i++) {
        /* take a[i] if it starts no earlier than the last chosen one ends */
        if (count == 0 || a[i].start >= chosen[count - 1].finish)
            chosen[count++] = a[i];
    }
    return count;
}
```

<details><summary>Full program</summary>

```c title="activities.c"
/* activities.c: activity selection by earliest finish time. */
#include <stdio.h>
#include <stdlib.h>

typedef struct {
    char name;
    int start, finish;          /* the activity occupies [start, finish) */
} Activity;

static int by_finish(const void *p, const void *q)
{
    const Activity *a = p, *b = q;
    return (a->finish > b->finish) - (a->finish < b->finish);
}

/* Puts a largest set of non-overlapping activities in chosen[]; returns its size. */
int select_activities(Activity a[], int n, Activity chosen[])
{
    qsort(a, n, sizeof a[0], by_finish);
    int count = 0;
    for (int i = 0; i < n; i++) {
        /* take a[i] if it starts no earlier than the last chosen one ends */
        if (count == 0 || a[i].start >= chosen[count - 1].finish)
            chosen[count++] = a[i];
    }
    return count;
}

int main(void)
{
    Activity a[] = {
        {'A', 1, 4}, {'B', 3, 5}, {'C', 0, 6}, {'D', 5, 7},
        {'E', 6, 10}, {'F', 8, 11}, {'G', 9, 12}, {'H', 2, 13},
    };
    int n = sizeof a / sizeof a[0];
    Activity chosen[sizeof a / sizeof a[0]];
    int k = select_activities(a, n, chosen);

    printf("chosen:");
    for (int i = 0; i < k; i++)
        printf(" %c [%d,%d)", chosen[i].name, chosen[i].start, chosen[i].finish);
    printf("\n%d of %d activities\n", k, n);
    return 0;
}
```

```text output-of="activities"
chosen: A [1,4) D [5,7) F [8,11)
3 of 8 activities
```

</details>

The sort costs $\Theta(n \log n)$ and the scan $\Theta(n)$, so the algorithm runs in $\Theta(n \log n)$ time, or $\Theta(n)$ if the activities already arrive sorted by finish time. The comparison returns $-1$, 0 or 1 without subtracting, which could overflow for large times.

> [!DEEPER] Going deeper: fewest overlaps, and weighted activities
>
> **Fewest overlaps first fails.** Take nine activities: $[0,3)$, $[4,7)$, $[8,11)$ and $[12,15)$, which are compatible with each other; three copies of $[2,5)$ and three copies of $[10,13)$; and $[6,9)$. The interval $[6,9)$ overlaps only 2 others, fewer than any other activity, so the rule takes it first. That removes $[4,7)$ and $[8,11)$, and at most one activity on each side can be added, for 3 activities in all, while the first four give 4.
>
> **Weights break the greedy rule.** If each activity has a value and the goal is the largest total value, earliest finish first can take a cheap short activity that blocks a valuable long one. Weighted interval scheduling is solved by [dynamic programming](/dynamic-programming) over the activities sorted by finish time.

<Quiz id="q2" />

## Merging intervals and counting rooms {#intervals}

Two more interval problems are solved by sorting on the start time instead of the finish time.

### Merging overlapping intervals {#merge-intervals}

Given a set of intervals, merge every group that overlaps into one interval. Here the intervals are closed, as in LeetCode 56, so $[1,3]$ and $[3,5]$ touch and merge into $[1,5]$.

Sort the intervals by start time and keep the merged intervals in a list. For each interval, if it starts no later than the last merged interval ends, it overlaps that interval and extends its end if needed; otherwise there is a gap and the interval starts a new merged interval. For $[8,10]$, $[1,3]$, $[15,18]$, $[2,6]$ and $[9,12]$ the sorted order is $[1,3]$, $[2,6]$, $[8,10]$, $[9,12]$, $[15,18]$, and the result is $[1,6]$, $[8,12]$ and $[15,18]$.

Only the last merged interval needs checking: the earlier merged intervals end before it starts, and every later interval starts no earlier. The cost is $\Theta(n \log n)$ for the sort and $\Theta(n)$ for the pass.

```c id="merge-intervals-code"
/* Merges overlapping intervals in place and returns how many remain.
   The intervals are closed, so [1,3] and [3,5] touch and merge. */
int merge_intervals(Interval a[], int n)
{
    if (n == 0)
        return 0;
    qsort(a, n, sizeof a[0], by_start);
    int m = 0;                                  /* a[0..m] are the merged intervals */
    for (int i = 1; i < n; i++) {
        if (a[i].start <= a[m].end) {           /* overlaps the last merged one */
            if (a[i].end > a[m].end)
                a[m].end = a[i].end;
        } else {
            a[++m] = a[i];                      /* a gap: start a new merged interval */
        }
    }
    return m + 1;
}
```

### Meeting rooms {#meeting-rooms}

Given meetings as half-open intervals, find the fewest rooms that can host them all. LeetCode lists this as problem 253, Meeting Rooms II, which needs a Premium subscription.

Take the meetings in order of start time and keep a min-heap with the end time of every room in use. For each meeting, look at the room that frees up first, the top of the heap. If it is free by the time the meeting starts, the meeting takes that room, so its old end time leaves the heap. Either way, the meeting's end time is pushed. A room is opened only when every room is busy, so the size of the heap at the end is the number of rooms.

For the meetings $[1,5)$, $[2,6)$, $[4,8)$, $[6,9)$ and $[8,10)$, the middle column compares the top of the heap with the meeting's start:

| Meeting | Top vs start | Heap after |
|:--|:--|:--|
| [1,5) | empty: open room 1 | 5 |
| [2,6) | 5 > 2: open room 2 | 5, 6 |
| [4,8) | 5 > 4: open room 3 | 5, 6, 8 |
| [6,9) | 5 ≤ 6: reuse | 6, 8, 9 |
| [8,10) | 6 ≤ 8: reuse | 8, 9, 10 |

Three rooms are needed. That many are unavoidable: at time 4 the first three meetings are all running. In general, when the algorithm opens a new room for a meeting starting at time $s$, every room in the heap ends after $s$, and each of those meetings started no later than $s$, so all of them and the new meeting are running just after $s$. The number of rooms therefore never exceeds the largest number of meetings running at one moment, and no schedule can use fewer.

```c id="min-rooms"
/* Meetings are half-open [start, end): a room freed at 6 can host a meeting starting at 6. */
int min_rooms(Interval a[], int n)
{
    qsort(a, n, sizeof a[0], by_start);
    heap_size = 0;                              /* the heap holds one end time per room */
    for (int i = 0; i < n; i++) {
        if (heap_size > 0 && heap[0] <= a[i].start)
            heap_pop();                         /* the earliest-free room is free: reuse it */
        heap_push(a[i].end);
    }
    return heap_size;                           /* rooms are never closed, only reused */
}
```

<details><summary>Full program</summary>

```c title="intervals.c"
/* intervals.c: merging intervals, and counting meeting rooms with a min-heap of end times. */
#include <stdio.h>
#include <stdlib.h>

typedef struct {
    int start, end;
} Interval;

static int by_start(const void *p, const void *q)
{
    const Interval *a = p, *b = q;
    return (a->start > b->start) - (a->start < b->start);
}

/* ---- a min-heap of end times (the heap chapter's sift-up and sift-down) ---- */
#define MAXH 100
static int heap[MAXH];
static int heap_size = 0;

static void heap_push(int v)
{
    int i = heap_size++;
    while (i > 0 && heap[(i - 1) / 2] > v) {    /* sift up */
        heap[i] = heap[(i - 1) / 2];
        i = (i - 1) / 2;
    }
    heap[i] = v;
}

static void heap_pop(void)                      /* removes the smallest end time */
{
    int v = heap[--heap_size], i = 0;
    for (;;) {                                  /* sift down */
        int c = 2 * i + 1;
        if (c >= heap_size)
            break;
        if (c + 1 < heap_size && heap[c + 1] < heap[c])
            c++;
        if (heap[c] >= v)
            break;
        heap[i] = heap[c];
        i = c;
    }
    heap[i] = v;
}

/* Merges overlapping intervals in place and returns how many remain.
   The intervals are closed, so [1,3] and [3,5] touch and merge. */
int merge_intervals(Interval a[], int n)
{
    if (n == 0)
        return 0;
    qsort(a, n, sizeof a[0], by_start);
    int m = 0;                                  /* a[0..m] are the merged intervals */
    for (int i = 1; i < n; i++) {
        if (a[i].start <= a[m].end) {           /* overlaps the last merged one */
            if (a[i].end > a[m].end)
                a[m].end = a[i].end;
        } else {
            a[++m] = a[i];                      /* a gap: start a new merged interval */
        }
    }
    return m + 1;
}

/* Meetings are half-open [start, end): a room freed at 6 can host a meeting starting at 6. */
int min_rooms(Interval a[], int n)
{
    qsort(a, n, sizeof a[0], by_start);
    heap_size = 0;                              /* the heap holds one end time per room */
    for (int i = 0; i < n; i++) {
        if (heap_size > 0 && heap[0] <= a[i].start)
            heap_pop();                         /* the earliest-free room is free: reuse it */
        heap_push(a[i].end);
    }
    return heap_size;                           /* rooms are never closed, only reused */
}

int main(void)
{
    Interval m[] = {{8, 10}, {1, 3}, {15, 18}, {2, 6}, {9, 12}};
    int k = merge_intervals(m, 5);
    printf("merged:");
    for (int i = 0; i < k; i++)
        printf(" [%d,%d]", m[i].start, m[i].end);
    printf("\n");

    Interval meet[] = {{1, 5}, {2, 6}, {4, 8}, {6, 9}, {8, 10}};
    printf("rooms needed: %d\n", min_rooms(meet, 5));
    return 0;
}
```

```text output-of="intervals"
merged: [1,6] [8,12] [15,18]
rooms needed: 3
```

</details>

Each meeting costs one push and at most one pop, so the algorithm runs in $\Theta(n \log n)$ time with $O(n)$ extra space. A version without a heap sorts the start times and the end times separately and sweeps both lists with two pointers, adding a room at each start and releasing one at each end that comes no later; the largest count reached is the answer.

The two problems use different conventions on purpose. Merged intervals are closed, so touching intervals merge. Meetings are half-open, so a room freed at 6 is ready for a meeting at 6. An interview answer should state which convention it uses: the meetings $[1,4)$ and $[4,6)$ share one room, but if both are booked through the moment 4, they need two.

<Quiz id="q3" />

## The fractional knapsack {#fractional-knapsack}

A thief's knapsack holds 50 kg. Three sacks of spice are on the shelf, and any part of a sack may be taken, with value in proportion to the weight taken.

| Sack | Value | Weight | Per kg |
|:--|--:|--:|--:|
| 1 | 60 | 10 | 6 |
| 2 | 100 | 20 | 5 |
| 3 | 120 | 30 | 4 |

The greedy rule takes the best value per kilogram first. Sacks 1 and 2 fit whole, using 30 kg for a value of 160. The remaining 20 kg come from sack 3, two thirds of it, worth $20 \times 4 = 80$. The total is 240, and no other load does better.

**Exchange argument.** Suppose an optimal load leaves part of a sack with a higher ratio $r$ on the shelf while it carries some of a sack with a lower ratio $r'$. Swapping $w$ kilograms of the second for $w$ kilograms of the first keeps the weight and changes the value by $w(r - r') > 0$, which contradicts optimality. So an optimal load fills the sacks in order of ratio, which is what the greedy rule does. Sorting by ratio costs $\Theta(n \log n)$ time.

**The 0/1 knapsack is different.** If each sack must be taken whole or left, the same rule takes sacks 1 and 2 for 160, and sack 3 no longer fits in the remaining 20 kg. Sacks 2 and 3 fill the knapsack exactly and are worth 220. The exchange argument breaks because a whole sack cannot be swapped for part of another. The 0/1 knapsack is solved by [dynamic programming](/dynamic-programming-patterns#knapsack).

**Problem.** Ratios that tie do not matter: if sacks 2 and 3 both had 5 per kg, would the total depend on which one the greedy rule takes first?

> [!SOLUTION] Show solution
>
> 1. With equal ratios, every kilogram taken from either sack is worth the same 5.
> 2. After sack 1, the remaining 40 kg are worth $40 \times 5 = 200$ however they are split between sacks 2 and 3, so the total is $60 + 200 = 260$ in either order.
> 3. The order of tied sacks does not change the total, so a sort that breaks ties in any way is correct.

<Quiz id="q4" />

## Huffman coding {#huffman}

A file holds 100 characters made of six letters, with these counts: a 45, b 13, c 12, d 16, e 9 and f 5. A fixed-length code needs 3 bits per letter, since 2 bits name only 4 letters, so the file takes 300 bits. A code that gives frequent letters short codewords can do better.

### Prefix codes {#prefix-codes}

A code is a **prefix code** if no codeword is the beginning of another. Then a bit string can be decoded from left to right without separators: read bits until they spell a codeword, output its letter, and start again.

Every prefix code is a binary tree. The letters are the leaves, a left edge means 0 and a right edge means 1, and the codeword of a letter is the path from the root to its leaf. A letter at depth $d$ costs $d$ bits each time it appears, so the size of the encoded file is

$$
B(T) = \sum_{c} f(c)\, d_T(c),
$$

where $f(c)$ is the count of letter $c$ and $d_T(c)$ is its depth in the tree $T$.

### Huffman's algorithm {#huffman-algorithm}

Huffman's algorithm builds the tree from the bottom up.

1. Make each letter a one-node tree whose weight is the letter's count, and put all the trees in a min-heap.
2. Take out the two lightest trees, make them the two children of a new node whose weight is their sum, and put the new tree back.
3. Repeat until one tree is left.

For the six letters, the merges are:

| Merge | Two lightest | New weight |
|--:|:--|--:|
| 1 | f 5, e 9 | 14 |
| 2 | c 12, b 13 | 25 |
| 3 | 14, d 16 | 30 |
| 4 | 25, 30 | 55 |
| 5 | a 45, 55 | 100 |

![The Huffman tree for the counts a 45, b 13, c 12, d 16, e 9 and f 5. The root has weight 100. Its left child is the leaf a 45, and its right child has weight 55, with children of weight 25 and 30. The child of weight 25 has the leaves c 12 and b 13. The child of weight 30 has a child of weight 14 and the leaf d 16, and the weight-14 child has the leaves f 5 and e 9. Left edges are labelled 0 and right edges 1, which gives the codewords a 0, c 100, b 101, f 1100, e 1101 and d 111.](figures/huffman-tree.svg)

*Figure 3. The Huffman tree for the six letters. Each internal node carries the weight of a merge, and each leaf shows its letter, count and codeword.*

Reading the paths in Figure 3 gives the codewords a 0, b 101, c 100, d 111, e 1101 and f 1100. The encoded file takes

$$
\begin{aligned}
&45 \cdot 1 + 13 \cdot 3 + 12 \cdot 3\\
&\quad + 16 \cdot 3 + 9 \cdot 4 + 5 \cdot 4\\
&\quad = 224 \text{ bits},
\end{aligned}
$$

about 25% less than the 300 bits of the fixed-length code. The same total is the sum of the weights of the merged nodes, $14 + 25 + 30 + 55 + 100 = 224$, because each letter's count is added once for every merge above its leaf, that is, once per bit of its codeword. To decode 01011100, read 0 (a), then 101 (b), then 1100 (f).

The function below keeps the trees in a min-heap of node numbers. When two trees have the same weight, the heap takes the older node first, so the codes are reproducible.

```c id="huffman-build"
/* Builds the tree over the leaves 0..n-1 (n >= 1) and returns the root. */
int huffman(int n)
{
    heap_size = 0;
    for (int i = 0; i < n; i++)
        push(i);
    int next = n;                       /* the next unused node number */
    while (heap_size > 1) {
        int x = pop();                  /* the two lightest trees ... */
        int y = pop();
        freq[next] = freq[x] + freq[y]; /* ... become the children of a new node */
        left[next] = x;                 /* bit 0 leads to the lighter one */
        right[next] = y;
        push(next++);
    }
    return pop();
}
```

<details><summary>Full program</summary>

```c title="huffman.c"
/* huffman.c: Huffman codes built with a min-heap of tree nodes. */
#include <stdio.h>

#define MAXN 64                         /* n letters need 2n - 1 nodes */

int freq[MAXN];                         /* node weight: a letter's count, or a sum */
int left[MAXN], right[MAXN];            /* children; -1 marks a leaf */
char sym[MAXN];                         /* the letter of a leaf */
int heap[MAXN], heap_size;              /* node numbers, lightest on top */

static int lighter(int a, int b)        /* equal weights: the older node first */
{
    return freq[a] < freq[b] || (freq[a] == freq[b] && a < b);
}

static void push(int v)
{
    int i = heap_size++;
    while (i > 0 && lighter(v, heap[(i - 1) / 2])) {
        heap[i] = heap[(i - 1) / 2];
        i = (i - 1) / 2;
    }
    heap[i] = v;
}

static int pop(void)
{
    int top = heap[0], v = heap[--heap_size], i = 0;
    for (;;) {
        int c = 2 * i + 1;
        if (c >= heap_size)
            break;
        if (c + 1 < heap_size && lighter(heap[c + 1], heap[c]))
            c++;
        if (!lighter(heap[c], v))
            break;
        heap[i] = heap[c];
        i = c;
    }
    heap[i] = v;
    return top;
}

/* Builds the tree over the leaves 0..n-1 (n >= 1) and returns the root. */
int huffman(int n)
{
    heap_size = 0;
    for (int i = 0; i < n; i++)
        push(i);
    int next = n;                       /* the next unused node number */
    while (heap_size > 1) {
        int x = pop();                  /* the two lightest trees ... */
        int y = pop();
        freq[next] = freq[x] + freq[y]; /* ... become the children of a new node */
        left[next] = x;                 /* bit 0 leads to the lighter one */
        right[next] = y;
        push(next++);
    }
    return pop();
}

/* Prints the code of every leaf under v and adds depth * count to *bits. */
void print_codes(int v, char code[], int depth, long *bits)
{
    if (left[v] == -1) {
        code[depth] = '\0';
        printf("%c  %-4s  %d x %d\n", sym[v], code, freq[v], depth);
        *bits += (long)freq[v] * depth;
        return;
    }
    code[depth] = '0';
    print_codes(left[v], code, depth + 1, bits);
    code[depth] = '1';
    print_codes(right[v], code, depth + 1, bits);
}

int main(void)
{
    const char letters[] = "abcdef";
    const int count[] = {45, 13, 12, 16, 9, 5};
    int n = 6, total = 0;
    for (int i = 0; i < n; i++) {
        sym[i] = letters[i];
        freq[i] = count[i];
        left[i] = right[i] = -1;
        total += count[i];
    }
    int root = huffman(n);
    char code[MAXN];
    long bits = 0;
    print_codes(root, code, 0, &bits);
    printf("Huffman: %ld bits, fixed length: %d bits\n", bits, 3 * total);
    return 0;
}
```

Each line gives a letter, its codeword, and its count times its codeword length:

```text output-of="huffman"
a  0     45 x 1
c  100   12 x 3
b  101   13 x 3
f  1100  5 x 4
e  1101  9 x 4
d  111   16 x 3
Huffman: 224 bits, fixed length: 300 bits
```

</details>

With $n$ letters the loop makes $n - 1$ merges, each with three heap operations of $O(\log n)$ time, so the whole build takes $O(n \log n)$ time. Ties can be broken in other ways and then give different codewords, and sometimes different codeword lengths, but every Huffman tree has the same smallest total $B(T)$.

A file with a single distinct letter is an edge case: the tree is one leaf at depth 0, and an implementation must still give that letter a one-bit codeword.

### Why Huffman's code is optimal {#huffman-proof}

The proof has the usual two parts.

**Greedy choice.** Let $x$ and $y$ be the two letters with the smallest counts. Some optimal tree has $x$ and $y$ as sibling leaves at the greatest depth. In an optimal tree every internal node has two children, so the deepest level holds a pair of sibling leaves $p$ and $q$. Exchanging $x$ with $p$ moves the more frequent letter up and the less frequent letter down, which cannot increase $B(T)$; exchanging $y$ with $q$ does the same.

**Optimal substructure.** Replace $x$ and $y$ by one new letter $z$ with count $f(x) + f(y)$. A tree $T'$ for the smaller alphabet becomes a tree $T$ for the original one by giving the leaf $z$ the two children $x$ and $y$, and then $B(T) = B(T') + f(x) + f(y)$. The added term does not depend on $T'$, so an optimal $T'$ gives an optimal $T$. Huffman's first merge is exactly this replacement, and the rest of the algorithm solves the smaller alphabet in the same way.

> [!DEEPER] Going deeper: the exchange in numbers, and Huffman codes in practice
>
> **The exchange.** If $x$ at depth $d_x$ is swapped with a deepest leaf $p$ at depth $d_p \ge d_x$, and $f(x) \le f(p)$, the cost changes by
>
> $$
> \begin{aligned}
> &f(x)\,d_p + f(p)\,d_x - f(x)\,d_x - f(p)\,d_p\\
> &\quad = -\bigl(f(p) - f(x)\bigr)\bigl(d_p - d_x\bigr) \le 0.
> \end{aligned}
> $$
>
> **Where they are used.** The DEFLATE format inside gzip, zip and PNG compresses with LZ77 followed by Huffman codes, and baseline JPEG codes its quantised coefficients with Huffman tables. A Huffman code is optimal among codes that give every letter a whole number of bits; arithmetic coding beats it when one letter is very frequent.

<Quiz id="q5" />

## The jump game {#jump-game}

An array gives, for each index, the longest jump allowed from there. Starting at index 0, can you reach the last index (LeetCode 55)? In $[2, 3, 1, 1, 4]$ you can, for example by jumping from 0 to 1 and from 1 to 4. In $[3, 2, 1, 0, 4]$ you cannot: every path lands on index 3, whose value is 0.

The greedy solution keeps one number, `reach`, the farthest index known to be reachable, and walks from left to right. At each index $i \le$ `reach` it sets `reach` to the larger of `reach` and $i + a[i]$. If the walk ever reaches an index beyond `reach`, that index cannot be reached, and nor can anything after it. For $[3, 2, 1, 0, 4]$, `reach` is 3 after index 0 and stays 3 through indices 1, 2 and 3, so index 4 is never reached.

The greedy choice here is to remember only the farthest reach. Every index up to `reach` is reachable, because the index that set `reach` can stop short at any index in between, so nothing is lost by forgetting which jump achieved it.

**The fewest jumps (LeetCode 45).** Think of breadth-first search: the indices reachable with at most $k$ jumps form a prefix $[0, \mathit{end}_k]$. Scanning that prefix and taking the largest $i + a[i]$ gives $\mathit{end}_{k+1}$. For $[2, 3, 1, 1, 4]$ the prefixes end at 0, 2 and 4, so 2 jumps are enough, and no single jump reaches index 4.

```c id="jumps"
/* a[i] is the longest jump allowed from index i. */
bool can_reach_end(const int a[], int n)
{
    int reach = 0;                      /* every index up to reach can be reached */
    for (int i = 0; i < n && i <= reach; i++)
        if (i + a[i] > reach)
            reach = i + a[i];
    return reach >= n - 1;
}

/* Fewest jumps from index 0 to index n - 1; the caller checks reachability first. */
int fewest_jumps(const int a[], int n)
{
    int jumps = 0;
    int end = 0;                        /* the last index reachable with `jumps` jumps */
    int farthest = 0;                   /* the last index reachable with one more jump */
    for (int i = 0; i < n - 1; i++) {
        if (i + a[i] > farthest)
            farthest = i + a[i];
        if (i == end) {                 /* leaving this range costs one more jump */
            jumps++;
            end = farthest;
        }
    }
    return jumps;
}
```

<details><summary>Full program</summary>

```c title="jump.c"
/* jump.c: Jump Game (can the last index be reached?) and Jump Game II (fewest jumps). */
#include <stdbool.h>
#include <stdio.h>

/* a[i] is the longest jump allowed from index i. */
bool can_reach_end(const int a[], int n)
{
    int reach = 0;                      /* every index up to reach can be reached */
    for (int i = 0; i < n && i <= reach; i++)
        if (i + a[i] > reach)
            reach = i + a[i];
    return reach >= n - 1;
}

/* Fewest jumps from index 0 to index n - 1; the caller checks reachability first. */
int fewest_jumps(const int a[], int n)
{
    int jumps = 0;
    int end = 0;                        /* the last index reachable with `jumps` jumps */
    int farthest = 0;                   /* the last index reachable with one more jump */
    for (int i = 0; i < n - 1; i++) {
        if (i + a[i] > farthest)
            farthest = i + a[i];
        if (i == end) {                 /* leaving this range costs one more jump */
            jumps++;
            end = farthest;
        }
    }
    return jumps;
}

int main(void)
{
    int a[] = {2, 3, 1, 1, 4};
    int b[] = {3, 2, 1, 0, 4};
    printf("a: %s, %d jumps\n", can_reach_end(a, 5) ? "reachable" : "stuck", fewest_jumps(a, 5));
    printf("b: %s\n", can_reach_end(b, 5) ? "reachable" : "stuck");
    return 0;
}
```

```text output-of="jump"
a: reachable, 2 jumps
b: stuck
```

</details>

<SeeLink src="verify/see/jump.c" label="Step through both jump games in See" />

Both functions make one pass, so they run in $\Theta(n)$ time and $O(1)$ extra space.

## The gas station problem {#gas-station}

Gas stations stand on a circular road. Station $i$ gives `gas[i]` litres, and driving from station $i$ to the next one uses `cost[i]` litres. The car starts with an empty tank at some station. From which station can it drive once around the circle, or is there none (LeetCode 134)? The same question is often told with petrol pumps and called the circular tour problem.

Write $\mathit{net}_i = \mathit{gas}_i - \mathit{cost}_i$. Trying every start costs $\Theta(n^2)$; two observations reduce it to one pass.

1. **If the nets add up to less than 0, no start works**, because a full circle collects every station's gas and pays every cost.
2. **If the tank runs dry before station $i + 1$ when starting from $s$, no station from $s$ to $i$ can be the start.** The car reached each station $k$ between $s$ and $i$ with a tank of at least 0. Starting at $k$ with an empty tank leaves at most as much fuel at every point up to $i$, so it runs dry before station $i + 1$ as well.

So the algorithm keeps a candidate start $s$ and a running tank. Whenever the tank drops below 0 after station $i$, the next candidate is $i + 1$ and the tank is emptied. When the total is at least 0, the last candidate is the answer.

For four stations with gas 4, 6, 7, 4 and costs 6, 5, 3, 5, the nets are $-2$, 1, 4 and $-1$, and they add up to 2:

| Station | Net | Tank | Start |
|--:|--:|:--|--:|
| 0 | −2 | −2, reset | 1 |
| 1 | 1 | 1 | 1 |
| 2 | 4 | 5 | 1 |
| 3 | −1 | 4 | 1 |

The tank fails at station 0, so station 1 becomes the candidate, and it never fails again. Driving from station 1, the tank holds 1, 5 and 4 after stations 1, 2 and 3, and 2 after station 0 at the end of the circle, the same as the total. Station 2 would also work here. The algorithm returns the lowest-numbered start that works, since every station before the last candidate is ruled out; LeetCode's version promises that the answer is unique.

![Four gas stations on a circle, numbered 0 to 3, each labelled with its net gain: station 0 has −2, station 1 has +1, station 2 has +4 and station 3 has −1. Arrows go around the circle starting at station 1. The tank after each station, starting from station 1, is 1, 5, 4 and finally 2 after station 0.](figures/gas-station.svg)

*Figure 4. The circular tour from station 1. The tank never drops below 0, and it ends at the total of the nets.*

Why does the last candidate work when the total is at least 0? Its run to the end of the array never failed. The stations before it split into stretches, each with a negative sum, and the tank carried in from the end of the array is larger than all their deficits together, since the total is at least 0. The box below gives the full argument.

```c id="circular-tour"
/* Pump i gives gas[i] litres; driving on to pump i + 1 uses cost[i].
   Returns true and sets *start when some start completes the circle. */
bool circular_tour(const int gas[], const int cost[], int n, int *start)
{
    int total = 0;                      /* gas minus cost over the whole circle */
    int tank = 0;                       /* fuel left since the current candidate start */
    int s = 0;                          /* the current candidate start */
    for (int i = 0; i < n; i++) {
        int net = gas[i] - cost[i];
        total += net;
        tank += net;
        if (tank < 0) {                 /* stuck before pump i + 1: no start in s..i works */
            s = i + 1;
            tank = 0;
        }
    }
    if (total < 0)
        return false;                   /* not enough gas in the whole circle */
    *start = s;
    return true;
}
```

<details><summary>Full program</summary>

```c title="gas.c"
/* gas.c: the circular tour (gas station) problem in one pass. */
#include <stdbool.h>
#include <stdio.h>

/* Pump i gives gas[i] litres; driving on to pump i + 1 uses cost[i].
   Returns true and sets *start when some start completes the circle. */
bool circular_tour(const int gas[], const int cost[], int n, int *start)
{
    int total = 0;                      /* gas minus cost over the whole circle */
    int tank = 0;                       /* fuel left since the current candidate start */
    int s = 0;                          /* the current candidate start */
    for (int i = 0; i < n; i++) {
        int net = gas[i] - cost[i];
        total += net;
        tank += net;
        if (tank < 0) {                 /* stuck before pump i + 1: no start in s..i works */
            s = i + 1;
            tank = 0;
        }
    }
    if (total < 0)
        return false;                   /* not enough gas in the whole circle */
    *start = s;
    return true;
}

int main(void)
{
    int gas[] = {4, 6, 7, 4}, cost[] = {6, 5, 3, 5};
    int gas2[] = {1, 2, 3}, cost2[] = {2, 2, 3};
    int s;
    if (circular_tour(gas, cost, 4, &s))
        printf("start at pump %d\n", s);
    if (!circular_tour(gas2, cost2, 3, &s))
        printf("second circle: no start works\n");
    return 0;
}
```

```text output-of="gas"
start at pump 1
second circle: no start works
```

</details>

<SeeLink src="verify/see/gas.c" label="Step through the circular tour in See" />

The function returns a status and passes the start through a pointer, because every index is a possible start and no index can signal failure. It runs in $\Theta(n)$ time and $O(1)$ extra space.

> [!DEEPER] Going deeper: why the last candidate completes the circle
>
> Let $s$ be the last candidate and $T \ge 0$ the total. The resets split the stations $0, \dots, s-1$ into stretches $S_1, \dots, S_m$. Within a stretch every proper prefix has a sum of at least 0, since the tank did not fail there, and the whole stretch has a negative sum. The run from $s$ to $n - 1$ never failed and ends with a tank $R \ge 0$, and $T = R + \sum_j \mathrm{sum}(S_j)$.
>
> Driving on from station $n - 1$, the tank before stretch $S_j$ holds $R + \sum_{\ell < j} \mathrm{sum}(S_\ell)$. The stretches still ahead all have negative sums, so this amount is at least $R + \sum_{\ell} \mathrm{sum}(S_\ell) = T \ge 0$. Inside $S_j$ the tank only adds a proper prefix sum, which is at least 0, so it never drops below 0 before the car is back at $s$.

<Quiz id="q6" />

## The task scheduler with cooldown {#task-scheduler}

A CPU runs tasks named by capital letters, one per time slot. After a task with some letter runs, that letter must wait $n$ slots before it runs again; the CPU may idle. What is the fewest number of slots that finish all the tasks (LeetCode 621)?

For the tasks AAABBB with $n = 2$, the best schedule is A B idle A B idle A B, 8 slots. Running A and B alternately for 6 slots is not allowed, since each A would follow the previous A after only one other slot.

**The greedy rule.** In every slot, run the task that is not cooling down and has the most copies left; idle if every remaining task is cooling down. Taking the most frequent task first matters. With AAABC and $n = 2$, a schedule that runs B and C first is left with three A's and needs B C A idle idle A idle idle A, 9 slots, while A B C A idle idle A needs only 7.

**The formula.** Let $m$ be the largest count of any letter and $k$ the number of letters that have that count. The $m$ copies of any letter with count $m$ need $m - 1$ gaps of at least $n$ slots between them, so they span at least $(m - 1)(n + 1) + 1$ slots. The $k$ letters with count $m$ start in $k$ different slots, so the one that starts last starts at slot $k - 1$ or later (counting from 0), and the schedule lasts at least $(m - 1)(n + 1) + k$ slots. Every task also needs its own slot. Therefore

$$
\begin{aligned}
\text{slots} = \max\bigl(&\text{number of tasks},\\
&(m - 1)(n + 1) + k\bigr).
\end{aligned}
$$

For AAABBB, $m = 3$ and $k = 2$, so the frames need $(3 - 1)(2 + 1) + 2 = 8$ slots, more than the 6 tasks. For AAABBBCCDE with $n = 2$, the frames still need 8 slots, but there are 10 tasks, so the answer is 10 with no idle slot: A B C A B C A B D E.

![Two grids of slots, one row per frame of n + 1 = 3 slots. Top, AAABBB with n = 2: rows A B idle, A B idle, and a last row A B, 8 slots in all, with the two idle slots shaded. Bottom, AAABBBCCDE with n = 2: rows A B C, A B C, and a last row A B D E that runs past the frame width, 10 slots in all with no idle slot.](figures/task-frames.svg)

*Figure 5. The frames of the task scheduler. The most frequent letters fix the frames; extra tasks fill the idle slots first and only then make the schedule longer.*

The formula is a lower bound for every schedule, and a schedule of exactly that length always exists, as the box after the program shows, so the formula gives the answer. The greedy rule reaches the same length. The function below simulates it and prints the schedule; the full program also computes the formula and prints both.

```c id="schedule"
/* Runs one task (or idles) per time slot: among the tasks not cooling down, the one with
   the most copies left. A task run at time t may run again at t + n + 1. */
int schedule(const char *tasks, int n, char out[])
{
    int left[26] = {0}, ready_at[26] = {0}, remaining = 0, t = 0;
    for (const char *p = tasks; *p; p++, remaining++)
        left[*p - 'A']++;
    while (remaining > 0) {
        int best = -1;
        for (int c = 0; c < 26; c++)
            if (left[c] > 0 && ready_at[c] <= t && (best == -1 || left[c] > left[best]))
                best = c;
        if (best == -1) {
            out[t] = '_';               /* everything left is cooling down: idle */
        } else {
            out[t] = (char)('A' + best);
            left[best]--;
            remaining--;
            ready_at[best] = t + n + 1;
        }
        t++;
    }
    out[t] = '\0';
    return t;
}
```

<details><summary>Full program</summary>

```c title="tasks.c"
/* tasks.c: the task scheduler with cooldown, by a greedy simulation and by the formula. */
#include <stdio.h>

/* Runs one task (or idles) per time slot: among the tasks not cooling down, the one with
   the most copies left. A task run at time t may run again at t + n + 1. */
int schedule(const char *tasks, int n, char out[])
{
    int left[26] = {0}, ready_at[26] = {0}, remaining = 0, t = 0;
    for (const char *p = tasks; *p; p++, remaining++)
        left[*p - 'A']++;
    while (remaining > 0) {
        int best = -1;
        for (int c = 0; c < 26; c++)
            if (left[c] > 0 && ready_at[c] <= t && (best == -1 || left[c] > left[best]))
                best = c;
        if (best == -1) {
            out[t] = '_';               /* everything left is cooling down: idle */
        } else {
            out[t] = (char)('A' + best);
            left[best]--;
            remaining--;
            ready_at[best] = t + n + 1;
        }
        t++;
    }
    out[t] = '\0';
    return t;
}

/* The same length in O(len): frames of n + 1 slots around the most frequent task. */
int least_interval(const char *tasks, int n)
{
    int count[26] = {0}, len = 0, top = 0, tied = 0;
    for (const char *p = tasks; *p; p++, len++)
        count[*p - 'A']++;
    for (int c = 0; c < 26; c++)
        if (count[c] > top) {
            top = count[c];
            tied = 1;
        } else if (count[c] == top && top > 0) {
            tied++;
        }
    int framed = (top - 1) * (n + 1) + tied;
    return framed > len ? framed : len;
}

int main(void)
{
    const char *cases[] = {"AAABBB", "AAABBBCCDE"};
    char out[64];
    for (int i = 0; i < 2; i++) {
        int t = schedule(cases[i], 2, out);
        printf("%-10s n = 2: %s, %d slots (formula %d)\n", cases[i], out, t, least_interval(cases[i], 2));
    }
    return 0;
}
```

An underscore marks an idle slot:

```text output-of="tasks"
AAABBB     n = 2: AB_AB_AB, 8 slots (formula 8)
AAABBBCCDE n = 2: ABCABCABDE, 10 slots (formula 10)
```

</details>

The simulation looks at 26 letters per slot, so it takes $O(26 \cdot \text{slots})$ time; a max-heap of counts with a queue of cooling tasks does the same in $O(\text{slots} \cdot \log 26)$. The formula needs only one counting pass, $\Theta(\text{number of tasks})$.

> [!DEEPER] Going deeper: a schedule that meets the bound
>
> Draw the schedule as $m$ rows, read row by row; rows 0 to $m - 2$ are frames of at least $n + 1$ slots, and the last row holds what remains.
>
> 1. Each of the $k$ letters with count $m$ fills one column, one copy in every row, so the last row holds exactly these $k$ letters.
> 2. Each letter with count $m - 1$ fills one column of rows 0 to $m - 2$.
> 3. The other letters, in order of decreasing count, are dealt down the columns over rows 0 to $m - 2$, wrapping to the top of the next column when a column is full.
> 4. Rows shorter than $n + 1$ are padded with idle slots.
>
> Every letter has at most $m$ copies, so its copies land in different rows. Two copies that follow each other in time are either in neighbouring rows at the same column, a whole row apart, or, for a letter of step 3 that wraps, at least two rows apart; in both cases at least $n + 1$ slots apart. If no row grows past $n + 1$ slots, the length is $(m - 1)(n + 1) + k$. If some row does, no padding is needed in any row, and the length is the number of tasks.

<Quiz id="q7" />

## Where greedy fails: making change {#coin-change}

The cashier's rule from the start of the chapter is a greedy algorithm, and with US coins it always uses the fewest coins. Change the coin system to 1, 3 and 4 and make 6. Greedy takes 4, then 1 and 1: three coins. Two coins of 3 are enough.

The exchange argument breaks at the first step. An optimal answer for 6 contains no 4, so the greedy choice is not part of any optimal solution, and no swap can bring the 4 in without adding coins. Coin systems on which greedy is always optimal are called **canonical**; the US and euro coin systems are canonical, while 1, 3, 4 is not.

The coin problem still has optimal substructure: the best way to make 6 is one coin plus the best way to make what is left, for some coin. What it lacks is a way to know which coin without trying them all. Trying each coin and remembering the best answer for every smaller amount is [dynamic programming](/dynamic-programming#coin-min), and it finds the two coins of 3 for 6 in $O(\text{amount} \times \text{coins})$ time. The 0/1 knapsack from the [knapsack section](#fractional-knapsack) fails for the same reason.

So before trusting a greedy rule, try to break it with small inputs, then prove the greedy-choice property for the rule that survives.

> [!DEEPER] Going deeper: when greedy always works
>
> There is an exact characterisation for one large family of problems. Suppose the feasible solutions are the independent sets of a matroid: every subset of an independent set is independent, and a smaller independent set can always be extended by some element of a larger one. Then the greedy rule, taking elements in order of decreasing weight whenever independence is kept, finds a maximum-weight independent set for every choice of non-negative weights, and this property characterises matroids. Kruskal's algorithm is the standard example, because the acyclic sets of edges of a graph form a matroid. Activity selection and Huffman coding are not of this form, which is why each needed its own exchange argument.

<Quiz id="q8" />

## Interview problems {#interview}

The greedy problems asked most often in interviews are the ones in this chapter: Jump Game (55) and Jump Game II (45), Gas Station (134), Merge Intervals (56), Meeting Rooms II (253, Premium) and Task Scheduler (621). Assign Cookies (455), Maximum Units on a Truck (1710), Can Place Flowers (605) and Lemonade Change (860) are easier warm-ups. Four more follow, each with its greedy key.

**Non-overlapping Intervals (435).** Remove the fewest intervals so that the rest do not overlap. How many must go for the eight activities of Figure 1?

> [!SOLUTION] Show solution
>
> 1. The intervals that stay must be compatible, so the fewest removals equal $n$ minus the largest compatible set.
> 2. Earliest finish first keeps A, D and F, so 3 stay.
> 3. The answer is $8 - 3 = 5$ removals.

**Minimum Number of Arrows to Burst Balloons (452).** Each balloon spans a closed interval on the x-axis, and an arrow shot at $x$ bursts every balloon with $x$ inside its interval. For the balloons $[10,16]$, $[2,8]$, $[1,6]$ and $[7,12]$, how many arrows are needed?

> [!SOLUTION] Show solution
>
> 1. Sort by end: $[1,6]$, $[2,8]$, $[7,12]$, $[10,16]$.
> 2. Shoot the first arrow at the first end, 6. It bursts $[1,6]$ and $[2,8]$, which start at or before 6.
> 3. The next balloon not yet burst, $[7,12]$, gets an arrow at 12, which also bursts $[10,16]$.
> 4. 2 arrows are needed. Shooting at the earliest end is the same exchange as in activity selection: an optimal solution can move its first arrow right to that end without missing any balloon.

**Partition Labels (763).** Cut a string into as many pieces as possible so that each letter appears in only one piece. Where should abacdcd be cut?

> [!SOLUTION] Show solution
>
> 1. Record the last index of each letter: a 2, b 1, c 5, d 6.
> 2. Scan from the left and keep `end`, the largest last index seen in the current piece. At index 0 `end` becomes 2, and index 1 (b, last 1) does not change it.
> 3. At index 2 the scan reaches `end`, so the first piece is aba, of length 3.
> 4. The next piece starts at index 3 with `end` 5, and d at index 4 moves it to 6. The second piece is cdcd, of length 4.
> 5. Cutting earlier than `end` would split some letter, and cutting at `end` is always allowed, so the greedy cut gives the most pieces.

**Two City Scheduling (1029).** Send $2n$ people to two cities, $n$ to each, where person $i$ costs $a_i$ to fly to city A and $b_i$ to city B. With costs (10, 20), (30, 200), (400, 50) and (30, 20), what is the cheapest total?

> [!SOLUTION] Show solution
>
> 1. Moving person $i$ from B to A changes the cost by $a_i - b_i$, so the $n$ people with the smallest $a_i - b_i$ should go to A.
> 2. The differences are $-10$, $-170$, 350 and 10. The two smallest belong to (30, 200) and (10, 20).
> 3. Those two fly to A for $30 + 10 = 40$, and the other two fly to B for $20 + 50 = 70$.
> 4. The total is $40 + 70 = 110$. Any other split moves a person with a larger difference into A in place of one with a smaller difference, which an exchange shows cannot be cheaper.

As a last exercise, take the coins 1, 7 and 10 and find the smallest amount for which the cashier's rule uses more coins than necessary.

> [!SOLUTION] Show solution
>
> 1. Below 14, two coins of 7 or 10 together are worth more than the amount, since $7 + 7 = 14$. So any payment uses at most one of them and pays the rest in coins of 1.
> 2. With one coin $c$, the count is $1 + (x - c)$ for the amount $x$, which is smallest for the largest $c$ that fits: exactly the greedy choice. So greedy is optimal for every amount below 14.
> 3. For 14 greedy pays $10 + 1 + 1 + 1 + 1$, five coins, while $7 + 7$ uses two. So 14 is the smallest such amount.

## Sources {#sources}

- D. A. Huffman, "A Method for the Construction of Minimum-Redundancy Codes", Proceedings of the IRE 40(9), 1952, pp. 1098–1101.
- T. H. Cormen, C. E. Leiserson, R. L. Rivest and C. Stein, Introduction to Algorithms, chapter "Greedy Algorithms", for activity selection, the knapsack sacks and the six-letter Huffman example.
- J. Kleinberg and É. Tardos, Algorithm Design, chapter 4, for the "greedy stays ahead" and exchange-argument proof styles and interval partitioning.
