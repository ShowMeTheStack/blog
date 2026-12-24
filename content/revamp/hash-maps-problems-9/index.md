---
title: "Hash Maps, Round 2, 9: Counting Cells by Block with a Map and Triplet Sums Divisible by a Value"
slug: "hash-maps-problems-9"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two hash map problems with awkward keys: counting 2 by 2 blocks of a huge grid by how many marked cells they hold, with a pair of coordinates as the key, and counting triples whose sum is divisible by a value, with a remainder as the key."
tags: [data-structures, algorithms, interview-problems, hash-maps, c]
series: "Data Structures and Algorithms"
series_order: 243
teaches: [lc2768-number-of-black-blocks, lc2964-number-of-divisible-triplet-sums]
mentions: [deletion-with-tombstones]
prerequisites: [open-addressing, hash-maps-problems-8]
merged_from: []
---

A hash map stores a value for each key and finds, inserts or updates an entry in expected constant time. [Hashing](/hashing) built one with chaining, and [open addressing](/open-addressing#linear-probing) keeps every entry in a single array: a key goes to its home slot, a collision moves it to the next slot, and an empty slot ends a search. The earlier hash map chapters used that table to count and to look up partners, and the most recent one, [Hash Maps, Round 2, 8](/hash-maps-problems-8), counted animals by their answers and rectangles by their corners.

This chapter has two problems, and in both of them the key is awkward. In the first, the key is a pair of numbers, the position of a 2 by 2 block in a huge grid. In the second, the key is a remainder that can be as large as a billion, so an array indexed by the key cannot exist. Both tables have the shape of the open addressing chapter: a prime number of slots, an array `used[]` that marks the occupied slots, a function `find()` that probes linearly, and a counter stored in each slot.

## Counting blocks by marked cells {#lc2768}

Practise it on LeetCode: 2768. Number of Black Blocks.

A grid has $m$ rows and $n$ columns, and both can be as large as 100000. A small number $k$ of its cells are marked, at most 10000, and each marked cell is given by its row and column. A block is any 2 by 2 square of cells, and we name it by its top left cell $(br, bc)$, so the blocks are the pairs with $0 \le br \le m - 2$ and $0 \le bc \le n - 2$. There are $(m-1)(n-1)$ blocks. For each $j$ from 0 to 4, report how many blocks contain exactly $j$ marked cells.

Take a grid with 4 rows and 4 columns and the marked cells $(0,0)$, $(1,1)$, $(1,2)$ and $(3,3)$. It has 9 blocks. Block $(0,0)$ holds the marked cells $(0,0)$ and $(1,1)$, so its count is 2. Block $(0,1)$ holds $(1,1)$ and $(1,2)$, also 2. Block $(1,1)$ holds the same two cells, so 2 again. The blocks $(0,2)$, $(1,0)$, $(1,2)$ and $(2,2)$ hold one marked cell each, and the blocks $(2,0)$ and $(2,1)$ hold none. The answer is the list 2, 4, 3, 0, 0: two blocks with no marked cell, four with one, three with two, and none with three or four.

### Brute force {#lc2768-brute}

Paint the marked cells into an array of flags with $m$ rows and $n$ columns, then visit every block and add up its four cells. For our 4 by 4 grid that is 16 flags and 9 blocks, which is nothing. For a grid of 100000 by 100000 cells the array has $10^{10}$ flags, which is 10 gigabytes even at one byte each, and the double loop makes $10^{10}$ steps. The cost is proportional to the number of cells, and the problem has only 10000 marked ones, so the program spends nearly all of its time and memory on cells that carry no information.

<details><summary>Brute force program</summary>

```c title="block_counts_brute.c"
#include <stdio.h>

#define MAXG 64   /* the brute force needs m, n <= MAXG */
static char grid[MAXG][MAXG];

/* Brute force: paint the marked cells into a grid, then
   visit every block and count its 4 cells. */
void block_counts_brute(int m, int n, const int r[],
                        const int c[], int k, long out[5])
{
    int i, j, br, bc, got;
    for (i = 0; i < m; i++)
        for (j = 0; j < n; j++)
            grid[i][j] = 0;
    for (i = 0; i < k; i++)
        grid[r[i]][c[i]] = 1;
    for (j = 0; j < 5; j++)
        out[j] = 0;
    for (br = 0; br + 1 < m; br++)
        for (bc = 0; bc + 1 < n; bc++) {
            got = grid[br][bc] + grid[br][bc + 1] +
                  grid[br + 1][bc] + grid[br + 1][bc + 1];
            out[got]++;
        }
}

int main(void)
{
    int r[] = {0, 1, 1, 3}, c[] = {0, 1, 2, 3};
    long out[5];
    int j;
    block_counts_brute(4, 4, r, c, 4, out);
    for (j = 0; j < 5; j++)
        printf("%d marked: %ld block(s)\n", j, out[j]);
    return 0;
}
```

```text output-of="block_counts_brute.c"
0 marked: 2 block(s)
1 marked: 4 block(s)
2 marked: 3 block(s)
3 marked: 0 block(s)
4 marked: 0 block(s)
```

</details>

### The key observation {#lc2768-idea}

Look at the problem from the marked cells. A block can only have a count above 0 if it contains a marked cell. A marked cell $(r, c)$ lies in at most 4 blocks, those whose top left cells are $(r-1, c-1)$, $(r-1, c)$, $(r, c-1)$ and $(r, c)$, and only the ones that fit inside the grid count. So at most $4k$ blocks have a nonzero count, which is 40000 blocks for $k = 10000$, against the $10^{10}$ blocks of the full grid.

That gives the plan. Keep a hash map from a block to its count. For every marked cell, visit its up to 4 blocks and add 1 to each block's count. Each block receives one increment for each marked cell it contains, so its final count is exactly the number of marked cells in it. A block that never appears in the map contains no marked cell. At the end, the numbers of blocks with 1, 2, 3 and 4 marked cells come from reading the map, and the number with 0 marked cells is the total $(m-1)(n-1)$ minus the other four.

The key is a pair. With values up to 100000 in each half, packing the pair into one `int` as $r \cdot n + c$ overflows, so the table stores both halves in the slot (`krow[h]` and `kcol[h]`), compares both when probing, and hashes them together.

### The solution in C {#lc2768-code}

The first function, `find`, is the lookup of the open addressing chapter with a pair as key. It computes a home slot from $r \cdot 1000003 + c$ in unsigned arithmetic, where wrapping around is harmless because the value is only used as a hash, and then reduces it modulo the table size 65521, a prime. It moves to the next slot while the slot is occupied by a different block. It returns either the slot that holds the block or the empty slot where the block belongs. The table has room for 65521 blocks, and at most 40000 are ever stored, so the load factor stays below 0.61.

The function `block_counts` clears the table and the answer, then fills the map. The first part is the setup.

```c id="lc2768-core"
/* A grid of m rows and n columns; the k marked cells
   are (r[i], c[i]), all different. A block is a 2 by 2
   square of cells; its top left cell names it. Fills
   out[j] = number of blocks that hold exactly j marked
   cells, j = 0..4. */
void block_counts(int m, int n, const int r[],
                  const int c[], int k, long out[5])
{
    int i, j, br, bc, h;
    for (h = 0; h < M; h++)
        used[h] = 0;
    for (j = 0; j < 5; j++)
        out[j] = 0;
```

Next come the marking loops, the read-out and the total. The two inner loops try the four candidate blocks of cell $i$, with `br` taking the values $r-1$ and $r$, and `bc` the values $c-1$ and $c$. The test skips a block that starts above or left of the grid (`br < 0` or `bc < 0`) and also a block that would hang over the bottom or right edge (`br > m - 2` or `bc > n - 2`), because a block needs a row and a column after its top left cell. A call to `find` gives the slot. If the slot is empty, the block is new: the code marks it used, records its two coordinates and sets its count to 0. Either way the count then goes up by 1. The final scan over the table adds one to `out[cnt[h]]` for every stored block, and the last statement computes `out[0]` as the number of blocks of the grid minus the others. The type of that total is `long`, because $(m-1)(n-1)$ is close to $10^{10}$ for the largest grid, which does not fit in a 32-bit `int`.

```c id="lc2768-core2"
    for (i = 0; i < k; i++)
        for (br = r[i] - 1; br <= r[i]; br++)
            for (bc = c[i] - 1; bc <= c[i]; bc++) {
                if (br < 0 || bc < 0 ||
                    br > m - 2 || bc > n - 2)
                    continue;
                h = find(br, bc);
                if (!used[h]) {
                    used[h] = 1;
                    krow[h] = br;
                    kcol[h] = bc;
                    cnt[h] = 0;
                }
                cnt[h]++;
            }
    for (h = 0; h < M; h++)
        if (used[h])
            out[cnt[h]]++;
    out[0] = (long)(m - 1) * (n - 1)
             - out[1] - out[2] - out[3] - out[4];
}
```

<details><summary>Full program</summary>

```c title="block_counts.c"
#include <stdio.h>

#define M 65521   /* table size, prime; at most 4 * 10000 blocks */
static int krow[M], kcol[M], used[M], cnt[M];

/* the slot of block (r, c), or the empty slot for it */
static int find(int r, int c)
{
    unsigned h = ((unsigned)r * 1000003u + (unsigned)c) % M;
    while (used[h] && (krow[h] != r || kcol[h] != c))
        h = (h + 1) % M;
    return (int)h;
}

/* A grid of m rows and n columns; the k marked cells
   are (r[i], c[i]), all different. A block is a 2 by 2
   square of cells; its top left cell names it. Fills
   out[j] = number of blocks that hold exactly j marked
   cells, j = 0..4. */
void block_counts(int m, int n, const int r[],
                  const int c[], int k, long out[5])
{
    int i, j, br, bc, h;
    for (h = 0; h < M; h++)
        used[h] = 0;
    for (j = 0; j < 5; j++)
        out[j] = 0;
    for (i = 0; i < k; i++)
        for (br = r[i] - 1; br <= r[i]; br++)
            for (bc = c[i] - 1; bc <= c[i]; bc++) {
                if (br < 0 || bc < 0 ||
                    br > m - 2 || bc > n - 2)
                    continue;
                h = find(br, bc);
                if (!used[h]) {
                    used[h] = 1;
                    krow[h] = br;
                    kcol[h] = bc;
                    cnt[h] = 0;
                }
                cnt[h]++;
            }
    for (h = 0; h < M; h++)
        if (used[h])
            out[cnt[h]]++;
    out[0] = (long)(m - 1) * (n - 1)
             - out[1] - out[2] - out[3] - out[4];
}

int main(void)
{
    int r[] = {0, 1, 1, 3}, c[] = {0, 1, 2, 3};
    long out[5];
    int j;
    block_counts(4, 4, r, c, 4, out);
    for (j = 0; j < 5; j++)
        printf("%d marked: %ld block(s)\n", j, out[j]);
    return 0;
}
```

</details>

```text id="lc2768-out" output-of="block_counts.c"
0 marked: 2 block(s)
1 marked: 4 block(s)
2 marked: 3 block(s)
3 marked: 0 block(s)
4 marked: 0 block(s)
```

<SeeLink src="verify/see/block_counts.c" output="lc2768-out" label="Step through this in See" />

### Trace on our example {#lc2768-trace}

The trace lists the 16 candidate blocks of the four marked cells in order, with the slot of each one that is stored.

Cell $(0,0)$ has 4 candidates, and steps 1 to 3 skip the three whose top left cell has a coordinate of $-1$. Step 4 stores block $(0,0)$ in slot 0 with count 1. Cell $(1,1)$ comes next. Step 5 finds block $(0,0)$ already in slot 0 and raises its count to 2, which is the 2 in the example. Step 6 stores block $(0,1)$ in slot 1. Steps 7 and 8 store blocks $(1,0)$ and $(1,1)$ in slots 17188 and 17189. Those slots are far from slot 0 because the multiplier 1000003 leaves a remainder of 17188 modulo 65521 for every step in the row index, which spreads the rows over the table.

Cell $(1,2)$ follows. Step 9 finds block $(0,1)$ and raises it to 2. Step 10 stores block $(0,2)$. Step 11 finds block $(1,1)$ in slot 17189 and raises it to 2, and step 12 stores block $(1,2)$. Cell $(3,3)$ has only one candidate inside the grid, block $(2,2)$, stored in step 13. Steps 14, 15 and 16 skip the blocks $(2,3)$, $(3,2)$ and $(3,3)$ because each needs a row or a column beyond the grid.

Of the 16 candidates, 6 were skipped, 7 were new and 3 were found again, so the map ends with 7 blocks: three with count 2 and four with count 1. The grid has $(4-1)(4-1) = 9$ blocks, so $9 - 4 - 3 = 2$ blocks never entered the map and have count 0. That gives the answer 2, 4, 3, 0, 0.

<details><summary>Trace of the run</summary>

```text id="lc2768-trace" output-of="block_counts_trace.c"
grid 4 by 4, marked cells: (0,0) (1,1) (1,2) (3,3)
step cell   block  action
   1 (0,0)  (-1,-1)  outside the grid, skipped
   2 (0,0)  (-1, 0)  outside the grid, skipped
   3 (0,0)  ( 0,-1)  outside the grid, skipped
   4 (0,0)  ( 0, 0)  new in the map (slot     0), count 1
   5 (1,1)  ( 0, 0)  found in the map (slot     0), count 2
   6 (1,1)  ( 0, 1)  new in the map (slot     1), count 1
   7 (1,1)  ( 1, 0)  new in the map (slot 17188), count 1
   8 (1,1)  ( 1, 1)  new in the map (slot 17189), count 1
   9 (1,2)  ( 0, 1)  found in the map (slot     1), count 2
  10 (1,2)  ( 0, 2)  new in the map (slot     2), count 1
  11 (1,2)  ( 1, 1)  found in the map (slot 17189), count 2
  12 (1,2)  ( 1, 2)  new in the map (slot 17190), count 1
  13 (3,3)  ( 2, 2)  new in the map (slot 34378), count 1
  14 (3,3)  ( 2, 3)  outside the grid, skipped
  15 (3,3)  ( 3, 2)  outside the grid, skipped
  16 (3,3)  ( 3, 3)  outside the grid, skipped
7 blocks in the map: (0,0)=2 (0,1)=2 (0,2)=1 (1,0)=1 (1,1)=2 (1,2)=1 (2,2)=1
blocks in all: (4 - 1) * (4 - 1) = 9
out[0] = 9 - 4 - 3 - 0 - 0 = 2
0 marked: 2 block(s)
1 marked: 4 block(s)
2 marked: 3 block(s)
3 marked: 0 block(s)
4 marked: 0 block(s)
```

</details>

### Cost and edge cases {#lc2768-cost}

Each marked cell triggers at most 4 map operations, so the marking costs at most $4k$ operations of expected constant time each. The final scan visits all 65521 slots, a constant that does not depend on the grid. The total is $O(k)$ expected time plus that constant, and $O(1)$ memory in terms of the grid, which is never built. For $m = n = 100000$ and $k = 10000$ that is on the order of $10^5$ operations against $10^{10}$ for the brute force.

The edge cases that apply here are these.

- A grid with one row or one column has no blocks, so every count is 0, even when cells are marked. For $m = 1$ the total $(m-1)(n-1)$ is 0, and the skip test rejects every candidate.
- A 2 by 2 grid with all four cells marked has one block with count 4, so the answer is 0, 0, 0, 0, 1.
- With no marked cell the map stays empty and `out[0]` equals the total number of blocks.
- A cell in a corner touches only one block. In a 5 by 5 grid, the marked cell $(0,0)$ gives 1 block with one marked cell and 15 with none, because the grid has 16 blocks.
- A cell far from every edge touches 4 blocks. In a grid of 100000 by 100000 with the one marked cell $(50000, 50000)$, four blocks have count 1 and the other 9999799997 blocks have count 0. That number is larger than $2^{31}-1$, which is why the counts are `long`.

> [!NOTE] Interview corner
> **Say aloud.** "The grid is far too big to store, but only the blocks that contain a marked cell can have a count above 0, and one cell lies in at most 4 blocks. So I walk over the marked cells, add 1 to each of their blocks in a hash map keyed by the block, and read the counts at the end. The blocks missing from the map have count 0, and their number is the total minus the others. The time is linear in the number of marked cells."
>
> **Usual follow-ups.**
> - Why 4 blocks? The top left cell of a block that contains $(r, c)$ is $(r-1 \text{ or } r,\ c-1 \text{ or } c)$, and the ones outside the grid are dropped.
> - Blocks of 3 by 3? A cell lies in at most 9 blocks, and the same map works with 9 candidates per cell.
> - How do you key on a pair of values up to 100000? Store both halves and compare both, or pack the pair into a 64-bit integer.
> - Could a plain array do it? Not when the grid cannot be allocated. A sorted list of block keys is another way to count them.
>
> **Classic mistakes.**
> - Counting blocks that hang over the bottom or right edge of the grid.
> - Computing the total as $mn$ instead of $(m-1)(n-1)$, or computing it in 32 bits.
> - Packing the key as `r * n + c` in an `int`, which overflows for large grids.

<Quiz id="q1" />

<Quiz id="q2" />

## Triples whose sum d divides {#lc2964}

Practise it on LeetCode: 2964. Number of Divisible Triplet Sums.

You are given an array $a$ of $n$ integers, with $n$ at most 1000, values up to $10^9$ in size and negative values allowed, and a divisor $d \ge 1$. Count the triples of positions $i < j < k$ for which $a[i] + a[j] + a[k]$ is divisible by $d$.

Take $a = [3, 1, 4, 1, 5, 9]$ and $d = 5$. There are 20 triples of positions. The ones with a sum divisible by 5 are $3 + 1 + 1 = 5$ at positions 0, 1, 3, then $1 + 4 + 5 = 10$ at positions 1, 2, 4, then $1 + 5 + 9 = 15$ at positions 1, 4, 5, then $4 + 1 + 5 = 10$ at positions 2, 3, 4 and $1 + 5 + 9 = 15$ at positions 3, 4, 5. The answer is 5.

### Brute force {#lc2964-brute}

Try every triple $i < j < k$ and test its sum. There are $n(n-1)(n-2)/6$ triples. For our 6 values that is 20. For $n = 1000$ it is 166167000, which a C program finishes in a second or two, and for $n = 10000$ it would be about $1.7 \times 10^{11}$, which it does not. The program in the box adds residues and reduces after two of them, because three raw values of $10^9$ add up to $3 \times 10^9$, which does not fit in an `int`.

<details><summary>Brute force program</summary>

```c title="div_triples_brute.c"
#include <stdio.h>

/* r mod d as a value in 0..d-1, also for negative r */
static int mod3(int r, int d)
{
    r %= d;
    return r < 0 ? r + d : r;
}

/* Brute force: every triple i < j < k. Residues are
   added, and reduced after 2 of them, so that nothing
   overflows even for d near 1000000000. */
int div_triples_brute(const int a[], int n, int d)
{
    int i, j, k, total = 0;
    for (i = 0; i < n; i++)
        for (j = i + 1; j < n; j++)
            for (k = j + 1; k < n; k++)
                if (((mod3(a[i], d) + mod3(a[j], d)) % d
                     + mod3(a[k], d)) % d == 0)
                    total++;
    return total;
}

int main(void)
{
    int a[] = {3, 1, 4, 1, 5, 9};
    printf("%d triples\n", div_triples_brute(a, 6, 5));
    return 0;
}
```

```text output-of="div_triples_brute.c"
5 triples
```

</details>

### The key observation {#lc2964-idea}

Only the remainders modulo $d$ matter. Write $r = a \bmod d$ with a result between 0 and $d-1$, which for a negative value needs a small correction because C's `%` keeps the sign of the left operand. A triple is good when its three residues add up to a multiple of $d$.

Fix the middle position $j$. For every $k > j$ the triple needs a position $i < j$ whose residue is $(d - (r_j + r_k) \bmod d) \bmod d$, call it the needed residue, because then the three residues add up to 0 modulo $d$. The number of such $i$ is the number of earlier values with that residue. So the program keeps a hash map from a residue to how many of $a[0], \dots, a[j-1]$ have it. For each pair $(j, k)$ it adds the map's count of the needed residue to the total. After the $k$ loop it inserts the residue of $a[j]$ into the map, so the map is ready for the next $j$.

Each triple is counted exactly once. When $j$ is its middle position, the map holds exactly the positions before $j$ and the loop over $k$ covers exactly the positions after $j$, so the triple $(i, j, k)$ is found at the pair $(j, k)$ through its entry $i$.

The residues are numbers up to $d - 1$, and $d$ can be a billion, so an array indexed by the residue would need a billion entries. The map holds at most $n$ different residues, so a table of 2053 slots, a prime larger than twice 1000, is enough.

### The solution in C {#lc2964-code}

The helper `mod` fixes the sign: after `r %= d` a negative result gets `d` added. The helper `find` is the lookup of the previous problem with a single integer key. The function `div_triples` has two parts. The first part covers the double loop that asks the map.

The needed residue is computed from `rj + rk`, which is at most $2d - 2$, below $2 \times 10^9$ and so inside an `int`. The expression `(d - (rj + rk) % d) % d` is the negative of the sum modulo $d$ with the result in the range 0 to $d-1$; the outer `% d` turns the value $d$ into 0 when the sum is already a multiple of $d$. The call `find(need)` gives the slot, and if the slot is in use its counter is added to the total.

```c id="lc2964-core"
/* Counts the triples i < j < k with a[i] + a[j] + a[k]
   divisible by d. The map holds, for each residue, how
   many of a[0..j-1] have it. */
int div_triples(const int a[], int n, int d)
{
    int j, k, h, rj, rk, need, total = 0;
    for (h = 0; h < M; h++)
        used[h] = 0;
    for (j = 0; j < n; j++) {
        rj = mod(a[j], d);
        for (k = j + 1; k < n; k++) {
            rk = mod(a[k], d);
            need = (d - (rj + rk) % d) % d;
            h = find(need);
            if (used[h])
                total += cnt[h];
        }
```

The second part runs after the inner loop. The call `find(rj)` locates the slot for the residue of `a[j]`. If the slot is empty, the residue is new: it is stored and its counter starts at 0. The counter then goes up by 1, so `a[j]` becomes available as the left element for every later middle position. The order matters. The insertion comes after the inner loop, so for the middle position $j$ the map holds only positions before $j$. The total is at most 166167000 for $n = 1000$, which fits in an `int`.

```c id="lc2964-core2"
        h = find(rj);          /* now a[j] joins the map */
        if (!used[h]) {
            used[h] = 1;
            key[h] = rj;
            cnt[h] = 0;
        }
        cnt[h]++;
    }
    return total;
}
```

<details><summary>Full program</summary>

```c title="div_triples.c"
#include <stdio.h>

#define M 2053    /* table size, prime; n <= 1000 */
static int key[M], used[M], cnt[M];

/* r mod d as a value in 0..d-1, also for negative r */
static int mod(int r, int d)
{
    r %= d;
    return r < 0 ? r + d : r;
}

/* the slot of residue x, or the empty slot for it */
static int find(int x)
{
    int h = (int)((unsigned)x % M);
    while (used[h] && key[h] != x)
        h = (h + 1) % M;
    return h;
}

/* Counts the triples i < j < k with a[i] + a[j] + a[k]
   divisible by d. The map holds, for each residue, how
   many of a[0..j-1] have it. */
int div_triples(const int a[], int n, int d)
{
    int j, k, h, rj, rk, need, total = 0;
    for (h = 0; h < M; h++)
        used[h] = 0;
    for (j = 0; j < n; j++) {
        rj = mod(a[j], d);
        for (k = j + 1; k < n; k++) {
            rk = mod(a[k], d);
            need = (d - (rj + rk) % d) % d;
            h = find(need);
            if (used[h])
                total += cnt[h];
        }
        h = find(rj);          /* now a[j] joins the map */
        if (!used[h]) {
            used[h] = 1;
            key[h] = rj;
            cnt[h] = 0;
        }
        cnt[h]++;
    }
    return total;
}

int main(void)
{
    int a[] = {3, 1, 4, 1, 5, 9};
    printf("%d triples\n", div_triples(a, 6, 5));
    return 0;
}
```

</details>

```text id="lc2964-out" output-of="div_triples.c"
5 triples
```

<SeeLink src="verify/see/div_triples.c" output="lc2964-out" label="Step through this in See" />

### Trace on our example {#lc2964-trace}

The residues of $[3, 1, 4, 1, 5, 9]$ modulo 5 are $3, 1, 4, 1, 0, 4$, and the map starts empty.

For $j = 0$ the map is empty, so the five lookups for $k = 1, \dots, 5$ find nothing (steps 1 to 5), and the residue 3 joins the map. For $j = 1$ the residue is 1. At $k = 2$ the needed residue is 0, and the map holds none. At $k = 3$ the residues are 1 and 1, so the needed residue is 3 and the map holds one 3, which is $a[0]$. The total becomes 1: this is the triple $3 + 1 + 1$. The steps for $k = 4$ and $k = 5$ need 4 and 0 and find nothing. Then the residue 1 joins the map.

For $j = 2$ the residue is 4. At $k = 4$ the residue is 0, so the needed residue is 1, and the map holds one 1, which gives the triple $1 + 4 + 5$ and a total of 2. The other two steps find nothing. The residue 4 joins the map. For $j = 3$ the residue is 1. At $k = 4$ it needs 4, the map holds one 4, and the total becomes 3. The residue 1 joins, and the map now holds two ones.

The best step is the last one, step 15, with $j = 4$ and $k = 5$. The residues are 0 and 4, so the needed residue is 1, and the map holds the residue 1 twice, for the positions 1 and 3. Both give a valid triple, the positions 1, 4, 5 and the positions 3, 4, 5, each with sum 15, and the total jumps from 3 to 5. The program finds both with one lookup, because the map stores a count and not a list of positions. The two joins that follow do not change the answer, which is 5.

<details><summary>Trace of the run</summary>

```text id="lc2964-trace" output-of="div_triples_trace.c"
a = 3 1 4 1 5 9, d = 5, residues a[i] mod 5 = 3 1 4 1 0 4
step j k  rj rk  need  count of need in map  total  map after (residue:count)
   1 0 1   3  1     1     0                      0    {}
   2 0 2   3  4     3     0                      0    {}
   3 0 3   3  1     1     0                      0    {}
   4 0 4   3  0     2     0                      0    {}
   5 0 5   3  4     3     0                      0    {}
     a[0] = 3 joins the map as residue 3, map {3:1}
   6 1 2   1  4     0     0                      0    {3:1}
   7 1 3   1  1     3     1                      1    {3:1}
   8 1 4   1  0     4     0                      1    {3:1}
   9 1 5   1  4     0     0                      1    {3:1}
     a[1] = 1 joins the map as residue 1, map {1:1 3:1}
  10 2 3   4  1     0     0                      1    {1:1 3:1}
  11 2 4   4  0     1     1                      2    {1:1 3:1}
  12 2 5   4  4     2     0                      2    {1:1 3:1}
     a[2] = 4 joins the map as residue 4, map {1:1 3:1 4:1}
  13 3 4   1  0     4     1                      3    {1:1 3:1 4:1}
  14 3 5   1  4     0     0                      3    {1:1 3:1 4:1}
     a[3] = 1 joins the map as residue 1, map {1:2 3:1 4:1}
  15 4 5   0  4     1     2                      5    {1:2 3:1 4:1}
     a[4] = 5 joins the map as residue 0, map {0:1 1:2 3:1 4:1}
     a[5] = 9 joins the map as residue 4, map {0:1 1:2 3:1 4:2}
5 triples
```

</details>

### Cost and edge cases {#lc2964-cost}

For each $j$ the inner loop runs $n - j - 1$ times, and each round does one `mod` and one lookup. The sum $\sum_j (n - j - 1)$ is $n(n-1)/2$, which is 499500 lookups for $n = 1000$, plus $n$ insertions. With at most 1000 entries in 2053 slots the load factor is below 0.5, so each operation takes expected constant time. The total is $O(n^2)$ expected time, about 500000 operations against 166 million for the brute force, and the memory is the three arrays of 2053 integers.

The edge cases that apply here are these.

- Fewer than three values give 0, and so does an empty array. For $[1, 2]$ with $d = 3$ the outer loop never finds a $k$ that gives a triple.
- With $d = 1$ every sum is divisible, so the answer is the number of triples. For five values that is 10.
- All values equal: for $[0, 0, 0, 0]$ with $d = 7$ every triple works, and the answer is 4. For five sevens and $d = 21$ the sum of any three is 21, so the answer is 10.
- Negative values rely on `mod`. For $[-1, -2, 3, 6]$ and $d = 3$ the triples $-1 - 2 + 3 = 0$ and $-1 - 2 + 6 = 3$ both count, and the answer is 2. Without the correction, C would produce residues $-1$ and $-2$ and the lookups would miss.
- The largest values: three copies of $10^9$ with $d = 10^9$ give 1 triple, since the sum is $3 \times 10^9$ and the residues are all 0. Adding the raw values would overflow an `int`; adding residues does not.

> [!NOTE] Interview corner
> **Say aloud.** "Only the remainders modulo $d$ matter. I fix the middle index, keep a hash map of the residues to its left with their counts, and scan the indices to its right. For each right index the left residue I need is the negative of the sum of the other two, modulo $d$, and I add its count. Each triple is counted once, at its middle index, so the time is quadratic instead of cubic. A map is needed because $d$ can be a billion."
>
> **Usual follow-ups.**
> - Negative numbers? Reduce with `r %= d` and add $d$ when the result is negative.
> - Pairs instead of triples? One pass with the same map, with $n$ lookups.
> - Small $d$, say at most 1000? Count how many values have each residue, then loop over pairs of residues, which is $O(n + d^2)$.
> - Can you do better than quadratic in general? Not with this idea; the question is a three-sum variant, for which quadratic is the usual target.
>
> **Classic mistakes.**
> - Using $(r_j + r_k) \bmod d$ itself as the needed residue, instead of its negative.
> - Starting the $k$ loop at $j$, which counts pairs as triples.
> - Adding the raw values, which overflows for values near a billion, or using `%` on negative values without correcting it.

<Quiz id="q3" />

<Quiz id="q4" />

## What the two tables have in common {#common}

Both problems keep the same table: a prime number of slots, linear probing and a count in every slot. What changes is the key. For the grid, a block is named by two coordinates, so the slot stores both and the home slot comes from hashing them together. For the triples, the key is a residue, and a map is the right tool because the residue range is far larger than the number of values.

The first problem shrinks a grid of $10^{10}$ cells to the at most four blocks touched by each marked cell, and it gets the blocks with no marked cell by subtraction from the total. The second problem fixes the middle index so that every triple has exactly one place where it is counted, and it replaces the search for a matching left element with a lookup of a count.

<Quiz id="q5" />
