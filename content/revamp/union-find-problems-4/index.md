---
title: "Union-Find, Round 2, 4: Islands Appearing One at a Time"
slug: "union-find-problems-4"
date: "2026-12-24"
updated: "2026-12-24"
description: "Counting the islands of a map after every square that turns from water to land, with union-find: a counter that goes up by one for each new square and down by one for each union that joins two different islands."
tags: [data-structures, algorithms, interview-problems, union-find, c]
series: "Data Structures and Algorithms"
series_order: 306
teaches: [lc305-number-of-islands-ii]
mentions: [union-find, disjoint-set-adt, quick-find-vs-quick-union, union-by-rank]
prerequisites: [union-find, union-find-problems-3]
merged_from: []
---

[Union-find](/union-find) keeps a collection of separate groups. Its `find` operation names the group of an element by the root of a tree of parent pointers, and `unite` joins two groups by hanging the shorter tree under the taller one ([union by rank](/union-find#union-by-rank)). With [path compression](/union-find#path-compression) both operations cost almost constant time. The first Round 1 chapters used this to catch the road that closes a loop ([redundant edges and trees](/union-find-problems-1)), to count cables and removable stones ([cables and stones](/union-find-problems-2)), and to merge records and letter positions ([accounts and swaps](/union-find-problems-3)).

This chapter has one problem, a hard one, in which the elements themselves arrive over time: the squares of a map turn into land one at a time, and after each square we must report how many islands the map has.

## How to recognise this pattern {#recognise}

Union-find is the likely tool when a statement has these signals.

- Elements belong to groups, and the question is whether two elements are in the same group, or how many groups there are.
- Groups only merge as time goes on. Nothing is ever taken out of a group or split in two.
- The links arrive one at a time, and an answer is wanted after each of them. Words such as "after each operation", "redundant edge", "connected components" and "friend circles" point the same way.
- The groups come from an equivalence, for example squares that touch, stones in the same row or column, or emails written by the same person.

To use it, name the elements with numbers, keep the arrays `parent` and `rank`, and keep a counter of groups that goes down by one every time a union joins two different groups.

Two situations call for something else. If links can be deleted, groups can split, and union-find cannot undo a union; processing the operations in reverse order sometimes turns deletions into additions, and otherwise a different method is needed. If the answer needs a path or a distance between two elements, a breadth-first search is the tool, because union-find only knows that two elements are connected and not how.

The new feature of this chapter is that the vertices appear over time as well as the links between them. A new vertex is a group of its own until it touches something that already exists.

## Islands that appear one square at a time {#lc305}

Practise it on LeetCode: 305. Number of Islands II.

A sea map has `rows` rows and `cols` columns and starts as all water. A list of squares is given, each as a pair (row, column). The squares turn into land one at a time, in the order of the list. After each square we report how many islands the map has. An island is a group of land squares joined through their side neighbours: the square above, below, left and right. Squares that touch only at a corner are not joined. A square may appear in the list again after it has become land. It stays land and nothing changes, but we still report the count for that step.

Our example is a 3 by 3 sea and the squares (0, 0), (0, 2), (2, 1), (1, 1), (0, 1), (0, 0) and (2, 2), in this order. Rows and columns are counted from 0. The answer is the list 1 2 3 3 1 1 1, and reading it from the map shows why.

- The first three squares touch no land, so the island counts are 1, 2 and 3.
- Square (1, 1) touches (2, 1) below it. It joins an existing island instead of making a new one, so the count stays 3.
- Square (0, 1) touches (0, 0) on its left, (0, 2) on its right and (1, 1) below it. Three islands become one, and the count drops to 1.
- Square (0, 0) is named a second time. Nothing changes and the count stays 1.
- Square (2, 2) touches (2, 1) on its left and joins the single island, so the count stays 1.

### Brute force {#lc305-brute}

The direct method forgets everything after every new square and counts the islands from scratch. It walks over all squares in order. Whenever it meets a land square that no earlier flood has reached, it has found a new island, adds 1 to the count, and floods outward from that square: it keeps a stack of squares, pushes every land neighbour that is not yet marked, and marks it. When the stack is empty the whole island has been marked, and the walk continues.

One count costs a visit of every square, which is `rows * cols` steps. With `k` squares in the list the total is $O(k \cdot rows \cdot cols)$. On a 100 by 100 sea with 3000 squares this is 3000 * 10000 = 30 million square visits. A sea of 10000 squares with 10000 squares in the list needs 100 million. The method is correct and simple, and it is a good way to check a faster program, but almost all of its work repeats what the previous step already knew.

<details><summary>Brute force program</summary>

```c title="islands_brute.c"
/* islands_brute.c: after every new square the whole map is flooded again and the islands
   are counted from scratch. */
#include <stdio.h>

#define BMAXCELL 10000

static int bland[BMAXCELL];    /* 1 when the square is land */
static int bseen[BMAXCELL];    /* 1 when the flood has reached the square */
static int bstack[BMAXCELL];

static int count_islands(int rows, int cols)
{
    static const int dr[4] = {-1, 1, 0, 0}, dc[4] = {0, 0, -1, 1};
    int id, top, cur, r, c, t, nr, nc, islands = 0;
    for (id = 0; id < rows * cols; id++)
        bseen[id] = 0;
    for (id = 0; id < rows * cols; id++) {
        if (!bland[id] || bseen[id])
            continue;
        islands++;                          /* an unseen land square starts a new island */
        bseen[id] = 1;
        top = 0;
        bstack[top++] = id;
        while (top > 0) {                   /* flood every land square joined to it */
            cur = bstack[--top];
            r = cur / cols;
            c = cur % cols;
            for (t = 0; t < 4; t++) {
                nr = r + dr[t];
                nc = c + dc[t];
                if (nr < 0 || nr >= rows || nc < 0 || nc >= cols)
                    continue;
                if (bland[nr * cols + nc] && !bseen[nr * cols + nc]) {
                    bseen[nr * cols + nc] = 1;
                    bstack[top++] = nr * cols + nc;
                }
            }
        }
    }
    return islands;
}

void islands_after_each_brute(int rows, int cols,
                              int pos[][2], int k,
                              int out[])
{
    int i, id;
    for (id = 0; id < rows * cols; id++)
        bland[id] = 0;
    for (i = 0; i < k; i++) {
        bland[pos[i][0] * cols + pos[i][1]] = 1;
        out[i] = count_islands(rows, cols);
    }
}

int main(void)
{
    int pos[][2] = {{0, 0}, {0, 2}, {2, 1}, {1, 1}, {0, 1}, {0, 0}, {2, 2}};
    int out[7], i;
    islands_after_each_brute(3, 3, pos, 7, out);
    printf("islands after each square:");
    for (i = 0; i < 7; i++)
        printf(" %d", out[i]);
    printf("\n");
    return 0;
}
```

```text output-of="islands_brute.c"
islands after each square: 1 2 3 3 1 1 1
```

</details>

### The key observation {#lc305-idea}

Land never turns back into water, so an island never splits. It can only grow, or merge with another island when a new square connects them. The islands are therefore groups that only merge, which is the situation union-find is built for. The squares are the elements, numbered by `id = row * cols + col`, so the 3 by 3 sea has ids 0 to 8, and the map keeps a counter of islands.

When a square turns to land, it is at first an island of its own, so the counter goes up by 1. Then we look at its four side neighbours. For every neighbour that is land, we call `unite` on the two squares. If they were in two different islands, those islands are now one, and the counter goes down by 1. If they were already in the same island, nothing is merged and the counter stays. This second case matters: a new square can touch the same island from two sides, and subtracting twice would count one merge too many.

A square that is named again is already land. It is skipped, and the previous count is reported again.

That is the whole algorithm. Every square costs four neighbour tests and at most four calls of `unite`, and the map is never scanned again.

### The solution in C {#lc305-code}

The helpers `find` and `unite` are the ones from the union-find chapter, with one change: `unite` returns 1 when it really joined two different islands and 0 when both squares already had the same root. The counter depends on that return value. They are in the Full program box below.

The function receives the sea size, the list `pos` of squares and the length `k`, and writes into `out[i]` the number of islands after the `i`-th square. The first part declares the four directions as offsets and resets the arrays: every square is its own parent, has rank 0 and is water.

```c id="lc305-core"
/* A rows x cols sea. pos[i] = (row, col) of the i-th square that turns to land;
   out[i] receives the number of islands right after that square. */
void islands_after_each(int rows, int cols,
                        int pos[][2], int k,
                        int out[])
{
    static const int dr[4] = {-1, 1, 0, 0};
    static const int dc[4] = {0, 0, -1, 1};
    int i, t, r, c, id, nr, nc, nid, count = 0;
    for (id = 0; id < rows * cols; id++) {
        parent[id] = id;
        rank[id] = 0;
        land[id] = 0;
    }
```

The second part is the loop over the list. It turns the square into land, adds one island, and unites the new square with each land neighbour. The two tests against the sides of the map come before the neighbour's id is computed, because an id such as `row * cols + col` for a column outside the map would silently be a square on the other edge of the sea.

```c id="lc305-core2"
    for (i = 0; i < k; i++) {
        r = pos[i][0];
        c = pos[i][1];
        id = r * cols + c;
        if (!land[id]) {                    /* a square named again changes nothing */
            land[id] = 1;
            count++;                        /* a new island of one square */
            for (t = 0; t < 4; t++) {
                nr = r + dr[t];
                nc = c + dc[t];
                if (nr < 0 || nr >= rows)
                    continue;
                if (nc < 0 || nc >= cols)
                    continue;
                nid = nr * cols + nc;
                if (land[nid] && unite(id, nid))
                    count--;                /* two islands became one */
            }
        }
        out[i] = count;
    }
}
```

<details><summary>Full program</summary>

```c title="islands.c"
/* islands.c: the number of islands after each new square of land, with union-find. */
#include <stdio.h>

#define MAXCELL 10000

static int parent[MAXCELL];   /* the square above this one; a root is its own parent */
static int rank[MAXCELL];     /* for a root: a bound on the height of its tree */
static int land[MAXCELL];     /* 1 when the square is land */

static int find(int x)
{
    if (parent[x] != x)
        parent[x] = find(parent[x]);   /* path compression */
    return parent[x];
}

static int unite(int a, int b)         /* 1 when two different islands were joined */
{
    int ra = find(a), rb = find(b);
    if (ra == rb)
        return 0;
    if (rank[ra] < rank[rb])
        parent[ra] = rb;
    else if (rank[ra] > rank[rb])
        parent[rb] = ra;
    else {
        parent[rb] = ra;
        rank[ra]++;
    }
    return 1;
}

/* A rows x cols sea. pos[i] = (row, col) of the i-th square that turns to land;
   out[i] receives the number of islands right after that square. */
void islands_after_each(int rows, int cols,
                        int pos[][2], int k,
                        int out[])
{
    static const int dr[4] = {-1, 1, 0, 0};
    static const int dc[4] = {0, 0, -1, 1};
    int i, t, r, c, id, nr, nc, nid, count = 0;
    for (id = 0; id < rows * cols; id++) {
        parent[id] = id;
        rank[id] = 0;
        land[id] = 0;
    }
    for (i = 0; i < k; i++) {
        r = pos[i][0];
        c = pos[i][1];
        id = r * cols + c;
        if (!land[id]) {                    /* a square named again changes nothing */
            land[id] = 1;
            count++;                        /* a new island of one square */
            for (t = 0; t < 4; t++) {
                nr = r + dr[t];
                nc = c + dc[t];
                if (nr < 0 || nr >= rows)
                    continue;
                if (nc < 0 || nc >= cols)
                    continue;
                nid = nr * cols + nc;
                if (land[nid] && unite(id, nid))
                    count--;                /* two islands became one */
            }
        }
        out[i] = count;
    }
}

int main(void)
{
    int pos[][2] = {{0, 0}, {0, 2}, {2, 1}, {1, 1}, {0, 1}, {0, 0}, {2, 2}};
    int out[7], i;
    islands_after_each(3, 3, pos, 7, out);
    printf("islands after each square:");
    for (i = 0; i < 7; i++)
        printf(" %d", out[i]);
    printf("\n");
    return 0;
}
```

</details>

```text id="lc305-out" output-of="islands.c"
islands after each square: 1 2 3 3 1 1 1
```

<SeeLink src="verify/see/islands.c" output="lc305-out" label="Step through this in See" />

### Trace on our example {#lc305-trace}

The program prints the same list as the brute force, 1 2 3 3 1 1 1. The trace below shows what happens inside. The cell id is `row * 3 + col`, so square (0, 0) has id 0, (0, 2) has id 2, (2, 1) has id 7, (1, 1) has id 4, (0, 1) has id 1 and (2, 2) has id 8.

- **Steps 1 to 3.** The squares with ids 0, 2 and 7 become land. Each time the counter goes up by 1, from 0 to 1, then 2, then 3, and every neighbour that lies on the map is water, so no `unite` is called. The `parent` array still reads 0 1 2 3 4 5 6 7 8, which means that every square is its own root.
- **Step 4.** Square (1, 1), id 4, becomes land and the counter goes to 4. Its neighbour below is id 7, which is land, so `unite(4, 7)` runs. Both are roots with rank 0, equal ranks, so the second root goes under the first: `parent[7] = 4` and `rank[4]` becomes 1. The call returns 1 and the counter drops to 3. The other neighbours, ids 1, 3 and 5, are water. The answer for this step is 3.
- **Step 5.** Square (0, 1), id 1, becomes land and the counter goes to 4. The neighbour below is id 4, a root of rank 1, while id 1 has rank 0, so id 1 goes under it: `parent[1] = 4`, and the counter drops to 3. The left neighbour is id 0, a separate island whose root has rank 0. The root of the new square is now 4 with rank 1, which is larger, so `parent[0] = 4` and the counter drops to 2. The right neighbour, id 2, joins in the same way: `parent[2] = 4` and the counter drops to 1. Three islands have merged into one, as the hand reading of the example said, and the `parent` array is now 4 4 4 3 4 5 6 4 8.
- **Step 6.** Square (0, 0) is land already. The guard `if (!land[id])` skips the whole body, nothing changes, and `out[5]` repeats the count 1.
- **Step 7.** Square (2, 2), id 8, becomes land and the counter goes to 2. Its left neighbour is id 7, whose root is 4. The call `unite(8, 7)` finds roots 8 and 4. Rank 0 is smaller than rank 1, so `parent[8] = 4` and the counter drops to 1. The neighbour above, id 5, is water, and the other two neighbours lie outside the map.

In the end only squares 3, 5 and 6 are water, and every land square has root 4, which is the single island.

<Quiz id="q1" />

<details><summary>Trace of the run</summary>

```text id="lc305-trace" output-of="islands_trace.c"
sea 3 x 3, cell id = row * 3 + col
step 1: square (0, 0), id 0: new land, count 0 -> 1
      up (-1, 0): off the map
      down (1, 0), id 3: water
      left (0, -1): off the map
      right (0, 1), id 1: water
   parent: 0 1 2 3 4 5 6 7 8   land: 1 0 0 0 0 0 0 0 0
   out[0] = 1
step 2: square (0, 2), id 2: new land, count 1 -> 2
      up (-1, 2): off the map
      down (1, 2), id 5: water
      left (0, 1), id 1: water
      right (0, 3): off the map
   parent: 0 1 2 3 4 5 6 7 8   land: 1 0 1 0 0 0 0 0 0
   out[1] = 2
step 3: square (2, 1), id 7: new land, count 2 -> 3
      up (1, 1), id 4: water
      down (3, 1): off the map
      left (2, 0), id 6: water
      right (2, 2), id 8: water
   parent: 0 1 2 3 4 5 6 7 8   land: 1 0 1 0 0 0 0 1 0
   out[2] = 3
step 4: square (1, 1), id 4: new land, count 3 -> 4
      up (0, 1), id 1: water
      down (2, 1), id 7: land
      unite(4, 7): roots 4 and 7, equal ranks: parent[7] = 4, rank[4] = 1
      joined: count 4 -> 3
      left (1, 0), id 3: water
      right (1, 2), id 5: water
   parent: 0 1 2 3 4 5 6 4 8   land: 1 0 1 0 1 0 0 1 0
   out[3] = 3
step 5: square (0, 1), id 1: new land, count 3 -> 4
      up (-1, 1): off the map
      down (1, 1), id 4: land
      unite(1, 4): roots 1 and 4, rank 0 < 1: parent[1] = 4
      joined: count 4 -> 3
      left (0, 0), id 0: land
      unite(1, 0): roots 4 and 0, rank 1 > 0: parent[0] = 4
      joined: count 3 -> 2
      right (0, 2), id 2: land
      unite(1, 2): roots 4 and 2, rank 1 > 0: parent[2] = 4
      joined: count 2 -> 1
   parent: 4 4 4 3 4 5 6 4 8   land: 1 1 1 0 1 0 0 1 0
   out[4] = 1
step 6: square (0, 0), id 0: already land, count stays 1
   parent: 4 4 4 3 4 5 6 4 8   land: 1 1 1 0 1 0 0 1 0
   out[5] = 1
step 7: square (2, 2), id 8: new land, count 1 -> 2
      up (1, 2), id 5: water
      down (3, 2): off the map
      left (2, 1), id 7: land
      unite(8, 7): roots 8 and 4, rank 0 < 1: parent[8] = 4
      joined: count 2 -> 1
      right (2, 3): off the map
   parent: 4 4 4 3 4 5 6 4 4   land: 1 1 1 0 1 0 0 1 1
   out[6] = 1
islands after each square: 1 2 3 3 1 1 1
```

</details>

### Cost and edge cases {#lc305-cost}

The reset loop writes three arrays of `rows * cols` entries, so it costs $O(rows \cdot cols)$. Each square in the list does one land test, at most four neighbour tests and at most four calls of `unite`, and every `unite` makes two calls of `find`. With union by rank and path compression, a `find` costs amortised $O(\alpha(rows \cdot cols))$, where $\alpha$ is the inverse Ackermann function from the [union-find analysis](/union-find#inverse-ackermann); it stays below 5 for every size that fits in a computer. The list therefore costs $O(k \cdot \alpha)$, and the whole function costs $O(rows \cdot cols + k \cdot \alpha)$, which behaves like a linear time. The space is $O(rows \cdot cols)$ for `parent`, `rank` and `land`. For the sea of 100 by 100 squares and 3000 squares from the brute force section, the brute force makes 30 million square visits, while union-find makes at most 3000 * 4 = 12000 calls of `unite`.

Edge cases that the program handles:

- A list without squares reports nothing, and the loop does not run.
- A 1 by 1 sea has one square. Naming it 3 times gives 1 1 1, because the repeats are skipped.
- Repeated squares never change the count. The list (1, 1), (1, 1), (0, 0), (1, 1), (0, 0) on a larger sea gives 1 1 2 2 2.
- Squares that touch only at corners stay separate. On a 2 by 2 sea, (0, 0) and (1, 1) make 2 islands, and a third square (0, 1) touching both joins them: the answers are 1 2 1.
- Islands can separate and join again in the list of answers. In a row of 5 squares, the list 0, 2, 4, 1, 3 gives 1 2 3 2 1: the first three squares are separate islands, square 1 joins two of them, and square 3 joins the rest.
- A new square can touch one island on several sides. On a 3 by 3 sea, the four corners, then the centre, then the four edges give 1 2 3 4 5 3 2 1 1. The last edge square, (2, 1), touches (1, 1), (2, 0) and (2, 2), which are already one island by then. The first `unite` of the step lowers the count from 2 to 1, and the other two return 0 and leave it at 1. This is the case that needs the return value of `unite`.

The sea of the problem has a limited size, so the arrays hold at most `MAXCELL` squares, which is 10000 in the program.

> [!NOTE] Interview corner
> **What to say aloud.** Land only grows, so islands only merge. I keep a union-find over the squares, numbered `row * cols + col`, and a counter. A new square is a new island, so the counter goes up by 1. For each of its four side neighbours that is land, I call `unite`, and every call that joins two different roots lowers the counter by 1. A square that is named again is skipped and the same count is reported. Each square costs a constant number of near-constant operations, the space is $O(rows \cdot cols)$, and the map is never rescanned.
>
> **Follow-ups.** Report the size of the largest island after each square: keep a `size` at every root, add the sizes in `unite`, and track the maximum. Use eight neighbours instead of four by listing eight offsets. If water can come back, union-find cannot split a group; when all the operations are known in advance, process them in reverse order, starting from the final map, so that removals become additions. If the sea is huge but the list is short, give each distinct square in the list a number through a hash map and run union-find over those numbers only. For a fixed map without any list, a flood fill counts the islands once, which is the easy version of the problem.
>
> **Classic mistakes.** Subtracting from the counter for a neighbour that is already in the same island, which gives negative counts. Counting a repeated square as a new island. Looking at corner neighbours. Skipping the bounds tests, so that a square in column 0 treats the last column of the row above as its neighbour. Using the pair (row, column) as the union-find element instead of one id. Resetting `parent` only for the squares of the list instead of for the whole sea.

<Quiz id="q2" />

<Quiz id="q3" />

## Counting merges instead of islands {#counting}

The program never counts islands directly. It counts events: a square appears, which adds 1, and a union joins two groups, which takes away 1. The number after each step is the number of islands, because each island is a connected group that began as one square and gained every other square by a union.

The same bookkeeping answers other questions about merging groups. If the problem asks for the largest group, store the size of each group at its root. If it asks whether two elements are connected, compare their roots. The decision that makes the pattern work is the same each time: give every element a number, decide which events are unions, and keep one number that those events change by a known amount.

As an exercise, change the program so that it also prints the size of the largest island after each square, and then change the neighbour offsets so that squares touching at a corner count as joined.

<Quiz id="q4" />
