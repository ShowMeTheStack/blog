---
title: "Sparse Matrices and Polynomials: Arrays of Triplets and Linked Terms"
slug: "sparse-matrices-and-polynomials"
date: "2026-12-14"
updated: "2026-12-14"
description: "When most entries of a matrix or most coefficients of a polynomial are zero, storing only the non-zero ones saves space and time. This chapter builds triplet arrays with simple and fast transpose and addition by merging, linked sparse matrices, and polynomials as linked lists of terms with addition, multiplication and division."
tags: [data-structures, sparse-matrix, triplets, transpose, polynomials, linked-lists, c, algorithms, interview-preparation]
series: "Data Structures and Algorithms"
series_order: 18
teaches: [sparse-matrix, triplet-representation, simple-vs-fast-transpose, sparse-matrix-addition, linked-sparse-representation, polynomial-as-array, polynomial-representation, polynomial-add-multiply-divide, multivariate-polynomial-node]
mentions: [row-major-order, address-calculation-1d-2d, merge-sorted-arrays, counting-sort, node-and-head, pointer-to-pointer-head-update, merge-two-sorted-lists-dummy-head, header-sentinel-node, karatsuba-multiplication]
prerequisites: [dsa-arrays, introduction-to-linked-lists, dsa-linked-lists, dynamic-memory-in-c]
merged_from: []
---

A matrix that is mostly zeros, or a polynomial such as $x^{100} + 1$ with almost every coefficient zero, wastes memory when it is stored in full, and wastes time when every zero is visited by every operation. The remedy in both cases is to keep only the entries that are not zero, each together with its position. This chapter builds that idea twice: once for matrices, as arrays of (row, column, value) triplets and as linked nodes, and once for polynomials, as linked lists of (coefficient, exponent) terms.

**Prerequisites:** [Arrays as a data structure](/dsa-arrays) for row-major order and for [merging two sorted arrays](/dsa-arrays#merge), [singly linked lists](/introduction-to-linked-lists) for nodes, head pointers and the pointer-to-pointer update, [linked list techniques](/dsa-linked-lists#merge) for merging two sorted lists with a dummy head, and [dynamic memory](/dynamic-memory-in-c) for `malloc` and `free`. The animation comes from [Strux](/strux-the-dsa-workbench).

## When a matrix is sparse {#sparse}

A matrix is **sparse** when most of its entries are zero. There is no fixed cut-off; what matters is whether storing only the non-zero entries pays. The fraction of entries that are not zero is called the **density**.

Sparse matrices are common. The adjacency matrix of a road network has a non-zero entry only where two junctions are joined by a road, and each junction has a handful of roads. The matrix of a physics simulation on a grid links each point only to its few neighbours. Take a $1000 \times 1000$ matrix with 5 non-zero entries in each row. It has 5000 non-zero entries out of a million, a density of 0.5%. Stored in full as 4-byte `int` values it takes

$$
1000 \times 1000 \times 4 = 4\,000\,000 \text{ bytes.}
$$

If each non-zero entry is stored as three `int` values, its row, its column and its value, the same matrix takes

$$
5000 \times 12 = 60\,000 \text{ bytes,}
$$

about 67 times less. Time shrinks in the same way: an operation that touches only the non-zero entries does 5000 steps where the full matrix would take a million.

The saving is not automatic. Each kept entry costs three numbers instead of one, so for an $m \times n$ matrix of `int` values with $t$ non-zero entries the triplets are smaller only when

$$
3t < mn,
$$

that is, when fewer than a third of the entries are non-zero. A matrix denser than that is better stored in full.

## Triplets in row-major order {#triplets}

The **triplet representation** stores one record per non-zero entry. The records are kept in **row-major order**: sorted by row, and within a row by column, the order in which a [row-major walk](/dsa-arrays#row-major) of the full matrix meets them. Beside the records, the matrix keeps its number of rows, its number of columns and its number of terms, because the zeros no longer tell how large the matrix is.

Take this $5 \times 5$ matrix with 4 non-zero entries:

$$
\begin{bmatrix}
0 & 0 & 3 & 0 & 0\\
0 & 0 & 0 & 0 & 7\\
0 & 0 & 0 & 0 & 0\\
0 & 5 & 0 & 0 & 0\\
0 & 0 & 0 & 9 & 0
\end{bmatrix}
$$

A scan of all 25 cells, row by row, finds the non-zero entries in row-major order and writes the triplets (0, 2, 3), (1, 4, 7), (3, 1, 5) and (4, 3, 9). The full matrix takes $25 \times 4 = 100$ bytes and the triplets take $4 \times 12 = 48$ bytes.

![Left: a 5 by 5 grid of zeros with four highlighted cells: 3 at row 0 column 2, 7 at row 1 column 4, 5 at row 3 column 1 and 9 at row 4 column 3. Right: the triplet table (0, 2, 3), (1, 4, 7), (3, 1, 5), (4, 3, 9), numbered 0 to 3. Below: 5 × 5 × 4 = 100 bytes for the matrix and 4 × 12 = 48 bytes for the triplets.](figures/triplets.svg)

*Figure 1. The non-zero entries of a 5 × 5 matrix as triplets in row-major order.*

<StruxReplay input="verify/strux/sparse-5x5.json" label="Watch this matrix become triplets in Strux" />

In C, a triplet is a small struct, and a sparse matrix is an array of them together with its shape. The function `to_triples` does the scan that Strux animates; the program in the next sections uses fixed capacities to keep the code short.

```c id="triple-core"
struct triple { int row, col, val; };
struct sparse { int rows, cols, terms; struct triple t[MAXT]; };

// keep the non-zero elements of m, in row-major order
void to_triples(int rows, int cols, int m[rows][cols], struct sparse *s) {
    s->rows = rows;
    s->cols = cols;
    s->terms = 0;
    for (int i = 0; i < rows; i++)
        for (int j = 0; j < cols; j++)
            if (m[i][j] != 0)
                s->t[s->terms++] = (struct triple){i, j, m[i][j]};
}
```

**Why the order matters.** Every algorithm in this chapter relies on the triplets being sorted. Sorted triplets make reading one entry a binary search on the pair (row, column), which takes $\Theta(\log t)$ time for $t$ terms. They make addition a single merge, and they let a program print or walk the matrix row by row. The price is paid on updates: a new non-zero entry in the middle of the array must be inserted at its place, which shifts up to $t$ records, and an entry that becomes zero must be removed the same way. Triplet arrays therefore suit matrices that are built once and then read, and linked representations (later in this chapter) suit matrices that change.

<Quiz id="q1" />

## Transposing a triplet array {#transpose}

The transpose of an $m \times n$ matrix $A$ is the $n \times m$ matrix whose entry $(j, i)$ is $A[i][j]$. Rows become columns. For triplets, each record $(i, j, v)$ becomes $(j, i, v)$, and the question is how to produce the new records in row-major order of the transpose.

Swapping the two fields of every triplet in place is not enough. Take the four triplets (0, 2, 3), (1, 0, 4), (2, 1, 5) and (2, 3, 7). Swapping gives (2, 0, 3), (0, 1, 4), (1, 2, 5) and (3, 2, 7), the right set of entries in the wrong order. The new rows come out as 2, 0, 1, 3, so every algorithm that expects sorted triplets, addition included, gives wrong answers on this result.

The running example for this section is the $4 \times 5$ matrix $A$ below, with 7 non-zero entries:

$$
A = \begin{bmatrix}
0 & 0 & 1 & 0 & 2\\
4 & 0 & 0 & 0 & 0\\
3 & 0 & 0 & 1 & 0\\
0 & 0 & 0 & 9 & 6
\end{bmatrix}
$$

Its triplets are (0, 2, 1), (0, 4, 2), (1, 0, 4), (2, 0, 3), (2, 3, 1), (3, 3, 9) and (3, 4, 6). (At a density of 7 in 20 the triplets are no smaller than the matrix; the example is small so that every step fits on the page.)

### The simple transpose {#simple-transpose}

Row $c$ of the transpose holds the entries of column $c$ of $A$. So the simple method makes one pass over all the triplets for each column $c = 0, 1, \dots, n - 1$ and copies out, swapped, the triplets whose column is $c$. Within one column, the triplets are met in increasing row order, because the input is in row-major order, so the output is sorted without further work.

For $A$ the passes collect column 0, which gives (0, 1, 4) and (0, 2, 3), then nothing for column 1, then (2, 0, 1), then (3, 2, 1) and (3, 3, 9), then (4, 0, 2) and (4, 3, 6). Each of the 5 passes tests all 7 triplets, so the method makes $5 \times 7 = 35$ tests.

In general the simple transpose takes $\Theta(n \cdot t)$ time for $n$ columns and $t$ terms. For the $1000 \times 1000$ matrix with 5000 terms that is $1000 \times 5000 = 5\,000\,000$ tests, five times the million steps of transposing the full matrix. When $t$ grows toward $mn$, the cost grows toward $\Theta(m n^2)$, worse than the full matrix by a factor of $n$.

### The fast transpose {#fast-transpose}

The fast transpose computes, before moving anything, where each row of the result begins. It works in three passes.

1. **Count.** For each column $c$ of $A$, $\text{count}[c]$ is the number of triplets with column $c$. For $A$ the counts of columns 0 to 4 are 2, 0, 1, 2, 2.
2. **Starting positions.** Row $c$ of the result begins right after the rows before it, so $\text{start}[0] = 0$ and $\text{start}[c] = \text{start}[c - 1] + \text{count}[c - 1]$. For $A$ the starting positions are 0, 2, 2, 3, 5. Column 1 is empty, so rows 1 and 2 of the result begin at the same slot.
3. **Place.** Go through the triplets of $A$ in order. A triplet in column $c$ goes, swapped, into slot $\text{start}[c]$, and $\text{start}[c]$ moves one slot on. For $A$, (0, 2, 1) goes to slot 2, (0, 4, 2) to slot 5, (1, 0, 4) to slot 0, (2, 0, 3) to slot 1, (2, 3, 1) to slot 3, (3, 3, 9) to slot 4 and (3, 4, 6) to slot 6.

![Top: a table of columns 0 to 4 with count 2, 0, 1, 2, 2 and start 0, 2, 2, 3, 5. Bottom left: the seven triplets of A in row-major order. Bottom right: the seven slots of the transpose, (0, 1, 4), (0, 2, 3), (2, 0, 1), (3, 2, 1), (3, 3, 9), (4, 0, 2), (4, 3, 6). Arrows go from each triplet of A to its slot: 0 to 2, 1 to 5, 2 to 0, 3 to 1, 4 to 3, 5 to 4 and 6 to 6.](figures/fast-transpose.svg)

*Figure 2. Fast transpose: the counts give the starting positions, and one pass drops every triplet into its slot.*

The result is in row-major order for the same reason as before. Triplets of one column of $A$ are placed in the order they are met, which is increasing row order, so within each row of the result the columns increase. A placement that keeps equal keys in their input order is called **stable**, and the fast transpose is exactly a stable counting sort of the triplets by column, the method of [counting sort](/sorting-lower-bound-and-linear-sorts#stable-counting).

The counting pass and the placing pass each look at every triplet once, and the prefix pass looks at every column once. The fast transpose therefore takes $\Theta(n + t)$ time and $\Theta(n)$ extra space for the two arrays. On the $1000 \times 1000$ example that is about $1000 + 2 \times 5000 = 11\,000$ steps against five million. Both methods side by side:

```c id="transpose-core"
void simple_transpose(const struct sparse *a, struct sparse *b) {
    b->rows = a->cols; b->cols = a->rows; b->terms = a->terms;
    int k = 0;
    for (int c = 0; c < a->cols; c++)            // one pass per column of a
        for (int i = 0; i < a->terms; i++)
            if (a->t[i].col == c)
                b->t[k++] = (struct triple){c, a->t[i].row, a->t[i].val};
}

void fast_transpose(const struct sparse *a, struct sparse *b) {
    int count[MAXC] = {0}, start[MAXC];
    b->rows = a->cols; b->cols = a->rows; b->terms = a->terms;
    for (int i = 0; i < a->terms; i++)           // terms in each column of a
        count[a->t[i].col]++;
    start[0] = 0;
    for (int c = 1; c < a->cols; c++)            // first slot of each column's run
        start[c] = start[c - 1] + count[c - 1];
    for (int i = 0; i < a->terms; i++) {         // place each term, in row order
        int c = a->t[i].col;
        b->t[start[c]++] = (struct triple){c, a->t[i].row, a->t[i].val};
    }
}
```

**Problem.** A $3 \times 4$ matrix has the triplets (0, 1, 8), (0, 3, 2), (1, 1, 5), (2, 0, 6) and (2, 1, 7). Find the counts and starting positions that the fast transpose computes, and the triplets of the transpose.

> [!SOLUTION] Show solution
>
> 1. Count the triplets in each of the columns 0 to 3. Column 0 holds (2, 0, 6), column 1 holds three triplets, column 2 none and column 3 one:
>
>    $$
>    \text{count} = (1, 3, 0, 1).
>    $$
>
> 2. Add up the counts of the earlier columns:
>
>    $$
>    \begin{aligned}
>    \text{start}[0] &= 0,\\
>    \text{start}[1] &= 0 + 1 = 1,\\
>    \text{start}[2] &= 1 + 3 = 4,\\
>    \text{start}[3] &= 4 + 0 = 4.
>    \end{aligned}
>    $$
>
> 3. Place the triplets in input order: (0, 1, 8) goes to slot 1, (0, 3, 2) to slot 4, (1, 1, 5) to slot 2, (2, 0, 6) to slot 0 and (2, 1, 7) to slot 3.
>
> 4. The transpose, a $4 \times 3$ matrix, is (0, 2, 6), (1, 0, 8), (1, 1, 5), (1, 2, 7), (3, 0, 2), in row-major order.

> [!DEEPER] Going deeper
> The array of starting positions is worth keeping. If a sparse matrix stores, besides the column and value of every term in row-major order, an array $\text{rowstart}$ of $m + 1$ entries where row $i$ occupies slots $\text{rowstart}[i]$ up to $\text{rowstart}[i + 1] - 1$, the row field of each triplet is no longer needed. This is the **compressed sparse row** (CSR) format. It stores $2t + m + 1$ numbers instead of $3t$, finds any row in $\Theta(1)$ time, and is what numerical libraries use for fast matrix-vector products; SciPy's `coo_matrix` is the plain triplet form and its `csr_matrix` is CSR. The start array that the fast transpose computes is exactly the row-start array of the transpose in CSR form.

<Quiz id="q2" />

<Quiz id="q3" />

> [!STRUX] Practice in Strux
> - [Sparse matrix as triplets](strux:topic/mat-sparse) has presets "Diagonal", "Not sparse at all" and "All zeros"; for each, predict the number of triplets and whether they take less space than the matrix before playing.
> - [Transpose in place](strux:topic/mat-transpose) transposes a full square matrix by swapping mirror pairs; count its steps on the 4 × 4 preset and compare them with the triplet methods above.

## Adding two sparse matrices {#addition}

Two matrices can be added only if they have the same shape, and the sum has a non-zero entry only where at least one of them does. With both triplet arrays in row-major order, the sum is a merge, the same walk as [merging two sorted arrays](/dsa-arrays#merge). Two indices $i$ and $j$ start at the first triplet of each array, and at every step the triplet that comes first in row-major order moves to the result.

- If $a_i$ comes first, copy it and advance $i$.
- If $b_j$ comes first, copy it and advance $j$.
- If both have the same row and column, add the two values, advance both indices, and store the sum only if it is not zero.

The last rule is easy to forget. An entry of 5 in one matrix and $-5$ in the other add to 0, and a triplet holding 0 would break the rule that only non-zero entries are stored.

For $3 \times 3$ matrices $B$ and $C$:

$$
\begin{aligned}
B &: (0, 1, 3),\ (1, 2, 5),\ (2, 0, 7)\\
C &: (0, 1, 4),\ (1, 2, -5),\ (2, 1, 2)
\end{aligned}
$$

The merge meets position (0, 1) in both and stores $3 + 4 = 7$. It meets (1, 2) in both, and $5 + (-5) = 0$ is dropped. Then (2, 0, 7) from $B$ comes before (2, 1, 2) from $C$, and both are copied. The sum is (0, 1, 7), (2, 0, 7), (2, 1, 2).

Comparing two triplets means comparing rows and, on a tie, columns. A shorter way is to compare one number per triplet, the position the entry would have in the full matrix, $\text{row} \times n + \text{col}$ for $n$ columns, the [row-major index](/dsa-arrays#row-major). In $B$ the three keys are 1, 5 and 6, and in $C$ they are 1, 5 and 7. The code below uses this key, with `INT_MAX` standing for an array that is used up, so one loop handles the tails as well:

```c id="add-core"
// s = a + b; false if the shapes differ or the sum has too many terms
bool add(const struct sparse *a, const struct sparse *b, struct sparse *s) {
    if (a->rows != b->rows || a->cols != b->cols) return false;
    s->rows = a->rows; s->cols = a->cols; s->terms = 0;
    int i = 0, j = 0, n = a->cols;
    while (i < a->terms || j < b->terms) {
        int ka = i < a->terms ? a->t[i].row * n + a->t[i].col : INT_MAX;
        int kb = j < b->terms ? b->t[j].row * n + b->t[j].col : INT_MAX;
        struct triple x;
        if (ka < kb) x = a->t[i++];
        else if (kb < ka) x = b->t[j++];
        else { x = a->t[i++]; x.val += b->t[j++].val; }
        if (x.val == 0) continue;                // a sum of 0 is not stored
        if (s->terms == MAXT) return false;
        s->t[s->terms++] = x;
    }
    return true;
}
```

Each step moves at least one index, so addition takes $\Theta(s + t)$ time for inputs of $s$ and $t$ terms, and the sum has at most $s + t$ terms. Both inputs must be in row-major order: given an unsorted array, such as the swapped triplets of the previous section, the merge can pass two entries at the same position without ever comparing them. The key $\text{row} \times n + \text{col}$ must also fit in an `int`; for very large matrices it needs a 64-bit type, or the program compares (row, column) pairs directly.

A shape check matters for one popular exercise, adding a matrix to its own transpose. $A + A^{T}$ exists only for a square matrix, since an $m \times n$ matrix and an $n \times m$ matrix have the same shape only when $m = n$. The program below shows all three operations on the examples of this chapter.

<details><summary>Full program</summary>

```c title="sparse.c"
#include <limits.h>
#include <stdbool.h>
#include <stdio.h>

#define MAXT 32                  // room for 32 triplets
#define MAXC 16                  // fast_transpose handles up to 16 columns

struct triple { int row, col, val; };
struct sparse { int rows, cols, terms; struct triple t[MAXT]; };

// keep the non-zero elements of m, in row-major order
void to_triples(int rows, int cols, int m[rows][cols], struct sparse *s) {
    s->rows = rows;
    s->cols = cols;
    s->terms = 0;
    for (int i = 0; i < rows; i++)
        for (int j = 0; j < cols; j++)
            if (m[i][j] != 0)
                s->t[s->terms++] = (struct triple){i, j, m[i][j]};
}

void simple_transpose(const struct sparse *a, struct sparse *b) {
    b->rows = a->cols; b->cols = a->rows; b->terms = a->terms;
    int k = 0;
    for (int c = 0; c < a->cols; c++)            // one pass per column of a
        for (int i = 0; i < a->terms; i++)
            if (a->t[i].col == c)
                b->t[k++] = (struct triple){c, a->t[i].row, a->t[i].val};
}

void fast_transpose(const struct sparse *a, struct sparse *b) {
    int count[MAXC] = {0}, start[MAXC];
    b->rows = a->cols; b->cols = a->rows; b->terms = a->terms;
    for (int i = 0; i < a->terms; i++)           // terms in each column of a
        count[a->t[i].col]++;
    start[0] = 0;
    for (int c = 1; c < a->cols; c++)            // first slot of each column's run
        start[c] = start[c - 1] + count[c - 1];
    for (int i = 0; i < a->terms; i++) {         // place each term, in row order
        int c = a->t[i].col;
        b->t[start[c]++] = (struct triple){c, a->t[i].row, a->t[i].val};
    }
}

// s = a + b; false if the shapes differ or the sum has too many terms
bool add(const struct sparse *a, const struct sparse *b, struct sparse *s) {
    if (a->rows != b->rows || a->cols != b->cols) return false;
    s->rows = a->rows; s->cols = a->cols; s->terms = 0;
    int i = 0, j = 0, n = a->cols;
    while (i < a->terms || j < b->terms) {
        int ka = i < a->terms ? a->t[i].row * n + a->t[i].col : INT_MAX;
        int kb = j < b->terms ? b->t[j].row * n + b->t[j].col : INT_MAX;
        struct triple x;
        if (ka < kb) x = a->t[i++];
        else if (kb < ka) x = b->t[j++];
        else { x = a->t[i++]; x.val += b->t[j++].val; }
        if (x.val == 0) continue;                // a sum of 0 is not stored
        if (s->terms == MAXT) return false;
        s->t[s->terms++] = x;
    }
    return true;
}

void print(const char *name, const struct sparse *s) {
    printf("%-6s %d x %d:", name, s->rows, s->cols);
    for (int i = 0; i < s->terms; i++)
        printf(" (%d,%d,%d)", s->t[i].row, s->t[i].col, s->t[i].val);
    printf("\n");
}

int main(void) {
    int m[4][5] = {{0, 0, 1, 0, 2},
                   {4, 0, 0, 0, 0},
                   {3, 0, 0, 1, 0},
                   {0, 0, 0, 9, 6}};
    struct sparse a, s, f, sum;
    to_triples(4, 5, m, &a);
    print("A", &a);
    simple_transpose(&a, &s);
    print("simple", &s);
    fast_transpose(&a, &f);
    print("fast", &f);

    struct sparse b = {3, 3, 3, {{0, 1, 3}, {1, 2, 5}, {2, 0, 7}}};
    struct sparse c = {3, 3, 3, {{0, 1, 4}, {1, 2, -5}, {2, 1, 2}}};
    print("B", &b);
    print("C", &c);
    if (add(&b, &c, &sum))
        print("B + C", &sum);
    if (!add(&a, &f, &sum))
        printf("A + fast: the shapes differ, no sum\n");
    return 0;
}
```

</details>

```text output-of="sparse.c"
A      4 x 5: (0,2,1) (0,4,2) (1,0,4) (2,0,3) (2,3,1) (3,3,9) (3,4,6)
simple 5 x 4: (0,1,4) (0,2,3) (2,0,1) (3,2,1) (3,3,9) (4,0,2) (4,3,6)
fast   5 x 4: (0,1,4) (0,2,3) (2,0,1) (3,2,1) (3,3,9) (4,0,2) (4,3,6)
B      3 x 3: (0,1,3) (1,2,5) (2,0,7)
C      3 x 3: (0,1,4) (1,2,-5) (2,1,2)
B + C  3 x 3: (0,1,7) (2,0,7) (2,1,2)
A + fast: the shapes differ, no sum
```

<SeeLink src="verify/see/sparse.c" label="Step through the transposes in See" />

<Quiz id="q4" />

## Linked representations {#linked-sparse}

A triplet array is compact, but a new non-zero entry shifts every triplet after its place. Linked nodes remove the shifting: once the place is found, a node is linked in by changing two pointers.

**A list of triplets.** The simplest linked form is a singly linked list of nodes holding a row, a column, a value and a `next` pointer, in row-major order. Adding two such lists is the same merge as for arrays. Written with a [dummy head node](/dsa-linked-lists#merge), a local node whose `next` field collects the result, the merge needs no special case for the first node of the result, and it stays correct when either list is empty. That case is where hand-written versions often fail: code that appends the leftover nodes of one list after the last node of the result crashes when the result is still empty.

<details><summary>Full program</summary>

```c title="sparse_list.c"
#include <stdio.h>
#include <stdlib.h>

// one non-zero element; the list is kept in row-major order
struct node { int row, col, val; struct node *next; };

struct node *new_node(int row, int col, int val, struct node *next) {
    struct node *n = malloc(sizeof *n);
    if (n == NULL) { perror("malloc"); exit(EXIT_FAILURE); }
    n->row = row; n->col = col; n->val = val; n->next = next;
    return n;
}

// -1, 0 or 1 as (a.row, a.col) comes before, at or after (b.row, b.col)
int order(const struct node *a, const struct node *b) {
    if (a->row != b->row) return a->row < b->row ? -1 : 1;
    if (a->col != b->col) return a->col < b->col ? -1 : 1;
    return 0;
}

// a new list for a + b; the inputs are not changed
struct node *add_lists(const struct node *a, const struct node *b) {
    struct node head = {0, 0, 0, NULL}, *tail = &head;   // dummy head
    while (a != NULL || b != NULL) {
        int cmp = a == NULL ? 1 : b == NULL ? -1 : order(a, b);
        const struct node *x = cmp <= 0 ? a : b;
        int val = cmp == 0 ? a->val + b->val : x->val;
        if (val != 0) {                                   // a sum of 0 is not stored
            tail->next = new_node(x->row, x->col, val, NULL);
            tail = tail->next;
        }
        if (cmp <= 0) a = a->next;
        if (cmp >= 0) b = b->next;
    }
    return head.next;
}

struct node *from_array(int n, const int t[][3]) {
    struct node *head = NULL;
    for (int i = n - 1; i >= 0; i--)                       // build back to front
        head = new_node(t[i][0], t[i][1], t[i][2], head);
    return head;
}

void print(const char *name, const struct node *p) {
    printf("%-6s", name);
    if (p == NULL) printf(" empty");
    for (; p != NULL; p = p->next)
        printf(" (%d,%d,%d)", p->row, p->col, p->val);
    printf("\n");
}

void free_list(struct node *p) {
    while (p != NULL) {
        struct node *next = p->next;
        free(p);
        p = next;
    }
}

int main(void) {
    struct node *b = from_array(3, (const int[][3]){{0, 1, 3}, {1, 2, 5}, {2, 0, 7}});
    struct node *c = from_array(3, (const int[][3]){{0, 1, 4}, {1, 2, -5}, {2, 1, 2}});
    struct node *sum = add_lists(b, c);
    print("B + C", sum);
    struct node *only = add_lists(NULL, c);                // the first list is empty
    print("0 + C", only);
    free_list(b);
    free_list(c);
    free_list(sum);
    free_list(only);
    return 0;
}
```

```text output-of="sparse_list.c"
B + C  (0,1,7) (2,0,7) (2,1,2)
0 + C  (0,1,4) (1,2,-5) (2,1,2)
```

</details>

A single list still has to be walked from the start to reach row $i$, and a column can only be collected by walking the whole list.

**Orthogonal lists.** The classic linked form gives every node two links: `right` to the next non-zero entry in the same row, and `down` to the next non-zero entry in the same column. An array of row headers points to the first node of each row, and an array of column headers to the first node of each column. Every node then sits on two lists at once, one horizontal and one vertical, which is why the structure is also called a cross-linked or orthogonal list.

![Three row headers on the left and three column headers on top. Three entry boxes sit where their elements are: the box for (0, 1) holds 7, the box for (2, 0) holds 7 and the box for (2, 1) holds 2. Right arrows run from row 0 to the (0, 1) box, and from row 2 to the (2, 0) box and on to the (2, 1) box; row 1 is NULL. Down arrows run from col 0 to the (2, 0) box, and from col 1 to the (0, 1) box and on to the (2, 1) box; col 2 is NULL.](figures/orthogonal.svg)

*Figure 3. The sum B + C as orthogonal lists. Each node is on the list of its row and on the list of its column.*

With orthogonal lists, a whole row is read in time proportional to its own non-zero entries, and so is a whole column, which makes the transpose a matter of following `down` links where the original followed `right` links. Inserting an entry at $(i, j)$ walks row $i$ to find the place among the row's nodes and column $j$ to find the place among the column's nodes, and then links the node into both lists. The cost is space: each node carries two pointers besides its three numbers, so on a machine with 8-byte pointers a node is more than twice the size of a 12-byte triplet. Orthogonal lists pay off for large matrices that change often and are read both by rows and by columns, as in elimination algorithms that create new non-zero entries as they run.

> [!DEEPER] Going deeper
> Textbook versions of orthogonal lists (Knuth's, and the one in Horowitz and Sahni's data structures book) make every row and column list circular and give each a header node, so that a walk can start anywhere and insertion never meets a NULL pointer. This is the same idea as the [header node of a linked list](/introduction-to-linked-lists#sentinel), applied to every row and every column at once.

<Quiz id="q5" />

## Polynomials as coefficient arrays {#poly-array}

A polynomial in one variable, such as $3x^2 + 2x + 5$, is fully described by its coefficients. The **coefficient array** stores the coefficient of $x^i$ at index $i$, so this polynomial is the array $\{5, 2, 3\}$, and a polynomial of degree $d$ needs $d + 1$ slots.

The array form makes the operations short. To add, add the arrays index by index, in $\Theta(d)$ time. To multiply polynomials of degrees $d$ and $e$, start from an array of $d + e + 1$ zeros and, for every pair of indices, do

$$
c[i + j] \mathrel{+}= a[i] \cdot b[j],
$$

which takes $\Theta(de)$ time and combines like terms automatically, because every product with the same exponent lands in the same slot.

The trouble is sparseness again. The polynomial $x^{100} + 1$ has 2 non-zero terms but needs 101 slots, and multiplying two such polynomials visits every pair of slots. The answer is the one we used for matrices: keep only the non-zero terms, each with its position. For a polynomial the position is the exponent, so each term becomes a (coefficient, exponent) pair, and the terms are kept in a fixed order of exponents, here decreasing. The pairs can sit in an array, like triplets; most textbooks put them in a linked list, because multiplication and division insert terms in the middle all the time.

## Polynomials as linked lists of terms {#poly-linked}

Each node of the list holds one term: a coefficient, an exponent and a `next` pointer. Two rules keep the representation **canonical**, so that every polynomial has exactly one list:

- the exponents strictly decrease along the list, so no exponent appears twice, and
- no coefficient is zero; the zero polynomial is the empty list.

With these rules the head node gives the degree and the leading coefficient at once, two polynomials are equal exactly when their lists match node by node, and, as the division below shows, an algorithm can rely on the leading term being the one that matters. Every function that builds a list must keep both rules.

**Adding** two polynomials is the merge from the sparse-matrix section with the exponent as the key, larger exponents first, written with a dummy head as in [merging two sorted lists](/dsa-linked-lists#merge). Take $P = 3x^2 + 2x + 5$ and $Q = x^3 - 2x - 5$. The merge copies $x^3$ from $Q$ and $3x^2$ from $P$. For exponent 1 it adds $2 + (-2) = 0$ and stores nothing, and for exponent 0 it adds $5 + (-5) = 0$ and again stores nothing. The sum is $P + Q = x^3 + 3x^2$.

![Three linked lists with nodes showing coefficient | exponent. P: 3 | 2, 2 | 1, 5 | 0. Q: 1 | 3, −2 | 1, −5 | 0. The merge copies 1 | 3 and 3 | 2; for exponent 1 the sum 2 + (−2) = 0 and for exponent 0 the sum 5 + (−5) = 0 are not stored. P + Q: 1 | 3, 3 | 2.](figures/poly-add.svg)

*Figure 4. Adding P and Q by merging their lists. Two pairs of terms cancel and leave no node.*

```c id="poly-add-core"
struct term { int coef, exp; struct term *next; };

struct term *poly_add(const struct term *a, const struct term *b) {
    struct term head = {0, 0, NULL}, *tail = &head;   // dummy head
    while (a != NULL || b != NULL) {
        int c, e;
        if (b == NULL || (a != NULL && a->exp > b->exp)) {
            c = a->coef; e = a->exp; a = a->next;
        } else if (a == NULL || b->exp > a->exp) {
            c = b->coef; e = b->exp; b = b->next;
        } else {                                      // like terms
            c = a->coef + b->coef; e = a->exp; a = a->next; b = b->next;
        }
        if (c != 0) {                                 // drop a sum of 0
            tail->next = new_term(c, e, NULL);
            tail = tail->next;
        }
    }
    return head.next;
}
```

The helper `new_term` allocates a node with `malloc` and fills it. Addition of polynomials with $m$ and $n$ terms takes $\Theta(m + n)$ time, however large the exponents are. With `poly_add(a, NULL)` the same function copies a polynomial, which the division below uses.

**Printing** has its own small traps. A careless loop prints $x^3 - 2x - 5$ as `1x^3 + -2x^1 + -5x^0`. A readable printer writes the sign as part of the operator, leaves out a coefficient of 1 (except for the constant term), writes $x$ for exponent 1 and nothing for exponent 0, and prints 0 for the empty list. The full program at the end of the division section does all of this.

## Multiplying polynomials {#poly-multiply}

To multiply, every term of one polynomial meets every term of the other: $(a x^{i})(b x^{j}) = ab\, x^{i + j}$. With $m$ and $n$ terms there are $mn$ products, and different pairs can give the same exponent. These **like terms** must be combined into one term, and a combined coefficient of zero must disappear, or the result breaks the canonical form.

Take $(x + 1)(x^2 - x + 1)$. The six products are

$$
\begin{aligned}
&x \cdot x^2 = x^3,\quad x \cdot (-x) = -x^2,\quad x \cdot 1 = x,\\
&1 \cdot x^2 = x^2,\quad 1 \cdot (-x) = -x,\quad 1 \cdot 1 = 1.
\end{aligned}
$$

The $x^2$ terms cancel and so do the $x$ terms, so the product is $x^3 + 1$, two terms from six products. A multiplication that only appends the products would produce a six-node list with two exponents appearing twice each.

The tool for combining is a function that adds one term $c x^e$ into a list in place. It walks to the first node whose exponent is not larger than $e$. If that node has exponent $e$, the coefficients are added, and a node whose coefficient becomes 0 is unlinked and freed. Otherwise a new node is linked in before it. Walking with a pointer to the link, as in [deleting from a singly linked list](/introduction-to-linked-lists#delete), handles the head and the middle of the list in the same way. Multiplication is then two loops around it:

```c id="poly-mul-core"
// add c x^e to *p in place: like terms combine, a zero result is unlinked
void add_term(struct term **p, int c, int e) {
    while (*p != NULL && (*p)->exp > e)
        p = &(*p)->next;
    if (*p != NULL && (*p)->exp == e) {
        (*p)->coef += c;
        if ((*p)->coef == 0) {
            struct term *dead = *p;
            *p = dead->next;
            free(dead);
        }
    } else if (c != 0) {
        *p = new_term(c, e, *p);
    }
}

struct term *poly_mul(const struct term *a, const struct term *b) {
    struct term *r = NULL;
    for (; a != NULL; a = a->next)
        for (const struct term *t = b; t != NULL; t = t->next)
            add_term(&r, a->coef * t->coef, a->exp + t->exp);
    return r;
}
```

Each of the $mn$ calls to `add_term` walks at most the current length of the result, which is at most $mn$ terms, so this multiplication takes $O(m^2 n^2)$ time in the worst case. That bound is reached only when few products combine; when many combine, the result stays short and each walk is short too.

> [!DEEPER] Going deeper
> Faster ways to multiply exist. Multiplying $b$ by one term of $a$ gives a list that is already sorted, so the product can be built as $m$ sorted lists added one after another with `poly_add`, in $O(m^2 n)$ time. Collecting all $mn$ products in an array, sorting them by exponent and combining neighbours takes $O(mn \log(mn))$. For dense polynomials of degree $d$, the coefficient array gives $\Theta(d^2)$, and divide and conquer does better: [Karatsuba's method](/divide-and-conquer-and-recurrences#karatsuba) multiplies in $O(d^{\log_2 3})$ time, and the fast Fourier transform in $O(d \log d)$.

<Quiz id="q6" />

## Dividing polynomials {#poly-divide}

Dividing $a(x)$ by a non-zero $b(x)$ gives a quotient $q$ and a remainder $r$ with

$$
a = q \cdot b + r, \qquad \deg r < \deg b.
$$

**Long division** repeats one step while the remainder, which starts as a copy of $a$, has degree at least $\deg b$: divide the leading term of the remainder by the leading term of $b$, add the result $c x^e$ to the quotient, and subtract $c x^e \cdot b$ from the remainder.

For $(5x^2 + 4x + 2) \div (x + 1)$:

1. The leading terms give $5x^2 / x = 5x$. Subtracting $5x(x + 1) = 5x^2 + 5x$ leaves $-x + 2$.
2. The leading terms give $-x / x = -1$. Subtracting $-1 \cdot (x + 1) = -x - 1$ leaves $3$.
3. The remainder has degree 0, less than the degree 1 of $x + 1$, so the division stops with quotient $5x - 1$ and remainder 3.

Check: $(5x - 1)(x + 1) + 3 = 5x^2 + 4x - 1 + 3 = 5x^2 + 4x + 2$.

**Why the loop stops.** The subtracted polynomial $c x^e \cdot b$ has the same leading term as the remainder, by the choice of $c$ and $e$, so the leading term cancels and the degree of the remainder falls by at least 1 in every step. That argument needs the canonical form. If the subtraction left a node with coefficient 0 at the head, the "leading term" would be that zero node, its quotient term would be $0$, the subtraction would change nothing, and the loop would run forever, allocating a new node on every pass. In the code, `add_term` unlinks the cancelled node, so the degree really falls.

**Exact coefficients.** With integer coefficients, $c$ is the quotient of two integers, and C's `/` throws away any fraction. Dividing $x^2 + 1$ by $2x$ needs the quotient $\tfrac{1}{2}x$, which has no integer coefficient; a truncating division would compute 0 for it, and the identity $a = q \cdot b + r$ would fail. The function below therefore refuses, returning `false`, when a leading coefficient does not divide exactly. A divisor whose leading coefficient is 1 (a **monic** polynomial) always divides exactly. A general version stores rational coefficients as a numerator and a denominator, or floating-point values with a tolerance for zero, which makes the zero test itself approximate.

```c id="poly-div-core"
// a = q*b + r with deg r < deg b. False if b is 0 or a leading coefficient
// does not divide exactly; the caller frees *q and *r in both cases.
bool poly_div(const struct term *a, const struct term *b,
              struct term **q, struct term **r) {
    *q = NULL;
    *r = poly_add(a, NULL);                       // a copy of a
    if (b == NULL) return false;
    while (*r != NULL && (*r)->exp >= b->exp) {
        if ((*r)->coef % b->coef != 0) return false;
        int c = (*r)->coef / b->coef, e = (*r)->exp - b->exp;
        add_term(q, c, e);
        for (const struct term *t = b; t != NULL; t = t->next)
            add_term(r, -c * t->coef, t->exp + e);   // r -= c x^e * b
    }
    return true;
}
```

<details><summary>Full program</summary>

```c title="poly.c"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

// one term coef * x^exp; a polynomial is a list of terms with exponents
// strictly decreasing and no zero coefficients (the empty list is 0)
struct term { int coef, exp; struct term *next; };

struct term *new_term(int coef, int exp, struct term *next) {
    struct term *t = malloc(sizeof *t);
    if (t == NULL) { perror("malloc"); exit(EXIT_FAILURE); }
    t->coef = coef; t->exp = exp; t->next = next;
    return t;
}

struct term *poly_add(const struct term *a, const struct term *b) {
    struct term head = {0, 0, NULL}, *tail = &head;   // dummy head
    while (a != NULL || b != NULL) {
        int c, e;
        if (b == NULL || (a != NULL && a->exp > b->exp)) {
            c = a->coef; e = a->exp; a = a->next;
        } else if (a == NULL || b->exp > a->exp) {
            c = b->coef; e = b->exp; b = b->next;
        } else {                                      // like terms
            c = a->coef + b->coef; e = a->exp; a = a->next; b = b->next;
        }
        if (c != 0) {                                 // drop a sum of 0
            tail->next = new_term(c, e, NULL);
            tail = tail->next;
        }
    }
    return head.next;
}

// add c x^e to *p in place: like terms combine, a zero result is unlinked
void add_term(struct term **p, int c, int e) {
    while (*p != NULL && (*p)->exp > e)
        p = &(*p)->next;
    if (*p != NULL && (*p)->exp == e) {
        (*p)->coef += c;
        if ((*p)->coef == 0) {
            struct term *dead = *p;
            *p = dead->next;
            free(dead);
        }
    } else if (c != 0) {
        *p = new_term(c, e, *p);
    }
}

struct term *poly_mul(const struct term *a, const struct term *b) {
    struct term *r = NULL;
    for (; a != NULL; a = a->next)
        for (const struct term *t = b; t != NULL; t = t->next)
            add_term(&r, a->coef * t->coef, a->exp + t->exp);
    return r;
}

// a = q*b + r with deg r < deg b. False if b is 0 or a leading coefficient
// does not divide exactly; the caller frees *q and *r in both cases.
bool poly_div(const struct term *a, const struct term *b,
              struct term **q, struct term **r) {
    *q = NULL;
    *r = poly_add(a, NULL);                       // a copy of a
    if (b == NULL) return false;
    while (*r != NULL && (*r)->exp >= b->exp) {
        if ((*r)->coef % b->coef != 0) return false;
        int c = (*r)->coef / b->coef, e = (*r)->exp - b->exp;
        add_term(q, c, e);
        for (const struct term *t = b; t != NULL; t = t->next)
            add_term(r, -c * t->coef, t->exp + e);   // r -= c x^e * b
    }
    return true;
}

void poly_print(const struct term *p) {
    if (p == NULL) { printf("0"); return; }
    for (const struct term *t = p; t != NULL; t = t->next) {
        int c = t->coef;
        if (t != p) fputs(c < 0 ? " - " : " + ", stdout);
        else if (c < 0) fputs("-", stdout);
        if (c < 0) c = -c;
        if (c != 1 || t->exp == 0) printf("%d", c);
        if (t->exp >= 1) printf("x");
        if (t->exp >= 2) printf("^%d", t->exp);
    }
}

void poly_free(struct term *p) {
    while (p != NULL) {
        struct term *next = p->next;
        free(p);
        p = next;
    }
}

// build a polynomial from n (coefficient, exponent) pairs in any order
struct term *make(int n, const int ce[][2]) {
    struct term *p = NULL;
    for (int i = 0; i < n; i++)
        add_term(&p, ce[i][0], ce[i][1]);
    return p;
}

void show(const char *label, const struct term *p) {
    printf("%s", label);
    poly_print(p);
    printf("\n");
}

int main(void) {
    struct term *p = make(3, (const int[][2]){{3, 2}, {2, 1}, {5, 0}});
    struct term *q = make(3, (const int[][2]){{1, 3}, {-2, 1}, {-5, 0}});
    struct term *s = poly_add(p, q);
    show("P = ", p);
    show("Q = ", q);
    show("P + Q = ", s);

    struct term *u = make(2, (const int[][2]){{1, 1}, {1, 0}});
    struct term *v = make(3, (const int[][2]){{1, 2}, {-1, 1}, {1, 0}});
    struct term *w = poly_mul(u, v);
    show("(x + 1)(x^2 - x + 1) = ", w);

    struct term *a = make(3, (const int[][2]){{5, 2}, {4, 1}, {2, 0}});
    struct term *quo, *rem;
    if (poly_div(a, u, &quo, &rem)) {
        show("(5x^2 + 4x + 2) / (x + 1): quotient ", quo);
        show("  remainder ", rem);
    }
    poly_free(quo);
    poly_free(rem);

    struct term *c = make(2, (const int[][2]){{1, 2}, {1, 0}});
    struct term *d = make(1, (const int[][2]){{2, 1}});
    if (!poly_div(c, d, &quo, &rem))
        printf("(x^2 + 1) / (2x): not exact over the integers\n");
    poly_free(quo);
    poly_free(rem);

    struct term *list[] = {p, q, s, u, v, w, a, c, d};
    for (int i = 0; i < 9; i++)
        poly_free(list[i]);
    return 0;
}
```

</details>

```text output-of="poly.c"
P = 3x^2 + 2x + 5
Q = x^3 - 2x - 5
P + Q = x^3 + 3x^2
(x + 1)(x^2 - x + 1) = x^3 + 1
(5x^2 + 4x + 2) / (x + 1): quotient 5x - 1
  remainder 3
(x^2 + 1) / (2x): not exact over the integers
```

<SeeLink src="verify/see/poly.c" label="Step through the polynomial lists in See" />

<Quiz id="q7" />

## Terms in several variables {#multivariate}

A polynomial in $x$, $y$ and $z$, such as

$$
\begin{aligned}
P(x, y, z) ={}& 2xy^2z^3 + 3x^2yz - 4xy^3z\\
&+ 5x^2y^2 + 7xy^2z^5 + 11,
\end{aligned}
$$

is stored the same way with a wider node: a coefficient, one exponent per variable and a `next` pointer. A node for this polynomial holds `coef`, `ex`, `ey`, `ez` and `next`, so $2xy^2z^3$ becomes coefficient 2 with exponents (1, 2, 3), and the constant 11 has exponents (0, 0, 0).

Two terms are **like terms** when all their exponents agree; $2xy^2z^3$ and $7xy^2z^5$ are not alike, since their powers of $z$ differ. The canonical form needs an order on exponent triples, and the usual choice is **lexicographic order**: compare the powers of $x$ first, then of $y$, then of $z$, as words are compared letter by letter. In decreasing lexicographic order the list for $P$ is:

| term | $e_x$ | $e_y$ | $e_z$ |
|---|---|---|---|
| $5x^2y^2$ | 2 | 2 | 0 |
| $3x^2yz$ | 2 | 1 | 1 |
| $-4xy^3z$ | 1 | 3 | 1 |
| $7xy^2z^5$ | 1 | 2 | 5 |
| $2xy^2z^3$ | 1 | 2 | 3 |
| $11$ | 0 | 0 | 0 |

With a comparison function that returns which of two exponent triples comes first, addition is the same merge, multiplication adds exponent triples componentwise and uses the same `add_term` walk, and the code changes only where two exponents are compared. Another common order is graded order, which compares the total degree $e_x + e_y + e_z$ first and breaks ties lexicographically; under it $7xy^2z^5$, of total degree 8, would come first.

> [!DEEPER] Going deeper
> A fixed number of exponent fields suits a fixed number of variables. For polynomials in many variables, most of them absent from most terms, the classic alternative is recursive: a polynomial in $x$ whose coefficients are themselves polynomials in $y$ and $z$, and so on. Each node then holds either a number or a pointer to a smaller polynomial, the generalized lists of the older textbooks. Computer algebra systems use both forms, the flat one for fast arithmetic and the recursive one for operations that treat one variable at a time, such as dividing with respect to $x$.

<Quiz id="q8" />

## Interview questions {#interview}

The interview questions on this topic ask for storage estimates and for algorithms that use the sorted order of the terms.

**Problem 1.** How would you store a matrix of `double` values with $10^6$ rows, $10^6$ columns and $10^6$ non-zero entries, and how much memory would it take?

> [!SOLUTION] Show solution
>
> 1. Stored in full, the matrix has $10^{12}$ entries of 8 bytes each:
>
>    $$
>    10^{12} \times 8 = 8 \times 10^{12} \text{ bytes},
>    $$
>
>    about 8 terabytes, far beyond the memory of one machine.
>
> 2. As triplets, each entry needs a 4-byte row, a 4-byte column (both indices are below $2^{31}$) and an 8-byte value, 16 bytes in all:
>
>    $$
>    10^{6} \times 16 = 1.6 \times 10^{7} \text{ bytes},
>    $$
>
>    about 16 megabytes.
>
> 3. In CSR form, each entry keeps its column and value, 12 bytes, and the row-start array holds $10^6 + 1$ indices of 4 bytes, again about 16 megabytes. CSR is the better answer when the matrix is used for matrix-vector products, because each row is a contiguous run.
>
> 4. Two details complete the answer. The row-major key $\text{row} \times n + \text{col}$ reaches $10^{12}$, beyond a 32-bit `int`, so keys must be 64-bit or compared as pairs. If entries arrive in random order, collect them first and then sort once, or build the matrix in a [hash map](/hashing#in-practice) keyed by (row, column) and convert it at the end, since inserting into a sorted array one entry at a time costs $\Theta(t)$ per entry.

**Problem 2.** Multiply two sparse matrices. For example

$$
A = \begin{bmatrix} 1 & 0 & 2\\ 0 & 3 & 0 \end{bmatrix},\quad
B = \begin{bmatrix} 0 & 4\\ 5 & 0\\ 0 & 6 \end{bmatrix}.
$$

> [!SOLUTION] Show solution
>
> 1. Entry $C[i][j] = \sum_k A[i][k] \cdot B[k][j]$. A product term is non-zero only when both $A[i][k]$ and $B[k][j]$ are, so turn the loops around: for every non-zero $A[i][k]$, walk the non-zero entries of row $k$ of $B$ and add $A[i][k] \cdot B[k][j]$ to $C[i][j]$.
>
> 2. Row $k$ of $B$ must be reachable without a scan, so store $B$ by rows: triplets with a row-start array (CSR), or one list per row.
>
> 3. For the example, $A[0][0] = 1$ meets row 0 of $B$, which holds $B[0][1] = 4$, so $C[0][1]$ gets 4. $A[0][2] = 2$ meets row 2 of $B$, which holds $B[2][1] = 6$, so $C[0][1]$ gets 12 more. $A[1][1] = 3$ meets row 1 of $B$, which holds $B[1][0] = 5$, so $C[1][0]$ gets 15:
>
>    $$
>    C = \begin{bmatrix} 0 & 16\\ 15 & 0 \end{bmatrix}.
>    $$
>
> 4. The method did 3 multiplications where the three nested loops of the textbook product do $2 \times 3 \times 2 = 12$. In general it does one multiplication per pair of matching non-zero entries, and nothing for zeros.

**Problem 3.** Add two polynomials given as linked lists. This is `poly_add` from this chapter. An interviewer listens for the three details that the code above handles: a dummy head, so the first node needs no special case; dropping a sum of 0; and an input list that is empty or runs out early.

**A last exercise.** Using only the functions of this chapter, compute $P - Q$ for $P = 3x^2 + 2x + 5$ and $Q = x^3 - 2x - 5$.

> [!SOLUTION] Show solution
>
> 1. Subtraction is addition of the negated polynomial. Negating $Q$ term by term gives $-x^3 + 2x + 5$; in code, start from an empty list and call `add_term` with $-c$ for every term $c x^e$ of $Q$.
>
> 2. Merge with $P$. Exponent 3 comes only from $-Q$, exponent 2 only from $P$, and the other two exponents add:
>
>    $$
>    \begin{aligned}
>    2 + 2 &= 4,\\
>    5 + 5 &= 10.
>    \end{aligned}
>    $$
>
> 3. So $P - Q = -x^3 + 3x^2 + 4x + 10$. As a check, $(P - Q) + (P + Q) = 2P$: adding $x^3 + 3x^2$ gives $6x^2 + 4x + 10$.

Arrays and linked nodes return in the next chapter, where [stacks](/introduction-to-stacks) are built both ways: an array with a fixed capacity, and a linked list that grows one node at a time.

> [!NOTE] Practice
> - [Turn a chain around](/linked-lists-problems-1#lc206); [One of each in a sorted chain](/linked-lists-problems-1#lc83); [Zip two sorted chains into one](/linked-lists-problems-1#lc21)
> - [Find the centre of a chain](/linked-lists-problems-2#lc876); [Does the chain loop back?](/linked-lists-problems-2#lc141); [Reads the same from both ends](/linked-lists-problems-2#lc234)
> - [Where do two chains meet?](/linked-lists-problems-3#lc160); [Drop every node holding x](/linked-lists-problems-3#lc203); [A chain of bits as a number](/linked-lists-problems-3#lc1290)
> - [Delete a node without the head](/linked-lists-problems-4#lc237); [Drop the n-th from the end](/linked-lists-problems-4#lc19)
> - Harder: all [eight Round 2 chapters](/linked-lists-problems-5) of this pattern.
> - Elsewhere: [The product of two mostly empty (sparse) matrices](/matrix-and-simulation-problems-6#lc311)
