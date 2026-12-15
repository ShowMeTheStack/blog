---
title: "Arrays as a Data Structure: Address Calculation and Basic Operations"
slug: "dsa-arrays"
date: "2024-05-04T01:57:59.352Z"
updated: "2026-12-14"
description: "An array keeps its elements side by side in one block, so the address of any element is one multiplication and one addition away. This chapter derives the address formulas for one and two dimensions, row-major and column-major, with any index bounds, and builds the classic in-place operations: shifting, reversal, rotation, merging, transposition and the spiral walk."
tags: [data-structures, arrays, address-calculation, row-major, column-major, matrix, c, algorithms, interview-preparation]
series: "Data Structures and Algorithms"
series_order: 4
teaches: [array-adt, random-access-cost, address-calculation-1d-2d, column-major-order, non-zero-lower-bounds, 2d-array-as-flat-memory, insert-delete-shifting, in-place-reverse, rotate-by-reversal, merge-sorted-arrays, matrix-transpose-in-place, spiral-traversal]
mentions: [row-major-order, adt-concept, linear-search, binary-search, linked-list-vs-array, stability, merge-procedure, dynamic-array, amortized-analysis, pointer-arithmetic, auxiliary-vs-total-space]
prerequisites: [introduction-to-arrays, pointer-arithmetic-and-arrays, performance-of-algorithms]
merged_from: [dsa-arrays]
---

An array keeps its elements side by side in one block of memory. That single decision gives the array its main strength, reaching any element in the same short time, and its main weakness, a fixed size and costly insertion in the middle. This chapter treats the array as a data structure: the operations it offers and what each one costs, how the address of an element is computed in one and two dimensions, and the classic in-place algorithms built on those operations.

**Prerequisites:** [Arrays in C](/introduction-to-arrays) for declaring, indexing and passing arrays, [pointer arithmetic](/pointer-arithmetic-and-arrays) for why `a[i]` means `*(a + i)`, and [measuring algorithms](/performance-of-algorithms) for $\Theta$ and worst cases. The animations come from [Strux](/strux-the-dsa-workbench), which runs the same algorithms in C.

## The array as an abstract data type {#array-adt}

As [the first chapter](/why-and-what-of-dsa#adt) explained, an abstract data type (ADT) describes a collection by the operations it offers and what they promise, without saying how the data is stored. A data structure is one concrete way to store it. The list ADT, for example, keeps elements in a sequence and offers operations such as "read the element at position i" and "insert x at position i". An array is one data structure for it and a [linked list](/introduction-to-linked-lists#list-vs-array) is another, and the two make different operations cheap.

For an array with a fixed capacity holding n elements, the operations and their worst-case costs are:

| Operation | What it does | Worst case |
|:--|:--|:--|
| `get(i)`, `set(i, x)` | read or write element i | $\Theta(1)$ |
| `insert_at(pos, x)` | put x at index pos, shift the rest right | $\Theta(n)$ |
| `delete_at(pos)` | remove index pos, shift the rest left | $\Theta(n)$ |
| append, remove last | work at the end, nothing shifts | $\Theta(1)$ |
| `find(x)` | look at each element in turn | $\Theta(n)$ |
| traverse | visit every element | $\Theta(n)$ |
| `slice(from, to)` | copy elements from..to − 1 | $\Theta(to - from)$ |

`find` is [linear search](/introduction-to-searching#linear-search). If the array is kept sorted, [binary search](/binary-search) finds an element in $\Theta(\log n)$ time, but keeping it sorted makes every insert shift elements. Sorting itself is the subject of [sorting basics](/introduction-to-sorting) and the chapters after it. A slice copies a range into a new array, so its cost is the length of the range; languages whose slices share the original block, such as Go, make a slice in $\Theta(1)$ and copy nothing.

In C the representation is a block of slots and a count. The count n says how many slots, from index 0 up, hold elements; the slots from n to the capacity hold nothing the program may rely on.

```c id="adt-core"
#define CAP 8

typedef struct {
    int data[CAP];   // the block: room for CAP ints
    int n;           // elements in use: data[0..n-1]
} Array;

bool get(const Array *a, int i, int *out)
{
    if (i < 0 || i >= a->n)
        return false;       // out of range: *out untouched
    *out = a->data[i];      // one address computation
    return true;
}
```

Every function that can fail returns `bool` and hands its result back through a pointer. Returning −1 for "index out of range" is a common design mistake, because −1 may also be a value stored in the array, and the caller then cannot tell an error from data. The whole series follows this convention, set out in [the first chapter](/why-and-what-of-dsa#adt).

When all CAP slots are in use, an insert must fail. A growable array instead allocates a larger block and copies the elements over, as the C series does in [a growable array](/dynamic-memory-in-c#growable-array). Why doubling the capacity keeps appends cheap on average over any sequence of appends (their amortized cost) is the subject of the [next chapter](/dynamic-arrays-and-amortized-analysis#aggregate).

## Why access takes constant time {#random-access}

All elements of an array have the same type and therefore the same size, s bytes, and they follow each other without gaps from a base address B. Element 0 starts at B, element 1 at B + s, and element i at

$$
\text{addr}(a[i]) = B + i \cdot s.
$$

For `int a[5]` holding 10, 20, 30, 40 and 50 at address 1000 with 4-byte ints, `a[3]` is at $1000 + 3 \cdot 4 = 1012$, as Figure 1 shows. Computing the address takes one multiplication and one addition, whatever i is and however long the array is, so reading or writing any element costs $\Theta(1)$. This is what **random access** means: any element is as quick to reach as any other. A linked list has no such formula. It must follow i links to reach position i, which costs $\Theta(i)$.

![A row of five boxes holding 10, 20, 30, 40 and 50, labelled with indices 0 to 4 above and with the addresses 1000, 1004, 1008, 1012 and 1016 below. The box with index 3 is highlighted, and a note under it reads 1000 + 3 × 4 = 1012.](figures/one-d-address.svg)

*Figure 1. int `a[5]` at address 1000. Element i starts 4i bytes after the base.*

The formula also explains why C counts from 0: the index is the offset from the base, measured in elements, and the first element has offset 0. In C, `a[i]` is defined as `*(a + i)`, and the compiler multiplies i by the element size ([pointer arithmetic](/pointer-arithmetic-and-arrays#subscript-equivalence)).

Constant time holds in the [cost model](/performance-of-algorithms#ram-model) of measuring algorithms, where every memory access costs the same. On a real machine an access that finds its data in the cache is much faster than one that goes to main memory, so the order in which a program visits elements matters, as the section on [column-major order](#column-major) shows. The address computation still does not grow with n, and although an access becomes slower as the array outgrows each level of cache, its cost is bounded by one trip to main memory, whatever the index.

### Index ranges that do not start at 0 {#lower-bounds-1d}

Some data is naturally indexed from another number, such as sales by year from 2016 to 2025, or a count per temperature from −10 to 40 degrees. Pascal and Fortran let a program declare such bounds directly; in C the program subtracts the lower bound itself and writes `sales[year - 2016]`. For indices from a lower bound L to an upper bound U, the array has U − L + 1 elements, and element i lies i − L places after the first:

$$
\text{addr}(A[i]) = B + (i - L) \cdot s.
$$

The years 2016 to 2025 give $2025 - 2016 + 1 = 10$ elements, and with base 1000 and 4-byte ints, `A[2020]` is at $1000 + (2020 - 2016) \cdot 4 = 1016$. The 0-based formula is the case L = 0. A frequent slip is to count U − L elements, one too few; the + 1 counts both ends of the range. A negative lower bound works the same way: with indices from −10 to 40 there are 51 elements, and index −10 is at offset 0.

<Quiz id="q1" />

## Two-dimensional arrays in flat memory {#two-d}

Memory is a single sequence of bytes, so a matrix has to be laid out in a line. A 2-D array with R rows and C columns has R · C elements, and its layout decides which element follows which. The running example is `int A[3][4]`, where `A[i][j]` holds the two digits i + 1 and j + 1, so that row 0 is 11, 12, 13, 14. The base address is 1000 and an int takes 4 bytes.

### Row-major order {#row-major}

C stores all of row 0 first, then all of row 1, and so on. This is **row-major order**, in which the column index changes fastest ([row-major order in C](/introduction-to-arrays#row-major)). To reach `A[i][j]`, the address skips i whole rows of C elements each and then j elements within row i:

$$
\text{addr}(A[i][j]) = B + (i \cdot C + j) \cdot s.
$$

For `A[2][1]` this gives $1000 + (2 \cdot 4 + 1) \cdot 4 = 1036$. The number of rows R does not appear in the formula. That is why a C function that receives a 2-D array must be told every dimension except the first ([passing a 2-D array](/pointer-arithmetic-and-arrays#passing-2d)).

The program below asks the machine where `A[2][1]` really is, counting bytes from the start of the array.

```c title="address.c"
#include <stdio.h>

int main(void)
{
    int A[3][4] = {{11, 12, 13, 14},
                   {21, 22, 23, 24},
                   {31, 32, 33, 34}};
    char *base = (char *)A;   // count in bytes

    printf("A[2][1] = %d, %td bytes from A[0][0]\n",
           A[2][1], (char *)&A[2][1] - base);
    printf("row 1 starts %td bytes in\n",
           (char *)A[1] - base);
    printf("sizeof A = %zu\n", sizeof A);
    return 0;
}
```

It reports that `A[2][1]` holds 32 and lies 36 bytes after `A[0][0]`, that row 1 starts 16 bytes in, and that the whole array takes 48 bytes. The offset of 36 bytes is the $1036 - 1000$ of the formula, and each row is $4 \cdot 4 = 16$ bytes long.

### Column-major order {#column-major}

**Column-major order** stores column 0 first (`A[0][0]`, `A[1][0]`, `A[2][0]`), then column 1, and so on, so the row index changes fastest. Fortran, MATLAB and R store matrices this way. The formula swaps the roles of the two indices and of R and C:

$$
\text{addr}(A[i][j]) = B + (j \cdot R + i) \cdot s.
$$

For `A[2][1]` this gives $1000 + (1 \cdot 3 + 2) \cdot 4 = 1020$. The same element sits at different addresses under the two orders, so an address problem must say which order it uses. The row-major formula multiplies by the number of columns and the column-major formula by the number of rows; mixing the two up is the most common error in these problems.

![Top: the 3 by 4 matrix A with rows 11 12 13 14, 21 22 23 24 and 31 32 33 34, with element A[2][1] = 32 highlighted. Middle: the twelve values in row-major order, 11 12 13 14 21 22 23 24 31 32 33 34, starting at address 1000, with 32 highlighted at address 1036. Bottom: the same values in column-major order, 11 21 31 12 22 32 13 23 33 14 24 34, with 32 highlighted at address 1020.](figures/row-col-major.svg)

*Figure 2. One matrix, two layouts. `A[2][1]` is the tenth int in row-major order and the sixth in column-major order.*

The layout also matters for speed. A C program that walks a row-major matrix column by column jumps a whole row ahead at every step, 4 ints or 16 bytes in the example, and then comes back for the next column. The [cache](/memory-systems-and-cache-basics#cache-idea) loads memory in blocks of neighbouring bytes, so a row-by-row walk uses every int of each block it loads, while a column-by-column walk over a large matrix uses only one int from each block before the block is evicted.

<StruxReplay input="verify/strux/mat-colmajor.json" label="Watch the column walk in Strux" />

Strux draws the matrix beside its flat memory and prints which flat index holds each element as the walk goes down the columns: `flat[0]`, `flat[4]`, `flat[8]`, then `flat[1]`, and so on.

> [!REALRUN] On a real machine
>
> The program after this box fills a 4096 × 4096 matrix of ints, 64 MiB, with ones and then sums it twice, once row by row and once column by column, timing each walk. Built with gcc without optimisation, it printed:
>
> ```text output-of="walk.c"
> row by row:         14 ms, sum 16777216
> column by column:  134 ms, sum 16777216
> ```
>
> Both walks add the same 16,777,216 ones. The column walk needs a new cache block on almost every access, and it took about ten times as long.

<details><summary>Full program</summary>

```c title="walk.c"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#define N 4096

double ms_since(struct timespec t0)
{
    struct timespec t1;
    timespec_get(&t1, TIME_UTC);
    return (t1.tv_sec - t0.tv_sec) * 1e3 + (t1.tv_nsec - t0.tv_nsec) / 1e6;
}

int main(void)
{
    int (*m)[N] = malloc(sizeof(int[N][N]));   // 64 MiB, one block
    if (m == NULL)
        return 1;
    for (int i = 0; i < N; i++)
        for (int j = 0; j < N; j++)
            m[i][j] = 1;

    struct timespec t0;
    long sum = 0;
    timespec_get(&t0, TIME_UTC);
    for (int i = 0; i < N; i++)          // row by row
        for (int j = 0; j < N; j++)
            sum += m[i][j];
    printf("row by row:       %4.0f ms, sum %ld\n", ms_since(t0), sum);

    sum = 0;
    timespec_get(&t0, TIME_UTC);
    for (int j = 0; j < N; j++)          // column by column
        for (int i = 0; i < N; i++)
            sum += m[i][j];
    printf("column by column: %4.0f ms, sum %ld\n", ms_since(t0), sum);
    free(m);
    return 0;
}
```

</details>

### Any index bounds in two dimensions {#lower-bounds-2d}

When the row indices run from $L_1$ to $U_1$ and the column indices from $L_2$ to $U_2$, the matrix has $R = U_1 - L_1 + 1$ rows and $C = U_2 - L_2 + 1$ columns. Subtracting each lower bound from its index reduces the problem to the 0-based formulas:

$$
\begin{aligned}
\text{row-major: } & B + \big((i - L_1)\,C\\
& \quad + (j - L_2)\big)\,s,\\
\text{column-major: } & B + \big((j - L_2)\,R\\
& \quad + (i - L_1)\big)\,s.
\end{aligned}
$$

Exam problems usually give the bounds and one address and ask for another, so it pays to write R and C down before anything else.

**Problem.** An array `A[-1..3][2..5]` of 4-byte ints starts at address 1000. Find the address of `A[1][4]` in row-major and in column-major order.

> [!SOLUTION] Show solution
>
> 1. Count the rows and the columns:
>
>    $$
>    \begin{aligned}
>    R &= 3 - (-1) + 1 = 5,\\
>    C &= 5 - 2 + 1 = 4.
>    \end{aligned}
>    $$
>
> 2. Subtract the lower bounds: $i - L_1 = 1 - (-1) = 2$ and $j - L_2 = 4 - 2 = 2$.
>
> 3. Row-major skips 2 rows of 4 and then 2 elements:
>
>    $$
>    1000 + (2 \cdot 4 + 2) \cdot 4 = 1040.
>    $$
>
> 4. Column-major skips 2 columns of 5 and then 2 elements:
>
>    $$
>    1000 + (2 \cdot 5 + 2) \cdot 4 = 1048.
>    $$

A second kind of exam problem gives the address of one element instead of the base. The base is not needed then, because the difference between two addresses depends only on the difference of the offsets. If, in a row-major `int A[5][6]`, the element `A[2][3]` is at 1100, then `A[4][1]` lies $(4 - 2) \cdot 6 + (1 - 3) = 10$ elements further on, at $1100 + 10 \cdot 4 = 1140$. An offset difference can be negative: `A[1][5]` lies $-6 + 2 = -4$ elements away, at 1084.

**A matrix as one long array.** Because the layout is a single line, a whole matrix can be processed as a 1-D array of R · C elements. Position k = i · C + j of the line holds `A[i][j]`, and the way back is i = k / C and j = k % C with integer division. This is also how a matrix whose size is known only at run time is usually stored: one `malloc` of R · C elements, indexed as `m[i * C + j]` ([one contiguous block](/dynamic-memory-in-c#contiguous-2d)). A loop over k visits the elements in row-major order and can shift elements from one row into the previous one, which the [vowel problem](#interview) below needs.

> [!DEEPER] Going deeper: three dimensions, row pointers and Java
>
> **More dimensions.** For `T A[D1][D2][D3]` in row-major order, element `A[i][j][k]` lies $(i \cdot D_2 + j) \cdot D_3 + k$ elements after the base. Each further dimension multiplies the offset so far by its size and adds its index, and the first size $D_1$ never appears.
>
> **A pointer to the first element.** Treating `&A[0][0]` as an `int *` and indexing it up to R · C − 1 works on every common compiler, but the C standard defines pointer arithmetic only within one array object, and `&A[0][0]` points into row 0, an array of C ints. A strict reading makes `p[C]` and beyond undefined. Byte offsets through a `char *` over the whole object, as in the program above, and a `malloc` block indexed as `m[i * C + j]` are both fully defined.
>
> **Row pointers.** A matrix built as an array of row pointers, `int **m`, with each row allocated separately, has no single address formula: the rows can lie anywhere, and `m[i][j]` first loads the pointer `m[i]` and then indexes it. Rows can even have different lengths. In Java, a 2-D array is exactly this: `int[][]` is an array whose elements are references to separate `int[]` objects, every access is checked against the array's length, and a bad index throws `ArrayIndexOutOfBoundsException` ([arrays in Java](/arrays-strings-and-stringbuilder-in-java)).

<Quiz id="q2" />

<Quiz id="q3" />

## Inserting and deleting by shifting {#insert-delete}

To insert x at index pos, the elements at pos to n − 1 must each move one place right to open a gap. The loop has to start at the end. Copying `a[pos]` into `a[pos + 1]` first would overwrite `a[pos + 1]` before it had moved, and every later slot would receive the same value.

Take 10 20 30 40 50 and insert 5 at index 0. First 50 moves to index 5, then 40 to index 4, 30 to index 3, 20 to index 2 and 10 to index 1, and finally 5 is written at index 0: five shifts and one write, as Figure 3 shows.

![Top row: 10 20 30 40 50 in slots 0 to 4, with slot 5 empty. Curved arrows move each value one slot right, numbered in the order they happen: 50 first, then 40, 30, 20 and 10 last. Bottom row: 5 10 20 30 40 50, with 5 written into slot 0 after the five shifts.](figures/insert-shift.svg)

*Figure 3. Inserting 5 at index 0. The shifts run from the end, so no value is overwritten before it has moved.*

<StruxReplay input="verify/strux/arr-insert-front.json" label="Watch this insertion in Strux" />

Strux's `insert_at` returns the new count, and the old count when the array is full, while the version below returns a status as the series does everywhere. The shifting loop is the same in both.

Inserting at pos shifts n − pos elements. At the end, pos = n, nothing moves and the insert costs $\Theta(1)$; at the front all n elements move and it costs $\Theta(n)$. If every position from 0 to n is equally likely, the average number of shifts is

$$
\frac{1}{n+1}\sum_{pos=0}^{n} (n - pos) = \frac{n}{2},
$$

which is still $\Theta(n)$.

Deleting index pos is the mirror image: `a[pos + 1]` to `a[n − 1]` each move one place left, starting from the front, for n − 1 − pos shifts. Deleting index 0 from 10 20 30 40 50 60 moves five elements and leaves 20 30 40 50 60 with n = 5. Nothing is erased. Slot 5 still holds 60, but the count no longer includes it, and the next insertion will overwrite it.

<StruxReplay input="verify/strux/arr-delete-front.json" label="Watch this deletion in Strux" />

```c id="shift-core"
bool insert_at(Array *a, int pos, int x)
{
    if (a->n == CAP || pos < 0 || pos > a->n)
        return false;
    for (int i = a->n; i > pos; i--)  // from the end
        a->data[i] = a->data[i - 1];
    a->data[pos] = x;
    a->n++;
    return true;
}

bool delete_at(Array *a, int pos, int *out)
{
    if (pos < 0 || pos >= a->n)
        return false;
    *out = a->data[pos];
    for (int i = pos; i < a->n - 1; i++)
        a->data[i] = a->data[i + 1];
    a->n--;
    return true;
}
```

Note that `insert_at` accepts pos = n, which appends, but `delete_at` rejects it, because index n holds no element. The full program below inserts and deletes on the array from the examples and shows each failure case.

<details><summary>Full program</summary>

```c title="array.c"
#include <stdbool.h>
#include <stdio.h>

#define CAP 8

typedef struct {
    int data[CAP];   // the block: room for CAP ints
    int n;           // elements in use: data[0..n-1]
} Array;

bool get(const Array *a, int i, int *out)
{
    if (i < 0 || i >= a->n)
        return false;       // out of range: *out untouched
    *out = a->data[i];      // one address computation
    return true;
}

bool set(Array *a, int i, int x)
{
    if (i < 0 || i >= a->n)
        return false;
    a->data[i] = x;
    return true;
}

bool find(const Array *a, int x, int *pos)
{
    for (int i = 0; i < a->n; i++)
        if (a->data[i] == x) {
            *pos = i;
            return true;
        }
    return false;
}

bool insert_at(Array *a, int pos, int x)
{
    if (a->n == CAP || pos < 0 || pos > a->n)
        return false;
    for (int i = a->n; i > pos; i--)  // from the end
        a->data[i] = a->data[i - 1];
    a->data[pos] = x;
    a->n++;
    return true;
}

bool delete_at(Array *a, int pos, int *out)
{
    if (pos < 0 || pos >= a->n)
        return false;
    *out = a->data[pos];
    for (int i = pos; i < a->n - 1; i++)
        a->data[i] = a->data[i + 1];
    a->n--;
    return true;
}

void show(const char *label, const Array *a)
{
    printf("%-16s", label);
    for (int i = 0; i < a->n; i++)
        printf(" %d", a->data[i]);
    printf("  (n = %d)\n", a->n);
}

int main(void)
{
    Array a = {{10, 20, 30, 40, 50}, 5};
    int x, pos;

    show("start:", &a);
    insert_at(&a, 0, 5);
    show("insert 5 at 0:", &a);
    insert_at(&a, 4, 35);
    show("insert 35 at 4:", &a);
    delete_at(&a, 0, &x);
    show("delete at 0:", &a);
    printf("removed %d\n", x);
    if (find(&a, 40, &pos))
        printf("40 is at index %d\n", pos);
    if (!get(&a, 6, &x))
        printf("get(6) fails: only %d elements\n", a.n);
    insert_at(&a, 6, 60);
    insert_at(&a, 7, 70);
    if (!insert_at(&a, 0, 1))
        printf("insert fails: all %d slots in use\n", CAP);
    return 0;
}
```

```text output-of="array.c"
start:           10 20 30 40 50  (n = 5)
insert 5 at 0:   5 10 20 30 40 50  (n = 6)
insert 35 at 4:  5 10 20 30 35 40 50  (n = 7)
delete at 0:     10 20 30 35 40 50  (n = 6)
removed 5
40 is at index 4
get(6) fails: only 6 elements
insert fails: all 8 slots in use
```

</details>

**Why is insertion at the front of an array $\Theta(n)$?** This is a favourite interview question. The address formula requires the elements to be contiguous and in index order, so the formula leaves no place for a gap: making room at index 0 means moving all n elements. When the order of the elements does not matter, both operations become $\Theta(1)$. To delete index pos, copy the last element into slot pos and decrease n; to insert at pos, move `a[pos]` to slot n and write x into slot pos. A sorted array cannot use either trick. There, [binary search](/binary-search) finds the position in $\Theta(\log n)$ comparisons, but the shifting still costs $\Theta(n)$.

> [!DEEPER] Going deeper: memmove, memcpy and Java's arraycopy
>
> The shifting loop can be replaced by one library call. To open the gap, `memmove(a + pos + 1, a + pos, k)` moves k = (n − pos) · sizeof(int) bytes one int to the right. `memcpy` must not be used here: the source and destination overlap, and the C standard leaves `memcpy` on overlapping regions undefined, while `memmove` behaves as if it copied through a temporary buffer. Either way the work is still proportional to n − pos. In Java's library, `System.arraycopy` is specified to work correctly when the two ranges overlap, and OpenJDK's `ArrayList.add(index, element)` uses it to shift the tail of its array one place right ([collections in Java](/collections-in-java)).

<Quiz id="q4" />

## Reversing in place {#reverse}

To reverse an array, two indices, `lo` at the first element and `hi` at the last, swap their elements and step towards each other until they meet. For 1 2 3 4 5 6 7 the swaps exchange 1 with 7, 2 with 6 and 3 with 5, and the middle element 4 stays where it is. An array of n elements needs $\lfloor n/2 \rfloor$ swaps, so the time is $\Theta(n)$, and the extra memory is a constant number of variables, $\Theta(1)$ auxiliary space. An algorithm that rearranges its input using only $\Theta(1)$ extra memory is called **in place**, the term [measuring algorithms](/performance-of-algorithms#aux-space) introduced.

The loop condition `lo < hi` handles both lengths. With an even number of elements the indices cross after the last swap, and with an odd number they meet on the middle element, which needs no swap. A version that loops over all n positions instead of half of them swaps every pair twice and leaves the array unchanged, a classic bug.

The function `reverse(a, lo, hi)`, listed in the next section, takes the two ends as parameters, so it can reverse any part of an array, which is what rotation needs.

## Rotating by three reversals {#rotate}

Rotating an array left by k moves every element k places towards the front, and the first k elements wrap round to the end. Rotating 1 2 3 4 5 6 7 left by 3 gives 4 5 6 7 1 2 3. There are three common ways to do it:

- Rotate by one place, k times. Each one-place rotation moves all n elements, so the total is $\Theta(nk)$.
- Copy the first k elements into a temporary array, slide the other n − k left, and copy the k back to the end. This takes $\Theta(n)$ time and $\Theta(k)$ extra space.
- Use three reversals, which takes $\Theta(n)$ time and $\Theta(1)$ extra space.

The third method is the one to know. Write the array as two blocks, X for the first k elements and Y for the rest, so the rotation turns XY into YX. Writing $X^R$ for X reversed, reversing a sequence of two blocks reverses each block and also swaps their order, so

$$
\big(X^R\,Y^R\big)^R = \big(Y^R\big)^R \big(X^R\big)^R = Y X.
$$

So reverse X, reverse Y, then reverse the whole array:

| Step | Array |
|:--|:--|
| start | 1 2 3 4 5 6 7 |
| reverse `a[0..2]` | 3 2 1 4 5 6 7 |
| reverse `a[3..6]` | 3 2 1 7 6 5 4 |
| reverse `a[0..6]` | 4 5 6 7 1 2 3 |

The three reversals make $1 + 2 + 3 = 6$ swaps. In general they make $\lfloor k/2 \rfloor + \lfloor (n-k)/2 \rfloor + \lfloor n/2 \rfloor$ swaps, at most n.

<StruxReplay input="verify/strux/arr-rotate-3.json" label="Watch the three reversals in Strux" />

```c id="rotate-core"
// reverse a[lo..hi] in place
void reverse(int a[], int lo, int hi)
{
    while (lo < hi) {
        swap(&a[lo], &a[hi]);
        lo++;
        hi--;
    }
}

// move every element k places left; the first k wrap round
void rotate_left(int a[], int n, int k)
{
    if (n == 0)
        return;          // k % 0 would divide by zero
    k = k % n;
    reverse(a, 0, k - 1);
    reverse(a, k, n - 1);
    reverse(a, 0, n - 1);
}
```

The edge cases are where interviews probe. Rotating by n brings every element back to its place, so only k mod n matters, and rotating 7 elements left by 10 gives the same result as rotating them by 3. With k mod n = 0, the first call reverses the empty range `a[0..−1]`, which does nothing, and the whole array is reversed twice. An empty array has to be caught before `k % n`, because the remainder by zero is undefined behaviour in C. Rotating right by k is rotating left by n − (k mod n).

> [!DEEPER] Going deeper: the juggling method
>
> A rotation can also move every element exactly once. After a left rotation by k, slot i receives the element from slot (i + k) mod n. Starting at slot 0, save its element, fill slot 0 from slot k, slot k from slot 2k, and so on modulo n, until the next slot to copy from would be slot 0 again; the slot being filled at that point, slot n − k in the first chain, receives the saved element instead. Each chain is a cycle of the permutation, and there are gcd(n, k) of them. For n = 6 and k = 2 there are 2 cycles, slots 0, 2, 4 and slots 1, 3, 5. The method makes n element moves plus one save per cycle, against about 3n assignments for the n swaps of the three reversals, but it jumps through memory with stride k, so on large arrays the reversals, which walk memory in order, are usually as fast or faster.

<details><summary>Full program</summary>

```c title="rotate.c"
#include <stdio.h>

void swap(int *x, int *y)
{
    int t = *x;
    *x = *y;
    *y = t;
}

// reverse a[lo..hi] in place
void reverse(int a[], int lo, int hi)
{
    while (lo < hi) {
        swap(&a[lo], &a[hi]);
        lo++;
        hi--;
    }
}

// move every element k places left; the first k wrap round
void rotate_left(int a[], int n, int k)
{
    if (n == 0)
        return;          // k % 0 would divide by zero
    k = k % n;
    reverse(a, 0, k - 1);
    reverse(a, k, n - 1);
    reverse(a, 0, n - 1);
}

void rotate_right(int a[], int n, int k)
{
    if (n > 0)
        rotate_left(a, n, n - k % n);
}

void show(const char *label, const int a[], int n)
{
    printf("%-18s", label);
    for (int i = 0; i < n; i++)
        printf(" %d", a[i]);
    printf("\n");
}

int main(void)
{
    int a[] = {1, 2, 3, 4, 5, 6, 7};
    int b[] = {1, 2, 3, 4, 5, 6, 7};
    int c[] = {1, 2, 3, 4, 5, 6, 7};
    int n = 7;

    reverse(a, 0, n - 1);
    show("reversed:", a, n);
    reverse(a, 0, n - 1);
    rotate_left(a, n, 3);
    show("left by 3:", a, n);
    rotate_left(b, n, 10);
    show("left by 10:", b, n);
    rotate_right(c, n, 3);
    show("right by 3:", c, n);
    rotate_left(c, n, 7);
    show("then left by 7:", c, n);
    return 0;
}
```

```text output-of="rotate.c"
reversed:          7 6 5 4 3 2 1
left by 3:         4 5 6 7 1 2 3
left by 10:        4 5 6 7 1 2 3
right by 3:        5 6 7 1 2 3 4
then left by 7:    5 6 7 1 2 3 4
```

</details>

<Quiz id="q5" />

## Merging two sorted arrays {#merge}

Given a sorted array a of na elements and a sorted array b of nb elements, the task is to produce one sorted array c of na + nb elements. Because each input is sorted, the smallest element not yet copied is always at the front of a or at the front of b. The merge therefore keeps one read index in each input and one write index in the output, compares the two front elements, copies the smaller one and advances past it. When one input runs out, the rest of the other is copied as it is.

With a = 3 9 14 20 and b = 5 6 15 27 31, the comparisons are 3 against 5, 9 against 5, 9 against 6, 9 against 15, 14 against 15, 20 against 15 and 20 against 27. After the seventh comparison a is used up, and 27 and 31 are copied without comparing anything. The result is 3 5 6 9 14 15 20 27 31.

Each comparison outputs one element, and the last element never needs one, so a merge makes at most na + nb − 1 comparisons, 8 in the example. It makes at least min(na, nb), which happens when all of one array comes before all of the other. Either way the time is $\Theta(na + nb)$, and the output array takes $\Theta(na + nb)$ extra space.

```c id="merge-core"
// merge sorted a[0..na-1] and b[0..nb-1] into c; returns the count
int merge(const int a[], int na, const int b[], int nb, int c[])
{
    int i = 0, j = 0, k = 0;
    while (i < na && j < nb) {
        if (a[i] <= b[j])      // on a tie, a goes first
            c[k++] = a[i++];
        else
            c[k++] = b[j++];
    }
    while (i < na)
        c[k++] = a[i++];
    while (j < nb)
        c[k++] = b[j++];
    return k;
}
```

The test `a[i] <= b[j]` takes the element from a when the two are equal. With `<` the output would still be sorted, but equal keys from b would come before those from a, so the merge would no longer be [stable](/introduction-to-sorting#stable). [Merge sort](/merge-sort#merge) is built on this procedure and is stable only because its merge is.

<details><summary>Full program</summary>

```c title="merge.c"
#include <stdio.h>

// merge sorted a[0..na-1] and b[0..nb-1] into c; returns the count
int merge(const int a[], int na, const int b[], int nb, int c[])
{
    int i = 0, j = 0, k = 0;
    while (i < na && j < nb) {
        if (a[i] <= b[j])      // on a tie, a goes first
            c[k++] = a[i++];
        else
            c[k++] = b[j++];
    }
    while (i < na)
        c[k++] = a[i++];
    while (j < nb)
        c[k++] = b[j++];
    return k;
}

// a holds na sorted ints and has room for nb more; b holds nb sorted ints
void merge_into(int a[], int na, const int b[], int nb)
{
    int i = na - 1, j = nb - 1, k = na + nb - 1;
    while (j >= 0) {
        if (i >= 0 && a[i] > b[j])
            a[k--] = a[i--];
        else
            a[k--] = b[j--];
    }
}

void show(const char *label, const int a[], int n)
{
    printf("%s", label);
    for (int i = 0; i < n; i++)
        printf(" %d", a[i]);
    printf("\n");
}

int main(void)
{
    int a[] = {3, 9, 14, 20}, b[] = {5, 6, 15, 27, 31};
    int c[9];
    int k = merge(a, 4, b, 5, c);
    show("merged:", c, k);

    int x[6] = {1, 2, 3}, y[] = {2, 5, 6};
    merge_into(x, 3, y, 3);
    show("merged in place:", x, 6);
    return 0;
}
```

```text output-of="merge.c"
merged: 3 5 6 9 14 15 20 27 31
merged in place: 1 2 2 3 5 6
```

</details>

> [!STRUX] Practice in Strux
> - [Reverse in place](strux:topic/arr-reverse) has presets of odd and even length; predict where the two indices stop before playing each one.
> - [Merge two sorted arrays](strux:topic/arr-merge) has an "Equal values" preset that shows which array a tie is taken from.
> - [Arrays, cell by cell](strux:course/arrays) walks through traversal, insertion, deletion, reversal, rotation and merging in order, with a note on what to watch at each step.

<Quiz id="q6" />

## Traversing a matrix: transpose and spiral {#matrix-traversals}

Two classic matrix problems are really questions about index arithmetic: which element goes where, and in what order the loops visit them.

### Transposing in place {#transpose}

The transpose of a matrix turns rows into columns: element `A[i][j]` moves to position `[j][i]`. An R × C matrix becomes a C × R matrix, so the simple method writes the result into a new array (an in-place transpose of a non-square block exists, but it follows permutation cycles like the [juggling method](#rotate) for rotation). A square matrix can be transposed in place: every element above the main diagonal swaps with its mirror image below it, and the diagonal stays where it is.

```c id="transpose-core"
// turn rows into columns, in place (the matrix must be square)
void transpose(int n, int m[n][n])
{
    for (int i = 0; i < n; i++)
        for (int j = i + 1; j < n; j++)   // above the diagonal only
            swap(&m[i][j], &m[j][i]);
}
```

The inner loop starts at j = i + 1, so each pair is swapped exactly once, and an n × n matrix needs $n(n-1)/2$ swaps: 6 for a 4 × 4 matrix. If the inner loop started at j = 0, every pair would be swapped twice and the matrix would end up unchanged. The time is $\Theta(n^2)$, and no method that physically moves the elements can do better, since every element off the diagonal changes place. A library can instead return a transposed view in $\Theta(1)$: reading a row-major block in column-major order gives the transpose without moving anything.

<Quiz id="q7" />

<Quiz id="q8" />

### Spiral order {#spiral}

Spiral order lists the elements clockwise from the outside in. The usual solution keeps four walls, `top`, `bottom`, `left` and `right`, the first and last row and column not yet printed. Each round prints the top row from left to right and moves the top wall down, prints the right column from top to bottom and moves the right wall in, prints the bottom row from right to left and moves the bottom wall up, and prints the left column from bottom to top and moves the left wall in. The loop continues while top ≤ bottom and left ≤ right.

![A 3 by 4 grid holding 1 to 12 row by row. An arrow runs along the top row through 1, 2, 3 and 4, down the right column through 8 and 12, back along the bottom row through 11, 10 and 9, and up to 5. A second, inner arrow runs from 6 to 7. Labels mark the four walls: top, bottom, left and right.](figures/spiral.svg)

*Figure 4. Spiral order on a 3 by 4 matrix: 1 2 3 4 8 12 11 10 9 5 6 7.*

For the 3 × 4 matrix of Figure 4, the first round prints 1 2 3 4, then 8 12, then 11 10 9, then 5. The second round starts with top = bottom = 1, left = 1 and right = 2. It prints 6 7, and then the walls have crossed. Every element is printed once, so the walk takes $\Theta(RC)$ time.

```c id="spiral-core"
// print the matrix clockwise, from the outside in
void spiral(int rows, int cols, int m[rows][cols])
{
    int top = 0, bottom = rows - 1;
    int left = 0, right = cols - 1;
    while (top <= bottom && left <= right) {
        for (int i = left; i <= right; i++)
            printf(" %d", m[top][i]);
        top++;
        for (int i = top; i <= bottom; i++)
            printf(" %d", m[i][right]);
        right--;
        if (top <= bottom) {              // a bottom row is left
            for (int i = right; i >= left; i--)
                printf(" %d", m[bottom][i]);
            bottom--;
        }
        if (left <= right) {              // a left column is left
            for (int i = bottom; i >= top; i--)
                printf(" %d", m[i][left]);
            left++;
        }
    }
    printf("\n");
}
```

The two `if` tests are the part most solutions get wrong. They matter when a single row or a single column remains. Without the first test, the second round of the 3 × 4 example would walk row 1 again from right to left after 6 7, between the new walls, and print 6 a second time. Square matrices hide the bug, since their walls cross only after a full round (an odd size leaves one centre element, which the top-row loop prints), so a spiral should always be tested on a wide and on a tall matrix.

<details><summary>Full program</summary>

```c title="matrix.c"
#include <stdio.h>

void swap(int *x, int *y)
{
    int t = *x;
    *x = *y;
    *y = t;
}

// turn rows into columns, in place (the matrix must be square)
void transpose(int n, int m[n][n])
{
    for (int i = 0; i < n; i++)
        for (int j = i + 1; j < n; j++)   // above the diagonal only
            swap(&m[i][j], &m[j][i]);
}

// print the matrix clockwise, from the outside in
void spiral(int rows, int cols, int m[rows][cols])
{
    int top = 0, bottom = rows - 1;
    int left = 0, right = cols - 1;
    while (top <= bottom && left <= right) {
        for (int i = left; i <= right; i++)
            printf(" %d", m[top][i]);
        top++;
        for (int i = top; i <= bottom; i++)
            printf(" %d", m[i][right]);
        right--;
        if (top <= bottom) {              // a bottom row is left
            for (int i = right; i >= left; i--)
                printf(" %d", m[bottom][i]);
            bottom--;
        }
        if (left <= right) {              // a left column is left
            for (int i = bottom; i >= top; i--)
                printf(" %d", m[i][left]);
            left++;
        }
    }
    printf("\n");
}

// rotate a square matrix 90 degrees clockwise
void rotate90(int n, int m[n][n])
{
    transpose(n, m);
    for (int i = 0; i < n; i++)           // then mirror each row
        for (int lo = 0, hi = n - 1; lo < hi; lo++, hi--)
            swap(&m[i][lo], &m[i][hi]);
}

void print(int rows, int cols, int m[rows][cols])
{
    for (int i = 0; i < rows; i++) {
        for (int j = 0; j < cols; j++)
            printf("%3d", m[i][j]);
        printf("\n");
    }
}

int main(void)
{
    int sq[4][4] = {{1, 2, 3, 4}, {5, 6, 7, 8},
                    {9, 10, 11, 12}, {13, 14, 15, 16}};
    int wide[3][4] = {{1, 2, 3, 4}, {5, 6, 7, 8}, {9, 10, 11, 12}};
    int img[3][3] = {{1, 2, 3}, {4, 5, 6}, {7, 8, 9}};

    printf("spiral of 3 x 4:");
    spiral(3, 4, wide);
    printf("spiral of 4 x 4:");
    spiral(4, 4, sq);
    transpose(4, sq);
    printf("4 x 4 transposed:\n");
    print(4, 4, sq);
    rotate90(3, img);
    printf("3 x 3 rotated clockwise:\n");
    print(3, 3, img);
    return 0;
}
```

```text output-of="matrix.c"
spiral of 3 x 4: 1 2 3 4 8 12 11 10 9 5 6 7
spiral of 4 x 4: 1 2 3 4 8 12 16 15 14 13 9 5 6 7 11 10
4 x 4 transposed:
  1  5  9 13
  2  6 10 14
  3  7 11 15
  4  8 12 16
3 x 3 rotated clockwise:
  7  4  1
  8  5  2
  9  6  3
```

</details>

> [!STRUX] Practice in Strux
> - [Transpose in place](strux:topic/mat-transpose) has an "Already symmetric" preset; predict how many swaps change nothing before playing it.
> - [Spiral order](strux:topic/mat-spiral) has wide, tall and one-row presets, the cases where the two guard tests decide what gets printed.

## Interview questions {#interview}

The rotate, merge and matrix problems above appear on LeetCode as 189 (Rotate Array), 88 (Merge Sorted Array), 54 (Spiral Matrix) and 867 (Transpose Matrix). The four problems below are the variants that interviews and exams ask most often.

**Problem 1.** Rotate 1 2 3 4 5 6 7 to the right by k = 3, in place, as LeetCode 189 asks. What changes for k = 10?

> [!SOLUTION] Show solution
>
> 1. Rotating right by k moves the last k elements to the front. It is the same as rotating left by $n - k$, here $7 - 3 = 4$.
> 2. With three reversals in the other order: reverse the whole array to 7 6 5 4 3 2 1, reverse the first 3 to 5 6 7 4 3 2 1, and reverse the remaining 4 to get 5 6 7 1 2 3 4.
> 3. For k = 10, reduce first:
>
>    $$
>    10 \bmod 7 = 3,
>    $$
>
>    so the answer is the same. Without the reduction, the first reversal would run past the end of the array.

**Problem 2.** An array `a` holds the sorted values 1 2 3 and has room for three more ints after them. Merge the sorted array 2 5 6 into it without a second buffer (LeetCode 88).

> [!SOLUTION] Show solution
>
> 1. Merging from the front would overwrite elements of a that have not been read yet. The free space is at the end, so merge from the back: compare the largest remaining elements and write the larger one into the last free slot.
> 2. Keep i at the last element of a, j at the last element of b and k at the last slot. The write index stays ahead of the read index, $k = i + j + 1 > i$ while b has elements left, so nothing unread is overwritten.
> 3. The loop stops when b is used up. Whatever is left of a is already in place, so it needs no copying.
>
>    ```c id="merge-into"
>    void merge_into(int a[], int na, const int b[], int nb)
>    {
>        int i = na - 1, j = nb - 1, k = na + nb - 1;
>        while (j >= 0) {
>            if (i >= 0 && a[i] > b[j])
>                a[k--] = a[i--];
>            else
>                a[k--] = b[j--];
>        }
>    }
>    ```
>
> 4. The result is 1 2 2 3 5 6, in $\Theta(na + nb)$ time with $\Theta(1)$ extra space. On a tie the element of b goes to the back, so equal keys keep their order and the merge is stable.

**Problem 3.** Rotate an n × n matrix by 90 degrees clockwise in place (LeetCode 48), for example the 3 × 3 matrix with rows 1 2 3, 4 5 6 and 7 8 9.

> [!SOLUTION] Show solution
>
> 1. A clockwise quarter turn sends the element at `[i][j]` to `[j][n-1-i]`: the first row becomes the last column.
> 2. A transpose sends `[i][j]` to `[j][i]`, and reversing each row then sends `[j][i]` to `[j][n-1-i]`. The two steps together are the rotation.
> 3. Transposing gives rows 1 4 7, 2 5 8 and 3 6 9; reversing each row gives 7 4 1, 8 5 2 and 9 6 3. Both steps are in place and take $\Theta(n^2)$ time; the full program in the [spiral section](#spiral) prints this result.

**Problem 4.** A 4 × 6 matrix of capital letters, allocated at run time, holds the rows A S D U C J, P R I J K L, M N T W O Y and Q S F D B L. Delete every vowel. After each deletion, the letters that follow shift one place back in row-major order, moving from the start of one row to the end of the previous row, and the space freed at the end is filled with X. Show the final matrix.

> [!SOLUTION] Show solution
>
> 1. Store the matrix as one block of 24 chars and index `A[i][j]` as `m[i * 6 + j]`. Shifting across row boundaries is then ordinary shifting in a 1-D array.
> 2. The vowels in row-major order are A at `[0][0]`, U at `[0][3]`, I at `[1][2]` and O at `[2][4]`. The first vowel deleted is A.
> 3. Shifting the tail after each of the four deletions costs up to 24 moves each. One pass does all the work instead: a read index r visits every slot, a write index w marks the next slot to keep, and each consonant is copied from r to w. This costs $\Theta(RC)$ for any number of vowels. The read and write indices are a pattern of their own in [array problem patterns](/array-problem-patterns#read-write).
> 4. The 20 consonants fill the first 20 slots and 4 X's fill the rest, so the rows become S D C J P R, J K L M N T, W Y Q S F D and B L X X X X.

<details><summary>Full program</summary>

```c title="vowels.c"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

bool is_vowel(char c)
{
    return c == 'A' || c == 'E' || c == 'I' || c == 'O' || c == 'U';
}

void print(const char *m, int rows, int cols)
{
    for (int i = 0; i < rows; i++) {
        for (int j = 0; j < cols; j++)
            printf(" %c", m[i * cols + j]);   // m[i][j]
        printf("\n");
    }
}

int main(void)
{
    int rows = 4, cols = 6, size = rows * cols;
    char *m = malloc((size_t)size);           // one block, row-major
    if (m == NULL)
        return 1;
    memcpy(m, "ASDUCJPRIJKLMNTWOYQSFDBL", (size_t)size);
    print(m, rows, cols);

    int w = 0;                                // next slot to write
    for (int r = 0; r < size; r++)            // r reads every slot
        if (!is_vowel(m[r]))
            m[w++] = m[r];
    printf("%d vowels deleted\n", size - w);
    while (w < size)
        m[w++] = 'X';
    print(m, rows, cols);
    free(m);
    return 0;
}
```

```text output-of="vowels.c"
 A S D U C J
 P R I J K L
 M N T W O Y
 Q S F D B L
4 vowels deleted
 S D C J P R
 J K L M N T
 W Y Q S F D
 B L X X X X
```

</details>

Every array in this chapter has a fixed capacity, and an insert into a full array fails. [Dynamic arrays and amortized analysis](/dynamic-arrays-and-amortized-analysis) removes that limit by moving the elements into a block twice as large whenever the array fills, and shows why an append still costs $\Theta(1)$ on average over any sequence of appends, its amortized cost, even though a single append can copy every element.
