---
title: "DP Intervals and Trees 3: Bursting Balloons for Maximum Coins"
slug: "dp-intervals-and-trees-problems-3"
date: "2026-12-24"
updated: "2026-12-24"
description: "Finds the most coins from popping a row of numbered bulbs in the best order. The chapter compares trying every order with an interval table that asks which bulb is popped last, and derives the cubic cost."
tags: [data-structures, algorithms, interview-problems, dp-intervals-and-trees, c]
series: "Data Structures and Algorithms"
series_order: 172
teaches: [lc312-burst-balloons]
mentions: [zero-one-knapsack, unbounded-knapsack, longest-common-subsequence, edit-distance]
prerequisites: [dynamic-programming-patterns, dp-intervals-and-trees-problems-2]
merged_from: []
---

An interval DP describes the best answer for a stretch of the input, $f(l, r)$, builds the stretches from short to long, and reads the answer off the stretch that covers everything. The chapter on [dynamic programming patterns](/dynamic-programming-patterns#matrix-chain) did this for matrix-chain multiplication, where the stretch is a run of matrices and the new idea is to ask which multiplication happens last. The [previous chapter](/dp-intervals-and-trees-problems-2) filled a table over the stretches of a word to find its longest palindromic subsequence.

This chapter has one problem, a hard one on the same kind of table. Its new idea is to choose the split point as the last move of a stretch instead of the first.

## Pop a row of bulbs for the most coins {#lc312}

Practise it on LeetCode: 312. Burst Balloons.

A row of $n$ bulbs is given, and bulb $i$ shows a number $a[i]$ that is 0 or more. You pop the bulbs one at a time, in any order, until none is left. Popping a bulb earns coins equal to its own number times the number on its left neighbour times the number on its right neighbour, where the neighbours are the bulbs that still stand at that moment. At an end of the row there is no neighbour, and that side counts as 1. The task is to find the largest total number of coins over all orders.

Take the row 3 1 5 8. Popping the bulb with number 1 first earns $3 \cdot 1 \cdot 5 = 15$ coins, and the row becomes 3 5 8. The order matters because every pop changes who the neighbours are. The best order for this row earns 167 coins in total, and the table below finds it without trying the others. The usual limits are $n \le 300$ and numbers up to 100, which hints at a cubic algorithm.

### Brute force {#lc312-brute}

The direct method tries every order. A recursive function picks which standing bulb to pop next, adds its price, and recurses on the shorter row, remembering which bulbs are still alive. Finding the two neighbours of a bulb means scanning outward to the nearest living bulb on each side. There are $n!$ orders, and each pop costs a scan, so the total work grows faster than $n!$. For 8 bulbs that is 40320 orders, and for 12 bulbs it is 479001600, already too many to try. The limit of 300 bulbs is far out of reach.

A greedy rule does not rescue it. Popping the smallest number first sounds sensible, since it spends the cheap bulbs early. On 3 1 5 8 it pops 1 for 15 coins, then 3 for $1 \cdot 3 \cdot 5 = 15$, then 5 for $1 \cdot 5 \cdot 8 = 40$, then 8 for 8, a total of 78, far below 167. The program below runs the exhaustive search on our row and confirms the best total.

<details><summary>Brute force program</summary>

```c title="pop_bulbs_brute.c"
#include <stdio.h>

#define BMAX 12

/* Brute force: try every order of popping.
   alive[i] says bulb i is still on the row. */
static int try_all(const int a[], int n, int alive[], int left)
{
    int i, p, q, best = 0, c, got;
    if (left == 0)
        return 0;
    for (i = 0; i < n; i++) {
        if (!alive[i])
            continue;
        p = 1;
        for (q = i - 1; q >= 0; q--)
            if (alive[q]) {
                p = a[q];
                break;
            }
        got = p;
        p = 1;
        for (q = i + 1; q < n; q++)
            if (alive[q]) {
                p = a[q];
                break;
            }
        got = got * a[i] * p;
        alive[i] = 0;
        c = got + try_all(a, n, alive, left - 1);
        alive[i] = 1;
        if (c > best)
            best = c;
    }
    return best;
}

int pop_bulbs_brute(const int a[], int n)
{
    int alive[BMAX], i;
    for (i = 0; i < n; i++)
        alive[i] = 1;
    return try_all(a, n, alive, n);
}

int main(void)
{
    int a[] = {3, 1, 5, 8};
    printf("most coins by trying every order: %d\n",
           pop_bulbs_brute(a, 4));
    return 0;
}
```

```text output-of="pop_bulbs_brute.c"
most coins by trying every order: 167
```

</details>

### The key observation {#lc312-idea}

The natural question is which bulb to pop first. It leads nowhere, because once a bulb is gone its two neighbours become neighbours of each other. The bulbs to its left and to its right then interact, so the leftover problem is no longer a separate left row and a separate right row.

The useful question is which bulb is popped last in a stretch. Fix two bulbs $l$ and $r$ that stay standing, and look at the bulbs strictly between them. If bulb $k$ is the last one popped from that stretch, every other bulb between $l$ and $r$ is already gone when $k$ is popped. Its neighbours at that moment are exactly $l$ and $r$, so its price is $v[l] \cdot v[k] \cdot v[r]$, whatever happened earlier. While $k$ stands, it also separates the bulbs between $l$ and $k$ from those between $k$ and $r$, and those two groups are popped independently. Each group is a smaller problem of the same kind, with $l$ and $k$ (or $k$ and $r$) as the standing ends.

Pad the row with a 1 at each end, so $v[0] = 1$, $v[1], \dots, v[n]$ are the given numbers and $v[n+1] = 1$. Let $dp[l][r]$ be the most coins from popping every bulb strictly between positions $l$ and $r$, with $l$ and $r$ left standing. Then

$$dp[l][r] = \max_{l < k < r} \bigl( dp[l][k] + dp[k][r] + v[l]\,v[k]\,v[r] \bigr),$$

and $dp[l][r] = 0$ when nothing lies between them. The answer is $dp[0][n+1]$. The padding turns the two ends of the row into ordinary walls, so no special case is needed.

<Quiz id="q1" />

### The solution in C {#lc312-code}

The function copies the row into a padded array $v$ and clears the table. The table is `static` because 302 by 302 ints take about 365 KB, too much for a comfortable stack frame.

```c id="lc312-core"
/* a[0..n-1] are the numbers on a row of bulbs. Popping
   a bulb earns its number times the numbers of its two
   neighbours at that moment (past either end counts
   as 1). Returns the most coins for popping all bulbs. */
int pop_bulbs(const int a[], int n)
{
    static int dp[MAXN + 2][MAXN + 2];
    int v[MAXN + 2];
    int i, len, l, r, k, best, c;
    v[0] = 1;
    v[n + 1] = 1;
    for (i = 1; i <= n; i++)
        v[i] = a[i - 1];
    for (l = 0; l <= n + 1; l++)
        for (r = 0; r <= n + 1; r++)
            dp[l][r] = 0;
```

The second half fills the table. The first loop is over the length `len = r - l`, so that when a cell $(l, r)$ is computed, the cells $(l, k)$ and $(k, r)$ are shorter and already known. For each cell, `k` runs strictly between `l` and `r`, and `best` keeps the largest candidate. It starts at 0, which is safe because every price is at least 0. Cells with nothing between them keep their value 0 from the clearing loop, and the length starts at 2 for that reason.

```c id="lc312-core-b"
    for (len = 2; len <= n + 1; len++)
        for (l = 0; l + len <= n + 1; l++) {
            r = l + len;
            best = 0;
            for (k = l + 1; k < r; k++) {
                c = dp[l][k] + dp[k][r]
                    + v[l] * v[k] * v[r];
                if (c > best)
                    best = c;
            }
            dp[l][r] = best;
        }
    return dp[0][n + 1];
}
```

<details><summary>Full program</summary>

```c title="pop_bulbs.c"
#include <stdio.h>

#define MAXN 300

/* a[0..n-1] are the numbers on a row of bulbs. Popping
   a bulb earns its number times the numbers of its two
   neighbours at that moment (past either end counts
   as 1). Returns the most coins for popping all bulbs. */
int pop_bulbs(const int a[], int n)
{
    static int dp[MAXN + 2][MAXN + 2];
    int v[MAXN + 2];
    int i, len, l, r, k, best, c;
    v[0] = 1;
    v[n + 1] = 1;
    for (i = 1; i <= n; i++)
        v[i] = a[i - 1];
    for (l = 0; l <= n + 1; l++)
        for (r = 0; r <= n + 1; r++)
            dp[l][r] = 0;
    for (len = 2; len <= n + 1; len++)
        for (l = 0; l + len <= n + 1; l++) {
            r = l + len;
            best = 0;
            for (k = l + 1; k < r; k++) {
                c = dp[l][k] + dp[k][r]
                    + v[l] * v[k] * v[r];
                if (c > best)
                    best = c;
            }
            dp[l][r] = best;
        }
    return dp[0][n + 1];
}

int main(void)
{
    int a[] = {3, 1, 5, 8};
    printf("most coins: %d\n", pop_bulbs(a, 4));
    return 0;
}
```

</details>

```text id="lc312-out" output-of="pop_bulbs.c"
most coins: 167
```

<SeeLink src="verify/see/pop_bulbs_see.c" output="lc312-out" label="Step through this in See" />

### Trace on our example {#lc312-trace}

The padded row is 1 3 1 5 8 1, positions 0 to 5, and the answer is $dp[0][5]$. The 20 steps of the run below come in four rounds, one per length.

Length 2 has one bulb between the ends, so each cell has a single candidate. Cell $(0, 2)$ pops the 3 between two 1s for 3 coins. Cell $(1, 3)$ pops the 1 between 3 and 5 for 15. Cell $(2, 4)$ pops the 5 between 1 and 8 for 40, and cell $(3, 5)$ pops the 8 between 5 and 1 for 40.

Length 3 has two candidates per cell. For cell $(1, 4)$, the bulbs between positions 1 and 4 are the 1 and the 5. Choosing the 1 as the last pop costs $3 \cdot 1 \cdot 8 = 24$ for the pop plus 40 for the bulb on its right, a total of 64. Choosing the 5 as the last pop earns $3 \cdot 5 \cdot 8 = 120$ plus 15 for the 1 on its left, a total of 135, which wins. Cell $(0, 3)$ gets 30 and cell $(2, 5)$ gets 48 in the same way.

Length 4 gives 159 for cell $(0, 4)$ and 159 for cell $(1, 5)$. The last round is the whole row. Choosing the 3 as the last pop gives $3 + 159 = 162$. Choosing the 8 as the last pop, the final step, gives $dp[0][4] + dp[4][5] + 1 \cdot 8 \cdot 1 = 159 + 0 + 8 = 167$. That is the answer.

Every cell is the same small decision: which bulb of the stretch goes last. The table only records the answer to that decision for every stretch, so that a longer stretch can reuse the shorter ones instead of solving them again. The greedy rule fails because it commits to an order by looking at single numbers, while the table compares whole stretches. The cell $(1, 4)$ shows it: the cheap bulb 1 is a poor last pop, and the bulb 5 next to the big 8 is a much better one.

The program remembers the winning `k` of each cell. Reading those back from the top gives the order: the last pop is the 8, before it the left part 3 1 5 has its own last pop, the 3, and so on. Popped in time order, the best row is 1, then 5, then 3, then 8, earning 15, 120, 24 and 8 coins. They add up to 167.

<Quiz id="q2" />

<details><summary>Trace of the run</summary>

```text id="lc312-trace" output-of="pop_bulbs_trace.c"
v = 1 3 1 5 8 1
len=2 l=0 r=2 (v[l]=1 v[r]=1)
  step  1: k=1 v[k]=3 dp[l][k]=0 dp[k][r]=0 gain=1*3*1=3 c=3 -> best=3
  dp[0][2] = 3 (last popped: position 1)
len=2 l=1 r=3 (v[l]=3 v[r]=5)
  step  2: k=2 v[k]=1 dp[l][k]=0 dp[k][r]=0 gain=3*1*5=15 c=15 -> best=15
  dp[1][3] = 15 (last popped: position 2)
len=2 l=2 r=4 (v[l]=1 v[r]=8)
  step  3: k=3 v[k]=5 dp[l][k]=0 dp[k][r]=0 gain=1*5*8=40 c=40 -> best=40
  dp[2][4] = 40 (last popped: position 3)
len=2 l=3 r=5 (v[l]=5 v[r]=1)
  step  4: k=4 v[k]=8 dp[l][k]=0 dp[k][r]=0 gain=5*8*1=40 c=40 -> best=40
  dp[3][5] = 40 (last popped: position 4)
len=3 l=0 r=3 (v[l]=1 v[r]=5)
  step  5: k=1 v[k]=3 dp[l][k]=0 dp[k][r]=15 gain=1*3*5=15 c=30 -> best=30
  step  6: k=2 v[k]=1 dp[l][k]=3 dp[k][r]=0 gain=1*1*5=5 c=8 (best stays 30)
  dp[0][3] = 30 (last popped: position 1)
len=3 l=1 r=4 (v[l]=3 v[r]=8)
  step  7: k=2 v[k]=1 dp[l][k]=0 dp[k][r]=40 gain=3*1*8=24 c=64 -> best=64
  step  8: k=3 v[k]=5 dp[l][k]=15 dp[k][r]=0 gain=3*5*8=120 c=135 -> best=135
  dp[1][4] = 135 (last popped: position 3)
len=3 l=2 r=5 (v[l]=1 v[r]=1)
  step  9: k=3 v[k]=5 dp[l][k]=0 dp[k][r]=40 gain=1*5*1=5 c=45 -> best=45
  step 10: k=4 v[k]=8 dp[l][k]=40 dp[k][r]=0 gain=1*8*1=8 c=48 -> best=48
  dp[2][5] = 48 (last popped: position 4)
len=4 l=0 r=4 (v[l]=1 v[r]=8)
  step 11: k=1 v[k]=3 dp[l][k]=0 dp[k][r]=135 gain=1*3*8=24 c=159 -> best=159
  step 12: k=2 v[k]=1 dp[l][k]=3 dp[k][r]=40 gain=1*1*8=8 c=51 (best stays 159)
  step 13: k=3 v[k]=5 dp[l][k]=30 dp[k][r]=0 gain=1*5*8=40 c=70 (best stays 159)
  dp[0][4] = 159 (last popped: position 1)
len=4 l=1 r=5 (v[l]=3 v[r]=1)
  step 14: k=2 v[k]=1 dp[l][k]=0 dp[k][r]=48 gain=3*1*1=3 c=51 -> best=51
  step 15: k=3 v[k]=5 dp[l][k]=15 dp[k][r]=40 gain=3*5*1=15 c=70 -> best=70
  step 16: k=4 v[k]=8 dp[l][k]=135 dp[k][r]=0 gain=3*8*1=24 c=159 -> best=159
  dp[1][5] = 159 (last popped: position 4)
len=5 l=0 r=5 (v[l]=1 v[r]=1)
  step 17: k=1 v[k]=3 dp[l][k]=0 dp[k][r]=159 gain=1*3*1=3 c=162 -> best=162
  step 18: k=2 v[k]=1 dp[l][k]=3 dp[k][r]=48 gain=1*1*1=1 c=52 (best stays 162)
  step 19: k=3 v[k]=5 dp[l][k]=30 dp[k][r]=40 gain=1*5*1=5 c=75 (best stays 162)
  step 20: k=4 v[k]=8 dp[l][k]=159 dp[k][r]=0 gain=1*8*1=8 c=167 -> best=167
  dp[0][5] = 167 (last popped: position 4)
dp table, row l, column r:
   0   0   3  30 159 167
   0   0   0  15 135 159
   0   0   0   0  40  48
   0   0   0   0   0  40
   0   0   0   0   0   0
   0   0   0   0   0   0
answer dp[0][5] = 167, 20 steps
```

</details>

### Cost and edge cases {#lc312-cost}

**Time.** The table has $n + 2$ positions, and one candidate is evaluated for every triple $l < k < r$ of positions. The number of such triples is

$$\binom{n+2}{3} = \frac{(n+2)(n+1)n}{6}.$$

For $n = 4$ this is $6 \cdot 5 \cdot 4 / 6 = 20$, the 20 steps of the trace. For $n = 12$ it is 364, against 479001600 orders for the brute force. For $n = 300$ it is $302 \cdot 301 \cdot 300 / 6 = 4545100$ steps, a few milliseconds of work. The time is $O(n^3)$. The same table written top-down with memoisation visits the same cells and does the same work, with a recursion depth of up to $n$.

**Space.** The table has $(n+2)^2$ cells, so the space is $O(n^2)$.

**Overflow.** One pop earns at most $100^3 = 10^6$ coins, and there are at most 300 pops, so the total is at most $3 \cdot 10^8$, below the int limit of 2147483647. A row of 300 bulbs that all show 100 earns 298010100. With numbers up to 1000 the total could reach about $3 \cdot 10^{11}$ and would need a 64-bit type, so it is worth asking about the limits before choosing the type.

**Edge cases.**
- An empty row gives 0: the length loop does not run and $dp[0][1]$ is 0.
- One bulb earns its own number, since both neighbours are the imaginary 1s: the row 7 gives 7.
- Two bulbs show that order matters. For 1 2, popping the 1 first earns $1 \cdot 1 \cdot 2 = 2$ and then the 2 earns 2, a total of 4. Popping the 2 first earns 2 and then the 1 earns 1, a total of 3.
- Zeros are harmless: the row 0 0 0 earns 0. A 0 between two big numbers is often popped early, because it removes a bulb at no cost: for 9 0 9 the best is 90, from 0 coins for the 0, then $1 \cdot 9 \cdot 9 = 81$, then 9.
- All equal: five bulbs showing 5 earn 405, and six bulbs showing 1 earn 6, one coin each.
- Negative numbers are excluded by the problem. If they were allowed, `best` would have to start from the first candidate instead of 0.

<Quiz id="q3" />

> [!NOTE] Interview corner
> **Say aloud.** Trying every order is $n!$. A DP over which bulb goes first does not work, because after a pop the two sides become neighbours. So I ask which bulb goes last in a stretch. While it stands, its neighbours are the two walls of the stretch, so its price is fixed and the two sides are independent. I pad both ends with 1, let $dp[l][r]$ be the best for the bulbs strictly between $l$ and $r$, and fill by increasing length. Three loops give $O(n^3)$ time and $O(n^2)$ space.
>
> **Follow-ups.** Print the order of pops: store the best $k$ for each cell and read it back recursively, left part, right part, then $k$ last, and reverse the roles to get time order. Write it top-down with memoisation and compare. Ask what changes with negative numbers. Name the relatives: matrix-chain multiplication has the same shape with a minimum instead of a maximum.
>
> **Classic mistakes.** Using the first popped bulb as the split. Forgetting the 1s at the ends or reading $v$ outside its range. Filling the table in an order where $dp[k][r]$ is not ready yet, instead of by increasing length. Letting $k$ reach $l$ or $r$. Using an int when the numbers can be large.

## Choosing the last move {#wrap}

The coin problem looks like a search over orders, and the table works because the question changes from the first pop to the last pop of a stretch. The last bulb has two fixed neighbours, which fixes its price and splits the stretch into two independent parts. Padding the row with 1s, filling by length and trying every split point give a cubic algorithm, 364 steps for 12 bulbs instead of 479001600 orders. The same last-move idea reappears whenever removing an item changes who is next to whom.

<Quiz id="q4" />
