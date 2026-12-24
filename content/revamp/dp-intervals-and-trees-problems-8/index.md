---
title: "DP Intervals and Trees, Round 2, 8: Cheapest Order of Stick Cuts"
slug: "dp-intervals-and-trees-problems-8"
date: "2026-12-24"
updated: "2026-12-24"
description: "Finds the cheapest order in which to make a given set of saw cuts in a stick, when each cut costs the length of the piece it cuts. The chapter builds the interval table over the cut marks and derives its cost."
tags: [data-structures, algorithms, interview-problems, dp-intervals-and-trees, c]
series: "Data Structures and Algorithms"
series_order: 348
teaches: [lc1547-minimum-cost-to-cut-a-stick]
mentions: [zero-one-knapsack, unbounded-knapsack, longest-common-subsequence, edit-distance]
prerequisites: [dynamic-programming-patterns, dp-intervals-and-trees-problems-7]
merged_from: []
---

An interval table describes a stretch of the input by its two ends and builds the answer for a long stretch from the answers for shorter stretches inside it. [Matrix-chain multiplication](/dynamic-programming-patterns#matrix-chain) is the standard example: choose one split point, solve the two sides independently, and fill the table by increasing length so that every smaller stretch is ready when it is needed. The chapter on [bursting bulbs](/dp-intervals-and-trees-problems-3) used the same shape with the last bulb as the split.

This chapter has one problem, a hard one: a saw must cut a stick at several marks, and the cost of a cut depends on how long the piece is at that moment. The order of the cuts is free, so the work lies in finding a state that makes the order irrelevant.

## Cheapest order of stick cuts {#lc1547}

Practise it on LeetCode: 1547. Minimum Cost to Cut a Stick.

A wooden stick is $n$ units long. It carries $m$ marks at distinct whole positions strictly between the two ends, so every mark is at a position from 1 to $n - 1$, and the marks are given in any order. A saw must cut at every mark, one cut at a time, in any order we choose. A cut costs the current length of the piece that it cuts, because after earlier cuts the stick lies in several pieces and each cut goes through one of them. We want the least total cost over all orders. The usual limits are $n$ up to 1000000 and $m$ up to 100.

Our stick has length 12 and the marks 9, 3, 5, 10, deliberately not sorted. The order matters, and three orders show how much:

- Cutting in the given order 9, 3, 5, 10 costs 12 for the first cut. Then 3 cuts the piece from 0 to 9 and costs 9, 5 cuts the piece from 3 to 9 and costs 6, and 10 cuts the piece from 9 to 12 and costs 3. The total is 12 + 9 + 6 + 3 = 30.
- Cutting from left to right, 3, 5, 9, 10, costs 12, then 9 for the piece from 3 to 12, then 7 for the piece from 5 to 12, then 3 for the piece from 9 to 12. The total is 31.
- Cutting in the order 5, 3, 9, 10 costs 12, then 5 for the piece from 0 to 5, then 7 for the piece from 5 to 12, then 3 for the piece from 9 to 12. The total is 27, and this is the least possible.

A rule such as "always cut left to right" is therefore wrong, and so is any other fixed rule that ignores the pieces: the cost of a cut depends on every cut made before it.

<Quiz id="q1" />

### Brute force {#lc1547-brute}

The direct method tries every order of the cuts. A recursive function keeps a flag for each mark that has already been cut. To cut the mark at position `cuts[x]` next, it looks for the nearest cut already made on its left (or the end 0) and on its right (or the end `n`). The difference of the two is the length of the piece being cut, and the cost of this order is that length plus the best cost of the remaining cuts. The program prints 27 for our stick.

With $m$ marks there are $m!$ orders. For 4 marks that is 24 orders, which is nothing. For 10 marks it is 3628800 orders, and for 100 marks the number $100!$ has 158 digits, so no computer can finish. Each order also costs about $m$ steps to evaluate, so the brute force takes $O(m \cdot m!)$ time.

<details><summary>Brute force program</summary>

```c title="cut_cost_brute.c"
#include <stdio.h>

#define MAXM 100

/* Tries every order of the cuts. used[] marks the cuts
   already made; the piece that the next cut at cuts[x]
   splits runs between its nearest made cuts (or 0, n). */
static int try_all(int n, const int cuts[], int m,
                   int used[], int made)
{
    int x, y, lo, hi, cost, rest, best = -1;

    if (made == m)
        return 0;
    for (x = 0; x < m; x++) {
        if (used[x])
            continue;
        lo = 0;
        hi = n;
        for (y = 0; y < m; y++)
            if (used[y]) {
                if (cuts[y] < cuts[x] && cuts[y] > lo)
                    lo = cuts[y];
                if (cuts[y] > cuts[x] && cuts[y] < hi)
                    hi = cuts[y];
            }
        used[x] = 1;
        rest = try_all(n, cuts, m, used, made + 1);
        used[x] = 0;
        cost = hi - lo + rest;
        if (best < 0 || cost < best)
            best = cost;
    }
    return best;
}

int cut_cost_brute(int n, const int cuts[], int m)
{
    int used[MAXM + 2], i;

    for (i = 0; i < m; i++)
        used[i] = 0;
    return try_all(n, cuts, m, used, 0);
}

int main(void)
{
    int cuts[] = {9, 3, 5, 10};

    printf("least cost %d\n", cut_cost_brute(12, cuts, 4));
    return 0;
}
```

```text output-of="cut_cost_brute.c"
least cost 27
```

</details>

### The key observation {#lc1547-idea}

The cost of a cut is the length of the current piece, so the natural state is a piece. A piece is always bounded by two neighbouring boundaries taken from the list made of the position 0, the marks in sorted order, and the position $n$. Sorting is what gives a meaning to "the marks between two boundaries". Number the boundaries $c_0, c_1, \dots, c_{m+1}$ in increasing order, so $c_0 = 0$ and $c_{m+1} = n$. A piece is then a pair `(i, j)`, the stretch from $c_i$ to $c_j$.

Define `dp[i][j]` as the least cost of making every mark that lies strictly between $c_i$ and $c_j$, starting from this one piece. If no mark lies inside, nothing has to be cut and `dp[i][i+1]` is 0.

Otherwise the piece has a first cut, at some mark $c_k$ with `i < k < j`. This cut goes through the whole piece, so it costs $c_j - c_i$. Afterwards the left part from $c_i$ to $c_k$ and the right part from $c_k$ to $c_j$ are separate sticks that never touch again, so the cuts inside them can be planned independently, and each part contributes its own `dp` value. Trying every possible first cut gives

$$\mathrm{dp}[i][j] = \min_{i<k<j}\bigl(\mathrm{dp}[i][k] + \mathrm{dp}[k][j]\bigr) + c_j - c_i$$

The answer for the whole stick is `dp[0][m+1]`. Matrix-chain multiplication chooses the last multiplication of a range, and bulb bursting chooses the last bulb. Here the first cut is the one that splits the piece into independent halves, and the cost of that cut is known at once because the piece is intact when the cut is made. In every case the idea is the same: pick the one event that divides the range into two parts that do not influence each other.

<Quiz id="q2" />

### The solution in C {#lc1547-code}

The function first builds the list of boundaries with an insertion sort of the marks, since there are at most 100 of them, and then fills the table. The first block does the sorting. The array `c` holds 0, the sorted marks and `n`.

```c id="lc1547-core"
/* A stick of length n is cut at the m distinct marks
   cuts[0..m-1] (any order, each in 1..n-1). A cut costs
   the length of the piece it cuts. Returns the least
   total cost over all orders of the cuts. */
int cut_cost(int n, const int cuts[], int m)
{
    int c[MAXM + 2], dp[MAXM + 2][MAXM + 2];
    int i, j, k, len, t, best;

    /* c = 0, the marks sorted, then n */
    c[0] = 0;
    for (i = 1; i <= m; i++) {
        t = cuts[i - 1];
        for (j = i - 1; j >= 1 && c[j] > t; j--)
            c[j + 1] = c[j];
        c[j + 1] = t;
    }
    c[m + 1] = n;
```

The second block is the table. The base cells come first, then the loop over the length `len`, which counts boundary steps, the loop over the left end `i`, and the loop over the first cut `k`.

```c id="lc1547-core-2"
    for (i = 0; i <= m; i++)
        dp[i][i + 1] = 0;
    for (len = 2; len <= m + 1; len++)
        for (i = 0; i + len <= m + 1; i++) {
            j = i + len;
            best = -1;
            for (k = i + 1; k < j; k++) {
                t = dp[i][k] + dp[k][j];
                if (best < 0 || t < best)
                    best = t;
            }
            dp[i][j] = best + c[j] - c[i];
        }
    return dp[0][m + 1];
}
```

<details><summary>Full program</summary>

```c title="cut_cost.c"
#include <stdio.h>

#define MAXM 100

/* A stick of length n is cut at the m distinct marks
   cuts[0..m-1] (any order, each in 1..n-1). A cut costs
   the length of the piece it cuts. Returns the least
   total cost over all orders of the cuts. */
int cut_cost(int n, const int cuts[], int m)
{
    int c[MAXM + 2], dp[MAXM + 2][MAXM + 2];
    int i, j, k, len, t, best;

    /* c = 0, the marks sorted, then n */
    c[0] = 0;
    for (i = 1; i <= m; i++) {
        t = cuts[i - 1];
        for (j = i - 1; j >= 1 && c[j] > t; j--)
            c[j + 1] = c[j];
        c[j + 1] = t;
    }
    c[m + 1] = n;

    for (i = 0; i <= m; i++)
        dp[i][i + 1] = 0;
    for (len = 2; len <= m + 1; len++)
        for (i = 0; i + len <= m + 1; i++) {
            j = i + len;
            best = -1;
            for (k = i + 1; k < j; k++) {
                t = dp[i][k] + dp[k][j];
                if (best < 0 || t < best)
                    best = t;
            }
            dp[i][j] = best + c[j] - c[i];
        }
    return dp[0][m + 1];
}

int main(void)
{
    int cuts[] = {9, 3, 5, 10};

    printf("least cost %d\n", cut_cost(12, cuts, 4));
    return 0;
}
```

</details>

```text id="lc1547-out" output-of="cut_cost.c"
least cost 27
```

<SeeLink src="verify/see/cut_cost_see.c" output="lc1547-out" label="Step through this in See" />

<Quiz id="q3" />

### Trace on our example {#lc1547-trace}

The trace prints the sorting first. After the four inserts the boundaries are 0, 3, 5, 9, 10 and 12, six of them, numbered 0 to 5. The pieces with no mark inside are the five neighbouring pairs, and each has cost 0.

Pieces of length 2 (two boundary steps) contain exactly one mark, so the only first cut is that mark and the cost is the length of the piece. The piece from 0 to 5 costs 5, the piece from 3 to 9 costs 6, the piece from 5 to 10 costs 5 and the piece from 9 to 12 costs 3.

Pieces of length 3 contain two marks and have two candidate first cuts. For the piece from 0 to 9, cutting at 3 first leaves the piece from 3 to 9 on the right, which costs 6 more, so that choice adds 0 + 6 = 6. Cutting at 5 first adds 5 + 0 = 5, so the best is 5 and `dp[0][3]` is 5 + 9 = 14. The same step gives 12 for the piece from 3 to 10 and 10 for the piece from 5 to 12.

Pieces of length 4 have three candidates. For the piece from 3 to 12 the first cut at 5 adds 10, the first cut at 9 adds 6 + 3 = 9 and the first cut at 10 adds 12. Cutting at 9 wins because it separates the short piece from 9 to 12 early, and `dp[1][5]` is 9 + 9 = 18. The piece from 0 to 10 gives 20.

The whole stick has four candidates, and the best first cut is at 5, with 15 for the two parts plus 12 for this cut:

| First cut | Left part + right part |
|---|---|
| 3 | 0 + 18 = 18 |
| 5 | 5 + 10 = 15 |
| 9 | 14 + 3 = 17 |
| 10 | 20 + 0 = 20 |

So `dp[0][5]` is 15 + 12 = 27, and the table agrees with the brute force. The table also records the best order. The first cut is at 5. The left part from 0 to 5 is cut at 3 for 5. In the right part from 5 to 12 the best first cut is at 9, which costs 7 for this cut and leaves a piece from 9 to 12 that the cut at 10 finishes for 3. The order 5, 3, 9, 10 costs 12 + 5 + 7 + 3 = 27, the best order shown earlier. Storing the winning `k` for every cell gives this order without extra search.

<details><summary>Trace of the run</summary>

```text id="lc1547-trace" output-of="cut_cost_trace.c"
insert 9: c = 0 9
insert 3: c = 0 3 9
insert 5: c = 0 3 5 9
insert 10: c = 0 3 5 9 10
marks c = 0 3 5 9 10 12
dp[0][1] = 0 (piece 0 to 3, no cut inside)
dp[1][2] = 0 (piece 3 to 5, no cut inside)
dp[2][3] = 0 (piece 5 to 9, no cut inside)
dp[3][4] = 0 (piece 9 to 10, no cut inside)
dp[4][5] = 0 (piece 10 to 12, no cut inside)
len 2 i 0 j 2 (stick 0 to 5, length 5)
  k 1 (cut at 3): dp[0][1] + dp[1][2] = 0 + 0 = 0 new best 0
  dp[0][2] = best 0 + length 5 = 5
len 2 i 1 j 3 (stick 3 to 9, length 6)
  k 2 (cut at 5): dp[1][2] + dp[2][3] = 0 + 0 = 0 new best 0
  dp[1][3] = best 0 + length 6 = 6
len 2 i 2 j 4 (stick 5 to 10, length 5)
  k 3 (cut at 9): dp[2][3] + dp[3][4] = 0 + 0 = 0 new best 0
  dp[2][4] = best 0 + length 5 = 5
len 2 i 3 j 5 (stick 9 to 12, length 3)
  k 4 (cut at 10): dp[3][4] + dp[4][5] = 0 + 0 = 0 new best 0
  dp[3][5] = best 0 + length 3 = 3
len 3 i 0 j 3 (stick 0 to 9, length 9)
  k 1 (cut at 3): dp[0][1] + dp[1][3] = 0 + 6 = 6 new best 6
  k 2 (cut at 5): dp[0][2] + dp[2][3] = 5 + 0 = 5 new best 5
  dp[0][3] = best 5 + length 9 = 14
len 3 i 1 j 4 (stick 3 to 10, length 7)
  k 2 (cut at 5): dp[1][2] + dp[2][4] = 0 + 5 = 5 new best 5
  k 3 (cut at 9): dp[1][3] + dp[3][4] = 6 + 0 = 6
  dp[1][4] = best 5 + length 7 = 12
len 3 i 2 j 5 (stick 5 to 12, length 7)
  k 3 (cut at 9): dp[2][3] + dp[3][5] = 0 + 3 = 3 new best 3
  k 4 (cut at 10): dp[2][4] + dp[4][5] = 5 + 0 = 5
  dp[2][5] = best 3 + length 7 = 10
len 4 i 0 j 4 (stick 0 to 10, length 10)
  k 1 (cut at 3): dp[0][1] + dp[1][4] = 0 + 12 = 12 new best 12
  k 2 (cut at 5): dp[0][2] + dp[2][4] = 5 + 5 = 10 new best 10
  k 3 (cut at 9): dp[0][3] + dp[3][4] = 14 + 0 = 14
  dp[0][4] = best 10 + length 10 = 20
len 4 i 1 j 5 (stick 3 to 12, length 9)
  k 2 (cut at 5): dp[1][2] + dp[2][5] = 0 + 10 = 10 new best 10
  k 3 (cut at 9): dp[1][3] + dp[3][5] = 6 + 3 = 9 new best 9
  k 4 (cut at 10): dp[1][4] + dp[4][5] = 12 + 0 = 12
  dp[1][5] = best 9 + length 9 = 18
len 5 i 0 j 5 (stick 0 to 12, length 12)
  k 1 (cut at 3): dp[0][1] + dp[1][5] = 0 + 18 = 18 new best 18
  k 2 (cut at 5): dp[0][2] + dp[2][5] = 5 + 10 = 15 new best 15
  k 3 (cut at 9): dp[0][3] + dp[3][5] = 14 + 3 = 17
  k 4 (cut at 10): dp[0][4] + dp[4][5] = 20 + 0 = 20
  dp[0][5] = best 15 + length 12 = 27
least cost 27
table, row i, column j:
   .   0   5  14  20  27
   .   .   0   6  12  18
   .   .   .   0   5  10
   .   .   .   .   0   3
   .   .   .   .   .   0
```

</details>

<Quiz id="q4" />

### Cost and edge cases {#lc1547-cost}

**Time.** Every cell `dp[i][j]` with `i < j - 1` loops over the boundaries strictly between `i` and `j`. Each run of the three loops corresponds to a triple of boundaries with `i < k < j`, and each triple occurs exactly once. There are $m + 2$ boundaries, so the number of triples is $\binom{m+2}{3}$. For our 4 marks this is $\binom{6}{3} = 20$, which is exactly the number of candidate lines in the trace. For 100 marks it is $\binom{102}{3} = 171700$ steps, which is instant. The count grows like $m^3 / 6$, so the time is $O(m^3)$. The insertion sort adds at most about $m^2 / 2$ shifts, which the cubic term dominates. The brute force on 10 marks needs 3628800 orders, while this table needs $\binom{12}{3} = 220$ steps.

The length of the stick does not enter the running time, because $n$ only appears in additions. A stick of length 1000000 with 3 marks is as cheap as one of length 12 with 3 marks.

**Space.** The arrays `c` and `dp` have $(m + 2)^2$ cells at most, which is $102 \times 102$ integers of 4 bytes, about 41 kilobytes. The space is $O(m^2)$.

**Overflow.** A cut costs at most $n$ and there are at most $m$ cuts, so every total is at most $1000000 \times 100 = 100000000$, well below the largest 32-bit int 2147483647. The variable `best` starts at -1, which means "no candidate yet", so no large sentinel is added to anything. Sticks with a larger $n \times m$ need a 64-bit type.

**Edge cases.**

- No marks: the loops never run and the answer is `dp[0][1]` = 0. A stick of length 7 with no marks costs 0.
- One mark: the single cut goes through the whole stick, so the cost is $n$. For length 7 and mark 4 the cost is 7.
- All positions marked: for length 6 and marks 1 to 5 the cost is 16, and the reversed input 5 to 1 gives 16 too. The input order never matters because the marks are sorted first.
- Very long stick: for length 1000000 and marks 500000, 1 and 999999 the cost is 2000000, found as fast as for a short stick.
- Distinct marks inside 1 to $n - 1$ are promised. A mark at 0 or at $n$ would be a cut that does nothing, and a repeated mark would give a piece of length zero, so remove such marks first if the input might contain them.

> [!NOTE] Interview corner
> **Say aloud.** Trying every order takes $m!$ steps, which is too many for 100 marks. The cost of a cut is the length of the piece at that moment, so I make a piece the state: two neighbouring boundaries `i` and `j` from the sorted marks with 0 and `n` added at the ends. In a piece, the first cut at some `k` costs the whole piece and leaves two independent pieces, so `dp[i][j]` is the best sum of the two parts plus the length. The base case is a piece with no mark inside, which costs 0. I fill by increasing length and the answer is `dp[0][m+1]`. Time is $O(m^3)$, space is $O(m^2)$, and $n$ plays no part.
>
> **Follow-ups.** Print the order of cuts by storing the best `k` for each cell and recursing on the two parts, as with matrix chain. Ask whether $O(m^3)$ can be improved: the best `k` of a cell lies between the best `k` of its two neighbouring cells, which is Knuth's optimisation and gives $O(m^2)$, usually mentioned without coding it. Ask what changes for a huge $n$: only the integer type. Ask why greedy fails: left to right costs 31 on our stick while the best is 27. Related problems are matrix-chain multiplication and bursting bulbs, where one element splits the range.
>
> **Classic mistakes.** Forgetting to sort the marks, or forgetting the two boundaries 0 and `n`. Adding `c[k]` instead of `c[j] - c[i]`. Filling the table with `i` and `j` both increasing, which reads cells that are not computed yet. Looping `k` from `i` to `j` instead of strictly between them. Returning `dp[0][m]` instead of `dp[0][m+1]`. Starting `best` at 0 so that it never improves, or at the largest int so that adding to it overflows.

<Quiz id="q5" />

## The pattern behind the table {#family}

The stick problem asks for the best order of a set of operations whose cost depends on the current neighbours. Choosing the first cut of a piece turns that into two smaller pieces of the same kind. The table over pairs of boundaries stores each piece once, the length loop fills shorter pieces first, and the three loops give a cubic running time in the number of marks. The sorted marks with the two ends as sentinels, the base case of an empty piece and the strict range of `k` are the three details that decide whether the code is right.

For practice, change the cost so that a cut costs the number of marks still on the piece instead of its length. Only the added term changes. Then fill the matrix-chain table by hand for five matrices next to the stick table and compare the loops.
