---
title: "Binary Search, Round 2, 13: Splitting an Array into Balanced Parts"
slug: "binary-search-problems-13"
date: "2026-12-24"
updated: "2026-12-24"
description: "Cut an array into k neighbouring pieces so that the largest piece sum is as small as possible, by binary searching on the answer with a greedy test."
tags: [data-structures, algorithms, interview-problems, binary-search, c]
series: "Data Structures and Algorithms"
series_order: 190
teaches: [lc410-split-array-largest-sum]
mentions: [rotated-array-search]
prerequisites: [binary-search, binary-search-problems-12]
merged_from: []
---

The earlier chapters of this pattern searched sorted arrays, and later ones searched an answer that has no array at all. [Binary search on the answer](/binary-search#on-the-answer) works whenever a yes/no question about a candidate value reads "no, no, ..., no, yes, yes, ..., yes" as the candidate grows. You fix the smallest and largest possible answer, probe the middle, and keep the half that must contain the first "yes". The cost is the number of probes times the cost of one test. The previous chapter, [the median of two sorted arrays](/binary-search-problems-12), searched a cut position. This last chapter of the pattern has one hard problem in which the yes/no test is itself a greedy pass over the array.

## k balanced pieces of an array {#lc410}

Practise it on LeetCode: 410. Split Array Largest Sum.

You are given a row of $n$ numbers, all zero or larger, and a number $k$ with $1 \le k \le n$. Cut the row into exactly $k$ pieces. Each piece is a run of neighbouring numbers and holds at least one number, and you may not reorder anything. Every piece has a sum. The largest of the $k$ sums is the "largest piece" of that cutting. Among all ways to cut, find the smallest possible largest piece and return its sum.

Our example is the row 4 9 3 6 8 2 with $k = 3$. One cutting is [4 9] [3 6] [8 2], with sums 13, 9 and 10, so its largest piece is 13. Another is [4] [9 3 6] [8 2], with sums 4, 18 and 10, and its largest piece is 18. The best cutting of this row has largest piece 13, and the rest of the chapter explains why nothing smaller is possible.

The same row gives other answers for other $k$. With $k = 1$ the single piece is the whole row, so the answer is 32. With $k = 2$ the answer is 16, with $k = 4$ it is 10, and with $k = 6$ every number stands alone, so the answer is the largest number, 9. Notice that the answer only goes down as $k$ goes up.

### Brute force {#lc410-brute}

A row of $n$ numbers has $n - 1$ gaps between neighbours, and a cutting into $k$ pieces chooses $k - 1$ of those gaps. The brute force tries every choice, computes the piece sums for each and keeps the smallest largest piece. The recursive function in the box below does this: it decides where the next piece ends, then recurses on the rest with one piece fewer.

The number of cuttings is the number of ways to choose $k - 1$ gaps out of $n - 1$. For our row that is $\binom{5}{2} = 10$ cuttings, which is nothing. For $n = 30$ and $k = 15$ it is $\binom{29}{14} = 77{,}558{,}760$, and for the usual contest size of $n = 1000$ and $k = 50$ the count has more than 80 digits. A middle road is dynamic programming over the pair (pieces used, prefix length). It costs $O(k n^2)$, which is about 25 million steps for $n = 1000$ and $k = 50$. That is usable, and the binary search below needs about thirty thousand.

<details><summary>Brute force program</summary>

```c title="split_array_brute.c"
#include <stdio.h>

/* Brute force: place the k - 1 cuts in every
   possible way, and keep the smallest "largest
   piece sum". start: where the next piece begins;
   left: pieces still to make; big: the largest
   piece sum so far. */
static int try_cuts(const int a[], int n, int start,
                    int left, int big)
{
    int i, sum = 0, best = -1, r;
    if (left == 1) {
        for (i = start; i < n; i++)
            sum += a[i];
        return sum > big ? sum : big;
    }
    for (i = start; i <= n - left; i++) {
        sum += a[i];
        r = try_cuts(a, n, i + 1, left - 1,
                     sum > big ? sum : big);
        if (best < 0 || r < best)
            best = r;
    }
    return best;
}

int split_array_brute(const int a[], int n, int k)
{
    return try_cuts(a, n, 0, k, 0);
}

int main(void)
{
    int a[] = {4, 9, 3, 6, 8, 2};
    printf("smallest largest piece = %d\n", split_array_brute(a, 6, 3));
    return 0;
}
```

```text output-of="split_array_brute.c"
smallest largest piece = 13
```

</details>

<Quiz id="q1" />

### The key observation {#lc410-idea}

The direct question, "what is the smallest largest piece?", has no obvious way in. The reversed question is easy. Given a limit `cap`, can the row be cut into at most $k$ pieces so that no piece sums to more than `cap`?

A greedy pass answers it. Walk from left to right and keep adding numbers to the current piece. When the next number would push the piece over `cap`, close the piece and start a new one with that number. Every cut this pass makes is forced, because cutting earlier only leaves a smaller piece and the pieces after it get no easier. So the greedy pass uses the fewest pieces that any cutting with that limit can use. Call that count `pieces(cap)`.

Three facts turn this into a binary search.

1. The limit `cap` must be at least the largest single number, since that number has to sit in some piece. It is always enough to take `cap` equal to the total, which needs one piece. So the answer lies between the largest number and the total.
2. `pieces(cap)` never grows when `cap` grows, because any cutting that respects a small limit also respects a larger one. The test "`pieces(cap)` is at most $k$" therefore reads no, no, ..., no, yes, yes, ..., yes over the range, and the first yes is the answer.
3. The test uses "at most $k$" and not "exactly $k$". If fewer than $k$ pieces suffice, split any piece with two or more numbers into two. Sums only shrink, so the largest piece does not grow, and $k \le n$ guarantees there are enough numbers to make $k$ non-empty pieces.

For our row the range runs from 9 to 32. Cap 12 needs the four pieces [4] [9 3] [6] [8 2], which is too many for $k = 3$. Cap 13 needs three pieces, so 13 is the first yes.

<Quiz id="q2" />

### The solution in C {#lc410-code}

The helper `pieces(a, n, cap)` is the greedy pass. It starts `count` at 1, because the first piece exists before any cut is made, and keeps a running `sum` for the current piece. For each number it asks whether `sum + a[i] > cap`. If so, a new piece starts: `count` goes up and `sum` returns to 0. In either case `a[i]` then joins the current piece. The condition uses `>` because a piece that equals `cap` exactly is legal. The full listing with this helper is in the box after the output.

The function below is the binary search. The first loop finds the largest number for `lo` and the total for `hi`. Then the loop probes `mid`. A feasible `mid` might itself be the answer, so the update is `hi = mid`. An infeasible `mid` is too small, so the update is `lo = mid + 1`. The midpoint is written as `lo + (hi - lo) / 2` so that the addition cannot overflow. When `lo` and `hi` meet, that value is the answer.

```c id="lc410-core"
/* Cuts a[0..n-1] into k pieces, keeping the order,
   so that the largest piece sum is as small as
   possible, and returns that sum.
   1 <= k <= n, and every a[i] >= 0. */
int split_array(const int a[], int n, int k)
{
    int i, lo = 0, hi = 0;
    for (i = 0; i < n; i++) {
        if (a[i] > lo)
            lo = a[i];
        hi += a[i];
    }
    while (lo < hi) {
        int mid = lo + (hi - lo) / 2;
        if (pieces(a, n, mid) <= k)
            hi = mid;
        else
            lo = mid + 1;
    }
    return lo;
}
```

<details><summary>Full program</summary>

```c title="split_array.c"
#include <stdio.h>

/* How many pieces are needed when no piece may sum
   to more than cap. Needs cap >= every a[i]. */
static int pieces(const int a[], int n, int cap)
{
    int i, count = 1, sum = 0;
    for (i = 0; i < n; i++) {
        if (sum + a[i] > cap) {
            count++;
            sum = 0;
        }
        sum += a[i];
    }
    return count;
}

/* Cuts a[0..n-1] into k pieces, keeping the order,
   so that the largest piece sum is as small as
   possible, and returns that sum.
   1 <= k <= n, and every a[i] >= 0. */
int split_array(const int a[], int n, int k)
{
    int i, lo = 0, hi = 0;
    for (i = 0; i < n; i++) {
        if (a[i] > lo)
            lo = a[i];
        hi += a[i];
    }
    while (lo < hi) {
        int mid = lo + (hi - lo) / 2;
        if (pieces(a, n, mid) <= k)
            hi = mid;
        else
            lo = mid + 1;
    }
    return lo;
}

int main(void)
{
    int a[] = {4, 9, 3, 6, 8, 2};
    printf("smallest largest piece = %d\n", split_array(a, 6, 3));
    return 0;
}
```

</details>

```text id="lc410-out" output-of="split_array.c"
smallest largest piece = 13
```

<SeeLink src="verify/see/split_array.c" output="lc410-out" label="Step through this in See" />

### Trace on our example {#lc410-trace}

Here is the program on our example. It matches the answer found by the brute force.

The trace below shows every probe. The search starts with `lo` = 9, the largest number, and `hi` = 32, the total. The first probe is `mid` = 20. A cap of 20 gives the pieces [4 9 3] and [6 8 2], which is 2 pieces, at most 3, so 20 is feasible and `hi` becomes 20. The second probe is `mid` = 14, and the greedy pass builds [4 9] [3 6] [8 2], three pieces, feasible again, so `hi` becomes 14.

The third probe is `mid` = 11. At cap 11 the number 4 cannot take 9 along (13 is over 11), so [4] stands alone, then [9], then [3 6], then [8 2]. Four pieces are too many, so `lo` becomes 12. The fourth probe is `mid` = 13. Now 4 + 9 = 13 fits exactly, adding 3 would give 16, so the pass cuts and continues with [3 6] and [8 2]. Three pieces, feasible, `hi` becomes 13. The fifth probe is `mid` = 12, which needs [4] [9 3] [6] [8 2], four pieces, so `lo` becomes 13. Now `lo` and `hi` are both 13 and the loop stops.

Each probe contains its own loop over the six numbers, so the picture is a loop inside a loop: five probes, each running one greedy pass.

<details><summary>Trace of the run</summary>

```text id="lc410-trace" output-of="trace_split_array.c"
a = 4 9 3 6 8 2, k = 3
start: lo = largest value = 9, hi = total = 32
probe 1: lo = 9, hi = 32, mid = 20, greedy pieces with cap 20: [4 9 3] [6 8 2] = 2 pieces <= 3, feasible, hi = 20
probe 2: lo = 9, hi = 20, mid = 14, greedy pieces with cap 14: [4 9] [3 6] [8 2] = 3 pieces <= 3, feasible, hi = 14
probe 3: lo = 9, hi = 14, mid = 11, greedy pieces with cap 11: [4] [9] [3 6] [8 2] = 4 pieces > 3, too many, lo = 12
probe 4: lo = 12, hi = 14, mid = 13, greedy pieces with cap 13: [4 9] [3 6] [8 2] = 3 pieces <= 3, feasible, hi = 13
probe 5: lo = 12, hi = 13, mid = 12, greedy pieces with cap 12: [4] [9 3] [6] [8 2] = 4 pieces > 3, too many, lo = 13
stop: lo = hi = 13
answer 13
```

</details>

<Quiz id="q3" />

### Cost and edge cases {#lc410-cost}

One probe is one greedy pass over the array, which costs $\Theta(n)$. The search range starts with $\text{total} - \text{max}$ as its width and the width halves with every probe, so the number of probes is about $\log_2$ of that width. For our row the width is 32 - 9 = 23, and five probes are enough, which is what the trace shows. If $S$ is the total of the numbers, the whole search costs $\Theta(n \log S)$. For $n = 1000$ numbers of size up to a million, $S$ is at most a billion, so there are at most 30 probes and about 30,000 steps in total. The number of pieces $k$ does not appear in the cost. The space is $\Theta(1)$, since only `lo`, `hi`, `mid`, `count` and `sum` are kept.

Overflow deserves one sentence of its own. The total must fit in an `int`; with the sizes above it is at most a billion, below $2^{31}$. For larger inputs, use `long long` for the sums. The midpoint formula already avoids overflow in `lo + hi`.

Edge cases that the search handles without special code:

- One number and $k = 1$, for example the row 5: `lo` and `hi` are both 5 and the loop never runs. The answer is 5.
- $k = n$: every number is a piece, `lo` starts at the largest number and the answer is that number. For the row 1 1 1 1 with $k = 4$ the answer is 1.
- $k = 1$: the answer is the total. For the row 1 1 1 1 it is 4.
- One large number dominates: for the row 10 5 1 1 1 1 with $k = 2$ the answer is 10, since the large number takes one piece and the rest fit in the other.
- All zeros: for the row 0 0 0 with $k = 2$, `lo` and `hi` are both 0 at the start and the answer is 0.
- All numbers equal: for the row 2 2 2 2 2 2 with $k = 3$ the answer is 4, two numbers per piece.

Negative numbers are excluded. The greedy argument and the monotonicity of `pieces(cap)` both rely on a piece sum that only grows as numbers are added, so a row with negative numbers needs the dynamic programming solution instead.

> [!NOTE] Interview corner
> **What to say aloud.** "The brute force tries every placement of the $k - 1$ cuts, which is $\binom{n-1}{k-1}$ cuttings. I reverse the question: for a given cap, the fewest pieces comes from a greedy pass, and that count never grows when the cap grows. So I binary search the cap between the largest number and the total. The cost is $O(n \log S)$ and does not depend on $k$."
>
> **Usual follow-ups.** Printing the cuts: run the greedy pass once more with the final cap and record where it cuts, which gives a valid best cutting. Why greedy is optimal: every cut it makes is forced, since closing a piece earlier never helps when sums only grow. Dynamic programming: `dp[j][i]` is the minimum, over the last cut position $c$, of the larger of `dp[j-1][c]` and the sum of the numbers from $c$ to $i$, which costs $O(k n^2)$. Negative numbers: the monotone argument breaks, and the dynamic programming still works. The same shape appears in the smallest ship capacity that ships all parcels in a given number of days, and in eating speeds and bouquet problems, where the test is always a monotone yes/no question on the answer.
>
> **Classic mistakes.** Starting `lo` at 0 instead of the largest number, which lets the search visit caps that no real cutting can meet. Testing `pieces(mid) == k` instead of `<= k`, which rejects feasible caps that need fewer pieces. Writing `lo = mid`, which loops forever when `hi = lo + 1`. Writing `hi = mid - 1`, which skips the answer when `mid` is exactly feasible. Using `>=` in the cut rule, although a piece equal to the cap is legal. Letting the total overflow an `int`.

## Reading the answer off a yes/no test {#carry}

The chapter turned a "smallest largest" question into a decision question. The decision, whether a given cap allows $k$ pieces, was answered by a greedy pass, and it is monotone in the cap, so binary search finds the first cap that works. Writing the solution takes four decisions: the monotone question, the lowest and highest possible answer, the update rule `hi = mid` or `lo = mid + 1`, and the stopping rule `lo == hi`. The total cost is the number of probes times the cost of one test.

For practice, print the cuts as well as the answer, and solve the shipping-capacity version, where the pieces are days. A good extra exercise is to place $k$ balls in given positions so that the smallest distance between two balls is as large as possible. There the test flips to true, true, ..., false, false, so the search looks for the last true instead of the first.

<Quiz id="q4" />

<Quiz id="q5" />
