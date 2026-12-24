---
title: "DP Intervals and Trees, Round 2, 7: Edge Flips for Every Root"
slug: "dp-intervals-and-trees-problems-7"
date: "2026-12-24"
updated: "2026-12-24"
description: "A country of one-way roads that form a tree must pick a capital from which every city can be reached, by turning some roads round. This chapter finds the fewest turns for every possible capital in linear time by rerooting."
tags: [data-structures, algorithms, interview-problems, dp-intervals-and-trees, c]
series: "Data Structures and Algorithms"
series_order: 347
teaches: [lc2858-minimum-edge-reversals-so-every-node-is-reachable]
mentions: [zero-one-knapsack, unbounded-knapsack, longest-common-subsequence, edit-distance]
prerequisites: [dynamic-programming-patterns, advanced-dynamic-programming, dp-intervals-and-trees-problems-6]
merged_from: []
---

Earlier tree problems in this round asked for one answer about a tree, and a single walk from the leaves up was enough. A tree DP that returns a small summary from every subtree is described in [Dynamic Programming Patterns](/dynamic-programming-patterns#tree-dp). This chapter has a tree that must be answered once for each of its nodes taken as the root, and walking the tree again for every root would be too slow. The idea that avoids it, rerooting, is explained in [Advanced Dynamic Programming](/advanced-dynamic-programming#rerooting) and used here on a problem about one-way roads.

## Fewest roads to turn round, for every capital {#lc2858}

Practise it on LeetCode: 2858. Minimum Edge Reversals So Every Node Is Reachable.

A country has $n$ cities numbered from 0 to $n-1$ and $n-1$ one-way roads. If the arrows are ignored, the roads form a tree: any city can be reached from any other by walking along roads in either direction, and there are no loops. The government will choose one city as the capital and may turn round (reverse the arrow of) some roads, so that from the capital one can drive to every city. For each possible capital $c$, the task is to report the fewest roads that have to be turned round. The answer is an array with one entry per city, and $n$ can be as large as 100000.

Our example has 6 cities and the roads 2 to 0, 0 to 1, 3 to 1, 1 to 4 and 5 to 3. In the program they are stored as the arrays `from = {2, 0, 3, 1, 5}` and `to = {0, 1, 1, 4, 3}`, so road $i$ leads from `from[i]` to `to[i]`. Drawn without arrows, city 0 has the neighbours 2 and 1, city 1 has 4 and 3, and city 3 has 5.

Take city 0 as the capital. The roads 0 to 1 and 1 to 4 already lead away from it. City 2 cannot be reached because its road points into city 0, city 3 because its road points into city 1, and city 5 because its road points into city 3. Turning these three roads round gives 3 turns, and no smaller set works. For capital 2 only the roads 3 to 1 and 5 to 3 must turn, which gives 2. For capital 4 every one of the 5 roads must turn.

### Brute force {#lc2858-brute}

The most direct method tries every set of roads to turn. A tree with $n$ cities has $n-1$ roads, so there are $2^{n-1}$ sets. For each capital and each set, the program turns the chosen roads, drives out from the capital along the arrows and checks whether every city was reached, and it keeps the smallest set that works. For our example that is 6 capitals times 32 sets, or 192 checks, and each check looks at several roads. For 30 cities the number of sets alone is more than 500 million per capital, and for 100000 cities it cannot be written down.

A better first idea is to walk the tree once for each capital and count the roads whose arrow points towards the capital. This costs time proportional to $n$ per capital, so $n^2$ in total, about $10^{10}$ steps when $n$ is 100000. That is too slow, and the cure is to avoid starting a new walk for every capital. Both slow programs are in the box below, and they print the same six answers as the fast solution.

<details><summary>Brute force program</summary>

```c title="edge_flips_brute.c"
#include <stdio.h>

/* Two slow checks for edge_flips, n <= 12 and n <= 80.
   edge_flips_brute: for every capital, try every set of roads to turn round (2^(n-1) sets), turn them, walk
   from the capital along the arrows, and keep the smallest set that reaches every city.
   edge_flips_walk: for every capital, walk the tree once and count the roads that point towards the capital. */
void edge_flips_brute(int n, const int from[], const int to[], int ans[])
{
    int root, mask, i, popc, seen[16], u, changed;
    for (root = 0; root < n; root++) {
        int best = n;
        for (mask = 0; mask < (1 << (n - 1)); mask++) {
            for (i = 0; i < n; i++)
                seen[i] = 0;
            seen[root] = 1;
            do {                         /* repeat until nothing new is reached */
                changed = 0;
                for (i = 0; i < n - 1; i++) {
                    int a = from[i], b = to[i];
                    if ((mask >> i) & 1) {
                        a = to[i];
                        b = from[i];
                    }
                    if (seen[a] && !seen[b]) {
                        seen[b] = 1;
                        changed = 1;
                    }
                }
            } while (changed);
            for (i = 0, u = 1; i < n; i++)
                u &= seen[i];
            if (u) {
                for (i = 0, popc = 0; i < n - 1; i++)
                    popc += (mask >> i) & 1;
                if (popc < best)
                    best = popc;
            }
        }
        ans[root] = best;
    }
}

void edge_flips_walk(int n, const int from[], const int to[], int ans[])
{
    int root, i, seen[128], stack[128], sp, u, cnt;
    for (root = 0; root < n; root++) {
        for (i = 0; i < n; i++)
            seen[i] = 0;
        seen[root] = 1;
        stack[0] = root;
        sp = 1;
        cnt = 0;
        while (sp > 0) {
            u = stack[--sp];
            for (i = 0; i < n - 1; i++) {
                if (from[i] == u && !seen[to[i]]) {
                    seen[to[i]] = 1;
                    stack[sp++] = to[i];
                } else if (to[i] == u && !seen[from[i]]) {
                    seen[from[i]] = 1;
                    cnt++;
                    stack[sp++] = from[i];
                }
            }
        }
        ans[root] = cnt;
    }
}

int main(void)
{
    int from[] = {2, 0, 3, 1, 5};
    int to[] = {0, 1, 1, 4, 3};
    int ans[6], i;
    edge_flips_brute(6, from, to, ans);
    for (i = 0; i < 6; i++)
        printf("brute capital %d: %d\n", i, ans[i]);
    edge_flips_walk(6, from, to, ans);
    for (i = 0; i < 6; i++)
        printf("walk capital %d: %d\n", i, ans[i]);
    return 0;
}
```

```text output-of="edge_flips_brute.c"
brute capital 0: 3
brute capital 1: 4
brute capital 2: 2
brute capital 3: 3
brute capital 4: 5
brute capital 5: 2
walk capital 0: 3
walk capital 1: 4
walk capital 2: 2
walk capital 3: 3
walk capital 4: 5
walk capital 5: 2
```

</details>

### The key observation {#lc2858-idea}

The key observation comes in three steps, and they are the reasoning an interviewer wants to hear.

First, the answer for a fixed capital is the number of roads that point towards it. In a tree there is exactly one path from the capital to each city, and every road on that path must point away from the capital. Every road lies on the path from the capital to some city, so a road that points towards the capital must be turned, and a road that already points away needs no change.

Second, give each road two walking steps. Walking along the arrow costs 0, and walking against the arrow costs 1, because that is a road pointing towards the capital that has to turn. For capital 0 the answer is then the total cost of one walk over the whole tree, which any breadth-first or depth-first search can compute.

Third, move the capital from a city $u$ to a neighbour $v$ across one road and see what changes. Only that road changes its role, because every other road keeps the same direction relative to the capital. If the arrow goes from $u$ to $v$, it was fine with capital $u$ and points towards $v$, so it must now turn and the answer rises by 1. If the arrow goes from $v$ to $u$, it had to turn with capital $u$ and points away from $v$, so the answer falls by 1. In both cases the new answer comes from the old one in a single step. This is rerooting: compute the answer for one root, then derive the other roots from their neighbours. As a check on any result, the answers of two neighbouring cities differ by exactly 1.

<Quiz id="q1" />

### The solution in C {#lc2858-code}

The program stores two walking steps for every road in adjacency lists made of four arrays: `head`, `nxt`, `dst` and `w`. Entry `2 * i` is the step along road $i$ with cost 0, and entry `2 * i + 1` is the step against it with cost 1. The function below first builds this structure and then makes the two passes. The `add` helper and the data arrays are in the Full program box.

Both passes use a queue held in the array `order`, not recursion, because a tree that is a path of 100000 cities would need 100000 nested calls. The first block sets up the lists, and the loop over `i` stores the two steps of road $i$ under the two cities at its ends.

```c id="lc2858-core"
/* n cities 0..n-1 and n-1 one-way roads from[i]
   to to[i]; as two-way roads they form a tree.
   ans[c] = fewest roads to turn round so that
   every city can be reached from city c. */
void edge_flips(int n, const int from[],
                const int to[], int ans[])
{
    int i, e, u, v, qh = 0, qt = 0;
    for (i = 0; i < n; i++)
        head[i] = -1;
    for (i = 0; i < n - 1; i++) {
        add(2 * i, from[i], to[i], 0);
        add(2 * i + 1, to[i], from[i], 1);
    }
```

Pass 1 is a breadth-first search from city 0, and the test `v != par[u]` skips the step back to the parent. Each step to a new city adds its cost to `ans[0]`, which then holds the number of roads pointing towards city 0. The cities enter `order` with parents before children, and pass 2 relies on that. Pass 2 goes through `order` and gives each child `v` of `u` the value `ans[u] + 1` when the step costs 0 and `ans[u] - 1` when it costs 1.

```c id="lc2858-core2"
    ans[0] = 0;
    par[0] = -1;
    order[qt++] = 0;
    while (qh < qt) {
        u = order[qh++];
        for (e = head[u]; e >= 0; e = nxt[e]) {
            v = dst[e];
            if (v != par[u]) {
                par[v] = u;
                ans[0] += w[e];
                order[qt++] = v;
            }
        }
    }
    for (i = 0; i < n; i++) {
        u = order[i];
        for (e = head[u]; e >= 0; e = nxt[e]) {
            v = dst[e];
            if (v != par[u])
                ans[v] = ans[u] + (w[e] ? -1 : 1);
        }
    }
}
```

<details><summary>Full program</summary>

```c title="edge_flips.c"
#include <stdio.h>

#define MAXN 100000

static int head[MAXN], nxt[2 * MAXN];
static int dst[2 * MAXN], w[2 * MAXN];
static int order[MAXN], par[MAXN];

/* Adds a walking step u to v; cost 0 when it
   follows a road arrow, 1 when it goes against
   it. */
static void add(int e, int u, int v, int cost)
{
    dst[e] = v;
    w[e] = cost;
    nxt[e] = head[u];
    head[u] = e;
}

/* n cities 0..n-1 and n-1 one-way roads from[i]
   to to[i]; as two-way roads they form a tree.
   ans[c] = fewest roads to turn round so that
   every city can be reached from city c. */
void edge_flips(int n, const int from[],
                const int to[], int ans[])
{
    int i, e, u, v, qh = 0, qt = 0;
    for (i = 0; i < n; i++)
        head[i] = -1;
    for (i = 0; i < n - 1; i++) {
        add(2 * i, from[i], to[i], 0);
        add(2 * i + 1, to[i], from[i], 1);
    }
    ans[0] = 0;
    par[0] = -1;
    order[qt++] = 0;
    while (qh < qt) {
        u = order[qh++];
        for (e = head[u]; e >= 0; e = nxt[e]) {
            v = dst[e];
            if (v != par[u]) {
                par[v] = u;
                ans[0] += w[e];
                order[qt++] = v;
            }
        }
    }
    for (i = 0; i < n; i++) {
        u = order[i];
        for (e = head[u]; e >= 0; e = nxt[e]) {
            v = dst[e];
            if (v != par[u])
                ans[v] = ans[u] + (w[e] ? -1 : 1);
        }
    }
}

int main(void)
{
    int from[] = {2, 0, 3, 1, 5};
    int to[] = {0, 1, 1, 4, 3};
    int ans[6], i;
    edge_flips(6, from, to, ans);
    for (i = 0; i < 6; i++)
        printf("capital %d: %d\n", i, ans[i]);
    return 0;
}
```

</details>

```text id="lc2858-out" output-of="edge_flips.c"
capital 0: 3
capital 1: 4
capital 2: 2
capital 3: 3
capital 4: 5
capital 5: 2
```

<SeeLink src="verify/see/edge_flips.c" output="lc2858-out" label="Step through this in See" />

<Quiz id="q2" />

### Trace on our example {#lc2858-trace}

The trace first lists the walking steps of each city with their costs. City 0, for example, walks to 1 at cost 0 and to 2 at cost 1, because the road 2 to 0 points into city 0. City 1 has three steps: to 4 at cost 0, to 3 at cost 1 and back to 0 at cost 1.

Pass 1 takes city 0 off the queue. The step to city 1 costs 0, so `ans[0]` stays 0, and the step to city 2 costs 1, so `ans[0]` becomes 1. Then city 1 is taken off the queue: the step to 4 costs 0, the step to 3 costs 1 and raises `ans[0]` to 2, and the step back to 0 is skipped. Cities 2 and 4 have only the way back. City 3 has a step to 5 at cost 1, which raises `ans[0]` to 3 and agrees with the count of three turns found by hand for capital 0. The queue order is 0, 1, 2, 4, 3, 5.

Pass 2 starts from `ans[0]` = 3. Moving the capital from 0 to 1 follows the arrow 0 to 1, so the step costs 0 and the answer grows: `ans[1]` = 4. Moving from 0 to 2 goes against the arrow 2 to 0, so `ans[2]` = 3 - 1 = 2. From city 1 the move to 4 costs 0, so `ans[4]` = 5, and the move to 3 costs 1, so `ans[3]` = 3. From city 3 the move to 5 costs 1, so `ans[5]` = 2. The six answers are 3, 4, 2, 3, 5 and 2, the same as the brute force printed.

<details><summary>Trace of the run</summary>

```text id="lc2858-trace" output-of="edge_flips_trace.c"
city 0 walks to: 1(cost 0) 2(cost 1)
city 1 walks to: 4(cost 0) 3(cost 1) 0(cost 1)
city 2 walks to: 0(cost 0)
city 3 walks to: 5(cost 1) 1(cost 0)
city 4 walks to: 1(cost 1)
city 5 walks to: 3(cost 0)
pass 1: take city 0 off the queue
  step 0 to 1 costs 0, par[1] = 0, ans[0] = 0
  step 0 to 2 costs 1, par[2] = 0, ans[0] = 1
pass 1: take city 1 off the queue
  step 1 to 4 costs 0, par[4] = 1, ans[0] = 1
  step 1 to 3 costs 1, par[3] = 1, ans[0] = 2
  step 1 to 0 goes back to the parent, skip
pass 1: take city 2 off the queue
  step 2 to 0 goes back to the parent, skip
pass 1: take city 4 off the queue
  step 4 to 1 goes back to the parent, skip
pass 1: take city 3 off the queue
  step 3 to 5 costs 1, par[5] = 3, ans[0] = 3
  step 3 to 1 goes back to the parent, skip
pass 1: take city 5 off the queue
  step 5 to 3 goes back to the parent, skip
order: 0 1 2 4 3 5
pass 2: city 0, ans[0] = 3
  move capital 0 to 1: road step costs 0 so one road more to turn (+1), ans[1] = 4
  move capital 0 to 2: road step costs 1 so one road less to turn (-1), ans[2] = 2
pass 2: city 1, ans[1] = 4
  move capital 1 to 4: road step costs 0 so one road more to turn (+1), ans[4] = 5
  move capital 1 to 3: road step costs 1 so one road less to turn (-1), ans[3] = 3
pass 2: city 2, ans[2] = 2
pass 2: city 4, ans[4] = 5
pass 2: city 3, ans[3] = 3
  move capital 3 to 5: road step costs 1 so one road less to turn (-1), ans[5] = 2
pass 2: city 5, ans[5] = 2
answers: 3 4 2 3 5 2
```

</details>

<Quiz id="q3" />

### Cost and edge cases {#lc2858-cost}

Pass 1 takes each city off the queue once and looks at its adjacency list. Over the whole tree the lists hold $2(n-1)$ entries, two per road, so pass 1 does $O(n)$ work. Pass 2 goes through the same lists once more and does constant work per entry. The total time is $O(n)$, about $2 \cdot 2(n-1)$ steps, which is 20 for our 5 roads and under a million for 100000 cities. The arrays `head`, `nxt`, `dst`, `w`, `order`, `par` and `ans` all have size proportional to $n$, so the space is $O(n)$ as well. The slow method needed about $n^2$ steps, so rerooting replaces a quadratic cost by a linear one.

Edge cases follow from the same code. With one city there are no roads: both loops over roads do nothing, the queue holds only city 0, and `ans[0]` is 0. A path of 100000 cities is why the queue is an array, since a recursive walk would run 100000 calls deep. If every road already points away from city 0, pass 1 gives `ans[0]` = 0 and the answers then grow by 1 at each step away from the capital. The answer never exceeds $n-1$, so an `int` cannot overflow. The input is a tree, so there are no repeated roads to worry about, and the parent test is enough to stop the walk from going back.

> [!NOTE] Interview corner
> **What to say aloud.** First: with a fixed capital, the answer is the number of roads pointing towards it, because the tree has one path to every city and each road on a path must point away. Second: give each road a step of cost 0 along its arrow and cost 1 against it, so one walk gives the answer for city 0. Third: when the capital moves across one road, only that road changes, so the answer changes by exactly +1 or -1, and a second walk in the same order fills in all cities. State the cost at once: two walks, $O(n)$ time and $O(n)$ space, against $O(n^2)$ for a walk per capital.
>
> **Usual follow-ups.** Return the best capital: take the city with the smallest entry of `ans`. Write the same with recursion: it needs care on deep trees, which is why the queue is used here. Handle roads with a cost for turning: replace the 0 and 1 by the two costs, and the +1 and -1 by the matching cost changes.
>
> **Classic mistakes.** Swapping +1 and -1 in pass 2 gives wrong answers on most trees, so check the rule on a two-city tree first. Walking back to the parent and counting that road twice. Visiting the cities in an order where a child comes before its parent, so that `ans[u]` is not ready. Treating the roads as a directed graph and searching only along arrows, which cannot reach the cities behind a road that points the wrong way.

## What to remember about rerooting {#summary}

For one capital, the answer is the number of roads pointing towards it. Giving each road a step of cost 0 along its arrow and 1 against it turns that count into the cost of one walk over the tree, and moving the capital across a road changes the answer by +1 or -1. Two passes over the adjacency lists, the first from city 0 to find parents, order and `ans[0]`, the second in that order to fill in every other city, give all the answers in $O(n)$ time and space. On our example they are 3, 4, 2, 3, 5 and 2. The pattern applies whenever the answer for a root can be updated from a neighbouring root in constant time, which is the subject of the [rerooting section](/advanced-dynamic-programming#rerooting).

<Quiz id="q4" />
