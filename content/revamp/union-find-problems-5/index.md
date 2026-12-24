---
title: "Union-Find, Round 2, 5: Removing One Infected Node"
slug: "union-find-problems-5"
date: "2026-12-24"
updated: "2026-12-24"
description: "Union-find answers which one infected machine to clean so that the fewest machines end up infected. Groups, their sizes and the number of infected machines per group give the answer in one pass over the wires."
tags: [data-structures, algorithms, interview-problems, union-find, c]
series: "Data Structures and Algorithms"
series_order: 307
teaches: [lc924-minimize-malware-spread]
mentions: [union-find, disjoint-set-adt, quick-find-vs-quick-union, union-by-rank]
prerequisites: [union-find, union-find-problems-4]
merged_from: []
---

[Union-find](/union-find) keeps machines in disjoint groups. Every group has a root, `find` climbs from a machine to its root and compresses the path on the way, and `unite` hangs the smaller group under the larger one, as described in [union by rank](/union-find#union-by-rank) (this chapter compares sizes, which serves the same purpose and is needed anyway). Questions such as "are these two in the same group", "how many groups are there" and "how big is this group" are all answered at the root. The earlier chapters used this for a wire that closes a loop, for cables to move and stones to remove, for merging accounts, and, in the [previous chapter](/union-find-problems-4), for counting islands as land squares appear one at a time.

This chapter has a single problem. A network of machines is partly infected, the infection fills whole groups of wired machines, and one infected machine may be cleaned. The groups come from union-find, and a count of infected machines kept at each root decides what a cleaning is worth.

## Which infected machine to clean {#lc924}

Practise it on LeetCode: 924. Minimize Malware Spread.

A network has $n$ machines numbered $0$ to $n - 1$. A matrix `g` tells which machines are wired together: `g[i][j]` is 1 when machines `i` and `j` share a wire, and every machine counts as wired to itself. A list names the machines that are infected at the start. The infection travels along wires until every machine that can be reached from an infected machine is infected. Before it starts, you may clean exactly one machine of the list. A cleaned machine is no longer a source of infection, but it stays in the network, so its neighbours can infect it again. Which machine should be cleaned so that the fewest machines end up infected? When several choices give the same final count, the answer is the smallest machine number.

Our example has 9 machines and the wires `0-1`, `2-3`, `3-4`, `4-5`, `6-7` and `7-8`. Machines 1, 3, 4 and 6 start infected. The wires split the network into three groups: {0, 1} with 2 machines, {2, 3, 4, 5} with 4 machines and {6, 7, 8} with 3 machines. Without any cleaning, every group contains an infected machine, so all 9 machines end up infected. Try each candidate by hand.

- Cleaning 1 removes the only infected machine of {0, 1}, so that group stays healthy and 7 machines are infected at the end.
- Cleaning 3 changes nothing, because machine 4 is infected and wired into the same group. All 9 machines are infected.
- Cleaning 4 is the same: machine 3 still infects its group, and 9 machines are infected.
- Cleaning 6 saves {6, 7, 8}, and 6 machines are infected at the end.

The answer is machine 6. The biggest group has 4 machines, yet neither of its infected machines is a good choice. Before reading on, think about why cleaning 3 or 4 saves nobody.

### Brute force {#lc924-brute}

The definition suggests a direct method. For each infected machine in turn, pretend it is cleaned, start a breadth-first search from all the other infected machines over the matrix, and count how many machines the search reaches. Keep the candidate with the smallest count, and on equal counts the smaller machine number. One search reads the matrix row of every machine it visits, so it costs $O(n^2)$, and there are $k$ candidates, so the total is $O(k\,n^2)$. The extra space is $O(n)$ for the visited marks and the queue. For a network of 300 machines with 300 candidates that is $300 \times 300 \times 300 = 27{,}000{,}000$ matrix reads. The method is correct by construction, and the box below contains it as a reference.

<details><summary>Brute force program</summary>

```c title="clean_one_brute.c"
/* clean_one_brute.c: try cleaning each infected machine in turn, let the infection spread
   from the others over the whole network, and count the machines that end up infected. */
#include <stdio.h>

#define BMAXN 300

static int bseen[BMAXN];
static int bqueue[BMAXN];

/* how many machines end up infected when the machines in initial[], except skip, start it */
static int spread(int n, int g[][BMAXN],
                  const int initial[], int k, int skip)
{
    int i, j, u, front = 0, rear = 0, total = 0;
    for (i = 0; i < n; i++)
        bseen[i] = 0;
    for (i = 0; i < k; i++)
        if (initial[i] != skip && !bseen[initial[i]]) {
            bseen[initial[i]] = 1;
            bqueue[rear++] = initial[i];
        }
    while (front < rear) {                 /* breadth-first over the wires */
        u = bqueue[front++];
        total++;
        for (j = 0; j < n; j++)
            if (g[u][j] && !bseen[j]) {
                bseen[j] = 1;
                bqueue[rear++] = j;
            }
    }
    return total;
}

int best_to_clean_brute(int n, int g[][BMAXN],
                        const int initial[], int k)
{
    int i, got, best = -1, best_total = n + 1;
    for (i = 0; i < k; i++) {
        got = spread(n, g, initial, k, initial[i]);
        if (got < best_total ||
            (got == best_total && initial[i] < best)) {
            best_total = got;
            best = initial[i];
        }
    }
    return best;
}

int main(void)
{
    static int g[BMAXN][BMAXN] = {
        {1, 1, 0, 0, 0, 0, 0, 0, 0},   /* 0 is wired to 1 */
        {1, 1, 0, 0, 0, 0, 0, 0, 0},
        {0, 0, 1, 1, 0, 0, 0, 0, 0},   /* 2 to 3, 3 to 4, 4 to 5 */
        {0, 0, 1, 1, 1, 0, 0, 0, 0},
        {0, 0, 0, 1, 1, 1, 0, 0, 0},
        {0, 0, 0, 0, 1, 1, 0, 0, 0},
        {0, 0, 0, 0, 0, 0, 1, 1, 0},   /* 6 to 7, 7 to 8 */
        {0, 0, 0, 0, 0, 0, 1, 1, 1},
        {0, 0, 0, 0, 0, 0, 0, 1, 1}
    };
    int initial[] = {1, 3, 4, 6};
    printf("9 machines, infected 1 3 4 6: clean machine %d\n", best_to_clean_brute(9, g, initial, 4));
    return 0;
}
```

```text output-of="clean_one_brute.c"
9 machines, infected 1 3 4 6: clean machine 6
```

</details>

### The key observation {#lc924-idea}

The infection fills exactly the connected group of each infected machine. The groups are disjoint, so the final number of infected machines is the sum of the sizes of the groups that contain at least one infected machine. Cleaning a machine can only change the group it belongs to, and it changes that group only when the cleaned machine is the one infected machine of its group. If a second infected machine is in the group, it still fills the whole group, and the cleaning saves nothing.

So every candidate has a value, the number of machines it saves. It is the size of the candidate's group when that group has exactly one infected machine, and 0 otherwise. The final count equals the count without cleaning minus the saving, and the count without cleaning is the same for every candidate. The candidate with the largest saving therefore leaves the fewest infected machines. This also explains the question above: machines 3 and 4 share a group with two infected machines, so each of them is covered by the other.

Nothing in this argument needs a search per candidate. One pass builds the groups with their sizes, one pass counts the infected machines at each root, and one pass over the candidates reads off the savings. When no candidate saves anything, every saving is 0 and the smallest machine number in the list wins.

<Quiz id="q1" />

### The solution in C {#lc924-code}

The program keeps three arrays indexed by machine. `parent` is the union-find forest, `size` holds the group size at each root, and `infected` holds the number of initially infected machines at each root. The helpers `find` and `unite` are the usual ones with path compression and union by size; they are in the Full program box below. The function starts by resetting the arrays, so that every machine is its own group of size 1 with no infected machines, and then unites the two ends of every wire. The matrix is symmetric, so only the pairs with `j > i` are read.

```c id="lc924-core"
/* n machines, g[i][j] = 1 when i and j are wired together, initial[0..k-1] start infected.
   Returns the machine to clean; the smallest index when several save the same number. */
int best_to_clean(int n, int g[][MAXN],
                  const int initial[], int k)
{
    int i, j, root, saved, better;
    int best = -1, best_saved = -1;
    for (i = 0; i < n; i++) {
        parent[i] = i;
        size[i] = 1;
        infected[i] = 0;
    }
    for (i = 0; i < n; i++)
        for (j = i + 1; j < n; j++)
            if (g[i][j])
                unite(i, j);
```

The second half counts the infected machines at each root and then judges every candidate.

```c id="lc924-core-2"
    for (i = 0; i < k; i++)
        infected[find(initial[i])]++;  /* count the infected of each group at its root */
    for (i = 0; i < k; i++) {
        root = find(initial[i]);
        saved = infected[root] == 1 ? size[root] : 0;
        better = saved > best_saved;
        if (saved == best_saved && initial[i] < best)
            better = 1;
        if (better) {
            best_saved = saved;
            best = initial[i];
        }
    }
    return best;
}
```

In the counting loop, `find(initial[i])` gives the root of the group of the infected machine, and that root's counter goes up by one. In the candidate loop, `saved` is the group size when the counter at the root is exactly 1, and 0 otherwise. The variable `better` combines the two rules of the answer. A candidate wins when it saves more than the best so far, or when it saves the same and has a smaller machine number. The starting values `best = -1` and `best_saved = -1` make the first candidate win automatically, even when it saves 0, because 0 is larger than -1. The list does not have to be sorted, which is why the tie rule compares machine numbers and does not simply keep the first candidate seen.

<Quiz id="q2" />

<details><summary>Full program</summary>

```c title="clean_one.c"
/* clean_one.c: which infected machine to clean so that the fewest machines end up infected,
   with union-find over the network. */
#include <stdio.h>

#define MAXN 300

static int parent[MAXN];     /* the machine above this one; a root is its own parent */
static int size[MAXN];       /* for a root: how many machines are in its group */
static int infected[MAXN];   /* for a root: how many of its group start infected */

static int find(int x)
{
    if (parent[x] != x)
        parent[x] = find(parent[x]);   /* path compression */
    return parent[x];
}

static void unite(int a, int b)        /* union by size: the smaller group hangs under the larger */
{
    int ra = find(a), rb = find(b), t;
    if (ra == rb)
        return;
    if (size[ra] < size[rb]) {
        t = ra;
        ra = rb;
        rb = t;
    }
    parent[rb] = ra;
    size[ra] += size[rb];
}

/* n machines, g[i][j] = 1 when i and j are wired together, initial[0..k-1] start infected.
   Returns the machine to clean; the smallest index when several save the same number. */
int best_to_clean(int n, int g[][MAXN],
                  const int initial[], int k)
{
    int i, j, root, saved, better;
    int best = -1, best_saved = -1;
    for (i = 0; i < n; i++) {
        parent[i] = i;
        size[i] = 1;
        infected[i] = 0;
    }
    for (i = 0; i < n; i++)
        for (j = i + 1; j < n; j++)
            if (g[i][j])
                unite(i, j);
    for (i = 0; i < k; i++)
        infected[find(initial[i])]++;  /* count the infected of each group at its root */
    for (i = 0; i < k; i++) {
        root = find(initial[i]);
        saved = infected[root] == 1 ? size[root] : 0;
        better = saved > best_saved;
        if (saved == best_saved && initial[i] < best)
            better = 1;
        if (better) {
            best_saved = saved;
            best = initial[i];
        }
    }
    return best;
}

int main(void)
{
    static int g[MAXN][MAXN] = {
        {1, 1, 0, 0, 0, 0, 0, 0, 0},   /* 0 is wired to 1 */
        {1, 1, 0, 0, 0, 0, 0, 0, 0},
        {0, 0, 1, 1, 0, 0, 0, 0, 0},   /* 2 to 3, 3 to 4, 4 to 5 */
        {0, 0, 1, 1, 1, 0, 0, 0, 0},
        {0, 0, 0, 1, 1, 1, 0, 0, 0},
        {0, 0, 0, 0, 1, 1, 0, 0, 0},
        {0, 0, 0, 0, 0, 0, 1, 1, 0},   /* 6 to 7, 7 to 8 */
        {0, 0, 0, 0, 0, 0, 1, 1, 1},
        {0, 0, 0, 0, 0, 0, 0, 1, 1}
    };
    int initial[] = {1, 3, 4, 6};
    printf("9 machines, infected 1 3 4 6: clean machine %d\n", best_to_clean(9, g, initial, 4));
    return 0;
}
```

</details>

```text id="lc924-out" output-of="clean_one.c"
9 machines, infected 1 3 4 6: clean machine 6
```

<SeeLink src="verify/see/clean_one.c" output="lc924-out" label="Step through this in See" />

### Trace on our example {#lc924-trace}

The trace program prints what the solution does on the example. In the first phase every wire is one `unite`. The first wire joins machines 0 and 1, which are two groups of size 1, so machine 1 hangs under machine 0 and the size at root 0 becomes 2. The wires `2-3`, `3-4` and `4-5` extend the group at root 2 one machine at a time: its size goes to 2, then 3, then 4. In each of these three steps the root of the larger group stays on top, so machine 2 remains the root. The wires `6-7` and `7-8` do the same for the group at root 6, which ends with size 3. The arrays after the wires show three roots: 0 with size 2, 2 with size 4 and 6 with size 3.

The second phase counts the infected machines at the roots. Machine 1 belongs to root 0, so `infected[0]` becomes 1. Machine 3 belongs to root 2 and makes `infected[2]` equal to 1, and machine 4 raises it to 2. Machine 6 belongs to root 6 and gives `infected[6]` the value 1.

The third phase judges the four candidates in list order. Candidate 1 has root 0, a group of 2 machines and 1 infected machine in it, so it saves 2 and becomes the best so far. Candidate 3 has a group of 4 with 2 infected machines, so it saves 0, and candidate 4 does the same. Candidate 6 has a group of 3 with 1 infected machine and saves 3, which beats 2, so machine 6 becomes the answer. Of the 9 machines, 3 are saved and 6 end up infected, which agrees with the hand count above.

<details><summary>Trace of the run</summary>

```text id="lc924-trace" output-of="clean_one_trace.c"
9 machines, each its own group
wire 0-1: roots 0 (size 1) and 1 (size 1): parent[1] = 0, size[0] = 2
wire 2-3: roots 2 (size 1) and 3 (size 1): parent[3] = 2, size[2] = 2
wire 3-4: roots 2 (size 2) and 4 (size 1): parent[4] = 2, size[2] = 3
wire 4-5: roots 2 (size 3) and 5 (size 1): parent[5] = 2, size[2] = 4
wire 6-7: roots 6 (size 1) and 7 (size 1): parent[7] = 6, size[6] = 2
wire 7-8: roots 6 (size 2) and 8 (size 1): parent[8] = 6, size[6] = 3
   parent: 0 0 2 2 2 2 6 6 6
   size:   2 1 4 1 1 1 3 1 1
groups: { 0 1 } size 2; { 2 3 4 5 } size 4; { 6 7 8 } size 3;
infected 1: root 0, infected[0] = 1
infected 3: root 2, infected[2] = 1
infected 4: root 2, infected[2] = 2
infected 6: root 6, infected[6] = 1
candidate 1: root 0, group size 2, infected in group 1, saved 2 -> best so far (best 1, saved 2)
candidate 3: root 2, group size 4, infected in group 2, saved 0
candidate 4: root 2, group size 4, infected in group 2, saved 0
candidate 6: root 6, group size 3, infected in group 1, saved 3 -> best so far (best 6, saved 3)
clean machine 6, it saves 3 machines
```

</details>

<Quiz id="q3" />

### Cost and edge cases {#lc924-cost}

**Time.** Resetting the arrays takes $O(n)$. The wire loop reads each pair $i < j$ of the matrix once, which is $n(n-1)/2$ cells, and for $n = 300$ that is 44,850 reads. Every wire found is one `unite`, which costs $O(\alpha(n))$ amortised with path compression and union by size (the [bound](/union-find#inverse-ackermann) is the inverse Ackermann function, below 5 for any size a computer can hold). A network has at most $n(n-1)/2$ wires, so the whole loop is $O(n^2)$ and the unions are no more than a constant factor on top of the reads. The counting loop makes $k$ calls of `find` and the candidate loop makes $k$ more, which is $O(k\,\alpha(n))$. The total is $O(n^2 + k\,\alpha(n))$. The extra space is the three arrays of length $n$, so $O(n)$. Compared with the brute force, the 27,000,000 reads of the 300 by 300 case drop to 44,850.

If the network were given as adjacency lists instead of a matrix, the wire loop would take $O(n + w)$ for $w$ wires, and the total would be $O(n + w\,\alpha(n) + k\,\alpha(n))$.

**Edge cases.**

- One machine, infected: cleaning it saves 1 machine, and the answer is that machine.
- Every machine of a group is infected, for instance a group of 4 with all four on the list: nobody saves anything, so the answer is the smallest number on the list. With the list 3 1 0 2 that is 0.
- No wires at all: every group has one machine, so every candidate saves 1, and the smallest machine number on the list wins. With 6 machines and the list 5 2 the answer is 2.
- A complete network with 2 infected machines: both candidates save 0, and the smaller number wins.
- Two groups of 2 with one infected machine each: a tie at a saving of 2, resolved by the smaller number.
- A big group with 2 infected machines against a small group with 1: the small group wins, because a saving of 2 beats a saving of 0.
- One infected machine in a big group: it saves the whole group.
- A lonely infected machine, which saves 1, against a pair with one infected machine, which saves 2: the pair wins.

> [!NOTE] Interview corner
> **What to say aloud.** "The infection fills connected groups, so I build the groups with union-find and keep the size of each group at its root. I count the infected machines per root. Cleaning a machine saves its group only when it is the single infected machine there, and otherwise it saves nothing. I pick the largest saving and break ties by the smaller machine number. When no candidate saves anything, I return the smallest number in the list. Reading the matrix is $O(n^2)$ and each union is nearly constant."
>
> **Usual follow-ups.**
> - Report the final number of infected machines as well. It is the sum of the sizes of the groups with at least one infected machine, minus the saving of the chosen candidate.
> - What changes if the cleaned machine is removed from the network together with its wires? The groups then change for every candidate, so one union-find pass is no longer enough. A common approach is a search from each infected machine over the healthy machines, counting for every machine how many infected machines reach it; the machines reached by exactly one infected machine are what its removal saves.
> - How would you handle adjacency lists? The same method works, and the wire loop becomes $O(n + w)$.
> - Duplicates in the list: the problem promises distinct machines, and it is worth saying that you rely on this when you count infected machines per root.
>
> **Classic mistakes.**
> - Choosing the candidate in the biggest group without checking how many infected machines the group has.
> - Handling the tie only when the saving is positive, so that the all-zero case returns the wrong machine. The answer is then the smallest number in the list, which can be larger than the smallest machine of the network.
> - Keeping the first candidate on a tie, although the list may be unsorted.
> - Recomputing the groups for every candidate, which is the brute force again.
> - Forgetting that a cleaned machine stays in the network and can be infected again, so that it saves only its own group when no other infected machine is there.

<Quiz id="q4" />

## Groups, counts and one rule {#rule}

Union-find turns a network into groups, and the root of each group is the place to keep facts about it. Here the root holds two numbers, the size of the group and the count of infected machines in it. A cleaning is worth the group size when the count is 1 and is worth nothing otherwise, so the answer is the candidate with the largest worth, with ties going to the smaller machine number. The same recipe, union the pairs and keep a small summary at each root, fits many questions about groups that are fixed in advance. As an exercise, extend the program to print how many machines end up infected after the best cleaning; on our example the answer is 6.

<Quiz id="q5" />
