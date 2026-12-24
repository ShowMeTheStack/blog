---
title: "DP One Dimension, Round 2, 9: Frog Crossing with Jump Sizes"
slug: "dp-one-dimension-problems-9"
date: "2026-12-24"
updated: "2026-12-24"
description: "A frog crosses a river by hopping from stone to stone, and each hop may be one unit shorter, equal or one unit longer than the one before. The chapter shows why the pair of stone and last hop is the state, and fills a table of these states in quadratic time."
tags: [data-structures, algorithms, interview-problems, dp-one-dimension, c]
series: "Data Structures and Algorithms"
series_order: 334
teaches: [lc403-frog-jump]
mentions: [overlapping-subproblems, optimal-substructure, memoization, tabulation]
prerequisites: [dynamic-programming, dp-one-dimension-problems-8]
merged_from: []
---

The [previous chapter](/dp-one-dimension-problems-8) solved stock trading by naming the situation of the trader: holding a share or not, and how many trades are already used. That is the habit of [dynamic programming](/dynamic-programming#state-design) in general. A **state** is the smallest piece of information that decides everything the future can do, and once the state is chosen, the answers for different states depend on each other in a simple way.

This chapter has one problem, a frog on a river. Here the state has two parts, so the table has two dimensions even though the input is a single list of positions. The chapter tries every hop first, then finds the state, then fills the table and derives its cost.

## Frog crossing a river of stones {#lc403}

Practise it on LeetCode: 403. Frog Jump.

A river has $n$ stones at whole-number positions $pos[0] = 0 < pos[1] < \dots < pos[n-1]$, measured from the start bank. A frog stands on stone 0. Its first hop must be exactly 1 unit long. After a hop of $k$ units, its next hop is $k - 1$, $k$ or $k + 1$ units long. Hops go forward only, a hop of 0 units is not allowed, and every hop must land exactly on a stone. The function returns 1 if the frog can reach the last stone and 0 if it cannot. In C the stones are an array, and the contract allows up to 2000 of them.

Our first example has the stones 0 1 3 4 6 9, which is $n = 6$. The frog can hop 1, 2, 1, 2 and 3 units: from 0 to 1, from 1 to 3, from 3 to 4, from 4 to 6 and from 6 to 9. Each hop differs from the one before by at most 1, so the answer is yes.

Our second example has the stones 0 1 2 5 8, which is $n = 5$. The frog hops from 0 to 1 and from 1 to 2, both of length 1. On stone 2 with a last hop of 1, the next hop is 1 or 2 units (a hop of 0 is not allowed), so the frog would land on position 3 or 4, and there is no stone at either place. The stone at position 5 is 3 units away, which is one unit too far. The answer is no.

### Brute force {#lc403-brute}

The direct plan asks a question about a situation: standing on stone $i$ after a hop of $k$ units, can the frog reach the last stone? The program tries the three hop sizes $k - 1$, $k$ and $k + 1$, skips any size that is 0 or less, scans the later stones for the one at exactly that distance, and asks the same question from there. At the start the "last hop" is 0, so the only size left is 1, which is the rule for the first hop without a special case.

Every hop can branch into up to 3 choices, and a path may contain up to $n - 1$ hops, so the number of paths grows exponentially with the number of stones. A river with many stones close together makes this worse, because the same situation (the same stone with the same last hop) is reached again through many different earlier hops, and each time the whole search below it is repeated. The program in the box runs this plan on both examples.

<details><summary>Brute force program</summary>

```c title="frog_cross_brute.c"
#include <stdio.h>

/* Brute force: try every hop. go() asks whether the frog,
   standing on stone i after a hop of k units, can reach
   the last stone. It tries k - 1, k and k + 1, finds the
   landing stone by a scan and recurses. Up to 3 choices
   per hop, so the paths grow exponentially. */
static int go(const int pos[], int n, int i, int k)
{
    int step, j;
    if (i == n - 1)
        return 1;
    for (step = k - 1; step <= k + 1; step++) {
        if (step <= 0)
            continue;
        for (j = i + 1; j < n; j++)
            if (pos[j] == pos[i] + step
                && go(pos, n, j, step))
                return 1;
    }
    return 0;
}

int frog_cross_brute(const int pos[], int n)
{
    return go(pos, n, 0, 0);
}

int main(void)
{
    int a[] = {0, 1, 3, 4, 6, 9};
    int b[] = {0, 1, 2, 5, 8};
    printf("stones 0 1 3 4 6 9: %s\n",
           frog_cross_brute(a, 6) ? "yes" : "no");
    printf("stones 0 1 2 5 8:   %s\n",
           frog_cross_brute(b, 5) ? "yes" : "no");
    return 0;
}
```

```text output-of="frog_cross_brute.c"
stones 0 1 3 4 6 9: yes
stones 0 1 2 5 8:   no
```

</details>

<Quiz id="q1" />

### The key observation {#lc403-idea}

What the frog can still do depends on two facts only: which stone it stands on and how long its last hop was. How it got there does not matter. So the state is the pair (stone, last hop), and the table `can[j][k]` records whether stone $j$ can be reached by a hop of exactly $k$ units.

The table is small enough because the last hop is short. The first hop is 1 unit and each later hop is at most 1 unit longer than the one before, so the $m$-th hop is at most $m$ units. A frog standing on stone $j$ has made at most $j$ hops, since every hop moves past at least one stone. Therefore the last hop into stone $j$ is at most $j$, and the hop sizes that can ever appear are 0 to $n - 1$. That gives about $n$ stones times about $n$ hop sizes, which is $n^2$ states: 4000000 for $n = 2000$, instead of exponentially many paths.

The rule that fills the table is read from the other side. Take two stones $i < j$ and let $step = pos[j] - pos[i]$, which is the only hop that joins them. The frog can land on $j$ with this hop exactly when it could stand on $i$ after a hop of $step - 1$, $step$ or $step + 1$ units. In the table, `can[j][step]` is 1 if `can[i][step - 1]`, `can[i][step]` or `can[i][step + 1]` is 1. The start is `can[0][0] = 1`: stone 0 with a last hop of 0, from which the next hop is 1. The answer is yes when some `can[n - 1][k]` is 1.

Two limits keep the loops safe. Positions increase, so once $step > n$ for one $j$, every later stone is even farther and the inner loop can stop. And since $step \le n$ at the test, the largest column read is $step + 1 = n + 1$, so each row needs $n + 2$ columns.

<Quiz id="q2" />

### The solution in C {#lc403-code}

The function builds the table row by row. The first block declares the table and sets the start. The table is `static` because 2000 rows of 2002 bytes are about 4 MB, which is far too much for the stack, and the loop clears the first $n$ rows before the start cell is set, so that a second call does not see old values.

```c id="lc403-core"
/* pos[] holds the positions of n stones in increasing
   order, the first at 0. The frog stands on the first
   stone. Its first hop is 1 unit long; after a hop of k
   units the next hop is k - 1, k or k + 1 units, always
   forward and never 0, and it must land exactly on a
   stone. Returns 1 if the frog can reach the last stone,
   else 0. */
int frog_cross(const int pos[], int n)
{
    /* can[j][k]: stone j is reached by a hop of k units */
    static char can[MAXN][MAXN + 2];
    int i, j, k, step;
    for (i = 0; i < n; i++)
        memset(can[i], 0, (size_t)(n + 2));
    /* on stone 0 with "last hop" 0: the next hop is 1 */
    can[0][0] = 1;
```

The second block is the double loop. Stones are visited from left to right, so when the loop reaches stone `i`, row `i` is final, because each cell of a row is set only from rows with a smaller index. For each later stone `j` the code computes the hop `step`, stops the inner loop when the hop exceeds `n`, and sets `can[j][step]` when one of the three neighbouring cells of row `i` is set. The last loop looks for any set cell in the last row.

```c id="lc403-core-2"
    for (i = 0; i < n; i++)
        for (j = i + 1; j < n; j++) {
            step = pos[j] - pos[i];
            /* a hop of k units needs k stones before it */
            if (step > n)
                break;
            if (can[i][step - 1] || can[i][step]
                || can[i][step + 1])
                can[j][step] = 1;
        }
    for (k = 0; k <= n; k++)
        if (can[n - 1][k])
            return 1;
    return 0;
}
```

<details><summary>Full program</summary>

```c title="frog_cross.c"
#include <stdio.h>
#include <string.h>

/* at most 2000 stones */
#define MAXN 2000

/* pos[] holds the positions of n stones in increasing
   order, the first at 0. The frog stands on the first
   stone. Its first hop is 1 unit long; after a hop of k
   units the next hop is k - 1, k or k + 1 units, always
   forward and never 0, and it must land exactly on a
   stone. Returns 1 if the frog can reach the last stone,
   else 0. */
int frog_cross(const int pos[], int n)
{
    /* can[j][k]: stone j is reached by a hop of k units */
    static char can[MAXN][MAXN + 2];
    int i, j, k, step;
    for (i = 0; i < n; i++)
        memset(can[i], 0, (size_t)(n + 2));
    /* on stone 0 with "last hop" 0: the next hop is 1 */
    can[0][0] = 1;
    for (i = 0; i < n; i++)
        for (j = i + 1; j < n; j++) {
            step = pos[j] - pos[i];
            /* a hop of k units needs k stones before it */
            if (step > n)
                break;
            if (can[i][step - 1] || can[i][step]
                || can[i][step + 1])
                can[j][step] = 1;
        }
    for (k = 0; k <= n; k++)
        if (can[n - 1][k])
            return 1;
    return 0;
}

int main(void)
{
    int a[] = {0, 1, 3, 4, 6, 9};
    int b[] = {0, 1, 2, 5, 8};
    printf("stones 0 1 3 4 6 9: %s\n",
           frog_cross(a, 6) ? "yes" : "no");
    printf("stones 0 1 2 5 8:   %s\n",
           frog_cross(b, 5) ? "yes" : "no");
    return 0;
}
```

</details>

```text id="lc403-out" output-of="frog_cross.c"
stones 0 1 3 4 6 9: yes
stones 0 1 2 5 8:   no
```

<SeeLink src="verify/see/frog_cross.c" output="lc403-out" label="Step through this in See" />

### Trace on our example {#lc403-trace}

The trace prints one line for every pair of stones that the loops look at, in the order of the code. Take the first example, stones 0 1 3 4 6 9.

From stone 0, the first stone at position 1 is 1 unit away. The three cells `can[0][0]`, `can[0][1]` and `can[0][2]` are tested, and `can[0][0]` is set, so `can[1][1]` becomes 1. The stone at position 3 is 3 units away, which would need `can[0][2]`, `can[0][3]` or `can[0][4]`. None is set, so the answer for this pair is no. The stones at positions 4 and 6 give no for the same reason. The stone at position 9 is 9 units away, which is more than $n = 6$, so the inner loop stops.

From stone 1 (position 1) the stone at position 3 is 2 units away. The cell `can[1][1]` is set, so `can[2][2]` becomes 1. The other two stones are 3 and 5 units away, and no set cell in row 1 supports them.

From stone 2 (position 3) there are two hops that work. The stone at position 4 is 1 unit away and `can[2][2]` is set, so `can[3][1]` becomes 1. The stone at position 6 is 3 units away and `can[2][2]` is again inside the range 2 to 4, so `can[4][3]` becomes 1. The stone at position 9 is 6 units away and fails.

From stone 3 (position 4) the stone at position 6 is 2 units away, `can[3][1]` is set, and `can[4][2]` becomes 1. The stone at position 9 is 5 units away and fails. From stone 4 (position 6) the last stone is 3 units away, and `can[4][2]` is set, so `can[5][3]` becomes 1. The last row has a set cell, so the answer is yes.

In total 6 cells were set after the start cell, and they are `can[1][1]`, `can[2][2]`, `can[3][1]`, `can[4][3]`, `can[4][2]` and `can[5][3]`. Reading them backwards gives the hops: `can[5][3]` came from `can[4][2]`, which came from `can[3][1]`, then `can[2][2]`, `can[1][1]` and the start. These are the hops 1, 2, 1, 2 and 3 of the example.

In the second example, stones 0 1 2 5 8, only `can[1][1]` and `can[2][1]` are set. From stone 2 (position 2) the stone at position 5 is 3 units away, which needs `can[2][2]`, `can[2][3]` or `can[2][4]`, and none of them is set. The stone at position 8 is farther than $n = 5$ units away. From stone 1 the stone at position 5 is 4 units away and fails too, and from stone 3 the last stone is 3 units away and fails. The last row stays empty, so the answer is no, as the program printed.

<details><summary>Trace of the run</summary>

```text id="lc403-trace" output-of="frog_cross_trace.c"
== stones 0 1 3 4 6 9 (n = 6)
can[0][0] = 1: the frog stands on stone 0
from stone 0 (pos 0):
  to stone 1 (pos 1), step 1: can[0][0] or can[0][1] or can[0][2]: yes, can[1][1] = 1
  to stone 2 (pos 3), step 3: can[0][2] or can[0][3] or can[0][4]: no
  to stone 3 (pos 4), step 4: can[0][3] or can[0][4] or can[0][5]: no
  to stone 4 (pos 6), step 6: can[0][5] or can[0][6] or can[0][7]: no
  to stone 5 (pos 9), step 9 > n = 6: stop
from stone 1 (pos 1):
  to stone 2 (pos 3), step 2: can[1][1] or can[1][2] or can[1][3]: yes, can[2][2] = 1
  to stone 3 (pos 4), step 3: can[1][2] or can[1][3] or can[1][4]: no
  to stone 4 (pos 6), step 5: can[1][4] or can[1][5] or can[1][6]: no
  to stone 5 (pos 9), step 8 > n = 6: stop
from stone 2 (pos 3):
  to stone 3 (pos 4), step 1: can[2][0] or can[2][1] or can[2][2]: yes, can[3][1] = 1
  to stone 4 (pos 6), step 3: can[2][2] or can[2][3] or can[2][4]: yes, can[4][3] = 1
  to stone 5 (pos 9), step 6: can[2][5] or can[2][6] or can[2][7]: no
from stone 3 (pos 4):
  to stone 4 (pos 6), step 2: can[3][1] or can[3][2] or can[3][3]: yes, can[4][2] = 1
  to stone 5 (pos 9), step 5: can[3][4] or can[3][5] or can[3][6]: no
from stone 4 (pos 6):
  to stone 5 (pos 9), step 3: can[4][2] or can[4][3] or can[4][4]: yes, can[5][3] = 1
from stone 5 (pos 9):
last stone 5: reached by a hop of 3, answer yes
== stones 0 1 2 5 8 (n = 5)
can[0][0] = 1: the frog stands on stone 0
from stone 0 (pos 0):
  to stone 1 (pos 1), step 1: can[0][0] or can[0][1] or can[0][2]: yes, can[1][1] = 1
  to stone 2 (pos 2), step 2: can[0][1] or can[0][2] or can[0][3]: no
  to stone 3 (pos 5), step 5: can[0][4] or can[0][5] or can[0][6]: no
  to stone 4 (pos 8), step 8 > n = 5: stop
from stone 1 (pos 1):
  to stone 2 (pos 2), step 1: can[1][0] or can[1][1] or can[1][2]: yes, can[2][1] = 1
  to stone 3 (pos 5), step 4: can[1][3] or can[1][4] or can[1][5]: no
  to stone 4 (pos 8), step 7 > n = 5: stop
from stone 2 (pos 2):
  to stone 3 (pos 5), step 3: can[2][2] or can[2][3] or can[2][4]: no
  to stone 4 (pos 8), step 6 > n = 5: stop
from stone 3 (pos 5):
  to stone 4 (pos 8), step 3: can[3][2] or can[3][3] or can[3][4]: no
from stone 4 (pos 8):
last stone 4: never reached, answer no
```

</details>

<Quiz id="q3" />

### Cost and edge cases {#lc403-cost}

**Time.** The loops look at each pair of stones $i < j$ at most once, which is $n(n-1)/2$ pairs, and each pair costs three table reads. For $n = 2000$ there are 1999000 pairs and about 6 million reads. The time is $O(n^2)$. The table is correct because a cell is set only when a legal earlier cell exists, and every legal path to the last stone leaves a set cell in the last row, which follows by induction on the number of hops.

**Space.** The table has $n \times (n + 2)$ cells of 1 byte each, so the space is $O(n^2)$, which is 4004000 bytes for $n = 2000$. The brute force uses no table but takes exponential time.

**Edge cases.** These all come out of the same code without special handling.

- One stone, `[0]`: the frog is already on the last stone, and `can[0][0]` is set, so the answer is yes.
- The first hop must be 1. For the stones 0 2 the table only allows the hop 1 from `can[0][0]`, and the hop 2 would need `can[0][1]`, `can[0][2]` or `can[0][3]`. The answer is no.
- A gap that grows too fast. For 0 1 4 the second hop would be 3 units after a hop of 1, and the answer is no.
- Hops that grow by 1 each time. The stones 0 1 3 6 10 15 21 need hops 1, 2, 3, 4, 5 and 6, each one longer than the last, so the answer is yes. If the last stone is moved to 22, the last hop would be 7 after a hop of 5, and the answer is no.
- A huge gap such as 0 1 1000000000: the step is far above $n$, the loop stops at once and no table cell is read outside its row. The answer is no, and the positions fit in an `int`.
- Duplicates, negative positions and all-equal positions cannot occur, because the positions are strictly increasing and start at 0.

> [!NOTE] Interview corner
> **Say aloud.**
> 1. "A plain recursion on the pair (stone, last hop) tries up to three hops each time, which is exponential."
> 2. "The same pair repeats, so the state is (stone, last hop), and the last hop into stone $j$ is at most $j$. That is about $n^2$ states."
> 3. "Bottom-up, for each pair of stones the hop is fixed, so I check three earlier cells in the row of the first stone."
> 4. "Time and space are both $O(n^2)$."
>
> **Usual follow-ups.** Print the hops by walking the table backwards or by storing the previous stone. Keep a set of reachable hop sizes per stone instead of a full table, which has the same worst case but is much smaller on typical rivers. Let the first hop have any length by setting `can[0][k]` for all $k$. Allow backward hops, and the problem turns into reachability in a graph of states.
>
> **Classic mistakes.** Allowing a hop of 0. Letting the first hop be 2. Using only $n$ columns, so that the test reads column $n + 1$ outside the row. Placing the 4 MB table on the stack. Checking only whether the last stone is within the biggest possible hop, which is a greedy rule and gives wrong answers. Forgetting to stop the inner loop when the hop is huge.

<Quiz id="q4" />

## What this problem added {#close}

The frog problem needs a table with two dimensions because the state has two parts, the stone and the last hop. The way to find such a state is to ask what the future depends on, and then to bound each part. Here the bound on the hop size, at most $j$ on stone $j$, is what turns an exponential search into about $n^2$ cells. The table is filled in an order where every cell reads only cells that are already final, and the answer is read from the last row.
