---
title: "Graph Traversal 2: Counting Friend Circles and Reaching All Rooms"
slug: "graph-traversal-problems-2"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two graph traversal problems: counting the friend circles in a friendship table with a depth-first search from every unseen person, and deciding whether the keys inside the rooms of a house open every room."
tags: [data-structures, algorithms, interview-problems, graph-traversal, c]
series: "Data Structures and Algorithms"
series_order: 123
teaches: [lc547-number-of-provinces, lc841-keys-and-rooms]
mentions: [bfs, bfs-unweighted-shortest-paths, dfs-recursive, dfs-iterative]
prerequisites: [graph-traversal, graph-traversal-problems-1]
merged_from: []
---

A graph traversal starts at one vertex and visits everything that can be reached from it, and a seen mark makes sure that no vertex is visited twice. The chapter on [graph traversal](/graph-traversal) covered [depth-first search](/graph-traversal#dfs), its version with an [explicit stack](/graph-traversal#dfs-iterative), and [connected components](/graph-traversal#components), which are counted by starting a new search from every vertex that is still unseen. The [previous problem chapter](/graph-traversal-problems-1) used a traversal to ask whether a path exists and to copy a network.

This chapter has two problems. The first counts the friend circles in a friendship table, which is the components count on an adjacency matrix. The second asks whether the keys lying in the rooms of a house open every room, which is a depth-first search driven by a stack of keys.

## How many friend circles? {#lc547}

Practise it on LeetCode: 547. Number of Provinces.

A group of $n$ people is numbered from 0 to $n - 1$. A table `m` has `m[i][j]` equal to 1 when persons `i` and `j` are friends and 0 otherwise. The table is symmetric, so `m[i][j]` equals `m[j][i]`, and every person counts as their own friend, so `m[i][i]` is 1. A friend of a friend belongs to the same circle, so a circle is a group in which everybody can reach everybody else through a chain of friends. How many separate circles are there?

Our example has 6 people. The friendships are 0 with 1, 1 with 4, and 2 with 3, and person 5 has no friends. The table is the one in the program below. The answer is 3 circles: persons 0, 1 and 4 form one, persons 2 and 3 form another, and person 5 is alone. Persons 0 and 4 are not friends, because `m[0][4]` is 0, but both are friends of person 1, so they are in the same circle.

### Brute force {#lc547-brute}

The direct method first works out, for every pair of persons `i` and `j`, whether `i` can reach `j` through some chain of friends. It starts from the table itself and then allows one more middle person `k` at a time: `i` reaches `j` when `i` reaches `k` and `k` reaches `j`. This needs three nested loops over $n$ persons, so it takes about $n^3$ steps. After that a circle is counted once, at its smallest person, which is a person who reaches nobody with a smaller number. For 1000 people the closure alone takes about a billion steps.

<details><summary>Brute force program</summary>

```c title="circles_brute.c"
#include <stdio.h>

#define MAXN 12

/* Brute force: first work out for every pair (i, j)
   whether i can reach j through any chain of friends
   (Warshall: allow one more middle person k at a time,
   n x n x n steps). Then a circle is counted once, at
   its smallest person: a person with no smaller
   person in the same circle. */
int circles_brute(int n, int m[][MAXN])
{
    int reach[MAXN][MAXN], i, j, k, count = 0;
    for (i = 0; i < n; i++)
        for (j = 0; j < n; j++)
            reach[i][j] = m[i][j] || i == j;
    for (k = 0; k < n; k++)
        for (i = 0; i < n; i++)
            for (j = 0; j < n; j++)
                if (reach[i][k] && reach[k][j])
                    reach[i][j] = 1;
    for (i = 0; i < n; i++) {
        for (j = 0; j < i; j++)
            if (reach[i][j])
                break;
        if (j == i)
            count++;
    }
    return count;
}

int main(void)
{
    int m[MAXN][MAXN] = {
        {1, 1, 0, 0, 0, 0},
        {1, 1, 0, 0, 1, 0},
        {0, 0, 1, 1, 0, 0},
        {0, 0, 1, 1, 0, 0},
        {0, 1, 0, 0, 1, 0},
        {0, 0, 0, 0, 0, 1}
    };
    printf("%d circles\n", circles_brute(6, m));
    return 0;
}
```

```text output-of="circles_brute.c"
3 circles
```

</details>

### The key observation {#lc547-idea}

A friendship table is an adjacency matrix, and a friend circle is a connected component of the graph in which the persons are vertices and the friendships are edges. The count of components needs no chains of pairs at all. Keep a `seen` array. Go through the persons in order, and whenever a person is not seen yet, a new circle has been found, so add 1 to the count and run a depth-first search that marks everybody reachable from that person. Everyone in the same circle is marked by that one search, so the persons met later in the loop who are already seen belong to circles that were counted before.

Each person is visited once, and the visit looks along that person's row of the table once, which gives the time bound derived in the cost section.

### The solution in C {#lc547-code}

The function `visit` is the depth-first search. It marks person `i` as seen and then goes along row `i` of the table, and for every friend `j` who is not seen yet it calls itself. The function `circles` is the counting loop shown below.

The loop clears `seen`, then tries every person in order. A person who is not seen starts a new circle: `visit` marks the whole circle and `count` goes up by one.

```c id="lc547-core"
/* m[i][j] is 1 if persons i and j are friends
   (m[i][j] == m[j][i], m[i][i] == 1). Counts the
   separate circles: groups in which everybody is
   reachable from everybody through friends. */
int circles(int n, int m[][MAXN])
{
    int seen[MAXN], i, count = 0;
    for (i = 0; i < n; i++)
        seen[i] = 0;
    for (i = 0; i < n; i++)
        if (!seen[i]) {
            visit(n, m, seen, i);
            count++;
        }
    return count;
}
```

<details><summary>Full program</summary>

```c title="circles.c"
#include <stdio.h>

#define MAXN 12

/* Marks person i and everyone who can be reached
   from i through friendships. */
static void visit(int n, int m[][MAXN],
                  int seen[], int i)
{
    int j;
    seen[i] = 1;
    for (j = 0; j < n; j++)
        if (m[i][j] && !seen[j])
            visit(n, m, seen, j);
}

/* m[i][j] is 1 if persons i and j are friends
   (m[i][j] == m[j][i], m[i][i] == 1). Counts the
   separate circles: groups in which everybody is
   reachable from everybody through friends. */
int circles(int n, int m[][MAXN])
{
    int seen[MAXN], i, count = 0;
    for (i = 0; i < n; i++)
        seen[i] = 0;
    for (i = 0; i < n; i++)
        if (!seen[i]) {
            visit(n, m, seen, i);
            count++;
        }
    return count;
}

int main(void)
{
    int m[MAXN][MAXN] = {
        {1, 1, 0, 0, 0, 0},
        {1, 1, 0, 0, 1, 0},
        {0, 0, 1, 1, 0, 0},
        {0, 0, 1, 1, 0, 0},
        {0, 1, 0, 0, 1, 0},
        {0, 0, 0, 0, 0, 1}
    };
    printf("%d circles\n", circles(6, m));
    return 0;
}
```

</details>

```text id="lc547-out" output-of="circles.c"
3 circles
```

<SeeLink src="verify/see/circles.c" output="lc547-out" label="Step through this in See" />

### Trace on our example {#lc547-trace}

The trace follows the program on the example table. Person 0 is not seen, so the count becomes 1 and `visit(0)` starts. Row 0 has a friend at column 1, who is not seen, so the search goes into person 1. Row 1 has a friend at column 0, who is already seen, and a friend at column 4, who is new, so the search goes into person 4. Row 4 contains person 1, who is already seen, and nobody new, so person 4 returns, then person 1 returns, and person 0 finishes its row without finding anybody new. One search has marked persons 0, 1 and 4.

The loop moves on. Person 1 is seen and is skipped. Person 2 is not seen, so the count becomes 2, and `visit(2)` goes into person 3, whose row leads back only to person 2. Persons 3 and 4 are seen and are skipped. Person 5 is not seen, so the count becomes 3, and the visit of person 5 finds no friend besides itself. The loop ends with the answer 3.

<details><summary>Trace of the run</summary>

```text id="lc547-trace" output-of="circles_trace.c"
person 0: seen = 0, new circle, count = 1
  visit(0): seen[0] = 1
    j = 1: m[0][1] = 1, not seen, go
    visit(1): seen[1] = 1
      j = 0: m[1][0] = 1, already seen
      j = 2: m[1][2] = 0
      j = 3: m[1][3] = 0
      j = 4: m[1][4] = 1, not seen, go
      visit(4): seen[4] = 1
        j = 0: m[4][0] = 0
        j = 1: m[4][1] = 1, already seen
        j = 2: m[4][2] = 0
        j = 3: m[4][3] = 0
        j = 5: m[4][5] = 0
      j = 5: m[1][5] = 0
    j = 2: m[0][2] = 0
    j = 3: m[0][3] = 0
    j = 4: m[0][4] = 0
    j = 5: m[0][5] = 0
person 1: seen = 1, skip
person 2: seen = 0, new circle, count = 2
  visit(2): seen[2] = 1
    j = 0: m[2][0] = 0
    j = 1: m[2][1] = 0
    j = 3: m[2][3] = 1, not seen, go
    visit(3): seen[3] = 1
      j = 0: m[3][0] = 0
      j = 1: m[3][1] = 0
      j = 2: m[3][2] = 1, already seen
      j = 4: m[3][4] = 0
      j = 5: m[3][5] = 0
    j = 4: m[2][4] = 0
    j = 5: m[2][5] = 0
person 3: seen = 1, skip
person 4: seen = 1, skip
person 5: seen = 0, new circle, count = 3
  visit(5): seen[5] = 1
    j = 0: m[5][0] = 0
    j = 1: m[5][1] = 0
    j = 2: m[5][2] = 0
    j = 3: m[5][3] = 0
    j = 4: m[5][4] = 0
answer 3 circles
```

</details>

### Cost and edge cases {#lc547-cost}

The loop starts a search only at a person who is not seen, and `visit` is called once for each person, because it sets `seen[i]` before it does anything else and is called only for a person who is not yet seen. A call scans one row of $n$ entries. In total the time is $n$ calls times $n$ entries each, which is $\Theta(n^2)$, and the brute force with its three nested loops takes $\Theta(n^3)$. The extra space is the `seen` array of $n$ entries plus the recursion, whose depth is at most $n$, so it is $\Theta(n)$. If the friendships are stored as lists of neighbours instead of a table, the same search takes $\Theta(n + e)$ time for $e$ friendships.

Edge cases:

- No people at all: the loop does not run, and the answer is 0.
- One person: the table is just the single entry 1, and the answer is 1.
- Nobody has any friend: every person is a circle of their own, so the answer is $n$.
- Everybody is friends with everybody: one search marks everybody, and the answer is 1.
- A long chain of friends, such as 0 with 1, 1 with 2, and so on: the recursion goes as deep as $n$ calls, which is harmless for a table of this size and worth a mention for a very large input.

> [!NOTE] Interview corner
> **What to say aloud.** "The table is an adjacency matrix and a circle is a connected component. I keep a `seen` array, and for every person who is not seen I add one to the count and run a depth-first search that marks the whole circle. Every person is visited once and a visit scans one row, so the time is $O(n^2)$ with a matrix and $O(n + e)$ with adjacency lists. The space is $O(n)$."
>
> **Usual follow-ups.** How many new friendships are needed to join everybody into one circle? The answer is the number of circles minus 1. What is the size of the biggest circle? Let `visit` return the number of persons it marked. Can this be done without recursion? Yes, with an explicit stack or a queue. Disjoint sets give the same count when friendships arrive one at a time.
>
> **Classic mistakes.** Counting the entries equal to 1 instead of the groups. Starting a search without checking `seen`, which loops forever on the symmetric table. Forgetting that the table is symmetric and the diagonal is 1, so a person is always their own friend.

<Quiz id="q1" />

<Quiz id="q2" />

## Can every room be opened? {#lc841}

Practise it on LeetCode: 841. Keys and Rooms.

A house has $n$ rooms numbered from 0 to $n - 1$. Room 0 is open and every other room is locked. Some keys lie inside each room, and a key with the number $k$ opens room $k$. A room may hold no key, several keys, the same key twice, or the key of a room that is already open. You start in room 0 and pick up every key you find, and with a key you can enter its room and pick up the keys there. Can every room be opened? The answer is 1 for yes and 0 for no.

Our first house has 5 rooms. Room 0 holds the keys 1 and 3, room 1 holds the key 2, room 2 holds nothing, room 3 holds the keys 4 and 1, and room 4 holds nothing. The answer is 1, because all 5 rooms can be opened. The second house has 6 rooms. Room 0 holds the key 2, room 1 holds the keys 3 and 4, room 2 holds the key 5, room 3 holds nothing, room 4 holds the key 1, and room 5 holds the key 0. The answer is 0. Only rooms 0, 2 and 5 can be opened: the key of room 1 lies in room 4 and the key of room 4 lies in room 1, so no walk from room 0 ever reaches either of them.

### Brute force {#lc841-brute}

The direct method sweeps through all rooms again and again. In a sweep it looks at every room that is already open and opens every room whose key lies there. It stops when a whole sweep opens nothing new, and then it counts the open rooms. A sweep looks at every room and every key once, so with $K$ keys in the whole house it costs about $n + K$ steps. In the worst case each sweep opens only one more room. That happens when room 0 holds the key to room $n - 1$, which holds the key to room $n - 2$, and so on, because the rooms are swept in increasing order. Then $n$ sweeps are needed and the total is about $n(n + K)$ steps, which is about $10^{10}$ for $10^5$ rooms.

<details><summary>Brute force program</summary>

```c title="all_rooms_brute.c"
#include <stdio.h>

#define MAXN 12
#define MAXK 6

/* Brute force: sweep through every open room again and
   again, opening whatever its keys open, until a whole
   sweep opens nothing new. A sweep looks at every key
   once (n rooms + K keys), and in the worst case every
   sweep opens just one more room: n sweeps. */
int all_rooms_brute(int n, int keys[][MAXK], int nk[])
{
    int open[MAXN], r, i, changed, opened;
    for (r = 0; r < n; r++)
        open[r] = 0;
    open[0] = 1;
    do {
        changed = 0;
        for (r = 0; r < n; r++)
            if (open[r])
                for (i = 0; i < nk[r]; i++)
                    if (!open[keys[r][i]]) {
                        open[keys[r][i]] = 1;
                        changed = 1;
                    }
    } while (changed);
    opened = 0;
    for (r = 0; r < n; r++)
        opened += open[r];
    return opened == n;
}

int main(void)
{
    int keys[MAXN][MAXK] = {{1, 3}, {2}, {0}, {4, 1}, {0}};
    int nk[MAXN] = {2, 1, 0, 2, 0};
    int keys2[MAXN][MAXK] = {{2}, {3, 4}, {5}, {0}, {1}, {0}};
    int nk2[MAXN] = {1, 2, 1, 0, 1, 1};
    printf("first house: %d\n", all_rooms_brute(5, keys, nk));
    printf("second house: %d\n", all_rooms_brute(6, keys2, nk2));
    return 0;
}
```

```text output-of="all_rooms_brute.c"
first house: 1
second house: 0
```

</details>

### The key observation {#lc841-idea}

Think of the rooms as vertices. A key is an arrow from the room where it lies to the room it opens, so the house is a directed graph, and the question is whether every vertex can be reached from vertex 0. That is one traversal from room 0 followed by a count of the rooms reached.

No repeated sweeps are needed. Keep the keys that have been picked up but not used yet in a pocket, which is a stack. Take a key out of the pocket. If its room is still locked, open the room, count it, and put all the keys found there into the pocket. If the room is already open, the key is a spare and is thrown away. When the pocket is empty, nothing more can be opened. Every room is opened at most once and every key goes into the pocket at most once, so the work is proportional to the number of rooms plus the number of keys.

### The solution in C {#lc841-code}

The function keeps `open[r]` equal to 1 for every room that has been entered, a `pocket` array used as a stack with `top` as its size, and `opened`, the number of rooms entered so far. Room 0 starts the count with `opened` equal to 1, because it is open without a key. The first block sets up the arrays and puts the keys of room 0 into the pocket.

```c id="lc841-core-a"
/* Room 0 is open, every other room is locked. keys[r]
   holds the nk[r] keys lying in room r, and key k
   opens room k. You start in room 0 and pick up every
   key you find. Can every room be opened? 1 or 0.
   pocket is a stack of the keys picked up but not
   used yet. */
int all_rooms(int n, int keys[][MAXK], int nk[])
{
    int open[MAXN], pocket[MAXN * MAXK];
    int top = 0, opened = 1, r, i;
    for (r = 0; r < n; r++)
        open[r] = 0;
    open[0] = 1;
    for (i = 0; i < nk[0]; i++)
        pocket[top++] = keys[0][i];
```

The second block is the loop. It takes the top key out of the pocket. If the room is locked, the room is marked, counted, and its keys are pushed. The function finally compares `opened` with `n`.

```c id="lc841-core-b"
    while (top > 0) {
        r = pocket[--top];
        if (!open[r]) {
            open[r] = 1;
            opened++;
            for (i = 0; i < nk[r]; i++)
                pocket[top++] = keys[r][i];
        }
    }
    return opened == n;
}
```

<details><summary>Full program</summary>

```c title="all_rooms.c"
#include <stdio.h>

#define MAXN 12   /* rooms 0..n-1 */
#define MAXK 6    /* at most 6 keys lying in one room */

/* Room 0 is open, every other room is locked. keys[r]
   holds the nk[r] keys lying in room r, and key k
   opens room k. You start in room 0 and pick up every
   key you find. Can every room be opened? 1 or 0.
   pocket is a stack of the keys picked up but not
   used yet. */
int all_rooms(int n, int keys[][MAXK], int nk[])
{
    int open[MAXN], pocket[MAXN * MAXK];
    int top = 0, opened = 1, r, i;
    for (r = 0; r < n; r++)
        open[r] = 0;
    open[0] = 1;
    for (i = 0; i < nk[0]; i++)
        pocket[top++] = keys[0][i];
    while (top > 0) {
        r = pocket[--top];
        if (!open[r]) {
            open[r] = 1;
            opened++;
            for (i = 0; i < nk[r]; i++)
                pocket[top++] = keys[r][i];
        }
    }
    return opened == n;
}

int main(void)
{
    /* first house: 5 rooms */
    int keys[MAXN][MAXK] = {{1, 3}, {2}, {0}, {4, 1}, {0}};
    int nk[MAXN] = {2, 1, 0, 2, 0};
    /* second house: 6 rooms */
    int keys2[MAXN][MAXK] = {{2}, {3, 4}, {5}, {0}, {1}, {0}};
    int nk2[MAXN] = {1, 2, 1, 0, 1, 1};
    printf("first house: %d\n", all_rooms(5, keys, nk));
    printf("second house: %d\n", all_rooms(6, keys2, nk2));
    return 0;
}
```

</details>

```text id="lc841-out" output-of="all_rooms.c"
first house: 1
second house: 0
```

<SeeLink src="verify/see/all_rooms.c" output="lc841-out" label="Step through this in See" />

### Trace on our example {#lc841-trace}

The trace of the first house starts with room 0 open, `opened` equal to 1 and the pocket holding the keys 1 and 3. A stack gives back the key put in last, so key 3 comes out first. Room 3 is locked, so it is opened, `opened` becomes 2, and its keys 4 and 1 go into the pocket, which now holds 1, 4 and 1. The top is 1, so room 1 is opened, `opened` becomes 3, and the key 2 is pushed. Key 2 opens room 2, which holds nothing, and `opened` becomes 4. Key 4 opens room 4, and `opened` becomes 5. The last key in the pocket is the spare copy of key 1. Room 1 is already open, so the key is dropped. The pocket is empty, `opened` is 5 and `n` is 5, so the answer is 1.

In the second house the pocket starts with the key 2. Key 2 opens room 2 and `opened` becomes 2, and the key 5 from that room opens room 5 and makes `opened` 3. Room 5 holds the key 0, and room 0 is already open, so that key is dropped. The pocket is empty with `opened` equal to 3 and `n` equal to 6, so the answer is 0.

<details><summary>Trace of the run</summary>

```text id="lc841-trace" output-of="all_rooms_trace.c"
first house: room 0 [1 3], room 1 [2], room 2 [], room 3 [4 1], room 4 []
room 0 is open, opened = 1, its keys go into the pocket: pocket [1 3]
take key 3 out of the pocket: room 3 is locked, open it, opened = 2, keys inside: 4 1
  open [1 0 0 1 0], pocket [1 4 1]
take key 1 out of the pocket: room 1 is locked, open it, opened = 3, keys inside: 2
  open [1 1 0 1 0], pocket [1 4 2]
take key 2 out of the pocket: room 2 is locked, open it, opened = 4, no keys inside
  open [1 1 1 1 0], pocket [1 4]
take key 4 out of the pocket: room 4 is locked, open it, opened = 5, no keys inside
  open [1 1 1 1 1], pocket [1]
take key 1 out of the pocket: room 1 is already open, drop the key
  open [1 1 1 1 1], pocket []
pocket empty: opened = 5 of 5 rooms, answer 1
--- second house: room 0 [2], room 1 [3 4], room 2 [5], room 3 [], room 4 [1], room 5 [0]
room 0 is open, opened = 1, its keys go into the pocket: pocket [2]
take key 2 out of the pocket: room 2 is locked, open it, opened = 2, keys inside: 5
  open [1 0 1 0 0 0], pocket [5]
take key 5 out of the pocket: room 5 is locked, open it, opened = 3, keys inside: 0
  open [1 0 1 0 0 1], pocket [0]
take key 0 out of the pocket: room 0 is already open, drop the key
  open [1 0 1 0 0 1], pocket []
pocket empty: opened = 3 of 6 rooms, answer 0
```

</details>

<Quiz id="q3" />

### Cost and edge cases {#lc841-cost}

Every room is opened at most once, because `open[r]` is checked before a room is entered. A room's keys are pushed only when the room is opened, so every key goes into the pocket at most once and comes out once. With $K$ keys in the whole house the loop runs at most $K$ times plus the initial pushes, so the time is $\Theta(n + K)$. In the graph view that is $\Theta(V + E)$ with the rooms as vertices and the keys as arrows. The space is the `open` array and the pocket, which holds at most $K$ keys, so it is $\Theta(n + K)$. The brute force takes $\Theta(n(n + K))$. The stack is an array, so there is no recursion, and a house with $10^5$ rooms in one long chain does not overflow the call stack.

Edge cases:

- One room and no key: `opened` starts at 1, equals `n`, and the answer is 1.
- Several rooms and no key anywhere: `opened` stays at 1, so the answer is 0.
- Room 0 holds only its own key: the key is dropped, and the answer is 0 when other rooms exist.
- The same key twice: the second copy comes out of the pocket after the room is open and is dropped.
- Keys that lead backwards, such as room 0 holding the key of room 3, room 3 the key of room 2, and room 2 the key of room 1: the rooms open in the order 3, 2, 1, and the answer is 1, although the brute force needs one sweep per room.
- A locked loop: two rooms that hold each other's keys, with no key to either outside, stay locked.

> [!NOTE] Interview corner
> **What to say aloud.** "A key is an arrow from the room where it lies to the room it opens, and the question is whether every room is reachable from room 0. I use a depth-first search with a stack of keys that are not yet used. A key to a room that is already open is thrown away. Every room is opened once and every key is handled once, so the time is $O(n + K)$ and the space is $O(n + K)$, with no recursion."
>
> **Usual follow-ups.** Which rooms stay locked? Those with `open[r]` equal to 0 at the end. Can a queue be used instead of a stack? Yes, a breadth-first search opens the same rooms in a different order. Can it be written recursively? Yes, with a `visit(r)` like the one in the first problem, but a long chain of rooms makes the recursion deep. What if the keys are names and not numbers from 0 to $n - 1$? Then `open` becomes a hash table.
>
> **Classic mistakes.** Counting keys, or rooms that hold keys, instead of rooms opened. Forgetting that room 0 is open without a key, so `opened` starts at 1 and `open[0]` is set before the loop. Marking a room open when its key is picked up and then pushing its keys again when the same key shows up twice. Sweeping the rooms again and again and calling it linear.

<Quiz id="q4" />

<Quiz id="q5" />

## Two traversals, one pattern {#summary}

Both problems ask what a traversal from a few starting points can reach. Counting friend circles starts a depth-first search from every person who is not seen yet and counts the searches, and the table costs $\Theta(n^2)$ because every row is scanned once. Opening the rooms starts from room 0 only, keeps the unused keys on a stack, and compares the number of rooms opened with $n$, which costs $\Theta(n + K)$. In both problems the `seen` or `open` array is what keeps every vertex from being handled twice.

As an exercise, add to the second house a key to room 1 inside room 5, and predict the answer before running the program. Then write `all_rooms` with a queue and compare the order in which the rooms open.
