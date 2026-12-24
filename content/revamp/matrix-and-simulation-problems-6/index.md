---
title: "Matrix and Simulation, Round 2, 6: Sparse Matrix Product"
slug: "matrix-and-simulation-problems-6"
date: "2026-12-24"
updated: "2026-12-24"
description: "How to multiply two matrices that are mostly zeros without spending time on the zeros: a loop order that tests each entry of the left matrix once, and a packed form of the right matrix that lists only its nonzero entries."
tags: [data-structures, algorithms, interview-problems, matrix-and-simulation, c]
series: "Data Structures and Algorithms"
series_order: 181
teaches: [lc311-sparse-matrix-multiplication]
mentions: [matrix-and-simulation]
prerequisites: [matrix-and-simulation, matrix-and-simulation-problems-5]
merged_from: []
---

The [matrix and simulation](/matrix-and-simulation) chapter treats a matrix as one strip of memory, where entry $(i, t)$ of an $m \times k$ matrix sits at index $i \cdot k + t$. The problems in this pattern ask for a cell to be computed from other cells, and for the work to be done only where it is needed. In the [previous chapter](/matrix-and-simulation-problems-5) a loop stopped as soon as a round crushed nothing. This chapter has one problem, and the cells that need no work are the zeros of a matrix product.

## The product of two mostly empty (sparse) matrices {#lc311}

Practise it on LeetCode: 311. Sparse Matrix Multiplication.

Matrix $A$ has $m$ rows and $k$ columns, and matrix $B$ has $k$ rows and $n$ columns. The middle size $k$ is the same in both, which is what makes the product $C = A \times B$ defined, and $C$ has $m$ rows and $n$ columns. Both matrices are sparse, which means that most of their entries are 0. The task is to return $C$.

Each entry of $C$ pairs row $i$ of $A$ with column $j$ of $B$ and adds up the products of the matching entries:

$$C[i][j] = \sum_{t=0}^{k-1} A[i][t] \cdot B[t][j].$$

Our example has $m = 3$, $k = 4$ and $n = 3$.

$$A = \begin{pmatrix} 2 & 0 & 0 & 0 \\ 0 & 0 & 3 & 0 \\ 4 & 0 & 0 & -1 \end{pmatrix}, \qquad B = \begin{pmatrix} 0 & 5 & 0 \\ 0 & 0 & 0 \\ 0 & 0 & 6 \\ 7 & 0 & 0 \end{pmatrix}$$

Only 4 of the 12 entries of $A$ are nonzero, and only 3 of the 12 entries of $B$. For the entry $C[0][1]$ the sum is $2 \cdot 5 + 0 \cdot 0 + 0 \cdot 0 + 0 \cdot 0 = 10$. Three of its four terms contain a zero and add nothing, and avoiding such terms is the point of the problem. If $A$ is entirely zero, then $C$ is entirely zero, and a good method should then do almost no work.

### Brute force {#lc311-brute}

The brute force is the definition. For each of the $m \cdot n$ cells of $C$ it starts a sum at 0 and adds $A[i][t] \cdot B[t][j]$ for all $k$ values of $t$. Every term is computed, whether or not an entry is zero, so the cost is $\Theta(m \cdot k \cdot n)$ multiplications. For our example this is $3 \cdot 4 \cdot 3 = 36$ multiplications, although only 4 of the 36 terms have a nonzero entry in both $A$ and $B$ at the same time.

For two $100 \times 100$ matrices the brute force needs a million multiplications, which is fine. The trouble starts with matrices of size 100000 by 100000. A full grid of that size holds $10^{10}$ integers, which does not fit in memory, and the triple loop would need $10^{15}$ steps. Matrices of that kind can only be stored by keeping their nonzero entries, so the algorithm has to be able to skip zeros.

<details><summary>Brute force program</summary>

```c title="sparse_mul_brute.c"
#include <stdio.h>

/* Brute force: every entry of c is the sum, over t, of
   a[i][t] times b[t][j]. m * n entries, k terms each:
   Theta(m x k x n) multiplications, zeros or not. */
void sparse_mul_brute(const int a[], const int b[], int c[],
                      int m, int k, int n)
{
    int i, j, t, s;
    for (i = 0; i < m; i++)
        for (j = 0; j < n; j++) {
            s = 0;
            for (t = 0; t < k; t++)
                s += a[i * k + t] * b[t * n + j];
            c[i * n + j] = s;
        }
}

int main(void)
{
    int a[3][4] = {{2, 0, 0, 0}, {0, 0, 3, 0}, {4, 0, 0, -1}};
    int b[4][3] = {{0, 5, 0}, {0, 0, 0}, {0, 0, 6}, {7, 0, 0}};
    int c[3][3], i, j;
    sparse_mul_brute(&a[0][0], &b[0][0], &c[0][0], 3, 4, 3);
    printf("c = a times b\n");
    for (i = 0; i < 3; i++) {
        for (j = 0; j < 3; j++)
            printf(j ? " %d" : "%d", c[i][j]);
        printf("\n");
    }
    return 0;
}
```

```text output-of="sparse_mul_brute.c"
c = a times b
0 10 0
0 0 18
-7 20 0
```

</details>

### The key observation {#lc311-idea}

Consider the loop order $i, j, t$ of the brute force. For a fixed $i$, the entry $A[i][t]$ is read again for every $j$, so a zero such as $A[1][0]$ is read and multiplied $n = 3$ times. Swapping the two inner loops to the order $i, t, j$ fixes this. Now $A[i][t]$ is read once, in a variable $x$, and if $x$ is 0 the whole inner loop over $j$ is skipped.

If $x$ is not zero, the inner loop adds $x$ times row $t$ of $B$ into row $i$ of $C$. For $A[1][2] = 3$ this adds $3 \cdot (0, 0, 6)$ to row 1 of $C$. This is the same sum as before with its terms grouped by $t$ instead of by $j$, so the result does not change, but a zero of $A$ now costs one comparison and no multiplications.

The second idea concerns $B$. When $B$ is also sparse, the inner loop over $j$ meets many zeros of $B$. If row $t$ of $B$ is stored as a short list of its nonzero entries, the inner loop visits only those.

<Quiz id="q1" />

### The solution in C {#lc311-code}

The full program below contains both stages. The first function, `sparse_mul`, uses the order $i, t, j$. It starts by setting every cell of $C$ to 0, because the loops only add to $C$. The test `x == 0` jumps over the inner loop, and otherwise `c[i * n + j] += x * b[t * n + j]` adds $x$ times row $t$ of $B$ into row $i$ of $C$. Note that $C$ has $n$ columns, so its row stride is $n$, and $A$ has $k$ columns, so its row stride is $k$.

The second stage needs $B$ in packed form, built by `pack_rows` in the full program. It uses three arrays. The array `col` holds the column of each nonzero entry and `val` holds its value, both written row by row. The array `start` has $k + 1$ cells, and the nonzero entries of row $t$ are the positions `start[t]` up to `start[t + 1] - 1`. A row without nonzero entries has `start[t] == start[t + 1]`. The last cell `start[k]` is the total number of entries, which closes the final row.

Packing one row after another gives the following picture for our $B$, which the program prints below.

| row of $B$ | nonzero entries | `start` of the row |
|---|---|---|
| 0 | 5 in column 1 | 0 |
| 1 | none | 1 |
| 2 | 6 in column 2 | 1 |
| 3 | 7 in column 0 | 2 |

The closing value is `start[4] = 3`, the number of entries kept. The packed product has the same shape as before. Only the innermost loop changes: instead of running over all $n$ columns, the index `p` runs from `start[t]` to `start[t + 1] - 1`, and the column comes from `col[p]`.

```c id="lc311-core"
/* The same product, but the inner loop visits only the
   nonzero entries of row t of b. */
void sparse_mul_packed(const int a[], int m, int k, int n,
                       const int start[], const int col[],
                       const int val[], int c[])
{
    int i, t, p, x;
    for (i = 0; i < m * n; i++)
        c[i] = 0;
    for (i = 0; i < m; i++)
        for (t = 0; t < k; t++) {
            x = a[i * k + t];
            if (x == 0)
                continue;
            for (p = start[t]; p < start[t + 1]; p++)
                c[i * n + col[p]] += x * val[p];
        }
}
```

<details><summary>Full program</summary>

```c title="sparse_mul.c"
#include <stdio.h>

/* a is m x k, b is k x n, c is m x n, all stored row by row
   (a[i * k + t]). Computes c = a times b. Most entries of a
   and b are 0, so a 0 in a is skipped before the inner loop. */
void sparse_mul(const int a[], const int b[], int c[],
                int m, int k, int n)
{
    int i, t, j, x;
    for (i = 0; i < m * n; i++)
        c[i] = 0;
    for (i = 0; i < m; i++)
        for (t = 0; t < k; t++) {
            x = a[i * k + t];
            if (x == 0)
                continue;
            for (j = 0; j < n; j++)
                c[i * n + j] += x * b[t * n + j];
        }
}

/* Keep only the nonzero entries of b (k x n). Row t of b is
   the entries start[t] .. start[t + 1] - 1 of col[] (the
   column) and val[] (the value). Returns how many entries. */
int pack_rows(const int b[], int k, int n,
              int start[], int col[], int val[])
{
    int t, j, cnt = 0;
    for (t = 0; t < k; t++) {
        start[t] = cnt;
        for (j = 0; j < n; j++)
            if (b[t * n + j] != 0) {
                col[cnt] = j;
                val[cnt] = b[t * n + j];
                cnt++;
            }
    }
    start[k] = cnt;
    return cnt;
}

/* The same product, but the inner loop visits only the
   nonzero entries of row t of b. */
void sparse_mul_packed(const int a[], int m, int k, int n,
                       const int start[], const int col[],
                       const int val[], int c[])
{
    int i, t, p, x;
    for (i = 0; i < m * n; i++)
        c[i] = 0;
    for (i = 0; i < m; i++)
        for (t = 0; t < k; t++) {
            x = a[i * k + t];
            if (x == 0)
                continue;
            for (p = start[t]; p < start[t + 1]; p++)
                c[i * n + col[p]] += x * val[p];
        }
}

int main(void)
{
    int a[3][4] = {{2, 0, 0, 0}, {0, 0, 3, 0}, {4, 0, 0, -1}};
    int b[4][3] = {{0, 5, 0}, {0, 0, 0}, {0, 0, 6}, {7, 0, 0}};
    int c[3][3], d[3][3], start[5], col[12], val[12];
    int i, j, cnt;
    sparse_mul(&a[0][0], &b[0][0], &c[0][0], 3, 4, 3);
    printf("c = a times b\n");
    for (i = 0; i < 3; i++) {
        for (j = 0; j < 3; j++)
            printf(j ? " %d" : "%d", c[i][j]);
        printf("\n");
    }
    cnt = pack_rows(&b[0][0], 4, 3, start, col, val);
    printf("b keeps %d entries\n", cnt);
    printf("start:");
    for (i = 0; i <= 4; i++)
        printf(" %d", start[i]);
    printf("\ncol:");
    for (i = 0; i < cnt; i++)
        printf(" %d", col[i]);
    printf("\nval:");
    for (i = 0; i < cnt; i++)
        printf(" %d", val[i]);
    printf("\n");
    sparse_mul_packed(&a[0][0], 3, 4, 3, start, col, val, &d[0][0]);
    printf("packed gives the same: %s\n",
           d[0][1] == c[0][1] && d[2][0] == c[2][0] ? "yes" : "no");
    return 0;
}
```

</details>

```text id="lc311-out" output-of="sparse_mul.c"
c = a times b
0 10 0
0 0 18
-7 20 0
b keeps 3 entries
start: 0 1 1 2 3
col: 1 2 0
val: 5 6 7
packed gives the same: yes
```

<SeeLink src="verify/see/sparse_mul.c" output="lc311-out" label="Step through this in See" />

<Quiz id="q2" />

### Trace on our example {#lc311-trace}

The trace lists the entries of $A$ in the order the loops read them. Entry $(0,0)$ is 2, so $2 \cdot (0, 5, 0)$ goes into row 0 of $C$, which becomes $(0, 10, 0)$. The next five entries, $(0,1)$ to $(1,1)$, are zeros. Each costs one test and no multiplication.

Entry $(1,2)$ is 3, so $3 \cdot (0, 0, 6)$ goes into row 1, giving $(0, 0, 18)$. Entry $(1,3)$ is a zero and is skipped. Entry $(2,0)$ is 4, and $4 \cdot (0, 5, 0)$ puts $(0, 20, 0)$ into row 2. Entries $(2,1)$ and $(2,2)$ are skipped. Entry $(2,3)$ is $-1$, so $-1 \cdot (7, 0, 0)$ is added to row 2, which becomes $(-7, 20, 0)$. This is the product printed above.

Four entries of $A$ were nonzero and each added a full row of 3 products, so the loop order $i, t, j$ did $4 \cdot 3 = 12$ multiplications instead of 36. With $B$ packed, the inner loop of each of those four entries meets exactly one stored entry, because the rows of $B$ they select, rows 0, 2, 0 and 3, have one nonzero entry each. That makes 4 multiplications in total, one for each pair of nonzero entries that meet at the same $t$.

<details><summary>Trace of the run</summary>

```text id="lc311-trace" output-of="sparse_mul_trace.c"
(0,0): a = 2, add 2 times row 0 of b: 0 5 0
  c[0] = 0 10 0
(0,1): a = 0, skip
(0,2): a = 0, skip
(0,3): a = 0, skip
(1,0): a = 0, skip
(1,1): a = 0, skip
(1,2): a = 3, add 3 times row 2 of b: 0 0 6
  c[1] = 0 0 18
(1,3): a = 0, skip
(2,0): a = 4, add 4 times row 0 of b: 0 5 0
  c[2] = 0 20 0
(2,1): a = 0, skip
(2,2): a = 0, skip
(2,3): a = -1, add -1 times row 3 of b: 7 0 0
  c[2] = -7 20 0
multiplications: dense 36, skipping zeros of a 12
packed (0,0): row 0 of b has 1 entries
packed (1,2): row 2 of b has 1 entries
packed (2,0): row 0 of b has 1 entries
packed (2,3): row 3 of b has 1 entries
multiplications with b packed: 4
packed b: 3 entries, start 0 1 1 2 3, col 1 2 0, val 5 6 7
trace matches the real functions: yes
```

</details>

<Quiz id="q3" />

### Cost and edge cases {#lc311-cost}

Let $\mathrm{nnz}(A)$ be the number of nonzero entries of $A$. The first function does its work in three parts. Setting $C$ to 0 writes $m \cdot n$ cells. Scanning $A$ makes $m \cdot k$ tests, one per entry. The inner loops run $n$ times for each nonzero entry of $A$, which is $\mathrm{nnz}(A) \cdot n$ multiplications. The total is

$$m n + m k + \mathrm{nnz}(A) \cdot n.$$

Since $\mathrm{nnz}(A) \le m k$, this is never more than a constant times $m \cdot k \cdot n$, so the method is never worse than the brute force, and it has the same $\Theta(m k n)$ bound in the worst case where nothing is zero. When $A$ is very sparse, the scan of $A$ is the largest part. The extra space is none beyond $C$ itself.

With $B$ packed, packing costs one scan of $B$, which is $\Theta(k n)$ time, and the arrays hold only the kept entries plus $k + 1$ start values. The product then does one step for every pair of a nonzero $A[i][t]$ and a nonzero entry of row $t$ of $B$, plus the $m n + m k$ for clearing and scanning. This again never exceeds the dense cost. In our example the three versions need 36, 12 and 4 multiplications.

The edge cases are small matrices and unusual shapes. A $1 \times 1$ product is a single multiplication. If $A$ is all zeros, $C$ is all zeros and only the clearing and the scan are done. A $1 \times k$ times $k \times 1$ product is one number, the dot product. A $k \times 1$ times $1 \times n$ product fills a whole $k \times n$ matrix. If $k = 0$ the sums are empty and $C$ is all zeros, which the clearing step produces. Multiplying by an identity matrix returns the other matrix. Entries can cancel, for instance $1 \cdot 5 + (-1) \cdot 5 = 0$, so a zero in $C$ does not mean that every term was skipped. When no entry is zero, nothing is skipped and the cost equals the brute force.

Overflow needs attention in general. Here the entries lie between $-9$ and $9$, but with large values the sum of $k$ products can exceed the range of `int`, and the sum should then be kept in a wider type such as `long long`.

> [!NOTE] Interview corner
> **What to say aloud.** Entry $C[i][j]$ is the sum over $t$ of $A[i][t] \cdot B[t][j]$, and a zero term adds nothing. I loop over $i$, then $t$, then $j$, read $A[i][t]$ once, and skip the inner loop when it is 0. If $B$ is also sparse, I store each row of $B$ as its nonzero entries and loop over those. The cost is never worse than $m \cdot k \cdot n$.
>
> **Usual follow-ups.** What if the matrices are too large to store as grids? Keep lists of (row, column, value) triples, and keep $C$ sparse as well. What if the second operand is a vector? It is the same loops with $n = 1$. What if the values are large? Add the products in a 64-bit type.
>
> **Classic mistakes.** Forgetting to set $C$ to 0 before adding into it. Keeping the order $i, j, t$ and testing for zero inside the innermost loop, which still runs $m \cdot k \cdot n$ iterations. Using the wrong strides, such as `c[i * k + j]` where `c[i * n + j]` is right, and writing `start[k]` wrongly so that the last packed row has no end.

## Where the saving comes from {#lc311-end}

A product of sums is unchanged by dropping terms that are zero, so the work can follow the nonzero entries. Reading $A[i][t]$ once, in the loop order $i, t, j$, turns every zero of $A$ into a single test, and a packed $B$ lets each nonzero entry of $A$ meet only the nonzero entries of one row of $B$. The cost stays at most $m k n$ and falls toward the number of meeting pairs when the matrices are sparse. A practical exercise is to write the product of a sparse matrix and a vector with the same loops, and to count the multiplications for the $100 \times 100$ identity matrix with each of the three methods.

<Quiz id="q4" />
