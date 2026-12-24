---
title: "Prefix Sums, Round 2, 6: Product of the Others Without Division and Product of the Last K Numbers"
slug: "prefix-sums-problems-6"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two prefix-product problems: the product of every other element without using division, and a stream that answers the product of its last k numbers in constant time."
tags: [data-structures, algorithms, interview-problems, prefix-sums, c]
series: "Data Structures and Algorithms"
series_order: 260
teaches: [lc238-product-of-array-except-self, lc1352-product-of-the-last-k-numbers]
mentions: [subarray-sum-equals-k-with-hashmap]
prerequisites: [prefix-sums-and-subarray-problems, prefix-sums-problems-5]
merged_from: []
---

A prefix sum array stores `P[i]`, the sum of the first `i` numbers, and answers any range sum with one subtraction. The idea and its first applications are in [prefix sums and range-sum queries](/prefix-sums-and-subarray-problems#prefix-sums). The last chapter of this round replaces plus by times. A prefix product `L[i]` is the product of the first `i` numbers, with `L[0] = 1` for the empty product, and the product of a stretch of numbers is a quotient of two prefix products whenever division is allowed and no number is zero.

Both problems below live on that remark. In the first one division is forbidden, so the prefixes are used from both ends. In the second one division is allowed, and the interesting part is what to do when a zero arrives.

## The product of all the others {#lc238}

Practise it on LeetCode: 238. Product of Array Except Self.

Given an array `a` of `n` integers, build an array `out` in which `out[i]` is the product of all elements of `a` except `a[i]`. Division is not allowed. For `a = {3, 1, 4, 2, 5}` the answer is `{40, 120, 30, 60, 24}`: the entry at index `0` is `1 * 4 * 2 * 5 = 40`, and every other entry is built the same way.

The array may contain zeros, so the problem is also a test of care. For `{5, 0, 2, 3}` the answer is `{0, 30, 0, 0}`: only the position of the zero keeps a nonzero product, because every other product contains the zero as a factor.

### Brute force {#lc238-brute}

For each index `i`, multiply all the other elements again. That is $n - 1$ multiplications for each of the $n$ indices, so the cost grows like $n^2$. For an array of ten thousand numbers the loops perform about a hundred million multiplications, which is slow but not absurd. The brute force is still worth having, because it is the reference that the fast version is compared against.

<details><summary>Brute force program</summary>

```c title="product_others_brute.c"
#include <stdio.h>

/* For every i multiply all the others again: cost about n * n. */
void product_brute(const int a[], int n, int out[])
{
    int i, j;
    for (i = 0; i < n; i++) {
        int p = 1;
        for (j = 0; j < n; j++)
            if (j != i)
                p *= a[j];
        out[i] = p;
    }
}

int main(void)
{
    int a[5] = {3, 1, 4, 2, 5};
    int out[5];
    int i;
    product_brute(a, 5, out);
    for (i = 0; i < 5; i++)
        printf("%d%c", out[i], i < 4 ? ' ' : '\n');
    return 0;
}
```

```text output-of="product_others_brute.c"
40 120 30 60 24
```

</details>

### The key observation {#lc238-idea}

The tempting idea is to multiply everything once and divide by `a[i]`. Division is forbidden, and it would also fail whenever the array contains a zero, since the total product is then `0` and dividing `0` by `0` has no meaning.

The way out is to split the product around position `i` into two parts. The product of all elements except `a[i]` is

$$
\begin{aligned}
\text{out}[i] ={}& (a[0] \cdots a[i-1]) \\
& \cdot\, (a[i+1] \cdots a[n-1]),
\end{aligned}
$$

the product of everything to the left of `i` times the product of everything to the right. The left factor is a prefix product, and the right factor is a suffix product. Neither needs division: a prefix product grows by one multiplication each step, and a suffix product can be grown the same way from the other end. At the ends of the array one side is empty, and the empty product is `1`.

### The solution in C {#lc238-code}

The solution uses the output array itself to hold the left products, so it needs no second array. The first loop fills `out[i]` with the product of `a[0]` to `a[i-1]`, using the previous entry: `out[i] = out[i-1] * a[i-1]`. The starting value `out[0] = 1` is the empty product. The early return for `n == 0` keeps the function from writing into an array that does not exist.

The second loop walks from the right. The variable `right` holds the product of the elements to the right of the current index, and starts at `1`. At index `i` the loop multiplies the stored left product by `right`, which completes `out[i]`, and then multiplies `right` by `a[i]` so that the next index to the left sees one more element. The order of those two statements matters: `right` must not include `a[i]` when `out[i]` is finished.

```c id="lc238-core"
void product_others(const int a[], int n,
                    int out[])
{
    int i, right = 1;
    if (n == 0)
        return;
    out[0] = 1;
    /* product of everything left */
    for (i = 1; i < n; i++)
        out[i] = out[i - 1] * a[i - 1];
    /* times everything right */
    for (i = n - 1; i >= 0; i--) {
        out[i] *= right;
        right *= a[i];
    }
}
```

<details><summary>Full program</summary>

```c title="product_others.c"
#include <stdio.h>

/* out[i] = product of every a[j] with j != i. No division. */
void product_others(const int a[], int n,
                    int out[])
{
    int i, right = 1;
    if (n == 0)
        return;
    out[0] = 1;
    /* product of everything left */
    for (i = 1; i < n; i++)
        out[i] = out[i - 1] * a[i - 1];
    /* times everything right */
    for (i = n - 1; i >= 0; i--) {
        out[i] *= right;
        right *= a[i];
    }
}

int main(void)
{
    int a[5] = {3, 1, 4, 2, 5};
    int b[4] = {5, 0, 2, 3};
    int out[5];
    int i;

    product_others(a, 5, out);
    for (i = 0; i < 5; i++)
        printf("%d%c", out[i], i < 4 ? ' ' : '\n');
    product_others(b, 4, out);
    for (i = 0; i < 4; i++)
        printf("%d%c", out[i], i < 3 ? ' ' : '\n');
    return 0;
}
```

</details>

```text id="lc238-out" output-of="product_others.c"
40 120 30 60 24
0 30 0 0
```

<SeeLink src="verify/see/product_others.c" output="lc238-out" label="Step through this in See" />

### Trace on our example {#lc238-trace}

The trace on `{3, 1, 4, 2, 5}` shows both passes. In the first pass the entries become `1, 3, 3, 12, 24`. For example `out[3]` is `out[2] * a[2]`, which is `3 * 4 = 12`, the product of the first three elements.

In the second pass `right` starts at `1`, and each line of the trace shows the entry before the multiplication, the value of `right` used, and the new value of `right`.

- Index `4`: the entry `24` times `1` stays `24`, and `right` becomes `5`.
- Index `3`: `12` times `5` is `60`, and `right` becomes `10`.
- Index `2`: `3` times `10` is `30`, and `right` becomes `40`.
- Index `1`: `3` times `40` is `120`, and `right` stays `40` because `a[1]` is `1`.
- Index `0`: `1` times `40` is `40`, the first answer, and `right` becomes `120`.

Read from index `0` upwards, the five values are the ones the program prints.

<details><summary>Trace of the run</summary>

```text id="lc238-trace" output-of="product_others_trace.c"
pass 1 (left products)
out[0]=1
i=1 out[1]=out[0]*a[0]=3
i=2 out[2]=out[1]*a[1]=3
i=3 out[3]=out[2]*a[2]=12
i=4 out[4]=out[3]*a[3]=24
pass 2 (right products)
i=4 right=1 out[4]=24*1=24 then right=5
i=3 right=5 out[3]=12*5=60 then right=10
i=2 right=10 out[2]=3*10=30 then right=40
i=1 right=40 out[1]=3*40=120 then right=40
i=0 right=40 out[0]=1*40=40 then right=120
```

</details>

<Quiz id="q1" />

### Cost and edge cases {#lc238-cost}

Each loop runs $n$ times and does one multiplication per step, so the time is $\Theta(n)$. The only memory besides the output array is the variables `i` and `right`, so the extra space is $\Theta(1)$. Counting the output array as extra space, as some interviewers do, would make it $\Theta(n)$, so state which convention you use.

The edge cases are these.

- One element, for example `{9}`: both sides of the only index are empty, and the answer is `{1}`.
- Two elements, for example `{-2, 3}`: each answer is the other element, `{3, -2}`.
- Negative numbers need no special treatment, because the signs multiply along with the values.
- One zero, as in `{5, 0, 2, 3}`: only the zero's own position gets a nonzero product. The left and right products of that position do not contain the zero.
- Two or more zeros, as in `{0, 5, 0}`: every product contains at least one zero, so the whole answer is zeros. The code handles this without a special case.
- All elements equal, for example five twos: every answer is `2 * 2 * 2 * 2 = 16`.
- Overflow: the products grow fast. Ten numbers equal to `10` already multiply to `10000000000`, which is above the largest `int`. Problems of this kind promise that the answers fit; in real code use a wider type.

> [!NOTE] Interview corner
> **What to say aloud.** "Division is not allowed and a zero would break it anyway, so I split each answer into the product of everything to the left and the product of everything to the right. I write the left products into the output array in one pass, then sweep from the right with one running variable and multiply it in. That is two passes, linear time and constant extra space."
>
> **Usual follow-ups.** What if division were allowed? Then the total product divided by `a[i]` works when there is no zero; with one zero only that position is nonzero, and with two zeros everything is zero, so the zeros must be counted. Why not keep a separate suffix array? It works and is easier to read, at the cost of $n$ extra integers. Can the answers overflow? Say what you would do: a wider type or arithmetic modulo a number.
>
> **Classic mistakes.** Multiplying `right` by `a[i]` before using it. Starting the prefix at `0` instead of `1`. Dividing the total product by `a[i]` and forgetting the zeros. Forgetting that an empty array has nothing to fill.

<Quiz id="q2" />

## Products of the last k numbers {#lc1352}

Practise it on LeetCode: 1352. Product of the Last K Numbers.

Numbers arrive one at a time, and two operations are available. The operation `add(v)` appends the number `v`. The operation `get(k)` returns the product of the last `k` numbers added, where `k` never exceeds the count of numbers so far. Both operations should take constant time, and division is allowed this time.

Our stream is `2`, `5`, `0`, `3`, `4`, `6`. Then `get(2)` is `4 * 6 = 24`, `get(3)` is `3 * 4 * 6 = 72`, and `get(4)` is `0`, because the last four numbers are `0`, `3`, `4` and `6`. After one more `add(2)`, `get(4)` is `3 * 4 * 6 * 2 = 144` and `get(5)` is `0` again.

### Brute force {#lc1352-brute}

Keep every number in an array. For `get(k)` multiply the last `k` of them again. An answer costs `k` multiplications, up to $n$ when `k` is as large as the stream. With forty thousand operations, a typical limit, a run of large questions performs about a billion multiplications. The program keeps the numbers in a small array of capacity `64` and prints the same five answers as the fast version.

<details><summary>Brute force program</summary>

```c title="last_k_brute.c"
#include <stdio.h>

#define MAXN 64

/* Keep every number; for a question multiply the last k
   of them again: k multiplications per question. */
struct last_k_b {
    int a[MAXN];
    int count;
};

void lkb_init(struct last_k_b *s)
{
    s->count = 0;
}

void lkb_add(struct last_k_b *s, int v)
{
    s->a[s->count++] = v;
}

int lkb_get(const struct last_k_b *s, int k)
{
    int p = 1, i;
    for (i = s->count - k; i < s->count; i++)
        p *= s->a[i];
    return p;
}

int main(void)
{
    struct last_k_b s;
    int adds[6] = {2, 5, 0, 3, 4, 6};
    int i;

    lkb_init(&s);
    for (i = 0; i < 6; i++)
        lkb_add(&s, adds[i]);
    printf("last 2: %d\n", lkb_get(&s, 2));
    printf("last 3: %d\n", lkb_get(&s, 3));
    printf("last 4: %d\n", lkb_get(&s, 4));
    lkb_add(&s, 2);
    printf("last 4: %d\n", lkb_get(&s, 4));
    printf("last 5: %d\n", lkb_get(&s, 5));
    return 0;
}
```

```text output-of="last_k_brute.c"
last 2: 24
last 3: 72
last 4: 0
last 4: 144
last 5: 0
```

</details>

### The key observation {#lc1352-idea}

Use prefix products. Let `P[i]` be the product of the first `i` numbers, with `P[0] = 1`. If `n` numbers have arrived, the product of the last `k` is `P[n] / P[n-k]`, since the division removes the first $n - k$ factors. This is one division per question.

The only danger is a zero. After a zero every prefix product is `0`, and the quotient would divide by `0`. But a zero also makes the product of every window that contains it equal to `0`. So when a zero arrives, the list of prefix products can be thrown away and started again from `P[0] = 1`, and `n` counts only the numbers since the last zero. A question with `k > n` reaches back to that zero, so its answer is `0`. A question with `k <= n` lies completely after the last zero and is answered by the quotient.

<Quiz id="q3" />

### The solution in C {#lc1352-code}

The structure holds the array `P` and the count `n` since the last zero. The function `lk_init` sets `P[0] = 1` and `n = 0`. The function `lk_add` has two cases. For a zero it sets `n = 0` and returns, which discards every earlier product without touching the array. For any other value `v` it writes `P[n+1] = P[n] * v` and increases `n`.

The function `lk_get` is the part that answers questions, and it is short.

```c id="lc1352-core"
/* Product of the last k numbers added. */
int lk_get(const struct last_k *s, int k)
{
    if (k > s->n)       /* a 0 is among the last k */
        return 0;
    return s->P[s->n] / s->P[s->n - k];
}
```

<details><summary>Full program</summary>

```c title="last_k.c"
#include <stdio.h>

#define MAXN 64

/* Numbers arrive one at a time. P[i] is the product
   of the first i numbers after the most recent 0.
   P[0] = 1, the empty product. */
struct last_k {
    int P[MAXN + 1];
    int n;          /* count since the last 0 */
};

void lk_init(struct last_k *s)
{
    s->P[0] = 1;
    s->n = 0;
}

void lk_add(struct last_k *s, int v)
{
    if (v == 0) {
        s->n = 0;       /* a 0 wipes every product */
        return;
    }
    s->P[s->n + 1] = s->P[s->n] * v;
    s->n++;
}

/* Product of the last k numbers added. */
int lk_get(const struct last_k *s, int k)
{
    if (k > s->n)       /* a 0 is among the last k */
        return 0;
    return s->P[s->n] / s->P[s->n - k];
}

int main(void)
{
    struct last_k s;
    int adds[6] = {2, 5, 0, 3, 4, 6};
    int i;

    lk_init(&s);
    for (i = 0; i < 6; i++)
        lk_add(&s, adds[i]);
    printf("last 2: %d\n", lk_get(&s, 2));
    printf("last 3: %d\n", lk_get(&s, 3));
    printf("last 4: %d\n", lk_get(&s, 4));
    lk_add(&s, 2);
    printf("last 4: %d\n", lk_get(&s, 4));
    printf("last 5: %d\n", lk_get(&s, 5));
    return 0;
}
```

</details>

```text id="lc1352-out" output-of="last_k.c"
last 2: 24
last 3: 72
last 4: 0
last 4: 144
last 5: 0
```

<SeeLink src="verify/see/last_k.c" output="lc1352-out" label="Step through this in See" />

### Trace on our example {#lc1352-trace}

Take the stream `2`, `5`, `0`, `3`, `4`, `6`. The first two adds give `P = [1 2 10]`. The third number is the zero, so `n` drops to `0` and `P` is effectively `[1]`. The next three adds give `[1 3]`, `[1 3 12]` and `[1 3 12 72]`, with `n = 3`.

Now the questions. For `get(2)` the code computes `P[3] / P[1]`, which is `72 / 3 = 24`. For `get(3)` it computes `P[3] / P[0]`, which is `72 / 1 = 72`. For `get(4)` the value `k = 4` exceeds `n = 3`, so the window includes the zero and the answer is `0`. After `add(2)` the array becomes `[1 3 12 72 144]` with `n = 4`. Then `get(4)` is `P[4] / P[0]`, which is `144`, and `get(5)` has `k = 5` above `n = 4`, so it is `0` again.

<details><summary>Trace of the run</summary>

```text id="lc1352-trace" output-of="last_k_trace.c"
add 2: P[1]=P[0]*2=2. n=1 P=[1 2]
add 5: P[2]=P[1]*5=10. n=2 P=[1 2 10]
add 0: a 0, reset. n=0 P=[1]
add 3: P[1]=P[0]*3=3. n=1 P=[1 3]
add 4: P[2]=P[1]*4=12. n=2 P=[1 3 12]
add 6: P[3]=P[2]*6=72. n=3 P=[1 3 12 72]
get 2: P[3]/P[1] = 72/3 = 24
get 3: P[3]/P[0] = 72/1 = 72
get 4: k=4 > n=3, a 0 is inside: 0
add 2: P[4]=P[3]*2=144. n=4 P=[1 3 12 72 144]
get 4: P[4]/P[0] = 144/1 = 144
get 5: k=5 > n=4, a 0 is inside: 0
```

</details>

<Quiz id="q4" />

### Cost and edge cases {#lc1352-cost}

`lk_add` does one comparison, at most one multiplication and one write, and `lk_get` does one comparison and one division. Both take $\Theta(1)$ time. For forty thousand operations that is on the order of eighty thousand steps instead of up to a billion. The memory is the prefix products since the last zero, which is $\Theta(n)$ in the worst case. The brute force also stores $n$ numbers, but it pays $\Theta(k)$ for every question.

The edge cases are these.

- One number, for example a stream `{5}` and `get(1)`: the answer is `P[1] / P[0]`, which is `5`.
- A stream whose only number is `0`: `n` is `0` and `k = 1` exceeds it, so the answer is `0`.
- A zero inside the window, as in `{2, 0, 3}` with `get(2)`, gives `0`. With `get(1)` the window is just the `3`, and the answer is `3`.
- Two zeros in a row, as in `{7, 0, 0, 5}` with `get(1)`: the second reset changes nothing, and the answer is `5`.
- Negative numbers: the signs multiply, so `{-2, 3}` with `get(2)` gives `-6`.
- Overflow: `P[n]` is the product of everything since the last zero, and it grows quickly. The problem promises that every answer fits, but the prefix products may not. With values up to `100`, a dozen numbers pass the largest `int`. Say so aloud; a real system would use a wide type or work modulo a prime.
- Capacity: the demo array holds `64` entries. A real system grows it, and the reset on a zero also lets everything before the zero be dropped.

> [!NOTE] Interview corner
> **What to say aloud.** "I keep prefix products with `P[0] = 1`, so the last `k` is `P[n] / P[n-k]`, one division. A zero would make the division undefined, but it also makes every window containing it `0`. So I reset on a zero and answer `0` when `k` reaches back past it. Both operations are constant time and the memory is the numbers since the last zero."
>
> **Usual follow-ups.** What if division were not allowed? A segment tree over the numbers gives a logarithmic answer per question. For one fixed `k`, keep the product of the nonzero numbers in the window together with a count of the zeros in it. What about the sum of the last `k`? Prefix sums answer it as `P[n] - P[n-k]`, with no zero problem. What if answers are asked modulo a prime? Division becomes multiplication by the modular inverse. What if memory must stay bounded? Only the last `k` prefixes matter, which a circular array can hold.
>
> **Classic mistakes.** Not resetting on a zero, so that `P[n]` becomes `0` and the quotient divides by `0`. Starting with `P[0] = 0` instead of the empty product `1`. Testing `k > n + 1`, which reads before the start of the array. Multiplying the last `k` numbers again for every question.

## Prefix products with and without division {#closing}

Both problems use the same raw material, products built up one factor at a time, and they differ in what the situation allows. Without division, the answer for one position is assembled from a prefix product and a suffix product, and the output array doubles as storage for the prefixes. With division, a window product is a quotient of two prefix products, and the only repair needed is to restart the prefixes at every zero.

A short exercise to finish. In the stream above, after `add(2)`, what does `get(3)` return? The last three numbers are `4`, `6` and `2`, so the answer is `48`, and the code finds it as `P[4] / P[1]`, which is `144 / 3`.

<Quiz id="q5" />
