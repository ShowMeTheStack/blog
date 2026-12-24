---
title: "Graph Traversal, Round 2, 5: Eulerian Itinerary"
slug: "graph-traversal-problems-5"
date: "2026-12-24"
updated: "2026-12-24"
description: "Find the alphabetically smallest trip that uses every one-way ticket exactly once. A depth-first walk over tickets that writes each city into the route when its tickets run out solves it in linear time after sorting."
tags: [data-structures, algorithms, interview-problems, graph-traversal, c]
series: "Data Structures and Algorithms"
series_order: 301
teaches: [lc332-reconstruct-itinerary]
mentions: [bfs, bfs-unweighted-shortest-paths, dfs-recursive, dfs-iterative]
prerequisites: [graph-traversal, euler-paths-and-bridges, graph-traversal-problems-4]
merged_from: []
---

Earlier chapters used [depth-first search](/graph-traversal#dfs) to visit every vertex once. The previous chapter, [evaluating ratios](/graph-traversal-problems-4), ran a search over a graph whose edges carried weights. This chapter keeps the depth-first walk and changes what is used up: the objects that may be used only once are the edges, and a vertex may be entered as often as it has edges leading into it. A trip that uses every edge exactly once is an Euler path, which the chapter [Euler paths and bridges](/euler-paths-and-bridges#directed) treats for directed graphs. Here the same walk is applied to an interview problem about airline tickets, and the answer must be the alphabetically smallest trip.

The chapter has one problem: the alphabetically smallest trip that uses every ticket once.

## One trip that uses every ticket, alphabetically first {#lc332}

Practise it on LeetCode: 332. Reconstruct Itinerary.

Suppose we hold some one-way plane tickets. Each ticket reads "from city A to city B", and cities are written as three-letter codes. We start at our home city and must fly every ticket exactly once, where each ticket starts in the city where the previous one landed. The same ticket may appear several times, and a trip that uses all tickets is promised to exist. Several such trips may exist; we must return the one that is smallest when the trip is read as a sequence of city codes and compared position by position.

In graph words, the cities are vertices and the tickets are directed edges. Parallel edges are allowed. The answer lists $n + 1$ cities for $n$ tickets.

Our example has 6 tickets and home city DEL:

| from | to |
|---|---|
| DEL | GOI |
| BOM | CCU |
| DEL | BOM |
| CCU | BOM |
| GOI | DEL |
| BOM | PNQ |

The answer is DEL, GOI, DEL, BOM, CCU, BOM, PNQ, which has 7 cities. The smallest ticket out of DEL goes to BOM, because BOM comes before GOI. A walk that always takes the smallest ticket then goes DEL, BOM, CCU, BOM, PNQ and is stuck at PNQ, because no ticket leaves PNQ. Two tickets, DEL to GOI and GOI to DEL, are still unused. The correct trip takes DEL to GOI first even though GOI is larger, since the part that ends at PNQ must come last.

### Brute force {#lc332-brute}

The direct approach is backtracking. At the current city, try every unused ticket that leaves it, smallest destination first. Take a ticket, continue from its destination, and if the remaining tickets cannot be completed, give the ticket back and try the next one. Because the choices are tried in increasing order, the first complete trip found is the smallest one.

On our example this search goes down DEL, BOM, CCU, BOM, PNQ, discovers that two tickets are unused, backs up through the whole path, and only then takes DEL to GOI. In the worst case it tries every order of the tickets. With 6 tickets there are $6! = 720$ orders, with 10 tickets already $10! = 3628800$, and with the 300 tickets that the problem allows the count is far beyond any computer. A dead end that is found late is explored again after every change made earlier in the trip.

<details><summary>Brute force program</summary>

```c title="itinerary_brute.c"
/* Brute force for the itinerary: try the tickets one
   by one by backtracking. From the current city try
   every unused ticket, smallest destination first;
   if the rest cannot be completed, take the ticket
   back and try the next one. The first complete
   trip found is the alphabetically smallest.
   Cost: up to n! orders. */
#include <stdio.h>
#include <string.h>

#define MAXE 20

static const char **bfrom, **bto;
static int bn, used[MAXE], order[MAXE];
static const char *broute[MAXE + 1];

static int later(int a, int b)
{
    return strcmp(bto[a], bto[b]) > 0;
}

/* sorted ticket indices by destination (stable) */
static void sort_tickets(void)
{
    int i, j, t;
    for (i = 0; i < bn; i++)
        order[i] = i;
    for (i = 1; i < bn; i++) {
        t = order[i];
        j = i;
        while (j > 0 && later(order[j - 1], t)) {
            order[j] = order[j - 1];
            j--;
        }
        order[j] = t;
    }
}

/* 1 if the unused tickets finish a trip from u */
static int go(const char *u, int k)
{
    int i, t;
    if (k == bn)
        return 1;
    for (i = 0; i < bn; i++) {
        t = order[i];
        if (used[t] || strcmp(bfrom[t], u) != 0)
            continue;
        used[t] = 1;
        broute[k + 1] = bto[t];
        if (go(bto[t], k + 1))
            return 1;
        used[t] = 0;
    }
    return 0;
}

/* 1 and out[0..n] filled if a trip exists, else 0 */
int itinerary_brute(const char *from[],
                    const char *to[], int n,
                    const char *start,
                    const char *out[])
{
    int i;
    bfrom = from; bto = to; bn = n;
    memset(used, 0, sizeof used);
    sort_tickets();
    broute[0] = start;
    if (!go(start, 0))
        return 0;
    for (i = 0; i <= n; i++)
        out[i] = broute[i];
    return 1;
}

int main(void)
{
    const char *from[6] = {"DEL", "BOM", "DEL",
                           "CCU", "GOI", "BOM"};
    const char *to[6] = {"GOI", "CCU", "BOM",
                         "BOM", "DEL", "PNQ"};
    const char *out[7];
    int i;
    if (itinerary_brute(from, to, 6, "DEL", out)) {
        printf("trip:");
        for (i = 0; i < 7; i++)
            printf(" %s", out[i]);
        printf("\n");
    }
    return 0;
}
```

```text output-of="itinerary_brute.c"
trip: DEL GOI DEL BOM CCU BOM PNQ
```

</details>

### The key observation {#lc332-idea}

The walk can only get stuck at a city that has no unused ticket leaving it. Since every other city on the trip has a ticket out, a city where we get stuck must be the last city of the trip. Its position in the final answer is therefore known at the moment we get stuck: the end of the route.

This suggests writing the route from the back. Follow the smallest unused ticket again and again. When a city has no unused ticket left, write it into the last free place of the route and step back one ticket, to the city we came from. That city may still have unused tickets, because we took only one of them. If it has, we continue the walk from there, and the tickets we use then form a loop that fits in front of the part already written. If it has none, it is written as well.

The route is the cities in the order in which they run out of tickets, read backwards. This is Hierholzer's algorithm from [Euler paths and bridges](/euler-paths-and-bridges#hierholzer), and it is a depth-first search over tickets in which a city is finished when its list of tickets is used up. Sorting each city's tickets by destination makes every choice the smallest possible one, so the trip that comes out is the alphabetically smallest. No ticket is ever given back, which is why the running time is linear in the number of tickets once the lists are sorted.

Why is a stuck city always the end of the trip? Count tickets at each city. A trip that uses every ticket leaves each city as often as it enters it, except that the home city has one more ticket out than in and the last city has one more in than out (when the trip is a closed tour, the home city is both). While the walk moves along unused tickets, every city it enters other than the last one has used one ticket more into it than out of it, so by this count there is still an unused ticket out of it, and only the last city of the trip can run out of tickets. Once the walk is stuck there, the cities that still have unused tickets form closed loops, because the counts stay balanced after the stuck city and the home city are removed. A loop hangs off a city already on the walk, which is why backing up to that city and walking the loop there splices it in at the right place.

The smallest-first rule is correct for the same reason. At every position the walk takes the smallest ticket whose remaining tickets can still be completed, and a dead end is simply delayed to the back of the route, so no smaller choice is ever skipped.

<Quiz id="q1" />

### The solution in C {#lc332-code}

The program keeps, for each city, a sorted list of destinations in `adj`, its length in `deg`, and a pointer `nxt` to the next unused ticket. The route has $n + 1$ places and is filled from the back with the counter `pos`. The helper functions turn a name into a number with `id_of`, compare two cities by name with `before`, and insert a destination into a sorted list with `add_ticket`. The recursive function `walk` carries the idea. Its loop takes the smallest unused ticket of `u`, which is `adj[u][nxt[u]]`, advances `nxt[u]` and calls `walk` on the destination, and after the loop it executes `route[--pos] = u`.

The pointer `nxt[u]` moves before the recursive call, so even when the search comes back to `u` later, that ticket is not taken a second time. When the loop ends, `u` has no unused ticket and is written at the back of the route. The excerpt below is the function that sets everything up and calls `walk`; the Full program box holds `walk`, the helpers and `main`.

```c id="lc332-core"
/* out[0..n] gets the n + 1 city names of the trip */
void itinerary(const char *from[], const char *to[],
               int n, const char *start,
               const char *out[])
{
    int i, s;
    nv = 0;
    memset(deg, 0, sizeof deg);
    memset(nxt, 0, sizeof nxt);
    s = id_of(start);
    for (i = 0; i < n; i++) {
        /* two statements: C leaves the order of argument evaluation open */
        int v = id_of(to[i]);
        add_ticket(id_of(from[i]), v);
    }
    pos = n + 1;
    walk(s);
    for (i = 0; i <= n; i++)
        out[i] = names[route[i]];
}
```

<details><summary>Full program</summary>

```c title="itinerary.c"
/* One trip that uses every ticket exactly once,
   starting at the home city; of all such trips the
   alphabetically smallest. Every ticket is a
   directed edge. Each city's tickets are sorted by
   destination; walk(u) follows the smallest unused
   ticket again and again, and a city is written into
   the route, from the back, when it has no unused
   ticket left (Hierholzer's walk). */
#include <stdio.h>
#include <string.h>

#define MAXV 12
#define MAXE 20

static const char *names[MAXV];
static int nv;
static int adj[MAXV][MAXE], deg[MAXV], nxt[MAXV];
static int route[MAXE + 1], pos;

static int id_of(const char *s)
{
    int i;
    for (i = 0; i < nv; i++)
        if (strcmp(names[i], s) == 0)
            return i;
    names[nv] = s;
    return nv++;
}

static int before(int a, int b)
{
    return strcmp(names[a], names[b]) < 0;
}

/* insert v into u's sorted list of destinations */
static void add_ticket(int u, int v)
{
    int i = deg[u];
    while (i > 0 && before(v, adj[u][i - 1])) {
        adj[u][i] = adj[u][i - 1];
        i--;
    }
    adj[u][i] = v;
    deg[u]++;
}

static void walk(int u)
{
    while (nxt[u] < deg[u]) {
        int v = adj[u][nxt[u]];
        nxt[u]++;
        walk(v);
    }
    route[--pos] = u;
}

/* out[0..n] gets the n + 1 city names of the trip */
void itinerary(const char *from[], const char *to[],
               int n, const char *start,
               const char *out[])
{
    int i, s;
    nv = 0;
    memset(deg, 0, sizeof deg);
    memset(nxt, 0, sizeof nxt);
    s = id_of(start);
    for (i = 0; i < n; i++) {
        /* two statements: C leaves the order of argument evaluation open */
        int v = id_of(to[i]);
        add_ticket(id_of(from[i]), v);
    }
    pos = n + 1;
    walk(s);
    for (i = 0; i <= n; i++)
        out[i] = names[route[i]];
}

int main(void)
{
    const char *from[6] = {"DEL", "BOM", "DEL",
                           "CCU", "GOI", "BOM"};
    const char *to[6] = {"GOI", "CCU", "BOM",
                         "BOM", "DEL", "PNQ"};
    const char *out[7];
    int i;
    itinerary(from, to, 6, "DEL", out);
    printf("trip:");
    for (i = 0; i < 7; i++)
        printf(" %s", out[i]);
    printf("\n");
    return 0;
}
```

</details>

```text id="lc332-out" output-of="itinerary.c"
trip: DEL GOI DEL BOM CCU BOM PNQ
```

In `itinerary`, the two `memset` calls clear the counts and pointers, and the home city is numbered first. Each ticket is inserted into the sorted list of its starting city. Then `pos` is set to $n + 1$, the single call `walk(s)` fills the route from the back, and the last loop turns city numbers back into names. The program prints the trip for our example.

<SeeLink src="verify/see/itinerary.c" output="lc332-out" label="Step through this in See" />

### Trace on our example {#lc332-trace}

The sorted lists are DEL with BOM and GOI, GOI with DEL, CCU with BOM, and BOM with CCU and PNQ, while PNQ has none. The route has 7 places, numbered 0 to 6, and `pos` starts at 7.

1. `walk(DEL)` takes the ticket DEL to BOM, the smallest of its two, and `nxt[DEL]` becomes 1.
2. `walk(BOM)` takes BOM to CCU, and `nxt[BOM]` becomes 1.
3. `walk(CCU)` takes CCU to BOM, and `nxt[CCU]` becomes 1.
4. The second `walk(BOM)` has only the ticket to PNQ left. It takes it, and `nxt[BOM]` becomes 2.
5. `walk(PNQ)` has no ticket, so PNQ is written at place 6. The route is now `. . . . . . PNQ`.
6. The second BOM has used all its tickets and goes to place 5, CCU goes to place 4, and the first BOM goes to place 3.
7. Back in the first `walk(DEL)`, the ticket DEL to GOI is still unused, so `nxt[DEL]` becomes 2 and `walk(GOI)` starts. It takes GOI to DEL, which starts a second `walk(DEL)`.
8. That second DEL has no ticket left. It is written at place 2, then GOI at place 1, and finally the first DEL at place 0.

The route reads DEL, GOI, DEL, BOM, CCU, BOM, PNQ. The dead end PNQ was met first and ended up last. The whole loop through BOM, CCU and BOM was walked before the ticket to GOI was used, and it still lands behind it in the route, because it was written first and the route fills from the back. At the end `pos` is 0, which shows that all 7 places are filled.

<Quiz id="q2" />

<details><summary>Trace of the run</summary>

```text id="lc332-trace" output-of="itinerary_trace.c"
5 cities, 6 tickets; sorted lists:
  DEL: BOM GOI
  GOI: DEL
  CCU: BOM
  BOM: CCU PNQ
  PNQ: (none)
pos = 7, route all empty
  walk(DEL): unused tickets BOM GOI
  take DEL -> BOM (nxt[DEL] = 1)
    walk(BOM): unused tickets CCU PNQ
    take BOM -> CCU (nxt[BOM] = 1)
      walk(CCU): unused tickets BOM
      take CCU -> BOM (nxt[CCU] = 1)
        walk(BOM): unused tickets PNQ
        take BOM -> PNQ (nxt[BOM] = 2)
          walk(PNQ): unused tickets none
          PNQ has no unused ticket: route[6] = PNQ, route [. . . . . . PNQ]
        BOM has no unused ticket: route[5] = BOM, route [. . . . . BOM PNQ]
      CCU has no unused ticket: route[4] = CCU, route [. . . . CCU BOM PNQ]
    BOM has no unused ticket: route[3] = BOM, route [. . . BOM CCU BOM PNQ]
  take DEL -> GOI (nxt[DEL] = 2)
    walk(GOI): unused tickets DEL
    take GOI -> DEL (nxt[GOI] = 1)
      walk(DEL): unused tickets none
      DEL has no unused ticket: route[2] = DEL, route [. . DEL BOM CCU BOM PNQ]
    GOI has no unused ticket: route[1] = GOI, route [. GOI DEL BOM CCU BOM PNQ]
  DEL has no unused ticket: route[0] = DEL, route [DEL GOI DEL BOM CCU BOM PNQ]
trip: DEL GOI DEL BOM CCU BOM PNQ
```

</details>

### Cost and edge cases {#lc332-cost}

**Time.** Building the lists inserts each of the $n$ tickets into a sorted list. With insertion, the worst case is a single city that has all tickets, which costs about $n^2$ steps in total, and for 300 tickets this is below $300^2 = 90000$. Sorting each list with a library sort would bring this down to $O(n \log n)$. The walk itself is linear: the pointer `nxt` only moves forward, so each of the $n$ tickets is taken once, and every call of `walk` ends with exactly one write, so there are $n + 1$ calls and $n + 1$ writes. The walk takes $O(n)$ time, and the whole algorithm takes $O(n \log n)$ with sorted lists. Compared with up to $n!$ orders for backtracking, this is the difference between impossible and instant.

**Space.** The lists, the pointers and the route use $O(n)$ memory. The recursion goes as deep as the trip is long, that is $n + 1$ calls, which is fine for 300 tickets. For many more tickets the same algorithm can use an explicit stack of cities, as in [Euler paths](/euler-paths-and-bridges#stack).

**Edge cases.**
- With no tickets the trip is the home city alone. The route has 1 place, and `walk` writes the home city there.
- With one ticket the trip is the two cities of that ticket.
- Repeated tickets are separate edges. For the tickets DEL to BOM, BOM to DEL and DEL to BOM, the trip is DEL, BOM, DEL, BOM, and a set of tickets would lose one of them.
- A closed tour such as DEL to BOM, BOM to CCU and CCU to DEL ends where it starts, giving DEL, BOM, CCU, DEL.
- Two loops from home are taken smaller first. With DEL to BOM, BOM to DEL, DEL to AMD and AMD to DEL, the trip is DEL, AMD, DEL, BOM, DEL.
- The home city need not be the alphabetically first or last. The trip may also end at a city that differs from home, as in the example, where it ends at PNQ.

<Quiz id="q3" />

> [!NOTE] Interview corner
> **Say aloud.** "Cities are vertices and tickets are directed edges, and I need an Euler path from the home city. I sort each city's tickets by destination. Then I walk the smallest unused ticket, and when a city has no unused ticket left I write it at the end of the route and back up. The route fills from the back. Each ticket is used once, so the walk is linear, and the sorting makes the whole cost $O(n \log n)$."
>
> **Follow-ups.**
> - Why does the plain greedy walk fail? It can enter a dead end while tickets are still unused. The three tickets DEL to BOM, DEL to GOI and GOI to DEL show it in the smallest case.
> - Why is the output the smallest trip? A smaller choice at an earlier position wins whenever the rest can still be completed, and Hierholzer's walk always completes.
> - When does a trip exist? Each city needs as many tickets out as in, except that the home city may have one more out and one city may have one more in, and the tickets must be connected. Both checks take linear time.
> - What if the promise fails? `pos` is not 0 at the end, or some city still has unused tickets, and the program can report that.
> - Can it avoid recursion? Yes, with an explicit stack of cities, as in the chapter on Euler paths.
>
> **Classic mistakes.**
> - Following the smallest ticket and never backing up.
> - Writing a city when it is entered instead of when its tickets run out, which gives a list that is not a trip.
> - Marking cities as visited instead of using up tickets, which forbids returning to a city that has tickets left.
> - Sorting the lists in the wrong direction, which gives the largest trip.
> - Advancing the pointer after the recursive call, so that the same ticket is taken twice.
> - Starting `pos` at $n$ instead of $n + 1$, since the trip has one more city than tickets.
> - Comparing city names with `==` instead of `strcmp`.

## Why the route is written backwards {#recap}

A trip that uses every ticket is an Euler path. A greedy walk along the smallest ticket gets stuck at the one city that is the end of the trip, and the part of the trip that it missed is a set of loops that can be spliced in earlier. Hierholzer's walk does this without any backtracking: each city is written into the route, from the back, when its tickets are used up. Sorting the lists by destination makes the result the alphabetically smallest trip, and every ticket is taken once, so the walk costs $O(n)$ after sorting.

<Quiz id="q4" />
