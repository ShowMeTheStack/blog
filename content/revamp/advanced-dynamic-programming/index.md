---
title: "Advanced Dynamic Programming: Bitmask DP, Digit DP and DP on Trees"
slug: "advanced-dynamic-programming"
date: "2026-12-24"
updated: "2026-12-24"
description: "Some dynamic programs need a state that is not a position in an array: a set of used items, a digit position with a flag that says whether the number is still capped, or a tree whose root keeps moving. This chapter builds DP over subsets and submasks, the travelling salesman table and its cost, digit DP with the tight flag, and tree DP with rerooting, each checked against a brute force."
tags: [data-structures, algorithms, dynamic-programming, bitmask-dp, digit-dp, tree-dp, rerooting, c]
series: "Data Structures and Algorithms"
series_order: 173
teaches: [subset-state-dp, assignment-bitmask-dp, mask-evaluation-order, held-karp-state-and-cost, hamiltonian-path-dp, submask-enumeration-dp, lowest-element-symmetry-trick, bin-packing-pair-dp, digit-dp, digit-dp-tight-flag, digit-dp-range-difference, digit-dp-leading-zeros, iterative-tree-dp, tree-dp-rerooting, advanced-dp-recognition]
mentions: [bitmask-dp, dp-on-trees, bitmask-subsets, popcount-kernighan, lowest-set-bit, travelling-salesman-problem, house-robber, first-fit-decreasing, meet-in-the-middle, hungarian-method, breadth-first-search, recursion-stack-space, stars-and-bars, np-hard]
prerequisites: [dynamic-programming-patterns, bit-manipulation]
merged_from: []
---

The dynamic programs of the earlier chapters index their tables by positions: a prefix of an array, a remaining capacity, a pair of positions in two strings, an interval. Some problems have no such index. The best way to finish may depend on which items are already used, on whether a number being built digit by digit is still held below a limit, or on which node of a tree counts as the root. This chapter turns each of these into a DP state: a set stored as a bitmask, a digit position with a tight flag, and a tree whose answers are carried from one root to the next.

[Dynamic Programming Patterns](/dynamic-programming-patterns#bitmask-dp) solved the travelling salesman problem with a table indexed by a visited set and a city, and its [house robber on a tree](/dynamic-programming-patterns#tree-dp) returned a pair of numbers from every subtree. Here both ideas go further, and digit DP is new. Every program in the chapter is tested against a brute force that tries all possibilities.

**Prerequisites:** [Dynamic Programming Patterns](/dynamic-programming-patterns) for states, recurrences and tables, and [bit manipulation](/bit-manipulation#bitmask-subsets) for subsets stored as bitmasks and the loop over the [submasks of a mask](/bit-manipulation#submasks).

## Subsets as states {#subset-states}

Many problems hand out items one at a time, and the best way to hand out the rest depends only on which items are already gone. The order in which they went does not matter. Then the state is a set. A set of up to 32 items fits in one `unsigned` integer, and a table with one entry per set is practical up to about 20 items.

Three workers must each take exactly one of three jobs. Worker $i$ charges $c[i][j]$ for job $j$:

| | job 0 | job 1 | job 2 |
|---|---|---|---|
| worker 0 | 9 | 2 | 7 |
| worker 1 | 6 | 4 | 3 |
| worker 2 | 5 | 8 | 1 |

Letting each worker in turn take the cheapest job still free gives worker 0 job 1 for 2, worker 1 job 2 for 3 and worker 2 job 0 for 5, a total of 10. The best assignment costs 9: worker 0 takes job 1, worker 1 takes job 0 and worker 2 takes job 2, for $2 + 6 + 1 = 9$. Trying every assignment means trying all $n!$ ways to match workers with jobs, which for 12 workers is already 479001600 of them.

Serve the workers in the order 0, 1, 2. After some of them have been served, the future depends only on the set of jobs taken. The number of workers served is the size of that set, so it needs no index of its own.

> [!DEFINITION] The assignment state
> For a set $S$ of jobs, $dp[S]$ is the cheapest cost of giving workers $0, 1, \dots, |S| - 1$ exactly the jobs in $S$, one job each. Then $dp[\varnothing] = 0$ and
>
> $$
> \begin{aligned}
> dp[S] = \min_{j \in S} \bigl(&dp[S \setminus \{j\}]\\
> &+ c[|S| - 1][j]\bigr).
> \end{aligned}
> $$

The last worker served, number $|S| - 1$, took some job $j$ of $S$, and the earlier workers received the rest of $S$ in the cheapest way. The answer is $dp$ of the full set.

**The order of evaluation.** $S \setminus \{j\}$ clears one bit of the mask, which makes the number smaller. Filling the table for the masks $1, 2, 3, \dots$ in increasing numeric order therefore computes every smaller set before it is read. There is no need to group the masks by their number of ones.

![Eight boxes in four rows, one per mask, with the number of chosen jobs growing downward: 000 with dp 0; 001, 010 and 100 with 9, 2 and 7; 011, 101 and 110 with 8, 12 and 5; 111 with 9. A line joins each mask to every mask with one more job. The best path 000, 010, 011, 111 is drawn dark: worker 0 takes job 1 for 2, worker 1 takes job 0 for 6 and worker 2 takes job 2 for 1.](figures/subset-lattice.svg)

*Figure 1. The table of the assignment. Bit 0, on the right, stands for job 0, and row k is filled when worker k − 1 is served.*

Two entries of Figure 1 show the recurrence at work. For $S = 011_2$, worker 1 takes job 0 or job 1:

$$
\begin{aligned}
dp[011] &= \min(dp[010] + 6,\ dp[001] + 4)\\
&= \min(8,\ 13) = 8.
\end{aligned}
$$

For the full set, worker 2 takes job 0, 1 or 2:

$$
\begin{aligned}
dp[111] &= \min(5 + 5,\ 12 + 8,\ 8 + 1)\\
&= \min(10,\ 20,\ 9) = 9.
\end{aligned}
$$

There are $2^n$ masks and each tries at most $n$ jobs, so the time is $\Theta(2^n n)$ and the memory $\Theta(2^n)$. For 20 workers that is about $2.1 \times 10^7$ steps, against $20! \approx 2.4 \times 10^{18}$ assignments. The masks are `unsigned`, and `1u << n` is defined only while $n$ is smaller than the width of the type, which is no limit in practice: the table runs out of memory long before.

```c id="assign-fn"
// dp[mask]: the cheapest way to give workers 0 .. k-1, where
// k = popcount(mask), exactly the jobs in mask, one job each
int assign(int n, const int cost[][MAXN]) {
    dp[0] = 0;
    for (unsigned mask = 1; mask < (1u << n); mask++) {
        int w = popcount(mask) - 1;         // the worker who gets one job of mask
        dp[mask] = INT_MAX;
        for (int j = 0; j < n; j++) {
            if (!(mask >> j & 1)) continue;   // job j is not in mask
            int c = dp[mask ^ (1u << j)] + cost[w][j];
            if (c < dp[mask]) dp[mask] = c;
        }
    }
    return dp[(1u << n) - 1];
}
```

The full program prints the table of Figure 1 and then compares `assign()` with a brute force that tries all $n!$ assignments, on 300 random cost tables with up to 8 workers.

<details><summary>Full program</summary>

```c title="assign.c"
#include <stdio.h>
#include <limits.h>

#define MAXN 8

static int popcount(unsigned x) {
    int c = 0;
    for (; x != 0; x &= x - 1) c++;
    return c;
}

static int dp[1 << MAXN];

// dp[mask]: the cheapest way to give workers 0 .. k-1, where
// k = popcount(mask), exactly the jobs in mask, one job each
int assign(int n, const int cost[][MAXN]) {
    dp[0] = 0;
    for (unsigned mask = 1; mask < (1u << n); mask++) {
        int w = popcount(mask) - 1;         // the worker who gets one job of mask
        dp[mask] = INT_MAX;
        for (int j = 0; j < n; j++) {
            if (!(mask >> j & 1)) continue;   // job j is not in mask
            int c = dp[mask ^ (1u << j)] + cost[w][j];
            if (c < dp[mask]) dp[mask] = c;
        }
    }
    return dp[(1u << n) - 1];
}

// brute force: try every way to hand out the jobs, n! of them
static int brute(int n, const int cost[][MAXN], int w, unsigned used) {
    if (w == n) return 0;
    int best = INT_MAX;
    for (int j = 0; j < n; j++) {
        if (used >> j & 1) continue;
        int c = cost[w][j] + brute(n, cost, w + 1, used | 1u << j);
        if (c < best) best = c;
    }
    return best;
}

static unsigned seed = 12345;
static int rnd(int m) {                     // small deterministic generator
    seed = seed * 1103515245u + 12345u;
    return (int)((seed >> 16) % (unsigned)m);
}

int main(void) {
    const int cost[MAXN][MAXN] = {{9, 2, 7}, {6, 4, 3}, {5, 8, 1}};
    int best = assign(3, cost);
    for (unsigned mask = 1; mask < 8; mask++)
        printf("dp[%u%u%u] = %d\n", mask >> 2 & 1, mask >> 1 & 1, mask & 1, dp[mask]);
    printf("cheapest assignment: %d\n", best);

    int tests = 0, agree = 0;
    for (int t = 0; t < 300; t++) {
        int n = 1 + rnd(MAXN), c[MAXN][MAXN];
        for (int i = 0; i < n; i++)
            for (int j = 0; j < n; j++) c[i][j] = rnd(50);
        tests++;
        agree += assign(n, c) == brute(n, c, 0, 0);
    }
    printf("random tests: %d, agree with brute force: %d\n", tests, agree);
    return 0;
}
```

```text output-of="assign"
dp[001] = 9
dp[010] = 2
dp[011] = 8
dp[100] = 7
dp[101] = 12
dp[110] = 5
dp[111] = 9
cheapest assignment: 9
random tests: 300, agree with brute force: 300
```

</details>

As [Dynamic Programming Patterns](/dynamic-programming-patterns#bitmask-dp) noted, the plain assignment problem also has a polynomial algorithm, the Hungarian method. The subset table is worth knowing because it survives extra rules that break such special algorithms: a job that must follow another, a cost that depends on which jobs were taken before, a bonus for a particular pair. Each of these only changes the term added in the recurrence.

<Quiz id="q1" />

## The travelling salesman state {#tsp-state}

In the assignment the cost of the next step depends only on which worker is next and which job that worker takes. In a tour it also depends on where the traveller stands. The [Held-Karp table](/dynamic-programming-patterns#bitmask-dp) therefore keeps two indices: $dp[S][v]$ is the shortest path that starts at city 0, visits exactly the cities in $S$ and ends at city $v \in S$.

Figure 2 shows why the set alone is not enough. Four cities have the distances $d(0,1) = 2$, $d(0,2) = 3$, $d(0,3) = 8$, $d(1,2) = 4$, $d(1,3) = 1$ and $d(2,3) = 6$. Two paths visit $\{0, 1, 2\}$: the path 0, 1, 2 has length 6 and ends at 2, and the path 0, 2, 1 has length 7 and ends at 1. If the table kept only the shorter one, the path on to city 3 would cost $6 + 6 = 12$, although the longer one reaches 3 for $7 + 1 = 8$.

![Two copies of four cities. City 0 top left, 1 top right, 2 bottom left, 3 bottom right. Left: the path 0, 1, 2 has length 2 + 4 = 6 and ends at 2; going on to 3 costs 6 more, 12 in all. Right: the path 0, 2, 1 has length 3 + 4 = 7 and ends at 1; going on to 3 costs 1 more, 8 in all.](figures/tsp-ends.svg)

*Figure 2. The cheaper way to visit {0, 1, 2} is the dearer way to continue to 3, so the end city belongs in the state.*

This is the general rule for choosing a state: it must hold everything that the cost of the rest depends on. In the assignment the next worker's identity followed from $|S|$; here the last city does not follow from $S$, so it becomes an index.

> [!DEFINITION] The Held-Karp recurrence
> Start with $dp[\{0\}][0] = 0$ and $dp[S][0] = \infty$ for every other $S$. For every $S$ that contains 0 and every $v \in S$ with $v \ne 0$,
>
> $$
> \begin{aligned}
> dp[S][v] = \min_{u \in S \setminus \{v\}} \bigl(&dp[S \setminus \{v\}][u]\\
> &+ d(u, v)\bigr),
> \end{aligned}
> $$
>
> and the shortest tour is $\min_{v \ne 0} \bigl(dp[\text{all}][v] + d(v, 0)\bigr)$.

The program below uses the same recurrence in the push form: from every state it has finished, it extends the path to every city not yet visited and keeps the smaller value at the new state. Both forms do the same work. Since every path starts at city 0, only masks with bit 0 set can be reached, and the loop steps through the odd masks only.

```c id="tsp-fn"
// shortest tour that starts at city 0, visits every city once, returns to 0
int tsp(int n, const int d[][MAXN]) {
    for (int mask = 0; mask < (1 << n); mask++)
        for (int v = 0; v < n; v++) dp[mask][v] = INF;
    dp[1][0] = 0;                               // visited {0}, standing at 0
    for (int mask = 1; mask < (1 << n); mask += 2)   // masks that contain 0
        for (int v = 0; v < n; v++) {
            if (dp[mask][v] == INF) continue;
            for (int u = 0; u < n; u++) {
                if (mask >> u & 1) continue;    // u already visited
                int c = dp[mask][v] + d[v][u];
                if (c < dp[mask | 1 << u][u]) dp[mask | 1 << u][u] = c;
            }
        }
    int best = INF, full = (1 << n) - 1;
    for (int v = 1; v < n; v++)                  // close the tour
        if (dp[full][v] + d[v][0] < best) best = dp[full][v] + d[v][0];
    return n == 1 ? 0 : best;
}
```

For the four cities of Figure 2 the shortest tour has length 12. It is 0, 1, 3, 2, 0, with legs $2 + 1 + 6 + 3$; it passes through $dp[\{0,1,3\}][3] = 3$ and $dp[\text{all}][2] = 9$, and neither path of the figure is its prefix. The table cannot know in advance which partial path the best tour will extend, so it keeps the best path to every end city.

The end city matters again when the tour closes. The shortest path through all four cities is 0, 2, 1, 3, of length 8, but its return leg $d(3, 0) = 8$ makes a tour of 16. The path 0, 1, 3, 2 is longer, at 9, and closes with $d(2, 0) = 3$ for 12. The full program prints the tour, the two table entries of the figure, $dp[\{0,1,2,3\}][3] = 8$, and the result of 300 random symmetric instances with up to 9 cities, each compared with a brute force over all $(n-1)!$ orders.

<details><summary>Full program</summary>

```c title="tsp.c"
#include <stdio.h>
#include <limits.h>

#define MAXN 9
#define INF (INT_MAX / 2)

static int dp[1 << MAXN][MAXN];

// shortest tour that starts at city 0, visits every city once, returns to 0
int tsp(int n, const int d[][MAXN]) {
    for (int mask = 0; mask < (1 << n); mask++)
        for (int v = 0; v < n; v++) dp[mask][v] = INF;
    dp[1][0] = 0;                               // visited {0}, standing at 0
    for (int mask = 1; mask < (1 << n); mask += 2)   // masks that contain 0
        for (int v = 0; v < n; v++) {
            if (dp[mask][v] == INF) continue;
            for (int u = 0; u < n; u++) {
                if (mask >> u & 1) continue;    // u already visited
                int c = dp[mask][v] + d[v][u];
                if (c < dp[mask | 1 << u][u]) dp[mask | 1 << u][u] = c;
            }
        }
    int best = INF, full = (1 << n) - 1;
    for (int v = 1; v < n; v++)                  // close the tour
        if (dp[full][v] + d[v][0] < best) best = dp[full][v] + d[v][0];
    return n == 1 ? 0 : best;
}

// brute force: every order of cities 1 .. n-1, (n-1)! of them
static int brute(int n, const int d[][MAXN], int v, unsigned seen, int len) {
    if (seen == (1u << n) - 1) return len + d[v][0];
    int best = INF;
    for (int u = 0; u < n; u++) {
        if (seen >> u & 1) continue;
        int c = brute(n, d, u, seen | 1u << u, len + d[v][u]);
        if (c < best) best = c;
    }
    return best;
}

static unsigned seed = 2024;
static int rnd(int m) {
    seed = seed * 1103515245u + 12345u;
    return (int)((seed >> 16) % (unsigned)m);
}

int main(void) {
    const int d[MAXN][MAXN] = {
        {0, 2, 3, 8}, {2, 0, 4, 1}, {3, 4, 0, 6}, {8, 1, 6, 0},
    };
    printf("shortest tour: %d\n", tsp(4, d));
    printf("dp[{0,1,2}][2] = %d, dp[{0,1,2}][1] = %d\n", dp[7][2], dp[7][1]);
    printf("dp[{0,1,2,3}][3] = %d\n", dp[15][3]);

    int tests = 0, agree = 0;
    for (int t = 0; t < 300; t++) {
        int n = 1 + rnd(MAXN), c[MAXN][MAXN];
        for (int i = 0; i < n; i++)
            for (int j = 0; j <= i; j++) c[i][j] = c[j][i] = (i == j) ? 0 : 1 + rnd(30);
        tests++;
        agree += tsp(n, c) == brute(n, c, 0, 1, 0);
    }
    printf("random tests: %d, agree with brute force: %d\n", tests, agree);
    return 0;
}
```

```text output-of="tsp"
shortest tour: 12
dp[{0,1,2}][2] = 6, dp[{0,1,2}][1] = 7
dp[{0,1,2,3}][3] = 8
random tests: 300, agree with brute force: 300
```

</details>

### What it costs {#tsp-cost}

The table has $2^n \cdot n$ entries, and each entry tries up to $n$ next cities, so Held-Karp takes $\Theta(2^n n^2)$ time and $\Theta(2^n n)$ memory. Skipping the even masks halves the work, and a table indexed by the odd masks alone would halve the memory too; neither changes the order of growth. With 4-byte entries the numbers grow like this:

| $n$ | entries | steps | memory |
|---|---|---|---|
| 10 | 10240 | 102400 | 40 KiB |
| 16 | 1048576 | 16777216 | 4 MiB |
| 20 | 20971520 | 419430400 | 80 MiB |

At 20 cities the time, about $4.2 \times 10^8$ simple steps, is still manageable, but the table needs 80 MiB, a large share of a typical memory limit. At 25 cities it would need $2^{25} \cdot 25 \cdot 4$ bytes, about 3.1 GiB. The time grows just as badly, to $2^{25} \cdot 625 \approx 2.1 \times 10^{10}$ steps, so time and memory both run out a little past 20 cities, which is why an input bound of $n \le 16$ or $n \le 20$ is the usual sign of a bitmask DP. Trying every order instead would mean $19! \approx 1.2 \times 10^{17}$ tours for 20 cities.

The same table answers several relatives of the tour by changing the start and the end:

- **Shortest Hamiltonian path, any start, no return.** Set $dp[\{v\}][v] = 0$ for every city $v$ and answer $\min_v dp[\text{all}][v]$.
- **Counting Hamiltonian paths.** Start from $dp[\{v\}][v] = 1$ for every city, replace the minimum by a sum, and multiply by $a(u, v)$ instead of adding $d(u, v)$, where $a(u, v)$ is 1 for an edge and 0 for a missing one. The count is $\sum_v dp[\text{all}][v]$, and in an undirected graph each path is counted once from each end.
- **Orders of jobs with a cost that depends on the previous job**, such as set-up times on a machine. A job is a city and the set-up time is the distance.

<Quiz id="q2" />

## Splitting a set into groups: submasks {#submask-dp}

A second family of subset problems splits a set into groups, each group must obey a rule, and the number of groups (or their total cost) is to be minimised. Six parcels weigh 3, 3, 2, 2, 2 and 2, and a van carries at most 7 per trip. How few trips are enough?

A natural greedy, first fit decreasing, takes the parcels heaviest first and puts each into the first trip that still has room. Both 3s go into trip 1, which then holds 6, so the first 2 no longer fits. Three 2s fill trip 2 to 6 and the last 2 needs a third trip. Two trips are enough, though: 3, 2, 2 and 3, 2, 2, each exactly 7.

![Top: first fit decreasing packs 3 and 3 into trip 1 (load 6), 2, 2 and 2 into trip 2 (load 6) and the last 2 into trip 3 (load 2), three trips. Bottom: the best packing has two full trips, 3, 2, 2 and 3, 2, 2, each with load 7.](figures/trips.svg)

*Figure 3. Six parcels and a van that carries 7. The greedy wastes space in every trip; the best packing fills both.*

**The state.** Let $dp[S]$ be the fewest trips that carry exactly the parcels in $S$. Some trip carries a group $T \subseteq S$ whose load is at most 7, and the rest $S \setminus T$ is carried in the fewest trips:

$$
dp[S] = 1 + \min_{T} dp[S \setminus T],
$$

where $T$ ranges over the nonempty submasks of $S$ whose load is at most 7.

The groups $T$ are the submasks of $S$, visited by the loop `s = (s - 1) & mask` from [bit manipulation](/bit-manipulation#submasks). The loads are computed once for all masks: the load of a mask is the load of the mask without its lowest parcel (the [lowest set bit](/bit-manipulation#lowest-set-bit), `mask & -mask`) plus that parcel's weight, which fills the whole table in $\Theta(2^n)$.

**Each group once.** A packing with trips $A$ and $B$ is found twice, once with $A$ as the trip chosen at the top and once with $B$. Requiring that $T$ contain the lowest parcel of $S$ picks one order: that parcel must travel in some trip, so nothing is lost, and every packing is found once. This halves the number of groups that the recurrence considers at each mask.

```c id="trips-fn"
// dp[mask]: fewest trips that carry exactly the items in mask
int fewest_trips(int n, const int w[], int cap) {
    load[0] = 0;
    for (int mask = 1; mask < (1 << n); mask++) {
        int low = mask & -mask, i = 0;
        while (!(low >> i & 1)) i++;           // i = index of the lowest item
        load[mask] = load[mask ^ low] + w[i];
    }
    dp[0] = 0;
    for (int mask = 1; mask < (1 << n); mask++) {
        dp[mask] = INF;
        int low = mask & -mask;
        for (int s = mask; s != 0; s = (s - 1) & mask) {    // submasks of mask
            if (!(s & low) || load[s] > cap) continue;  // s is the trip of the lowest item
            if (dp[mask ^ s] + 1 < dp[mask]) dp[mask] = dp[mask ^ s] + 1;
        }
    }
    return dp[(1 << n) - 1];
}
```

**The cost is $3^n$.** Summed over all masks, the inner loop visits each pair (mask, submask) once. Each parcel is either outside the mask, inside the mask but outside the submask, or inside both, so there are $3^n$ pairs, far fewer than the $4^n$ pairs of arbitrary masks. For the six parcels that is 729 pairs instead of 4096; for 15 parcels it is 14348907, which is fast; for 20 it is about $3.5 \times 10^9$, which is too slow for most time limits. The lowest-parcel rule halves the submasks that reach the recurrence to $(3^n - 1)/2$, 364 for six parcels, but the loop as written still steps through every submask and skips half of them. To halve the loop itself, enumerate the submasks $s$ of `mask ^ low` (the empty one included) and use $T = s \mid low$. Neither version changes the order of growth.

The program runs the greedy, the submask DP and the faster method of the box below on the six parcels, then compares both DPs with a brute force on 300 random instances.

<details><summary>Full program</summary>

```c title="trips.c"
#include <stdio.h>

#define MAXN 10
#define INF 1000

static int load[1 << MAXN], dp[1 << MAXN];

// dp[mask]: fewest trips that carry exactly the items in mask
int fewest_trips(int n, const int w[], int cap) {
    load[0] = 0;
    for (int mask = 1; mask < (1 << n); mask++) {
        int low = mask & -mask, i = 0;
        while (!(low >> i & 1)) i++;           // i = index of the lowest item
        load[mask] = load[mask ^ low] + w[i];
    }
    dp[0] = 0;
    for (int mask = 1; mask < (1 << n); mask++) {
        dp[mask] = INF;
        int low = mask & -mask;
        for (int s = mask; s != 0; s = (s - 1) & mask) {    // submasks of mask
            if (!(s & low) || load[s] > cap) continue;  // s is the trip of the lowest item
            if (dp[mask ^ s] + 1 < dp[mask]) dp[mask] = dp[mask ^ s] + 1;
        }
    }
    return dp[(1 << n) - 1];
}

// Theta(2^n n): best (trips, load of the last trip) for every mask
int fewest_trips_pairs(int n, const int w[], int cap) {
    static int trips[1 << MAXN], last[1 << MAXN];
    trips[0] = 1, last[0] = 0;                 // one empty trip is open
    for (int mask = 1; mask < (1 << n); mask++) {
        trips[mask] = INF, last[mask] = INF;
        for (int i = 0; i < n; i++) {
            if (!(mask >> i & 1)) continue;
            int p = mask ^ (1 << i), t = trips[p], l = last[p] + w[i];
            if (l > cap) t++, l = w[i];        // start a new trip for item i
            if (t < trips[mask] || (t == trips[mask] && l < last[mask]))
                trips[mask] = t, last[mask] = l;
        }
    }
    return n == 0 ? 0 : trips[(1 << n) - 1];
}

// first fit decreasing: the greedy that packs the heaviest item first
int first_fit_decreasing(int n, const int w[], int cap) {
    int a[MAXN], room[MAXN], used = 0;
    for (int i = 0; i < n; i++) a[i] = w[i];
    for (int i = 0; i < n; i++)                // sort heaviest first
        for (int j = i + 1; j < n; j++)
            if (a[j] > a[i]) { int t = a[i]; a[i] = a[j]; a[j] = t; }
    for (int i = 0; i < n; i++) {
        int b = 0;
        while (b < used && room[b] < a[i]) b++;
        if (b == used) room[used++] = cap;
        room[b] -= a[i];
    }
    return used;
}

// brute force: put each item into one of the open trips or a new one
static int brute(int n, const int w[], int cap, int i, int room[], int used) {
    if (i == n) return used;
    int best = INF;
    for (int b = 0; b <= used; b++) {
        if (b == used) room[b] = cap;
        if (room[b] < w[i]) continue;
        room[b] -= w[i];
        int r = brute(n, w, cap, i + 1, room, b == used ? used + 1 : used);
        room[b] += w[i];
        if (r < best) best = r;
    }
    return best;
}

static unsigned seed = 7;
static int rnd(int m) {
    seed = seed * 1103515245u + 12345u;
    return (int)((seed >> 16) % (unsigned)m);
}

int main(void) {
    const int w[] = {3, 3, 2, 2, 2, 2};
    printf("first fit decreasing: %d trips\n", first_fit_decreasing(6, w, 7));
    printf("submask DP: %d trips\n", fewest_trips(6, w, 7));
    printf("pair DP: %d trips\n", fewest_trips_pairs(6, w, 7));

    int tests = 0, agree = 0;
    for (int t = 0; t < 300; t++) {
        int n = 1 + rnd(8), cap = 5 + rnd(10), a[MAXN], room[MAXN + 1];
        for (int i = 0; i < n; i++) a[i] = 1 + rnd(cap);
        int b = brute(n, a, cap, 0, room, 0);
        tests++;
        agree += fewest_trips(n, a, cap) == b && fewest_trips_pairs(n, a, cap) == b;
    }
    printf("random tests: %d, both DPs agree with brute force: %d\n", tests, agree);
    return 0;
}
```

```text output-of="trips"
first fit decreasing: 3 trips
submask DP: 2 trips
pair DP: 2 trips
random tests: 300, both DPs agree with brute force: 300
```

</details>

> [!DEEPER] Going deeper: faster packing, and meet in the middle
>
> For packing problems there is a faster state. Load the parcels one at a time into the current trip, and open a new trip when the next parcel does not fit. Over all orders of the parcels, this reaches every packing, because listing an optimal packing trip by trip gives an order in which no extra trip is ever opened. For each mask keep the pair (trips used, load of the last trip) and take the smallest pair in dictionary order, fewest trips first and then the lightest last trip. A smaller pair never becomes a larger one after one more parcel is added: with fewer trips, the worst case is one new trip holding only the new parcel, which is still no worse than anything the other pair can reach; with the same number of trips and a lighter last trip, the parcel fits whenever it fits in the other. The mask table then has $2^n$ entries with $n$ choices each, $\Theta(2^n n)$ in all, which handles 20 parcels easily. This is the method behind problems that split numbers into $k$ groups of equal sum.
>
> When $n$ is about 40, even $2^n \approx 1.1 \times 10^{12}$ is too many masks. If the question concerns sums of subsets, split the items into two halves of 20, list the $2^{20}$ subset sums of each half, sort one list, and for every sum of the other half find the best partner by [binary search](/binary-search#lower-upper). This is called meet in the middle, and it costs $\Theta(2^{n/2} n)$ instead of $\Theta(2^n)$.
>
> Some problems need, for every mask $S$, a total over all its submasks, $F[S] = \sum_{T \subseteq S} a[T]$. The submask loop does this in $3^n$ steps. The sum over subsets technique does it in $\Theta(2^n n)$: start with $F = a$, and for each element $i$ in turn add $F[S \setminus \{i\}]$ to $F[S]$ for every mask $S$ that contains $i$. After element $i$ has been processed, $F[S]$ holds the sum over the submasks of $S$ that differ from $S$ only in elements $0$ to $i$, so after the last element it holds the sum over all submasks. For 20 elements that is about $1.0 \times 10^7$ additions instead of $3.5 \times 10^9$.

<Quiz id="q3" />

## Digit DP and the tight flag {#digit-dp}

How many integers from 0 to $10^{18}$ have digits that add up to 10? Checking them one at a time would take far longer than a lifetime. The property, though, depends only on the digits, so the numbers can be built digit by digit from the left while remembering just enough to finish: the position, the digit sum so far, and whether the number is still held below the limit.

Start with a small limit. Count the $x$ in $[0, 345]$ whose digit sum is 10. Write every $x$ with three digits by padding with zeros, so 7 becomes 007; leading zeros add nothing to the digit sum, so the count is unchanged. The first digit may be 0, 1, 2 or 3. After 0, 1 or 2 the number is already below 300, so the two remaining digits are free to be anything from 0 to 9. After 3 the second digit may only go up to 4, and after 34 the third only up to 5.

> [!DEFINITION] The tight flag
> While building $x$ from the left against a limit $N$, the prefix is **tight** if it equals the first digits of $N$. A tight prefix allows the next digit to be at most the next digit of $N$; choosing exactly that digit keeps the prefix tight, and any smaller digit makes it free. A free prefix allows every digit from 0 to 9, and it stays free.

The state is (position, digit sum so far, tight). Figure 4 shows the choices for $N = 345$. Two free digits reach a sum $t$ in $t + 1$ ways for $t \le 9$ and $19 - t$ ways for $9 \le t \le 18$. A first digit of 0 leaves 10 for the last two digits, which happens in 9 ways; a first digit of 1 leaves 9, in 10 ways; a first digit of 2 leaves 8, in 9 ways. Under the tight 3, a second digit of 0, 1, 2 or 3 is free and forces the last digit (7, 6, 5 or 4), which gives 4 numbers. A second digit of 4 stays tight, and the last digit, at most 5, must be 3, which gives 343. In total $9 + 10 + 9 + 4 + 1 = 33$.

![A tree of choices read from the top. The first digit is 0, 1 or 2, which leaves two free digits with 9, 10 and 9 ways to finish, or 3, which stays tight. Under 3 the second digit is 0 to 3, each with one way to finish, or 4, which stays tight. Under 34 the last digit may be 0 to 5 and only 3 works. The counts add up to 33.](figures/digit-tight.svg)

*Figure 4. The numbers up to 345 with digit sum 10. Only one path stays tight; every branch that leaves it is free.*

**What to memoise.** A free state such as "position 2, digit sum 1, free" is reached from more than one prefix (01 and 10 for $N = 345$), and its answer does not depend on which prefix it came from, so it is computed once and stored. Only one prefix of each length is tight, so the tight states form a single path and are never repeated. Storing them would even be wrong if the table were shared with the free states, because a tight state can count fewer completions than the free state with the same position and sum. The program memoises only the free states.

```c id="digit-fn"
// numbers that fill positions pos .. len-1 and bring the digit sum to target;
// tight means every digit so far equals N's digit, so the next one is capped
static long long go(int pos, int sum, int tight) {
    if (sum > target) return 0;
    if (pos == len) return sum == target;
    if (!tight && seen[pos][sum]) return memo[pos][sum];
    int hi = tight ? dig[pos] : 9;
    long long r = 0;
    for (int d = 0; d <= hi; d++)
        r += go(pos + 1, sum + d, tight && d == hi);
    if (!tight) seen[pos][sum] = 1, memo[pos][sum] = r;
    return r;
}
```

<SeeLink src="verify/see/digitsum.c" label="Step through the digit DP in See" />

**Ranges.** A count over $[L, R]$ is a difference of two counts from 0: $f(R) - f(L - 1)$, with $f(-1) = 0$ when $L = 0$. The numbers in $[100, 345]$ with digit sum 10 number $33 - 9 = 24$, since 9 of them lie below 100.

**Cost.** A limit up to $10^{18}$ has at most 19 digits, so digit sums stay at most $9 \cdot 19 = 171$. There are at most $19 \cdot 172$ free states, each trying 10 digits, about 32680 steps. The answer to the opening question comes out instantly: 8436267 numbers up to $10^{18}$ have digit sum 10.

The full program also counts numbers whose neighbouring digits differ, the subject of the next section, and checks both counts against direct counting for every limit from 0 to 3000.

<details><summary>Full program</summary>

```c title="digits.c"
#include <stdio.h>
#include <string.h>

static int dig[20], len, target;       // digits of N, most significant first
static long long memo[20][200];
static char seen[20][200];

// numbers that fill positions pos .. len-1 and bring the digit sum to target;
// tight means every digit so far equals N's digit, so the next one is capped
static long long go(int pos, int sum, int tight) {
    if (sum > target) return 0;
    if (pos == len) return sum == target;
    if (!tight && seen[pos][sum]) return memo[pos][sum];
    int hi = tight ? dig[pos] : 9;
    long long r = 0;
    for (int d = 0; d <= hi; d++)
        r += go(pos + 1, sum + d, tight && d == hi);
    if (!tight) seen[pos][sum] = 1, memo[pos][sum] = r;
    return r;
}

static void set_digits(long long n) {
    char s[24];
    len = snprintf(s, sizeof s, "%lld", n);
    for (int i = 0; i < len; i++) dig[i] = s[i] - '0';
    memset(seen, 0, sizeof seen);
}

// how many x in [0, n] have digit sum s
long long count_sum(long long n, int s) {
    target = s;
    set_digits(n);
    return go(0, 0, 1);
}

// no two neighbouring digits equal; prev = 10 while only leading zeros so far
static long long go2(int pos, int prev, int tight) {
    if (pos == len) return 1;
    if (!tight && seen[pos][prev]) return memo[pos][prev];
    int hi = tight ? dig[pos] : 9;
    long long r = 0;
    for (int d = 0; d <= hi; d++) {
        if (d == prev) continue;
        int next = (prev == 10 && d == 0) ? 10 : d;   // still not started
        r += go2(pos + 1, next, tight && d == hi);
    }
    if (!tight) seen[pos][prev] = 1, memo[pos][prev] = r;
    return r;
}

long long count_no_equal_neighbours(long long n) {
    set_digits(n);
    return go2(0, 10, 1);
}

static int digit_sum(long long x) {
    int s = 0;
    for (; x > 0; x /= 10) s += (int)(x % 10);
    return s;
}

static int no_equal_neighbours(long long x) {
    for (; x >= 10; x /= 10)
        if (x % 10 == x / 10 % 10) return 0;
    return 1;
}

int main(void) {
    printf("x in [0, 345] with digit sum 10: %lld\n", count_sum(345, 10));
    printf("x in [100, 345] with digit sum 10: %lld\n",
           count_sum(345, 10) - count_sum(99, 10));
    printf("x in [0, 10^18] with digit sum 10: %lld\n",
           count_sum(1000000000000000000LL, 10));
    printf("x in [0, 345] with no equal neighbours: %lld\n",
           count_no_equal_neighbours(345));

    int tests = 0, agree = 0;
    long long sums[60] = {0}, noeq = 0;
    for (long long n = 0; n <= 3000; n++) {
        sums[digit_sum(n)]++;
        noeq += no_equal_neighbours(n);
        for (int s = 0; s <= 30; s++) {
            tests++;
            agree += count_sum(n, s) == sums[s];
        }
        tests++;
        agree += count_no_equal_neighbours(n) == noeq;
    }
    printf("tests against brute force: %d, agree: %d\n", tests, agree);
    return 0;
}
```

```text output-of="digits"
x in [0, 345] with digit sum 10: 33
x in [100, 345] with digit sum 10: 24
x in [0, 10^18] with digit sum 10: 8436267
x in [0, 345] with no equal neighbours: 285
tests against brute force: 96032, agree: 96032
```

</details>

> [!DEEPER] Going deeper: checking 8436267 by hand
>
> Every number below $10^{18}$ is a string of 18 digits with leading zeros, and $10^{18}$ itself has digit sum 1. Strings of 18 digits from 0 to 9 with sum 10 are counted by stars and bars: there are $\binom{27}{17} = 8436285$ ways to write 10 as an ordered sum of 18 numbers that are at least 0. A digit cannot be 10, so the 18 sums in which one position holds all 10 must be removed, leaving $8436285 - 18 = 8436267$. No position can exceed 10 otherwise, so nothing else needs correcting.

<Quiz id="q4" />

### Leading zeros {#leading-zeros}

Padding with zeros was harmless for the digit sum. Many other properties notice it. Count the numbers in $[0, 345]$ in which no two neighbouring digits are equal. Padded, 7 becomes 007, which has two neighbouring zeros and would be rejected, although 7 has only one digit.

The fix is to remember whether the number has started, that is, whether a nonzero digit has been placed. Zeros before the start are padding and are not compared with anything. The program keeps the previous digit in the state and uses the value 10 for "not started": a 0 placed while the number has not started leaves the state at 10, and the first nonzero digit starts it. The number 0 itself is the path of all padding zeros and is counted once. With this state, 285 numbers in $[0, 345]$ have no two equal neighbouring digits, and the program confirms the count against direct counting for every limit up to 3000.

The same plan covers many other digit properties; only the extra information in the state changes:

- **Divisible by $k$:** keep the value of the prefix [modulo $k$](/math-and-number-theory#modular), since appending a digit $d$ turns $r$ into $(10r + d) \bmod k$.
- **No digit 4, or only odd digits:** restrict the digits tried; no extra information is needed.
- **Contains the digit 7 somewhere:** keep one bit for "a 7 has appeared", or count the complement.

<Quiz id="q5" />

## DP on general trees {#tree-dp}

[House robber on a tree](/dynamic-programming-patterns#tree-dp) recursed on a binary tree and returned a pair from every subtree. Trees in real inputs usually come as a list of $n - 1$ edges between nodes $0, \dots, n - 1$, with no root and any number of neighbours per node, and $n$ can be $10^5$ or more. Two adjustments handle that.

**Choose a root and an order.** Root the tree at node $0$ and run a [breadth-first search](/graph-traversal#bfs) from it, recording each node's parent and the order in which nodes are reached. In that order every parent comes before its children, so walking the order backwards visits every child before its parent, which is exactly what a subtree DP needs.

**Avoid deep recursion.** A recursive depth-first search on a path of $10^5$ nodes makes $10^5$ nested calls, which can overflow a stack of a few megabytes, the limit that [depth-first search with an explicit stack](/graph-traversal#dfs-iterative) works around. The breadth-first order replaces the recursion with two loops over an array.

The example tree has 7 nodes and the edges 0–1, 0–2, 1–3, 1–4, 2–5 and 5–6. For each node $v$ of the tree rooted at 0, let $\text{size}[v]$ be the number of nodes in its subtree and $\text{down}[v]$ the sum of the distances from $v$ to those nodes. Every node in the subtree of a child $c$ is one edge farther from $v$ than from $c$, so

$$
\begin{aligned}
\text{size}[v] &= 1 + \textstyle\sum_c \text{size}[c],\\
\text{down}[v] &= \textstyle\sum_c \bigl(\text{down}[c] + \text{size}[c]\bigr).
\end{aligned}
$$

Node $1$ has the leaves 3 and 4 below it, so $\text{size}[1] = 3$ and $\text{down}[1] = (0 + 1) + (0 + 1) = 2$. Node $5$ has the leaf 6, so $\text{size}[5] = 2$ and $\text{down}[5] = 1$, and node $2$ then has $\text{size}[2] = 3$ and $\text{down}[2] = 1 + 2 = 3$. At the root, $\text{down}[0] = (2 + 3) + (3 + 3) = 11$: the six other nodes lie at distances 1, 1, 2, 2, 2 and 3 from node $0$.

### Rerooting: an answer for every root {#rerooting}

Now ask for the sum of the distances from every node to all the others. Running the computation above once per root, or one breadth-first search per node, takes $\Theta(n^2)$ time, about $10^{10}$ steps for $10^5$ nodes. Rerooting gets all $n$ answers in $\Theta(n)$ by moving the root one edge at a time.

Suppose the answer $\text{ans}[p]$ is known for a node $p$, and $c$ is a child of $p$. Moving from $p$ to $c$ brings the $\text{size}[c]$ nodes of $c$'s subtree one step closer and takes the other $n - \text{size}[c]$ nodes one step farther away, so

$$
\text{ans}[c] = \text{ans}[p] - \text{size}[c] + \bigl(n - \text{size}[c]\bigr).
$$

![A tree rooted at 0 with children 1 and 2; 1 has children 3 and 4; 2 has child 5; 5 has child 6. Next to each node is the sum of its distances to all other nodes: 11 at the root 0, 12 at 1 and 2, 17 at 3 and 4, 15 at 5 and 20 at 6. The subtree below 1, three nodes, is shaded: those nodes are one step closer to 1 than to 0, and the other four nodes are one step farther, so the sum at 1 is 11 - 3 + 4 = 12.](figures/reroot.svg)

*Figure 5. Moving the root from 0 to 1. The three nodes in the shaded subtree come one step closer and the other four move one step away.*

The first pass computes $\text{size}$ and $\text{down}$ from the leaves up and sets $\text{ans}[0] = \text{down}[0] = 11$. The second pass walks the breadth-first order forwards, so each parent's answer is ready before its children's. In Figure 5, $\text{ans}[1] = 11 - 3 + 4 = 12$, and the same holds for node $2$, whose subtree also has 3 nodes. Further down, $\text{ans}[5] = 12 - 2 + 5 = 15$ and $\text{ans}[6] = 15 - 1 + 6 = 20$.

```c id="reroot-fn"
void sum_of_distances(int n) {
    int done = 1;
    order[0] = 0, parent[0] = -1;
    for (int i = 0; i < done; i++)             // BFS order: parents first
        for (int e = head[order[i]]; e != -1; e = nxt[e])
            if (to[e] != parent[order[i]])
                parent[to[e]] = order[i], order[done++] = to[e];
    for (int i = n - 1; i >= 0; i--) {         // pass 1: children first
        int v = order[i];
        size[v] += 1;
        if (parent[v] >= 0) {
            size[parent[v]] += size[v];
            down[parent[v]] += down[v] + size[v];
        }
    }
    ans[0] = down[0];
    for (int i = 1; i < n; i++) {              // pass 2: move the root down
        int v = order[i];
        ans[v] = ans[parent[v]] - size[v] + (n - size[v]);
    }
}
```

The full program prints both passes for the tree of Figure 5, checks every node of 200 random trees against a breadth-first search from that node, and runs the function on a path of 100000 nodes. There the sum from an end node is $1 + 2 + \dots + 99999 = 4999950000$, which does not fit in a 32-bit `int`; the arrays hold `long long` for that reason.

<details><summary>Full program</summary>

```c title="reroot.c"
#include <stdio.h>
#include <stdlib.h>

#define MAXN 100000

static int head[MAXN], nxt[2 * MAXN], to[2 * MAXN], edges;
static int order[MAXN], parent[MAXN];
static long long size[MAXN], down[MAXN], ans[MAXN];

static void add_edge(int a, int b) {
    to[edges] = b, nxt[edges] = head[a], head[a] = edges++;
    to[edges] = a, nxt[edges] = head[b], head[b] = edges++;
}

// ans[v] = sum of the distances from v to every node, for all v
void sum_of_distances(int n) {
    int done = 1;
    order[0] = 0, parent[0] = -1;
    for (int i = 0; i < done; i++)             // BFS order: parents first
        for (int e = head[order[i]]; e != -1; e = nxt[e])
            if (to[e] != parent[order[i]])
                parent[to[e]] = order[i], order[done++] = to[e];
    for (int i = n - 1; i >= 0; i--) {         // pass 1: children first
        int v = order[i];
        size[v] += 1;
        if (parent[v] >= 0) {
            size[parent[v]] += size[v];
            down[parent[v]] += down[v] + size[v];
        }
    }
    ans[0] = down[0];
    for (int i = 1; i < n; i++) {              // pass 2: move the root down
        int v = order[i];
        ans[v] = ans[parent[v]] - size[v] + (n - size[v]);
    }
}

static void reset(int n) {
    edges = 0;
    for (int v = 0; v < n; v++) head[v] = -1, size[v] = 0, down[v] = 0;
}

// brute force: one BFS from every node, Theta(n^2)
static long long brute(int n, int s) {
    static int dist[MAXN], q[MAXN];
    for (int v = 0; v < n; v++) dist[v] = -1;
    long long total = 0;
    int qh = 0, qt = 0;
    dist[s] = 0, q[qt++] = s;
    while (qh < qt) {
        int v = q[qh++];
        total += dist[v];
        for (int e = head[v]; e != -1; e = nxt[e])
            if (dist[to[e]] < 0) dist[to[e]] = dist[v] + 1, q[qt++] = to[e];
    }
    return total;
}

static unsigned seed = 99;
static int rnd(int m) {
    seed = seed * 1103515245u + 12345u;
    return (int)((seed >> 16) % (unsigned)m);
}

int main(void) {
    const int ea[] = {0, 0, 1, 1, 2, 5}, eb[] = {1, 2, 3, 4, 5, 6};
    reset(7);
    for (int i = 0; i < 6; i++) add_edge(ea[i], eb[i]);
    sum_of_distances(7);
    for (int v = 0; v < 7; v++)
        printf("node %d: size %lld, down %lld, sum of distances %lld\n",
               v, size[v], down[v], ans[v]);

    int tests = 0, agree = 0;
    for (int t = 0; t < 200; t++) {
        int n = 1 + rnd(60);
        reset(n);
        for (int v = 1; v < n; v++) add_edge(v, rnd(v));   // a random tree
        sum_of_distances(n);
        for (int v = 0; v < n; v++) tests++, agree += ans[v] == brute(n, v);
    }
    printf("nodes tested against BFS: %d, agree: %d\n", tests, agree);

    reset(MAXN);                                // a path 0 - 1 - ... - 99999
    for (int v = 1; v < MAXN; v++) add_edge(v - 1, v);
    sum_of_distances(MAXN);
    printf("path of %d nodes: end %lld, middle %lld\n", MAXN, ans[0], ans[MAXN / 2]);
    return 0;
}
```

```text output-of="reroot"
node 0: size 7, down 11, sum of distances 11
node 1: size 3, down 2, sum of distances 12
node 2: size 3, down 3, sum of distances 12
node 3: size 1, down 0, sum of distances 17
node 4: size 1, down 0, sum of distances 17
node 5: size 2, down 1, sum of distances 15
node 6: size 1, down 0, sum of distances 20
nodes tested against BFS: 6109, agree: 6109
path of 100000 nodes: end 4999950000, middle 2500000000
```

</details>

Every rerooting has the same two passes. The first computes, for the fixed root, what each subtree contributes to its parent. The second computes, for each node, what the rest of the tree contributes from above, using the parent's answer. The update here was easy because the contribution of one child can be subtracted from the parent's total.

> [!DEEPER] Going deeper: rerooting when nothing can be subtracted
>
> Suppose the question is the distance from every node to the farthest node. The combination at a node is now a maximum over its children, and a maximum cannot be undone the way a sum can: knowing that the tallest branch at $p$ has height 3 says nothing about the tallest branch once one child is removed. The standard fix keeps, at every node, the best and the second-best value over its children. When the root moves to a child $c$ whose branch was the best at $p$, the part above $c$ uses the second best; otherwise it uses the best. For a combination with no such shortcut, store the prefix and suffix combinations of the children's values, so that "everything except child $i$" is the prefix up to $i - 1$ combined with the suffix from $i + 1$. In the tree of Figure 5 the farthest node from node $1$ is node $6$, at distance 4, and the up pass finds it without searching from node $1$.

<Quiz id="q6" />

## Recognising the advanced patterns {#recognise}

The input sizes and the shape of the question usually name the method.

| What the problem shows | State to try |
|---|---|
| $n \le 20$ items, and only which items are used matters | $dp[\text{mask}]$, $\Theta(2^n n)$ |
| $n \le 16$ to 20, and the last item chosen also matters (paths, orders) | $dp[\text{mask}][v]$, $\Theta(2^n n^2)$ |
| a small set split into groups that each obey a rule | submasks, $\Theta(3^n)$, or (groups, last load), $\Theta(2^n n)$ |
| $n$ about 40 with subset sums | meet in the middle, $\Theta(2^{n/2} n)$ |
| count numbers in $[L, R]$, with $R$ up to $10^{18}$, by a digit property | digit DP: (position, tight, extra), with $f(R) - f(L-1)$ |
| a tree, and an answer about each subtree | children first, a few values per node |
| a tree, and the same answer for every node as the root | rerooting, two passes |

Two checks help when the state is being designed. First, list what the cost of finishing depends on and make sure the state holds all of it, as the end city does in a tour and the tight flag does in a digit count. Second, multiply the number of states by the work per state and compare with the limits: $2^{20} \cdot 20$ entries fit in memory, while $2^{25} \cdot 25$ do not.

Some tree problems need more than two states per node. Covering problems, where a node is watched by itself, by a child or by its parent, keep one value for each of these cases, and the combination at a node chooses for every child which case is allowed. The method is the one of this chapter: decide what a parent needs to know about a child's subtree, and return exactly that.

Later problem chapters practise these patterns: forming a square from matchsticks and settling debts in the fewest transfers over subsets and submasks (LeetCode 473 and 465), splitting an array into two halves of nearly equal sum by meeting in the middle (LeetCode 2035), placing the fewest cameras on a binary tree with three states per node (LeetCode 968), and the fewest edge reversals for every root by rerooting (LeetCode 2858).

<Quiz id="q7" />

## Exercise: numbers without a 4 {#exercise}

**Problem.** How many integers from 0 to 250 contain no digit 4? How many from 100 to 250? Use the tight flag.

> [!SOLUTION] Show solution
>
> 1. Write the numbers with three digits against the limit $N = 250$. Each free digit may be any of the 9 digits other than 4.
> 2. A first digit of 0 or 1 leaves two free digits, each in 9 ways:
>
>    $$
>    2 \cdot 9 \cdot 9 = 162.
>    $$
>
> 3. A first digit of 2 is tight. A second digit of 0, 1, 2 or 3 makes the rest free (4 itself is not allowed), and the last digit then has 9 choices:
>
>    $$
>    4 \cdot 9 = 36.
>    $$
>
> 4. A second digit of 5 stays tight, and the last digit may only be 0, which gives the single number 250.
> 5. In total there are $162 + 36 + 1 = 199$ numbers from 0 to 250 without a 4.
> 6. Below 100 the count is $9 \cdot 9 = 81$, the two free digits after a leading 0. So from 100 to 250 there are
>
>    $$
>    199 - 81 = 118
>    $$
>
>    numbers without a 4.

## Practice {#practice}

> [!NOTE] Practice
> - Harder: [A word hidden in a letter grid](/backtracking-problems-7#lc79); [Settling shared debts with the fewest payments](/backtracking-problems-12#lc465); [Two equal groups with the closest sums](/dp-knapsack-problems-4#lc2035); [Fewest cameras to watch every node](/dp-intervals-and-trees-problems-6#lc968); [Fewest roads to turn round, for every capital](/dp-intervals-and-trees-problems-7#lc2858)
