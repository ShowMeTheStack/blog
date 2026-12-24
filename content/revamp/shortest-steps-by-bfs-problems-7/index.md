---
title: "Shortest Steps by BFS, Round 2, 7: Fewest Bus Changes"
slug: "shortest-steps-by-bfs-problems-7"
date: "2026-12-24"
updated: "2026-12-24"
description: "Fewest buses needed to travel from one stop to another, solved by breadth-first search over stops in which every bus is boarded only once. The brute force over sequences of buses shows why that single rule matters."
tags: [data-structures, algorithms, interview-problems, shortest-steps-by-bfs, c]
series: "Data Structures and Algorithms"
series_order: 297
teaches: [lc815-bus-routes]
mentions: [bfs, bfs-unweighted-shortest-paths, dfs-recursive, dfs-iterative]
prerequisites: [graph-traversal, shortest-steps-by-bfs-problems-6]
merged_from: []
---

Breadth-first search takes the vertex at the front of a queue, pushes its unseen neighbours at the back and marks each vertex when it is pushed. Vertices then leave the queue in rings of 0, 1, 2 and more steps, and when every step costs 1 the ring number of a vertex is its fewest number of steps ([why BFS finds shortest paths](/graph-traversal#bfs-shortest)). The easier problems in this pattern used grids and boards. The later ones showed that a vertex can be anything, such as a knight square, a lock code or a word, as long as we say what a vertex is and who its neighbours are, as in the [word chains of the previous chapter](/shortest-steps-by-bfs-problems-6).

Here a step is a bus ride. From a stop you may board any bus that passes there and get off at any of its stops, and the ring number of a stop is the number of buses boarded to stand there. A bus has many stops, so one stop has many neighbours, and the work stays small only if every bus is boarded once in the whole search. This chapter has one problem, the fewest buses between two stops.

## Fewest buses from one stop to another {#lc815}

Practise it on LeetCode: 815. Bus Routes.

A city has `n` buses. Bus `r` drives round its route `route[r][0]`, `route[r][1]` and so on, and back to the first stop, for ever. From any stop of a bus you can get off at any other stop of the same bus. You stand at stop `src` without a bus and want to be at stop `dst`. The task is to report the fewest buses you must board, 0 when `src` is `dst` already, and -1 when `dst` cannot be reached.

Our example has 6 buses and the stops are numbered 1 to 10. Stop 11 exists, but no bus goes there.

```text
bus 0: 1 2 3      bus 1: 3 4 5      bus 2: 5 8 9
bus 3: 2 6        bus 4: 6 7 10     bus 5: 10 9
```

From stop 1 to stop 9 the answer is 3: bus 0 to stop 3, bus 1 to stop 5, bus 2 to stop 9. Another plan uses bus 0 to stop 2, bus 3 to stop 6, bus 4 to stop 10 and bus 5 to stop 9, which takes 4 buses. A rule such as "always take the bus that heads towards the goal" can pick the longer plan, so we need a search that compares plans. From stop 1 to stop 11 the answer is -1, and from stop 4 to stop 4 it is 0.

### Brute force {#lc815-brute}

A plan is a sequence of different buses. From the current stop, try every bus that passes there and has not been used in this plan, get off at every one of its stops, and continue from there. When the destination is reached, record the number of buses if it beats the best plan so far. A branch that already has as many buses as the best plan is cut. The program below prints 3, -1 and 0 for our three questions.

The cost is the problem. A plan is an ordering of buses, so with `n` buses there can be up to $n!$ of them, and at each ride there are up to `L` stops to get off at, which gives about $n! \cdot L^n$ in the worst case. For our 6 buses there are 720 orders and the program is instant. With a hundred buses the number of orders has 158 digits, and no computer finishes.

<details><summary>Brute force program</summary>

```c title="fewest_buses_brute.c"
#include <stdio.h>

#define MAXR 16   /* buses */
#define MAXS 64   /* stop numbers are 0 .. MAXS-1 */
#define MAXL 16   /* stops on one route */

static int best;      /* fewest buses found so far, -1 = none */

/* 1 if stop s is on route r */
static int on_route(int route[][MAXL], int len[],
                    int r, int s)
{
    int i;
    for (i = 0; i < len[r]; i++)
        if (route[r][i] == s)
            return 1;
    return 0;
}

/* Brute force: from stop u, having boarded `buses` buses
   (used[] marks them), try EVERY bus through u that was not
   used yet and get off at EVERY one of its stops. A branch
   that already has as many buses as the best plan is cut. */
static void ride(int route[][MAXL], int len[], int n,
                 int u, int dst, int used[],
                 int buses)
{
    int r, i;
    if (u == dst) {
        if (best < 0 || buses < best)
            best = buses;
        return;
    }
    if (best >= 0 && buses + 1 >= best)
        return;
    for (r = 0; r < n; r++) {
        if (used[r] || !on_route(route, len, r, u))
            continue;
        used[r] = 1;
        for (i = 0; i < len[r]; i++)
            ride(route, len, n, route[r][i], dst,
                 used, buses + 1);
        used[r] = 0;
    }
}

int fewest_buses_brute(int route[][MAXL], int len[],
                       int n, int src, int dst)
{
    int used[MAXR], r;
    for (r = 0; r < n; r++)
        used[r] = 0;
    best = -1;
    ride(route, len, n, src, dst, used, 0);
    return best;
}

int main(void)
{
    int route[MAXR][MAXL] = {
        {1, 2, 3}, {3, 4, 5}, {5, 8, 9},
        {2, 6}, {6, 7, 10}, {10, 9}
    };
    int len[MAXR] = {3, 3, 3, 2, 3, 2};
    printf("brute force, stop 1 to stop 9: %d buses\n",
           fewest_buses_brute(route, len, 6, 1, 9));
    printf("brute force, stop 1 to stop 11: %d buses\n",
           fewest_buses_brute(route, len, 6, 1, 11));
    printf("brute force, stop 4 to stop 4: %d buses\n",
           fewest_buses_brute(route, len, 6, 4, 4));
    return 0;
}
```

```text output-of="fewest_buses_brute.c"
brute force, stop 1 to stop 9: 3 buses
brute force, stop 1 to stop 11: -1 buses
brute force, stop 4 to stop 4: 0 buses
```

</details>

### The key observation {#lc815-idea}

Standing at a stop costs nothing and boarding a bus costs 1. So the search is a BFS over stops, where one step means "board a bus here and get off at any of its stops". The array `rides[s]` holds the number of buses boarded to stand at stop `s`, and -1 means that the stop has not been reached yet.

A bus has several stops, and the search might meet the same bus again from each of them. The rule that keeps the work small is that a bus is boarded once in the whole search. The first time the search meets bus `r`, at the first of its stops to leave the queue, the code marks `taken[r]`, gives every unreached stop of the bus the value `rides + 1` and never looks at the bus again.

Why is that safe? Suppose bus `r` is first met at a stop `u` with `rides[u] = d`. Every stop of `r` then gets `d + 1`. A later stop of `r` leaves the queue with a ring number of at least `d`, because the queue holds rings in order, so riding `r` from there could offer no stop a value below `d + 1`. Nothing is lost by skipping the bus. For the same reason the first value written into `rides[s]` is final, and the search may return at the moment `dst` is pushed.

One more idea answers the question "which buses stop here?" quickly. Before the search, a single pass over all routes fills a table `at[s][r]`, which is 1 when bus `r` stops at `s`. Asking about stop `u` then costs a scan of `n` flags and never a scan of every route.

<Quiz id="q1" />

### The solution in C {#lc815-code}

The code has two parts. The first part builds the table and the starting state, and the second part is the BFS loop. The queue `q` holds stops, so its size `MAXS` is enough because every stop is pushed at most once.

```c id="lc815-core"
/* route[r][0..len[r]-1]: the stops of bus r, which goes
   round them for ever. You stand at stop src with no bus
   and want to be at stop dst. Returns the fewest buses
   you must board, 0 when src == dst, -1 when dst cannot
   be reached. */
int fewest_buses(int route[][MAXL], int len[], int n,
                 int src, int dst)
{
    static int at[MAXS][MAXR]; /* bus r stops at s */
    int rides[MAXS], taken[MAXR], q[MAXS];
    int head = 0, tail = 0, r, i, s, u;
    if (src == dst)
        return 0;
    for (s = 0; s < MAXS; s++) {
        rides[s] = -1;
        for (r = 0; r < n; r++)
            at[s][r] = 0;
    }
    for (r = 0; r < n; r++) {
        taken[r] = 0;
        for (i = 0; i < len[r]; i++)
            at[route[r][i]][r] = 1;
    }
    rides[src] = 0;
    q[tail++] = src;
```

The first block has finished the setup: every stop has `rides` equal to -1, every bus is untaken, and only the start stop is in the queue with 0 buses. The loop below takes a stop from the queue and boards each bus there that has not been boarded yet.

```c id="lc815-core2"
    while (head < tail) {
        u = q[head++];
        for (r = 0; r < n; r++) {
            if (!at[u][r] || taken[r])
                continue;
            taken[r] = 1;
            for (i = 0; i < len[r]; i++) {
                s = route[r][i];
                if (rides[s] >= 0)
                    continue;
                rides[s] = rides[u] + 1;
                if (s == dst)
                    return rides[s];
                q[tail++] = s;
            }
        }
    }
    return -1;
}
```

In the loop, `u = q[head++]` takes the next stop from the queue. The `for` over `r` looks at every bus, and `!at[u][r] || taken[r]` skips a bus that does not stop at `u` or has been boarded before. For a fresh bus the code sets `taken[r] = 1` and walks over all its stops. A stop with `rides[s] >= 0` is already reached with an equal or smaller count, so it is skipped. Any other stop gets `rides[u] + 1` and joins the queue, and the function returns the moment that stop is `dst`. When the queue runs empty, nothing more can be reached and the answer is -1.

The test `src == dst` comes first because the search compares a stop with `dst` only when the stop is pushed, and `src` is never pushed again. Without that line the call for stop 4 to stop 4 would return -1. The remaining code, with `main` and its three calls, is in the box below, and its output follows.

<details><summary>Full program</summary>

```c title="fewest_buses.c"
#include <stdio.h>

#define MAXR 16   /* buses */
#define MAXS 64   /* stop numbers are 0 .. MAXS-1 */
#define MAXL 16   /* stops on one route */

/* route[r][0..len[r]-1]: the stops of bus r, which goes
   round them for ever. You stand at stop src with no bus
   and want to be at stop dst. Returns the fewest buses
   you must board, 0 when src == dst, -1 when dst cannot
   be reached. */
int fewest_buses(int route[][MAXL], int len[], int n,
                 int src, int dst)
{
    static int at[MAXS][MAXR]; /* bus r stops at s */
    int rides[MAXS], taken[MAXR], q[MAXS];
    int head = 0, tail = 0, r, i, s, u;
    if (src == dst)
        return 0;
    for (s = 0; s < MAXS; s++) {
        rides[s] = -1;
        for (r = 0; r < n; r++)
            at[s][r] = 0;
    }
    for (r = 0; r < n; r++) {
        taken[r] = 0;
        for (i = 0; i < len[r]; i++)
            at[route[r][i]][r] = 1;
    }
    rides[src] = 0;
    q[tail++] = src;
    while (head < tail) {
        u = q[head++];
        for (r = 0; r < n; r++) {
            if (!at[u][r] || taken[r])
                continue;
            taken[r] = 1;
            for (i = 0; i < len[r]; i++) {
                s = route[r][i];
                if (rides[s] >= 0)
                    continue;
                rides[s] = rides[u] + 1;
                if (s == dst)
                    return rides[s];
                q[tail++] = s;
            }
        }
    }
    return -1;
}

int main(void)
{
    int route[MAXR][MAXL] = {
        {1, 2, 3}, {3, 4, 5}, {5, 8, 9},
        {2, 6}, {6, 7, 10}, {10, 9}
    };
    int len[MAXR] = {3, 3, 3, 2, 3, 2};
    printf("stop 1 to stop 9: %d buses\n",
           fewest_buses(route, len, 6, 1, 9));
    printf("stop 1 to stop 11: %d buses\n",
           fewest_buses(route, len, 6, 1, 11));
    printf("stop 4 to stop 4: %d buses\n",
           fewest_buses(route, len, 6, 4, 4));
    return 0;
}
```

</details>

```text id="lc815-out" output-of="fewest_buses.c"
stop 1 to stop 9: 3 buses
stop 1 to stop 11: -1 buses
stop 4 to stop 4: 0 buses
```

<SeeLink src="verify/see/fewest_buses.c" output="lc815-out" label="Step through this in See" />

### Trace on our example {#lc815-trace}

The trace below follows the call from stop 1 to stop 9. First the table of buses at each stop is built, for example stop 5 has buses 1 and 2. Then `rides[1]` is 0 and the queue holds stop 1.

- Pop 1 takes stop 1, which has 0 buses. Bus 0 is boarded and stops 2 and 3 get 1. The queue is 2, 3.
- Pop 2 takes stop 2. Bus 0 is already taken. Bus 3 is boarded and stop 6 gets 2.
- Pop 3 takes stop 3. Bus 0 is taken. Bus 1 is boarded and stops 4 and 5 get 2. The queue is 6, 4, 5.
- Pop 4 takes stop 6, which has 2 buses. Bus 3 is taken, bus 4 is boarded, and stops 7 and 10 get 3.
- Pops 5 and 6 take stops 4 and 5. At stop 4 only bus 1 passes, and it is taken. At stop 5 bus 1 is taken and bus 2 is boarded. Its first new stop is 8 with 3, and the next is stop 9, which is `dst`, so the function returns 3.

The 4-bus plan from the example never matters. Stop 9 is found through bus 2 from stop 5, which has 2 buses, so the answer is final at 3. In the second run, from stop 1 to stop 11, the search cannot stop early, because stop 11 is never reached. Bus 5 is boarded at stop 10, but both of its stops already have values. After 10 pops the queue is empty and the answer is -1. The last run returns 0 at once.

Every stop is pushed once and every bus is boarded once, as the trace shows: each `taken already` line is a bus that was skipped cheaply.

<details><summary>Trace of the run</summary>

```text id="lc815-trace" output-of="fewest_buses_trace.c"
== stop 1 to stop 9
buses at each stop: 1:0 2:0,3 3:0,1 4:1 5:1,2 6:3,4 7:4 8:2 9:2,5 10:4,5
start: rides[1] = 0; queue [1]
pop 1: stop 1, rides 0
  board bus 0: 1(seen) 2(new, rides 1) 3(new, rides 1); queue [2 3]
pop 2: stop 2, rides 1
  bus 0: taken already
  board bus 3: 2(seen) 6(new, rides 2); queue [3 6]
pop 3: stop 3, rides 1
  bus 0: taken already
  board bus 1: 3(seen) 4(new, rides 2) 5(new, rides 2); queue [6 4 5]
pop 4: stop 6, rides 2
  bus 3: taken already
  board bus 4: 6(seen) 7(new, rides 3) 10(new, rides 3); queue [4 5 7 10]
pop 5: stop 4, rides 2
  bus 1: taken already
pop 6: stop 5, rides 2
  bus 1: taken already
  board bus 2: 5(seen) 8(new, rides 3) 9(new, rides 3)
  stop 9 is the destination: return 3
stop 1 to stop 9: 3 buses
== stop 1 to stop 11
buses at each stop: 1:0 2:0,3 3:0,1 4:1 5:1,2 6:3,4 7:4 8:2 9:2,5 10:4,5
start: rides[1] = 0; queue [1]
pop 1: stop 1, rides 0
  board bus 0: 1(seen) 2(new, rides 1) 3(new, rides 1); queue [2 3]
pop 2: stop 2, rides 1
  bus 0: taken already
  board bus 3: 2(seen) 6(new, rides 2); queue [3 6]
pop 3: stop 3, rides 1
  bus 0: taken already
  board bus 1: 3(seen) 4(new, rides 2) 5(new, rides 2); queue [6 4 5]
pop 4: stop 6, rides 2
  bus 3: taken already
  board bus 4: 6(seen) 7(new, rides 3) 10(new, rides 3); queue [4 5 7 10]
pop 5: stop 4, rides 2
  bus 1: taken already
pop 6: stop 5, rides 2
  bus 1: taken already
  board bus 2: 5(seen) 8(new, rides 3) 9(new, rides 3); queue [7 10 8 9]
pop 7: stop 7, rides 3
  bus 4: taken already
pop 8: stop 10, rides 3
  bus 4: taken already
  board bus 5: 10(seen) 9(seen); queue [8 9]
pop 9: stop 8, rides 3
  bus 2: taken already
pop 10: stop 9, rides 3
  bus 2: taken already
  bus 5: taken already
queue empty after 10 pops: return -1
stop 1 to stop 11: -1 buses
== stop 4 to stop 4
src == dst: 0 buses
stop 4 to stop 4: 0 buses
```

</details>

<Quiz id="q2" />

### Cost and edge cases {#lc815-cost}

Let `S` be the number of stop numbers, which is `MAXS`, let `n` be the number of buses and let `T` be the total length of all routes. Building the table costs one pass over the routes and the clearing of an `S` by `n` array, which is $S \cdot n + T$. In the BFS every stop is popped at most once and each pop scans `n` flags, which is $S \cdot n$. Every bus is boarded at most once and boarding walks over its stops, so all boardings together cost `T`. The total is $O(S \cdot n + T)$. In our example `T` is 16, and the 10 stops that appear give at most 60 flag checks.

The extra space is the table `at` with $S \cdot n$ cells, plus arrays of size `S` and `n`. A list of buses per stop, built by counting, holds only `T` entries and would reduce this to $O(S + n + T)$.

Edge cases that apply. When `src` equals `dst` the answer is 0 and no bus is boarded. When `dst` is on no route, as stop 11 here, the queue empties and the answer is -1. When `src` is on no route, the loop pops it, finds no bus and also ends with -1. When two buses share several stops, the second one is simply skipped at the stops that already have a value. A route with a single stop works and gives nothing new.

> [!NOTE] Interview corner
> **What to say aloud.** Standing still costs nothing and each bus costs 1, so I run BFS over stops where a step is "board a bus here and get off at any of its stops". I keep `rides[s]` for each stop, and a `taken` mark for each bus so that a bus is scanned once. Every stop and every bus is handled once, so the time is proportional to the total route length plus the stop-by-bus table.
>
> **Follow-ups.** The same answer comes from a graph whose vertices are buses, with an edge between two buses that share a stop: BFS from the buses at `src` and add 1 for the first bus. Searching from both ends at once can shorten the search when the network is large. When stop numbers are huge, replace the table `at` with a hash map from stop to the list of buses through it.
>
> **Classic mistakes.** Marking buses is the step people forget, and without it the same route is walked again from each of its stops, which turns a linear search into a quadratic one. Counting stops instead of buses gives wrong numbers. Forgetting the `src == dst` case returns -1 instead of 0. Marking a stop when it is popped instead of when it is pushed lets the queue fill with copies.

<Quiz id="q3" />

## One search, one rule for the buses {#summary}

The fewest-buses problem is a shortest-path search in which a step is a ride, so the vertices are stops and the neighbours of a stop are all stops of all buses that pass through it. The brute force tries orderings of buses and grows like a factorial. BFS gets the answer in time proportional to the stops times the buses plus the total route length, because a stop is pushed once and a bus is boarded once. The table `at` answers "which buses stop here" without scanning routes, and the order of the queue makes the first value of every stop final.

To practise, write the version with buses as vertices, return the actual list of buses of a best plan by storing a parent for each stop, and compare each version with the brute force on random networks.

<Quiz id="q4" />
