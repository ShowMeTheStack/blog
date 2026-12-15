---
title: "Why Learn Data Structures and Algorithms?"
slug: "why-and-what-of-dsa"
date: "2024-05-03T03:35:14.829Z"
updated: "2026-12-14"
description: "One search done two ways shows why the organisation of data and the method used on it decide whether a program copes with large inputs. The chapter defines algorithms, data structures and abstract data types, and maps out the series."
tags: [data-structures, algorithms, abstract-data-types, efficiency, linear-search, binary-search, c]
series: "Data Structures and Algorithms"
series_order: 1
teaches: [dsa-motivation, data-structure-vs-algorithm, adt-concept, efficiency-matters, series-roadmap]
mentions: [linear-search, binary-search, sorted-precondition, comparison-bound-floor-log2n-plus-1, insert-delete-shifting, time-complexity, big-o, best-worst-average-case, growth-rate-ordering, stack-adt, queue-adt, separate-chaining, priority-queue-adt, bst-property, graph-definitions, error-signalling-vs-sentinel-values, strux-workbench]
prerequisites: [an-introduction-to-pointers, you-need-structures, dynamic-memory-in-c, recursion-in-c]
merged_from: [why-and-what-of-dsa]
---

A program that handles ten values in an instant can take hours on ten million. Whether it copes depends on two decisions its author makes: how the data is laid out in memory, and which steps are used to work on it. The first is the choice of a **data structure** and the second the choice of an **algorithm**. The two are studied together because each depends on the other, as the first example below shows.

This chapter searches twelve numbers in two ways, defines algorithms, data structures and abstract data types, shows why the growth of running time matters more than the speed of the machine, and ends with a map of the series and of Strux, the workbench that animates its algorithms.

**Prerequisites:** the C of the C series, in particular [pointers](/an-introduction-to-pointers), [structures](/you-need-structures), [dynamic memory](/dynamic-memory-in-c) and [recursion](/recursion-in-c). Each later chapter recaps what it uses in a sentence or two and links back.

## Finding one value among twelve {#twelve-values}

Here are twelve numbers stored in an array in increasing order, at indices 0 to 11:

$$
3,\ 8,\ 15,\ 21,\ 27,\ 33,\ 40,\ 46,\ 52,\ 61,\ 70,\ 84
$$

Is 84 among them, and at which index?

The obvious method is **linear search**: compare the key with each element from the left until it is found or the array ends. Here 84 is the last element, so linear search compares it with all 12 values before it returns index 11.

Linear search ignores the order of the values. **Binary search** uses it. It keeps a range of indices, lo to hi, in which the key could still be, compares the key with the middle element of that range, and discards the half that cannot contain the key. One such step, which looks at a middle element, is called a **probe**; in C it takes one test for equality and, when that fails, a second test to choose a side. The middle index is lo + (hi - lo) / 2, rounded down.

- The range is indices 0 to 11, twelve values. The middle index is 5, which holds 33. Since 84 > 33, the key can only be to the right, and the range becomes 6 to 11.
- The middle of 6 to 11 is index 8, holding 52. Since 84 > 52, the range becomes 9 to 11.
- The middle of 9 to 11 is index 10, holding 70. Since 84 > 70, the range becomes 11 to 11.
- The middle of 11 to 11 is index 11, which holds 84. The key is found after 4 probes.

![Top: the twelve sorted values at indices 0 to 11, all compared by linear search, which finds 84 at index 11 after 12 comparisons. Below, four rows for binary search, each shading the range still searched and marking its middle element: 33 at index 5 in range 0 to 11, 52 at index 8 in range 6 to 11, 70 at index 10 in range 9 to 11, and 84 at index 11 in range 11 to 11.](figures/twelve-values.svg)

*Figure 1. Linear search compares the key with every value up to 84; binary search halves the range at each probe.*

Here are both searches in C. Each keeps a counter, linear search of its comparisons and binary search of its probes, so the program can report how much work each did.

```c id="search-fns"
long comps, probes;   // linear-search comparisons, binary-search probes

int linear_search(const int a[], int n, int key) {
    for (int i = 0; i < n; i++) {
        comps++;
        if (a[i] == key) return i;
    }
    return -1;
}

int binary_search(const int a[], int n, int key) {
    int lo = 0, hi = n - 1;
    while (lo <= hi) {
        int mid = lo + (hi - lo) / 2;
        probes++;
        if (a[mid] == key) return mid;
        else if (a[mid] < key) lo = mid + 1;
        else hi = mid - 1;
    }
    return -1;
}
```

Both functions return the index of the key, or -1 when it is absent; -1 cannot be confused with a real index. The full program runs both searches on the twelve values, and then on sorted arrays of 100,000 and 1,000,000 even numbers with a key larger than all of them, which is the worst case for both searches.

<details><summary>Full program</summary>

```c title="search.c"
#include <stdio.h>

static int data[1000000];
long comps, probes;   // linear-search comparisons, binary-search probes

int linear_search(const int a[], int n, int key) {
    for (int i = 0; i < n; i++) {
        comps++;
        if (a[i] == key) return i;
    }
    return -1;
}

int binary_search(const int a[], int n, int key) {
    int lo = 0, hi = n - 1;
    while (lo <= hi) {
        int mid = lo + (hi - lo) / 2;
        probes++;
        if (a[mid] == key) return mid;
        else if (a[mid] < key) lo = mid + 1;
        else hi = mid - 1;
    }
    return -1;
}

void report(int n, int key) {
    comps = probes = 0;
    int i = linear_search(data, n, key);
    int j = binary_search(data, n, key);
    printf("%7d %7ld %7ld  ", n, comps, probes);
    if (i != j) printf("the searches disagree\n");
    else if (i >= 0) printf("index %d\n", i);
    else printf("not found\n");
}

int main(void) {
    int twelve[] = {3, 8, 15, 21, 27, 33, 40, 46, 52, 61, 70, 84};
    for (int i = 0; i < 12; i++) data[i] = twelve[i];
    printf("      n  linear  binary  result\n");
    report(12, 84);                          // the last of the twelve values
    for (int i = 0; i < 1000000; i++) data[i] = 2 * i;    // 0, 2, 4, 6, ...
    report(100000, 200000);                  // larger than every value: not found
    report(1000000, 2000000);
}
```

</details>

```text output-of="search.c"
      n  linear  binary  result
     12      12       4  index 11
 100000  100000      17  not found
1000000 1000000      20  not found
```

<StruxReplay input="verify/strux/why-linear-12.json" label="Watch linear search find 84 in Strux" />

<StruxReplay input="verify/strux/why-binary-12.json" label="Watch binary search find 84 in Strux" />

Strux's [comparison counter](/strux-the-dsa-workbench#what-counters-count) for binary search ends at 7. It counts the test `a[mid] == key` and the test `a[mid] < key` separately: each of the three probes that miss makes both tests, and the last probe makes only the equality test, so $3 \times 2 + 1 = 7$. A probe counts each visit to a middle element once.

The gap widens as the array grows. A probe that misses leaves at most half of the range, rounded down: twelve values shrink to at most 6, then 3, then 1, so 4 probes always suffice. A million values shrink to one after 19 halvings, so binary search needs at most 20 probes where linear search may need a million comparisons. In general, binary search on $n$ sorted values makes at most $\lfloor \log_2 n \rfloor + 1$ probes. The [binary search chapter](/binary-search#probe-bound) proves this bound and handles the details that make binary search easy to get wrong.

The speed has a price: binary search is correct only because [the values are sorted](/binary-search#sorted-precondition). On the unsorted array 40, 8, 84, 21 a search for 40 probes index 1, finds 8, moves right because 40 > 8, probes index 2, finds 84, moves left, and stops with an empty range, although 40 sits at index 0. Sorting costs time, and keeping an array sorted while values are added costs more, as the next section shows. Deciding when such a price is worth paying is much of what this subject is about.

**Problem.** An unsorted array holds a million values. You will search it $k$ times, and in the worst case every key is absent. You can either use linear search every time, or sort the array once and then use binary search. A good sort such as [merge sort](/merge-sort#exact-counts) needs fewer than $n \log_2 n \approx 2 \times 10^7$ comparisons for $n = 10^6$. Counting comparisons only, from how many searches on does sorting first pay off?

> [!SOLUTION] Show solution
>
> 1. Linear search makes $10^6$ comparisons for each absent key, so $k$ searches cost $k \cdot 10^6$.
> 2. Sorting first costs at most $2 \times 10^7$ comparisons, and each binary search then costs at most $\lfloor \log_2 10^6 \rfloor + 1 = 20$ probes, that is at most 40 comparisons, so the total is at most $2 \times 10^7 + 40k$.
> 3. Sorting first is cheaper when
>
>    $$
>    \begin{aligned}
>    k \cdot 10^6 &> 2 \times 10^7 + 40k,\\
>    k &> \frac{2 \times 10^7}{10^6 - 40} \approx 20.0008.
>    \end{aligned}
>    $$
>
> 4. So from 21 searches on, sorting first is certain to win, and with a thousand searches it is about 50 times cheaper ($10^9$ comparisons against $2.004 \times 10^7$). The sort's true cost is a little lower: merge sort's exact worst case for a million values is 18,951,425 comparisons, so sorting first already wins from 19 searches.

<Quiz id="q1" />

## Algorithms and data structures {#ds-and-algorithms}

An **algorithm** is a finite sequence of precise steps that takes an input and produces an output. Donald Knuth's classic description asks for five properties: it must stop after a finite number of steps (finiteness), every step must be defined without ambiguity (definiteness), it takes zero or more inputs and produces one or more outputs, and each step must be simple enough to be carried out exactly (effectiveness). An algorithm **solves** a problem if, for every valid input, it stops with a correct output.

Linear search and binary search are two algorithms for the same problem, the **search problem**: given an array and a key, return an index where the key is stored, or report that there is none. Binary search solves it only for sorted arrays, which is its **precondition**. The unsorted example above shows what happens when a precondition is broken: the algorithm still stops, but its answer is wrong.

A **data structure** is a way of storing data in memory, together with the rules the layout keeps and the operations that use it. The sorted array is a data structure: the same twelve numbers as an unsorted array, plus the rule that every element is at most the next one. That rule, called an **invariant**, is what binary search relies on, and every operation that changes the array must restore it.

The same values can be organised in different ways, and each way makes some operations cheap and others expensive. Compare an unsorted array with a sorted one, both holding $n$ values with room for more:

| Operation | Unsorted array | Sorted array |
|---|---|---|
| search for a key | up to $n$ comparisons | at most $\lfloor \log_2 n \rfloor + 1$ probes |
| insert a new value | one write at the end | shift every larger value one place right |
| find the smallest value | $n - 1$ comparisons | read the first element |

Inserting 25 into the sorted array of twelve values shows the cost of keeping the invariant. The 8 values larger than 25, from 27 to 84, each move one slot to the right, and only then can 25 be written at index 4. A value smaller than every element would move all $n$ of them; [arrays as a data structure](/dsa-arrays#insert-delete) counts these shifts for every position.

![Top: a 13-slot array holding the twelve sorted values in slots 0 to 11, with slot 12 free; arrows show each of the 8 values from 27 to 84 moving one slot right. Bottom: the array after the insertion, 3 8 15 21 25 27 33 40 46 52 61 70 84, with 25 in slot 4. A note says an unsorted array would put 25 into the free slot with one write.](figures/sorted-insert.svg)

*Figure 2. Inserting into a sorted array moves every larger value; an unsorted array appends with one write.*

Neither layout is better in general. A contact list that is searched constantly and changed rarely suits the sorted array; a log that is written constantly and searched rarely suits the unsorted one. Later chapters build structures that make both operations fast, such as [hash tables](/hashing) and [balanced search trees](/avl-trees). Niklaus Wirth summed up the dependence in the title of his textbook "Algorithms + Data Structures = Programs": the choice of layout decides which algorithms are possible, and the algorithms needed decide which layout to choose.

<Quiz id="q2" />

## Abstract data types {#adt}

When code in one part of a program uses a collection built elsewhere, it rarely needs to know how the collection is laid out. It needs to know which operations exist and what each one promises. An **abstract data type** (ADT) is exactly that description: a set of values together with a set of operations, each specified by its behaviour, with nothing said about how the values are stored.

Take a **set of integers**, a collection without duplicates. Its ADT has these operations:

- `insert(s, x)` adds `x` to `s`; it returns false and changes nothing if `x` is already there.
- `contains(s, x)` returns true exactly when `x` is in `s`.
- `remove(s, x)` deletes `x`; it returns false if `x` was not there.
- `size(s)` returns the number of elements.
- `print(s)` lists the elements in increasing order.

The specification also fixes how the operations relate. After `insert(s, x)`, `contains(s, x)` is true, whatever was in the set before. The size grows by one exactly when `insert` returns true. If `insert(s, x)` returns true, an immediate `remove(s, x)` leaves the set as it was; if `x` was already there, the same two calls remove it. A client that relies only on such statements works with any correct implementation.

A **data structure that implements the ADT** chooses a layout and writes the operations for it. An unsorted array, a sorted array, a hash table and a balanced search tree all implement the set ADT, with very different costs. The table gives worst-case costs, except for the hash table, whose costs are [expected values](/hashing#load-factor) for a good hash function. The [chapter on measuring algorithms](/performance-of-algorithms) defines the $\Theta$ notation; for now, read $\Theta(n)$ as "grows in proportion to $n$".

| Implementation | contains | insert | print in order |
|---|---|---|---|
| unsorted array | $\Theta(n)$ | $\Theta(n)$ | $\Theta(n \log n)$ |
| sorted array | $\Theta(\log n)$ | $\Theta(n)$ | $\Theta(n)$ |
| hash table | $\Theta(1)$ expected | $\Theta(1)$ expected | $\Theta(n \log n)$ |
| balanced search tree | $\Theta(\log n)$ | $\Theta(\log n)$ | $\Theta(n)$ |

Insertion into an unsorted array costs $\Theta(n)$ because it must first rule out a duplicate, and into a sorted array because of the shifting. The unsorted array and the hash table keep no order, so printing in order means sorting first.

![Three layers: client code that calls insert, contains, size and print; below it the set ADT, which states what each operation does and promises; below that, in a dashed box, four data structures implementing it: an unsorted array, where search grows like n; a sorted array and a balanced tree, where search grows like log n; and a hash table, about constant on average.](figures/adt-layers.svg)

*Figure 3. Client code depends on the ADT; any of the data structures below can sit behind it.*

In C, an ADT is usually written as a header. The header declares the operations and an incomplete structure type, so client code can hold a pointer to a set but cannot see or touch its fields. This is called an opaque type. Programs treat the C library's `FILE` in the same spirit: they hold a `FILE *` and pass it to library functions without touching its fields, although most C libraries do define the structure in `<stdio.h>`, so there the hiding is a convention that the compiler does not enforce.

```c id="intset-interface"
typedef struct IntSet IntSet;              // the representation stays hidden
IntSet *set_new(void);                     // NULL if there is no memory
bool set_insert(IntSet *s, int x);         // false if x was there or s is full
bool set_contains(const IntSet *s, int x);
int  set_size(const IntSet *s);
void set_print(const IntSet *s);           // the elements in increasing order
void set_free(IntSet *s);
```

The full program puts this interface, a sorted-array implementation with room for 64 values, and a small client into one file. The implementation finds the place of a value by binary search and makes room with `memmove`. Its `main` uses only the operations above, so a hash-table implementation could replace the middle part without changing a line of `main` or its output. [Splitting a program into a header and a source file](/my-c-file-is-too-big-multifile-source-compilation#header-and-source) shows how the interface would live in its own file.

<details><summary>Full program</summary>

```c title="intset.c"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// ---- the interface: what a client may do with a set
typedef struct IntSet IntSet;              // the representation stays hidden
IntSet *set_new(void);                     // NULL if there is no memory
bool set_insert(IntSet *s, int x);         // false if x was there or s is full
bool set_contains(const IntSet *s, int x);
int  set_size(const IntSet *s);
void set_print(const IntSet *s);           // the elements in increasing order
void set_free(IntSet *s);

// ---- one implementation: a sorted array
enum { CAP = 64 };
struct IntSet { int a[CAP]; int n; };

IntSet *set_new(void) {
    IntSet *s = malloc(sizeof *s);
    if (s) s->n = 0;
    return s;
}

// The index of the first element >= x (s->n if there is none), by binary search.
static int place(const IntSet *s, int x) {
    int lo = 0, hi = s->n;
    while (lo < hi) {
        int mid = lo + (hi - lo) / 2;
        if (s->a[mid] < x) lo = mid + 1;
        else hi = mid;
    }
    return lo;
}

bool set_contains(const IntSet *s, int x) {
    int i = place(s, x);
    return i < s->n && s->a[i] == x;
}

bool set_insert(IntSet *s, int x) {
    int i = place(s, x);
    if ((i < s->n && s->a[i] == x) || s->n == CAP) return false;
    memmove(&s->a[i + 1], &s->a[i], (size_t)(s->n - i) * sizeof s->a[0]);   // shift right
    s->a[i] = x;
    s->n++;
    return true;
}

int set_size(const IntSet *s) { return s->n; }

void set_print(const IntSet *s) {
    for (int i = 0; i < s->n; i++) printf("%d%c", s->a[i], i + 1 < s->n ? ' ' : '\n');
}

void set_free(IntSet *s) { free(s); }

// ---- a client: it uses only the operations above
int main(void) {
    IntSet *s = set_new();
    if (!s) return 1;
    int xs[] = {40, 8, 84, 21, 8};
    for (int i = 0; i < 5; i++)
        printf("insert %d: %s\n", xs[i], set_insert(s, xs[i]) ? "added" : "already there");
    printf("size %d\n", set_size(s));
    printf("contains 21: %s\n", set_contains(s, 21) ? "yes" : "no");
    printf("contains 50: %s\n", set_contains(s, 50) ? "yes" : "no");
    set_print(s);
    set_free(s);
}
```

</details>

```text output-of="intset.c"
insert 40: added
insert 8: added
insert 84: added
insert 21: added
insert 8: already there
size 4
contains 21: yes
contains 50: no
8 21 40 84
```

To keep the program short, the header leaves out remove, and this implementation has room for only 64 values, so it adds a failure the ADT does not have: inserting a new value into a full set returns false, and contains then stays false. A bounded implementation must state such a limit as part of its contract; the [dynamic arrays chapter](/dynamic-arrays-and-amortized-analysis) shows how an array grows instead. The second insertion of 8 returns false and leaves the size at 4, as the ADT promises. Notice how failure is reported: `set_insert` returns a status, and an operation that produces a value and can fail would return a status and pass the value back through a pointer, as in [`bool pop(Stack *s, int *out)`](/introduction-to-stacks#error-signalling). A special value such as -1 would be ambiguous whenever -1 can also be real data. The series uses this convention throughout.

A **stack** is the other ADT every programmer meets early. Its operations are push, pop, peek and is-empty, and its defining promise is last in, first out: a pop returns the value of the most recent push that has not yet been popped. The promise says nothing about arrays or linked nodes, and the [stacks chapter](/introduction-to-stacks) implements it both ways.

> [!DEEPER] Going deeper
> An ADT can be specified formally by equations between operations, called axioms. For a stack with operations new, push, pop, top and is-empty, the axioms are: is-empty(new) is true; is-empty(push(s, x)) is false; top(push(s, x)) = x; pop(push(s, x)) = s. Every stack expression without errors can be reduced to new followed by pushes using these equations, so they define the behaviour completely, and top(new) and pop(new) are left undefined, which is exactly where an implementation must report an error. The same style of specification works for queues and sets; it is how library documentation states contracts precisely.
>
> Java's collection library is built on the same separation. `List`, `Set`, `Map`, `Queue` and `Deque` are interfaces, that is, ADTs, and `ArrayList`, `LinkedList`, `HashSet`, `TreeSet`, `HashMap` and `ArrayDeque` are data structures that implement them; a `TreeSet` is backed by a red-black tree and a `HashSet` by a hash table. Code written against the interface type can switch implementations by changing one constructor call. [Collections in Java](/collections-in-java) shows the library in use.

<Quiz id="q3" />

<Quiz id="q4" />

## Why efficiency matters {#efficiency}

The search example compared numbers of comparisons. Turning step counts into time shows how quickly the gaps become practical problems. Assume a machine that performs $10^9$ simple steps per second, so one step takes a nanosecond, and four algorithms whose step counts grow like $n$, $n \log_2 n$, $n^2$ and $2^n$:

| $n$ | $n$ steps | $n \log_2 n$ | $n^2$ | $2^n$ |
|---|---|---|---|---|
| 20 | 20 ns | 86 ns | 400 ns | 1 ms |
| 40 | 40 ns | 213 ns | 1.6 µs | 18 minutes |
| 60 | 60 ns | 354 ns | 3.6 µs | 37 years |
| 1,000 | 1 µs | 10 µs | 1 ms | — |
| 1,000,000 | 1 ms | 20 ms | 17 minutes | — |

A dash marks a time longer than the age of the universe.

Two facts stand out. For small $n$ every algorithm is fast, which is why a slow algorithm can pass every test on small data and then fail in use. And as $n$ grows, the shape of the growth matters far more than anything else: an $n^2$ algorithm on a million values takes minutes where an $n \log_2 n$ algorithm takes a fiftieth of a second.

**A faster machine helps less than a better algorithm.** Suppose a new machine is 10 times faster, and you give it the same amount of time. An algorithm that takes $n$ steps can now handle 10 times the input. For an algorithm that takes $n^2$ steps, the new input size $n'$ satisfies

$$
\begin{aligned}
n'^2 &= 10\, n^2,\\
n' &= \sqrt{10}\, n \approx 3.16\, n,
\end{aligned}
$$

so the input can grow only about three times. For an algorithm that takes $2^n$ steps,

$$
\begin{aligned}
2^{n'} &= 10 \cdot 2^n,\\
n' &= n + \log_2 10 \approx n + 3.32,
\end{aligned}
$$

so ten times the computing power adds about three elements to the largest input it can handle. Replacing the $n^2$ algorithm by an $n \log_2 n$ one, on the other hand, turns the 17 minutes of the table into 20 milliseconds on the old machine.

**Constant factors matter less than growth, but they do matter.** An algorithm that takes $100n$ steps is slower than one that takes $n^2$ steps for $n < 100$, equal at $n = 100$, and faster for every larger $n$. This is why the analysis in this series concentrates on [growth rates](/performance-of-algorithms#growth), and why practical sorting routines still switch to [a simple quadratic method on short pieces](/insertion-sort#small-n-cutoff) of the array, where its small constant wins.

**Memory is a cost too.** An algorithm that needs an extra array as large as its input may be fast and still impossible to run on a large data set. Each chapter states the extra memory an algorithm needs beyond its input, called its auxiliary space, along with its running time.

**Cases and bounds are different things.** Linear search on $n$ values makes $n$ comparisons in the worst case, when the key is last or absent, and 1 comparison in the best case, when it is first. If the key is present and equally likely to be at each position, it makes $(n + 1)/2$ comparisons on average. [Best, worst and average case](/performance-of-algorithms#cases) are choices of input. The notations $O$, $\Omega$ and $\Theta$ are something else: they bound how a function grows, from above, from below, or both. Each case is a function of $n$ and can be described with any of the three, so the precise statements are "worst case $\Theta(n)$" and "best case $\Theta(1)$". The [chapter on measuring algorithms](/performance-of-algorithms#notation) defines these notations exactly.

<Quiz id="q5" />

<Quiz id="q6" />

## Choosing a structure for a task {#choosing}

Every data structure in this series answers some operations quickly and others slowly, so the right choice starts from the question of which operations a program performs most often and in which order it needs its data. A few common tasks show how the question leads to an answer.

- **Undo in an editor.** The most recent change is undone first. A [stack](/introduction-to-stacks) gives last in, first out.
- **Print jobs or requests served in arrival order.** A [queue](/introduction-to-queues) gives first in, first out.
- **Looking up a user's record by name**, with no need for order. A [hash table](/hashing) finds a key in expected constant time.
- **A leaderboard that must answer "who is just above me?"** and list ranges of scores in order. A [balanced search tree](/avl-trees) keeps keys sorted under insertions and deletions.
- **Always serving the most urgent task next.** A [priority queue built on a heap](/heaps-priority-queues-and-heapsort) returns the smallest or largest key quickly.
- **Routes between places on a map.** A [graph](/introduction-to-graphs) stores places and the roads between them, and [shortest-path algorithms](/shortest-paths) find the best route.

Real systems combine these. A database keeps its tables on disk and indexes them with [B-trees](/b-trees), whose wide nodes need few disk reads per search, and a web browser's history is both a stack, for the Back button, and a searchable collection of pages.

<Quiz id="q7" />

## How the series is organised {#roadmap}

The chapters build on each other in one order, and each uses only what earlier chapters taught. They fall into nine parts.

| Part | What it covers | Starts with |
|---|---|---|
| Foundations | this chapter, the Strux workbench, measuring time and space | [Measuring algorithms](/performance-of-algorithms) |
| Arrays, searching and sorting | arrays, dynamic arrays, searching, the classic sorts, divide and conquer, array patterns | [Arrays](/dsa-arrays) |
| Linked structures | singly, doubly and circular linked lists, list techniques, sparse matrices | [Singly linked lists](/introduction-to-linked-lists) |
| Stacks and queues | stacks, expression conversion, queues, deques | [Stacks](/introduction-to-stacks) |
| Hashing | hash functions, chaining, open addressing, prefix sums | [Hashing](/hashing) |
| Trees | binary trees, search trees, balanced trees, B-trees, heaps, linear-time sorts, tries, string matching, range queries | [Trees](/introduction-to-trees) |
| Graphs | representations, traversals, topological order, union-find, shortest paths, spanning trees | [Graphs](/introduction-to-graphs) |
| Algorithm design | greedy algorithms, bit manipulation, backtracking, dynamic programming, intractability | [Greedy algorithms](/greedy-algorithms) |
| Practice | problems grouped by pattern, mixed exam problems | [Problems by pattern](/125-essential-problems-from-leetcode) |

![Nine boxes from top to bottom joined by arrows: Foundations; Arrays, searching and sorting; Linked structures; Stacks and queues; Hashing; Trees; Graphs; Algorithm design; Practice. Each box lists its main topics.](figures/series-map.svg)

*Figure 4. The parts of the series in reading order.*

Every chapter has the same shape: why the topic matters, the idea on a small example with friendly numbers, a picture, a short C program, and then the precise statement or proof. Deeper material sits in boxes marked "Going deeper", worked problems hide their solutions until you open them, and each chapter ends with the interview questions on its topic and a short quiz. The programs are written in C17, and the structures that later chapters reuse (a growable array, a stack, a queue, a hash map, a heap, union-find) are each built once in full and then copied where needed.

**Strux** is a workbench that runs the series' algorithms as real C code in your browser and draws every step: the array or the tree, the line of code being executed, and counters for comparisons and moves. The [next chapter](/strux-the-dsa-workbench) shows how to use it. In the chapters, a button under a worked example opens Strux with exactly that example's data, as the two search buttons above do, and the "Practice in Strux" boxes at the ends of sections suggest topics to try on your own data. Watching an algorithm on an example you have just traced by hand, and then on an input you chose to break it, is one of the fastest ways to understand it.

> [!STRUX] Practice in Strux
> - [Searching](strux:course/searching) is a guided sequence through the search algorithms of the series, with a note on what to watch at each step.
> - [Linear search against binary search](strux:compare/linear-search,binary-search) runs both side by side; type the twelve values of this chapter with the key 84, then try a key that is absent.
> - [Sorting, from simple to clever](strux:course/sorting) previews every sort in the series, from bubble sort to heapsort.

## Interview questions {#interview}

A first interview round often opens with conceptual questions such as these before any code is written.

**What is the difference between an ADT and a data structure?** An ADT specifies a set of values and the behaviour of its operations, and says nothing about representation. A data structure is a concrete representation in memory together with code for the operations. A stack is an ADT; an array with a top index is a data structure that implements it, and so is a linked list with insertions at the head.

**Why not keep every array sorted, since searching is then so fast?** The invariant must be restored after every change, and an insertion or deletion shifts up to $n$ values. Sorting pays when searches are frequent and changes rare, as the problem in the first section shows.

**Can a faster computer make up for a slow algorithm?** A faster computer gains only a constant factor. Ten times the speed lets an $n^2$ algorithm handle about three times the input and a $2^n$ algorithm about three more elements, while a better algorithm changes the growth itself.

**Problem.** Design a set of integers with insert, remove and contains, where every key lies between 0 and $10^6$ and no hash library may be used (LeetCode 705, Design HashSet). Which data structure gives every operation in constant time, and what does it cost in memory?

> [!SOLUTION] Show solution
>
> 1. Because the keys are small non-negative integers, a key can serve as its own index. Keep an array `present` of $10^6 + 1$ booleans, all false at the start.
> 2. Insert sets `present[x]` to true, remove sets it to false, and contains returns it. Each operation is a single array access, so it takes $\Theta(1)$ time in the worst case.
> 3. The price is memory proportional to the range of keys rather than to the number stored: $10^6 + 1$ bytes, about a megabyte, even for a set of three numbers.
> 4. This is called a **direct-address table**. When the range of keys is too large for an array, a hash function maps keys into a small table, which is the subject of the [hashing chapter](/hashing#direct-addressing).

Two standard exercises practise the ideas of this chapter. LeetCode 704 (Binary Search) asks for the search of the first section, and LeetCode 232 (Implement Queue using Stacks) implements one ADT on top of another, which is a direct test of whether you think in terms of operations and their promises.

The [next chapter](/strux-the-dsa-workbench) introduces Strux in detail, and the one after it, [measuring algorithms](/performance-of-algorithms), turns the counts of this chapter into the precise language of $O$, $\Omega$ and $\Theta$.
