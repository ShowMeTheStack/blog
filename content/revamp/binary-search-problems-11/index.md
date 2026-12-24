---
title: "Binary Search, Round 2, 11: Kth Smallest in a Sorted Grid by Value Counting and Weighted Random Pick with Prefix Sums"
slug: "binary-search-problems-11"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two binary searches that run over something other than array positions: the value range of a sorted grid with a counting test, and a table of running totals to pick a random index in proportion to its weight."
tags: [data-structures, algorithms, interview-problems, binary-search, c]
series: "Data Structures and Algorithms"
series_order: 188
teaches: [lc378-kth-smallest-element-in-a-sorted-matrix, lc528-random-pick-with-weight]
mentions: [sorted-precondition]
prerequisites: [binary-search, binary-search-problems-10]
merged_from: []
---

Binary search needs a sorted yes/no test, and an array is only one way to supply it. [Lower and upper bound](/binary-search#lower-upper) search the positions of a sorted array, and [binary search on the answer](/binary-search#on-the-answer) searches a range of possible answers with a test that turns from false to true exactly once, as in the [previous chapter](/binary-search-problems-10). This chapter uses both ideas in new places. The first problem searches the range of values that a sorted grid can hold, and its test counts cells. The second problem searches a sorted array of running totals to choose a random index with given weights.

## K-th smallest in a sorted grid {#lc378}

Practise it on LeetCode: 378. Kth Smallest Element in a Sorted Matrix.

An $n$ by $n$ grid of integers is given. Every row increases from left to right and every column increases from top to bottom, and values may repeat. The grid as a whole is not sorted: reading the example below row by row gives 1, 3, 6, 2, 4, 8, 5, 8, 10, where the 2 follows the 6. The task is to return the $k$-th smallest of all the cells, where $k = 1$ asks for the smallest and $k = n^2$ for the largest, using little extra memory.

```text
1  3  6
2  4  8
5  8  10
```

The grid has 9 cells. Written in increasing order they are 1, 2, 3, 4, 5, 6, 8, 8, 10, so the 7th smallest is 8 and the 4th smallest is 4. Equal values count separately: the 7th and the 8th smallest are both 8.

### Brute force {#lc378-brute}

The direct method copies all the cells into one array, sorts it and reads position $k - 1$. For $n = 3$ this reads index 6 of the sorted copy when $k = 7$. It costs $O(n^2 \log n)$ time, because $n^2$ values are sorted, and $O(n^2)$ extra memory for the copy. For a grid with 300 rows that is 90000 copied cells. The method also ignores the one thing the problem promises, that rows and columns are already in order.

<details><summary>Brute force program</summary>

```c title="grid_kth_brute.c"
#include <stdio.h>
#include <stdlib.h>

static int cmp_int(const void *x, const void *y)
{
    int u = *(const int *)x, v = *(const int *)y;
    return (u > v) - (u < v);
}

/* copy all n * n cells into one array, sort it, take position k - 1 */
int grid_kth_brute(const int *g, int n, int k)
{
    int *all, i, r;
    all = malloc((size_t)(n * n) * sizeof *all);
    for (i = 0; i < n * n; i++)
        all[i] = g[i];
    qsort(all, (size_t)(n * n), sizeof all[0],
          cmp_int);
    r = all[k - 1];
    free(all);
    return r;
}

int main(void)
{
    int g[9] = {1, 3, 6,
                2, 4, 8,
                5, 8, 10};
    printf("7th smallest: %d\n", grid_kth_brute(g, 3, 7));
    printf("4th smallest: %d\n", grid_kth_brute(g, 3, 4));
    return 0;
}
```

```text output-of="grid_kth_brute.c"
7th smallest: 8
4th smallest: 4
```

</details>

### The key observation {#lc378-idea}

A cell index cannot be searched, because reading the grid row by row does not give a sorted sequence. The values can be searched instead. For a number $v$, let $\operatorname{count}(v)$ be the number of cells whose value is at most $v$. When $v$ grows, more cells qualify and none drop out, so $\operatorname{count}(v)$ never decreases. The $k$-th smallest value is the smallest $v$ with $\operatorname{count}(v) \ge k$. If $v$ is the $k$-th smallest value, at least $k$ cells are at most $v$. If $v$ is any smaller number, fewer than $k$ cells are at most $v$, because the $k$-th smallest cell is above it.

The test "is $\operatorname{count}(v) \ge k$?" is false for small $v$ and true from some point on, which is the shape of every binary search on the answer. The search range runs from the top-left cell, the smallest value, to the bottom-right cell, the largest. The smallest $v$ that passes the test is always a value that occurs in the grid. If it were not, $\operatorname{count}(v)$ would equal $\operatorname{count}(v - 1)$, so $v - 1$ would pass as well and $v$ would not be the smallest.

It remains to compute $\operatorname{count}(v)$ quickly. Start at the bottom-left cell. If that cell is at most $v$, everything above it in its column is smaller still, so the whole column down to this row counts, and the walk moves one column to the right. If the cell is larger than $v$, everything to its right in the same row is at least as large, so the row contributes nothing more and the walk moves one row up. Every step goes right or up, so the walk visits at most $2n - 1$ cells.

<Quiz id="q1" />

### The solution in C {#lc378-code}

The function `count_upto` in the full program below is the staircase walk. It keeps `i` as the current row, starting at the bottom, and `j` as the current column, starting at the left. A cell at most `v` adds `i + 1` to the count, the cells of rows 0 to `i` in that column, and `j` advances. A larger cell decreases `i`. The loop ends when the walk leaves the grid. The function `grid_kth` shown here is the binary search. The range `lo..hi` always contains the answer; `mid` is tested with the counting walk, and a count of at least `k` means the answer is `mid` or smaller, so `hi = mid`. A smaller count means `mid` is too small to be the answer, so `lo = mid + 1`. When the range holds one value, that value is the result.

```c id="lc378-core"
/* The k-th smallest value, 1 <= k <= n * n: the smallest value v
   with at least k cells <= v. */
int grid_kth(const int *g, int n, int k)
{
    int lo = g[0], hi = g[n * n - 1], mid;
    while (lo < hi) {
        mid = lo + (hi - lo) / 2;
        if (count_upto(g, n, mid) >= k)
            hi = mid;     /* enough */
        else
            lo = mid + 1; /* too few */
    }
    return lo;
}
```

<details><summary>Full program</summary>

```c title="grid_kth.c"
#include <stdio.h>

/* g is an n x n grid stored row by row: cell (i, j) is g[i * n + j].
   Every row and every column is sorted ascending. How many cells
   hold a value <= v? A staircase walk from the bottom left corner. */
static int count_upto(const int *g, int n,
        int v)
{
    int i = n - 1, j = 0, count = 0;
    while (i >= 0 && j < n) {
        if (g[i * n + j] <= v) {
            count += i + 1; /* rows 0..i */
            j++;
        } else
            i--;
    }
    return count;
}

/* The k-th smallest value, 1 <= k <= n * n: the smallest value v
   with at least k cells <= v. */
int grid_kth(const int *g, int n, int k)
{
    int lo = g[0], hi = g[n * n - 1], mid;
    while (lo < hi) {
        mid = lo + (hi - lo) / 2;
        if (count_upto(g, n, mid) >= k)
            hi = mid;     /* enough */
        else
            lo = mid + 1; /* too few */
    }
    return lo;
}

int main(void)
{
    int g[9] = {1, 3, 6,
                2, 4, 8,
                5, 8, 10};
    printf("7th smallest: %d\n", grid_kth(g, 3, 7));
    printf("4th smallest: %d\n", grid_kth(g, 3, 4));
    return 0;
}
```

</details>

```text id="lc378-out" output-of="grid_kth.c"
7th smallest: 8
4th smallest: 4
```

<SeeLink src="verify/see/grid_kth.c" output="lc378-out" label="Step through this in See" />

### Trace on our example {#lc378-trace}

The program prints 8 for $k = 7$ and 4 for $k = 4$, which agree with the sorted list above. Here is the search for $k = 7$. The range starts at `lo = 1`, `hi = 10`, the top-left and bottom-right values, and the first midpoint is 5.

The walk for 5 begins at the bottom-left cell, which holds 5. It is at most 5, so it takes its column of 3 cells. The walk moves right to the cell with 8, which is larger, so it moves up to the cell with 4. That cell takes 2 cells and the walk moves right to 8, which is larger, so it moves up to 6, which is larger again. The count is $3 + 2 = 5$, and 5 is less than 7, so the answer is above 5 and `lo` becomes 6. The remaining rounds follow the same pattern.

| Round | lo | hi | mid | cells at most mid | Decision |
|---|---|---|---|---|---|
| 1 | 1 | 10 | 5 | 5 | 5 < 7, so lo = 6 |
| 2 | 6 | 10 | 8 | 8 | 8 >= 7, so hi = 8 |
| 3 | 6 | 8 | 7 | 6 | 6 < 7, so lo = 8 |

Now `lo` and `hi` are both 8, and the function returns 8. The last round shows how copies are handled. Seven is not in the grid, and only 6 cells are at most 7, but 8 cells are at most 8, so the 7th and the 8th smallest values are both 8. No special code is needed for repeated values. The search for $k = 4$ ends at 4 after three rounds in the same way.

<Quiz id="q2" />

<details><summary>Trace of the run</summary>

```text id="lc378-trace" output-of="grid_kth_trace.c"
start: lo=1 hi=10 (top left, bottom right)
round 1: lo=1 hi=10 mid=5
    count <= 5: (2,0)=5 take 3; (2,1)=8 up; (1,1)=4 take 2; (1,2)=8 up; (0,2)=6 up; count=5
    5 < 7 -> too few, lo = 6
round 2: lo=6 hi=10 mid=8
    count <= 8: (2,0)=5 take 3; (2,1)=8 take 3; (2,2)=10 up; (1,2)=8 take 2; count=8
    8 >= 7 -> enough, hi = 8
round 3: lo=6 hi=8 mid=7
    count <= 7: (2,0)=5 take 3; (2,1)=8 up; (1,1)=4 take 2; (1,2)=8 up; (0,2)=6 take 1; count=6
    6 < 7 -> too few, lo = 8
end: lo=8 hi=8, return 8
7th smallest: 8
start: lo=1 hi=10 (top left, bottom right)
round 1: lo=1 hi=10 mid=5
    count <= 5: (2,0)=5 take 3; (2,1)=8 up; (1,1)=4 take 2; (1,2)=8 up; (0,2)=6 up; count=5
    5 >= 4 -> enough, hi = 5
round 2: lo=1 hi=5 mid=3
    count <= 3: (2,0)=5 up; (1,0)=2 take 2; (1,1)=4 up; (0,1)=3 take 1; (0,2)=6 up; count=3
    3 < 4 -> too few, lo = 4
round 3: lo=4 hi=5 mid=4
    count <= 4: (2,0)=5 up; (1,0)=2 take 2; (1,1)=4 take 2; (1,2)=8 up; (0,2)=6 up; count=4
    4 >= 4 -> enough, hi = 4
end: lo=4 hi=4, return 4
4th smallest: 4
```

</details>

### Cost and edge cases {#lc378-cost}

**Time.** The range of candidate values has 10 members at the start and shrinks to 5, then 3, then 1, so this example needs 3 rounds. For values that fit in an `int`, the difference between the largest and smallest value is below $2^{31}$, so there are at most 31 rounds. Each round runs one staircase walk of at most $2n - 1$ cell reads. For $n = 300$ a walk reads at most 599 cells and the whole search at most $599 \times 31 = 18569$ cell reads, while the sorting method copies 90000 cells and then sorts them. In general the time is $O(n \log(\max - \min))$.

**Space.** The search keeps a few integers, so the extra space is $O(1)$. The sorting method needs $O(n^2)$.

**Edge cases.**
- With $k = 1$ the search converges to the top-left value, and with $k = 9$ in the example it converges to the bottom-right value 10.
- A one-cell grid, or a grid where all cells are equal, has `lo == hi` at the start, so the loop body never runs and the single value is returned.
- Negative values need no special handling. The range may include both signs, and `hi - lo` is never negative, so the division in `mid = lo + (hi - lo) / 2` truncates correctly.
- With values from minus one billion to one billion, the difference is two billion, which still fits in a 32-bit `int`. If the values could span the whole `int` range, `hi - lo` would overflow and the search would need a wider type.

<Quiz id="q3" />

> [!NOTE] Interview corner
> **What to say aloud.** "I search the value, not the cell index, because the flattened grid is not sorted. The test is the number of cells at most $v$, which never decreases as $v$ grows. I count in $O(n)$ with a walk from the bottom-left corner, taking a column when the cell is small enough and moving up otherwise. The answer is the smallest $v$ with a count of at least $k$. The time is $O(n \log(\max - \min))$ and the extra space is $O(1)$."
>
> **Usual follow-ups.** A [min-heap](/heaps-priority-queues-and-heapsort) holding the first cell of each row gives the answer by removing the smallest cell $k$ times and inserting its right neighbour, in $O(k \log n)$ time and $O(n)$ space. The $k$-th largest is the $(n^2 - k + 1)$-th smallest. A rectangular grid works with the same walk, where a column of height $i + 1$ is taken. If only the rows are sorted, count each row with a binary search instead, which costs $O(n \log n)$ per test. Be ready to explain why the result is always a value from the grid and why the walk visits at most $2n - 1$ cells.
>
> **Classic mistakes.** Binary searching the cell indices. Counting cells less than $v$ instead of at most $v$, which returns a value that is too large when copies exist. Starting the walk at the top-left cell, where neither direction is decided by one comparison. Returning `mid` instead of `lo`. Treating $k$ as 0-based. Computing the midpoint as `(lo + hi) / 2` when the values are large.

## Weighted random pick {#lc528}

Practise it on LeetCode: 528. Random Pick with Weight.

A shop wants a function that returns a random index, where index $i$ is returned with probability $w_i$ divided by the sum of all weights. The weights are whole numbers, none is negative, and at least one is positive. The picker is built once and then called thousands of times, so each call must be fast.

Our example has weights 1, 3, 2, 4, with a total of 10. Picture 10 numbered tickets, 0 to 9. Index 0 owns ticket 0, index 1 owns tickets 1, 2 and 3, index 2 owns tickets 4 and 5, and index 3 owns tickets 6 to 9. Drawing a ticket uniformly at random and handing it to its owner returns index 3 with probability 4 in 10. The running totals of the weights are 1, 4, 6, 10, and index $i$ owns the tickets from the previous total up to just below its own. Ticket 5 belongs to index 2 and ticket 0 to index 0.

### Brute force {#lc528-brute}

The direct method keeps the weights and finds the owner of a ticket by subtracting weights one at a time until the ticket is smaller than the weight in hand. The build step is trivial, but every pick walks over up to $n$ weights. With ten thousand items and ten thousand picks that is about one hundred million subtraction steps.

<details><summary>Brute force program</summary>

```c title="weighted_pick_brute.c"
#include <stdio.h>
#include <stdlib.h>

#define MAXW_B 100

/* the same tickets, but the owner is found by a linear scan of the
   weights: subtract each weight until the ticket is used up */
struct picker_b {
    int n;
    int w[MAXW_B];
    int total;
};

void picker_init_brute(struct picker_b *p, const int w[], int n)
{
    int i;
    p->n = n;
    p->total = 0;
    for (i = 0; i < n; i++) {
        p->w[i] = w[i];
        p->total += w[i];
    }
}

/* O(n) per ticket */
int pick_ticket_brute(const struct picker_b *p,
        int r)
{
    int i = 0;
    while (r >= p->w[i]) {
        r -= p->w[i];
        i++;
    }
    return i;
}

int pick_brute(const struct picker_b *p)
{
    return pick_ticket_brute(p, rand() % p->total);
}

int main(void)
{
    int w[4] = {1, 3, 2, 4}, i, count[4] = {0, 0, 0, 0};
    struct picker_b p;
    picker_init_brute(&p, w, 4);
    printf("ticket 5 -> index %d\n", pick_ticket_brute(&p, 5));
    printf("ticket 0 -> index %d\n", pick_ticket_brute(&p, 0));
    srand(7);
    for (i = 0; i < 10000; i++)
        count[pick_brute(&p)]++;
    for (i = 0; i < 4; i++)
        printf("index %d: weight %d, picked %d times\n", i, w[i], count[i]);
    return 0;
}
```

```text output-of="weighted_pick_brute.c"
ticket 5 -> index 2
ticket 0 -> index 0
index 0: weight 1, picked 1015 times
index 1: weight 3, picked 3009 times
index 2: weight 2, picked 2060 times
index 3: weight 4, picked 3916 times
```

</details>

### The key observation {#lc528-idea}

Index $i$ owns the tickets from the running total before it up to one below its own running total. So the owner of ticket $r$ is the first index whose running total is larger than $r$. The weights are never negative, so the running totals never decrease, and the test "is the running total larger than $r$?" is false for a while and then true. That is the upper bound from [lower and upper bound](/binary-search#lower-upper), applied to the array of running totals. The totals are built once in $O(n)$ time, and each pick then costs a binary search.

Two details decide whether the search is right. The comparison is strict. Ticket $r$ equal to a running total is the first ticket of the next index, so a running total equal to $r$ must not stop the search, and an item with weight 0 has equal neighbouring totals and therefore never owns a ticket. The upper end of the range is $n - 1$ and not $n$: the last running total is the whole sum, and a ticket is always below the sum, so the last index always passes the test and nothing outside the array is read.

<Quiz id="q4" />

### The solution in C {#lc528-code}

The full program defines a `struct picker` that holds the number of items and the array `prefix` of running totals. The function `picker_init` fills it in one pass, adding each weight to a running sum. The function `pick_ticket` is the binary search just described, returning the owner of a ticket. The function `pick` shown here draws a ticket with `rand() % total`, where `total` is the last running total, and hands it to `pick_ticket`. The array is fixed at 100 entries to keep the structure simple; real code would allocate `n` integers.

```c id="lc528-core"
/* one random pick: O(log n) */
int pick(const struct picker *p)
{
    int total = p->prefix[p->n - 1];
    return pick_ticket(p, rand() % total);
}
```

<details><summary>Full program</summary>

```c title="weighted_pick.c"
#include <stdio.h>
#include <stdlib.h>

#define MAXW 100

/* Index i owns the tickets prefix[i-1] .. prefix[i]-1, where
   prefix[i] = w[0] + ... + w[i]. Draw a ticket, find its owner. */
struct picker {
    int n;
    int prefix[MAXW];
};

/* build the running totals once: O(n) */
void picker_init(struct picker *p,
        const int w[], int n)
{
    int i, sum = 0;
    p->n = n;
    for (i = 0; i < n; i++) {
        sum += w[i];
        p->prefix[i] = sum;
    }
}

/* The owner of ticket r (0 <= r < total): the first index i
   with prefix[i] > r. The last prefix is the total, so it
   always exists: hi starts at n - 1. */
int pick_ticket(const struct picker *p,
        int r)
{
    int lo = 0, hi = p->n - 1, mid;
    while (lo < hi) {
        mid = lo + (hi - lo) / 2;
        if (p->prefix[mid] > r)
            hi = mid;
        else
            lo = mid + 1;
    }
    return lo;
}

/* one random pick: O(log n) */
int pick(const struct picker *p)
{
    int total = p->prefix[p->n - 1];
    return pick_ticket(p, rand() % total);
}

int main(void)
{
    int w[4] = {1, 3, 2, 4}, i, count[4] = {0, 0, 0, 0};
    struct picker p;
    picker_init(&p, w, 4);
    printf("ticket 5 -> index %d\n", pick_ticket(&p, 5));
    printf("ticket 0 -> index %d\n", pick_ticket(&p, 0));
    srand(7);
    for (i = 0; i < 10000; i++)
        count[pick(&p)]++;
    for (i = 0; i < 4; i++)
        printf("index %d: weight %d, picked %d times\n", i, w[i], count[i]);
    return 0;
}
```

</details>

```text id="lc528-out" output-of="weighted_pick.c"
ticket 5 -> index 2
ticket 0 -> index 0
index 0: weight 1, picked 1015 times
index 1: weight 3, picked 3009 times
index 2: weight 2, picked 2060 times
index 3: weight 4, picked 3916 times
```

<SeeLink src="verify/see/weighted_pick.c" output="lc528-out" label="Step through this in See" />

### Trace on our example {#lc528-trace}

The program first asks for the owners of tickets 5 and 0, and then draws 10000 random picks with the generator seeded by `srand(7)` and counts how often each index comes out. The two owners are index 2 and index 0, as worked out above. With weights 1, 3, 2, 4 and 10000 picks, the expected counts are 1000, 3000, 2000 and 4000, and the program reports 1015, 3009, 2060 and 3916, which follow the weights closely. In See, which has its own random number generator, the two ticket lines are the same and the four counts differ a little from these.

Now the search for ticket 5 in the running totals 1, 4, 6, 10. At the start `lo = 0` and `hi = 3`, so `mid = 1`. The total there is 4, which is at most 5, so the owner lies further right and `lo` becomes 2. Next `mid = 2`, the total is 6, which is larger than 5, so `hi` becomes 2. The range holds one index and the result is 2.

For ticket 0 the first midpoint is 1, whose total 4 is larger than 0, so `hi` becomes 1. The midpoint is then 0 with total 1, larger than 0, so `hi` becomes 0 and the result is 0. For ticket 9, the last ticket, both midpoints have totals at most 9, so `lo` moves to 2 and then to 3, and the result is index 3.

<details><summary>Trace of the run</summary>

```text id="lc528-trace" output-of="weighted_pick_trace.c"
prefix: 1 4 6 10 (total 10, tickets 0..9)
ticket 5: start lo=0 hi=3
  round 1: lo=0 hi=3 mid=1 prefix[mid]=4 <= 5 -> lo = 2
  round 2: lo=2 hi=3 mid=2 prefix[mid]=6 > 5 -> hi = 2
  end: lo=2 hi=2, return 2
ticket 5 -> index 2
ticket 0: start lo=0 hi=3
  round 1: lo=0 hi=3 mid=1 prefix[mid]=4 > 0 -> hi = 1
  round 2: lo=0 hi=1 mid=0 prefix[mid]=1 > 0 -> hi = 0
  end: lo=0 hi=0, return 0
ticket 0 -> index 0
ticket 9: start lo=0 hi=3
  round 1: lo=0 hi=3 mid=1 prefix[mid]=4 <= 9 -> lo = 2
  round 2: lo=2 hi=3 mid=2 prefix[mid]=6 <= 9 -> lo = 3
  end: lo=3 hi=3, return 3
ticket 9 -> index 3
```

</details>

### Cost and edge cases {#lc528-cost}

**Time.** Building the running totals is one pass, $O(n)$. A pick searches $n$ candidate indices and each round keeps at most half of them rounded up, so it takes at most $\lceil \log_2 n \rceil$ rounds: 2 rounds for our 4 items, and 14 for ten thousand items. Ten thousand picks then cost about 140000 steps in place of one hundred million. The extra space is $O(n)$ for the running totals.

**Edge cases.**
- A single item has `lo == hi` at the start, so every pick returns index 0 without a round.
- A weight of 0 is never picked. With weights 0, 5, 0 the running totals are 0, 5, 5, and each of the tickets 0 to 4 goes to index 1.
- With equal weights 2, 2, 2, 2 the totals are 2, 4, 6, 8 and ticket 4 belongs to index 2.
- The sum of the weights must fit in the integer type. Ten thousand weights of at most one hundred thousand add up to at most a billion, which fits.
- The tickets 1 and 3 in our example are the first and last tickets of index 1. They are the cases that expose a wrong comparison.

<Quiz id="q5" />

> [!NOTE] Interview corner
> **What to say aloud.** "Running totals turn the weights into ranges of tickets. I draw a random ticket below the total and find its owner as the first running total that is larger than the ticket, with a binary search. Building costs $O(n)$, a pick costs $O(\log n)$, and the memory is $O(n)$. The comparison is strict so that zero weights are never chosen and the first ticket of each range goes to the right owner, and the search range ends at $n - 1$ because the total is always larger than the ticket."
>
> **Usual follow-ups.** If weights change after the build, a [Fenwick tree](/segment-trees-and-fenwick-trees) updates a weight and finds the owner of a ticket in $O(\log n)$ each. Fractional weights use running totals in `double` and a ticket drawn as a random fraction of the total, with the same search. The expression `rand() % total` is slightly uneven unless `total` divides the number of values `rand` can return; the fix is to reject tickets above the largest multiple of `total`. Picking without repeats needs the totals rebuilt or a different structure.
>
> **Classic mistakes.** Using `>=` in the test, which gives the first ticket of every range to the previous index. Starting `hi` at $n$ and reading `prefix[n]`, which is outside the array. Rebuilding the running totals on every pick, which makes each pick $O(n)$ again. Returning the ticket instead of the index. Choosing with `rand() % n`, which ignores the weights.

## Two tests for binary search {#shared}

Both problems ran a binary search whose test came from the structure of the problem. The grid problem asks how many cells are at most $v$, and the answer is the smallest $v$ that reaches $k$. The picker problem asks whether a running total exceeds a ticket, and the answer is the first index that does. The grid search costs $O(n)$ per round, and each round of the picker costs $O(1)$.

For practice, change the grid solution to return the $k$-th largest value, and write a second picker that returns an index with probability proportional to the square of its weight. In each case, decide first which monotone test replaces the one used here.
