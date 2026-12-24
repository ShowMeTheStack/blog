---
title: "Union-Find 2: Cables Needed to Connect All and Stones Removable by Shared Lines"
slug: "union-find-problems-2"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two union-find problems solved with the same count of groups: the fewest cable moves that connect every computer, and the most stones that can be removed from a board when each needs a partner in its row or column."
tags: [data-structures, algorithms, interview-problems, union-find, c]
series: "Data Structures and Algorithms"
series_order: 131
teaches: [lc1319-number-of-operations-to-make-network-connected, lc947-most-stones-removed-with-same-row-or-column]
mentions: [union-by-rank]
prerequisites: [union-find, union-find-problems-1]
merged_from: []
---

Union-find keeps a collection of groups and answers two questions quickly: which group an element belongs to, and what happens when two groups merge. The [union-find chapter](/union-find) built it from parent pointers, [union by rank](/union-find#union-by-rank) and [path compression](/union-find#path-compression), and [the previous problem chapter](/union-find-problems-1) used the fact that a join between two members of the same group closes a loop. This chapter uses that fact again, together with a running count of groups.

The version of union-find in both programs keeps a `parent` array and a `size` array. `find` walks up to the leader and halves the path as it goes, which has the same effect as compression. `unite` hangs the smaller group under the larger one and returns 1 when two groups were really joined and 0 when both elements were already together. The count of groups starts at the number of elements and drops by one for every successful `unite`. Both problems below are answered from that count.

The first problem asks how many cables must be moved to connect a network. The second asks how many stones can be removed from a board. Neither mentions groups, and recognising where the groups hide is the main skill.

## The fewest cables to move {#lc1319}

Practise it on LeetCode: 1319. Number of Operations to Make Network Connected.

A network has $n$ computers numbered $0$ to $n - 1$ and $m$ cables, each joining two computers. One move unplugs a cable and plugs it in between any two computers. What is the smallest number of moves after which every computer can reach every other one, possibly through other computers? If no number of moves is enough, the answer is -1.

Our example has 6 computers and 5 cables: 0-1, 1-2, 2-0, 0-3 and 1-3. Computers 0, 1, 2 and 3 already form one group, and computers 4 and 5 are alone, so there are 3 groups. The group of four needs only 3 cables to hold together, so 2 of its 5 cables are spare. Moving one spare cable to computer 4 and the other to computer 5 connects everything, so the answer is 2. A second network has the same 6 computers but only 3 cables: 0-1, 1-2 and 3-4. Connecting 6 computers takes at least 5 cables, so the answer is -1.

### Brute force {#lc1319-brute}

The direct approach simulates the moves. In each round, label the groups with a depth-first search and stop if only one is left. Otherwise look for a spare cable: remove each cable in turn and search from one of its ends to see whether the other end is still reached. If no cable passes this test the answer is -1. Otherwise unplug that cable and plug it between computer 0 and a computer of another group, and count one move.

A round costs a search for every cable, and each search walks the whole cable list for every computer it visits, which is about $n \cdot m$ steps. With up to $n$ rounds the total is of order $n^2 m^2$. For a network of 100000 computers this is hopeless. The program is kept here for comparison and for checking the fast solution.

<details><summary>Brute force program</summary>

```c title="cables_brute.c"
/* cables_brute.c: simulate the moves. Each round: recount the groups with a DFS, find a cable
   whose two ends stay connected without it (a spare), unplug it and plug it in between two
   groups. Repeat until one group is left or no spare cable exists. */
#include <stdio.h>

#define MAXV 64
#define MAXM 1024

static int e[MAXM][2];
static int seen[MAXV];
static int group[MAXV];

/* DFS from v over every cable except cable skip, marking seen[] */
static void walk(int v, int m, int skip)
{
    int k;
    seen[v] = 1;
    for (k = 0; k < m; k++) {
        if (k == skip)
            continue;
        if (e[k][0] == v && !seen[e[k][1]])
            walk(e[k][1], m, skip);
        if (e[k][1] == v && !seen[e[k][0]])
            walk(e[k][0], m, skip);
    }
}

static int connected(int a, int b, int m, int skip, int n)
{
    int i;
    for (i = 0; i < n; i++)
        seen[i] = 0;
    walk(a, m, skip);
    return seen[b];
}

/* labels every computer with its group number, returns the number of groups */
static int count_groups(int m, int n)
{
    int i, j, g = 0;
    for (i = 0; i < n; i++)
        group[i] = -1;
    for (i = 0; i < n; i++) {
        if (group[i] != -1)
            continue;
        for (j = 0; j < n; j++)
            seen[j] = 0;
        walk(i, m, -1);
        for (j = 0; j < n; j++)
            if (seen[j])
                group[j] = g;
        g++;
    }
    return g;
}

int cables_needed_brute(int c[][2], int m, int n)
{
    int i, k, spare, v, moves = 0;
    for (i = 0; i < m; i++) {
        e[i][0] = c[i][0];
        e[i][1] = c[i][1];
    }
    for (;;) {
        if (count_groups(m, n) == 1)
            return moves;
        spare = -1;                     /* a cable whose ends stay connected without it */
        for (k = 0; k < m && spare < 0; k++)
            if (connected(e[k][0], e[k][1], m, k, n))
                spare = k;
        if (spare < 0)
            return -1;
        v = 0;                          /* replug it: computer 0 to the first other group */
        while (group[v] == group[0])
            v++;
        e[spare][0] = 0;
        e[spare][1] = v;
        moves++;
    }
}

int main(void)
{
    int c[][2] = {{0, 1}, {1, 2}, {2, 0}, {0, 3}, {1, 3}};
    int d[][2] = {{0, 1}, {1, 2}, {3, 4}};
    printf("6 computers, 5 cables: %d move(s)\n", cables_needed_brute(c, 5, 6));
    printf("6 computers, 3 cables: %d\n", cables_needed_brute(d, 3, 6));
    return 0;
}
```

```text output-of="cables_brute.c"
6 computers, 5 cables: 2 move(s)
6 computers, 3 cables: -1
```

</details>

### The key observation {#lc1319-idea}

A cable does one of two things when it is added to a network. It connects two different groups, or both of its ends already lie in the same group. A cable of the second kind is spare: removing it changes nothing about who can reach whom, so it can be unplugged and used anywhere.

Joining $g$ groups into one needs exactly $g - 1$ cables, because each cable can merge at most one pair of groups. So the answer is $g - 1$ whenever there are at least $g - 1$ spare cables, and -1 otherwise. Union-find delivers both numbers in one pass over the cables. Feed the cables in one by one, subtract 1 from the group count each time `unite` succeeds, and add 1 to the spare count each time it fails.

<Quiz id="q1" />

### The solution in C {#lc1319-code}

The two counters are `groups`, which starts at $n$, and `spare`, which starts at 0. The first loop makes every computer its own leader. The second loop calls `unite` for each cable and updates one of the counters. The final test says that there are too few spare cables when `spare` is less than `groups - 1`, and otherwise `groups - 1` moves suffice. The `find` and `unite` functions it calls are the ones described in the opener, and they appear in the full program below.

```c id="lc1319-core"
/* c[i] = {a, b}: a cable between computers a and
   b (0 .. n-1). Returns the fewest moves that
   connect all n computers, or -1 if none can. */
int cables_needed(int c[][2], int m, int n)
{
    int i, groups = n, spare = 0;
    for (i = 0; i < n; i++) {
        parent[i] = i;
        size[i] = 1;
    }
    for (i = 0; i < m; i++) {
        if (unite(c[i][0], c[i][1]))
            groups--;       /* joined 2 groups */
        else
            spare++;        /* a spare cable */
    }
    if (spare < groups - 1)
        return -1;
    return groups - 1;  /* 1 spare per extra group */
}
```

<details><summary>Full program</summary>

```c title="cables.c"
/* cables.c: the fewest cables to move so that
   every computer is connected. Union-find. */
#include <stdio.h>

#define MAXV 100000

static int parent[MAXV];  /* parent[x] == x: a leader */
static int size[MAXV];    /* group size, at the leader */

/* the leader of x; halves the path */
static int find(int x)
{
    while (parent[x] != x) {
        parent[x] = parent[parent[x]];
        x = parent[x];
    }
    return x;
}

/* 1 if two groups were joined, 0 if a and b
   were already together */
static int unite(int a, int b)
{
    int ra = find(a), rb = find(b), t;
    if (ra == rb)
        return 0;
    if (size[ra] < size[rb]) {  /* smaller under */
        t = ra;                 /* the bigger */
        ra = rb;
        rb = t;
    }
    parent[rb] = ra;
    size[ra] += size[rb];
    return 1;
}

/* c[i] = {a, b}: a cable between computers a and
   b (0 .. n-1). Returns the fewest moves that
   connect all n computers, or -1 if none can. */
int cables_needed(int c[][2], int m, int n)
{
    int i, groups = n, spare = 0;
    for (i = 0; i < n; i++) {
        parent[i] = i;
        size[i] = 1;
    }
    for (i = 0; i < m; i++) {
        if (unite(c[i][0], c[i][1]))
            groups--;       /* joined 2 groups */
        else
            spare++;        /* a spare cable */
    }
    if (spare < groups - 1)
        return -1;
    return groups - 1;  /* 1 spare per extra group */
}

int main(void)
{
    int c[][2] = {{0, 1}, {1, 2}, {2, 0}, {0, 3}, {1, 3}};
    int d[][2] = {{0, 1}, {1, 2}, {3, 4}};
    printf("6 computers, 5 cables: %d move(s)\n", cables_needed(c, 5, 6));
    printf("6 computers, 3 cables: %d\n", cables_needed(d, 3, 6));
    return 0;
}
```

</details>

```text id="lc1319-out" output-of="cables.c"
6 computers, 5 cables: 2 move(s)
6 computers, 3 cables: -1
```

<SeeLink src="verify/see/cables.c" output="lc1319-out" label="Step through this in See" />

### Trace on our example {#lc1319-trace}

For the first network the loop runs through the five cables. Cables 0-1 and 1-2 join groups, so `groups` falls from 6 to 4 and the leader of the group is computer 0. Cable 2-0 finds leader 0 at both ends, so it is spare and `spare` becomes 1. Cable 0-3 joins computer 3 to the group, and `groups` becomes 3. Cable 1-3 finds leader 0 at both ends and `spare` becomes 2. At the end 3 groups and 2 spare cables remain. Since 2 is at least $3 - 1$, the answer is $3 - 1 = 2$.

In the second network the cables 0-1, 1-2 and 3-4 all join groups, leaving 3 groups and no spare cable. The test needs 2 spare cables and finds none, so the function returns -1.

<details><summary>Trace of the run</summary>

```text id="lc1319-trace" output-of="cables_trace.c"
example 1: 6 computers, 5 cables
start:       parent [0 1 2 3 4 5] size [1 1 1 1 1 1] groups 6 spare 0
cable 0 (0,1): find(0)=0 find(1)=1 -> join, leader 0, groups 5
       parent [0 0 2 3 4 5] size [2 1 1 1 1 1] groups 5 spare 0
cable 1 (1,2): find(1)=0 find(2)=2 -> join, leader 0, groups 4
       parent [0 0 0 3 4 5] size [3 1 1 1 1 1] groups 4 spare 0
cable 2 (2,0): find(2)=0 find(0)=0 -> same leader, spare cable, spare 1
       parent [0 0 0 3 4 5] size [3 1 1 1 1 1] groups 4 spare 1
cable 3 (0,3): find(0)=0 find(3)=3 -> join, leader 0, groups 3
       parent [0 0 0 0 4 5] size [4 1 1 1 1 1] groups 3 spare 1
cable 4 (1,3): find(1)=0 find(3)=0 -> same leader, spare cable, spare 2
       parent [0 0 0 0 4 5] size [4 1 1 1 1 1] groups 3 spare 2
groups 3, spare 2 >= 2: answer 2 move(s)
example 2: 6 computers, 3 cables
start:       parent [0 1 2 3 4 5] size [1 1 1 1 1 1] groups 6 spare 0
cable 0 (0,1): find(0)=0 find(1)=1 -> join, leader 0, groups 5
       parent [0 0 2 3 4 5] size [2 1 1 1 1 1] groups 5 spare 0
cable 1 (1,2): find(1)=0 find(2)=2 -> join, leader 0, groups 4
       parent [0 0 0 3 4 5] size [3 1 1 1 1 1] groups 4 spare 0
cable 2 (3,4): find(3)=3 find(4)=4 -> join, leader 3, groups 3
       parent [0 0 0 3 3 5] size [3 1 1 2 1 1] groups 3 spare 0
groups 3 need 2 spare cable(s), only 0: answer -1
```

</details>

### Cost and edge cases {#lc1319-cost}

Each cable causes two calls to `find` and at most one merge. With union by size a tree is never taller than $\log_2 n$, and path halving flattens the trees further, so the average cost of a `find` is the inverse Ackermann function of $n$, which stays below any constant a real input can reach. The total time is $O((n + m)\,\alpha(n))$, in practice $O(n + m)$. The two arrays of length $n$ give $O(n)$ space. The brute force needed about $n^2 m^2$ steps, so the gap is enormous. A depth-first search that counts groups also runs in $O(n + m)$ but needs the whole cable list up front, while the union-find loop can take cables one at a time.

The group count and the spare count are related. Every cable is either a join or a spare, so $\text{spare} = m - (n - \text{groups})$. The condition $\text{spare} \ge \text{groups} - 1$ then simplifies to $m \ge n - 1$. Many solutions test that single inequality first and count groups afterwards. The code here keeps both counters visible.

The edge cases:

- One computer and no cable needs 0 moves, because nothing has to be connected.
- A network that is already connected, such as a chain of 4 computers with 3 cables, needs 0 moves.
- A triangle on 3 computers plus one lonely computer has 4 computers and 3 cables. Here $m = n - 1$ and the triangle supplies one spare cable, so the answer is 1.
- A triangle plus 2 lonely computers has 5 computers and only 3 cables. That is fewer than $n - 1 = 4$, so the answer is -1.
- Several computers and no cables at all give -1.
- A cable listed twice counts as a spare the second time, and 8 cables on 5 computers that are already one group leave 4 spare cables and 0 moves.

> [!NOTE] Interview corner
> **Say aloud.** "Each group needs one cable to join it to the rest, and a spare cable is one whose two ends are already connected. With union-find I count groups and spares in one pass. The answer is groups minus 1, or -1 when there are fewer than $n - 1$ cables. Time is $O((n + m)\,\alpha(n))$ and space is $O(n)$."
>
> **Follow-ups.** Why is $m \ge n - 1$ enough? Because the number of spares is $m - (n - \text{groups})$, which is at least $\text{groups} - 1$ exactly then. Can you count the groups with a depth-first search instead? Yes, with adjacency lists and the same final test. What if cables arrive one at a time and the answer is wanted after each? Union-find already works online, so keep `groups` and `spare` running. Which cables should move, and where? Any spare cable can go to any computer of a group that is not yet connected.
>
> **Classic mistakes.** Returning `groups - 1` without checking that enough cables exist. Allocating arrays of length $n$ when the problem numbers computers from 1. Uniting the raw computer numbers instead of their leaders. Using a recursive `find` without compression on a long chain, which can overflow the stack.

<Quiz id="q2" />

## Taking stones off the board {#lc947}

Practise it on LeetCode: 947. Most Stones Removed with Same Row or Column.

A board has rows and columns numbered from 0, and $n$ stones lie on its points, no two on the same point. A stone may be taken off only while at least one other stone still on the board shares its row or its column. Stones can be taken off one at a time in any order. At most how many can be removed?

Our board has 6 stones, given as (row, column): (0,0), (0,2), (1,1), (2,0), (2,2) and (1,3). The first, second, fourth and fifth form the corners of a square, so they are linked through rows 0 and 2 and columns 0 and 2. Stones (1,1) and (1,3) share row 1. One order of removals is (2,2), then (0,2), then (2,0), then (1,3). Each of them still has a partner when its turn comes. Stones (0,0) and (1,1) are left alone, so 4 stones were removed. No order does better, as the next sections show.

### Brute force {#lc947-brute}

Try every order of removal. Describe the stones still on the board by a bit mask with one bit per stone. From a given mask, a stone can go if another stone of the mask shares its row or its column, and the best total from that mask is the largest value of 1 plus the best total from the mask without that stone. Storing each answer the first time it is computed means every mask is worked out once.

That still leaves $2^n$ masks, each needing up to $n^2$ steps to test partners. Six stones give $2^6 = 64$ masks, which is nothing, but 30 stones give $2^{30} = 1073741824$ masks, over a billion, and 100 stones are far out of reach.

<details><summary>Brute force program</summary>

```c title="stones_brute.c"
/* stones_brute.c: try every order of removals. A set of stones still on the board is a bit
   mask; best(mask) is the most removals from there, remembered in memo[] so each set is
   worked out once. A stone may go when another stone of the set shares its row or column. */
#include <stdio.h>

#define MAXB 12                         /* at most 12 stones: 4096 sets */

static int R[MAXB], C[MAXB];
static int memo[1 << MAXB];             /* -1 = not worked out yet */

static int best(int mask, int n)
{
    int s, t, has_partner, got, top = 0;
    if (memo[mask] >= 0)
        return memo[mask];
    for (s = 0; s < n; s++) {
        if (!(mask & (1 << s)))
            continue;
        has_partner = 0;
        for (t = 0; t < n; t++)
            if (t != s && (mask & (1 << t)) && (R[t] == R[s] || C[t] == C[s]))
                has_partner = 1;
        if (!has_partner)
            continue;                   /* this stone must stay for now */
        got = 1 + best(mask & ~(1 << s), n);
        if (got > top)
            top = got;
    }
    memo[mask] = top;
    return top;
}

int removable_brute(const int r[], const int c[], int n)
{
    int i;
    for (i = 0; i < n; i++) {
        R[i] = r[i];
        C[i] = c[i];
    }
    for (i = 0; i < (1 << n); i++)
        memo[i] = -1;
    return best((1 << n) - 1, n);
}

int main(void)
{
    int r[] = {0, 0, 1, 2, 2, 1};
    int c[] = {0, 2, 1, 0, 2, 3};
    printf("6 stones: %d can be removed\n", removable_brute(r, c, 6));
    return 0;
}
```

```text output-of="stones_brute.c"
6 stones: 4 can be removed
```

</details>

### The key observation {#lc947-idea}

Draw a link between two stones whenever they share a row or a column, and look at the groups of linked stones. In a group of $k$ stones, all but one can be removed. Picture a spanning tree of the group, a set of links that keeps the group connected without any loop, and take stones off one leaf at a time. A leaf of the tree is linked to a neighbour that is still on the board, so it is allowed to go. Each removal leaves a smaller tree, until one stone remains with nobody to share a line with. That last stone can never go, so exactly $k - 1$ stones are removed from each group and the answer is $n - \text{groups}$.

Comparing every pair of stones would take about $n^2$ steps. The second idea avoids that. Make every row and every column an element of union-find, and let each stone unite its row with its column. Two stones that share a row or a column land in the same group through that shared element, and the chain of such links carries across the group. So the groups of rows and columns that hold at least one stone are exactly the groups of stones. Rows and columns must be different elements, so column $c$ is stored at position `MAXC + c`, after all the rows.

<Quiz id="q3" />

### The solution in C {#lc947-code}

The program numbers the rows $0$ to $\text{MAXC} - 1$ and the columns from `MAXC` onward. The function `fresh` turns an element into a group of its own the first time it is seen and returns 1 in that case, so the first loop counts the rows and columns that really hold a stone. The second loop unites the row and the column of each stone and subtracts 1 for every successful merge. The third loop clears the `used` flags so that the next call starts clean. The answer is $n$ minus the number of groups.

```c id="lc947-core"
/* stone i lies in row r[i], column c[i]; no two
   stones share a point. Returns how many stones
   can be removed. */
int removable(const int r[], const int c[], int n)
{
    int i, groups = 0;
    for (i = 0; i < n; i++) {
        groups += fresh(r[i]);
        groups += fresh(MAXC + c[i]);
    }
    for (i = 0; i < n; i++)     /* row and column */
        if (unite(r[i], MAXC + c[i]))
            groups--;
    for (i = 0; i < n; i++) {   /* clean up */
        used[r[i]] = 0;
        used[MAXC + c[i]] = 0;
    }
    return n - groups;  /* 1 stone stays per group */
}
```

<details><summary>Full program</summary>

```c title="stones.c"
/* stones.c: the most stones that can be removed when a
   stone may go only while another stone shares its row
   or its column. Union-find over rows and columns. */
#include <stdio.h>

#define MAXC 10001          /* rows, columns 0 .. MAXC-1 */
#define NODES (2 * MAXC)    /* row r: node r, column c:
                               node MAXC + c */

static int parent[NODES];
static int size[NODES];
static int used[NODES];     /* 1: a row or column in use */

/* the leader of x; halves the path */
static int find(int x)
{
    while (parent[x] != x) {
        parent[x] = parent[parent[x]];
        x = parent[x];
    }
    return x;
}

/* 1 if two groups were joined, 0 if a and b
   were already together */
static int unite(int a, int b)
{
    int ra = find(a), rb = find(b), t;
    if (ra == rb)
        return 0;
    if (size[ra] < size[rb]) {  /* smaller under */
        t = ra;                 /* the bigger */
        ra = rb;
        rb = t;
    }
    parent[rb] = ra;
    size[ra] += size[rb];
    return 1;
}

/* x becomes its own group the first time it is seen */
static int fresh(int x)
{
    if (used[x])
        return 0;
    used[x] = 1;
    parent[x] = x;
    size[x] = 1;
    return 1;
}

/* stone i lies in row r[i], column c[i]; no two
   stones share a point. Returns how many stones
   can be removed. */
int removable(const int r[], const int c[], int n)
{
    int i, groups = 0;
    for (i = 0; i < n; i++) {
        groups += fresh(r[i]);
        groups += fresh(MAXC + c[i]);
    }
    for (i = 0; i < n; i++)     /* row and column */
        if (unite(r[i], MAXC + c[i]))
            groups--;
    for (i = 0; i < n; i++) {   /* clean up */
        used[r[i]] = 0;
        used[MAXC + c[i]] = 0;
    }
    return n - groups;  /* 1 stone stays per group */
}

int main(void)
{
    int r[] = {0, 0, 1, 2, 2, 1};
    int c[] = {0, 2, 1, 0, 2, 3};
    printf("6 stones: %d can be removed\n", removable(r, c, 6));
    return 0;
}
```

</details>

```text id="lc947-out" output-of="stones.c"
6 stones: 4 can be removed
```

<SeeLink src="verify/see/stones.c" output="lc947-out" label="Step through this in See" />

### Trace on our example {#lc947-trace}

To keep the trace small, the traced run uses a board with 3 rows and 4 columns, where column $c$ is element $4 + c$. Element 3 stands for row 3, which holds no stone and is never used. The rows 0, 1, 2 and the columns 0, 1, 2, 3 give 7 used elements, so `groups` starts at 7.

Stone (0,0) joins row 0 and column 0, leaving 6 groups. Stone (0,2) joins row 0 and column 2, leaving 5. Stone (1,1) joins row 1 and column 1, leaving 4. Stone (2,0) joins row 2 to column 0, which already hangs under row 0, so row 2 joins that group and the count is 3. Stone (2,2) finds row 2 and column 2 in the same group, because both reach leader 0. It closes a loop, so nothing changes and `groups` stays 3. Stone (1,3) joins row 1 and column 3, leaving 2 groups. The result is $6 - 2 = 4$ stones.

<details><summary>Trace of the run</summary>

```text id="lc947-trace" output-of="stones_trace.c"
nodes: row r = node r (0..3), column c = node 4 + c (4..7); -1 = no stone there
start: 7 used nodes, each its own group
       parent [0 1 2 -1 4 5 6 7] size [1 1 1 0 1 1 1 1] groups 7
stone 0 (0,0): row node 0, col node 4: find=0 find=4 -> join, leader 0, groups 6
       parent [0 1 2 -1 0 5 6 7] size [2 1 1 0 1 1 1 1] groups 6
stone 1 (0,2): row node 0, col node 6: find=0 find=6 -> join, leader 0, groups 5
       parent [0 1 2 -1 0 5 0 7] size [3 1 1 0 1 1 1 1] groups 5
stone 2 (1,1): row node 1, col node 5: find=1 find=5 -> join, leader 1, groups 4
       parent [0 1 2 -1 0 1 0 7] size [3 2 1 0 1 1 1 1] groups 4
stone 3 (2,0): row node 2, col node 4: find=2 find=0 -> join, leader 0, groups 3
       parent [0 1 0 -1 0 1 0 7] size [4 2 1 0 1 1 1 1] groups 3
stone 4 (2,2): row node 2, col node 6: find=0 find=0 -> same leader, stone 4 closes a loop, groups 3
       parent [0 1 0 -1 0 1 0 7] size [4 2 1 0 1 1 1 1] groups 3
stone 5 (1,3): row node 1, col node 7: find=1 find=7 -> join, leader 1, groups 2
       parent [0 1 0 -1 0 1 0 1] size [4 3 1 0 1 1 1 1] groups 2
final: 2 groups, 6 stones: answer 6 - 2 = 4
```

</details>

### Cost and edge cases {#lc947-cost}

Time. The first loop makes $2n$ calls of `fresh`, and the second does $n$ unites with two finds each. With union by size and path halving this is $O(n\,\alpha(n))$. The arrays `parent`, `size` and `used` have one entry per row and column, which is 20002 entries each for coordinates up to 10000, so the space is fixed by the coordinate range and does not grow with $n$. Comparing every pair of stones needs $O(n^2)$ time, and the brute force needs about $2^n n^2$.

The edge cases:

- No stone gives 0, since both counts are 0.
- A single stone has no partner, so 0 can be removed.
- Two stones in one row give 1. Two stones that share nothing give 0.
- Four stones on a diagonal never share a line, so every stone is its own group and the answer is 0.
- Four stones at the corners of a 2 by 2 square form one group, and the answer is 3.
- A cross of 5 stones, one in the middle and one on each side, is one group, and the answer is 4.
- Coordinates as large as 10000 are fine, because the rows and columns index the arrays directly. Coordinates up to a billion would need each used row and column mapped to a small number first.
- A stone whose row and column are already in the same group changes no group count, but it is still one of the $n$ stones.

> [!NOTE] Interview corner
> **Say aloud.** "Stones that share a row or a column belong to one group, and every group can be reduced to a single stone, so the answer is $n$ minus the number of groups. To count groups without comparing pairs, I make every row and every column an element of union-find and unite each stone's row with its column. That takes $O(n\,\alpha(n))$ time."
>
> **Follow-ups.** Print an order of removals: search each group depth first and remove stones in post-order, so the root goes last. What if the coordinates reach a billion? Map each distinct row and column to a small id with sorting or a hash table. Can the same answer come from a depth-first search over stone pairs? Yes, in $O(n^2)$ time. Why does a group of $k$ stones lose exactly $k - 1$ and not $k$? The last stone has no partner left.
>
> **Classic mistakes.** Using the same element for row $r$ and column $r$, so that unrelated stones merge. Counting all rows and columns as groups instead of only the used ones. Returning the number of groups instead of $n$ minus that number. Forgetting that a stone whose row and column are already together still counts toward $n$.

<Quiz id="q4" />

## Counting groups first {#close}

Both answers came from counting groups with union-find and then subtracting. In the cable problem the groups decide how many cables are needed, and the failed `unite` calls supply the spare cables. In the stone problem the groups decide how many stones must stay, and the trick was to make rows and columns the elements, so that shared lines turn into merges without comparing pairs of stones. When a problem asks how many things can be changed so that a structure becomes connected, count its groups and see how the count relates to the answer.

A good exercise is to extend either program so that it also prints its plan: which cables to move and where, or an order in which the stones can be taken off.

<Quiz id="q5" />
