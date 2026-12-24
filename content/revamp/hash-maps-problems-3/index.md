---
title: "Hash Maps 3: Building a Note from Letters, Counting Equal Pairs and More"
slug: "hash-maps-problems-3"
date: "2026-12-24"
updated: "2026-12-24"
description: "Three easy counting problems solved with a count per key: can a note be cut from a magazine, how many equal pairs an array has, and how many elements share the top count. Each solution is one pass over the data with a direct table or a small hash table."
tags: [data-structures, algorithms, interview-problems, hash-maps, c]
series: "Data Structures and Algorithms"
series_order: 65
teaches: [lc383-ransom-note, lc1512-number-of-good-pairs, lc3005-count-elements-with-maximum-frequency]
mentions: [deletion-with-tombstones]
prerequisites: [open-addressing, hash-maps-problems-2]
merged_from: []
---

A [hash set](/open-addressing#linear-probing) answers the question "have I seen this value before?", and a hash map keeps a number next to every key it has seen. In the problems of this chapter the number is always a count: each time a key arrives, its count goes up by 1. When the keys are small, such as the 26 lower case letters, the key can serve as the array index itself. This is a [direct address table](/hashing#direct-addressing), and it has no collisions at all. For arbitrary integers the chapter uses the same tiny table as the earlier hash map chapters: 211 slots, the start slot of a value $x$ is $x \bmod 211$, and a collision moves on to the next slot, as in [linear probing](/open-addressing#linear-probing). Nothing is ever deleted, and at most 100 different keys are stored, so the table stays under half full.

The problems come in this order: building a note from the letters of a magazine, counting the pairs of equal values in an array, and counting the elements whose value occurs most often. The second and third solutions also update their answer at the moment each element arrives, so no second pass over the table is needed.

## A note from magazine letters {#lc383}

Practise it on LeetCode: 383. Ransom Note.

A note and a magazine are two texts of lower case letters. The note can be built if every letter of the note can be cut out of the magazine, with each letter of the magazine used at most once. The order of the letters does not matter. The function returns 1 when the note can be built and 0 otherwise.

Take the note `banana` and the magazine `bandanna`. The note needs the letter b once, a three times and n twice. The magazine has b once, a three times, n three times and d once, which is enough for every letter, so the answer is 1. With the magazine `bandage` the answer is 0: it has only two copies of a and one of n, and the note needs three and two. An empty note can always be built.

### Brute force {#lc383-brute}

For each letter of the note, scan the magazine from the start for a copy that has not been used yet, and mark that copy as used. If the scan reaches the end of the magazine without finding one, the answer is 0. A note of $n$ letters and a magazine of $m$ letters cost up to $n \cdot m$ steps. With $n = m = 100000$ that is $10^{10}$ steps, far too many for a program that should answer at once.

<details><summary>Brute force program</summary>

```c title="can_build_brute.c"
#include <stdio.h>

/* Same answer, no counting: for every letter of the
   note, scan the magazine for an unused copy and
   mark it used. mag has fewer than 256 letters. */
int can_build_brute(const char note[],
                    const char mag[])
{
    char used[256] = {0};
    int i, j;
    for (i = 0; note[i]; i++) {
        for (j = 0; mag[j]; j++)
            if (mag[j] == note[i] && !used[j])
                break;
        if (!mag[j])
            return 0;             /* no unused copy */
        used[j] = 1;
    }
    return 1;
}

int main(void)
{
    printf("banana from bandanna: %d\n", can_build_brute("banana", "bandanna"));
    printf("banana from bandage: %d\n", can_build_brute("banana", "bandage"));
    return 0;
}
```

```text output-of="can_build_brute.c"
banana from bandanna: 1
banana from bandage: 0
```

</details>

### The key observation {#lc383-idea}

The scan answers a question that does not need to be asked. Where in the magazine a letter sits makes no difference; only how many copies of each letter the magazine has. So the magazine is read once and its letters are counted in 26 cells, one per letter, indexed by the letter itself. Every letter of the note then takes one copy away from its cell. If a count drops below zero, the magazine has run out of that letter and the answer is 0.

This is correct because of one fact that holds after the first $i$ letters of the note have been processed. The cell of each letter holds the number of copies in the magazine minus the number of copies among those $i$ note letters. The note can be built exactly when all these differences are at least zero at the end. A difference that has become negative stays negative, since counts only go down in the second loop, so stopping at the first negative count is safe.

In an interview this is said aloud as: "Only the counts matter. I count the magazine once, in 26 cells indexed by the letter. Then every letter of the note uses one copy, and the first count below zero means the magazine is short of that letter."

### The solution in C {#lc383-code}

The first loop adds 1 to the cell of every magazine letter. The expression `mag[i] - 'a'` turns the letter into an index: `'a'` becomes 0, `'b'` becomes 1, and so on up to 25 for `'z'`. The second loop subtracts 1 from the cell of every note letter and returns 0 as soon as a cell becomes negative. If the loop finishes, every letter was found and the function returns 1. The `main` function runs the two examples.

```c title="can_build.c"
#include <stdio.h>

/* 1 if every letter of note can be cut out of mag,
   each letter of mag used at most once. Lower case
   letters only. */
int can_build(const char note[],
              const char mag[])
{
    int cnt[26] = {0}, i;
    for (i = 0; mag[i]; i++)
        cnt[mag[i] - 'a']++;      /* count mag */
    for (i = 0; note[i]; i++) {
        cnt[note[i] - 'a']--;     /* use one copy */
        if (cnt[note[i] - 'a'] < 0)
            return 0;             /* none left */
    }
    return 1;
}

int main(void)
{
    printf("banana from bandanna: %d\n", can_build("banana", "bandanna"));
    printf("banana from bandage: %d\n", can_build("banana", "bandage"));
    return 0;
}
```

```text id="lc383-out" output-of="can_build.c"
banana from bandanna: 1
banana from bandage: 0
```

<SeeLink src="verify/see/can_build.c" output="lc383-out" label="Step through this in See" />

### Trace on our example {#lc383-trace}

The trace shows the first example in full. Steps 1 to 8 read the magazine `bandanna` one letter at a time. After them the counts are a 3, b 1, d 1 and n 3. Steps 9 to 14 walk the note `banana`. The letter b moves its count from 1 to 0, the first a moves from 3 to 2, and so on. The last a takes the count of a from 1 to 0, which is not below zero, so every letter of the note has been found and the answer is 1.

For the magazine `bandage` the counts after step 7 are a 2, b 1, d 1, e 1, g 1 and n 1. The note walk uses b, then a, then n, then a. At step 12 the note asks for a second n. The count of n is 0 before the step and becomes $-1$ after it, so the function stops and returns 0.

<details><summary>Trace of the run</summary>

```text id="lc383-trace" output-of="trace_can_build.c"
note banana, magazine bandanna
count the magazine
step  i mag[i]  count after
   1  0   b     cnt[b] = 1
   2  1   a     cnt[a] = 1
   3  2   n     cnt[n] = 1
   4  3   d     cnt[d] = 1
   5  4   a     cnt[a] = 2
   6  5   n     cnt[n] = 2
   7  6   n     cnt[n] = 3
   8  7   a     cnt[a] = 3
counts: a 3 b 1 d 1 n 3
walk the note
step  i note[i]  before after  action
   9  0    b         1     0  use one copy
  10  1    a         3     2  use one copy
  11  2    n         3     2  use one copy
  12  3    a         2     1  use one copy
  13  4    n         2     1  use one copy
  14  5    a         1     0  use one copy
every letter of the note was found, answer 1
note banana, magazine bandage
count the magazine
step  i mag[i]  count after
   1  0   b     cnt[b] = 1
   2  1   a     cnt[a] = 1
   3  2   n     cnt[n] = 1
   4  3   d     cnt[d] = 1
   5  4   a     cnt[a] = 2
   6  5   g     cnt[g] = 1
   7  6   e     cnt[e] = 1
counts: a 2 b 1 d 1 e 1 g 1 n 1
walk the note
step  i note[i]  before after  action
   8  0    b         1     0  use one copy
   9  1    a         2     1  use one copy
  10  2    n         1     0  use one copy
  11  3    a         1     0  use one copy
  12  4    n         0    -1  below 0, no copy left, answer 0
```

</details>

### Cost and edge cases {#lc383-cost}

Reading the magazine takes one step per magazine letter and walking the note takes at most one step per note letter, so the time is $\Theta(n + m)$. The table has 26 cells whatever the input, so the extra space is constant. The brute force needs $\Theta(n \cdot m)$ time.

- An empty note never touches a count, so the answer is 1.
- An empty magazine with a non-empty note: the first note letter drives its count to $-1$, so the answer is 0.
- A note longer than the magazine can never be built; an early check of the two lengths answers this at once.
- The code assumes lower case letters. A capital letter or a digit gives an index outside 0 to 25 and writes outside the array. For arbitrary bytes the table needs 256 cells.

> [!NOTE] Interview corner
> **What to say aloud.** "Only the counts of the letters matter. Positions play no role. I count the magazine in a 26-cell table, then every note letter uses one copy, and a count below zero means the answer is 0. Linear time, constant space."
>
> **Usual follow-ups.** What if the text is Unicode or any byte? Use a table with one cell per possible byte, or a hash map for large alphabets. Can the answer be given before the whole magazine is read? Yes, if the note is counted first and the magazine letters then pay the counts off, stopping when all reach zero. Is it faster to compare the lengths first? It is a cheap early exit, and it does not change the worst case.
>
> **Classic mistakes.** Forgetting that a letter can be needed several times, which happens when a set of letters is used instead of counts. Subtracting from the note's counts in the wrong direction, so that the test becomes a comparison with the wrong sign. Indexing the table with an unchecked character.

<Quiz id="q1" />

## Counting pairs of equal values {#lc1512}

Practise it on LeetCode: 1512. Number of Good Pairs.

An array `a` holds $n$ integers. Count the pairs of positions $(i, j)$ with $i < j$ and `a[i] == a[j]`. Each pair of positions counts once.

Our example is the array 12, 223, 12, 12, 223, 7. The value 12 sits at positions 0, 2 and 3, which gives the pairs (0, 2), (0, 3) and (2, 3). The value 223 sits at positions 1 and 4, which gives one pair. The value 7 is alone. The answer is $3 + 1 + 0 = 4$. The value 223 was chosen because $223 \bmod 211 = 12$, so it starts at the same slot as 12 and the table has to probe.

### Brute force {#lc1512-brute}

Look at every pair of positions $i < j$ and count the pairs whose values are equal. There are $n(n-1)/2$ such pairs. For $n = 1000$ that is 499500 comparisons, and for $n = 100000$ it is 4999950000.

<details><summary>Brute force program</summary>

```c title="equal_pairs_brute.c"
#include <stdio.h>

/* Same answer, no table: look at every pair i < j. */
int equal_pairs_brute(const int a[], int n)
{
    int i, j, pairs = 0;
    for (i = 0; i < n; i++)
        for (j = i + 1; j < n; j++)
            if (a[i] == a[j])
                pairs++;
    return pairs;
}

int main(void)
{
    int a[] = {12, 223, 12, 12, 223, 7};
    printf("equal pairs: %d\n", equal_pairs_brute(a, 6));
    return 0;
}
```

```text output-of="equal_pairs_brute.c"
equal pairs: 4
```

</details>

### The key observation {#lc1512-idea}

When an element arrives at position $j$, it forms a new pair with every earlier copy of its value and with nothing else. If the value has already appeared 2 times, the new element adds exactly 2 pairs. So it is enough to keep a count per value in a map. For each element the program adds the current count of its value to the answer and then raises that count by 1.

After the elements `a[0]` to `a[j]` have been handled, `pairs` equals the number of equal pairs inside that prefix, and the count of each value equals its number of copies in the prefix. The next element adds the pairs whose later position is the new one, and there is one such pair per earlier copy, which is its count before the increment. The order matters: adding first and incrementing second.

An equivalent method counts all the values first and then adds $c(c-1)/2$ for each value that occurs $c$ times. For our example that is $3 + 1 = 4$ again, with two passes instead of one.

### The solution in C {#lc1512-code}

The listing shows the function. The full program, with the table helpers, is in the box below it. The loop at the top empties the table. For each element, `find` returns the slot where the value lives, or the empty slot where it will be placed. If the slot is new, the value is stored in it. Then `pairs += cnt[h]` adds the earlier copies and `cnt[h]++` records the arrival. The cast to `unsigned` in `find` makes the start slot valid for negative values.

```c id="lc1512-core"
/* The number of pairs i < j with a[i] == a[j].
   Needs n <= 100 (table size M). */
int equal_pairs(const int a[], int n)
{
    int i, h, pairs = 0;
    for (h = 0; h < M; h++)
        used[h] = cnt[h] = 0;
    for (i = 0; i < n; i++) {
        h = find(a[i]);
        if (!used[h]) {
            used[h] = 1;
            key[h] = a[i];
        }
        pairs += cnt[h];  /* 1 per earlier copy */
        cnt[h]++;
    }
    return pairs;
}
```

<details><summary>Full program</summary>

```c title="equal_pairs.c"
#include <stdio.h>

#define M 211  /* table size, prime */
static int key[M], cnt[M], used[M];

/* the slot of x, or the empty slot where x goes */
static int find(int x)
{
    int h = (int)((unsigned)x % M);
    while (used[h] && key[h] != x)
        h = (h + 1) % M;
    return h;
}

/* The number of pairs i < j with a[i] == a[j].
   Needs n <= 100 (table size M). */
int equal_pairs(const int a[], int n)
{
    int i, h, pairs = 0;
    for (h = 0; h < M; h++)
        used[h] = cnt[h] = 0;
    for (i = 0; i < n; i++) {
        h = find(a[i]);
        if (!used[h]) {
            used[h] = 1;
            key[h] = a[i];
        }
        pairs += cnt[h];  /* 1 per earlier copy */
        cnt[h]++;
    }
    return pairs;
}

int main(void)
{
    int a[] = {12, 223, 12, 12, 223, 7};
    printf("equal pairs: %d\n", equal_pairs(a, 6));
    return 0;
}
```

</details>

```text id="lc1512-out" output-of="equal_pairs.c"
equal pairs: 4
```

<SeeLink src="verify/see/equal_pairs.c" output="lc1512-out" label="Step through this in See" />

### Trace on our example {#lc1512-trace}

The trace lists, for each element, its start slot (the value modulo 211), the slot where `find` stopped, the number of earlier copies, and the running answer.

At step 1 the value 12 goes to slot 12, which is empty, with no earlier copies. At step 2 the value 223 also starts at slot 12. That slot holds the key 12, so `find` moves on to slot 13, which is empty, and 223 is stored there. At step 3 the second 12 finds its key at slot 12 with 1 earlier copy, so `pairs` rises from 0 to 1. At step 4 the third 12 has 2 earlier copies and `pairs` becomes 3. At step 5 the second 223 probes from slot 12 to slot 13, finds its key, sees 1 earlier copy, and `pairs` becomes 4. At step 6 the value 7 goes to the empty slot 7 and adds nothing. The final table has the keys 7, 12 and 223 with the counts 1, 3 and 2, and the answer is 4.

<details><summary>Trace of the run</summary>

```text id="lc1512-trace" output-of="trace_equal_pairs.c"
n = 6, start slot is x mod 211
step  i a[i] start slot  earlier copies  new pairs  pairs  count after
   1  0   12    12   12               0          0      0            1
   2  1  223    12   13               0          0      0            1
   3  2   12    12   12               1          1      1            2
   4  3   12    12   12               2          2      3            3
   5  4  223    12   13               1          1      4            2
   6  5    7     7    7               0          0      4            1
table: slot 7 key 7 count 1; slot 12 key 12 count 3; slot 13 key 223 count 2;
answer 4
```

</details>

### Cost and edge cases {#lc1512-cost}

Each of the $n$ elements costs one `find` and a few constant steps. While the table is under half full, `find` is expected to take a constant number of probes, so the expected time is $\Theta(n)$. The space is $\Theta(d)$ for $d$ different values. In the worst case all the keys start at the same slot, each `find` has to walk past the earlier keys, and the time grows to $O(n^2)$, the same as the brute force. The brute force is $\Theta(n^2)$ for every input.

- An empty array and an array with one element have no pairs, so the answer is 0.
- Two equal elements give 1 pair, and two different elements give 0.
- When all $n$ elements are equal, every pair counts, and the answer is $n(n-1)/2$. Four equal elements give 6 pairs.
- Negative values are fine because of the unsigned cast. The array -5, 4, -5, 4, -5 has $3 + 1 = 4$ pairs.
- Overflow: the answer can be as large as $n(n-1)/2$. For $n \le 100$ it is at most 4950 and an `int` is enough. For $n = 100000$ it is 4999950000, which is larger than the largest `int`, so the sum should then be a `long`.

> [!NOTE] Interview corner
> **What to say aloud.** "Each element pairs with every earlier copy of its value. I keep a count per value in a hash map, add the current count to the answer, then increment it. One pass, expected linear time, space one entry per distinct value."
>
> **Usual follow-ups.** The values are known to be 1 to 100: use a plain array of counts and skip the hashing. Count first, then add $c(c-1)/2$ per value: the same cost in two passes. Count the pairs whose values add up to a given target instead: add the count of `target - a[j]` before storing `a[j]`, which is the same shape as the pair-sum problem of the first hash map chapter. Count the pairs with different values: all $n(n-1)/2$ pairs minus the equal ones. The answer overflows `int`: use a wider type for the sum.
>
> **Classic mistakes.** Incrementing the count before adding it, which pairs each element with itself. Counting both $(i, j)$ and $(j, i)$. Using a table with fewer slots than distinct values, so that `find` loops for ever.

<Quiz id="q2" />

<Quiz id="q3" />

## Elements with the top count {#lc3005}

Practise it on LeetCode: 3005. Count Elements With Maximum Frequency.

An array `a` holds $n$ integers. The count of a value is the number of times it occurs, and the top count is the highest count of any value. The function returns how many elements of the array have a value whose count is the top count. If the top count is $t$ and $k$ different values reach it, the answer is $t \cdot k$.

Our example is the array 4, 9, 4, 2, 9, 7. The values 4 and 9 occur twice, and 2 and 7 occur once. The top count is 2, and it is reached by two values, so 4 elements have it, and the answer is 4. In the array 5, 5, 5, 1, 2 the top count is 3, only the value 5 reaches it, and the answer is 3.

### Brute force {#lc3005-brute}

For every element, count its copies with a scan of the whole array and remember the largest count seen. Then go through the elements again and count those whose count equals the largest. This is $n$ scans of length $n$, which is $\Theta(n^2)$ time. For $n = 100000$ that is $10^{10}$ steps.

<details><summary>Brute force program</summary>

```c title="top_count_brute.c"
#include <stdio.h>

/* Same answer, no table: count the copies of every
   element by a scan, take the highest count, then
   count the elements that have it. */
int top_count_brute(const int a[], int n)
{
    int c[100], i, j, best = 0, total = 0;
    for (i = 0; i < n; i++) {
        c[i] = 0;
        for (j = 0; j < n; j++)
            if (a[j] == a[i])
                c[i]++;
        if (c[i] > best)
            best = c[i];
    }
    for (i = 0; i < n; i++)
        if (c[i] == best)
            total++;
    return total;
}

int main(void)
{
    int a[] = {4, 9, 4, 2, 9, 7};
    printf("elements with the top count: %d\n", top_count_brute(a, 6));
    return 0;
}
```

```text output-of="top_count_brute.c"
elements with the top count: 4
```

</details>

### The key observation {#lc3005-idea}

Count the values with a map in one pass, and carry two numbers along: `best`, the highest count so far, and `total`, the number of elements whose value has that count right now. When the count of the arriving value rises above `best`, this value is alone on top. The values that shared the old top are now below it, so `total` is reset to the new `best`, because that many elements carry the value. When the count of the arriving value rises to exactly `best`, the value joins the top, and `total` grows by `best`, the number of its copies. A count below `best` changes nothing.

After the first $i$ elements, `best` is the largest count among them and `total` is the sum of the counts of the values that have it. The two cases above keep this true when one more element arrives. A single value reaches `best` only once, at the step where its count equals `best`, so no value is added twice.

Aloud: "One pass with a count map. A count above the top resets the total to that count, a count equal to the top adds it."

### The solution in C {#lc3005-code}

The listing shows the function, and the full program with the table helpers is in the box below. The table part is the same as in the pair-counting solution. After `cnt[h]++`, the first branch handles a new top count and sets both `best` and `total` to the new count. The `else if` branch handles a value that has just reached the top and adds `best` to `total`. A count below the top falls through both branches.

```c id="lc3005-core"
/* How many elements have a value with the highest
   count. Needs n <= 100 (table size M). */
int top_count(const int a[], int n)
{
    int i, h, best = 0, total = 0;
    for (h = 0; h < M; h++)
        used[h] = cnt[h] = 0;
    for (i = 0; i < n; i++) {
        h = find(a[i]);
        if (!used[h]) {
            used[h] = 1;
            key[h] = a[i];
        }
        cnt[h]++;
        if (cnt[h] > best) {
            best = cnt[h];    /* a new top count */
            total = best;     /* only this value */
        } else if (cnt[h] == best)
            total += best;    /* one more on top */
    }
    return total;
}
```

<details><summary>Full program</summary>

```c title="top_count.c"
#include <stdio.h>

#define M 211  /* table size, prime */
static int key[M], cnt[M], used[M];

/* the slot of x, or the empty slot where x goes */
static int find(int x)
{
    int h = (int)((unsigned)x % M);
    while (used[h] && key[h] != x)
        h = (h + 1) % M;
    return h;
}

/* How many elements have a value with the highest
   count. Needs n <= 100 (table size M). */
int top_count(const int a[], int n)
{
    int i, h, best = 0, total = 0;
    for (h = 0; h < M; h++)
        used[h] = cnt[h] = 0;
    for (i = 0; i < n; i++) {
        h = find(a[i]);
        if (!used[h]) {
            used[h] = 1;
            key[h] = a[i];
        }
        cnt[h]++;
        if (cnt[h] > best) {
            best = cnt[h];    /* a new top count */
            total = best;     /* only this value */
        } else if (cnt[h] == best)
            total += best;    /* one more on top */
    }
    return total;
}

int main(void)
{
    int a[] = {4, 9, 4, 2, 9, 7};
    printf("elements with the top count: %d\n", top_count(a, 6));
    return 0;
}
```

</details>

```text id="lc3005-out" output-of="top_count.c"
elements with the top count: 4
```

<SeeLink src="verify/see/top_count.c" output="lc3005-out" label="Step through this in See" />

### Trace on our example {#lc3005-trace}

Because the values here are small, the start slot is the value itself and no probing happens. Step 1: the value 4 has count 1, above `best` which was 0, so `best` and `total` are both 1. Step 2: the value 9 also has count 1, equal to `best`, so `total` becomes $1 + 1 = 2$. Step 3: the second 4 has count 2, above `best`, so `best` becomes 2 and `total` is reset to 2. The 9 that was on top before now lies below it, and `total` no longer includes it. Step 4: the value 2 has count 1, below the top, and nothing changes. Step 5: the second 9 has count 2, equal to `best`, so `total` becomes $2 + 2 = 4$. Step 6: the value 7 has count 1 and nothing changes. The answer is 4.

<details><summary>Trace of the run</summary>

```text id="lc3005-trace" output-of="trace_top_count.c"
n = 6, slot is x mod 211 (here the value itself)
step  i a[i] slot count  action                 best total
   1  0    4    4     1  new top count: total = best       1     1
   2  1    9    9     1  reaches the top: total += best    1     2
   3  2    4    4     2  new top count: total = best       2     2
   4  3    2    2     1  below the top: nothing            2     2
   5  4    9    9     2  reaches the top: total += best    2     4
   6  5    7    7     1  below the top: nothing            2     4
table: slot 2 key 2 count 1; slot 4 key 4 count 2; slot 7 key 7 count 1; slot 9 key 9 count 2;
answer 4
```

</details>

### Cost and edge cases {#lc3005-cost}

The time is expected $\Theta(n)$ for the $n$ finds plus constant work per element, and the space is $\Theta(d)$ for $d$ different values. The worst case, with every key starting in one slot, is $O(n^2)$, and the brute force is $\Theta(n^2)$.

- An empty array leaves `best` and `total` at 0, so the answer is 0.
- A single element gives 1.
- When all the values are different, every value has count 1 and sits on top, so the answer is $n$.
- When all the values are equal, the single value has the top count $n$, and the answer is $n$.
- Negative values and the extreme integers work through the unsigned cast.
- The answer $t \cdot k$ never exceeds $n$, so there is no overflow.

> [!NOTE] Interview corner
> **What to say aloud.** "A count map in one pass, and I keep the top count and the number of elements on top. A count above the top resets the total to that count, and a count equal to the top adds it. Expected linear time."
>
> **Usual follow-ups.** Count first, then find the maximum, then sum: the same complexity in three passes, but the one-pass version also works on a stream. Return the values rather than the number of elements: after the pass, collect the keys whose count equals `best`. The values lie in a small range: use an array of counts. The $k$ most frequent values: that calls for a heap over the counts, which is a different tool.
>
> **Classic mistakes.** Writing `total++`, which counts values instead of elements. Writing `total = 1` on a new top instead of `total = best`. Leaving out the tie branch. Scanning the whole table at the end and counting empty slots as ties when `best` is 0.

<Quiz id="q4" />

## What the three solutions share {#shared-idea}

All three solutions follow one routine: decide what a key is, keep a count per key, and update the answer as each element arrives. For the note, the key is a letter and the table is a direct array of 26 counts, and the answer is whether any count goes below zero. For the pairs, the key is a value and the current count is the number of new pairs. For the top count, the key is a value and the answer is carried in two variables updated from the count.

Whenever a brute force repeats the same scan for every element, ask which fact the scan computes and whether a count can hold it. The cost then falls from quadratic to linear, and the price is space for one counter per distinct key. The next chapter in this series continues with hash map problems of the same kind.

<Quiz id="q5" />
