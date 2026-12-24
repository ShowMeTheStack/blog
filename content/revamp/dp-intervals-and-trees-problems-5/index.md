---
title: "DP Intervals and Trees, Round 2, 5: Removing Boxes for Points"
slug: "dp-intervals-and-trees-problems-5"
date: "2026-12-24"
updated: "2026-12-24"
description: "Finds the most points from taking away blocks of equal-coloured boxes when a block of k boxes scores k times k. The chapter shows why the interval table needs a third number, the count of equal boxes waiting on the left, and derives the cost."
tags: [data-structures, algorithms, interview-problems, dp-intervals-and-trees, c]
series: "Data Structures and Algorithms"
series_order: 345
teaches: [lc546-remove-boxes]
mentions: [zero-one-knapsack, unbounded-knapsack, longest-common-subsequence, edit-distance]
prerequisites: [dynamic-programming-patterns, dp-intervals-and-trees-problems-4]
merged_from: []
---

Interval tables such as the one for [matrix-chain multiplication](/dynamic-programming-patterns#matrix-chain) describe a stretch of the input by its two ends, `l` and `r`, and combine the answers for two smaller stretches. The neighbouring chapters on [bursting bulbs](/dp-intervals-and-trees-problems-3) and [printing strange strings](/dp-intervals-and-trees-problems-4) used that idea, with one extra fact about the split point deciding the cost. This chapter has one hard problem in which the two ends are not enough, because the best score for a stretch also depends on what is waiting to its left. The cure is to put that fact into the state as a third number.

## Most points when removing coloured boxes {#lc546}

Practise it on LeetCode: 546. Remove Boxes.

A row of boxes is given, each with a colour number. In one move you choose a block of k boxes that touch each other and all have the same colour, take them away and earn k times k points. The boxes on both sides then close the gap, so boxes that were apart may now touch. You keep moving until no box is left, and the question is the largest total score.

Our row is `1 2 1 3 1 2`, six boxes. The squares make waiting worthwhile: taking three equal boxes in one move earns 9 points, while taking them in three separate moves earns 3. At the start no two equal boxes touch, so the first move can only take a single box. Taking every box alone would give 6 points in total. The best plan earns 12:

1. Take the single 2 at the second position for 1 point. The row becomes `1 1 3 1 2`.
2. Take the 3 for 1 point. The row becomes `1 1 1 2`.
3. Take the three 1s as one block for 9 points. The row becomes `2`.
4. Take the last 2 for 1 point.

The total is 1 + 1 + 9 + 1 = 12. The skill lies in the order: some boxes must be cleared out of the way so that the three 1s meet. The usual limit is at most 100 boxes with small positive colour numbers, and the empty row is allowed.

### Brute force {#lc546-brute}

The direct search tries every move: for every start position and every block length that stays inside one colour, remove the block, add the square of its length and continue on what is left. The best total over all choices is the answer. The program below does this and prints 12 on our row.

A greedy rule such as "always take the largest block available" fails because the largest block available at the start is a single box, and the first choice decides which boxes can ever meet. The exhaustive search needs 2256 calls for our six boxes. With boxes that all have different colours, every call can take any one box, so the call count grows like the number of orders: 109601 calls for 8 boxes and 9864101 calls for 10 boxes. A hundred boxes is out of reach. Much of the work is repeated, because taking box A and then box B leaves the same row as taking B and then A.

<details><summary>Brute force program</summary>

```c title="remove_boxes_brute.c"
#include <stdio.h>
#include <string.h>

/* Tries every move: remove any block of k >= 1 equal boxes that touch,
   score k * k, and go on with what is left. Exponential: n <= 10 only. */
static int try_all(const int b[], int n)
{
    int c[16], best = 0, i, k, m, t;
    if (n == 0)
        return 0;
    for (i = 0; i < n; i++) {
        for (k = 1; i + k <= n; k++) {
            if (b[i + k - 1] != b[i])
                break;
            memcpy(c, b, sizeof(int) * (size_t)i);
            m = i;
            memcpy(c + m, b + i + k, sizeof(int) * (size_t)(n - i - k));
            m += n - i - k;
            t = k * k + try_all(c, m);
            if (t > best)
                best = t;
        }
    }
    return best;
}

int remove_boxes_brute(const int c[], int n)
{
    return try_all(c, n);
}

int main(void)
{
    int c[] = {1, 2, 1, 3, 1, 2};
    printf("brute force = %d\n", remove_boxes_brute(c, 6));
    return 0;
}
```

```text output-of="remove_boxes_brute.c"
brute force = 12
```

</details>

### The key observation {#lc546-idea}

An interval table `dp[l][r]` over the boxes `l..r` is not enough here, and it is worth saying why. Suppose some boxes of the same colour as box `l` sit to the left of `l` and are still waiting. Whatever is done inside `l..r`, the block that finally removes box `l` can include those waiting boxes and so be larger. The best score for `l..r` therefore depends on how many such boxes there are.

So the state gets a third number. Let `go(l, r, k)` be the best score for the boxes `l..r` when `k` extra boxes of colour `a[l]` are glued to the left of `l`. Those `k` boxes are already out of the picture in our imagination, and we only remember how many there are, because they will leave together with box `l`. The answer is `go(0, n - 1, 0)`.

For a stretch there are two kinds of choices for the block that contains box `l`.

- **Option A: take box `l` now.** It leaves together with its `k` friends as one block of `k + 1` boxes, scoring `(k + 1) * (k + 1)`. The rest, `l+1..r`, is a fresh problem with `k = 0`, since the next box has no friends waiting.
- **Option B: join a later box.** Pick a box `m` with `l < m <= r` and the same colour as box `l`. First clear everything strictly between them, which is the independent problem `go(l + 1, m - 1, 0)`. Now box `l` touches box `m`, and the friends of `l` become friends of `m`, so the rest is `go(m, r, k + 1)`.

The answer for the state is the best of option A and every option B. Why this covers an optimal plan: in an optimal plan the block that removes box `l` is some set of equal boxes. Either box `l` is the last box of that set within `l..r`, which is option A, or the next box of the set is some `m`, and then everything between `l` and `m` was removed before they joined. That middle part cannot be affected by anything outside it, so it is the independent problem with no friends.

The third number matters for the memo. In our run the same stretch of the last two boxes has three different answers: 2 with no friends, 5 with one friend and 10 with two friends. A memo keyed only by `l` and `r` would mix them up. The number of states is at most $n \cdot n \cdot n$, because `l`, `r` and `k` each take fewer than $n$ values, which is 1000000 for $n = 100$.

<Quiz id="q1" />

### The solution in C {#lc546-code}

The function `go` follows the two options directly. A table `memo[l][r][k]` is filled with -1 before the first call, since 0 is a legal score for an empty stretch and cannot mean "not computed". The memo is a global array sized for the largest allowed input, and the colours are read through a global pointer so that `go` needs only three arguments.

```c id="lc546-core"
/* Best score for boxes l..r when k more boxes of
   colour a[l] are glued on the left of l. */
static int go(int l, int r, int k)
{
    int best, m, t;
    if (l > r)
        return 0;
    if (memo[l][r][k] >= 0)
        return memo[l][r][k];
    best = (k + 1) * (k + 1) + go(l + 1, r, 0);
    for (m = l + 1; m <= r; m++) {
        if (a[m] == a[l]) {
            t = go(l + 1, m - 1, 0)
                + go(m, r, k + 1);
            if (t > best)
                best = t;
        }
    }
    memo[l][r][k] = best;
    return best;
}
```

The first line of the function returns 0 for an empty stretch, the next two lines are the memo lookup, the line that sets `best` is option A, and the loop is option B: it considers only boxes `m` with the same colour as `l`, adds the cleared middle `go(l + 1, m - 1, 0)` and the continuation `go(m, r, k + 1)`, and keeps the larger total. The last statement stores the result before returning it. The helper `reset` that fills the memo with -1 and the wrapper `remove_boxes`, which sets the colour pointer, calls `reset` and then `go(0, n - 1, 0)`, are in the Full program box.

<details><summary>Full program</summary>

```c title="remove_boxes.c"
#include <stdio.h>

#define MAXN 100

static const int *a;
static int memo[MAXN][MAXN][MAXN];

/* Best score for boxes l..r when k more boxes of
   colour a[l] are glued on the left of l. */
static int go(int l, int r, int k)
{
    int best, m, t;
    if (l > r)
        return 0;
    if (memo[l][r][k] >= 0)
        return memo[l][r][k];
    best = (k + 1) * (k + 1) + go(l + 1, r, 0);
    for (m = l + 1; m <= r; m++) {
        if (a[m] == a[l]) {
            t = go(l + 1, m - 1, 0)
                + go(m, r, k + 1);
            if (t > best)
                best = t;
        }
    }
    memo[l][r][k] = best;
    return best;
}

static void reset(int n)
{
    int i, j, k;
    for (i = 0; i < n; i++)
        for (j = 0; j < n; j++)
            for (k = 0; k < n; k++)
                memo[i][j][k] = -1;
}

/* c[0..n-1] are the colours, 0 <= n <= MAXN. */
int remove_boxes(const int c[], int n)
{
    a = c;
    reset(n);
    return go(0, n - 1, 0);
}

int main(void)
{
    int c[] = {1, 2, 1, 3, 1, 2};
    printf("most points = %d\n", remove_boxes(c, 6));
    return 0;
}
```

</details>

```text id="lc546-out" output-of="remove_boxes.c"
most points = 12
```

<SeeLink src="verify/see/remove_boxes.c" output="lc546-out" label="Step through this in See" />

### Trace on our example {#lc546-trace}

The trace below prints every call, every option tried and every memo hit. The whole run makes 31 calls, 7 of which are memo hits, against 2256 calls for the exhaustive search. The calls form a tree, and the useful part is the top level, `go(0, 5, 0)`, where the three kinds of choices appear.

**Option A at the top.** Take the first box alone for 1 point and solve the rest `2 1 3 1 2`, which scores 9, so option A gives 10. The 9 comes from a call that itself has two options, the better one clearing the middle `1 3` so that the two 2s meet.

**Option B with the box at position 2.** Box 2 has colour 1, the same as box 0. The middle is the single 2 at position 1, which scores 1. The continuation is `go(2, 5, 1)`, the boxes `1 3 1 2` with one friend glued on the left, and its value is 11, so the total is 1 + 11 = 12. This is the winning plan from the problem statement: clear the 2 out of the way, and box 0 joins box 2.

**Inside the continuation.** For `go(2, 5, 1)` option A takes box 2 with its friend as a block of 2 boxes for 4 points, plus 3 for the rest, giving 7. Option B joins box 4, which also has colour 1. The middle is the single 3 for 1 point, and the continuation `go(4, 5, 2)` has two friends glued on the left. Option A there takes box 4 with its two friends as a block of 3 boxes for 9 points, plus 1 for the last box, giving 10. So option B at `go(2, 5, 1)` gives 1 + 10 = 11 and wins over 7. The 9 points of the three 1s as one block appear exactly here.

**The last option at the top.** Box 4 also has colour 1. Clearing the middle `2 1 3` scores 3, the continuation `go(4, 5, 1)` is a memo hit worth 5, and the total is 8. The best stays 12 and is stored.

The memo hits come from the same small stretches being asked for again, such as the single box 3 and the single box 5 with no friends, each worth 1. The call `go(4, 5, 1)` was first computed inside the call for `go(2, 5, 0)` and is looked up again at the top, which is the sharing that the exhaustive search lacks.

<details><summary>Trace of the run</summary>

```text id="lc546-trace" output-of="remove_boxes_trace.c"
call go(l=0, r=5, k=0)
  call go(l=1, r=5, k=0)
    call go(l=2, r=5, k=0)
      call go(l=3, r=5, k=0)
        call go(l=4, r=5, k=0)
          call go(l=5, r=5, k=0)
            call go(l=6, r=5, k=0)
              empty range, returns 0
            option remove: (0+1)*(0+1) + 0 = 1, best = 1
            store memo[5][5][0] = 1
          option remove: (0+1)*(0+1) + 1 = 2, best = 2
          store memo[4][5][0] = 2
        option remove: (0+1)*(0+1) + 2 = 3, best = 3
        store memo[3][5][0] = 3
      option remove: (0+1)*(0+1) + 3 = 4, best = 4
      call go(l=3, r=3, k=0)
        call go(l=4, r=3, k=0)
          empty range, returns 0
        option remove: (0+1)*(0+1) + 0 = 1, best = 1
        store memo[3][3][0] = 1
      call go(l=4, r=5, k=1)
        call go(l=5, r=5, k=0)
          memo hit, returns 1
        option remove: (1+1)*(1+1) + 1 = 5, best = 5
        store memo[4][5][1] = 5
      option join with m=4: 1 + 5 = 6, best = 6
      store memo[2][5][0] = 6
    option remove: (0+1)*(0+1) + 6 = 7, best = 7
    call go(l=2, r=4, k=0)
      call go(l=3, r=4, k=0)
        call go(l=4, r=4, k=0)
          call go(l=5, r=4, k=0)
            empty range, returns 0
          option remove: (0+1)*(0+1) + 0 = 1, best = 1
          store memo[4][4][0] = 1
        option remove: (0+1)*(0+1) + 1 = 2, best = 2
        store memo[3][4][0] = 2
      option remove: (0+1)*(0+1) + 2 = 3, best = 3
      call go(l=3, r=3, k=0)
        memo hit, returns 1
      call go(l=4, r=4, k=1)
        call go(l=5, r=4, k=0)
          empty range, returns 0
        option remove: (1+1)*(1+1) + 0 = 4, best = 4
        store memo[4][4][1] = 4
      option join with m=4: 1 + 4 = 5, best = 5
      store memo[2][4][0] = 5
    call go(l=5, r=5, k=1)
      call go(l=6, r=5, k=0)
        empty range, returns 0
      option remove: (1+1)*(1+1) + 0 = 4, best = 4
      store memo[5][5][1] = 4
    option join with m=5: 5 + 4 = 9, best = 9
    store memo[1][5][0] = 9
  option remove: (0+1)*(0+1) + 9 = 10, best = 10
  call go(l=1, r=1, k=0)
    call go(l=2, r=1, k=0)
      empty range, returns 0
    option remove: (0+1)*(0+1) + 0 = 1, best = 1
    store memo[1][1][0] = 1
  call go(l=2, r=5, k=1)
    call go(l=3, r=5, k=0)
      memo hit, returns 3
    option remove: (1+1)*(1+1) + 3 = 7, best = 7
    call go(l=3, r=3, k=0)
      memo hit, returns 1
    call go(l=4, r=5, k=2)
      call go(l=5, r=5, k=0)
        memo hit, returns 1
      option remove: (2+1)*(2+1) + 1 = 10, best = 10
      store memo[4][5][2] = 10
    option join with m=4: 1 + 10 = 11, best = 11
    store memo[2][5][1] = 11
  option join with m=2: 1 + 11 = 12, best = 12
  call go(l=1, r=3, k=0)
    call go(l=2, r=3, k=0)
      call go(l=3, r=3, k=0)
        memo hit, returns 1
      option remove: (0+1)*(0+1) + 1 = 2, best = 2
      store memo[2][3][0] = 2
    option remove: (0+1)*(0+1) + 2 = 3, best = 3
    store memo[1][3][0] = 3
  call go(l=4, r=5, k=1)
    memo hit, returns 5
  option join with m=4: 3 + 5 = 8, best = 12
  store memo[0][5][0] = 12
answer = 12
calls = 31, memo hits = 7
```

</details>

<Quiz id="q2" />

### Cost and edge cases {#lc546-cost}

**Time.** A state is a triple `(l, r, k)`. There are at most $n^3$ of them, which is 1000000 for $n = 100$. Each state does the option A step and then loops over at most $n$ values of `m`, so the work per state is at most $n$ steps. The total is $O(n^4)$, at most 100000000 simple steps for 100 boxes. The bound is generous, because `k` cannot exceed the number of boxes to the left of `l`, and only boxes with the colour of `l` start option B, so real inputs take far less time. Compare 31 calls with 2256 on our row.

**Space.** The memo has $n^3$ integers, which is 1000000 of them, about 4 megabytes for 4-byte ints. The recursion is at most about $n$ calls deep.

**Overflow.** The score never exceeds the square of the number of boxes, which is 10000 for 100 boxes all of one colour, so `int` is enough. Even for 10000 boxes the bound would be 100000000.

**Edge cases.**
- An empty row gives 0, because `go` returns 0 when `l > r`.
- One box scores 1: the row `7` gives 1.
- All equal: `4 4 4 4` gives 16, one block of 4 boxes, and 100 equal boxes give 10000.
- All different: `1 2 3 4` gives 4, since only single boxes can be taken.
- Waiting pays: `1 2 1` gives 5, from taking the 2 first and then the two 1s as one block, 1 + 4.
- A middle that must go first: `5 5 9 9 5 5` gives 20, from taking the two 9s for 4 points and then the four 5s for 16.
- Equal boxes apart: `1 2 2 1 2` gives 11, by taking the 1 at position 3 alone for 1 point, then the three 2s as one block for 9 points, then the first 1 for 1 point. 


<Quiz id="q3" />

> [!NOTE] Interview corner
> **Say aloud.** Taking big blocks greedily is wrong, since the order decides which boxes can meet, so I will use DP with memoisation. A table over `l` and `r` is not enough, because boxes of the same colour waiting on the left can enlarge the block that removes `l`. So the state is `go(l, r, k)`, with `k` equal boxes glued on the left. Either take box `l` with its friends now, or clear the middle up to a later box `m` of the same colour and carry `k + 1`. There are at most $n^3$ states with $n$ work each, so $O(n^4)$ time and $O(n^3)$ space.
>
> **Follow-ups.** Why `k` is bounded: it counts boxes to the left of `l`. Write it bottom-up with loops over the stretch length, then `l`, then `k`, then `m`. Ask what changes if a block scored `k` instead of `k * k`: every plan then scores the number of boxes, so the order is irrelevant. Print the order of removals by storing the choice made in each state. Ask whether a dimension can be dropped: the third number changes the answer, so it stays.
>
> **Classic mistakes.** Leaving out the third dimension, which gives wrong totals such as 11 on our row. Passing `k` instead of `k + 1` into the continuation, or forgetting to reset `k` to 0 after taking box `l`. Skipping the memo and meeting the factorial blow-up. Initialising the memo to 0 when 0 is a legal value. Indexing the memo out of bounds when `k` can reach the number of boxes.



## Counting the friends on the left {#wrap}

The box problem looks like an interval table, and it needs one more number because equal boxes on the left decide how large the next block can be. The state `go(l, r, k)` records those friends, option A takes box `l` with them, and option B clears the middle up to a later equal box and carries one more friend. With 1000000 states at most for 100 boxes and a loop of at most 100 steps each, the cost is a polynomial in $n$, and our row needs 31 calls instead of 2256. The same step recurs whenever the value of a piece depends on what has been set aside next to it: add that fact to the state.

<Quiz id="q4" />
