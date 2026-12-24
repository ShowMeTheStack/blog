---
title: "Design, Round 2, 11: Sparse Vector Dot Product"
slug: "design-problems-11"
date: "2026-12-24"
updated: "2026-12-24"
description: "How to store a vector that is almost all zeros by keeping only its non-zero entries, and how to compute the dot product of two such vectors with a two-pointer walk whose cost depends on the number of non-zeros."
tags: [data-structures, algorithms, interview-problems, design, c]
series: "Data Structures and Algorithms"
series_order: 250
teaches: [lc1570-dot-product-of-two-sparse-vectors]
mentions: [open-addressing, linear-probing, primary-clustering, quadratic-probing]
prerequisites: [open-addressing, design-problems-10]
merged_from: []
---

A design problem asks for a small data structure together with the functions that use it, and the work lies in choosing what to store so that every function is cheap. The [hash table chapter on open addressing](/open-addressing) stored keys so that a lookup is a short probe, and the [previous chapter](/design-problems-10) packed strings into one text and walked over nested lists. This chapter has one problem in which the shape of the data decides the structure: the vectors are mostly zeros, so only the non-zero entries are worth keeping. The dot product that follows is a [two-pointer walk](/array-problem-patterns#two-sum-sorted) over two sorted lists, the same walk that merges two sorted arrays in [merge sort](/merge-sort).

## Dot product of sparse vectors {#lc1570}

Practise it on LeetCode: 1570. Dot Product of Two Sparse Vectors.

A vector of length $n$ holds integers, and almost all of them are 0. We want a structure that does not spend memory on the zeros, and a function that returns the dot product of two such vectors, which is the sum of `a[i] * b[i]` over all positions $i$. Both vectors are built once, and the dot product may be asked many times. The values are small enough that the sum fits in an `int`.

Our example has $n = 8$.

```text
a = 0 3 0 0 5 0 2 0
b = 4 0 0 7 1 0 6 0
```

A product is non-zero only at a position where both vectors are non-zero. Those positions are 4 and 6, so the dot product is $5 \cdot 1 + 2 \cdot 6 = 17$. Position 1 has 3 in `a` and 0 in `b`, and positions 0 and 3 have 4 and 7 in `b` and 0 in `a`, so none of the three adds anything.

### Brute force {#lc1570-brute}

The direct way keeps every entry, zeros included, and multiplies all $n$ pairs. For our example that is 8 multiplications to find a sum that only two of them contribute to. The time is $O(n)$ per dot product and each vector uses $n$ integers. The cost is easy to accept for $n = 8$. With $n = 100000$ and 50 non-zeros in each vector, the program makes 100000 multiplications and stores 100000 integers per vector to represent 50 numbers. The answer is right, and the interviewer wants the cost to depend on the number of non-zeros.

<details><summary>Brute force program</summary>

```c title="sparse_dot_brute.c"
#include <stdio.h>

/* The brute force: keep every position,
   zeros too, and multiply all n pairs.
   O(n) time and O(n) space per vector,
   even when almost everything is 0. */
int dense_dot(const int a[], const int b[],
              int n)
{
    int i, sum = 0;
    for (i = 0; i < n; i++)
        sum += a[i] * b[i];
    return sum;
}

int main(void)
{
    int a[8] = {0, 3, 0, 0, 5, 0, 2, 0};
    int b[8] = {4, 0, 0, 7, 1, 0, 6, 0};
    printf("dot = %d\n", dense_dot(a, b, 8));
    return 0;
}
```

```text output-of="sparse_dot_brute.c"
dot = 17
```

</details>

### The key observation {#lc1570-idea}

Say it in two steps. A product is non-zero only where both entries are non-zero, so the zeros never need to be stored or visited. Therefore store each vector as the list of its non-zero entries, each as a pair of a position and a value, in increasing order of position.

Now the dot product is a walk over two sorted lists, with one pointer `i` in the first list and one pointer `j` in the second. Compare the two positions under the pointers.

- If the position in the first list is smaller, that entry has no partner in the other vector, because every later position there is larger. Move `i` on.
- If the position in the second list is smaller, move `j` on for the same reason.
- If the positions are equal, both vectors are non-zero there. Add the product of the two values to the sum and move both pointers.

Every step moves at least one pointer, and a pointer never moves back, so the walk is short when the lists are short. The increasing order of the positions is what makes the argument "all later positions are larger" true.

<Quiz id="q1" />

### The solution in C {#lc1570-code}

The structure `SVec` records the length `n`, the number of non-zeros `k`, and two arrays `pos` and `val` of `k` entries each, where `val[t]` is the value at position `pos[t]`. The function `svec_build` fills it from an ordinary array. Its first loop counts the non-zeros so that exactly `k` slots are allocated, and its second loop copies each non-zero entry. The copy loop goes through `i` upwards, so `pos` comes out in increasing order without any sorting. The helper `ints` asks `malloc` for `k + 1` integers, because a request for zero bytes may return a null pointer on some systems, and an all-zero vector with `k = 0` must still be a valid structure. The listing shows `svec_build` and `svec_dot`. The structure definition, `ints`, `svec_free` and the printing code are in the Full program box.

```c id="lc1570-core"
void svec_build(SVec *s, const int a[],
                int n)
{
    int i, k = 0;
    for (i = 0; i < n; i++)
        if (a[i] != 0)
            k++;
    s->n = n;
    s->k = k;
    s->pos = ints(k);
    s->val = ints(k);
    k = 0;
    for (i = 0; i < n; i++)
        if (a[i] != 0) {
            s->pos[k] = i;
            s->val[k] = a[i];
            k++;
        }
}
```

The function `svec_dot` below is the walk from the previous section. The loop runs while both lists have an entry left, because once one list is used up, the remaining entries of the other list have no partners. The three branches are the three cases above, and the equal case advances both pointers.

```c id="lc1570-core-b"
/* Only a position where BOTH are non-zero
   adds to the sum: walk the two sorted
   position lists together. */
int svec_dot(const SVec *x, const SVec *y)
{
    int i = 0, j = 0, sum = 0;
    while (i < x->k && j < y->k) {
        if (x->pos[i] < y->pos[j])
            i++;
        else if (x->pos[i] > y->pos[j])
            j++;
        else {
            sum += x->val[i] * y->val[j];
            i++;
            j++;
        }
    }
    return sum;
}
```

<details><summary>Full program</summary>

```c title="sparse_dot.c"
#include <stdio.h>
#include <stdlib.h>

/* A sparse vector keeps only its non-zero
   entries: the position and the value, in
   increasing position order. */
typedef struct {
    int n;        /* length of the vector */
    int k;        /* how many non-zeros */
    int *pos;     /* pos[0..k-1], increasing */
    int *val;     /* val[i] sits at pos[i] */
} SVec;

/* room for k ints (k + 1 so that k = 0
   still gets a block) */
static int *ints(int k)
{
    int *p;
    p = (int *)malloc((k + 1) * sizeof *p);
    if (p == NULL) exit(1);
    return p;
}

void svec_build(SVec *s, const int a[],
                int n)
{
    int i, k = 0;
    for (i = 0; i < n; i++)
        if (a[i] != 0)
            k++;
    s->n = n;
    s->k = k;
    s->pos = ints(k);
    s->val = ints(k);
    k = 0;
    for (i = 0; i < n; i++)
        if (a[i] != 0) {
            s->pos[k] = i;
            s->val[k] = a[i];
            k++;
        }
}

/* Only a position where BOTH are non-zero
   adds to the sum: walk the two sorted
   position lists together. */
int svec_dot(const SVec *x, const SVec *y)
{
    int i = 0, j = 0, sum = 0;
    while (i < x->k && j < y->k) {
        if (x->pos[i] < y->pos[j])
            i++;
        else if (x->pos[i] > y->pos[j])
            j++;
        else {
            sum += x->val[i] * y->val[j];
            i++;
            j++;
        }
    }
    return sum;
}

void svec_free(SVec *s)
{
    free(s->pos);
    free(s->val);
}

static void svec_print(const char *name,
                       const SVec *s)
{
    int i;
    printf("%s:", name);
    for (i = 0; i < s->k; i++)
        printf(" (%d,%d)", s->pos[i], s->val[i]);
    printf("\n");
}

int main(void)
{
    int a[8] = {0, 3, 0, 0, 5, 0, 2, 0};
    int b[8] = {4, 0, 0, 7, 1, 0, 6, 0};
    SVec x, y;
    svec_build(&x, a, 8);
    svec_build(&y, b, 8);
    svec_print("a", &x);
    svec_print("b", &y);
    printf("dot = %d\n", svec_dot(&x, &y));
    svec_free(&x);
    svec_free(&y);
    return 0;
}
```

</details>

```text id="lc1570-out" output-of="sparse_dot.c"
a: (1,3) (4,5) (6,2)
b: (0,4) (3,7) (4,1) (6,6)
dot = 17
```

<SeeLink src="verify/see/sparse_dot.c" output="lc1570-out" label="Step through this in See" />

### Trace on our example {#lc1570-trace}

For `a` the non-zero entries are the pairs (position, value) = (1, 3), (4, 5) and (6, 2), so $k = 3$. For `b` they are (0, 4), (3, 7), (4, 1) and (6, 6), so $k = 4$. The walk starts with `i = 0`, `j = 0` and `sum = 0`.

1. `i = 0` points at position 1 and `j = 0` at position 0. Since 1 is larger than 0, the entry of `b` at position 0 has no partner and `j` becomes 1.
2. Position 1 against position 3. Now 1 is smaller, so the entry of `a` at position 1 has no partner, and `i` becomes 1. The sum is still 0.
3. Position 4 against position 3. The entry of `b` at position 3 has no partner and `j` becomes 2.
4. Position 4 against position 4. The positions are equal, so the sum becomes $5 \cdot 1 = 5$ and both pointers move, giving `i = 2` and `j = 3`.
5. Position 6 against position 6. The sum becomes $5 + 2 \cdot 6 = 17$, and the pointers become `i = 3` and `j = 4`.

Now `i` is 3, which is the length of the first list, so the loop stops after 5 steps with the answer 17. The 5 steps compare with the 8 multiplications of the brute force, and the saving grows with $n$.

<details><summary>Trace of the run</summary>

```text id="lc1570-trace" output-of="sparse_dot_trace.c"
a = 0 3 0 0 5 0 2 0   -> k = 3: pos 1 val 3, pos 4 val 5, pos 6 val 2
b = 4 0 0 7 1 0 6 0   -> k = 4: pos 0 val 4, pos 3 val 7, pos 4 val 1, pos 6 val 6
start: i = 0, j = 0, sum = 0
step 1: i = 0 (pos 1), j = 0 (pos 0): 1 > 0, b's position has no partner, j++  -> i = 0, j = 1, sum = 0
step 2: i = 0 (pos 1), j = 1 (pos 3): 1 < 3, a's position has no partner, i++  -> i = 1, j = 1, sum = 0
step 3: i = 1 (pos 4), j = 1 (pos 3): 4 > 3, b's position has no partner, j++  -> i = 1, j = 2, sum = 0
step 4: i = 1 (pos 4), j = 2 (pos 4): equal, sum += 5 * 1 = 5  -> i = 2, j = 3, sum = 5
step 5: i = 2 (pos 6), j = 3 (pos 6): equal, sum += 2 * 6 = 12  -> i = 3, j = 4, sum = 17
stop: a's list is used up (i = 3 of 3, j = 4 of 4), 5 steps, dot = 17
```

</details>

<Quiz id="q2" />

### Cost and edge cases {#lc1570-cost}

Building a vector reads all $n$ entries twice, so it takes $O(n)$ time once per vector, and it stores $2k$ integers instead of $n$. For the dot product, let the two vectors have $k_a$ and $k_b$ non-zeros. Each step of the loop moves `i`, or `j`, or both, by one. The pointer `i` can move at most $k_a$ times and `j` at most $k_b$ times, so there are at most $k_a + k_b$ steps and the time is $O(k_a + k_b)$. In our example that is at most $3 + 4 = 7$ steps, and 5 happened. With $n = 100000$ and 50 non-zeros in each vector, the walk takes at most 100 steps against 100000 multiplications. The space for the two vectors is $O(k_a + k_b)$.

The edge cases follow from the loop test.

- If a vector is all zeros, its $k$ is 0, the loop never runs and the answer is 0. Because of the `k + 1` in `ints`, such a vector still has valid arrays.
- If two vectors share no non-zero position, such as 1 0 2 0 3 and 0 4 0 5 0, the walk runs until one list ends and adds nothing, so the answer is 0.
- An answer of 0 does not mean that no position is shared. The vectors 100 0 0 100 and 100 0 0 -100 share two positions, and the products 10000 and -10000 cancel.
- Negative values need no special care. For -2 0 3 -4 and 5 -1 -6 0, the shared positions are 0 and 2, and the sum is $-10 - 18 = -28$.
- A dense vector still works. Then $k = n$ and the walk is a plain merge of two lists of length $n$.
- The statement promises that the sum fits in an `int`. For larger values the accumulator needs a wider type, since the sum of many products can overflow.

<Quiz id="q3" />

> [!NOTE] Interview corner
> **Say aloud:** "A product is non-zero only where both entries are non-zero. I store the non-zero entries as position and value pairs, sorted by position, and walk the two lists with two pointers: the smaller position has no partner, equal positions multiply. The time is $O(k_a + k_b)$ and the space is $O(k)$ per vector."
>
> **Follow-ups:**
> - Why not a hash table? Keep a [hash map](/open-addressing) from position to value for one vector and look up each non-zero position of the other. That is also $O(k_a + k_b)$ expected time, but it needs hashing and extra memory, while the walk reads two arrays in order. Interviewers often want both named.
> - What if one vector is much sparser, so $k_b$ is far smaller than $k_a$? Look up each position of the sparse vector in the other list with [binary search](/binary-search), for $O(k_b \log k_a)$ time.
> - What if one vector is dense? Walk the sparse one and read the dense one by index.
> - What if the dot product is asked a million times? The lists are built once, and each query costs $O(k_a + k_b)$.
> - A sparse matrix? Keep one pair list per row and use the same walk.
>
> **Classic mistakes:** advancing only one pointer in the equal case, which skips the next partner and gives wrong sums; building the lists without sorted positions, so that the walk misses pairs; storing zeros "to be safe"; treating a null pointer from `malloc(0)` as an error; stating the cost as $O(n)$ when the question asked for it in terms of the non-zeros.

## What to remember {#summary}

When the data is mostly zeros, store only what matters. Keeping each vector as a sorted list of position and value pairs makes the memory proportional to the number of non-zeros. The dot product then walks the two lists with two pointers: the smaller position is skipped, equal positions are multiplied and added, and the walk ends when one list is used up. It takes at most $k_a + k_b$ steps, which on our example was 5 steps for the answer 17. A hash map or binary search handles the same problem and is worth naming when the two vectors differ greatly in sparsity.

<Quiz id="q4" />
