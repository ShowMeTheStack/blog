---
title: "Backtracking: Subsets, Permutations and N-Queens"
slug: "backtracking"
date: "2026-12-14"
updated: "2026-12-14"
description: "Backtracking builds a solution one choice at a time and abandons a partial solution as soon as it cannot be completed. This chapter writes subsets, permutations, combinations, N-Queens, sudoku, word search and the Towers of Hanoi in C and counts the work each search does."
tags: [data-structures, algorithms, backtracking, recursion, n-queens, sudoku, c, interview-preparation]
series: "Data Structures and Algorithms"
series_order: 47
teaches: [state-space-tree, backtracking, pruning, subsets-permutations-generation, combinations, n-queens, sudoku-solver, word-search-grid, towers-of-hanoi-recurrence, branch-and-bound]
mentions: [base-case, call-stack, linear-vs-tree-recursion, dfs-recursive, bitmask-subsets, trie, fractional-knapsack, zero-one-knapsack, memoization, recurrence-relations, np-complete, coping-with-np-hardness]
prerequisites: [recursion-in-c, graph-traversal]
merged_from: []
---

Some problems ask for every arrangement that obeys a rule, or for one such arrangement when there are far too many to list: all subsets of a set, all orderings of a list, eight queens that do not attack each other, a filled sudoku grid. Backtracking solves all of them with one pattern. It builds a candidate one choice at a time, and as soon as a partial candidate breaks a rule it abandons it and takes back the last choice, so that whole families of hopeless candidates are never generated.

**Prerequisites:** [Recursion in C](/recursion-in-c) for frames on the call stack and for [tree recursion](/recursion-in-c#tree-recursion). Its [challenge problems](/recursion-in-c#challenge-problems) were a first taste of backtracking, which this chapter turns into a general method. [Graph traversal](/graph-traversal) helps too, because backtracking is a depth-first search.

## From a chain of calls to a tree of choices {#state-space-tree}

A recursive function that calls itself once per call, such as the factorial, makes a chain of calls. `fact(4)` calls `fact(3)`, which calls `fact(2)`, and so on down to `fact(1)`, which in this version is the base case and returns 1 without calling itself. Then the frames return in reverse order and `main` receives 24. At its deepest point the call stack holds 4 frames of `fact`, one per level of the chain.

<StruxReplay input="verify/strux/bt-fact-calls.json" label="Watch fact(4) grow and shrink the stack in Strux" />

A backtracking function calls itself several times per call, once for each choice that is open at that point, and its calls form a tree. To list the subsets of {1, 2, 3}, a function can decide the elements one at a time: at the first level it either takes 1 or skips it, at the second level it takes or skips 2, and at the third it takes or skips 3. Every path from the root to the bottom makes three decisions and describes one subset.

> [!DEFINITION] State-space tree
> The state-space tree of a search has a node for every partial solution the search can reach. The root is the empty partial solution, each edge adds one choice, and the leaves are the complete candidates. A backtracking algorithm visits this tree in depth-first order.

![A tree drawn from left to right. The root is the empty set. Each level decides one element: the upper branch takes it and the lower branch skips it. The second column holds {1} and { }, the third {1, 2}, {1}, {2} and { }, and the eight leaves, from top to bottom, are {1, 2, 3}, {1, 2}, {1, 3}, {1}, {2, 3}, {2}, {3} and { }.](figures/subsets-tree.svg)

*Figure 1. The state-space tree of the subsets of {1, 2, 3}.*

The tree in Figure 1 has $1 + 2 + 4 + 8 = 15$ nodes, and its 8 leaves are the 8 subsets. For a set of $n$ elements the tree has $2^n$ leaves, and level $d$ has $2^d$ nodes, so the whole tree has

$$
1 + 2 + \dots + 2^n = 2^{n+1} - 1
$$

nodes.

The tree is never stored. At any moment the program holds only the path from the root to the node it is visiting: one frame per level on the call stack, and the partial solution in an array. So the memory is proportional to the depth of the tree, while the time is proportional to the number of nodes visited multiplied by the work done at each node. For subsets the deepest path holds $n + 1$ frames, and the search visits $\Theta(2^n)$ nodes.

Because the search goes as deep as it can before it tries an alternative, backtracking is a depth-first search of the state-space tree, the same walk as [depth-first search](/graph-traversal) on a graph. The difference is that the tree is generated as the walk proceeds and no node can be reached twice, so no visited set is needed.

<Quiz id="q1" />

> [!STRUX] Practice in Strux
> - [Recursion everywhere](strux:course/recursion) is a guided sequence of recursive programs; at each step, predict which frame returns next.
> - [Reversing a list recursively](strux:topic/sll-reverse-rec) does its work on the way back up, the same moment at which backtracking undoes its choices; try each preset.

## Choose, explore, unchoose {#choose-explore-unchoose}

Every backtracking function in this chapter has the same shape. It keeps one shared partial solution, and at each node it does three things.

1. If the partial solution is complete, it records it (prints it, counts it, or compares it with the best so far) and returns.
2. Otherwise it goes through the choices open at this node and skips each choice that breaks a rule. Skipping a choice together with everything below it is called **pruning**.
3. For each remaining choice it changes the shared state (choose), calls itself for the next level (explore), and then changes the state back exactly as it was (unchoose).

The unchoose step gives the method its name. All the calls share one array, so when a child call returns, the state must be what it was before the choice, or the next sibling would start from a wrong state. The alternative is to give each call its own copy of the partial solution, which is easier to get right but copies $O(n)$ data at every node. Functional code, such as the recursive Java of [Recursion, folds and trampolines](/recursion-folds-and-trampolines), prefers that style with immutable values, and a linked list that shares its tail with the parent's list makes the copy cheap, because a child only adds one node in front.

Here is the subset search of Figure 1 in C. The array `pick` with its length `len` is the path from the root, the elements taken so far, and `calls` counts the nodes.

```c id="subsets"
void subsets(int i) {        // decide a[i], a[i+1], ..., a[n-1]
    calls++;
    if (i == n) {            // every element decided: a leaf
        print_pick();
        return;
    }
    pick[len++] = a[i];      // choose: take a[i]
    subsets(i + 1);          // explore
    len--;                   // unchoose
    subsets(i + 1);          // explore the branch without a[i]
}
```

<SeeLink src="verify/see/subsets.c" label="Step through the subset search in See" />

Called as `subsets(0)` on {1, 2, 3}, the function prints the leaves of Figure 1 from top to bottom: {1, 2, 3}, {1, 2}, {1, 3}, {1}, {2, 3}, {2}, {3} and { }. The counter reaches 15, one call per node. Printing a leaf costs $O(n)$, so listing all subsets takes $\Theta(n \cdot 2^n)$ time. No method can do better by more than a constant factor, because the subsets together contain $n \cdot 2^{n-1}$ elements and each must be printed.

<details><summary>Full program</summary>

```c title="subsets.c"
#include <stdio.h>

int a[] = {1, 2, 3};
int n = 3;
int pick[3], len = 0;        // the current path: the elements taken so far
int calls = 0;               // one call per node of the state-space tree

void print_pick(void) {
    printf("{");
    for (int j = 0; j < len; j++)
        printf("%s%d", j ? ", " : "", pick[j]);
    printf("}\n");
}

void subsets(int i) {        // decide a[i], a[i+1], ..., a[n-1]
    calls++;
    if (i == n) {            // every element decided: a leaf
        print_pick();
        return;
    }
    pick[len++] = a[i];      // choose: take a[i]
    subsets(i + 1);          // explore
    len--;                   // unchoose
    subsets(i + 1);          // explore the branch without a[i]
}

int main(void) {
    subsets(0);
    printf("%d calls\n", calls);
    return 0;
}
```

```text output-of="subsets.c"
{1, 2, 3}
{1, 2}
{1, 3}
{1}
{2, 3}
{2}
{3}
{}
15 calls
```

</details>

**A second tree for the same subsets.** The function above makes a decision at every level, so only its leaves are subsets. Another common form records the partial solution at every node. A call `subsets_from(start)` first records the current `pick`; then, for each `i` from `start` to $n - 1$, it appends `a[i]`, calls `subsets_from(i + 1)` and removes `a[i]` again. Each child adds an element that comes later in the array than every element already taken, so no subset is reached twice, every node is a different subset, and the tree has exactly $2^n$ nodes. This start-index form is the usual answer to LeetCode 78, and it extends to combinations below. A third way to list subsets needs no recursion at all: the integers from 0 to $2^n - 1$, read as [bitmasks](/bit-manipulation#bitmask-subsets), are the subsets in another order.

<Quiz id="q2" />

## Permutations {#permutations}

A permutation fills $n$ slots with $n$ distinct elements. The state-space tree has one level per slot. The root has $n$ children, one for each element that could go first, each of those has $n - 1$ children, and so on, so there are $n!$ leaves. The rule "each element once" is kept by an array `used`, where `used[i]` says whether `a[i]` is already in the partial permutation.

```c id="permute"
void permute(int k) {        // fill slot k
    calls++;
    if (k == N) {            // a leaf: a complete ordering
        for (int j = 0; j < N; j++)
            printf("%d%c", perm[j], j == N - 1 ? '\n' : ' ');
        return;
    }
    for (int i = 0; i < N; i++) {
        if (used[i])
            continue;        // a[i] is already placed
        used[i] = true;      // choose a[i] for slot k
        perm[k] = a[i];
        permute(k + 1);      // explore
        used[i] = false;     // unchoose
    }
}
```

On {1, 2, 3} the program prints the $3! = 6$ permutations in lexicographic order, 1 2 3, 1 3 2, 2 1 3, 2 3 1, 3 1 2 and 3 2 1, because the loop tries the elements in array order and the array is sorted. The unchoose step resets only `used[i]`. The slot `perm[k]` needs no reset, because the next choice for slot $k$ overwrites it.

The tree has $1 + 3 + 6 + 6 = 16$ nodes, and the program counts 16 calls. In general level $d$ has $n!/(n-d)!$ nodes, and the levels add up to

$$
n! \sum_{j=0}^{n} \frac{1}{j!} < e \cdot n! \approx 2.718 \cdot n!,
$$

so the number of nodes is within a constant factor of the number of leaves. Printing each permutation costs $O(n)$, so the whole listing takes $\Theta(n \cdot n!)$ time and $O(n)$ extra space. Factorials grow fast: $10! = 3\,628\,800$ permutations are still quick to list, but $13!$ is already more than six billion.

[Recursion in C](/recursion-in-c#permutations) builds permutations differently, by swapping `a[i]` into slot `k` and swapping it back afterwards. That version needs no `used` array, but the swaps disturb the order of the elements that are still free, so its output is not in lexicographic order: it prints 3 2 1 before 3 1 2.

<details><summary>Full program</summary>

```c title="perms.c"
#include <stdio.h>
#include <stdbool.h>

#define N 3
int a[N] = {1, 2, 3};
int perm[N];                 // perm[0..k-1] is the current path
bool used[N];                // used[i]: a[i] is already in perm
int calls = 0;

void permute(int k) {        // fill slot k
    calls++;
    if (k == N) {            // a leaf: a complete ordering
        for (int j = 0; j < N; j++)
            printf("%d%c", perm[j], j == N - 1 ? '\n' : ' ');
        return;
    }
    for (int i = 0; i < N; i++) {
        if (used[i])
            continue;        // a[i] is already placed
        used[i] = true;      // choose a[i] for slot k
        perm[k] = a[i];
        permute(k + 1);      // explore
        used[i] = false;     // unchoose
    }
}

int main(void) {
    permute(0);
    printf("%d calls\n", calls);
    return 0;
}
```

```text output-of="perms.c"
1 2 3
1 3 2
2 1 3
2 3 1
3 1 2
3 2 1
16 calls
```

</details>

<Quiz id="q3" />

## Combinations and pruning {#combinations}

A combination chooses $k$ of $n$ elements when the order does not matter, so {1, 2} and {2, 1} are the same choice. The search avoids producing both by choosing the elements in increasing order: after choosing $i$, the next element comes from $i + 1$ to $n$. This is the start-index form of the subset search, stopped at depth $k$. Its leaves are the

$$
\binom{n}{k} = \frac{n!}{k!\,(n-k)!}
$$

combinations. For $n = 4$ and $k = 3$ there are $\binom{4}{3} = 4$ of them: {1, 2, 3}, {1, 2, 4}, {1, 3, 4} and {2, 3, 4}.

Without any further rule, the search also walks into branches that cannot succeed. After choosing {1, 4}, no element larger than 4 is left, so no third element can follow. That node is a dead end, and so is everything below it. A simple count detects such nodes before the call is made. With `len` elements chosen, $k - \text{len}$ more are needed, so the next element can be at most $n - (k - \text{len}) + 1$; a larger one leaves too few elements after it.

```c id="combine"
void combine(int start) {    // the next element comes from start..n
    calls++;
    if (len == k) {          // k elements chosen: a leaf
        for (int j = 0; show && j < k; j++)
            printf("%d%c", pick[j], j == k - 1 ? '\n' : ' ');
        return;
    }
    int last = prune ? n - (k - len) + 1 : n;   // leave room for the rest
    for (int i = start; i <= last; i++) {
        pick[len++] = i;     // choose i
        combine(i + 1);      // explore
        len--;               // unchoose
    }
}
```

![A tree drawn from left to right whose nodes are the increasing selections from 1 to 4. The root has children {1}, {2}, {3} and {4}; {1} has children {1, 2}, {1, 3} and {1, 4}; {2} has {2, 3} and {2, 4}; {3} has {3, 4}. The four leaves with three elements are {1, 2, 3}, {1, 2, 4}, {1, 3, 4} and {2, 3, 4}. The nodes {3}, {4}, {1, 4}, {2, 4} and {3, 4} are drawn dashed.](figures/combos-prune.svg)

*Figure 2. Choosing 3 of 4. The dashed nodes cannot lead to a leaf, and the bound on i keeps the search out of them.*

For $\binom{4}{3}$ the bound saves 5 of 15 calls. For $\binom{20}{15}$ it saves far more: the program makes 54,264 calls with the bound and 1,042,380 without it, and finds the same 15,504 combinations both times. With the bound, every node the search visits lies on a path to a leaf, so the work is proportional to the size of the output. Without it, the search visits every increasing selection of up to 15 elements, which is nearly all of the $2^{20}$ subsets.

<details><summary>Full program</summary>

```c title="combos.c"
#include <stdio.h>
#include <stdbool.h>

int n, k;
int pick[32], len = 0;       // the elements chosen so far, increasing
bool prune, show;
long calls;

void combine(int start) {    // the next element comes from start..n
    calls++;
    if (len == k) {          // k elements chosen: a leaf
        for (int j = 0; show && j < k; j++)
            printf("%d%c", pick[j], j == k - 1 ? '\n' : ' ');
        return;
    }
    int last = prune ? n - (k - len) + 1 : n;   // leave room for the rest
    for (int i = start; i <= last; i++) {
        pick[len++] = i;     // choose i
        combine(i + 1);      // explore
        len--;               // unchoose
    }
}

long run(int nn, int kk, bool p, bool s) {
    n = nn, k = kk, prune = p, show = s, calls = 0;
    combine(1);
    return calls;
}

int main(void) {
    long with = run(4, 3, true, true);
    long without = run(4, 3, false, false);
    printf("C(4,3): %ld calls with pruning, %ld without\n", with, without);
    with = run(20, 15, true, false);
    without = run(20, 15, false, false);
    printf("C(20,15): %ld calls with pruning, %ld without\n", with, without);
    return 0;
}
```

```text output-of="combos.c"
1 2 3
1 2 4
1 3 4
2 3 4
C(4,3): 10 calls with pruning, 15 without
C(20,15): 54264 calls with pruning, 1042380 without
```

</details>

> [!DEEPER] Going deeper: counting the nodes exactly
> Without the bound, the nodes are the increasing selections of at most $k$ of the $n$ elements, so there are $\sum_{j=0}^{k} \binom{n}{j}$ of them. With the bound, a node with $j$ elements is visited exactly when its last element is at most $n - k + j$, so its $j$ elements are a selection from $1, \dots, n - k + j$. Summing over $j$ with the hockey-stick identity gives
>
> $$
> \sum_{j=0}^{k} \binom{n-k+j}{j} = \binom{n+1}{k}.
> $$
>
> For $n = 20$ and $k = 15$ that is $\binom{21}{15} = 54\,264$ nodes for $\binom{20}{15} = 15\,504$ leaves.

**Pruning in general.** A pruning rule removes a node when no completion of its partial solution can be a solution. A good rule has two properties. It must be correct: it may only remove nodes with no solution below them, so that the answers stay the same and only the number of nodes visited changes. And it must be cheap compared with the subtree it saves. A wrong rule loses answers without any warning. The subset-sum search in [Recursion in C](/recursion-in-c#subset-sum) skips every element larger than the remaining target, which is correct when all numbers are non-negative, but with negative numbers allowed it misses the subset $\{-2, 5\}$ for target 3.

A second way to speed up a search removes nothing: it orders the choices so that a solution, or a contradiction, turns up early. The sudoku solver below shows how much that can matter.

<Quiz id="q4" />

## N-Queens {#n-queens}

The N-Queens puzzle asks for $n$ queens on an $n \times n$ chessboard with no two in the same row, the same column or the same diagonal. Two observations shape the search. Each row holds exactly one queen, so the search places one queen per row from row 0 downwards, and a solution is a vector `col` in which `col[r]` is the column of the queen in row `r`. And a new queen can only conflict with queens in earlier rows, so the test for a square looks upwards only.

The rules cut the search space dramatically. Placing one queen per row anywhere gives $n^n$ boards, 256 for $n = 4$ and 16,777,216 for $n = 8$. Requiring different columns leaves the $n!$ orderings, 24 and 40,320. Testing the diagonals as each queen is placed cuts much further: the whole search for $n = 8$ makes 2057 calls and finds all 92 solutions.

**The 4-queens search.** Figure 3 shows the whole pruned tree for $n = 4$. A queen in column 0 of row 0 leaves two safe squares in row 1. Column 2 is a dead end at once, because every square of row 2 is then attacked. Column 3 allows a queen in column 1 of row 2, and then row 3 has no safe square. Both branches under column 0 fail, so the search backtracks to row 0 and tries column 1, which leads straight to the first solution, [1, 3, 0, 2]. Column 2 gives the second solution, [2, 0, 3, 1], and column 3 fails. The tree has 17 nodes, while the tree without pruning has $1 + 4 + 16 + 64 + 256 = 341$.

![A tree drawn from left to right. Each node lists the columns of the queens placed so far, row 0 first. From the start the search tries columns 0, 1, 2 and 3 in row 0. Under 0: 0 2 is a dead end; 0 3 leads to 0 3 1, a dead end. Under 1: 1 3, then 1 3 0, then the solution 1 3 0 2. Under 2: 2 0, then 2 0 3, then the solution 2 0 3 1. Under 3: 3 0 leads to the dead end 3 0 2, and 3 1 is a dead end.](figures/queens-tree.svg)

*Figure 3. The pruned search tree of 4-queens. Each node lists the columns chosen so far, row 0 first.*

No solution of 4-queens has a queen in a corner. The two solutions are mirror images: reflecting [1, 3, 0, 2] from left to right maps column $c$ to $3 - c$ and gives [2, 0, 3, 1].

**Testing a square in constant time.** A queen at $(r, c)$ attacks every square in column $c$, every square with the same value of $r + c$, and every square with the same value of $r - c$. Squares with equal $r + c$ run from upper right to lower left, and squares with equal $r - c$ run from upper left to lower right. On an $n \times n$ board, $r + c$ goes from 0 to $2n - 2$ and $r - c$ from $-(n - 1)$ to $n - 1$, so adding $n - 1$ to the second gives both kinds of diagonal the indices 0 to $2n - 2$. Three arrays of flags, one for the columns and one for each kind of diagonal, then answer "is this square attacked?" with three lookups, where a loop over the earlier rows would take $O(n)$ time.

![Top left: a 4 by 4 board with r + c written in each square; the squares with value 3 run from the top right corner to the bottom left corner and are shaded. Top right: the same board with r − c + 3; the squares with value 3 run from the top left corner to the bottom right corner and are shaded. Bottom: the solution [1, 3, 0, 2], with queens at row 0 column 1, row 1 column 3, row 2 column 0 and row 3 column 2, and its mirror image [2, 0, 3, 1].](figures/queens-diagonals.svg)

*Figure 4. Top: the diagonal numbers r + c and r − c + 3 on a 4 × 4 board, one diagonal of each kind shaded. Bottom: the two solutions of 4-queens.*

```c id="place"
void place(int r) {          // put a queen in row r
    calls++;
    if (r == n) {            // every row holds a queen
        solutions++;
        if (n == 4)
            printf("[%d, %d, %d, %d]\n", col[0], col[1], col[2], col[3]);
        return;
    }
    for (int c = 0; c < n; c++) {
        if (col_used[c] || sum_used[r + c] || dif_used[r - c + n - 1])
            continue;        // attacked: prune this branch
        col[r] = c;          // choose
        col_used[c] = sum_used[r + c] = dif_used[r - c + n - 1] = true;
        place(r + 1);        // explore
        col_used[c] = sum_used[r + c] = dif_used[r - c + n - 1] = false;
    }
}
```

<SeeLink src="verify/see/nqueens.c" label="Step through the queens search in See" />

The program runs the search for $n = 1$ to 8. For $n = 4$ it prints the two solutions in the order of Figure 3, and the numbers of solutions are 1, 0, 0, 2, 10, 4, 40 and 92. The recursion is only $n + 1$ frames deep; the cost lies in the breadth of the tree. No closed formula for the number of solutions is known. The column rule alone already limits the tree to fewer than $e \cdot n!$ nodes, each of which tries $n$ columns, so the search takes $O(n \cdot n!)$ time, and the diagonal rule makes it far faster in practice.

<details><summary>Full program</summary>

```c title="nqueens.c"
#include <stdio.h>
#include <stdbool.h>

#define MAXN 8
int n;
int col[MAXN];               // col[r]: the column of the queen in row r
bool col_used[MAXN];         // a queen is in column c
bool sum_used[2 * MAXN - 1]; // a queen is on the diagonal where r + c is fixed
bool dif_used[2 * MAXN - 1]; // a queen is on the diagonal where r - c is fixed
long solutions, calls;

void place(int r) {          // put a queen in row r
    calls++;
    if (r == n) {            // every row holds a queen
        solutions++;
        if (n == 4)
            printf("[%d, %d, %d, %d]\n", col[0], col[1], col[2], col[3]);
        return;
    }
    for (int c = 0; c < n; c++) {
        if (col_used[c] || sum_used[r + c] || dif_used[r - c + n - 1])
            continue;        // attacked: prune this branch
        col[r] = c;          // choose
        col_used[c] = sum_used[r + c] = dif_used[r - c + n - 1] = true;
        place(r + 1);        // explore
        col_used[c] = sum_used[r + c] = dif_used[r - c + n - 1] = false;
    }
}

int main(void) {
    for (n = 1; n <= MAXN; n++) {
        solutions = calls = 0;
        place(0);
        printf("n = %d: %ld solution%s, %ld calls\n", n, solutions, solutions == 1 ? "" : "s", calls);
    }
    return 0;
}
```

```text output-of="nqueens.c"
n = 1: 1 solution, 2 calls
n = 2: 0 solutions, 3 calls
n = 3: 0 solutions, 6 calls
[1, 3, 0, 2]
[2, 0, 3, 1]
n = 4: 2 solutions, 17 calls
n = 5: 10 solutions, 54 calls
n = 6: 4 solutions, 153 calls
n = 7: 40 solutions, 552 calls
n = 8: 92 solutions, 2057 calls
```

</details>

> [!DEEPER] Going deeper: symmetry and bitmasks
> Every solution reflected from left to right is again a solution, and a solution and its mirror image have their row-0 queens in mirrored columns. For even $n$, the search can therefore try only the left half of row 0 and double the count: for $n = 8$, columns 0 to 3 of row 0 give 46 solutions, and $2 \times 46 = 92$. For odd $n$ the middle column of row 0 is its own mirror, so its solutions are counted once: for $n = 5$, columns 0 and 1 give 4 solutions and column 2 gives 2, and $2 \times 4 + 2 = 10$.
>
> The three flag arrays can also be three integers used as bit sets. The attacked columns of the next row are then the column bits together with the first diagonal bits shifted one place one way and the second diagonal bits shifted one place the other way, and the lowest free column is found with `x & -x`, a trick from [bit manipulation](/bit-manipulation#lowest-set-bit). This is the usual fast answer to LeetCode 52, which asks only for the number of solutions.

<Quiz id="q5" />

## Sudoku {#sudoku}

A sudoku grid has 81 cells in 9 rows, 9 columns and 9 boxes of $3 \times 3$ cells. Some cells hold given digits, and the task is to fill the others so that every row, every column and every box contains each digit from 1 to 9 exactly once. As a search, the state is the grid, a node chooses a digit for one empty cell, and a digit is pruned if its row, column or box already holds it. The box of cell $(r, c)$ has the index $3 \lfloor r/3 \rfloor + \lfloor c/3 \rfloor$, so the top-left box has index 0 and the bottom-right box index 8.

As in N-Queens, tables of flags make the test constant time: `row_has[r][d]` says that row `r` already contains digit `d`, and `col_has` and `box_has` do the same for columns and boxes. The function `put` writes a digit and sets its three flags, or erases it and clears them, and `fits` reads the three flags.

```c id="solve"
bool solve(void) {
    calls++;
    int r, c;
    if (!next_cell(&r, &c))
        return true;              // no empty cell: solved
    for (int d = 1; d <= 9; d++) {
        if (!fits(r, c, d))
            continue;             // d is already in the row, column or box
        put(r, c, d, true);       // choose
        if (solve())              // explore
            return true;
        put(r, c, d, false);      // unchoose
    }
    return false;                 // no digit fits here: backtrack
}
```

The search stops at the first solution. As soon as one call returns true, every caller returns true at once and leaves its digit in the grid. A call that tries all nine digits without success returns false, and its caller erases its own digit and tries the next one.

The helper `next_cell` decides which empty cell to fill next, and that decision matters a great deal. The full program solves a well-known puzzle with 30 given digits and 51 empty cells in two ways.

- Taking the first empty cell in reading order, it makes 4209 calls.
- Taking the empty cell with the fewest digits that still fit, it makes 52 calls: one for each of the 51 empty cells and a last one that finds no empty cell. Every cell it chose had exactly one digit left, so it never guessed.

The second rule is the **minimum-remaining-values** heuristic. It fills forced cells first, and when a wrong guess has been made, it finds the cell with no digit left as early as possible, which cuts that branch off near its top. Counting the digits for every empty cell at every call costs more per call, but it usually saves far more calls than it costs. Each of $m$ empty cells tries at most 9 digits, so the tree has at most $9^m$ leaves, and no rule for choosing cells is known that keeps the search small on every puzzle. Sudoku generalised to larger grids is NP-complete, so no fast method for every puzzle is expected; [the chapter on NP-completeness](/p-np-and-intractability#np-complete) explains what that means.

<details><summary>Full program</summary>

```c title="sudoku.c"
#include <stdio.h>
#include <stdbool.h>

int g[9][9];                                  // 0 marks an empty cell
bool row_has[9][10], col_has[9][10], box_has[9][10];
bool fewest;                                  // choose the cell with the fewest candidates
long calls;

int box(int r, int c) { return r / 3 * 3 + c / 3; }

bool fits(int r, int c, int d) {
    return !row_has[r][d] && !col_has[c][d] && !box_has[box(r, c)][d];
}

void put(int r, int c, int d, bool on) {      // write d into (r, c) or erase it
    g[r][c] = on ? d : 0;
    row_has[r][d] = col_has[c][d] = box_has[box(r, c)][d] = on;
}

bool next_cell(int *pr, int *pc) {            // false when no cell is empty
    int best = 10;
    for (int r = 0; r < 9; r++)
        for (int c = 0; c < 9; c++) {
            if (g[r][c] != 0)
                continue;
            if (!fewest) {
                *pr = r, *pc = c;
                return true;
            }
            int count = 0;
            for (int d = 1; d <= 9; d++)
                count += fits(r, c, d);
            if (count < best)
                best = count, *pr = r, *pc = c;
        }
    return best < 10;
}

bool solve(void) {
    calls++;
    int r, c;
    if (!next_cell(&r, &c))
        return true;              // no empty cell: solved
    for (int d = 1; d <= 9; d++) {
        if (!fits(r, c, d))
            continue;             // d is already in the row, column or box
        put(r, c, d, true);       // choose
        if (solve())              // explore
            return true;
        put(r, c, d, false);      // unchoose
    }
    return false;                 // no digit fits here: backtrack
}

const char *puzzle[9] = {
    "53..7....", "6..195...", ".98....6.", "8...6...3", "4..8.3..1",
    "7...2...6", ".6....28.", "...419..5", "....8..79"};

long run(bool f) {
    for (int r = 0; r < 9; r++)
        for (int c = 0; c < 9; c++) {
            g[r][c] = 0;
            for (int d = 1; d <= 9; d++)
                row_has[r][d] = col_has[r][d] = box_has[r][d] = false;
        }
    for (int r = 0; r < 9; r++)
        for (int c = 0; c < 9; c++)
            if (puzzle[r][c] != '.')
                put(r, c, puzzle[r][c] - '0', true);
    fewest = f, calls = 0;
    bool ok = solve();
    return ok ? calls : -1;
}

int main(void) {
    printf("first empty cell: %ld calls\n", run(false));
    printf("fewest candidates: %ld calls\n", run(true));
    for (int r = 0; r < 9; r++) {
        for (int c = 0; c < 9; c++)
            printf("%d", g[r][c]);
        printf("\n");
    }
    return 0;
}
```

```text output-of="sudoku.c"
first empty cell: 4209 calls
fewest candidates: 52 calls
534678912
672195348
198342567
859761423
426853791
713924856
961537284
287419635
345286179
```

</details>

## Word search in a grid {#word-search}

The word search problem (LeetCode 79) gives a grid of letters and a word, and asks whether the word can be spelled by a path that moves between horizontally or vertically adjacent cells and uses no cell twice. The search starts from every cell in turn. From a cell that matches the current letter it tries the four neighbours with the next letter. A node of the state-space tree is a path of cells, and a path is pruned as soon as its last cell does not match.

$$
\begin{array}{c|cccc}
 & 0 & 1 & 2 & 3 \\ \hline
0 & \mathtt{C} & \mathtt{A} & \mathtt{T} & \mathtt{S} \\
1 & \mathtt{O} & \mathtt{R} & \mathtt{E} & \mathtt{A} \\
2 & \mathtt{D} & \mathtt{O} & \mathtt{G} & \mathtt{S}
\end{array}
$$

The rule "no cell twice" needs a record of the cells on the current path. [Recursion in C](/recursion-in-c#word-search) kept a separate array of flags for that. A common shortcut overwrites the cell itself with a character that matches no letter while the path passes through it and writes the letter back afterwards, so the grid is its own record of the path.

```c id="word"
bool search(int r, int c, const char *w) {   // spell w starting at (r, c)
    if (*w == '\0')
        return true;                           // every letter matched
    if (r < 0 || r >= R || c < 0 || c >= C || g[r][c] != *w)
        return false;                          // off the grid, used, or wrong letter
    char saved = g[r][c];
    g[r][c] = '#';                             // choose: mark the cell as used
    bool found = search(r - 1, c, w + 1) || search(r + 1, c, w + 1)
              || search(r, c - 1, w + 1) || search(r, c + 1, w + 1);
    g[r][c] = saved;                           // unchoose: restore the letter
    return found;
}
```

In the grid above, CARE runs along (0, 0), (0, 1), (1, 1) and (1, 2), and DOGS is row 2. TEAS goes from the T down to the E, right to the A and up to the S at (0, 3). ROAR fails because neither O next to the R has an A beside it. ERE fails only because of the rule against reuse: the single R has one E beside it, and that E is already on the path. The program prints yes for the first three words and no for the last two.

A word of length $L$ can start at any of the $R \cdot C$ cells. From one start cell the second cell has at most 4 choices and every later cell at most 3, because the cell just left is marked, so the search follows at most $4 \cdot 3^{L-2}$ paths of full length. The time is $O(R \cdot C \cdot 3^L)$, and the extra space is the $L + 1$ frames of the deepest path.

<details><summary>Full program</summary>

```c title="wordsearch.c"
#include <stdio.h>
#include <stdbool.h>

#define R 3
#define C 4
char g[R][C + 1] = {"CATS", "OREA", "DOGS"};

bool search(int r, int c, const char *w) {   // spell w starting at (r, c)
    if (*w == '\0')
        return true;                           // every letter matched
    if (r < 0 || r >= R || c < 0 || c >= C || g[r][c] != *w)
        return false;                          // off the grid, used, or wrong letter
    char saved = g[r][c];
    g[r][c] = '#';                             // choose: mark the cell as used
    bool found = search(r - 1, c, w + 1) || search(r + 1, c, w + 1)
              || search(r, c - 1, w + 1) || search(r, c + 1, w + 1);
    g[r][c] = saved;                           // unchoose: restore the letter
    return found;
}

bool exists(const char *w) {
    for (int r = 0; r < R; r++)
        for (int c = 0; c < C; c++)
            if (search(r, c, w))
                return true;
    return false;
}

int main(void) {
    const char *words[] = {"CARE", "DOGS", "TEAS", "ROAR", "ERE"};
    for (int i = 0; i < 5; i++)
        printf("%s: %s\n", words[i], exists(words[i]) ? "yes" : "no");
    return 0;
}
```

```text output-of="wordsearch.c"
CARE: yes
DOGS: yes
TEAS: yes
ROAR: no
ERE: no
```

</details>

> [!DEEPER] Going deeper: many words at once with a trie
> LeetCode 212 asks for every word of a list that appears in the grid. Running the single-word search once per word repeats the same paths again and again. Instead, put all the words in a [trie](/tries) and run one search per start cell that walks the grid and the trie together. A path continues only while its letters spell a prefix that is in the trie, and a trie node with the end-of-word flag reports a word. Clearing that flag after the first report stops duplicates, and removing trie nodes whose subtrees have no words left prunes the later searches.


## Towers of Hanoi {#hanoi}

The Towers of Hanoi puzzle has three pegs A, B and C, and $n$ disks of different sizes stacked on A with the largest at the bottom. The disks must all go to C, moving one disk at a time and never placing a larger disk on a smaller one. The puzzle has no failed choices, so its solution is plain recursion rather than backtracking, but it is the classic example of a recursion whose calls branch, and of counting the work with a recurrence.

The largest disk, disk $n$, can move from A to C only when every smaller disk is off A and off C, so all of them must sit on B. That gives the whole solution: move the top $n - 1$ disks from A to B using C, move disk $n$ from A to C, and move the $n - 1$ disks from B to C using A. The two smaller tasks are the same puzzle with one disk fewer.

```c title="hanoi.c"
#include <stdio.h>

int moves = 0;

// move n disks from peg `from` to peg `to`, using peg `via`
void hanoi(int n, char from, char to, char via) {
    if (n == 0)
        return;                        // nothing to move
    hanoi(n - 1, from, via, to);       // park the n-1 smaller disks on via
    printf("move disk %d from %c to %c\n", n, from, to);
    moves++;
    hanoi(n - 1, via, to, from);       // bring them back on top of disk n
}

int main(void) {
    hanoi(3, 'A', 'C', 'B');
    printf("%d moves\n", moves);
    return 0;
}
```

```text output-of="hanoi.c"
move disk 1 from A to C
move disk 2 from A to B
move disk 1 from C to B
move disk 3 from A to C
move disk 1 from B to A
move disk 2 from B to C
move disk 1 from A to C
7 moves
```

![Four snapshots of three pegs A, B and C. At the start disks 3, 2 and 1 sit on A, largest at the bottom. After 3 moves disks 2 and 1 sit on B and disk 3 is alone on A. After 4 moves disk 3 has moved to C. After 7 moves all three disks sit on C.](figures/hanoi.svg)

*Figure 5. Three disks. The first 3 moves park the two smaller disks on B, move 4 carries disk 3, and the last 3 moves bring the small disks onto it.*

**Counting the moves.** Let $T(n)$ be the number of moves for $n$ disks. The function makes no move for zero disks, and otherwise makes the moves of two calls on $n - 1$ disks plus one:

$$
T(0) = 0, \qquad T(n) = 2\,T(n-1) + 1.
$$

The first values are $T(1) = 1$, $T(2) = 3$, $T(3) = 7$ and $T(4) = 15$, which suggests $T(n) = 2^n - 1$. Induction confirms it, since

$$
2\,(2^{n-1} - 1) + 1 = 2^n - 1.
$$

No method does better. Any solution must move disk $n$ at least once. Before its first move the other $n - 1$ disks must all be on the third peg, which takes at least $T(n-1)$ moves, and after its last move they must all be brought onto it, which takes at least $T(n-1)$ more. So every solution makes at least $2\,T(n-1) + 1$ moves. The recursion depth is only $n + 1$ frames, but the number of moves doubles with every disk: the legendary 64 disks need $2^{64} - 1 \approx 1.8 \times 10^{19}$ moves, about 585 billion years at one move per second.

<Quiz id="q6" />

## Branch and bound {#branch-and-bound}

So far every search has looked for all solutions or for any one. An optimisation problem asks for the best one: the most valuable load that fits in a knapsack, or the shortest tour through a set of cities. Plain backtracking can solve it by visiting every feasible leaf and remembering the best value seen so far. **Branch and bound** adds a second kind of pruning. At each node it computes an optimistic bound, a value that no completion of the partial solution can beat, and it abandons the node when the bound is no better than the best solution already found. For a maximum, the bound must never be lower than the true best completion, or the search could cut off the optimum.

Take a knapsack that holds weight 10 and four items with (weight, value) A (4, 40), B (7, 42), C (5, 25) and D (3, 12), listed by value per unit of weight, 10, 6, 5 and 4. Each level of the tree decides one item: take it if it fits, or leave it. A good bound comes from the [fractional knapsack](/greedy-algorithms#fractional-knapsack): add the remaining items in this order while they fit, and then the fraction of the next item that fills the space left. Since a real packing cannot do better than a packing allowed to cut an item, this value is a valid bound.

At the root the bound is $40 + \tfrac{6}{7} \cdot 42 = 76$. The search takes A, finds that B does not fit, takes C and reaches A and C with value 65; D does not fit either. The two branches still open are then cut off, because neither can beat 65: leaving C after A gives at most $40 + 12 = 52$, and leaving A at the root gives at most $42 + \tfrac{3}{5} \cdot 25 = 57$. The search makes 7 calls, against 20 for the same search without the bound, and both find the best value, 65.

<details><summary>Full program</summary>

```c title="knapsack_bb.c"
#include <stdio.h>
#include <stdbool.h>

// items sorted by value per unit of weight, highest first
int w[] = {4, 7, 5, 3}, v[] = {40, 42, 25, 12};
int n = 4, cap = 10;
int best = 0;
bool use_bound;
long calls;

// the best value any completion could reach: fill the rest greedily, a fraction of one item allowed
double bound(int i, int weight, int value) {
    double b = value;
    int room = cap - weight;
    for (; i < n && w[i] <= room; i++)
        room -= w[i], b += v[i];
    if (i < n)
        b += (double)v[i] * room / w[i];
    return b;
}

void branch(int i, int weight, int value) {
    calls++;
    if (value > best)
        best = value;                        // every node is a feasible packing
    if (i == n)
        return;
    if (use_bound && bound(i, weight, value) <= best)
        return;                              // cannot beat the best so far
    if (weight + w[i] <= cap)
        branch(i + 1, weight + w[i], value + v[i]);   // take item i
    branch(i + 1, weight, value);                    // leave item i
}

int main(void) {
    for (int b = 0; b <= 1; b++) {
        use_bound = b, best = 0, calls = 0;
        branch(0, 0, 0);
        printf("%s: best value %d, %ld calls\n", b ? "with bound" : "without bound", best, calls);
    }
    return 0;
}
```

```text output-of="knapsack_bb.c"
without bound: best value 65, 20 calls
with bound: best value 65, 7 calls
```

</details>

> [!DEEPER] Going deeper: where branch and bound pays off
> How much a bound helps depends on how tight it is and on how early a good solution is found. The fractional bound needs the items sorted by value per unit of weight, and taking them in that order also makes the first packings the search reaches good ones; in the example the first was already the best. Two more choices matter in practice. A best-first search keeps the open nodes in a [priority queue](/heaps-priority-queues-and-heapsort) by bound and always expands the most promising one, which often reaches the optimum sooner at the cost of memory for the queue. And a quick heuristic solution found before the search, such as the greedy packing, gives a good best-so-far value from the first call. For the knapsack itself, [dynamic programming](/dynamic-programming-patterns#knapsack) solves the problem in time proportional to the number of items times the capacity, which is better when the capacity is small; branch and bound is the usual tool when it is not, and for problems such as the travelling salesman.

<Quiz id="q7" />

## Classic interview questions {#interview}

Backtracking is a frequent interview topic, and most of its questions are variations of this chapter's searches: Subsets (LeetCode 78), Permutations (46), Combinations (77), N-Queens (51) and N-Queens II (52), Sudoku Solver (37) and Word Search (79). Binary Tree Paths (257) is the same choose, explore and unchoose pattern on a tree: push a node onto the path, explore its children and pop it. The problems below each add one idea.

**Problem 1 (LeetCode 90, Subsets II).** The input may contain equal elements, and each subset must be listed once. List the subsets of [1, 2, 2].

> [!SOLUTION] Show solution
>
> 1. Sort the input so that equal elements are next to each other, and use the start-index form, which records a subset at every node.
> 2. In the loop over `i` from `start`, skip `a[i]` when `i > start` and `a[i] == a[i - 1]`. Among the children of one node, equal elements would start identical subtrees, so only the first of them is explored. A repeated element can still be taken as the second element of a deeper choice, which is how [2, 2] arises.
> 3. For [1, 2, 2] the search records [ ], [1], [1, 2], [1, 2, 2], [2] and [2, 2], that is 6 subsets where the plain search would list 8.

**Problem 2 (LeetCode 47, Permutations II).** List the distinct permutations of [1, 1, 2].

> [!SOLUTION] Show solution
>
> 1. Sort the input and use the `used` array of this chapter's permutation search.
> 2. Skip `a[i]` when `a[i] == a[i - 1]` and `used[i - 1]` is false. The rule makes equal elements enter the permutation in their array order, so two equal elements are never swapped to make a copy of the same permutation.
> 3. For [1, 1, 2] the search prints 1 1 2, 1 2 1 and 2 1 1. In general the count is $n!$ divided by the factorial of each element's multiplicity; here
>
>    $$
>    \frac{3!}{2!} = 3.
>    $$

**Problem 3 (LeetCode 39 and 40, Combination Sum).** Find every combination of candidates that adds up to a target. In LeetCode 39 the candidates are distinct and each may be used any number of times; for [2, 3, 6, 7] and target 7. In LeetCode 40 the candidates may repeat and each may be used once; for [10, 1, 2, 7, 6, 1, 5] and target 8.

> [!SOLUTION] Show solution
>
> 1. Sort the candidates and use the start-index form with the remaining target as the state. A node whose remaining target is 0 is a solution.
> 2. Prune with the order: once a candidate is larger than the remaining target, so is every later one, so the loop can end with `break` instead of skipping one candidate with `continue`.
> 3. For LeetCode 39 the recursive call starts again at `i`, because the same candidate may be reused. The answer for target 7 is [2, 2, 3] and [7].
> 4. For LeetCode 40 the call starts at `i + 1`, and equal candidates are skipped among siblings as in Problem 1. The answer for target 8 is [1, 1, 6], [1, 2, 5], [1, 7] and [2, 6].

**Problem 4 (LeetCode 22, Generate Parentheses).** List all balanced strings of $n$ pairs of parentheses. For $n = 3$, how many are there?

> [!SOLUTION] Show solution
>
> 1. Build the string one character at a time, counting the open and the close parentheses used.
> 2. Add an opening parenthesis while fewer than $n$ have been used, and a closing one while fewer closes than opens have been used. These two rules keep every prefix balanced, so the search never builds an invalid string and needs no check at the leaves.
> 3. For $n = 3$ the leaves are ((())), (()()), (())(), ()(()) and ()()(), so there are 5.
> 4. The number of balanced strings is the Catalan number $\frac{1}{n+1}\binom{2n}{n}$, which grows roughly like $4^n$.

**Problem 5 (LeetCode 131, Palindrome Partitioning).** Split a string into pieces that are all palindromes, in every possible way. Do it for "aab".

> [!SOLUTION] Show solution
>
> 1. The state is the position `i` where the next piece starts. The choices are the ends `j` of that piece, and a piece is pruned unless `s[i..j]` reads the same backwards.
> 2. When `i` reaches the end of the string, the pieces chosen so far are one partition.
> 3. For "aab" the pieces starting at 0 are "a" and "aa" ("aab" is not a palindrome). After "a" the rest "ab" splits only as "a", "b". After "aa" the rest is "b". The answer is [a, a, b] and [aa, b].
> 4. A string of length $L$ has $2^{L-1}$ ways to cut it, so the search is exponential in the worst case, for example on a string of equal letters, where every piece is a palindrome. Precomputing a table of which pieces are palindromes makes each test constant time.

**Problem 6 (LeetCode 784, Letter Case Permutation).** List every string obtained from "a1b2" by changing letters to upper or lower case.

> [!SOLUTION] Show solution
>
> 1. Walk the string one position at a time. A digit has one choice, itself; a letter has two, its lower-case and its upper-case form.
> 2. This is the take-or-skip tree of subsets in disguise, with one level per letter, so a string with $m$ letters gives $2^m$ results.
> 3. "a1b2" has 2 letters and gives the 4 strings a1b2, a1B2, A1b2 and A1B2.

<Quiz id="q8" />

Several searches in this chapter solve the same smaller problem many times over. A subset-sum search asks again and again whether the first few elements can reach the same remaining target, and the number of ways to [climb stairs](/dynamic-programming#climbing-stairs) or [make change](/dynamic-programming#coin-ways) has the same repeated structure. When the answer to a subproblem depends only on a few numbers, it can be stored the first time it is computed and looked up afterwards. That is the idea of [dynamic programming](/dynamic-programming), the next chapter.
