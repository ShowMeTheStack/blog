---
title: "Dynamic Programming Patterns: Knapsack, Strings, Intervals and Trees"
slug: "dynamic-programming-patterns"
date: "2026-12-14"
updated: "2026-12-14"
description: "Most dynamic programming problems in courses and interviews follow a handful of patterns. This chapter works through the knapsack table, the two-string table, interval DP, DP on trees and DP over subsets, and shows how to save memory and how to read the chosen solution back out of a table."
tags: [algorithms, dynamic-programming, knapsack, longest-common-subsequence, edit-distance, matrix-chain-multiplication, c, interview-preparation]
series: "Data Structures and Algorithms"
series_order: 49
teaches: [zero-one-knapsack, unbounded-knapsack, longest-common-subsequence, edit-distance, matrix-chain-multiplication, dp-on-trees, bitmask-dp, dp-space-optimization, reconstructing-dp-solutions]
mentions: [overlapping-subproblems, optimal-substructure, memoization, tabulation, dp-state-design, coin-change-count-ways, greedy-vs-dp, fractional-knapsack, house-robber, tree-diameter, tree-recursion-pattern, postorder, bitmask-subsets, np-hard]
prerequisites: [dynamic-programming, binary-tree-problems, bit-manipulation]
merged_from: []
---

[Dynamic programming](/dynamic-programming) solves a problem by naming its subproblems, writing the answer of each one in terms of smaller ones, and filling a table so that every subproblem is solved once. The hard step is always the first: deciding what a subproblem is. This chapter shows the five shapes of state that cover most problems you will meet in a course or an interview, each on one classic problem: a prefix of the items and a capacity (knapsack), a prefix of each of two strings (longest common subsequence and edit distance), a contiguous interval (matrix-chain multiplication), a subtree (house robber on a tree), and a subset written as a bitmask (the travelling salesman). Along the way it shows how to shrink a table to one or two rows and how to read the chosen solution back out of a full table.

**Prerequisites:** [Dynamic programming](/dynamic-programming) for memoization, tabulation and [the recipe](/dynamic-programming#state-design) of state, recurrence, base cases and evaluation order; [recursive tree problems](/binary-tree-problems#pattern) for functions that return a value from each subtree; [bit manipulation](/bit-manipulation#bitmask-subsets) for sets stored as bits.

## 0/1 knapsack: items and capacity {#knapsack}

A thief has a knapsack that holds a total weight of at most $W$ and a list of $n$ items, each with a weight $w_i$ and a value $v_i$. Each item is either taken whole or left behind, which is what "0/1" means. The goal is the largest total value whose total weight is at most $W$. The same problem appears as choosing projects under a budget, or as loading a truck.

The running example has $W = 7$ and four items:

| Item | A | B | C | D |
|---|---|---|---|---|
| Weight | 1 | 3 | 4 | 5 |
| Value | 1 | 4 | 5 | 7 |

A greedy rule that takes items in order of value per unit of weight fails here. D has the best ratio, 7/5, so greedy takes D and has 2 units of room left; B and C no longer fit, and A adds 1, for a total value of 8. Taking B and C instead uses all 7 units and is worth 9. Greedy by ratio is optimal only when items can be cut into fractions, as in the [fractional knapsack](/greedy-algorithms#fractional-knapsack).

**The state.** Decide about the items one at a time. After deciding about the first $i$ items, all that matters for the rest is how much capacity is left, so define

$$
\begin{aligned}
K[i][c] = {}&\text{best value from the first } i\\
&\text{items with capacity } c.
\end{aligned}
$$

**The recurrence.** For item $i$ (weight $w_i$, value $v_i$) there are two choices. Leaving it gives $K[i-1][c]$. Taking it, which needs $w_i \le c$, gives $v_i$ plus the best from the earlier items in the remaining capacity:

$$
\begin{aligned}
K[i][c] = \max\bigl(&K[i-1][c],\\
&K[i-1][c - w_i] + v_i\bigr).
\end{aligned}
$$

When $w_i > c$ only the first term exists. The base cases are $K[0][c] = 0$ for every $c$, since no items give no value. Each row reads only the row above it, so the table is filled row by row.

Two cells of Figure 1 show the rule at work. For $K[3][7]$, item C has weight 4 and value 5: leaving it gives $K[2][7] = 5$, and taking it gives $K[2][3] + 5 = 4 + 5 = 9$, so the cell holds 9. For $K[4][7]$, item D has weight 5 and value 7: leaving it gives $K[3][7] = 9$, while taking it gives $K[3][2] + 7 = 1 + 7 = 8$, so D is left and the answer is $K[4][7] = 9$.

![A table with five rows and eight columns. The rows are labelled 0 items, then +A with weight 1 and value 1, +B with weight 3 and value 4, +C with weight 4 and value 5, and +D with weight 5 and value 7. The columns are capacities 0 to 7. Row 0 is all zeros; row A is 0 then 1 everywhere; row B is 0, 1, 1, 4, 5, 5, 5, 5; row C is 0, 1, 1, 4, 5, 6, 6, 9; row D is 0, 1, 1, 4, 5, 7, 8, 9. Highlighted cells trace the walk back from the bottom-right 9: straight up to row C at capacity 7, then to row B at capacity 3, then to row A at capacity 0 and to row 0. The steps at C and B are marked as taken.](figures/knapsack-table.svg)

*Figure 1. The 0/1 knapsack table for the running example. The highlighted walk from the corner reads the chosen items back: C and B.*

The table has $(n+1)(W+1)$ cells, each filled in constant time, so the algorithm takes $\Theta(nW)$ time and as much space. That looks polynomial, but $W$ is a number written with about $\log_2 W$ bits, so the running time grows exponentially with the length of the input. Such an algorithm is called pseudo-polynomial: it is fast when the capacity is a small number and useless when it is $10^{18}$. No polynomial algorithm for 0/1 knapsack is known; [the chapter on intractability](/p-np-and-intractability#pseudo-polynomial) explains why none is expected.

The same recurrence can also be written top-down, as a function $\text{best}(i, c)$ with a memo table, as in [the previous chapter](/dynamic-programming#memo-and-table). It then computes only the pairs $(i, c)$ reachable from $(n, W)$, which can be far fewer than the whole table when the weights are large.

```c id="knap-table"
// K[i][c]: best value using the first i items with capacity c
int K[N + 1][CAP + 1];

int knapsack(void) {
    for (int i = 1; i <= N; i++) {
        for (int c = 0; c <= CAP; c++) {
            K[i][c] = K[i - 1][c];               // skip item i-1
            int w = wt[i - 1];
            if (w <= c && K[i - 1][c - w] + val[i - 1] > K[i][c])
                K[i][c] = K[i - 1][c - w] + val[i - 1];   // take it
        }
    }
    return K[N][CAP];
}

void print_items(void) {
    int c = CAP;
    for (int i = N; i >= 1; i--) {
        if (K[i][c] != K[i - 1][c]) {   // the value changed: taken
            printf(" %c", name[i - 1]);
            c -= wt[i - 1];
        }
    }
    printf("\n");
}
```

The arrays `wt` and `val` hold the items in the order A, B, C, D, so table row $i$ uses `wt[i - 1]`. A global array starts at zero, which provides row 0.

<SeeLink src="verify/see/knapsack.c" label="Watch the table fill in See" />

### Reading the chosen items back {#knapsack-reconstruct}

The table gives the best value, and the items that achieve it can be read back from the same table. Start at the corner $K[n][W]$ and go up one row at a time. If $K[i][c] = K[i-1][c]$, the best value for this cell is reachable without item $i$, so leave it out and stay in the same column. Otherwise item $i$ must have been taken: record it and move left by its weight, to column $c - w_i$.

In Figure 1 the walk starts at $K[4][7] = 9$. The cell above also holds 9, so D is not taken. $K[3][7] = 9$ differs from $K[2][7] = 5$, so C is taken and the walk moves to capacity $7 - 4 = 3$. $K[2][3] = 4$ differs from $K[1][3] = 1$, so B is taken and the capacity becomes 0, where nothing more fits. The chosen items are B and C, with weight 7 and value 9. `print_items` does exactly this walk, so it finds C before B.

When both choices give the same value, the walk prefers to leave the item out, so it reports one of the optimal sets. Every walk costs only $O(n)$ steps, but it needs the whole table, which matters for the next idea.

<details><summary>Full program</summary>

```c title="knapsack.c"
#include <stdio.h>

#define N 4
#define CAP 7
#define MAXW 10

const char name[N] = {'A', 'B', 'C', 'D'};
const int wt[N] = {1, 3, 4, 5};
const int val[N] = {1, 4, 5, 7};

// K[i][c]: best value using the first i items with capacity c
int K[N + 1][CAP + 1];

int knapsack(void) {
    for (int i = 1; i <= N; i++) {
        for (int c = 0; c <= CAP; c++) {
            K[i][c] = K[i - 1][c];               // skip item i-1
            int w = wt[i - 1];
            if (w <= c && K[i - 1][c - w] + val[i - 1] > K[i][c])
                K[i][c] = K[i - 1][c - w] + val[i - 1];   // take it
        }
    }
    return K[N][CAP];
}

void print_items(void) {
    int c = CAP;
    for (int i = N; i >= 1; i--) {
        if (K[i][c] != K[i - 1][c]) {   // the value changed: taken
            printf(" %c", name[i - 1]);
            c -= wt[i - 1];
        }
    }
    printf("\n");
}

// one row; 0/1 scans capacities downwards, unlimited copies upwards
int knap_row(int cap, int unlimited) {
    int dp[MAXW + 1] = {0};
    for (int i = 0; i < N; i++) {
        int w = wt[i], v = val[i];
        if (unlimited) {
            for (int c = w; c <= cap; c++)
                if (dp[c - w] + v > dp[c]) dp[c] = dp[c - w] + v;
        } else {
            for (int c = cap; c >= w; c--)
                if (dp[c - w] + v > dp[c]) dp[c] = dp[c - w] + v;
        }
    }
    return dp[cap];
}

int main(void) {
    printf("0/1, capacity 7: best %d, items", knapsack());
    print_items();
    printf("one row, capacity 7: %d\n", knap_row(CAP, 0));
    printf("0/1, capacity 10: %d\n", knap_row(10, 0));
    printf("unlimited copies, capacity 10: %d\n", knap_row(10, 1));
    return 0;
}
```

```text output-of="knapsack.c"
0/1, capacity 7: best 9, items C B
one row, capacity 7: 9
0/1, capacity 10: 13
unlimited copies, capacity 10: 14
```

</details>

<Quiz id="q1" />

### One row, scanned from right to left {#knapsack-one-row}

Row $i$ reads only row $i-1$, and only at columns $c$ and $c - w_i$, which are never to the right of $c$. So a single array `dp` of length $W + 1$ can hold the table if each new row overwrites the old one in the right order. Scan the capacities from $W$ down to $w_i$: when `dp[c]` is updated, `dp[c - w]` to its left has not been overwritten yet and still holds row $i-1$.

The order matters. Suppose the only item is B, with weight 3 and value 4, and the capacity is 7. Scanning upwards sets `dp[3]` to 4 first, and later `dp[6]` becomes `dp[3]` + 4 = 8, which counts B twice. Scanning downwards computes `dp[7]`, `dp[6]` and the rest from entries that are still 0, so every entry is at most 4, as it should be.

```c id="knap-row"
// one row; 0/1 scans capacities downwards, unlimited copies upwards
int knap_row(int cap, int unlimited) {
    int dp[MAXW + 1] = {0};
    for (int i = 0; i < N; i++) {
        int w = wt[i], v = val[i];
        if (unlimited) {
            for (int c = w; c <= cap; c++)
                if (dp[c - w] + v > dp[c]) dp[c] = dp[c - w] + v;
        } else {
            for (int c = cap; c >= w; c--)
                if (dp[c - w] + v > dp[c]) dp[c] = dp[c - w] + v;
        }
    }
    return dp[cap];
}
```

The time is still $\Theta(nW)$, and the space drops to $\Theta(W)$. The price is the walk back: once a row is overwritten, the comparisons that identified the chosen items are gone. To keep both, store one bit per cell that records whether the item was taken, which is $nW$ bits instead of $nW$ integers.

## Unbounded knapsack: unlimited copies {#unbounded}

In the unbounded knapsack every item may be taken any number of times. Taking item $i$ now leaves a problem in which item $i$ is still available, so the "take" term reads the current row:

$$
\begin{aligned}
K[i][c] = \max\bigl(&K[i-1][c],\\
&K[i][c - w_i] + v_i\bigr).
\end{aligned}
$$

In one array this is the upward scan that was wrong for 0/1 knapsack: when `dp[c]` is updated, `dp[c - w]` already includes item $i$, which is exactly what unlimited copies need. The two problems differ in the code only by the direction of one loop. With the items of the running example and capacity 10, the 0/1 answer is 13 (A, C and D, weight 10), while with unlimited copies two copies of D give 14.

[Counting the ways to make change](/dynamic-programming#coin-ways) is the same pattern with a sum in place of the maximum. The loop over coins is outside and the amounts run upwards, so each multiset of coins is counted once; swapping the two loops counts every ordering of the coins separately, which answers a different question.

<Quiz id="q2" />

## Longest common subsequence: two strings {#lcs}

A **subsequence** of a string keeps some of its characters in their original order: ONE is a subsequence of STONE, and so is SNE, but NO is not. A substring is a subsequence whose characters are contiguous. The **longest common subsequence** (LCS) of two strings is a longest string that is a subsequence of both. The LCS of STONE and LONGEST is ONE, of length 3. The `diff` tool and version control systems compare files line by line this way, and LCS of DNA sequences is a basic measure of similarity.

**The state.** Compare the strings from the left. A subproblem is a prefix of each, so for strings $x$ of length $m$ and $y$ of length $n$ define $L[i][j]$ as the LCS length of the first $i$ characters of $x$ and the first $j$ characters of $y$.

**The recurrence.** Look at the last characters of the two prefixes, $x_i$ and $y_j$.

$$
\begin{aligned}
L[i][j] &= L[i-1][j-1] + 1\\
&\qquad \text{if } x_i = y_j,\\
L[i][j] &= \max(L[i-1][j],\, L[i][j-1])\\
&\qquad \text{otherwise.}
\end{aligned}
$$

If the last characters match, some LCS ends with that pair: an LCS that does not use both of them can be changed to end with this pair without becoming shorter. If they differ, the two cannot both be the last character of a common subsequence, so one of them can be dropped, and the better of the two choices wins. The base cases are $L[i][0] = L[0][j] = 0$, since an empty prefix has only the empty subsequence. Each cell reads its upper, left and upper-left neighbours, so the table is filled row by row, left to right.

For example, $L[3][2]$ compares STO with LO. Their last characters are both O, so $L[3][2] = L[2][1] + 1 = 0 + 1 = 1$.

![A table with six rows for the empty prefix and the letters S, T, O, N, E, and eight columns for the empty prefix and the letters L, O, N, G, E, S, T. Row S is all 0 except 1 under S and under T. Row T is 0 except 1 under S and 2 under T. Row O is 0 under L and 1 from O onwards, with 2 under T. Row N is 0, 1, 2, 2, 2, 2, 2. Row E is 0, 1, 2, 2, 3, 3, 3. A highlighted path runs from the bottom-right 3 left twice to row E under E, a match; diagonally to row N under G, left to N under N, a match; diagonally to O under O, a match; and then diagonally to row T under L and up to the top border. The three matches, at E, N and O, are marked.](figures/lcs-table.svg)

*Figure 2. The LCS table for STONE and LONGEST. The walk back from the corner takes a character at each diagonal step and spells ONE.*

**Reading the LCS back.** Start at $L[m][n]$. If $x_i = y_j$, that character belongs to the LCS: record it and move diagonally to $(i-1, j-1)$. Otherwise move to the neighbour above or to the left that holds the larger value, and to the one above when they are equal. The characters come out from last to first. In Figure 2 the walk moves left twice, takes E, moves left, takes N and O, and reaches the border. Strings can have several longest common subsequences, and the tie rule decides which one the walk reports.

```c id="lcs"
// fills L for x and y, then writes one longest common subsequence into out
int lcs(const char *x, const char *y, char *out) {
    int m = strlen(x), n = strlen(y);
    for (int i = 1; i <= m; i++)
        for (int j = 1; j <= n; j++) {
            if (x[i - 1] == y[j - 1])
                L[i][j] = L[i - 1][j - 1] + 1;
            else
                L[i][j] = L[i - 1][j] >= L[i][j - 1] ? L[i - 1][j] : L[i][j - 1];
        }
    int i = m, j = n, k = L[m][n];
    out[k] = '\0';
    while (i > 0 && j > 0) {              // walk back from the corner
        if (x[i - 1] == y[j - 1]) {
            out[--k] = x[i - 1];          // a match: part of the answer
            i--, j--;
        } else if (L[i - 1][j] >= L[i][j - 1]) {
            i--;
        } else {
            j--;
        }
    }
    return L[m][n];
}
```

<details><summary>Full program</summary>

```c title="lcs.c"
#include <stdio.h>
#include <string.h>

#define MAXN 32

int L[MAXN + 1][MAXN + 1];

// fills L for x and y, then writes one longest common subsequence into out
int lcs(const char *x, const char *y, char *out) {
    int m = strlen(x), n = strlen(y);
    for (int i = 1; i <= m; i++)
        for (int j = 1; j <= n; j++) {
            if (x[i - 1] == y[j - 1])
                L[i][j] = L[i - 1][j - 1] + 1;
            else
                L[i][j] = L[i - 1][j] >= L[i][j - 1] ? L[i - 1][j] : L[i][j - 1];
        }
    int i = m, j = n, k = L[m][n];
    out[k] = '\0';
    while (i > 0 && j > 0) {              // walk back from the corner
        if (x[i - 1] == y[j - 1]) {
            out[--k] = x[i - 1];          // a match: part of the answer
            i--, j--;
        } else if (L[i - 1][j] >= L[i][j - 1]) {
            i--;
        } else {
            j--;
        }
    }
    return L[m][n];
}

int main(void) {
    char out[MAXN + 1];
    int len = lcs("STONE", "LONGEST", out);
    printf("LCS of STONE and LONGEST: length %d, %s\n", len, out);
    return 0;
}
```

```text output-of="lcs.c"
LCS of STONE and LONGEST: length 3, ONE
```

</details>

The table has $(m+1)(n+1)$ cells, so LCS takes $\Theta(mn)$ time and space; the walk back adds $O(m + n)$. This is LeetCode 1143, which asks only for the length.

**Subsequence or substring.** A common interview variant asks for the longest common *substring*, whose characters must be contiguous in both strings (LeetCode 718 asks the same for two arrays). A mismatch then ends the run, so the rule becomes $S[i][j] = S[i-1][j-1] + 1$ on a match and $S[i][j] = 0$ otherwise, and the answer is the largest entry anywhere in the table rather than the corner entry. For STONE and LONGEST it is 2, for ON or ST, while the LCS has length 3.

<Quiz id="q3" />

## Edit distance: the cheapest way to change a string {#edit-distance}

The **edit distance** (Levenshtein distance) from a string $a$ to a string $b$ is the smallest number of single-character operations that turn $a$ into $b$, where an operation inserts a character, deletes one, or replaces one with another. Spell checkers suggest the dictionary words at the smallest distance from a misspelling. From horse to ros the distance is 3: replace h with r (rorse), delete the second r (rose), and delete e (ros).

**The state** is again a pair of prefixes: $D[i][j]$ is the edit distance from the first $i$ characters of $a$ to the first $j$ characters of $b$. Turning $i$ characters into nothing takes $i$ deletions, and turning nothing into $j$ characters takes $j$ insertions, so $D[i][0] = i$ and $D[0][j] = j$.

**The recurrence.** If $a_i = b_j$, the last characters already agree and $D[i][j] = D[i-1][j-1]$. Otherwise the last operation fixes the end of the string in one of three ways, and the cheapest wins:

$$
\begin{aligned}
D[i][j] = 1 + \min\bigl(&D[i-1][j-1],\\
&D[i-1][j],\\
&D[i][j-1]\bigr).
\end{aligned}
$$

The three terms replace $a_i$ by $b_j$, delete $a_i$, and insert $b_j$ at the end, in that order. When the last characters match, the free diagonal step is always at least as good as the other two options, so the recurrence does not need to compare them.

The table for horse and ros is below. The corner holds the answer 3.

| | "" | r | o | s |
|---|---|---|---|---|
| "" | 0 | 1 | 2 | 3 |
| h | 1 | 1 | 2 | 3 |
| o | 2 | 2 | 1 | 2 |
| r | 3 | 2 | 2 | 2 |
| s | 4 | 3 | 3 | 2 |
| e | 5 | 4 | 4 | 3 |

The operations are read back as for LCS. From the corner, a step up is a deletion, a step left an insertion, and a diagonal step either a free match or a replacement, chosen so that each step explains the value in its cell. Here the walk goes up from (e, s) for "delete e", diagonally through the match of s, up for "delete r", diagonally through the match of o, and diagonally from (h, r) for "replace h with r".

Each cell reads only its upper, left and upper-left neighbours, so two rows are enough, and with care one row: keep the old value of the upper-left neighbour in a variable before it is overwritten. The program below does this, so it uses $\Theta(n)$ space for $\Theta(mn)$ time.

```c id="edit-row"
// edit distance with one row: d[j] holds row i-1 to the right of j, row i to the left
int edit_distance(const char *a, const char *b) {
    int m = strlen(a), n = strlen(b);
    int d[MAXN + 1];
    for (int j = 0; j <= n; j++) d[j] = j;      // row 0: j inserts
    for (int i = 1; i <= m; i++) {
        int diag = d[0];                         // D[i-1][0]
        d[0] = i;                                // column 0: i deletes
        for (int j = 1; j <= n; j++) {
            int up = d[j];                       // D[i-1][j]
            if (a[i - 1] == b[j - 1])
                d[j] = diag;
            else
                d[j] = 1 + min3(diag, up, d[j - 1]);
            diag = up;                           // next column's D[i-1][j-1]
        }
    }
    return d[n];
}
```

<details><summary>Full program</summary>

```c title="edit.c"
#include <stdio.h>
#include <string.h>

#define MAXN 32

static int min3(int a, int b, int c) {
    int m = a < b ? a : b;
    return m < c ? m : c;
}

// edit distance with one row: d[j] holds row i-1 to the right of j, row i to the left
int edit_distance(const char *a, const char *b) {
    int m = strlen(a), n = strlen(b);
    int d[MAXN + 1];
    for (int j = 0; j <= n; j++) d[j] = j;      // row 0: j inserts
    for (int i = 1; i <= m; i++) {
        int diag = d[0];                         // D[i-1][0]
        d[0] = i;                                // column 0: i deletes
        for (int j = 1; j <= n; j++) {
            int up = d[j];                       // D[i-1][j]
            if (a[i - 1] == b[j - 1])
                d[j] = diag;
            else
                d[j] = 1 + min3(diag, up, d[j - 1]);
            diag = up;                           // next column's D[i-1][j-1]
        }
    }
    return d[n];
}

int main(void) {
    const char *pairs[][2] = {
        {"horse", "ros"}, {"kitten", "sitting"}, {"abc", "abc"}, {"", "abc"}};
    for (int t = 0; t < 4; t++)
        printf("\"%s\" -> \"%s\": %d\n", pairs[t][0], pairs[t][1],
               edit_distance(pairs[t][0], pairs[t][1]));
    return 0;
}
```

```text output-of="edit.c"
"horse" -> "ros": 3
"kitten" -> "sitting": 3
"abc" -> "abc": 0
"" -> "abc": 3
```

</details>

Edit distance and LCS are close relatives. If only insertions and deletions are allowed, every character outside a longest common subsequence must be deleted from $a$ or inserted into $b$, so the distance is $m + n - 2\,\text{LCS}$. For horse and ros the LCS has length 2 (for example "os"), which gives $5 + 3 - 4 = 4$, one more than with replacements, because a replacement does the work of a deletion and an insertion in one step. This problem is LeetCode 72.

<Quiz id="q4" />

## Interval DP: matrix-chain multiplication {#matrix-chain}

Multiplying a $p \times q$ matrix by a $q \times r$ matrix with the usual algorithm takes $pqr$ scalar multiplications. Matrix multiplication is associative, so a product $A_1 A_2 A_3$ can be computed as $(A_1 A_2) A_3$ or as $A_1 (A_2 A_3)$, with the same result and very different costs. Let $A_1$ be $10 \times 30$, $A_2$ be $30 \times 5$ and $A_3$ be $5 \times 60$:

$$
\begin{aligned}
(A_1 A_2) A_3 &: 1500 + 3000 = 4500,\\
A_1 (A_2 A_3) &: 9000 + 18000 = 27000.
\end{aligned}
$$

The second order costs six times as much. With $n$ matrices the number of orders is the Catalan number $C_{n-1}$ (the same numbers that count balanced strings of parentheses in [Generate Parentheses](/backtracking#interview)), which is 5 for four matrices and 4862 for ten, so trying them all is hopeless.

**The state.** Write the dimensions as $p_0, p_1, \dots, p_n$, so that $A_i$ is $p_{i-1} \times p_i$. Every way of computing $A_i \cdots A_j$ ends with one last multiplication, $(A_i \cdots A_k)(A_{k+1} \cdots A_j)$ for some split point $k$, and the two halves must themselves be computed as cheaply as possible. A subproblem is therefore a contiguous interval of the chain, and $m[i][j]$ is the cheapest cost of computing $A_i \cdots A_j$:

$$
\begin{aligned}
m[i][i] &= 0,\\
m[i][j] &= \min_{i \le k < j} \bigl(m[i][k] + m[k+1][j]\\
&\qquad\qquad + p_{i-1}\, p_k\, p_j\bigr).
\end{aligned}
$$

The last term is the cost of multiplying the two results, a $p_{i-1} \times p_k$ matrix by a $p_k \times p_j$ one. A cell depends on shorter intervals inside it, so the table is filled in order of interval length: all pairs, then all triples, and so on. Filling the rows from the top, starting with $i = 1$, would read cells that are not ready yet. Filling them from the bottom row up, each row from left to right, also works, because every cell read lies in a lower row or further left in the same row.

Add $A_4$, a $60 \times 10$ matrix, so $p = (10, 30, 5, 60, 10)$. The table of $m[i][j]$, filled by length:

| $m[i][j]$ | $j = 2$ | $j = 3$ | $j = 4$ |
|---|---|---|---|
| $i = 1$ | 1500 | 4500 | 5000 |
| $i = 2$ | | 9000 | 4500 |
| $i = 3$ | | | 3000 |

For the corner, the split $k = 2$ gives $m[1][2] + m[3][4] + 10 \cdot 5 \cdot 10 = 1500 + 3000 + 500 = 5000$, the smallest of the three splits. The best order is $(A_1 A_2)(A_3 A_4)$, which is neither the left-to-right order $((A_1 A_2) A_3) A_4$ nor the right-to-left one. To print it, store the best $k$ for every interval in a second table $s$ and recurse on the two halves; this is the second way to reconstruct a solution, by remembering each decision instead of recomputing it.

```c id="mcm"
// A_i is p[i-1] x p[i], for i = 1..n
long matrix_chain(const int p[], int n) {
    for (int i = 1; i <= n; i++) m[i][i] = 0;
    for (int len = 2; len <= n; len++)            // shorter chains first
        for (int i = 1; i + len - 1 <= n; i++) {
            int j = i + len - 1;
            m[i][j] = LONG_MAX;
            for (int k = i; k < j; k++) {         // last product: (i..k)(k+1..j)
                long q = m[i][k] + m[k + 1][j] + (long)p[i - 1] * p[k] * p[j];
                if (q < m[i][j]) { m[i][j] = q; s[i][j] = k; }
            }
        }
    return m[1][n];
}

void print_order(int i, int j) {
    if (i == j) { printf("A%d", i); return; }
    printf("(");
    print_order(i, s[i][j]);
    print_order(s[i][j] + 1, j);
    printf(")");
}
```

<details><summary>Full program</summary>

```c title="matrix_chain.c"
#include <stdio.h>
#include <limits.h>

#define MAXN 10

long m[MAXN + 1][MAXN + 1];   // m[i][j]: cheapest cost of A_i ... A_j
int s[MAXN + 1][MAXN + 1];    // s[i][j]: the best split point k

// A_i is p[i-1] x p[i], for i = 1..n
long matrix_chain(const int p[], int n) {
    for (int i = 1; i <= n; i++) m[i][i] = 0;
    for (int len = 2; len <= n; len++)            // shorter chains first
        for (int i = 1; i + len - 1 <= n; i++) {
            int j = i + len - 1;
            m[i][j] = LONG_MAX;
            for (int k = i; k < j; k++) {         // last product: (i..k)(k+1..j)
                long q = m[i][k] + m[k + 1][j] + (long)p[i - 1] * p[k] * p[j];
                if (q < m[i][j]) { m[i][j] = q; s[i][j] = k; }
            }
        }
    return m[1][n];
}

void print_order(int i, int j) {
    if (i == j) { printf("A%d", i); return; }
    printf("(");
    print_order(i, s[i][j]);
    print_order(s[i][j] + 1, j);
    printf(")");
}

int main(void) {
    int p3[] = {10, 30, 5, 60};
    int p4[] = {10, 30, 5, 60, 10};
    printf("three matrices: cost %ld, order ", matrix_chain(p3, 3));
    print_order(1, 3);
    printf("\nfour matrices: cost %ld, order ", matrix_chain(p4, 4));
    print_order(1, 4);
    printf("\n");
    return 0;
}
```

```text output-of="matrix_chain.c"
three matrices: cost 4500, order ((A1A2)A3)
four matrices: cost 5000, order ((A1A2)(A3A4))
```

</details>

There are $\Theta(n^2)$ intervals and each tries $O(n)$ split points, so matrix-chain multiplication takes $\Theta(n^3)$ time and $\Theta(n^2)$ space. The same interval state serves optimal binary search trees and the triangulation of a polygon, where the last step splits a contiguous range into two independent ranges. It also serves the longest palindromic subsequence, where each step only trims the ends of the range, so that problem needs only $\Theta(n^2)$ time.

> [!DEEPER] Going deeper: burst balloons (LeetCode 312)
>
> Balloons with numbers $3, 1, 5, 8$ stand in a row. Bursting a balloon earns the product of its number and the numbers of its current neighbours, with an imaginary 1 beyond each end, and the neighbours then close up. What is the most you can earn?
>
> Choosing the first balloon to burst leaves two halves that are still neighbours of each other, so the halves are not independent. Choose the **last** balloon $k$ to burst in an open interval $(i, j)$ instead: when it bursts, its neighbours are the interval's borders $a_i$ and $a_j$, and everything inside $(i, k)$ and $(k, j)$ was burst before, independently. With the row padded as $a = (1, 3, 1, 5, 8, 1)$,
>
> $$
> \begin{aligned}
> B[i][j] = \max_{i<k<j} \bigl(&B[i][k] + a_i a_k a_j\\
> &+ B[k][j]\bigr),
> \end{aligned}
> $$
>
> with $B[i][i+1] = 0$. The answer $B[0][5]$ is 167: burst 1, then 5, then 3, then 8, for $15 + 120 + 24 + 8 = 167$. The cost is $\Theta(n^3)$, as for matrix chains.

<Quiz id="q5" />

## DP on trees: house robber III {#tree-dp}

In LeetCode 337, the tree version of [house robber](/dynamic-programming#house-robber), the houses form a binary tree, each house holds some money, and robbing two houses joined by an edge sets off an alarm. The goal is the most money that can be taken without robbing a parent and its child.

**The state** is a subtree, and the recursion visits children before parents, as in the [tree problems](/binary-tree-problems#pattern) of an earlier chapter. One number per subtree is not enough, because the parent needs to know whether the child itself was robbed. Each call therefore returns a pair:

$$
\begin{aligned}
\text{with}(t) &= t.\text{val} + \text{without}(l)\\
&\quad + \text{without}(r),\\
\text{without}(t) &= \max(\text{with}(l), \text{without}(l))\\
&\quad + \max(\text{with}(r), \text{without}(r)),
\end{aligned}
$$

where $l$ and $r$ are the children of $t$ and an empty subtree returns $(0, 0)$. If $t$ is robbed, its children must be skipped; if it is not, each child is free to be robbed or not. The answer is the larger number of the root's pair.

![A binary tree. The root 3 has children 4 and 5. The house with 4 has children 1 and 3, and the house with 5 has only a right child 1. Next to each house is its pair, with first and without second: (1, 0) and (3, 0) for the two leaves under 4, (4, 4) for the 4, (1, 0) for the leaf under 5, (5, 1) for the 5, and (8, 9) for the root. The houses 4 and 5 are shaded as the ones robbed in the best plan, worth 9.](figures/robber-tree.svg)

*Figure 3. House robber on a tree. Each node returns the best total with and without robbing it; the root's pair (8, 9) gives the answer 9.*

In Figure 3, robbing the root gives $\text{with}(\text{root}) = 3 + 4 + 1 = 8$, using the "without" values of nodes 4 and 5. Skipping the root lets both children be robbed, $4 + 5 = 9$, so the answer is 9.

```c id="rob"
struct pair {
    int with;      // best total in the subtree if this node is robbed
    int without;   // best total if it is not
};

static int max(int a, int b) { return a > b ? a : b; }

struct pair rob(const struct node *t) {
    if (t == NULL) return (struct pair){0, 0};
    struct pair l = rob(t->left), r = rob(t->right);   // children first
    struct pair p;
    p.with = t->val + l.without + r.without;     // children must be skipped
    p.without = max(l.with, l.without) + max(r.with, r.without);
    printf("node %d: with %d, without %d\n", t->val, p.with, p.without);
    return p;
}
```

<details><summary>Full program</summary>

```c title="robber.c"
#include <stdio.h>
#include <stdlib.h>

struct node {
    int val;
    struct node *left, *right;
};

struct node *new_node(int val, struct node *left, struct node *right) {
    struct node *t = malloc(sizeof *t);
    if (t == NULL) exit(1);
    t->val = val;
    t->left = left;
    t->right = right;
    return t;
}

void free_tree(struct node *t) {
    if (t == NULL) return;
    free_tree(t->left);
    free_tree(t->right);
    free(t);
}

struct pair {
    int with;      // best total in the subtree if this node is robbed
    int without;   // best total if it is not
};

static int max(int a, int b) { return a > b ? a : b; }

struct pair rob(const struct node *t) {
    if (t == NULL) return (struct pair){0, 0};
    struct pair l = rob(t->left), r = rob(t->right);   // children first
    struct pair p;
    p.with = t->val + l.without + r.without;     // children must be skipped
    p.without = max(l.with, l.without) + max(r.with, r.without);
    printf("node %d: with %d, without %d\n", t->val, p.with, p.without);
    return p;
}

int main(void) {
    struct node *root =
        new_node(3, new_node(4, new_node(1, NULL, NULL), new_node(3, NULL, NULL)),
                    new_node(5, NULL, new_node(1, NULL, NULL)));
    struct pair p = rob(root);
    printf("best: %d\n", max(p.with, p.without));
    free_tree(root);
    return 0;
}
```

```text output-of="robber.c"
node 1: with 1, without 0
node 3: with 3, without 0
node 4: with 4, without 4
node 1: with 1, without 0
node 5: with 5, without 1
node 3: with 8, without 9
best: 9
```

</details>

<SeeLink src="verify/see/robber.c" label="Step through the calls in See" />

Every node is visited once, so the time is $\Theta(n)$, and the memory is the recursion stack, $\Theta(h)$ for a tree of height $h$. A plain recursion that returns one number per node and tries "rob this node and the grandchildren" against "skip it and use the children" solves the same subproblems many times; returning the pair removes that repetition without a memo table.

The pattern is the same as for the [diameter of a tree](/binary-tree-problems#diameter): each call returns a small summary of its subtree (there, the height), and the combination at a node may also update a best answer that is not passed up. The state of a tree DP is a node plus whatever the parent needs to know, here whether the node was used.

<Quiz id="q6" />

## Bitmask DP: the travelling salesman {#bitmask-dp}

The travelling salesman problem asks for the shortest tour that starts at city 0, visits every other city exactly once and returns to 0. Trying every order costs $(n-1)!$ tours. A shorter description of the past is enough: to continue a partial tour, all that matters is which cities have been visited and where the tour stands now. Store the visited set as an integer whose bit $j$ is 1 when city $j$ has been visited, as in [bit manipulation](/bit-manipulation#bitmask-subsets), and define

$$
\begin{aligned}
dp[S][j] = {}&\text{shortest path from 0 that visits}\\
&\text{exactly the set } S \text{ and ends at } j.
\end{aligned}
$$

There are $2^n \cdot n$ states and each has at most $n$ successors, so the algorithm of Held and Karp runs in $\Theta(2^n n^2)$ time and uses $\Theta(2^n n)$ memory. That is exponential, but far smaller than $(n-1)!$: for 15 cities it is about $7.4 \times 10^6$ steps against $14! \approx 8.7 \times 10^{10}$ tours. In practice the memory limits it to about 20 to 25 cities, and the same idea serves any problem over small sets, such as assigning $n$ tasks to $n$ people under extra constraints (the plain assignment problem also has a polynomial algorithm, the Hungarian method).

For four cities with distances $d(0,1) = 10$, $d(0,2) = 15$, $d(0,3) = 20$, $d(1,2) = 35$, $d(1,3) = 25$ and $d(2,3) = 30$, the shortest tour has length 80: $0 \to 2 \to 3 \to 1 \to 0$, which is $15 + 30 + 25 + 10$, and its reverse has the same length.

> [!DEEPER] Going deeper: the Held-Karp recurrence
>
> The start is $dp[\{0\}][0] = 0$. A path that ends at $j$ is extended to an unvisited city $k$:
>
> $$
> \begin{aligned}
> dp[S \cup \{k\}][k] = \min\bigl(&dp[S \cup \{k\}][k],\\
> &dp[S][j] + d(j, k)\bigr).
> \end{aligned}
> $$
>
> Processing the masks in increasing numeric order is a valid evaluation order, because adding a city sets a bit and makes the number larger. The tour closes with $\min_j \bigl(dp[\text{all}][j] + d(j, 0)\bigr)$. Remembering, for every state, the city it came from lets the tour be read back from the end, as the full program below does. The problem itself is [NP-hard](/p-np-and-intractability#np-complete), so no algorithm is known that avoids exponential time in the worst case.

<details><summary>Full program</summary>

```c title="tsp.c"
#include <stdio.h>
#include <limits.h>

#define N 4
#define INF INT_MAX

const int d[N][N] = {
    {0, 10, 15, 20},
    {10, 0, 35, 25},
    {15, 35, 0, 30},
    {20, 25, 30, 0},
};

// dp[mask][j]: shortest path that starts at city 0, visits exactly the
// cities in mask and ends at city j
int dp[1 << N][N];
int par[1 << N][N];

int main(void) {
    for (int mask = 0; mask < (1 << N); mask++)
        for (int j = 0; j < N; j++) dp[mask][j] = INF, par[mask][j] = -1;
    dp[1][0] = 0;                                   // only city 0, standing at 0
    for (int mask = 1; mask < (1 << N); mask += 2)  // masks that contain city 0
        for (int j = 0; j < N; j++) {
            if (dp[mask][j] == INF || !(mask >> j & 1)) continue;
            for (int k = 0; k < N; k++) {
                if (mask >> k & 1) continue;        // k already visited
                int nm = mask | 1 << k;
                if (dp[mask][j] + d[j][k] < dp[nm][k]) {
                    dp[nm][k] = dp[mask][j] + d[j][k];
                    par[nm][k] = j;
                }
            }
        }
    int full = (1 << N) - 1, best = INF, last = -1;
    for (int j = 1; j < N; j++)                     // close the tour back to 0
        if (dp[full][j] + d[j][0] < best) best = dp[full][j] + d[j][0], last = j;
    int tour[N + 1], mask = full, j = last;
    tour[N] = 0;
    for (int pos = N - 1; pos >= 1; pos--) {        // follow the parents back
        tour[pos] = j;
        int pj = par[mask][j];
        mask ^= 1 << j;
        j = pj;
    }
    tour[0] = 0;
    printf("shortest tour %d:", best);
    for (int pos = 0; pos <= N; pos++) printf(" %d", tour[pos]);
    printf("\n");
    return 0;
}
```

```text output-of="tsp.c"
shortest tour 80: 0 2 3 1 0
```

</details>

## Saving space, and what it costs {#space}

A DP table often needs far more memory than the answer. Which cells a cell reads decides how much of the table must be kept, and Figure 4 shows the four shapes of this chapter.

![Four small grids, each with one dark cell and the cells it reads shaded. 0/1 knapsack: the cell reads the cell directly above and one cell further left in the row above, and a note says one row, scan right to left. Unbounded knapsack: the cell reads the cell above and a cell to its left in the same row, with the note one row, scan left to right. LCS and edit distance: the cell reads its upper, left and upper-left neighbours, with the note one row plus one saved value. Matrix chain: the cell at row i, column j reads cells in its own row to the left and in its own column below, with the note keep the triangle, fill by length.](figures/dependencies.svg)

*Figure 4. What a cell reads decides how little of the table can be kept.*

- **The rows depend only on the row above.** Keep two rows, the previous and the current one. This works for knapsack, LCS and edit distance, and brings the space from $\Theta(nW)$ or $\Theta(mn)$ down to $\Theta(W)$ or $\Theta(n)$.
- **A single row, if the scan order is right.** A cell can overwrite the old row in place when every value it reads is either still old or already new as needed. In 0/1 knapsack the reads are above and to the left, so the scan goes right to left; in the unbounded knapsack the left read must already be new, so it goes left to right; in LCS and edit distance the upper-left value is saved in a variable before it is overwritten.
- **No simple saving.** Interval DP reads whole rows and columns of the triangle, and bitmask DP reads smaller masks anywhere in the table, so both keep everything. Tree DP needs no table at all; its memory is the recursion stack.

Saving space loses the walk back. The items of a knapsack or the characters of an LCS are read from comparisons in the full table, so a program that keeps one row can report the value only. There are two ways to recover a solution: recompute each decision from the full table, as in the knapsack and LCS walks, or remember each decision when it is made, as in the split table $s$ of matrix-chain multiplication and the parent table of the travelling salesman. The second costs more memory and makes the walk trivial.

> [!DEEPER] Going deeper: an LCS in linear space
>
> Hirschberg's algorithm finds an actual LCS of strings of lengths $m$ and $n$ in $\Theta(mn)$ time and $\Theta(m + n)$ space. Split $x$ in the middle. Compute the last row of the LCS lengths of the first half of $x$ against every prefix of $y$, and the same for the reversed second half against every reversed suffix of $y$, two rows each. The column $j$ where the two rows add up to the largest value is a place where an optimal alignment crosses the middle of $x$, so the problem splits into two independent halves, $x_{\text{left}}$ with $y_{1..j}$ and $x_{\text{right}}$ with the rest of $y$. The work halves at every level of the recursion, so the total stays about twice that of filling one table.

<Quiz id="q7" />

## Recognising a DP problem {#recognise}

A problem is a candidate for DP when it asks for the best value, the number of ways, or whether something is possible, over a large number of combinations, and when a solution can be built by a sequence of decisions each of which leaves a smaller problem of the same kind. A greedy rule with a counterexample, like the value-per-weight rule for knapsack, is a strong hint. Then pick the state by asking what the rest of the solution needs to know about the decisions made so far.

| The input looks like | State | Examples | Typical cost |
|---|---|---|---|
| Items and a budget | prefix of items, budget left | knapsack, subset sum, coin change | $\Theta(nW)$ |
| Two sequences | prefix of each | LCS, edit distance, distinct subsequences | $\Theta(mn)$ |
| One sequence that splits into parts | interval $i..j$ | matrix chains, burst balloons, optimal binary search trees | $\Theta(n^3)$ |
| A tree | subtree, plus what the parent needs | house robber III, tree diameter | $\Theta(n)$ |
| A small set ($n \le 20$) | subset as a bitmask, plus a position | travelling salesman, Hamiltonian path | $\Theta(2^n n^2)$ |

Input sizes give a second hint. When $n$ is at most about 20, an exponential state over subsets is acceptable; when it is a few hundred, $\Theta(n^3)$ interval DP fits; when it is a few thousand, a two-dimensional table of $\Theta(n^2)$ cells is the limit.

<Quiz id="q8" />

## Classic interview questions {#interview}

LeetCode 1143 (longest common subsequence), 72 (edit distance) and 337 (house robber III) are worked in the sections above, and 312 (burst balloons) in the box on interval DP. Four more reduce to the patterns of this chapter.

**Problem 1 (LeetCode 416).** Can the array $[1, 5, 11, 5]$ be split into two parts with equal sums?

> [!SOLUTION] Show solution
>
> 1. The total is $1 + 5 + 11 + 5 = 22$. The two parts must each sum to $22 / 2 = 11$, so the question is whether some subset sums to 11. An odd total would answer "no" at once.
> 2. This is a 0/1 knapsack in which every item's weight is its value and only feasibility matters: $ok[c]$ is true when some subset of the numbers seen so far sums to $c$. Start with $ok[0]$ true, and for each number $x$ scan $c$ from 11 down to $x$, setting $ok[c] = ok[c] \lor ok[c - x]$.
> 3. The number 11 alone reaches 11, and so do $1 + 5 + 5$, so the answer is yes: $\{11\}$ and $\{1, 5, 5\}$.
> 4. The cost is $\Theta(n \cdot S)$ for total $S$, pseudo-polynomial as for knapsack.

**Problem 2 (LeetCode 494).** Put a $+$ or a $-$ in front of each number of $[1, 1, 1, 1, 1]$. In how many ways does the result equal 3?

> [!SOLUTION] Show solution
>
> 1. Let $P$ be the sum of the numbers with $+$ and $N$ the sum of those with $-$. Then $P - N = 3$ and $P + N = 5$, the total, so $P = (5 + 3)/2 = 4$.
> 2. The question becomes: how many subsets sum to 4? This is the counting version of the knapsack row: $ways[0] = 1$, and for each number $x$, scanning $c$ downwards, $ways[c] \mathrel{+}= ways[c - x]$.
> 3. Any four of the five ones sum to 4, so there are 5 ways, one for each choice of the number that gets the minus sign.
> 4. If the total plus the target is odd or negative, the answer is 0.

**Problem 3 (LeetCode 516).** Find the length of the longest palindromic subsequence of "bbbab".

> [!SOLUTION] Show solution
>
> 1. A palindrome reads the same backwards, so a palindromic subsequence of $s$ is a common subsequence of $s$ and its reverse, and conversely the longest common subsequence of $s$ and its reverse can be chosen to be a palindrome.
> 2. The reverse of "bbbab" is "babbb", and their LCS is "bbbb", of length 4.
> 3. The interval form works too: $P[i][j]$ is $P[i+1][j-1] + 2$ when $s_i = s_j$, and $\max(P[i+1][j], P[i][j-1])$ otherwise, with $P[i][i] = 1$. Both take $\Theta(n^2)$ time.

**Problem 4 (LeetCode 115).** In how many ways does "rabbit" occur as a subsequence of "rabbbit"?

> [!SOLUTION] Show solution
>
> 1. Use the two-prefix state: $N[i][j]$ is the number of ways the first $j$ characters of $t$ occur as a subsequence of the first $i$ characters of $s$. The base cases are $N[i][0] = 1$ (the empty string occurs once) and $N[0][j] = 0$ for $j > 0$.
> 2. Character $s_i$ is either not used, giving $N[i-1][j]$, or, when $s_i = t_j$, matched with $t_j$, giving $N[i-1][j-1]$. Since these are different occurrences, the two counts add up.
> 3. For "rabbbit" and "rabbit", the two b's of "rabbit" are matched to two of the three b's in a row, which can be chosen in 3 ways, and the other letters have one choice each, so the answer is 3.

The next chapter, [P, NP and NP-completeness](/p-np-and-intractability), returns to the knapsack and the travelling salesman. Both are NP-hard, and that chapter explains why no algorithm for either is expected to run in time polynomial in the length of its input, which is why the tables of this chapter grow with the value $W$ or with $2^n$.
