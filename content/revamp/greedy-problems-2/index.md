---
title: "Greedy 2: Can You Reach the End and Fewest Jumps"
slug: "greedy-problems-2"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two jump-game problems solved with one left-to-right pass that tracks the furthest reachable cell: deciding whether the last cell can be reached, and counting the fewest hops to get there."
tags: [data-structures, algorithms, interview-problems, greedy, c]
series: "Data Structures and Algorithms"
series_order: 141
teaches: [lc55-jump-game, lc45-jump-game-ii]
mentions: [jump-game]
prerequisites: [greedy-algorithms, greedy-problems-1]
merged_from: []
---

A greedy algorithm makes the choice that looks best now and never takes it back, and it is correct when an exchange argument shows that the choice cannot hurt. The chapter on [greedy algorithms](/greedy-algorithms) proved this for intervals and Huffman codes and gave a short [jump game](/greedy-algorithms#jump-game) example. The [first greedy problem chapter](/greedy-problems-1) used the rule on cookies, boxes, flower beds and change. This chapter solves the jump game properly, in two forms.

A frog stands on cell 0 of a row of cells. Each cell holds the longest hop the frog may make from there. The first problem asks whether the frog can reach the last cell at all. The second asks for the fewest hops that get it there. Both are solved by one pass from left to right that remembers a single number, the furthest cell reachable so far.

## Can the frog reach the end? {#lc55}

Practise it on LeetCode: 55. Jump Game.

The cells are numbered $0$ to $n - 1$ and the frog starts on cell 0. From cell $i$ it may hop forward by any length from 1 up to `a[i]`, so `a[i]` is the longest hop allowed there, and a cell holding 0 traps the frog. The task is to decide whether the frog can reach cell $n - 1$. The number $n$ is at least 1.

Our example is `a` = 2, 4, 1, 0, 0, 3, 1 with $n = 7$. The answer is yes: the frog hops 1 from cell 0 to cell 1, then 4 from cell 1 to cell 5, then 1 from cell 5 to cell 6. The two zeros on cells 3 and 4 do no harm because the long hop from cell 1 flies over them. The second example is 2, 1, 0, 0, 5 with $n = 5$. Cells 2 and 3 hold zeros, and no hop from cells 0 or 1 reaches past cell 2, so the answer is no.

### Brute force {#lc55-brute}

The direct method tries every hop length from every cell and asks the same question again from the cell where the frog lands. The recursion `go_brute` does exactly this and returns as soon as one sequence of hops reaches the last cell.

If every cell allows a long hop, each of the $n - 2$ cells between the first and the last is either visited or jumped over, so there are $2^{n-2}$ different hop sequences. For $n = 7$ that is 32 sequences, which is nothing. For $n = 30$ it is $2^{28}$, more than 268 million, and every extra cell doubles the work. Remembering for each cell whether it is a dead end removes the repetition and gives $O(n^2)$ time, which is still too slow when $n$ is $10^5$ and the hops are long.

<details><summary>Brute force program</summary>

```c title="jump_reach_brute.c"
#include <stdio.h>

/* Brute force: from cell i try every hop length
   1 .. a[i], recursively. Exponential. */
int go_brute(const int a[], int n, int i)
{
    int len;
    if (i == n - 1)
        return 1;
    for (len = 1; len <= a[i] && i + len < n; len++)
        if (go_brute(a, n, i + len))
            return 1;
    return 0;
}

int can_reach_brute(const int a[], int n)
{
    return go_brute(a, n, 0);
}

int main(void)
{
    int a[] = {2, 4, 1, 0, 0, 3, 1};
    int b[] = {2, 1, 0, 0, 5};
    printf("first row: %s\n", can_reach_brute(a, 7) ? "yes" : "no");
    printf("second row: %s\n", can_reach_brute(b, 5) ? "yes" : "no");
    return 0;
}
```

```text output-of="jump_reach_brute.c"
first row: yes
second row: no
```

</details>

### The key observation {#lc55-idea}

Walk through the cells from left to right and keep `reach`, the furthest cell the frog can get to using the cells examined so far. Two facts make this one number enough.

First, every cell from 0 up to `reach` can be stood on. The hop that produced `reach` may be shortened to land on any earlier cell, so the reachable cells form one unbroken block that starts at cell 0. Second, no cell beyond `reach` can be stood on. A hop starts on a reachable cell $i \le$ `reach` and ends at most at $i + $ `a[i]`, and every such value has already been folded into `reach`.

The pass follows from these facts. At cell $i$, if $i$ is larger than `reach`, the frog cannot stand here, nothing further right can be reached either, and the answer is no. Otherwise the frog can stand on $i$, and from there it gets as far as $i + $ `a[i]`, so `reach` becomes the larger of the old `reach` and $i + $ `a[i]`. As soon as `reach` is at least $n - 1$ the answer is yes. The frog never needs to decide which hops to use, only how far the best of them reaches.

### The solution in C {#lc55-code}

The function has one loop over the cells. The test `i > reach` comes first, because a cell beyond the block cannot contribute anything. The update uses a comparison and not a plain assignment, since a later cell with a short hop must not pull `reach` back. The early return when `reach >= n - 1` ends the loop as soon as the last cell is covered, so the last cell's own value is never needed. The program below prints one line for each of our two rows.

```c id="lc55-core"
int can_reach(const int a[], int n)
{
    int reach = 0, i;
    for (i = 0; i < n; i++) {
        if (i > reach)
            return 0;
        if (i + a[i] > reach)
            reach = i + a[i];
        if (reach >= n - 1)
            return 1;
    }
    return 0;
}
```

<details><summary>Full program</summary>

```c title="jump_reach.c"
#include <stdio.h>

/* a[i] is the longest hop allowed from cell i.
   Returns 1 if the last cell can be reached
   from cell 0, otherwise 0. n is at least 1. */
int can_reach(const int a[], int n)
{
    int reach = 0, i;
    for (i = 0; i < n; i++) {
        if (i > reach)
            return 0;
        if (i + a[i] > reach)
            reach = i + a[i];
        if (reach >= n - 1)
            return 1;
    }
    return 0;
}

int main(void)
{
    int a[] = {2, 4, 1, 0, 0, 3, 1};
    int b[] = {2, 1, 0, 0, 5};
    int r1, r2;
    r1 = can_reach(a, 7);
    r2 = can_reach(b, 5);
    printf("first row: %s\n", r1 ? "yes" : "no");
    printf("second row: %s\n", r2 ? "yes" : "no");
    return 0;
}
```

</details>

```text id="lc55-out" output-of="jump_reach.c"
first row: yes
second row: no
```

<SeeLink src="verify/see/jump_reach.c" output="lc55-out" label="Step through this in See" />

### Trace on our example {#lc55-trace}

The trace lists, for every cell, the value of `reach` before and after the update. For the first row, `reach` starts at 0. Cell 0 holds 2, so `reach` becomes 2. Cell 1 holds 4 and $1 + 4 = 5$ is further, so `reach` becomes 5. Cells 2, 3 and 4 give $2 + 1 = 3$, $3 + 0 = 3$ and $4 + 0 = 4$, none of which beats 5, so `reach` stays at 5; the two zeros are harmless. Cell 5 holds 3, and $5 + 3 = 8$ is at least $n - 1 = 6$, so the function returns 1 for yes without looking at cell 6.

In the second row, cell 0 holds 2 and `reach` becomes 2. Cell 1 gives $1 + 1 = 2$ and cell 2 gives $2 + 0 = 2$, so `reach` stays at 2. Cell 3 is beyond `reach`, so the frog is stuck and the function returns 0 for no.

<details><summary>Trace of the run</summary>

```text id="lc55-trace" output-of="jump_reach_trace.c"
== first row, n = 7
i = 0, a[i] = 2, reach = 0: i + a[i] = 2 is further, reach becomes 2
i = 1, a[i] = 4, reach = 2: i + a[i] = 5 is further, reach becomes 5
i = 2, a[i] = 1, reach = 5: i + a[i] = 3 is not further, reach stays 5
i = 3, a[i] = 0, reach = 5: i + a[i] = 3 is not further, reach stays 5
i = 4, a[i] = 0, reach = 5: i + a[i] = 4 is not further, reach stays 5
i = 5, a[i] = 3, reach = 5: i + a[i] = 8 is further, reach becomes 8, reach >= n - 1 = 6, answer 1
== second row, n = 5
i = 0, a[i] = 2, reach = 0: i + a[i] = 2 is further, reach becomes 2
i = 1, a[i] = 1, reach = 2: i + a[i] = 2 is not further, reach stays 2
i = 2, a[i] = 0, reach = 2: i + a[i] = 2 is not further, reach stays 2
i = 3, a[i] = 0, reach = 2: i is beyond reach, stuck, answer 0
```

</details>

### Cost and edge cases {#lc55-cost}

The loop runs at most $n$ times. Each round makes one comparison with `reach`, one addition, one comparison to update it and one comparison with $n - 1$, which is a constant amount of work, so the time is $n$ rounds times a constant, that is $O(n)$. The only extra memory is `reach` and `i`, so the space is $O(1)$. For $n = 30$ the brute force may examine more than 268 million sequences while this loop makes at most 30 rounds.

Edge cases:

- $n = 1$: the frog is already on the last cell. In round 0 `reach` becomes $0 + $ `a[0]`, which is at least $n - 1 = 0$, so the answer is yes whatever `a[0]` holds, even 0.
- $n = 2$ with `a[0]` equal to 0: `reach` stays 0, cell 1 is beyond it and the answer is no.
- A first hop much longer than the row, such as 1000: `reach` becomes large, the function returns at once, and nothing is read beyond the array because `reach` is only a number.
- Zeros: a zero does not decide anything by itself. It matters only when `reach` equals its index, as at cell 3 of the second row after `reach` stopped at 2.
- Overflow: $i + $ `a[i]` can overflow an `int` if `a[i]` is close to the largest `int`. Ask for the limits on `a[i]`, or compare `a[i]` with `n - 1 - i` first.

> [!NOTE] Interview corner
> **What to say aloud.** "I scan left to right and keep the furthest index I can reach. If I ever stand on an index beyond it, I am stuck and return false. Otherwise I take the maximum of `reach` and $i + $ `a[i]`, and I return true as soon as `reach` covers the last index. It takes $O(n)$ time and $O(1)$ space." Then dry-run one array with a zero that can be jumped over and one with a zero that cannot.
>
> **Usual follow-ups.** The same answer comes from scanning backwards: keep `last_good`, the leftmost cell known to reach the end, and move it to $i$ whenever $i + $ `a[i]` is at least `last_good`; the answer is yes if it ends at 0. To print one path, remember which cell set `reach`. The fewest hops is the next problem. If the frog may also hop backwards, the cells and hops form a graph and a breadth-first search is needed.
>
> **Classic mistakes.** Treating every zero as a dead end. Writing `reach = i + a[i]` without the maximum. Looping while `i < reach`, which skips the last cell. Forgetting $n = 1$.

<Quiz id="q1" />

<Quiz id="q2" />

## Fewest hops to the end {#lc45}

Practise it on LeetCode: 45. Jump Game II.

The cells and the rules are the same, but now the frog wants the fewest hops from cell 0 to cell $n - 1$. We also allow the answer $-1$ for a row where the last cell cannot be reached, so that every input has an answer. For $n = 1$ the answer is 0.

Our example is `a` = 3, 2, 4, 1, 1, 1, 5, 1, 1 with $n = 9$. The answer is 3 hops, for example from cell 0 to cell 2, from cell 2 to cell 6, and from cell 6 to cell 8. The second example is 1, 1, 0, 3, 1 with $n = 5$: the frog crawls to cell 2, which holds a zero, and the answer is $-1$.

### Brute force {#lc45-brute}

The direct method keeps `best[i]`, the fewest hops found so far to reach cell $i$. It starts with `best[0]` equal to 0 and every other cell marked unreachable. For each cell that has been reached, it tries every hop length and lowers `best` at the landing cell if the new count is smaller. The answer is `best[n - 1]`.

Each cell tries up to `a[i]` hops, so the time is $O(n \cdot L)$, where $L$ is the longest hop. When hops are long this is about $n^2 / 2$ relaxations, which is about $5 \times 10^9$ for $n = 10^5$. Trying every path and keeping the shortest is slower still.

<details><summary>Brute force program</summary>

```c title="min_hops_brute.c"
#include <stdio.h>

#define INF 1000000

/* Brute force: best[i] = fewest hops to reach cell i,
   filled by trying every hop from every reached cell. O(n * longest hop). */
int min_hops_brute(const int a[], int n)
{
    int best[256], i, len;
    for (i = 0; i < n; i++)
        best[i] = INF;
    best[0] = 0;
    for (i = 0; i < n; i++) {
        if (best[i] == INF)
            continue;
        for (len = 1; len <= a[i] && i + len < n; len++)
            if (best[i] + 1 < best[i + len])
                best[i + len] = best[i] + 1;
    }
    return best[n - 1] == INF ? -1 : best[n - 1];
}

int main(void)
{
    int a[] = {3, 2, 4, 1, 1, 1, 5, 1, 1};
    int b[] = {1, 1, 0, 3, 1};
    printf("first row: %d hops\n", min_hops_brute(a, 9));
    printf("second row: %d\n", min_hops_brute(b, 5));
    return 0;
}
```

```text output-of="min_hops_brute.c"
first row: 3 hops
second row: -1
```

</details>

### The key observation {#lc45-idea}

Think in rounds. After 0 hops the frog is on cell 0. After 1 hop it can be on any cell up to `a[0]`; call the last of them `end`. After 2 hops it can be on any cell up to the best $i + $ `a[i]` over the cells $i$ of the first round, and so on. Round $k + 1$ reaches exactly as far as the best $i + $ `a[i]` among the cells of round $k$, and the answer is the first round whose end is at least $n - 1$.

For our first row, cell 0 holds 3, so one hop reaches cells 0 to 3. Among those cells the best value of $i + $ `a[i]` is $2 + 4 = 6$, so two hops reach cells up to 6. Among cells 0 to 6 the best is $6 + 5 = 11$, which passes the last cell 8, so three hops are enough. The frog never has to choose which cell of a round to land on. It keeps only `far`, the best reach seen among the cells of the current round, and when the scan passes `end` it pays one more hop and sets `end` to `far`.

This is [breadth-first search](/graph-traversal#bfs) in disguise. Level $k$ is the block of cells that need exactly $k$ hops, and every level is an interval, so one pair of numbers describes a whole level instead of a queue. The scan stops before the last cell because standing on the last cell costs no further hop. If the scan reaches `end` and `far` has not moved beyond the current cell, nothing reaches further and the answer is $-1$.

### The solution in C {#lc45-code}

The loop visits each cell once and keeps three numbers: `hops`, the hops paid so far, `end`, the last cell of the current round, and `far`, the best reach found. Each cell first updates `far`. When the scan arrives at `end`, the current round is finished and the frog must hop. If `far` is not beyond `i`, the function returns $-1$. Otherwise `hops` grows by one and `end` becomes `far`; if that already covers the last cell the loop stops. The program below prints one line per row.

```c id="lc45-core"
int min_hops(const int a[], int n)
{
    int hops = 0, end = 0, far = 0, i;
    for (i = 0; i < n - 1; i++) {
        if (i + a[i] > far)
            far = i + a[i];
        if (i == end) {
            if (far <= i)
                return -1;
            hops++;
            end = far;
            if (end >= n - 1)
                break;
        }
    }
    return hops;
}
```

<details><summary>Full program</summary>

```c title="min_hops.c"
#include <stdio.h>

/* a[i] is the longest hop allowed from cell i.
   Returns the fewest hops from cell 0 to the last
   cell, or -1 if it cannot be reached. n >= 1. */
int min_hops(const int a[], int n)
{
    int hops = 0, end = 0, far = 0, i;
    for (i = 0; i < n - 1; i++) {
        if (i + a[i] > far)
            far = i + a[i];
        if (i == end) {
            if (far <= i)
                return -1;
            hops++;
            end = far;
            if (end >= n - 1)
                break;
        }
    }
    return hops;
}

int main(void)
{
    int a[] = {3, 2, 4, 1, 1, 1, 5, 1, 1};
    int b[] = {1, 1, 0, 3, 1};
    int r1, r2;
    r1 = min_hops(a, 9);
    r2 = min_hops(b, 5);
    printf("first row: %d hops\n", r1);
    printf("second row: %d\n", r2);
    return 0;
}
```

</details>

```text id="lc45-out" output-of="min_hops.c"
first row: 3 hops
second row: -1
```

<SeeLink src="verify/see/min_hops.c" output="lc45-out" label="Step through this in See" />

### Trace on our example {#lc45-trace}

For the first row, `far`, `end` and `hops` start at 0. At cell 0, `far` becomes 3, and since $i$ equals `end` the frog takes its first hop: `hops` is 1 and `end` is 3. Cell 1 gives $1 + 2 = 3$, so `far` stays 3. Cell 2 gives $2 + 4 = 6$, so `far` becomes 6, but the scan is still inside the first round. At cell 3, which equals `end`, the value $3 + 1 = 4$ does not change `far`; the round is over and the second hop is taken, so `hops` is 2 and `end` is 6. Cells 4 and 5 give 5 and 6 and change nothing. At cell 6, `far` becomes $6 + 5 = 11$, the scan reaches `end` again, the third hop is taken, `end` becomes 11, which is at least $n - 1 = 8$, and the loop stops with 3.

In the second row, cell 0 sets `far` to 1 and the first hop takes `end` to 1. Cell 1 sets `far` to 2 and the second hop takes `end` to 2. At cell 2 the value $2 + 0 = 2$ leaves `far` at 2, the scan has reached `end` and `far` is not beyond cell 2, so the function returns $-1$.

<details><summary>Trace of the run</summary>

```text id="lc45-trace" output-of="min_hops_trace.c"
== first row, n = 9
i = 0, a[i] = 3: far = 3, end = 0, hops = 0, i == end: take a hop, hops = 1, end = 3
i = 1, a[i] = 2: far = 3, end = 3, hops = 1
i = 2, a[i] = 4: far = 6, end = 3, hops = 1
i = 3, a[i] = 1: far = 6, end = 3, hops = 1, i == end: take a hop, hops = 2, end = 6
i = 4, a[i] = 1: far = 6, end = 6, hops = 2
i = 5, a[i] = 1: far = 6, end = 6, hops = 2
i = 6, a[i] = 5: far = 11, end = 6, hops = 2, i == end: take a hop, hops = 3, end = 11, end >= n - 1 = 8, stop
answer 3
== second row, n = 5
i = 0, a[i] = 1: far = 1, end = 0, hops = 0, i == end: take a hop, hops = 1, end = 1
i = 1, a[i] = 1: far = 2, end = 1, hops = 1, i == end: take a hop, hops = 2, end = 2
i = 2, a[i] = 0: far = 2, end = 2, hops = 2, i is the end of this hop and far <= i: stuck, answer -1
```

</details>

### Cost and edge cases {#lc45-cost}

The loop runs at most $n - 1$ times with constant work per round. The branch that takes a hop runs at most once per cell and moves `end` strictly to the right, so it adds nothing to the order of growth. The time is $O(n)$ and the space is $O(1)$, against $O(n \cdot L)$ for the table of the brute force.

Edge cases:

- $n = 1$: the loop does not run and the answer is 0.
- $n = 2$ with `a[0]` equal to 0: at cell 0, `far` is 0 and `end` is 0, so the function returns $-1$.
- All ones, such as 1, 1, 1, 1: every cell is its own round and the answer is $n - 1 = 3$ hops.
- A first hop longer than the row, such as 1000, 0, 0: one hop, and the early `break` stops the loop.
- A zero that nothing jumps over: the scan reaches `end` with `far` equal to $i$ and returns $-1$. This happens exactly when the first problem answers no.

> [!NOTE] Interview corner
> **What to say aloud.** "This is a breadth-first search where each level is a block of cells. `far` is the best reach of the current block and `end` is where the block ends. When I walk past `end` I pay one hop and move `end` to `far`. It takes $O(n)$ time and $O(1)$ space." To justify the greedy step, add that any path of $h$ hops stays inside the first $h$ blocks, so no path can be shorter than the block count.
>
> **Usual follow-ups.** Printing the path: remember the cell that gave `far` in each block. A cost per hop breaks the greedy rule and needs dynamic programming or a shortest-path algorithm. Hops in both directions need a queue and a visited array. At most $k$ hops allowed: run the same scan and compare `hops` with $k$.
>
> **Classic mistakes.** Counting a hop every time `far` grows, which counts too many. Letting the loop reach the last cell, which can add one hop too many. Updating `end` before `far` has taken the value of the current cell. Missing the $-1$ guard, which gives a wrong answer or a loop that never ends on a row with an unjumpable zero.

<Quiz id="q3" />

<Quiz id="q4" />

## One frontier for both problems {#summary}

Both problems keep one number about the cells already seen: the furthest cell the frog can reach. The first problem scans once, keeps `reach` as the maximum of $i + $ `a[i]`, and answers no as soon as a cell lies beyond it. The second splits the scan into rounds of equal hop count, keeps `far` for the current round, and pays a hop each time the scan passes `end`. Both run in $O(n)$ time and $O(1)$ space, against exponential or quadratic time for trying every hop.

To practise, run the two functions on 2, 1, 3, 0, 1 and on 3, 2, 0, 0, 1, and write down `reach`, `far`, `end` and `hops` for each cell before you check them against the program. Then change the rule so that the frog may hop backwards as well, and think about which parts of the argument stop working.

<Quiz id="q5" />
