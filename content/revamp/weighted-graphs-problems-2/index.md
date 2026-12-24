---
title: "Weighted Graphs 2: Cheapest Route with Limited Stops and Cheapest Way to Link All Points"
slug: "weighted-graphs-problems-2"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two medium weighted-graph problems: the cheapest trip with at most k stops, solved in Bellman-Ford rounds that read a copy of the previous round, and the cheapest wiring of all points, solved by Prim's algorithm with arrays on the complete graph."
tags: [data-structures, algorithms, interview-problems, weighted-graphs, c]
series: "Data Structures and Algorithms"
series_order: 136
teaches: [lc787-cheapest-flights-within-k-stops, lc1584-min-cost-to-connect-all-points]
mentions: [minimum-spanning-tree, cut-property, cycle-property, prim]
prerequisites: [minimum-spanning-trees, weighted-graphs-problems-1]
merged_from: []
---

A weighted graph puts a price on every edge, and the two problems of this chapter ask for a cheapest answer under an extra condition. The first limits the number of flights. [Bellman-Ford](/shortest-paths#bellman-ford) improves its distances in rounds, and after round $r$ every distance is the best one that uses at most $r$ edges, so a limit on the number of edges becomes a limit on the number of rounds. The second asks for the cheapest way to connect everything, which is a [minimum spanning tree](/minimum-spanning-trees#problem). [Prim's algorithm](/minimum-spanning-trees#prim) grows it one vertex at a time, and the [cut property](/minimum-spanning-trees#cut-property) says why the cheapest cable leaving the connected part is always safe to add. The [previous chapter](/weighted-graphs-problems-1) used Dijkstra's algorithm, which keeps one distance per vertex. Here that single number is not enough, as the first problem shows.

An interview question does not name its algorithm. A cheapest route with at most k stops points to Bellman-Ford rounds, and a request to link all points at the lowest total cost points to a minimum spanning tree. The chapter solves the cheapest trip with a limit on stops first and the cheapest wiring of points second.

## Cheapest trip, at most k stops {#lc787}

Practise it on LeetCode: 787. Cheapest Flights Within K Stops.

A map has five cities numbered 0 to 4 and six one-way flights. A flight is written from>to:price, and ours are 0>1:5, 1>2:5, 2>4:5, 0>3:8, 3>4:9 and 0>4:30. The task is to find the cheapest price to get from city 0 to city 4 with at most k stops, where a stop is a city visited in between. The answer is -1 when no such trip exists, and prices are never negative.

A trip with k stops uses at most k + 1 flights. With k = 0 only the direct flight is allowed and the price is 30. With k = 1 the trip 0>3>4 costs 8 + 9 = 17. With k = 2 the trip 0>1>2>4 uses three flights and costs 5 + 5 + 5 = 15. The cheapest trip overall is 15, but a tighter limit on stops forces a dearer ticket.

### Brute force {#lc787-brute}

Try every trip of at most k + 1 flights by depth first search. From the current city the program follows each flight that leaves it, adds the price, and stops going deeper when no flights are left to use. Whenever the current city is the destination the price so far is compared with the best one. If each city has d flights leaving it, the search tree has up to $d^{k+1}$ trips. With d = 10 and k = 9 that is $10^{10}$ trips, far too many. Most of them repeat work, because many trips reach the same city and only the cheapest of them matters for what comes next. The program prints 17 for our example with one stop, which gives a reference for the faster version.

<details><summary>Brute force program</summary>

```c title="cheapest_brute.c"
/* cheapest_brute.c: try every trip of at most k + 1 flights by depth first search.
   Cost: up to d^(k+1) trips for d flights out of each city. */
#include <stdio.h>

static void trips(int f[][3], int m, int cur, int dst,
                  int left, int price, int *best)
{
    int i;
    if (cur == dst && price < *best)
        *best = price;
    if (left == 0)
        return;
    for (i = 0; i < m; i++)
        if (f[i][0] == cur)
            trips(f, m, f[i][1], dst, left - 1,
                  price + f[i][2], best);
}

int cheapest_trip_brute(int f[][3], int m, int n, int src, int dst, int k)
{
    int best = 1000000000;
    (void)n;
    trips(f, m, src, dst, k + 1, 0, &best);
    return best == 1000000000 ? -1 : best;
}

int main(void)
{
    int f[][3] = {{0, 1, 5}, {1, 2, 5}, {2, 4, 5}, {0, 3, 8}, {3, 4, 9}, {0, 4, 30}};
    printf("at most 1 stop: %d\n", cheapest_trip_brute(f, 6, 5, 0, 4, 1));
    return 0;
}
```

```text output-of="cheapest_brute.c"
at most 1 stop: 17
```

</details>

### The key observation {#lc787-idea}

Think of the trip as a sequence of rounds, one per flight. Let the table after round $r$ hold, for every city, the cheapest price of reaching it with at most $r$ flights. Before any flight is used only the source is reachable, at price 0, and every other city holds infinity. To get from one round to the next, look at every flight a>b with price w. If city a is reachable, the price of a plus w is a candidate for city b, and the candidate wins when it is smaller than what b holds. Doing this for every flight once turns "at most $r$ flights" into "at most $r + 1$ flights". Since k stops means k + 1 flights, the answer needs exactly k + 1 rounds.

One detail decides whether the rounds count flights correctly. Every flight of a round must read the prices of the previous round, and write into a separate copy. If the writes went into the same table, a flight written early in the round could be followed by another flight in the same round, and one round would then cover several flights. That would let a trip use more than k + 1 flights.

Dijkstra's algorithm is not suitable here. It keeps one price per city and treats the cheapest as final. In our example the cheapest price to city 4 is 15 but it needs three flights, while the limit of k = 1 asks for the cheapest trip of at most two flights, which is 17. A cheapest price that is built from too many flights has to be ignored, and one number per city cannot tell which kind of price it is. The rounds keep the flight count in the round number instead.

<Quiz id="q1" />

### The solution in C {#lc787-code}

The function keeps `dist`, the table of the round just finished, and `next`, the table being built. At the start `dist` holds `INF` everywhere except the source. Each pass of the outer loop is one round and does three things. It copies `dist` into `next`, so that a city keeps its old price when no flight improves it. It then goes through all the flights, and for a flight from `a` to `b` it skips flights whose start `a` is still unreachable, since adding a price to `INF` gives a meaningless number. Otherwise it lowers `next[b]` when `dist[a]` plus the price is smaller. Both tests read `dist`, which is untouched during the round. Finally `next` is copied back into `dist`. The loop runs for `round` from 0 to `k`, which is k + 1 rounds. The full program below runs the example for k = 0, 1 and 2.

```c id="lc787-core"
/* f[i] = {from, to, price}. A trip with k stops
   uses at most k + 1 flights. Returns the
   cheapest price from src to dst, or -1. */
int cheapest_trip(int f[][3], int m, int n,
                  int src, int dst, int k)
{
    int dist[MAXN], next[MAXN], round, i, a, b;
    for (i = 0; i < n; i++)
        dist[i] = INF;
    dist[src] = 0;
    for (round = 0; round <= k; round++) {
        for (i = 0; i < n; i++)
            next[i] = dist[i];      /* a copy */
        for (i = 0; i < m; i++) {
            a = f[i][0];
            b = f[i][1];
            if (dist[a] != INF &&
                dist[a] + f[i][2] < next[b])
                next[b] = dist[a] + f[i][2];
        }
        for (i = 0; i < n; i++)
            dist[i] = next[i];
    }
    return dist[dst] == INF ? -1 : dist[dst];
}
```

<details><summary>Full program</summary>

```c title="cheapest.c"
/* cheapest.c: the cheapest trip with at most k stops. Bellman-Ford, one round per flight. */
#include <stdio.h>

#define MAXN 100
#define INF 1000000000

/* f[i] = {from, to, price}. A trip with k stops
   uses at most k + 1 flights. Returns the
   cheapest price from src to dst, or -1. */
int cheapest_trip(int f[][3], int m, int n,
                  int src, int dst, int k)
{
    int dist[MAXN], next[MAXN], round, i, a, b;
    for (i = 0; i < n; i++)
        dist[i] = INF;
    dist[src] = 0;
    for (round = 0; round <= k; round++) {
        for (i = 0; i < n; i++)
            next[i] = dist[i];      /* a copy */
        for (i = 0; i < m; i++) {
            a = f[i][0];
            b = f[i][1];
            if (dist[a] != INF &&
                dist[a] + f[i][2] < next[b])
                next[b] = dist[a] + f[i][2];
        }
        for (i = 0; i < n; i++)
            dist[i] = next[i];
    }
    return dist[dst] == INF ? -1 : dist[dst];
}

int main(void)
{
    int f[][3] = {{0, 1, 5}, {1, 2, 5}, {2, 4, 5}, {0, 3, 8}, {3, 4, 9}, {0, 4, 30}};
    int k;
    for (k = 0; k <= 2; k++)
        printf("k = %d: %d\n", k, cheapest_trip(f, 6, 5, 0, 4, k));
    return 0;
}
```

</details>

```text id="lc787-out" output-of="cheapest.c"
k = 0: 30
k = 1: 17
k = 2: 15
```

<SeeLink src="verify/see/cheapest.c" output="lc787-out" label="Step through this in See" />

### Trace on our example {#lc787-trace}

The trace shows the run for k = 1, so two rounds. Round 0 allows trips of at most one flight. Only the flights leaving city 0 apply, because every other city is unreachable and is skipped. They give 5 for city 1, 8 for city 3 and 30 for city 4, so after round 0 the table reads 0, 5, inf, 8, 30. Note that 30 is the answer for k = 0, as the first output line says.

Round 1 allows trips of at most two flights, and every flight reads the table from round 0. The flight 1>2 gives 5 + 5 = 10 for city 2. The flight 2>4 is skipped, because city 2 was unreachable in round 0. This is the copy at work: the new price 10 for city 2 is not visible until the next round. The flight 3>4 gives 8 + 9 = 17, which beats the 30 held for city 4. The direct flight 0>4 offers 30 again and loses. After round 1 the table reads 0, 5, 10, 8, 17, so the answer for city 4 with one stop is 17. A third round, for k = 2, would use the flight 2>4 with 10 + 5 = 15 and give the last line of the output.

<details><summary>Trace of the run</summary>

```text id="lc787-trace" output-of="cheapest_trace.c"
start: dist [0 inf inf inf inf]
round 0 (trips of at most 1 flight)
  flight 0>1 price 5: dist[0]+5 = 5 vs next[1] = inf -> better, next[1] = 5
  flight 1>2 price 5: dist[1] is inf, skip
  flight 2>4 price 5: dist[2] is inf, skip
  flight 0>3 price 8: dist[0]+8 = 8 vs next[3] = inf -> better, next[3] = 8
  flight 3>4 price 9: dist[3] is inf, skip
  flight 0>4 price 30: dist[0]+30 = 30 vs next[4] = inf -> better, next[4] = 30
  after round 0: dist [0 5 inf 8 30]
round 1 (trips of at most 2 flights)
  flight 0>1 price 5: dist[0]+5 = 5 vs next[1] = 5 -> no
  flight 1>2 price 5: dist[1]+5 = 10 vs next[2] = inf -> better, next[2] = 10
  flight 2>4 price 5: dist[2] is inf, skip
  flight 0>3 price 8: dist[0]+8 = 8 vs next[3] = 8 -> no
  flight 3>4 price 9: dist[3]+9 = 17 vs next[4] = 30 -> better, next[4] = 17
  flight 0>4 price 30: dist[0]+30 = 30 vs next[4] = 17 -> no
  after round 1: dist [0 5 10 8 17]
answer for city 4 with at most 1 stop: 17
```

</details>

### Cost and edge cases {#lc787-cost}

**Time.** A round copies the table, scans all m flights and copies back, which is $O(n + m)$. There are k + 1 rounds, so the total is $O((k + 1)(n + m))$. Compare this with $d^{k+1}$ for the brute force: the cost grows linearly with k instead of exponentially. **Space.** Two tables of n prices, so $O(n)$ besides the input.

**Edge cases.**
- The source equals the destination: `dist[src]` is 0 from the start and the answer is 0.
- No flight leaves the source: nothing improves, the destination keeps `INF` and the function returns -1.
- A destination that needs more flights than k + 1 also gives -1, even when it is reachable with more stops.
- A very large k does no harm. For our example k = 10 gives 15, the same as k = 2, because with non-negative prices a trip never gains from visiting a city twice, and so more than n - 1 flights cannot help.
- Flights that go back and forth between two cities, and flights that cost nothing, need no special handling.
- The test against `INF` guards the addition. Without it `INF` plus a price could be mistaken for a real price.

> [!NOTE] Interview corner
> **What to say aloud.** A trip with k stops has at most k + 1 flights, so I run k + 1 rounds of Bellman-Ford. Each round relaxes every flight using the prices of the round before, kept in a copy, so that one round adds exactly one flight. The time is $O((k + 1)(n + m))$ and the space is $O(n)$. I would not use Dijkstra, because the cheapest price to a city may need more flights than the limit allows.
>
> **Follow-ups.** To print the trip, store for each city the flight that last improved it. A variant asks for the cheapest trip with exactly k flights, which needs an initial table without the copy of old prices. A heap-based search over pairs of a city and a flight count is another solution; it fits when k is small and there are many flights.
>
> **Classic mistakes.** The most common one is updating `dist` in place. On our example that makes k = 0 return 15 instead of 30, because the flights 0>1, 1>2 and 2>4 are listed in this order and chain together inside the first round. The other usual slips are running k rounds instead of k + 1, and forgetting the test against `INF`.

<Quiz id="q2" />

## Cheapest wiring of all the points {#lc1584}

Practise it on LeetCode: 1584. Min Cost to Connect All Points.

A town plans to connect five points with cables so that every point can reach every other point, possibly through other points. Any two points may be joined, and a cable between points (x1, y1) and (x2, y2) costs |x1 - x2| + |y1 - y2|, the Manhattan distance, as if the cable followed streets laid out on a grid. The task is the least total cost of a set of cables that links all points.

Our points are P0 at (0, 0), P1 at (2, 3), P2 at (5, 1), P3 at (6, 5) and P4 at (1, 6). The cable from P0 to P1 costs 2 + 3 = 5, and the cable from P1 to P4 costs 1 + 3 = 4. The cheapest set costs 19.

### Brute force {#lc1584-brute}

A set of cables that links all points and has no cycle is a spanning tree, and with n points it has n - 1 cables. Extra cables only add cost, so the cheapest connection is a tree. The brute force tries every labelled tree on the points and keeps the cheapest. By Cayley's formula there are $n^{n-2}$ of them, which is 125 for our five points. For 10 points it is already 100000000. The program in the box generates the trees from their Prüfer codes, a way of writing each tree as a sequence of n - 2 labels, and prints 19 for our example. Next to it sits a second check by Kruskal's algorithm, which sorts all pairs by cost and joins components with union-find. It also gives 19.

<details><summary>Brute force program</summary>

```c title="wiring_brute.c"
/* wiring_brute.c: try every tree on the n points (Cayley: n^(n-2) of them, read from Pruefer
   codes) and keep the cheapest. Only for tiny n. wiring_kruskal is a second, fast check:
   sort all pairs by cost and join with union-find. */
#include <stdio.h>
#include <stdlib.h>

static int far_apart(const int x[], const int y[], int a, int b)
{
    return abs(x[a] - x[b]) + abs(y[a] - y[b]);
}

int wiring_cost_brute(const int x[], const int y[], int n)
{
    int seq[8], deg[8], i, leaf, u, v, code, count = 1, c, total, best = 2000000000;
    if (n == 1)
        return 0;
    if (n == 2)
        return far_apart(x, y, 0, 1);
    for (i = 0; i < n - 2; i++)
        count *= n;
    for (code = 0; code < count; code++) {
        c = code;
        for (i = 0; i < n; i++)
            deg[i] = 1;
        for (i = 0; i < n - 2; i++) {
            seq[i] = c % n;
            c /= n;
            deg[seq[i]]++;
        }
        total = 0;
        for (i = 0; i < n - 2; i++) {   /* the smallest leaf hangs under seq[i] */
            for (leaf = 0; deg[leaf] != 1; leaf++)
                ;
            total += far_apart(x, y, leaf, seq[i]);
            deg[leaf]--;
            deg[seq[i]]--;
        }
        u = -1;
        v = -1;
        for (i = 0; i < n; i++)
            if (deg[i] == 1) {
                if (u == -1) u = i; else v = i;
            }
        total += far_apart(x, y, u, v);
        if (total < best)
            best = total;
    }
    return best;
}

static int pairs[500000][3];
static int leader[1000];

static int lead(int a)
{
    while (leader[a] != a)
        a = leader[a] = leader[leader[a]];
    return a;
}

static int by_cost(const void *p, const void *q)
{
    const int *a = (const int *)p, *b = (const int *)q;
    return (a[0] > b[0]) - (a[0] < b[0]);
}

int wiring_kruskal(const int x[], const int y[], int n)
{
    int a, b, m = 0, i, total = 0, ra, rb;
    for (a = 0; a < n; a++) {
        leader[a] = a;
        for (b = a + 1; b < n; b++) {
            pairs[m][0] = far_apart(x, y, a, b);
            pairs[m][1] = a;
            pairs[m][2] = b;
            m++;
        }
    }
    qsort(pairs, m, sizeof pairs[0], by_cost);
    for (i = 0; i < m; i++) {
        ra = lead(pairs[i][1]);
        rb = lead(pairs[i][2]);
        if (ra != rb) {
            leader[ra] = rb;
            total += pairs[i][0];
        }
    }
    return total;
}

int main(void)
{
    int x[] = {0, 2, 5, 6, 1}, y[] = {0, 3, 1, 5, 6};
    printf("brute %d, kruskal %d\n", wiring_cost_brute(x, y, 5), wiring_kruskal(x, y, 5));
    return 0;
}
```

```text output-of="wiring_brute.c"
brute 19, kruskal 19
```

</details>

<Quiz id="q3" />

### The key observation {#lc1584-idea}

The cut property of [minimum spanning trees](/minimum-spanning-trees#cut-property) gives the idea. Suppose some points are already connected. Among all cables with one end in the connected part and the other end outside, the cheapest one belongs to some cheapest overall wiring, so adding it is safe. Prim's algorithm repeats this: start from one point, and again and again attach the outside point that is cheapest to reach from the connected part.

To find that point quickly, keep an array `key` where `key[j]` is the cheapest cable from the connected part to the outside point j. Each round picks the outside point with the smallest key, adds its key to the total, and then checks whether the new point offers cheaper cables to the others, lowering their keys. Since any two points may be joined, the graph is complete, and no list of edges is needed at all: the cost of a cable is computed from the coordinates when it is wanted.

### The solution in C {#lc1584-code}

The array `key` starts at `INF` and `in` at 0, and the key of point 0 is set to 0 so that it is chosen first. Then the loop runs n times, once for each point added to the tree. The first inner loop looks for `u`, the point outside the tree with the smallest key; the test `u < 0` takes the first candidate when `u` is still unset. The point is marked with `in[u] = 1` and its key joins the total, which is 0 for the first point and the cable cost for every later one. The second inner loop computes the Manhattan distance `d` from `u` to every point `j` and keeps it when `j` is still outside and `d` is below `key[j]`. The constant `INF` has to be larger than every cable, and with coordinates up to a million a cable costs at most four million, so one billion is safe.

```c id="lc1584-core"
/* The total cost of the cheapest cables that
   link all n points (n >= 1). */
int wiring_cost(const int x[], const int y[], int n)
{
    int key[MAXN], in[MAXN], i, j, u, d, total = 0;
    for (i = 0; i < n; i++) {
        key[i] = INF;   /* cheapest cable to i */
        in[i] = 0;      /* 1: i is connected */
    }
    key[0] = 0;
    for (i = 0; i < n; i++) {
        u = -1;         /* the cheapest new point */
        for (j = 0; j < n; j++)
            if (!in[j] && (u < 0 || key[j] < key[u]))
                u = j;
        in[u] = 1;
        total += key[u];
        for (j = 0; j < n; j++) {
            d = abs(x[u] - x[j]) + abs(y[u] - y[j]);
            if (!in[j] && d < key[j])   /* cheaper */
                key[j] = d;
        }
    }
    return total;
}
```

<details><summary>Full program</summary>

```c title="wiring.c"
/* wiring.c: the cheapest way to connect all points when a cable between two points costs
   the Manhattan distance |x1 - x2| + |y1 - y2|. Prim's algorithm on the complete graph. */
#include <stdio.h>
#include <stdlib.h>

#define MAXN 1000
#define INF 1000000000

/* The total cost of the cheapest cables that
   link all n points (n >= 1). */
int wiring_cost(const int x[], const int y[], int n)
{
    int key[MAXN], in[MAXN], i, j, u, d, total = 0;
    for (i = 0; i < n; i++) {
        key[i] = INF;   /* cheapest cable to i */
        in[i] = 0;      /* 1: i is connected */
    }
    key[0] = 0;
    for (i = 0; i < n; i++) {
        u = -1;         /* the cheapest new point */
        for (j = 0; j < n; j++)
            if (!in[j] && (u < 0 || key[j] < key[u]))
                u = j;
        in[u] = 1;
        total += key[u];
        for (j = 0; j < n; j++) {
            d = abs(x[u] - x[j]) + abs(y[u] - y[j]);
            if (!in[j] && d < key[j])   /* cheaper */
                key[j] = d;
        }
    }
    return total;
}

int main(void)
{
    int x[] = {0, 2, 5, 6, 1}, y[] = {0, 3, 1, 5, 6};
    printf("cheapest wiring costs %d\n", wiring_cost(x, y, 5));
    return 0;
}
```

</details>

```text id="lc1584-out" output-of="wiring.c"
cheapest wiring costs 19
```

<SeeLink src="verify/see/wiring.c" output="lc1584-out" label="Step through this in See" />

### Trace on our example {#lc1584-trace}

The trace lists the keys of the five points, with 0 for a point already connected. In round 0 point 0 is connected at cost 0. Its distances to the others set the keys of points 1 to 4 to 5, 6, 11 and 7. The smallest is 5, so round 1 connects point 1 at (2, 3) and the total becomes 5. From P1 the distances are 5 to P2, 6 to P3 and 4 to P4, and all three beat the old keys, so the keys become 5, 6 and 4 for points 2, 3 and 4.

Round 2 connects point 4 at (1, 6) with key 4, and the total is 9. Its distances to P2 and P3 are 9 and 6. These do not beat the keys 5 and 6, so nothing changes; for P3 the new cable ties with the old one and the old one is kept. Round 3 connects point 2 at (5, 1) with key 5, total 14, and its distance 5 to P3 beats 6, so the key of P3 drops to 5. Round 4 connects point 3 at (6, 5) with key 5 and the total is 19. The cables used are 0-1, 1-4, 1-2 and 2-3, which cost 5, 4, 5 and 5.

<details><summary>Trace of the run</summary>

```text id="lc1584-trace" output-of="wiring_trace.c"
start: key [0 inf inf inf inf]
round 0: connect point 0 (0,0) at cost 0, total 0
   point 1: distance 5 vs key inf -> key[1] = 5
   point 2: distance 6 vs key inf -> key[2] = 6
   point 3: distance 11 vs key inf -> key[3] = 11
   point 4: distance 7 vs key inf -> key[4] = 7
   key [0 5 6 11 7]
round 1: connect point 1 (2,3) at cost 5, total 5
   point 2: distance 5 vs key 6 -> key[2] = 5
   point 3: distance 6 vs key 11 -> key[3] = 6
   point 4: distance 4 vs key 7 -> key[4] = 4
   key [0 5 5 6 4]
round 2: connect point 4 (1,6) at cost 4, total 9
   point 2: distance 9 vs key 5 -> keep
   point 3: distance 6 vs key 6 -> keep
   key [0 5 5 6 4]
round 3: connect point 2 (5,1) at cost 5, total 14
   point 3: distance 5 vs key 6 -> key[3] = 5
   key [0 5 5 5 4]
round 4: connect point 3 (6,5) at cost 5, total 19
   key [0 5 5 5 4]
answer 19
```

</details>

<Quiz id="q4" />

### Cost and edge cases {#lc1584-cost}

**Time.** Each of the n rounds scans the n points twice, so the total is $O(n^2)$. For 1000 points that is about a million steps for each scan. **Space.** The arrays `key` and `in` take $O(n)$ and the edges are never stored. Kruskal's algorithm on this input must create and sort all n(n - 1)/2 pairs, which costs $O(n^2 \log n)$ time and $O(n^2)$ memory, so Prim with arrays is the better fit for a complete graph. On a sparse graph with few edges Prim with a heap or Kruskal would win instead.

**Edge cases.**
- One point: the loop runs once, adds a key of 0 and returns 0.
- Two points: the answer is their distance.
- Points that coincide: a cable of cost 0 is allowed, so equal points add nothing to the total.
- Several points on a line: the answer is the length of the line, since neighbours connect directly.
- Negative coordinates: the absolute values handle them, and the distance is never negative.
- Ties between equal keys: any of them may be chosen, and the total is the same.
- Large coordinates: if the coordinates go beyond a million, the distances and the total could pass the range of `int`, and `long` is the safer type.

> [!NOTE] Interview corner
> **What to say aloud.** Connecting all points at least cost is a minimum spanning tree. The graph is complete, so I use Prim with a `key` array and compute each distance from the coordinates instead of building an edge list. That takes $O(n^2)$ time and $O(n)$ space, and the cut property says each chosen cable is safe. Kruskal would also work but sorts all pairs, which costs more.
>
> **Follow-ups.** To print the cables, remember for each point which connected point gave its current key. The same code with a different distance function handles other cost rules. If the cost is the maximum of the two differences instead of their sum, only the distance line changes. For a sparse graph a heap-based Prim runs in $O(m \log n)$.
>
> **Classic mistakes.** Adding the key of the newly chosen point twice, or forgetting that `key[0]` must be 0, gives wrong totals. Updating the key of a point that is already connected can also change the total. The test `!in[j]` prevents it. Finally, `INF` smaller than a real cable cost makes the algorithm skip points.

<Quiz id="q5" />

## What the two problems share {#shared}

Both problems fill a small table one round at a time. In the first, a round is one more flight, and the copy of the table keeps rounds from running ahead. This gives $O((k + 1)(n + m))$ for the cheapest trip with at most k stops. In the second, a round is one more point in the tree, and the array of keys always holds the cheapest cable to each outside point, which gives $O(n^2)$ for the cheapest wiring of all points on the complete graph.

The signals to look for are a limit on the number of edges in a cheapest route, and a demand to connect everything at least total cost. As a last exercise, extend the cheapest trip to print the flights of the best trip, and the wiring to print its cables. Both need one extra array that remembers where each best value came from.
