---
title: "Topological Sort, Round 2, 6: Spreadsheet with Formula Dependencies"
slug: "topological-sort-problems-6"
date: "2026-12-24"
updated: "2026-12-24"
description: "Keeps a spreadsheet of sum formulas correct after every change by finding the cells downstream of the changed cell and recomputing each of them once, in the order Kahn's algorithm gives."
tags: [data-structures, algorithms, interview-problems, topological-sort, c]
series: "Data Structures and Algorithms"
series_order: 305
teaches: [lc631-design-excel-sum-formula]
mentions: [dag, topological-sort-dfs, kahn-algorithm, cycle-detection-directed]
prerequisites: [topological-sort-and-scc, topological-sort-problems-5]
merged_from: []
---

A topological sort puts the vertices of a directed acyclic graph in a line so that every arrow points forward, and [Kahn's algorithm](/topological-sort-and-scc#kahn) builds that line with a queue of the vertices whose in-degree has dropped to zero. Earlier chapters used it to order courses, to cook recipes from supplies and to read a hidden alphabet, and [the previous chapter](/topological-sort-problems-5) pruned the leaves of a tree with the same queue discipline. In this chapter the vertices are the cells of a spreadsheet. An arrow says that one cell's formula uses another cell. When a cell changes, the cells downstream of it have to be recomputed, and each one has to wait until its own inputs are correct. The chapter has one problem: a spreadsheet that keeps every formula up to date.

## A spreadsheet whose formulas follow their inputs {#lc631}

Practise it on LeetCode: 631. Design Excel Sum Formula.

A sheet has rows numbered from 1 and columns lettered from A, at most 26 rows and 26 columns, and every cell starts at 0. Four operations are supported. `init` fixes the size of the sheet. `put` writes a plain number into a cell and throws away any formula that cell had. `total` turns a cell into a formula that is the sum of some references and returns that sum. `get` reads the number a cell shows. A reference is either one cell such as `B3` or a block such as `A1:C2`, which means every cell inside the block, corners included. A cell that is named twice is counted twice. Whenever a cell changes, every formula that uses it, directly or through other formulas, must show the new value at once. Formulas never form a loop, so a cell never depends on itself, directly or through other cells.

Our example is a sheet with 3 rows and columns `A` to `C`. We write the number 2 into `A1` and the number 3 into `B1`. Then we give three cells formulas.

| Cell | Formula | Value |
|---|---|---|
| `A2` | `A1` + `B1` | 5 |
| `B2` | the block `A1:B1` + `A2` | 10 |
| `A3` | `A2` + `B2` + `A2` | 20 |

The value of `B2` is $2 + 3 + 5 = 10$, because the block `A1:B1` holds 2 and 3 and `A2` holds 5. The value of `A3` is $5 + 10 + 5 = 20$, with `A2` counted twice. Now we write 7 into `A1`. The new values must be 10 for `A2`, 20 for `B2` and 40 for `A3`. The question for the whole chapter is in which order these three cells must be recomputed so that none of them uses a stale number.

Draw an arrow from every cell that a formula uses to the cell that holds the formula. The arrows are `A1` to `A2`, `B1` to `A2`, `A1` to `B2`, `B1` to `B2`, `A2` to `B2`, `A2` to `A3` (twice) and `B2` to `A3`. The picture has a diamond: `A1` reaches `A3` through `A2` and also through `B2`, and `B2` needs `A2` itself.

### Brute force {#lc631-brute}

The simplest correct program keeps every formula as text and ignores order completely. After every change it sweeps the whole sheet in row order and recomputes each formula cell from the values the cells hold at that moment. If the sweep changed any value, it sweeps again, and it stops when a full sweep changes nothing. Because formulas never loop, the values do settle.

On our example the program below needs 2 sweeps after `A1` becomes 7. The first sweep visits `A2`, then `B2`, then `A3`, which happens to be an order in which every input is ready, so all three values are right after one sweep. The second sweep changes nothing and ends the loop.

An unlucky layout shows the real cost. Take a column of ten cells in which `A1` is `A2` + `A2`, `A2` is `A3` + `A3`, and so on down to `A9` being `A10` + `A10`, and then change `A10`. The row-order sweep visits `A1` first, whose input `A2` is still old, so each sweep fixes exactly one more cell, starting from the bottom. Nine formulas need 9 sweeps to settle and one more sweep to see that nothing moves, which makes 10 sweeps for a single change. Every sweep touches every formula on the sheet, so one change costs about (depth + 1) sweeps times (cells times references per formula). A full 26 by 26 sheet has 676 cells, and the cost is paid even when the changed cell sits in a far corner that nothing else uses.

A second naive idea is to store no values and compute a cell recursively on every `get`. Then a read costs the length of the whole chain, and a diamond makes the recursion visit the shared cell twice, once per path, so a chain of diamonds doubles the work at every level.

<details><summary>Brute force program</summary>

```c title="sheet_brute.c"
/* sheet_brute.c: the same spreadsheet without any order. After every change the whole sheet
   is swept, every formula cell recomputed from the values of the moment, again and again,
   until one full sweep changes nothing. */
#include <stdio.h>
#include <string.h>

#define BMAXR 26
#define BMAXC 26
#define BMAXCELL (BMAXR * BMAXC)
#define BMAXREF 8
#define BREFLEN 8

static int brows, bcols;
static int bval[BMAXCELL];                       /* the number shown */
static int bform[BMAXCELL];                      /* 1 when the cell holds a formula */
static int bnref[BMAXCELL];                      /* how many references the formula has */
static char bref[BMAXCELL][BMAXREF][BREFLEN];    /* the references, as written: "B3", "A1:C2" */

static int bcell(int r, char c)
{
    return (r - 1) * bcols + (c - 'A');
}

void brute_init(int r, char lastcol)
{
    int d;
    brows = r;
    bcols = lastcol - 'A' + 1;
    for (d = 0; d < brows * bcols; d++) {
        bval[d] = 0;
        bform[d] = 0;
        bnref[d] = 0;
    }
}

/* the sum of the cells one reference names, from the values of this moment */
static int ref_sum(const char *ref)
{
    int r1 = 0, r2 = 0, c1, c2, r, c, total = 0;
    c1 = ref[0] - 'A';
    for (ref++; *ref >= '0' && *ref <= '9'; ref++)
        r1 = r1 * 10 + (*ref - '0');
    c2 = c1;
    r2 = r1;
    if (*ref == ':') {
        c2 = ref[1] - 'A';
        for (ref += 2, r2 = 0; *ref >= '0' && *ref <= '9'; ref++)
            r2 = r2 * 10 + (*ref - '0');
    }
    for (r = r1; r <= r2; r++)
        for (c = c1; c <= c2; c++)
            total += bval[(r - 1) * bcols + c];
    return total;
}

static int sweeps;                               /* how many full sweeps the last change needed */

static void settle(void)
{
    int d, i, changed = 1, v;
    sweeps = 0;
    while (changed) {
        changed = 0;
        sweeps++;
        for (d = 0; d < brows * bcols; d++) {
            if (!bform[d])
                continue;
            v = 0;
            for (i = 0; i < bnref[d]; i++)
                v += ref_sum(bref[d][i]);
            if (v != bval[d]) {
                bval[d] = v;
                changed = 1;
            }
        }
    }
}

void brute_put(int r, char c, int v)
{
    int d = bcell(r, c);
    bform[d] = 0;
    bnref[d] = 0;
    bval[d] = v;
    settle();
}

int brute_total(int r, char c, const char *refs[], int k)
{
    int d = bcell(r, c), i;
    bform[d] = 1;
    bnref[d] = k;
    for (i = 0; i < k; i++)
        strcpy(bref[d][i], refs[i]);
    settle();
    return bval[d];
}

int brute_get(int r, char c)
{
    return bval[bcell(r, c)];
}

int brute_sweeps(void)
{
    return sweeps;
}

int main(void)
{
    const char *f1[] = {"A1", "B1"};
    const char *f2[] = {"A1:B1", "A2"};
    const char *f3[] = {"A2", "B2", "A2"};
    brute_init(3, 'C');
    brute_put(1, 'A', 2);
    brute_put(1, 'B', 3);
    printf("A2 = A1 + B1: %d\n", brute_total(2, 'A', f1, 2));
    printf("B2 = A1:B1 + A2: %d\n", brute_total(2, 'B', f2, 2));
    printf("A3 = A2 + B2 + A2: %d\n", brute_total(3, 'A', f3, 3));
    brute_put(1, 'A', 7);
    printf("A1 = 7 now: A2 %d, B2 %d, A3 %d\n", brute_get(2, 'A'), brute_get(2, 'B'), brute_get(3, 'A'));
    printf("the last change took %d sweeps\n", brute_sweeps());
    return 0;
}
```

```text output-of="sheet_brute.c"
A2 = A1 + B1: 5
B2 = A1:B1 + A2: 10
A3 = A2 + B2 + A2: 20
A1 = 7 now: A2 10, B2 20, A3 40
the last change took 2 sweeps
```

</details>

<Quiz id="q1" />

### The key observation {#lc631-idea}

Say it the way an interviewer wants to hear it. The cells and the "uses" arrows form a directed acyclic graph, because the problem promises that no formula loops. When cell `x` changes, only the cells reachable from `x` along the arrows can change, and every other cell keeps its value without being looked at. Inside the reachable set, a cell may be recomputed only after all of its inputs that lie in the set are final. That condition is the definition of a topological order, so Kahn's algorithm started at `x` produces a valid recomputation order, and the cell is recomputed at the moment it is popped from the queue.

The solution therefore has three passes over the same small graph.

1. Pass 1 finds the downstream set with a breadth-first search from `x`.
2. Pass 2 counts, for each cell of the set, how many distinct cells of the set its formula uses. This is the in-degree inside the set.
3. Pass 3 runs Kahn's algorithm from `x`. Popping a cell recomputes it, and every cell whose in-degree reaches 0 joins the queue.

The in-degree is counted inside the set only, because an input outside the set did not change and is already final. If pass 2 counted such an input, the cell would wait for a pop that never comes, and it would keep its stale value.

The order matters. After `A1` becomes 7, suppose `B2` is recomputed before `A2`. Then `B2` is $7 + 3 + 5 = 15$ because `A2` still holds its old 5, and the answer is wrong. `A2` becomes 10 afterwards, so `B2` has to be computed a second time to reach 20, and the same happens to `A3`. Kahn's order `A1`, `A2`, `B2`, `A3` computes each downstream cell once, with every input already correct. The same order is the reason the work does not double on a chain of diamonds.

<Quiz id="q2" />

### The solution in C {#lc631-code}

The program keeps three tables. The `uses` table is the adjacency matrix of the graph from the [chapter on topological sort](/topological-sort-and-scc#kahn), with a count in place of a 0 or 1 entry, so that a cell named twice in a formula is counted twice. A cell is identified by the number $(r - 1) \cdot \text{cols} + (c - \text{'A'})$, where `r` is the row and `c` the column letter. In our sheet with 3 columns, `A1` is cell 0, `A2` is cell 3, `B2` is cell 4 and `A3` is cell 6.

```c id="lc631-core"
static int rows, cols;                 /* the sheet is rows x cols, cell id = (r - 1) * cols + (c - 'A') */
static int value[MAXCELL];             /* the number the cell shows */
static int uses[MAXCELL][MAXCELL];     /* uses[d][s] = how many times d's formula counts cell s */
```

Reading a reference turns text into counts. A reference such as `B3` names one cell, and a reference such as `A1:C2` names every cell in a block, so the function reads the first corner, optionally reads a second corner after the colon, and adds one to `uses[d][...]` for every cell in the rectangle. The helper `number` reads the digits of a row number. The function `evaluate` computes a formula from the values held right now: it multiplies each count by the value of that cell and adds the products.

```c id="lc631-core-b"
/* "B3" names one cell, "A1:C2" every cell of that block: each is counted once more in d */
static void add_refs(int d, const char *ref)
{
    int r1, r2, c1, c2, r, c;
    c1 = ref[0] - 'A';
    ref = number(ref + 1, &r1);
    c2 = c1;
    r2 = r1;
    if (*ref == ':') {
        c2 = ref[1] - 'A';
        number(ref + 2, &r2);
    }
    for (r = r1; r <= r2; r++)
        for (c = c1; c <= c2; c++)
            uses[d][(r - 1) * cols + c]++;
}

static int evaluate(int d)             /* d's formula, from the values the cells hold now */
{
    int s, total = 0;
    for (s = 0; s < rows * cols; s++)
        total += uses[d][s] * value[s];
    return total;
}
```

The function `propagate` carries the idea. The first half builds the reachable set and the in-degrees. The array `reach` marks the cells that can change, and `queue` serves both searches. Pass 1 pops a cell `u` and scans the column `uses[d][u]` to find every formula `d` that uses `u`. Pass 2 then counts, for each reached cell other than `x`, the distinct reached cells its formula uses. The test `reach[s] && uses[d][s]` is the line that keeps inputs outside the set out of the count.

```c id="lc631-core-c"
static void propagate(int x)
{
    int reach[MAXCELL], indeg[MAXCELL];
    int queue[MAXCELL];
    int front = 0, rear = 0, u, d, s;
    for (d = 0; d < rows * cols; d++) {
        reach[d] = 0;
        indeg[d] = 0;
    }
    reach[x] = 1;
    queue[rear++] = x;
    while (front < rear) {                     /* pass 1: which cells can change at all */
        u = queue[front++];
        for (d = 0; d < rows * cols; d++)
            if (uses[d][u] && !reach[d]) {
                reach[d] = 1;
                queue[rear++] = d;
            }
    }
    for (d = 0; d < rows * cols; d++)          /* pass 2: in-degree inside that set only */
        if (reach[d] && d != x)
            for (s = 0; s < rows * cols; s++)
                if (reach[s] && uses[d][s])
                    indeg[d]++;
```

The second half is Kahn's algorithm. The queue restarts with `x`, whose value is already final. Every other popped cell is recomputed with `evaluate` before it is used, which is safe because all of its inputs have been popped earlier. Then each formula that uses the popped cell loses one unit of in-degree, and a formula that reaches 0 is queued. Every formula `d` with `uses[d][u]` set is downstream of `u`, so it belongs to the set and its in-degree is meaningful.

```c id="lc631-core-d"
    front = rear = 0;
    queue[rear++] = x;
    while (front < rear) {                     /* pass 3: Kahn, recompute a cell when it is popped */
        u = queue[front++];
        if (u != x)
            value[u] = evaluate(u);
        for (d = 0; d < rows * cols; d++)
            if (uses[d][u] && --indeg[d] == 0)
                queue[rear++] = d;
    }
}
```

The public operations are short. Both `sheet_put` and `sheet_total` first clear the row of `uses` for the target cell, which drops the old formula and its arrows. `sheet_put` stores the number. `sheet_total` fills the row from the references, evaluates the new formula from the current values and stores the result. Both then call `propagate`, because other formulas may already use this cell. Reading a cell, `sheet_get`, is a single array access. The remaining functions, `sheet_init` and `main`, are in the full program below.

```c id="lc631-core-e"
void sheet_put(int r, char c, int v)   /* a plain number: any old formula is dropped */
{
    int d = cell_id(r, c), s;
    for (s = 0; s < rows * cols; s++)
        uses[d][s] = 0;
    value[d] = v;
    propagate(d);
}

/* the cell becomes the sum of the k references and the sum is returned */
int sheet_total(int r, char c,
                const char *refs[], int k)
{
    int d = cell_id(r, c), s, i;
    for (s = 0; s < rows * cols; s++)
        uses[d][s] = 0;
    for (i = 0; i < k; i++)
        add_refs(d, refs[i]);
    value[d] = evaluate(d);
    propagate(d);
    return value[d];
}
```

<details><summary>Full program</summary>

```c title="sheet.c"
/* sheet.c: a small spreadsheet whose formula cells are recomputed in topological order. */
#include <stdio.h>

#define MAXR 26
#define MAXC 26
#define MAXCELL (MAXR * MAXC)

static int rows, cols;                 /* the sheet is rows x cols, cell id = (r - 1) * cols + (c - 'A') */
static int value[MAXCELL];             /* the number the cell shows */
static int uses[MAXCELL][MAXCELL];     /* uses[d][s] = how many times d's formula counts cell s */

static int cell_id(int r, char c)
{
    return (r - 1) * cols + (c - 'A');
}

void sheet_init(int r, char lastcol)
{
    int d, s;
    rows = r;
    cols = lastcol - 'A' + 1;
    for (d = 0; d < rows * cols; d++) {
        value[d] = 0;
        for (s = 0; s < rows * cols; s++)
            uses[d][s] = 0;
    }
}

static const char *number(const char *p, int *out)
{
    *out = 0;                          /* the digits at p, as a number */
    while (*p >= '0' && *p <= '9')
        *out = *out * 10 + (*p++ - '0');
    return p;
}

/* "B3" names one cell, "A1:C2" every cell of that block: each is counted once more in d */
static void add_refs(int d, const char *ref)
{
    int r1, r2, c1, c2, r, c;
    c1 = ref[0] - 'A';
    ref = number(ref + 1, &r1);
    c2 = c1;
    r2 = r1;
    if (*ref == ':') {
        c2 = ref[1] - 'A';
        number(ref + 2, &r2);
    }
    for (r = r1; r <= r2; r++)
        for (c = c1; c <= c2; c++)
            uses[d][(r - 1) * cols + c]++;
}

static int evaluate(int d)             /* d's formula, from the values the cells hold now */
{
    int s, total = 0;
    for (s = 0; s < rows * cols; s++)
        total += uses[d][s] * value[s];
    return total;
}

/* Cell x has a new value. Every cell downstream of x is recomputed once, in an order
   where all of its inputs are already final: Kahn's algorithm on those cells. */
static void propagate(int x)
{
    int reach[MAXCELL], indeg[MAXCELL];
    int queue[MAXCELL];
    int front = 0, rear = 0, u, d, s;
    for (d = 0; d < rows * cols; d++) {
        reach[d] = 0;
        indeg[d] = 0;
    }
    reach[x] = 1;
    queue[rear++] = x;
    while (front < rear) {                     /* pass 1: which cells can change at all */
        u = queue[front++];
        for (d = 0; d < rows * cols; d++)
            if (uses[d][u] && !reach[d]) {
                reach[d] = 1;
                queue[rear++] = d;
            }
    }
    for (d = 0; d < rows * cols; d++)          /* pass 2: in-degree inside that set only */
        if (reach[d] && d != x)
            for (s = 0; s < rows * cols; s++)
                if (reach[s] && uses[d][s])
                    indeg[d]++;
    front = rear = 0;
    queue[rear++] = x;
    while (front < rear) {                     /* pass 3: Kahn, recompute a cell when it is popped */
        u = queue[front++];
        if (u != x)
            value[u] = evaluate(u);
        for (d = 0; d < rows * cols; d++)
            if (uses[d][u] && --indeg[d] == 0)
                queue[rear++] = d;
    }
}

void sheet_put(int r, char c, int v)   /* a plain number: any old formula is dropped */
{
    int d = cell_id(r, c), s;
    for (s = 0; s < rows * cols; s++)
        uses[d][s] = 0;
    value[d] = v;
    propagate(d);
}

/* the cell becomes the sum of the k references and the sum is returned */
int sheet_total(int r, char c,
                const char *refs[], int k)
{
    int d = cell_id(r, c), s, i;
    for (s = 0; s < rows * cols; s++)
        uses[d][s] = 0;
    for (i = 0; i < k; i++)
        add_refs(d, refs[i]);
    value[d] = evaluate(d);
    propagate(d);
    return value[d];
}

int sheet_get(int r, char c)
{
    return value[cell_id(r, c)];
}

int main(void)
{
    const char *f1[] = {"A1", "B1"};
    const char *f2[] = {"A1:B1", "A2"};
    const char *f3[] = {"A2", "B2", "A2"};
    sheet_init(3, 'C');
    sheet_put(1, 'A', 2);
    sheet_put(1, 'B', 3);
    printf("A2 = A1 + B1: %d\n", sheet_total(2, 'A', f1, 2));
    printf("B2 = A1:B1 + A2: %d\n", sheet_total(2, 'B', f2, 2));
    printf("A3 = A2 + B2 + A2: %d\n", sheet_total(3, 'A', f3, 3));
    sheet_put(1, 'A', 7);
    printf("A1 = 7 now: A2 %d, B2 %d, A3 %d\n", sheet_get(2, 'A'), sheet_get(2, 'B'), sheet_get(3, 'A'));
    return 0;
}
```

</details>

```text id="lc631-out" output-of="sheet.c"
A2 = A1 + B1: 5
B2 = A1:B1 + A2: 10
A3 = A2 + B2 + A2: 20
A1 = 7 now: A2 10, B2 20, A3 40
```

<SeeLink src="verify/see/sheet.c" output="lc631-out" label="Step through this in See" />

<Quiz id="q3" />

### Trace on our example {#lc631-trace}

The trace prints the whole sheet after every operation. The first two `put` calls and the three `total` calls find nothing downstream, because no formula uses the cell being written yet. Pass 1 reports "nothing" each time, and the formula cells receive their values straight from `evaluate`: 5 for `A2`, then 10 for `B2`, then 20 for `A3`. The trace also shows the counts that the formula of `A3` stores, `A2` once for each mention, so `A2` has the count 2 and `B2` the count 1.

The last operation is the interesting one, `put A1 = 7`.

1. Pass 1 starts at `A1` and finds the downstream set `A2`, `B2`, `A3`.
2. Pass 2 counts in-degrees inside the set `A2`, `B2`, `A3`. The cell `A2` uses `A1` and `B1`, and only `A1` is in the set, so its in-degree is 1. The cell `B2` uses `A1` and `A2` from the set and `B1` from outside, so its in-degree is 2. The cell `A3` uses `A2` and `B2`, so its in-degree is 2, although `A2` is counted twice in the sum.
3. Pop `A1`. It is already final. The cell `A2` drops from 1 to 0 and joins the queue, and `B2` drops from 2 to 1.
4. Pop `A2`. It is recomputed as $7 + 3 = 10$. The cell `B2` drops from 1 to 0 and joins the queue, and `A3` drops from 2 to 1.
5. Pop `B2`. It is recomputed as $7 + 3 + 10 = 20$. The cell `A3` drops from 1 to 0 and joins the queue.
6. Pop `A3`. It is recomputed as $10 + 20 + 10 = 40$.

The pops follow the order `A1`, `A2`, `B2`, `A3`, and each downstream cell is recomputed exactly once. The three `get` calls at the end return 10, 20 and 40, as the output block above shows.

<details><summary>Trace of the run</summary>

```text id="lc631-trace" output-of="sheet_trace.c"
init: 3 rows, columns A..C, every cell 0
put A1 = 2
   pass 1, downstream of A1: nothing
   row 1: A1=2 B1=0 C1=0
   row 2: A2=0 B2=0 C2=0
   row 3: A3=0 B3=0 C3=0
put B1 = 3
   pass 1, downstream of B1: nothing
   row 1: A1=2 B1=3 C1=0
   row 2: A2=0 B2=0 C2=0
   row 3: A3=0 B3=0 C3=0
total A2 = A1 B1
   A2 counts: A1 x1, B1 x1
   evaluate: A2 = 5
   pass 1, downstream of A2: nothing
   row 1: A1=2 B1=3 C1=0
   row 2: A2=5 B2=0 C2=0
   row 3: A3=0 B3=0 C3=0
returned 5
total B2 = A1:B1 A2
   B2 counts: A1 x1, B1 x1, A2 x1
   evaluate: B2 = 10
   pass 1, downstream of B2: nothing
   row 1: A1=2 B1=3 C1=0
   row 2: A2=5 B2=10 C2=0
   row 3: A3=0 B3=0 C3=0
returned 10
total A3 = A2 B2 A2
   A3 counts: A2 x2, B2 x1
   evaluate: A3 = 20
   pass 1, downstream of A3: nothing
   row 1: A1=2 B1=3 C1=0
   row 2: A2=5 B2=10 C2=0
   row 3: A3=20 B3=0 C3=0
returned 20
put A1 = 7
   pass 1, downstream of A1: A2 B2 A3
   pass 2, in-degree inside that set: A2 1 B2 2 A3 2
   pop A1: already final, A2 1 -> 0 push A2, B2 2 -> 1
   pop A2: recompute, A2 = 10, B2 1 -> 0 push B2, A3 2 -> 1
   pop B2: recompute, B2 = 20, A3 1 -> 0 push A3
   pop A3: recompute, A3 = 40
   row 1: A1=7 B1=3 C1=0
   row 2: A2=10 B2=20 C2=0
   row 3: A3=40 B3=0 C3=0
get A2 = 10, get B2 = 20, get A3 = 40
```

</details>

<Quiz id="q4" />

### Cost and edge cases {#lc631-cost}

Let $C$ be the number of cells, at most $26 \cdot 26 = 676$. Let $S$ be the number of cells downstream of the changed cell, including that cell.

- `evaluate` scans one row of `uses`, which costs $O(C)$.
- Pass 1 pops each of the $S$ cells once, and each pop scans a column of `uses`, which costs $O(C)$. The pass costs $O(S \cdot C)$.
- Pass 2 scans one row for each reached cell, which is again $O(S \cdot C)$.
- Pass 3 pops $S$ cells. Each pop runs one `evaluate` and one column scan, both $O(C)$, so the pass costs $O(S \cdot C)$.

One change therefore costs $O(S \cdot C)$. In the worst case $S$ is close to $C$ and the cost is $O(C^2)$, which is $676 \cdot 676 = 456976$ elementary steps, about 457000. When nobody uses the changed cell, $S$ is 1 and the cost is a single scan of $O(C)$. Reading with `get` costs $O(1)$. The `uses` table holds $C \cdot C$ integers, which is $676 \cdot 676 \cdot 4 = 1827904$ bytes, about 1.8 MB for 4-byte integers, and that is acceptable for a sheet of this size. The brute force needs up to depth plus 1 sweeps of $O(C \cdot \text{refs})$ each, and it cannot know that it is finished until one extra sweep has found no change.

If the table were replaced by adjacency lists, one list of readers for every cell, each pass would visit every arrow of the downstream set once and the cost of a change would drop to $O(S + E)$, where $E$ counts the arrows inside the set.

Edge cases that the design handles:

- **A number written over a formula.** `sheet_put` clears the row of `uses`, so the cell loses its arrows. A cell that used it keeps its arrow and is recomputed with the new plain value.
- **A new formula on a cell that already has one.** The old references are cleared first, so a cell given a formula that uses only `C1` no longer reacts to `A1`, although `A1` may still reach other cells through other paths.
- **Empty cells.** Every cell starts at 0, so a formula over empty cells is 0, and it becomes the right sum when those cells are filled later.
- **A block of one cell.** `B2:B2` is the same as `B2`.
- **A repeated reference.** `A2, B2, A2` counts `A2` twice, because `add_refs` adds one for every mention.
- **Negative numbers.** Sums are plain integer sums. With `A1` equal to -5 and `B1` equal to 3, the formula `A1` + `B1` is -2.
- **The smallest and the largest sheet.** A sheet with 1 row and 1 column has no arrows at all. On a full 26 by 26 sheet that holds 1 in every cell, a formula over the block `A1:Y26` gives $25 \cdot 26 = 650$, and after `A1` is changed to 11 it gives $650 + 10 = 660$.
- **Overflow.** The values are `int`, so a sum of many large numbers can overflow. A production version would use a wider type.

> [!NOTE] Interview corner
> **Say aloud.** "Cells are vertices, and 'this formula uses that cell' is an arrow with a count. The problem promises no loops, so the graph is a DAG. When a cell changes I collect the downstream set with a breadth-first search, count in-degrees inside that set only, and run Kahn's algorithm from the changed cell. Each cell is recomputed when it is popped, so all of its inputs are final. Every downstream cell is recomputed once, and reads cost $O(1)$. With a 26 by 26 matrix a change costs $O(S \cdot C)$, with adjacency lists $O(S + E)$."
>
> **Usual follow-ups.** Replace the matrix by adjacency lists and state the new cost. Detect a loop when the promise is dropped: Kahn's algorithm then places fewer cells than the set contains, and a refusal can be raised before the formula is stored. Evaluate lazily, marking downstream cells dirty on a write and computing a cell on its first read, which makes writes cheaper and reads up to as deep as the longest chain. Support other operations such as products or averages, where only the combine step changes. Store a very large sheet with a hash map from a cell to its formula. Recompute the whole sheet in one global topological order, which is correct but costs time proportional to the whole sheet on every change, even for a far corner.
>
> **Classic mistakes.** Recomputing in breadth-first order instead of Kahn's order, which gives stale values and repeated work. Counting the in-degree over all inputs instead of the downstream set, so that a cell waits forever for an input that never pops. Forgetting to clear the old references when a cell gets a number or a new formula. Counting a repeated reference only once. Reading the second corner of `A1:B1` with the digits of the first corner glued in front. Using the column letter or the row number as an index without subtracting `'A'` or 1.

<Quiz id="q5" />

## Updating only what depends on the change {#sheet-closing}

A spreadsheet is a graph whose arrows run from inputs to formulas, and a change to one cell is a question about the part of the graph that lies downstream of it. The solution answers that question in three steps. A breadth-first search finds the downstream set. A count of in-degrees inside that set tells each cell how many of its inputs are still to be settled. Kahn's algorithm then recomputes the cells in an order where inputs come first, so each cell is computed once and the rest of the sheet is never touched. The brute force sweeps the whole sheet until nothing moves and can need one sweep for every level of formulas.

As a last exercise, replace the 676 by 676 table with adjacency lists, and make `propagate` run in $O(S + E)$. A second extension is a function that refuses a formula that would make a cell depend on itself, using the fact that Kahn's algorithm places fewer cells than the set holds when the set contains a loop.
