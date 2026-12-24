---
title: "Dynamic Arrays and Amortized Analysis"
slug: "dynamic-arrays-and-amortized-analysis"
date: "2026-12-14"
updated: "2026-12-14"
description: "A dynamic array grows by moving its elements into a bigger block, so a single push can be slow while a long run of pushes stays cheap. This chapter builds one in C, proves its push cost with the aggregate, accounting and potential methods, and applies the same reasoning to growth factors, shrinking and loops."
tags: [data-structures, algorithms, dynamic-array, amortized-analysis, c, interview-preparation]
series: "Data Structures and Algorithms"
series_order: 5
teaches: [dynamic-array, growth-by-doubling, amortized-analysis, aggregate-method, accounting-method, potential-method, growth-factor-choice, shrink-at-quarter, amortized-loop-counting]
mentions: [array-adt, random-access-cost, insert-delete-shifting, growable-array, realloc, amortized-doubling, shrink-policy-hysteresis, big-o, big-theta, best-worst-average-case, loop-counting, stack-adt, array-stack, queue-adt, rehashing-and-resizing, randomized-quicksort, two-pointers, next-greater-element-monotonic-stack, strux-workbench]
prerequisites: [performance-of-algorithms, dsa-arrays, dynamic-memory-in-c]
merged_from: []
---

An array in C gets its length when it is created. [Arrays as a data structure](/dsa-arrays#random-access) showed what that buys: the address of element $i$ is one multiplication and one addition away, so access by index takes constant time. A program that reads values until the input ends does not know the length in advance, though, and needs an array that can grow.

A dynamic array keeps its elements in one block on the heap. When the block is full, it allocates a bigger block, copies every element across and frees the old one. C++'s `std::vector`, Java's `ArrayList` and Python's `list` all work this way. A single push can therefore copy a million elements, and yet push is described as a constant-time operation. This chapter explains why both statements are true. It builds the structure in C, defines amortized cost, proves the bound three ways, and then uses the same reasoning to choose a growth factor, to shrink safely and to count loops whose inner loop seems to multiply the work.

**Prerequisites:** [Measuring algorithms](/performance-of-algorithms) for $O$ and $\Theta$, [arrays as a data structure](/dsa-arrays), and [dynamic memory](/dynamic-memory-in-c) for `malloc`, `realloc` and `free`. The C chapter already built [a growable array](/dynamic-memory-in-c#growable-array) as a programming project; here the C is taken as known and the subject is its cost.

## Size, capacity and one block on the heap {#size-and-capacity}

A dynamic array is a small structure with three fields:

- `data` points to a block of `cap` slots on the heap;
- `cap`, the capacity, is the number of slots in the block;
- `size` is the number of slots in use, always between 0 and `cap`.

The elements are `data[0]` to `data[size - 1]`. The slots from `size` to `cap - 1` are allocated but hold nothing the program cares about. Reading or writing element $i$ checks $i < \text{size}$ and then touches `data[i]`, exactly as in a plain array, so access by index stays constant time.

The new operation is `push_back`, which appends a value at the end. If the block has a free slot, it stores the value in `data[size]` and increments `size`: one write. If `size == cap`, there is no free slot, and memory just past the block may belong to something else, so the block cannot simply be extended. The array then grows:

1. allocate a new block of `2 * cap` slots;
2. copy the `size` elements into it;
3. free the old block and point `data` at the new one;
4. store the new value as before.

Figure 1 shows a push of 4 into a full block of 4. The four elements already stored are copied, and the push itself is the fifth write.

![Top: a full block of 4 slots holding 5, 8, 2 and 9, greyed out because it is freed after the copy. Arrows copy each of the 4 elements down into a new block of 8 slots. The new block holds 5, 8, 2, 9 and the pushed value 4 in slot 4, with 3 slots still free: size 5, capacity 8.](figures/grow-copy.svg)

*Figure 1. A push into a full block: allocate twice the space, copy, free the old block, store.*

Here is the structure and `push_back` in C. It counts the copied elements in `copies` so that the program can report the cost of every push. The growth uses `malloc`, a copy loop and `free` so that each step is visible; `realloc` performs the same three steps in one call and sometimes manages to extend the block in place, so counting every element as copied gives the worst case.

```c id="push-back"
struct vec {
    int *data; // the block of slots on the heap
    int size;  // how many slots are in use
    int cap;   // how many slots the block has
};

static long copies; // elements copied by all growths so far

// add x at the end, doubling the capacity first if the block is full
bool push_back(struct vec *v, int x) {
    if (v->size == v->cap) {
        int newcap = 2 * v->cap;
        int *bigger = malloc(newcap * sizeof *bigger);
        if (bigger == NULL)
            return false; // v is unchanged
        for (int i = 0; i < v->size; i++)
            bigger[i] = v->data[i];
        copies += v->size;
        free(v->data);
        v->data = bigger;
        v->cap = newcap;
    }
    v->data[v->size] = x;
    v->size++;
    return true;
}
```

<details><summary>Full program</summary>

```c title="vec.c"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

struct vec {
    int *data; // the block of slots on the heap
    int size;  // how many slots are in use
    int cap;   // how many slots the block has
};

static long copies; // elements copied by all growths so far

// add x at the end, doubling the capacity first if the block is full
bool push_back(struct vec *v, int x) {
    if (v->size == v->cap) {
        int newcap = 2 * v->cap;
        int *bigger = malloc(newcap * sizeof *bigger);
        if (bigger == NULL)
            return false; // v is unchanged
        for (int i = 0; i < v->size; i++)
            bigger[i] = v->data[i];
        copies += v->size;
        free(v->data);
        v->data = bigger;
        v->cap = newcap;
    }
    v->data[v->size] = x;
    v->size++;
    return true;
}

int main(void) {
    int values[] = {5, 8, 2, 9, 4, 7, 1, 6, 3};
    struct vec v = {malloc(sizeof(int)), 0, 1};
    if (v.data == NULL)
        return 1;
    for (int k = 0; k < 9; k++) {
        long before = copies;
        if (!push_back(&v, values[k])) {
            free(v.data);
            return 1;
        }
        printf("push %d: size %d, cap %2d, cost %ld\n",
               values[k], v.size, v.cap, 1 + copies - before);
    }
    printf("size %d, capacity %d: %ld copies, %ld writes\n",
           v.size, v.cap, copies, copies + v.size);
    free(v.data);
    return 0;
}
```

</details>

The program starts with a block of one slot and pushes nine values. The cost of a push counts element writes: one for storing the new value, plus one for every element copied.

```text output-of="vec.c"
push 5: size 1, cap  1, cost 1
push 8: size 2, cap  2, cost 2
push 2: size 3, cap  4, cost 3
push 9: size 4, cap  4, cost 1
push 4: size 5, cap  8, cost 5
push 7: size 6, cap  8, cost 1
push 1: size 7, cap  8, cost 1
push 6: size 8, cap  8, cost 1
push 3: size 9, cap 16, cost 9
size 9, capacity 16: 15 copies, 24 writes
```

Four of the nine pushes find the block full, and they copy 1, 2, 4 and 8 elements. The other five cost one write each. Each growth leaves the block half full, so the next growth is twice as far away as the last one.

<StruxReplay input="verify/strux/dyn-push-9.json" label="Watch these nine pushes in Strux" />

A push into a block with room never copies, however full the block is. With capacity 4, the first four pushes cost one write each, and only the fifth pays for copying all 4 elements, as <StruxReplay input="verify/strux/dyn-push-past.json" label="the one-past-full case in Strux" /> shows step by step.

> [!WARNING] Pointers into the block
> After a growth the elements live at new addresses and the old block is freed. A pointer such as `&v.data[3]`, taken before a push, may then point into freed memory. Code that keeps a position in a dynamic array while pushing should keep the index. C++ calls this iterator invalidation, and the same rule holds for every dynamic array.

## One push against a run of pushes {#one-versus-many}

How long does `push_back` take? With $n$ elements stored and the block full, one push copies $n$ elements, so its worst-case cost is $\Theta(n)$. Multiplying gives a bound for $n$ pushes of $n \cdot O(n) = O(n^2)$. The bound is correct but far too pessimistic, because the expensive pushes are rare: after a growth to capacity $2m$, the next $m - 1$ pushes are cheap.

A better question is what a whole sequence of operations costs. The output above answers it for nine pushes: 24 writes, about 2.67 per push. Amortized analysis turns this observation into a guarantee.

> [!DEFINITION] Amortized cost
> Assign each operation an amortized cost $\hat{c}$. The assignment is valid if, for every sequence of operations that starts from the initial state, the total actual cost is at most the total amortized cost:
>
> $$
> \sum_{i=1}^{m} c_i \;\le\; \sum_{i=1}^{m} \hat{c}_i .
> $$
>
> When every operation has the same amortized cost $\hat{c}$, any $m$ operations cost at most $m\hat{c}$ in total.

Two points in the definition matter. The bound must hold for every sequence, including the worst one, so no probabilities are involved. And it bounds sums only: a single operation may cost far more than its amortized cost, as long as cheaper operations elsewhere make up for it.

There are three standard ways to find and prove an amortized cost. The aggregate method adds up the total directly, the accounting method prepays expensive operations with credits, and the potential method stores the prepayment in a function of the state. Each of the next three sections applies one of them to `push_back`.

## The aggregate method {#aggregate}

The aggregate method bounds the total cost $T(n)$ of $n$ operations and divides by $n$.

Start with capacity 1 and push $n$ times, $n \ge 2$. A push grows the block when it finds $\text{size} = \text{cap}$, and the capacity is always a power of two, so the growths happen when the size before the push is $1, 2, 4, \dots, 2^k$, where $2^k$ is the largest power of two with $2^k \le n - 1$. The growth at size $2^j$ copies $2^j$ elements. The total number of copies $C(n)$ is a geometric series:

$$
\begin{aligned}
C(n) &= 1 + 2 + 4 + \dots + 2^k\\
&= 2^{k+1} - 1\\
&\le 2(n - 1) - 1 = 2n - 3 .
\end{aligned}
$$

Adding the $n$ stores gives the total number of writes:

$$
T(n) = n + C(n) \le 3n - 3 < 3n .
$$

So $n$ pushes cost fewer than $3n$ writes, and the amortized cost of a push is less than 3, which is $O(1)$.

The nine pushes above fit the formula: $2^3 = 8 \le 8$, so $k = 3$, $C(9) = 15$ and $T(9) = 24 = 3 \cdot 9 - 3$. The bound is reached exactly when $n - 1$ is a power of two, because then the last push has just paid for the biggest growth. Figure 2 shows the next such case, 17 pushes.

![Bar chart of the cost of each of pushes 1 to 17 into an array that starts with capacity 1 and doubles. Most bars have height 1, one write. Pushes 2, 3, 5, 9 and 17 find the block full and cost 2, 3, 5, 9 and 17. A dashed line at height 3 marks 3 writes per push. In total the 17 pushes make 48 writes, 31 of them copies.](figures/push-costs.svg)

*Figure 2. Every expensive push is twice as far from the previous one and twice as expensive, so the average stays below 3.*

Three more facts come out of the same count.

- **Allocations.** The array allocates a block only $k + 1$ times, about $\log_2 n$, so the cost of `malloc` and `free` themselves, a constant or close to it per call, does not change the bound.
- **Space.** After $n \ge 2$ pushes the capacity is $2^{k+1} \le 2(n - 1)$, so at most half of the block is unused and the space is $\Theta(n)$.
- **Other starting capacities.** Starting with capacity $c_0$, the growths copy $c_0, 2c_0, 4c_0, \dots$ elements, and the same series bounds their sum by $2n$.

**Problem.** An empty dynamic array with capacity 1 receives 1000 pushes with doubling. How many elements are copied, what is the final capacity, and how many writes are made in total?

> [!SOLUTION] Show solution
>
> 1. Find the last growth. The growths happen at sizes $2^j \le n - 1 = 999$. Since $2^9 = 512 \le 999 < 1024 = 2^{10}$, the last one is at size 512, so $k = 9$.
>
> 2. Add the copies:
>
>    $$
>    C(1000) = 2^{10} - 1 = 1023 .
>    $$
>
> 3. The last growth doubled the capacity from 512 to 1024, and the final size 1000 fits in 1024 slots, so the final capacity is 1024.
>
> 4. The total is $T(1000) = 1000 + 1023 = 2023$ writes, about 2.02 per push, below the bound $3 \cdot 1000 - 3 = 2997$ because 1000 is far from the worst case $2^{10} + 1$.

<Quiz id="q1" />

> [!STRUX] Practice in Strux
> - [Push back (doubling)](strux:topic/dyn-push) has a "From capacity 3" preset; predict which pushes copy and how many elements each copies before you press play.
> - [The dynamic array step of the arrays course](strux:course/arrays/6) shows push_back next to the fixed-size array operations, with the bar of costs filling in as the pushes run.

## The accounting method {#accounting}

The accounting method charges each operation a fixed fee, possibly more than it costs. The surplus is saved as credit, one credit paying for one element write, and an expensive operation later spends the saved credit. If the bank of credits never goes negative, the total actual cost never exceeds the total of the fees, so the fee is a valid amortized cost.

For `push_back`, charge every push 3 credits. Each credit has a job:

- 1 credit pays for storing the new element;
- 1 credit is saved to copy this element at the next growth;
- 1 credit is saved to copy one of the older elements, which were copied at the last growth and spent their own credits there.

Figure 3 shows the moment before the ninth push. The block of 8 is full. The 4 elements on the left were copied when the block grew from 4 to 8, and those copies used up their credits. The 4 elements on the right arrived since then, and each saved 2 credits. The 8 credits pay exactly for copying the 8 elements.

![A full block of 8 slots holding 5, 8, 2, 9, 4, 7, 1, 6, just before push 9. A dashed line splits it in the middle. The left 4 elements were copied at the last growth and carry no credits. Each of the right 4 elements, pushed since then, carries 2 credits, drawn as coins: 8 credits in all, exactly enough to copy the 8 elements when the next push doubles the block.](figures/credits.svg)

*Figure 3. Before a growth, the elements pushed since the last growth carry enough credit to copy the whole block.*

The table follows the bank through the nine pushes of the program; size and cap are the values before the push, and bank is the balance after it. Each push adds 3 credits and pays its actual cost.

| push | size, cap | cost | bank |
|---|---|---|---|
| 1 | 0, 1 | 1 | 2 |
| 2 | 1, 1 | 2 | 3 |
| 3 | 2, 2 | 3 | 3 |
| 4 | 3, 4 | 1 | 5 |
| 5 | 4, 4 | 5 | 3 |
| 6 | 5, 8 | 1 | 5 |
| 7 | 6, 8 | 1 | 7 |
| 8 | 7, 8 | 1 | 9 |
| 9 | 8, 8 | 9 | 3 |

The bank holds 9 credits before push 9, one more than Figure 3 draws. That extra credit is left from push 2, which copied only 1 element while push 1 had saved 2.

The general argument follows the same pattern. Just after a growth to capacity $2m$ the bank holds 3 credits, as the table shows for $m = 1, 2, 4, 8$. Each of the next $m - 1$ pushes costs 1 and adds 2, so when the block is full again the bank holds

$$
3 + 2(m - 1) = 2m + 1
$$

credits. The growing push costs $2m + 1$ (it copies $2m$ elements and stores one) and brings 3 new credits, so it leaves 3 in the bank and the pattern repeats. The balance never goes below 2, so the fee of 3 per push is valid, and $n$ pushes cost at most $3n$.

The credits exist only in the analysis. The program stores no counters for them; they are a way of showing that the cheap pushes generate enough surplus to pay for the expensive ones.

## The potential method {#potential}

The potential method replaces the credits on individual elements with one number computed from the state of the structure, the potential $\Phi$. With $D_i$ the state after operation $i$, the amortized cost of operation $i$ is its actual cost plus the change in potential:

$$
\hat{c}_i = c_i + \Phi(D_i) - \Phi(D_{i-1}) .
$$

Adding these up, every intermediate potential appears once with each sign and cancels:

$$
\sum_{i=1}^{m} \hat{c}_i = \sum_{i=1}^{m} c_i + \Phi(D_m) - \Phi(D_0) .
$$

So if the potential never drops below its starting value, $\Phi(D_m) \ge \Phi(D_0)$ for every $m$, the total actual cost is at most the total amortized cost. An operation that raises $\Phi$ pays more than it costs, which is saving; one that lowers $\Phi$ spends the savings.

For the dynamic array, take

$$
\Phi = 2 \cdot \text{size} - \text{cap} .
$$

$\Phi$ measures how close the array is to its next growth. Just after a growth the block is a little over half full and $\Phi = 2$. When the block is full, $\Phi = \text{cap}$, exactly the number of copies the next push will make. There are two cases for a push.

**The block has room.** The push costs 1, size grows by 1 and cap stays, so $\Phi$ rises by 2:

$$
\hat{c} = 1 + 2 = 3 .
$$

**The block is full,** with $\text{size} = \text{cap} = m$. The push copies $m$ elements and stores one, so $c = m + 1$. Before it, $\Phi = 2m - m = m$; after it, size is $m + 1$ and cap is $2m$, so $\Phi = 2(m + 1) - 2m = 2$:

$$
\begin{aligned}
\hat{c} &= (m + 1) + 2 - m\\
&= 3 .
\end{aligned}
$$

Every push has amortized cost exactly 3. The empty array with capacity 1 starts at $\Phi(D_0) = -1$, and after the first push the block is always at least half full, so $\Phi \ge 0 > \Phi(D_0)$. The condition holds, and $n$ pushes cost at most $3n$, the bound the aggregate method found.

The two methods are close relatives. In the table above, the bank after each push equals $\Phi - \Phi(D_0) = 2 \cdot \text{size} - \text{cap} + 1$: after push 5, size 5 and cap 8 give $\Phi = 2$ and a bank of 3. The potential is the bank balance written as a formula of the state.

The aggregate method is the quickest when there is a single kind of operation. The accounting and potential methods are needed when several operations have different amortized costs, because they analyse each operation on its own. A pop that shrinks the array is the next example.

<Quiz id="q2" />

## Choosing the growth factor {#growth-factor}

Doubling is one choice among many. Suppose a full block of capacity $c$ is replaced by one of capacity $g \cdot c$, for a constant growth factor $g > 1$. The last growth before push $n$ copies fewer than $n$ elements, the one before it fewer than $n/g$, the one before that fewer than $n/g^2$, and so on. The copies add up to less than a geometric series:

$$
\begin{aligned}
C(n) &< n\left(1 + \tfrac{1}{g} + \tfrac{1}{g^2} + \cdots\right)\\
&= n \cdot \frac{g}{g - 1} .
\end{aligned}
$$

The amortized cost of a push is therefore at most $1 + g/(g - 1)$ writes: 3 for $g = 2$ and 4 for $g = 1.5$. In return, a smaller factor wastes less space. Just after a growth the block is $1/g$ full, so up to $1 - 1/g$ of it is unused: half the block for doubling, a third for $g = 1.5$. Every constant factor above 1 gives amortized $O(1)$ pushes; the factor only trades a constant amount of time against a constant fraction of memory. A hash table that doubles its array when it fills is analysed the same way in [rehashing](/hashing#rehashing).

The capacity has to be a whole number, and that creates a classic bug. Growing by half with `cap + cap / 2` turns capacity 1 into capacity 1 again, so the array never grows and the next store writes past the end of the block. Java's `ArrayList` avoids this by growing by at least one slot, and the program below does the same.

Growing by a constant number of slots, say $k$ at a time, is a different matter. The growths then come every $k$ pushes, at sizes about $k, 2k, 3k, \dots$, and the $j$-th copies about $jk$ elements. With $n/k$ growths the copies add up to about

$$
\begin{aligned}
k\left(1 + 2 + \dots + \tfrac{n}{k}\right) &\approx k \cdot \frac{(n/k)^2}{2}\\
&= \frac{n^2}{2k} ,
\end{aligned}
$$

which is $\Theta(n^2)$ in total and $\Theta(n)$ amortized per push. A larger $k$ divides the cost by a constant and leaves the growth rate untouched. The program counts the copies for the three rules, starting from capacity 1. The rule "x1.5" adds half the capacity, rounded down, or one slot when that half is 0; "+10" adds 10 slots.

```c title="growth.c"
#include <stdio.h>

// elements copied by n pushes into an array of capacity 1, where a full
// block grows by rule 0 (double), 1 (about x1.5) or 2 (add 10 slots)
static long long copies(long long n, int rule) {
    long long cap = 1, total = 0;
    for (long long size = 0; size < n; size++)
        if (size == cap) {
            total += size;
            if (rule == 0) cap = 2 * cap;
            else if (rule == 1) cap += cap >= 2 ? cap / 2 : 1;
            else cap += 10;
        }
    return total;
}

int main(void) {
    const char *name[] = {"x2", "x1.5", "+10"};
    long long ns[] = {1000, 1000000};
    for (int r = 0; r < 3; r++)
        for (int k = 0; k < 2; k++) {
            long long c = copies(ns[k], r);
            printf("%-4s n = %7lld: %11lld copies, %8.2f per push\n",
                   name[r], ns[k], c, (double)c / ns[k]);
        }
    return 0;
}
```

```text output-of="growth.c"
x2   n =    1000:        1023 copies,     1.02 per push
x2   n = 1000000:     1048575 copies,     1.05 per push
x1.5 n =    1000:        2137 copies,     2.14 per push
x1.5 n = 1000000:     2099753 copies,     2.10 per push
+10  n =    1000:       49600 copies,    49.60 per push
+10  n = 1000000: 49999600000 copies, 49999.60 per push
```

For both multiplicative rules the copies per push stay near a constant as $n$ grows a thousandfold, below 2 for doubling and below 3 for the factor 1.5. For the additive rule the copies per push grow in proportion to $n$: a million pushes make almost 50 billion copies, about 47,700 times as many as doubling.

> [!DEEPER] Going deeper: what real libraries do, and why some avoid doubling
> - Java's `ArrayList` grows to the old capacity plus half of it, a factor of about 1.5, and its documentation states that adding $n$ elements takes $O(n)$ time. It never shrinks on its own; `trimToSize` releases the unused slots on request. CPython's `list` over-allocates by about one eighth of the new size, and GCC's `std::vector` doubles. Each choice trades memory against the number of copies, and every one of them gives amortized constant-time appends. More on the Java side is in [collections in Java](/collections-in-java).
> - A factor below the golden ratio $\varphi = (1 + \sqrt{5})/2 \approx 1.618$ lets the allocator reuse old blocks. With growth factor $g$, the blocks freed so far have total size $1 + g + \dots + g^{k-1} = (g^k - 1)/(g - 1)$ while the next block needs $g^{k+1}$ (the current block is still in use during the copy). The freed blocks can eventually hold the new one only if $g^2 < g + 1$, which means $g < \varphi$. With doubling, every new block is larger than all freed blocks together, so a simple allocator can never reuse them. The argument assumes the freed blocks sit next to each other and merge, which real allocators do not promise.
> - Growing by a factor also bounds the waste of `realloc` in place: when the allocator can extend the block, no element is copied, and the counts above are upper bounds.

<Quiz id="q3" />

<Quiz id="q4" />

## Shrinking at a quarter {#shrinking}

`pop_back` removes the last element by decrementing `size`. Nothing has to move, so a pop costs one unit. Without shrinking, though, an array that once held a million elements keeps a block of a million slots after all but ten are popped. A dynamic array that should use space proportional to its size must also shrink.

The obvious rule mirrors growth: halve the block when the array becomes half full. It fails at the boundary. Take a full array with size 8 and capacity 8. A push grows the block to 16 and copies 8 elements. A pop brings the size back to 8, which is half of 16, so the block shrinks to 8 and copies 8 elements again. The next push grows it again. Alternating push and pop at this point copies 8 elements on every operation, as the top row of Figure 4 shows, and at size $n$ each operation costs $\Theta(n)$. This back-and-forth is called thrashing.

![Two rows of states, each a box with a size and a capacity, joined by arrows for push, pop, push. Top row, halving when size is at most half the capacity: size 8 cap 8, push to size 9 cap 16 (copy 8), pop back to size 8 cap 8 (copy 8), push to size 9 cap 16 (copy 8). Every operation copies 8 elements. Bottom row, halving at a quarter: size 8 cap 8, push to size 9 cap 16 (copy 8), pop to size 8 cap 16 (1 write), push to size 9 cap 16 (1 write).](figures/thrash.svg)

*Figure 4. Halving at a half resizes on every operation at the boundary; halving at a quarter leaves room on both sides.*

The fix is to grow at full but shrink only at a quarter: halve the block when a pop leaves `size` at most `cap / 4`. After any resize, growing or shrinking, the block is about half full. Before the next resize the size must either climb from cap/2 to cap, which takes cap/2 pushes, or fall to cap/4, which takes cap/4 pops. Either way at least cap/4 cheap operations come before a resize that copies at most cap elements, so each operation pays for at most about 4 copies. The gap between the two thresholds is what stops the thrashing.

Here is `pop_back` with the threshold as a variable, so that one program can compare both rules. It uses `realloc` to shrink, keeps the bigger block if `realloc` fails, and counts the elements a shrink may move.

```c id="pop-back"
static int shrink_at = 4; // halve when size <= cap / shrink_at

// remove the last element into *out; halve the block when it is too empty
bool pop_back(struct vec *v, int *out) {
    if (v->size == 0)
        return false;
    *out = v->data[v->size - 1];
    v->size--;
    if (v->size > 0 && v->size <= v->cap / shrink_at) {
        int half = v->cap / 2;
        int *smaller = realloc(v->data, half * sizeof *smaller);
        if (smaller != NULL) { // on failure keep the bigger block
            copies += v->size; // realloc may move the block
            v->data = smaller;
            v->cap = half;
        }
    }
    return true;
}
```

<details><summary>Full program</summary>

```c title="shrink.c"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

struct vec {
    int *data; // the block of slots on the heap
    int size;  // how many slots are in use
    int cap;   // how many slots the block has
};

static long copies;       // elements copied by all resizes so far
static int shrink_at = 4; // halve when size <= cap / shrink_at

// add x at the end, doubling the capacity first if the block is full
bool push_back(struct vec *v, int x) {
    if (v->size == v->cap) {
        int newcap = 2 * v->cap;
        int *bigger = malloc(newcap * sizeof *bigger);
        if (bigger == NULL)
            return false; // v is unchanged
        for (int i = 0; i < v->size; i++)
            bigger[i] = v->data[i];
        copies += v->size;
        free(v->data);
        v->data = bigger;
        v->cap = newcap;
    }
    v->data[v->size] = x;
    v->size++;
    return true;
}

// remove the last element into *out; halve the block when it is too empty
bool pop_back(struct vec *v, int *out) {
    if (v->size == 0)
        return false;
    *out = v->data[v->size - 1];
    v->size--;
    if (v->size > 0 && v->size <= v->cap / shrink_at) {
        int half = v->cap / 2;
        int *smaller = realloc(v->data, half * sizeof *smaller);
        if (smaller != NULL) { // on failure keep the bigger block
            copies += v->size; // realloc may move the block
            v->data = smaller;
            v->cap = half;
        }
    }
    return true;
}

static bool fill(struct vec *v, int n) {
    for (int i = 0; i < n; i++)
        if (!push_back(v, i))
            return false;
    return true;
}

int main(void) {
    int values[] = {3, 1, 4, 1, 5, 9, 2, 6}, x;
    struct vec v = {malloc(sizeof(int)), 0, 1};
    if (v.data == NULL)
        return 1;
    for (int k = 0; k < 8; k++)
        if (!push_back(&v, values[k]))
            return 1;
    for (int k = 0; k < 7; k++) {
        pop_back(&v, &x);
        printf("pop %d: size %d, cap %d\n", x, v.size, v.cap);
    }
    free(v.data);

    for (shrink_at = 2; shrink_at <= 4; shrink_at += 2) {
        struct vec w = {malloc(sizeof(int)), 0, 1};
        if (w.data == NULL || !fill(&w, 1024))
            return 1;
        copies = 0;
        for (int op = 0; op < 1000; op++) {
            if (op % 2 == 0)
                push_back(&w, op);
            else
                pop_back(&w, &x);
        }
        printf("halve at 1/%d: %ld copies in 1000 operations\n",
               shrink_at, copies);
        free(w.data);
    }
    return 0;
}
```

</details>

The program first pushes eight values and pops seven of them with the quarter rule. Then it fills an array to exactly 1024 elements, a full block, and runs 1000 operations that alternate push and pop, once with each rule.

```text output-of="shrink.c"
pop 6: size 7, cap 8
pop 2: size 6, cap 8
pop 9: size 5, cap 8
pop 5: size 4, cap 8
pop 1: size 3, cap 8
pop 4: size 2, cap 4
pop 1: size 1, cap 2
halve at 1/2: 1024000 copies in 1000 operations
halve at 1/4: 1024 copies in 1000 operations
```

In the first part the block shrinks twice: at size 2, a quarter of 8, from 8 slots to 4, and at size 1, a quarter of 4, from 4 slots to 2. Each time the block becomes half full. The comparison shows the thrashing directly: halving at a half is charged 1024 copies on every one of the 1000 operations (each push copies 1024 elements into a new block, and each shrink is counted as if `realloc` moved the block), while halving at a quarter copies 1024 elements once, for the first push, and never again.

<StruxReplay input="verify/strux/dyn-pop-7.json" label="Watch these seven pops in Strux" />

Two details of the condition are deliberate. The test `v->size > 0` keeps the block of an emptied array for the next push, which avoids calling `realloc` with size 0, a call whose effect C17 leaves to the implementation and C23 makes undefined (the [shrinking section](/dynamic-memory-in-c#shrinking) of the C chapter shows what goes wrong). And because `cap / 4` rounds down, a block of 2 or 3 slots is never halved, so the capacity never drops to 0 either.

> [!THEOREM] Push and pop together
> A dynamic array that doubles when a push finds it full and halves when a pop leaves it at most a quarter full performs any sequence of $m$ pushes and pops, starting from an empty array, in $O(m)$ total time. While it holds at least one element, its block has fewer than four slots per element.

The space bound follows from the shrink rule: after a pop that leaves $\text{size} \ge 1$ without shrinking, $\text{size} > \text{cap}/4$; a shrink halves cap when $\text{size} \le \text{cap}/4$, which leaves the block half full; and pushes only raise size. The time bound needs a potential that also rewards a nearly empty block, which the box below gives.

> [!DEEPER] Going deeper: the potential for pushes and pops
> Use
>
> $$
> \Phi = \begin{cases} 2\,\text{size} - \text{cap}, & \text{size} \ge \text{cap}/2,\\ \text{cap}/2 - \text{size}, & \text{size} < \text{cap}/2. \end{cases}
> $$
>
> $\Phi$ is 0 when the block is exactly half full and grows towards both thresholds: at a full block it equals cap, the copies a growth needs, and at a quarter-full block it equals cap/4, the copies a shrink needs. The cases for one operation, with actual cost 1 plus the elements copied:
>
> 1. A push in the upper half, without growth: $\Phi$ rises by 2, so $\hat{c} = 3$. A push in the lower half: $\Phi$ falls by 1, so $\hat{c} = 0$.
> 2. A push that grows a full block of $m$: $\hat{c} = 3$, as in the [potential section](#potential).
> 3. A pop that stays in the upper half: $\Phi$ falls by 2, so $\hat{c} = -1$. A pop in the lower half (or crossing into it): $\Phi$ rises by 1, so $\hat{c} = 2$.
> 4. A pop that shrinks: before it the size is $\text{cap}/4 + 1$ and $\Phi = \text{cap}/4 - 1$; after it the size is $\text{cap}/4$ in a block of $\text{cap}/2$, which is half full, so $\Phi = 0$. The cost is $1 + \text{cap}/4$, and $\hat{c} = 1 + \text{cap}/4 - (\text{cap}/4 - 1) = 2$.
>
> Every operation has amortized cost at most 3, and $\Phi \ge 0$ always. Starting from capacity 1, $\Phi(D_0) = 1/2$, so $m$ operations cost at most $3m + 1/2$, and since costs are whole numbers, at most $3m$.

> [!STRUX] Practice in Strux
> - [Pop back (halving)](strux:topic/dyn-pop) has a "Half full: no shrink yet" and a "Pop everything" preset; predict after which pop the block halves, if ever, before you play each one.
> - [Push back against pop back](strux:compare/dyn-push,dyn-pop) runs both topics side by side; keep the default values and compare how a growth allocates a new block while a shrink trims the same block with realloc.
> - [Growing a hash table](strux:topic/chain-rehash) applies the same doubling to a hash table, where every key moves to a new bucket when the table grows.

<Quiz id="q5" />

## Amortized, average and expected cost {#amortized-vs-average}

Amortized cost is often confused with [average-case cost](/performance-of-algorithms#cases), because both are averages of some kind. They answer different questions, and a third notion, expected cost, sits between them.

- **Amortized:** the cost of the operations within one sequence is averaged; the bound holds for every sequence, including the worst.
- **Average case:** the cost is averaged over a probability distribution of inputs; it bounds the mean over random inputs, and a particular input can be much worse.
- **Expected:** the cost is averaged over the algorithm's own random choices; it bounds the mean for every input, and bad runs are unlikely but possible.

The dynamic array's bound is amortized: no input sequence of $n$ pushes costs more than $3n$ writes. Linear search on a key equally likely to be at any position makes $(n + 1)/2$ comparisons on average, an average-case statement that says nothing about a key at the end. [Randomized quicksort](/quick-sort#pivot-choice) sorts every input in expected $\Theta(n \log n)$ time; the randomness lives in the algorithm, so no input is bad, although an unlucky run is. Hashing with a randomly chosen hash function makes the same kind of promise.

An amortized bound has two limits worth knowing.

- **It bounds totals, so a single operation can still be slow.** A dynamic array that holds a million elements occasionally spends a million writes on one push. A program that must answer within a fixed time on every operation, such as a game drawing frames or a controller with a deadline, cares about that pause. The usual remedy is to spread the copy out: allocate the new block, then copy a few old elements on each of the following pushes, so every push is worst-case $O(1)$ at the price of keeping two blocks for a while.
- **It assumes one sequence from the initial state.** The argument lets cheap operations pay for expensive ones that come later in the same sequence. If a program can save a state and return to it, for example by copying a full array and pushing onto each copy, the expensive push is repeated without the cheap ones in between, and the amortized bound no longer applies.

<Quiz id="q6" />

## Amortized counting in loops {#loop-counting}

The aggregate method also settles a classic question about loops, the exam function that [measuring algorithms](/performance-of-algorithms#halving-loops) showed to be linear. In the function below the inner `while` loop can run many times for a single value of `i`, so a quick reading multiplies $n$ outer iterations by up to $n$ inner ones and guesses $O(n^2)$. The program counts the inner steps for two arrays of eight elements.

```c title="sharedj.c"
#include <stdio.h>

// the loop under study, with a counter for the steps of the inner loop
static int func(const int arr[], int n, int steps[]) {
    int i, j = 0;
    for (i = 0; i < n; i++) {
        steps[i] = 0;
        while (j < n && arr[i] < arr[j]) {
            j++;
            steps[i]++;
        }
    }
    return j; // every inner step raised j by one
}

int main(void) {
    int arr[2][8] = {{2, 3, 4, 5, 6, 7, 8, 1}, {8, 7, 6, 5, 4, 3, 2, 1}};
    int steps[8];
    for (int k = 0; k < 2; k++) {
        int total = func(arr[k], 8, steps);
        printf("steps for i = 0..7:");
        for (int i = 0; i < 8; i++)
            printf(" %d", steps[i]);
        printf("   total %d\n", total);
    }
    return 0;
}
```

```text output-of="sharedj.c"
steps for i = 0..7: 0 0 0 0 0 0 0 7   total 7
steps for i = 0..7: 0 1 1 1 1 1 1 1   total 7
```

In the first array one outer iteration does all 7 inner steps; in the second they are spread out, one per iteration. Both totals are 7, and the reason is the variable `j`, which is declared outside the outer loop. It starts at 0, only ever increases and stops at $n$, so the body of the `while` loop runs at most $n$ times over the whole call. The loop condition is tested once per inner step plus once more when each outer iteration leaves the `while`, at most $2n$ times. Together with the $n$ outer iterations the function runs in $\Theta(n)$ time.

The bound is even a little tighter. Whenever `j` reaches the current `i`, the test `arr[i] < arr[j]` compares an element with itself and fails, so `j` never passes `i`. The inner loop therefore runs at most $n - 1$ times in total, the 7 that both arrays reach.

The method is the aggregate method again: instead of bounding each outer iteration, count how often the expensive event can happen in the whole run. The same question, how many times can each element be touched in total, explains the two-pointer and sliding-window loops of [array problem patterns](/array-problem-patterns#variable-window) and the monotonic stack of [stacks](/introduction-to-stacks#monotonic-amortized), where every element is pushed once and popped at most once.

**Problem.** A binary counter starts at 0 and is incremented 8 times. An increment flips the trailing 1 bits to 0 and the next 0 bit to 1, so going from 7 (0111) to 8 (1000) flips 4 bits. How many bit flips do the 8 increments make in total, and what is the amortized number of flips per increment for $n$ increments?

> [!SOLUTION] Show solution
>
> 1. Count per bit instead of per increment. Bit 0 flips on every increment, bit 1 on every second, bit 2 on every fourth, and in general bit $i$ flips $\lfloor n/2^i \rfloor$ times.
>
> 2. For $n = 8$ that gives
>
>    $$
>    8 + 4 + 2 + 1 = 15
>    $$
>
>    flips, although the single increment from 7 to 8 flips 4 bits.
>
> 3. For any $n$ the total is less than a geometric series:
>
>    $$
>    \sum_{i \ge 0} \left\lfloor \frac{n}{2^i} \right\rfloor < n \sum_{i \ge 0} \frac{1}{2^i} = 2n .
>    $$
>
> 4. So the amortized cost is less than 2 flips per increment. In accounting terms, charge 2 credits for each increment: one pays for setting a bit to 1, and the other stays on that bit to pay for resetting it to 0 later. Every 1 bit carries a credit, so the bank never goes negative.

<Quiz id="q7" />

<Quiz id="q8" />

## Interview questions on dynamic arrays {#interview}

These questions come up again and again in interviews. Each has a short answer; the solutions give the reasoning an interviewer wants to hear.

**Problem.** Why is `ArrayList.add` amortized $O(1)$, when one call can copy the whole array?

> [!SOLUTION] Show solution
>
> 1. One `add` that finds the array full copies every element, so the worst case of a single call is $\Theta(n)$.
>
> 2. The capacity grows by a constant factor, about 1.5, so the growths come at geometrically spaced sizes. Over $n$ adds the copies form a geometric series of about $n \cdot g/(g - 1) = 3n$ for $g = 1.5$.
>
> 3. Adding the $n$ stores, $n$ adds cost at most about $4n$, so the amortized cost per add is a constant. The bound holds for every sequence of adds, with no assumption about the input.

**Problem.** What happens if the array grows by 10 slots each time instead of doubling?

> [!SOLUTION] Show solution
>
> 1. Starting from capacity 1, the growths happen at sizes $1, 11, 21, \dots$, one every 10 pushes, and the growth at size $1 + 10j$ copies $1 + 10j$ elements.
>
> 2. For $n = 1000$ pushes there are 100 growths (at sizes up to 991), and the copies add up to
>
>    $$
>    \begin{aligned}
>    \sum_{j=0}^{99} (1 + 10j) &= 100 + 10 \cdot 4950\\
>    &= 49\,600 .
>    \end{aligned}
>    $$
>
> 3. In general the total is about $0.05\,n^2$, which is $\Theta(n^2)$, so the amortized cost of a push is $\Theta(n)$. A larger increment helps by a constant factor only.

**Problem.** Design a stack of integers with amortized $O(1)$ push and pop, using only arrays.

> [!SOLUTION] Show solution
>
> 1. Use a dynamic array and let the top of the stack be its end: push is `push_back`, pop is `pop_back`, and the top is `data[size - 1]`.
>
> 2. Double the block when a push finds it full and halve it when a pop leaves it a quarter full. By the [push and pop theorem](#shrinking), any $m$ operations cost $O(m)$, and the block stays within four slots per element.
>
> 3. Mention the limits: a single push or pop that resizes costs $\Theta(n)$; pointers to elements become invalid after a resize; and the stack needs no linked nodes, so it is also friendly to the cache. Stacks have their own chapter, [stacks](/introduction-to-stacks#array-stack).

**Problem.** Build a [first-in, first-out queue](/introduction-to-queues#queue-adt) from two stacks so that each operation is amortized $O(1)$.

> [!SOLUTION] Show solution
>
> 1. Keep an `in` stack and an `out` stack. Enqueue pushes onto `in`. Dequeue pops from `out`; if `out` is empty, first pop every element of `in` and push it onto `out`, which reverses their order so the oldest element is on top.
>
> 2. A single dequeue that finds `out` empty moves all $n$ waiting elements, so its worst case is $\Theta(n)$.
>
> 3. Count per element: each element is pushed onto `in` once, moved to `out` at most once (one pop and one push) and popped from `out` once, at most 4 stack operations in its lifetime. Any sequence of $m$ operations therefore makes at most $4m$ stack operations.
>
> 4. In accounting terms, charge an enqueue 3 (one for its push, two saved for its move) and a dequeue 1. The saved credits always cover the moves, so both operations are amortized $O(1)$.

The next chapter, [searching](/introduction-to-searching), returns to fixed arrays and asks how fast an element can be found in one.

## Practice {#practice}

> [!NOTE] Practice
> - [The best single trade](/array-basics-problems-1#lc121); [Add one to a number held in a digit array](/array-basics-problems-1#lc66); [The sum triangle, row by row](/array-basics-problems-1#lc118); [Merge into the spare room](/array-basics-problems-1#lc88)
> - [Numbers that never appear](/array-basics-problems-2#lc448); [A sorted array, turned round?](/array-basics-problems-2#lc1752); [Stretches of consecutive values](/array-basics-problems-2#lc228)
> - [The third largest distinct value](/array-basics-problems-3#lc414); [Shortest stretch of full degree](/array-basics-problems-3#lc697); [Closest positions of two words](/array-basics-problems-3#lc243)
> - Harder: the all [4 Round 2 chapters](/array-basics-problems-4) of this pattern.
> - Elsewhere: [A queue made of two stacks](/stacks-and-queues-problems-1#lc232)
