---
title: "Hash Maps, Round 2, 10: Rebuilding an Array from Neighbour Pairs and Palindromes from Pooled Letters"
slug: "hash-maps-problems-10"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two Round 2 problems solved with counters kept per key. A row of distinct numbers is rebuilt from its shuffled neighbour pairs with an open-addressing map, and the most words that can be made into palindromes is found from one shared pool of letter pairs."
tags: [data-structures, algorithms, interview-problems, hash-maps, c]
series: "Data Structures and Algorithms"
series_order: 244
teaches: [lc1743-restore-the-array-from-adjacent-pairs, lc3035-maximum-palindromes-after-operations]
mentions: [open-addressing, linear-probing, primary-clustering, quadratic-probing]
prerequisites: [open-addressing, hash-maps-problems-9]
merged_from: []
---

Hash maps are a quick way to answer the question "what do I know about this key?". [Hashing](/hashing) built a table with chaining, and [open addressing](/open-addressing#linear-probing) kept the keys in one array and stepped to the next slot after a collision. The [previous chapter](/hash-maps-problems-9) used a map to count cells by block and to count triples by their sum.

In this chapter the map acts as a counter for each key. The first problem rebuilds a row of numbers from its neighbour pairs, and the map holds the one or two neighbours of every number. The second problem asks how many words can be made into palindromes when letters may move freely between the words, and an array of 26 counters holds the number of copies of each letter.

## Rebuilding a row from its neighbour pairs {#lc1743}

Practise it on LeetCode: 1743. Restore the Array From Adjacent Pairs.

A row of $n$ distinct whole numbers has been lost. All that is left are its $n - 1$ neighbour pairs: for every two numbers that stood next to each other there is one pair. The pairs come in any order, and the two numbers inside a pair may be swapped. The task is to rebuild a row that fits all the pairs. Negative numbers and 0 are allowed, and the values can be as large as 100000 in size, so a number cannot be used directly as an array index.

Our example has $n = 5$ and the four pairs (4, −2), (1, 4), (−3, 1) and (−2, 7). The row that was lost is −3 1 4 −2 7. Its reverse, 7 −2 4 1 −3, fits the same pairs, so either one is accepted as an answer.

### Brute force {#lc1743-brute}

Without a map, an end of the row can be found by taking each number of the pairs and scanning all the pairs to count how many of them hold it. A number that is in exactly one pair stands at an end. Then the walk takes $n - 1$ steps, and each step scans all the pairs for an unused pair that holds the current number, writes down the other number of that pair and marks the pair as used.

Both phases scan the pairs once per number, so the cost is of order $n^2$. For $n = 100000$ that is about $10^{10}$ comparisons, far too many for one run of a program.

<details><summary>Brute force program</summary>

```c title="neighbour_row_brute.c"
#include <stdio.h>

/* Brute force: no map. To find an end, count for
   every number how many pairs hold it (a scan of
   all pairs per number). Then, for each step,
   scan all pairs again for an unused pair that
   holds the current number. O(n^2). */
static int appearances(int pairs[][2], int n, int x)
{
    int i, c = 0;
    for (i = 0; i < n - 1; i++)
        c += pairs[i][0] == x || pairs[i][1] == x;
    return c;
}

void rebuild_row_brute(int pairs[][2], int n, int out[])
{
    int used[2048], i, j, cur = 0, found = 0;
    for (i = 0; i < n - 1; i++)
        used[i] = 0;
    for (i = 0; i < n - 1 && !found; i++) {
        if (appearances(pairs, n, pairs[i][0]) == 1) {
            cur = pairs[i][0];
            found = 1;
        } else if (appearances(pairs, n, pairs[i][1]) == 1) {
            cur = pairs[i][1];
            found = 1;
        }
    }
    out[0] = cur;
    for (i = 1; i < n; i++) {
        for (j = 0; j < n - 1; j++) {
            if (used[j])
                continue;
            if (pairs[j][0] == cur) {
                cur = pairs[j][1];
                break;
            }
            if (pairs[j][1] == cur) {
                cur = pairs[j][0];
                break;
            }
        }
        used[j] = 1;
        out[i] = cur;
    }
}

int main(void)
{
    int pairs[][2] = {{4, -2}, {1, 4}, {-3, 1}, {-2, 7}};
    int out[5], i;
    rebuild_row_brute(pairs, 5, out);
    for (i = 0; i < 5; i++)
        printf(i ? " %d" : "%d", out[i]);
    printf("\n");
    return 0;
}
```

```text output-of="neighbour_row_brute.c"
-3 1 4 -2 7
```

</details>

### The key observation {#lc1743-idea}

Every number stands next to at most two others, so it appears in one or two of the pairs. A number that appears in exactly one pair has a single neighbour, which means it is an end of the row. In the example, −3 and 7 are the only numbers that occur once, and every other number occurs twice.

This suggests the plan to say aloud: store for every number the list of its one or two neighbours, find an end, and walk. From the current number, go to the neighbour that was not the previous number. Each step is one lookup. Because the numbers may be negative and large, the store for "every number" is a hash map and not an array indexed by the value.

### The solution in C {#lc1743-code}

The map is an open-addressing table with linear probing, as in the [open addressing chapter](/open-addressing#linear-probing). Each slot is a small structure that holds a key, the number `cnt` of neighbours stored so far (1 or 2), and the array `nb` of two neighbour values. The helper `slot_of` returns the slot that holds a key, or the empty slot where the key belongs, and `add_nb` stores one neighbour. Both, and the `Slot` type, are in the Full program box below. A table of $M = 2n + 1$ slots never gets more than half full, because there are at most $n$ distinct keys, so probe sequences stay short.

Two details in the helpers matter. An empty slot is recognised by `cnt` equal to 0, because every possible key value, including 0 and the negatives, is a legal number in the row. And in C the remainder of a negative number is negative, so `-3 % 11` is −3, and `slot_of` adds $M$ once to get a valid index.

The first part of `rebuild_row` creates the table, adds both directions of every pair, and then scans the table for a slot with exactly one neighbour.

```c id="lc1743-core"
void rebuild_row(int pairs[][2], int n, int out[])
{
    int M = 2 * n + 1, i, s, prev, cur;
    Slot *t;
    t = (Slot *)calloc((size_t)M, sizeof(Slot));
    if (t == NULL)
        exit(1);
    for (i = 0; i < n - 1; i++) {
        add_nb(t, M, pairs[i][0], pairs[i][1]);
        add_nb(t, M, pairs[i][1], pairs[i][0]);
    }
    s = 0;          /* an end has 1 neighbour */
    while (t[s].cnt != 1)
        s++;
    cur = t[s].key;
    out[0] = cur;
    prev = cur;         /* nothing before the end */
```

The second part walks the row. The variable `prev` starts equal to `cur`. At the end the test `nx == prev` is then false, because the numbers are distinct and the neighbour of an end cannot be the end itself, so the walk takes `nb[0]`. After that, each step looks up the current number, takes `nb[0]`, and switches to `nb[1]` when `nb[0]` is the number just left.

```c id="lc1743-core2"
    for (i = 1; i < n; i++) {
        int nx;
        s = slot_of(t, M, cur);
        nx = t[s].nb[0];
        if (nx == prev)     /* do not walk back */
            nx = t[s].nb[1];
        prev = cur;
        cur = nx;
        out[i] = cur;
    }
    free(t);
}
```

<details><summary>Full program</summary>

```c title="neighbour_row.c"
#include <stdio.h>
#include <stdlib.h>

/* A row of n distinct numbers is lost; only its
   n - 1 neighbour pairs are left, shuffled, each
   pair in either order. rebuild_row writes one
   valid row into out[] (the reverse is valid too).
   A hash map from a number to its 1 or 2
   neighbours: open addressing with linear
   probing, M = 2 n + 1 slots; cnt 0 = empty. */
typedef struct {
    int key, cnt, nb[2];
} Slot;

/* the slot of key, or the empty slot where
   it belongs (C: -3 % 11 is -3, so fix it) */
static int slot_of(const Slot t[], int M, int key)
{
    int s = key % M;
    if (s < 0)
        s += M;
    while (t[s].cnt > 0 && t[s].key != key)
        s = (s + 1) % M;
    return s;
}

static void add_nb(Slot t[], int M, int a, int b)
{
    int s = slot_of(t, M, a);
    t[s].key = a;
    t[s].nb[t[s].cnt] = b;
    t[s].cnt++;
}

void rebuild_row(int pairs[][2], int n, int out[])
{
    int M = 2 * n + 1, i, s, prev, cur;
    Slot *t;
    t = (Slot *)calloc((size_t)M, sizeof(Slot));
    if (t == NULL)
        exit(1);
    for (i = 0; i < n - 1; i++) {
        add_nb(t, M, pairs[i][0], pairs[i][1]);
        add_nb(t, M, pairs[i][1], pairs[i][0]);
    }
    s = 0;          /* an end has 1 neighbour */
    while (t[s].cnt != 1)
        s++;
    cur = t[s].key;
    out[0] = cur;
    prev = cur;         /* nothing before the end */
    for (i = 1; i < n; i++) {
        int nx;
        s = slot_of(t, M, cur);
        nx = t[s].nb[0];
        if (nx == prev)     /* do not walk back */
            nx = t[s].nb[1];
        prev = cur;
        cur = nx;
        out[i] = cur;
    }
    free(t);
}

int main(void)
{
    int pairs[][2] = {{4, -2}, {1, 4}, {-3, 1}, {-2, 7}};
    int out[5], i;
    rebuild_row(pairs, 5, out);
    for (i = 0; i < 5; i++)
        printf(i ? " %d" : "%d", out[i]);
    printf("\n");
    return 0;
}
```

</details>

```text id="lc1743-out" output-of="neighbour_row.c"
7 -2 4 1 -3
```

The program runs `rebuild_row` on our example and prints the row. It finds the end 7 first, because slot 7 comes before slot 8, where −3 lives, so it prints the reverse of the row we started from. The brute force starts at −3 and prints −3 1 4 −2 7. Both are correct.

<SeeLink src="verify/see/neighbour_row.c" output="lc1743-out" label="Step through this in See" />

### Trace on our example {#lc1743-trace}

In the trace, the table has $M = 2 \cdot 5 + 1 = 11$ slots. A key's home slot is its remainder modulo 11, corrected for negatives: 4 goes to slot 4, 1 to slot 1, 7 to slot 7, −2 to $-2 + 11 = 9$ and −3 to $-3 + 11 = 8$. No two keys of the example share a home, so nothing has to probe.

The first pair, (4, −2), stores −2 as a neighbour of 4 in slot 4, and 4 as a neighbour of −2 in slot 9. The pair (1, 4) fills slot 1 and gives slot 4 a second neighbour, so slot 4 now holds the neighbours (−2, 1). The pair (−3, 1) fills slot 8 and gives slot 1 the neighbours (4, −3). The pair (−2, 7) fills slot 7 and gives slot 9 the neighbours (4, 7). Eight neighbour entries have been added, two for each of the four pairs.

The scan for an end looks at slot 1, which holds 2 neighbours, and slot 4, which holds 2 neighbours, and stops at slot 7, which holds only 1. So the row starts with 7, and `prev` is also 7.

The walk now takes four steps. The number 7 has the single neighbour −2, so the row continues with −2. The number −2 has the neighbours (4, 7), and `nb[0]` = 4 is not the previous number 7, so the next number is 4. The number 4 has the neighbours (−2, 1), and `nb[0]` = −2 is the previous number, so the walk takes `nb[1]` = 1. The number 1 has the neighbours (4, −3), and 4 is the previous number, so the walk takes −3. The row is 7 −2 4 1 −3.

<details><summary>Trace of the run</summary>

```text id="lc1743-trace" output-of="neighbour_row_trace.c"
pair (4, -2): 4 -> home 4, slot 4; -2 -> home 9, slot 9
  map (M=11): [4]4:(-2) [9]-2:(4)
pair (1, 4): 1 -> home 1, slot 1; 4 -> home 4, slot 4
  map (M=11): [1]1:(4) [4]4:(-2,1) [9]-2:(4)
pair (-3, 1): -3 -> home 8, slot 8; 1 -> home 1, slot 1
  map (M=11): [1]1:(4,-3) [4]4:(-2,1) [8]-3:(1) [9]-2:(4)
pair (-2, 7): -2 -> home 9, slot 9; 7 -> home 7, slot 7
  map (M=11): [1]1:(4,-3) [4]4:(-2,1) [7]7:(-2) [8]-3:(1) [9]-2:(4,7)
slot 1: 1 has 2 neighbours, not an end
slot 4: 4 has 2 neighbours, not an end
slot 7: 7 has 1 neighbour: an end, start here
out[0] = 7  (prev = 7)
cur 7 at slot 7, neighbours (-2): nb[0] = -2 is not prev 7, take it
out[1] = -2  (prev = 7)
cur -2 at slot 9, neighbours (4, 7): nb[0] = 4 is not prev 7, take it
out[2] = 4  (prev = -2)
cur 4 at slot 4, neighbours (-2, 1): nb[0] = -2 is prev, take nb[1] = 1
out[3] = 1  (prev = 4)
cur 1 at slot 1, neighbours (4, -3): nb[0] = 4 is prev, take nb[1] = -3
out[4] = -3  (prev = 1)
row: 7 -2 4 1 -3
```

</details>

### Cost and edge cases {#lc1743-cost}

**Time.** The loop that adds the pairs calls `add_nb` twice for each of the $n - 1$ pairs, and each call is one probe sequence. With the table never more than half full, a probe sequence takes a few comparisons on average, so this loop costs expected $O(n)$. The scan for an end visits at most $M = 2n + 1$ slots, which is $O(n)$. The walk makes $n - 1$ lookups of expected constant cost, so $O(n)$ again. The total is expected $O(n)$, compared with $O(n^2)$ for the brute force. If every key landed in one long run, the worst case would be $O(n^2)$, but a table half full keeps the runs short for ordinary inputs.

**Space.** The table has $2n + 1$ slots of four `int` values each, and the output has $n$ numbers, so the space is $O(n)$.

**Edge cases.**
- With $n = 2$ there is a single pair, such as (5, 9). Both numbers appear once, either one is an end, and the row is 5 9 or 9 5.
- The value 0 can be an end. With the pairs (3, 0) and (3, 8) the row is 0 3 8. A table that used key 0 to mean "empty" would never find this end, which is why `cnt` marks empty slots.
- Negative values need the correction in `slot_of`. Without it, `-3 % 11` would give a negative index.
- Keys may collide. With $n = 4$ the table has $M = 9$ slots, and the numbers 1, 10, 19 and 28 all have the home slot 1. They fill slots 1 to 4, and every lookup walks along that run. The rebuilt row for the pairs (10, 19), (28, 19) and (1, 10) is still correct: 28 19 10 1.

<Quiz id="q1" />

<Quiz id="q2" />

> [!NOTE] Interview corner
> **Say aloud.** "Each number is in one or two pairs, and a number in one pair is an end of the row. I keep a hash map from each number to its neighbours. The values can be negative and large, so a map fits better than an array. I start at an end and always step to the neighbour I did not come from. That is expected linear time and linear space."
>
> **Usual follow-ups.**
> - The numbers are exactly 0 to $n - 1$. Then a plain array of neighbour pairs replaces the hash map and every step is exact constant time.
> - The row is a circle. Then $n$ pairs are given and no number is an end. Start anywhere and stop after $n$ numbers.
> - The input may be inconsistent. A valid input has exactly two numbers that occur once, so count them.
> - Memory. A chained map from the [hashing chapter](/hashing) allocates a node for every key, while this table is one block.
>
> **Classic mistakes.**
> - Using key 0 or key −1 to mark an empty slot, although both can be real numbers.
> - Forgetting that `key % M` is negative for a negative key in C.
> - Taking `nb[0]` without comparing with `prev`, which walks back and forth between two numbers.
> - Starting the walk at a number that is not an end.
> - A table smaller than the number of distinct keys, which makes `slot_of` loop forever.

## Most palindromes from a shared pool of letters {#lc3035}

Practise it on LeetCode: 3035. Maximum Palindromes After Operations.

A list of $n$ words is made of lowercase letters. One operation picks any two positions, in the same word or in two different words, and swaps the two letters found there. Any number of operations is allowed. The task is to find the largest number of words that can be palindromes at the same time. A palindrome reads the same backwards, like "x", "cc" or "aba".

Our example has the five words abcd, ae, cf, x and bgb, and the answer is 4. The word x is already a palindrome. The word ae becomes aa and cf becomes cc. The word bgb becomes bdb, with the pair of b letters at the ends and the single d in the middle. The letters left over, b, e, f and g, stay in abcd. All five words cannot be palindromes at the same time.

### Brute force {#lc3035-brute}

Try every subset of the words, which makes $2^n$ subsets, and for each one actually build the palindromes from the pool of letters. For every mirrored pair of positions in a chosen word, take two copies of the letter that has the most copies left. Then give each odd-length chosen word one leftover letter for its middle. The largest subset that can be built is the answer.

For our five words there are $2^5 = 32$ subsets, which is easy. With $n = 20$ words it is already over a million subsets, each costing a pass over its letters, and with $n = 1000$ words the method is hopeless.

<details><summary>Brute force program</summary>

```c title="pool_palins_brute.c"
#include <stdio.h>
#include <string.h>

/* Brute force: try every subset of the words (2^n of them) and
   really build the palindromes from the pool: for every pair of
   mirrored positions take 2 copies of the letter we have most of,
   then fill each middle letter with any letter left. The biggest
   subset that can be built is the answer. O(2^n * total letters). */
static int can_build(const char *words[], int n, int mask)
{
    int cnt[26] = {0}, i, c, p, singles = 0, left = 0;
    for (i = 0; i < n; i++)
        for (c = 0; words[i][c] != '\0'; c++)
            cnt[words[i][c] - 'a']++;
    for (i = 0; i < n; i++) {
        int len;
        if (!((mask >> i) & 1))
            continue;
        len = (int)strlen(words[i]);
        for (p = 0; p < len / 2; p++) {     /* a mirrored pair */
            int best = 0;
            for (c = 1; c < 26; c++)
                if (cnt[c] > cnt[best])
                    best = c;
            if (cnt[best] < 2)
                return 0;                   /* no pair left */
            cnt[best] -= 2;
        }
        singles += len % 2;
    }
    for (c = 0; c < 26; c++)
        left += cnt[c];
    return singles <= left;                 /* middles */
}

int max_palindromes_brute(const char *words[], int n)
{
    int mask, best = 0;
    for (mask = 0; mask < (1 << n); mask++) {
        int i, k = 0;
        for (i = 0; i < n; i++)
            k += (mask >> i) & 1;
        if (k > best && can_build(words, n, mask))
            best = k;
    }
    return best;
}

int main(void)
{
    const char *w[] = {"abcd", "ae", "cf", "x", "bgb"};
    printf("%d palindromes\n", max_palindromes_brute(w, 5));
    return 0;
}
```

```text output-of="pool_palins_brute.c"
4 palindromes
```

</details>

### The key observation {#lc3035-idea}

Because any two letters can be swapped, the letters of all the words form one shared pool, and the word that holds a letter does not matter. A palindrome of length $L$ needs $\lfloor L/2 \rfloor$ matching pairs of letters. If $L$ is odd it also needs one single letter for its middle, and that letter can be anything.

The pool of our example is a a b b b c c d e f g x, which is 12 letters. Its pairs are aa, bb and cc, so the pool has 3 pairs. The five words together would need $2 + 1 + 1 + 0 + 1 = 5$ pairs, which is more than the pool has.

The middle letters never cause trouble. The chosen words together hold at most all the letters of the pool, and once their pairs are placed, the letters that remain are at least as many as the odd words that need a middle letter. So the whole question is how many words the pairs can pay for.

A shorter word costs no more than a longer one, so the pairs should go to the shortest words first. If an answer used a longer word while a shorter word was left out, swapping the two keeps the cost the same or lower and keeps the same number of words. This is the exchange argument, and it shows that the greedy order is optimal.

### The solution in C {#lc3035-code}

The letters are lowercase, so the array `cnt` of 26 counters acts as the hash map: the letter minus `'a'` is its own index, as in [direct addressing](/hashing#direct-addressing). The first loop records the length of each word and counts every letter of every word. The second loop adds up `cnt[c] / 2` over the letters, which is the number of pairs in the pool. The helper `cmp_int` and the constant `MAXW` are in the Full program box below.

```c id="lc3035-core"
/* n words of small letters. Any two letters, in
   any words, may be swapped as often as we like.
   Returns the largest number of words that can
   be palindromes at the same time. */
int max_palindromes(const char *words[], int n)
{
    int cnt[26] = {0}, len[MAXW];
    int pairs = 0, made = 0, i, c;
    for (i = 0; i < n; i++) {
        const char *w = words[i];
        len[i] = (int)strlen(w);
        for (c = 0; w[c] != '\0'; c++)
            cnt[w[c] - 'a']++;
    }
    for (c = 0; c < 26; c++)
        pairs += cnt[c] / 2;    /* the shared pool */
    qsort(len, (size_t)n, sizeof len[0], cmp_int);
    for (i = 0; i < n; i++) {   /* shortest first */
        if (pairs < len[i] / 2)
            break;
        pairs -= len[i] / 2;
        made++;
    }
    return made;
}
```

<details><summary>Full program</summary>

```c title="pool_palins.c"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAXW 1000

static int cmp_int(const void *x, const void *y)
{
    int a = *(const int *)x, b = *(const int *)y;
    return (a > b) - (a < b);
}

/* n words of small letters. Any two letters, in
   any words, may be swapped as often as we like.
   Returns the largest number of words that can
   be palindromes at the same time. */
int max_palindromes(const char *words[], int n)
{
    int cnt[26] = {0}, len[MAXW];
    int pairs = 0, made = 0, i, c;
    for (i = 0; i < n; i++) {
        const char *w = words[i];
        len[i] = (int)strlen(w);
        for (c = 0; w[c] != '\0'; c++)
            cnt[w[c] - 'a']++;
    }
    for (c = 0; c < 26; c++)
        pairs += cnt[c] / 2;    /* the shared pool */
    qsort(len, (size_t)n, sizeof len[0], cmp_int);
    for (i = 0; i < n; i++) {   /* shortest first */
        if (pairs < len[i] / 2)
            break;
        pairs -= len[i] / 2;
        made++;
    }
    return made;
}

int main(void)
{
    const char *w[] = {"abcd", "ae", "cf", "x", "bgb"};
    printf("%d palindromes\n", max_palindromes(w, 5));
    return 0;
}
```

</details>

```text id="lc3035-out" output-of="pool_palins.c"
4 palindromes
```

The program runs the function on our example and prints the answer, which is 4, the same number the brute force prints.

<SeeLink src="verify/see/pool_palins.c" output="lc3035-out" label="Step through this in See" />

### Trace on our example {#lc3035-trace}

The five words have the lengths 4, 2, 2, 1 and 3. The letter counts are a = 2, b = 3, c = 2, and one copy each of d, e, f, g and x. That gives 1 pair of a, 1 pair of b (the third b has no partner) and 1 pair of c, so `pairs` is 3.

The sorted lengths are 1, 2, 2, 3 and 4. The word of length 1 costs 0 pairs, so it is taken and `made` becomes 1, with 3 pairs left. The first word of length 2 costs 1 pair, leaving 2 pairs and making 2 words. The second word of length 2 costs 1 pair, leaving 1 pair and making 3 words. The word of length 3 costs $\lfloor 3/2 \rfloor = 1$ pair, leaving 0 pairs and making 4 words. The word of length 4 needs 2 pairs and only 0 are left, so the loop stops with the answer 4.

<details><summary>Trace of the run</summary>

```text id="lc3035-trace" output-of="pool_palins_trace.c"
word 0 "abcd": len 4
word 1 "ae": len 2
word 2 "cf": len 2
word 3 "x": len 1
word 4 "bgb": len 3
counts: a=2 b=3 c=2 d=1 e=1 f=1 g=1 x=1
letter a: 2 copies -> 1 pair(s)
letter b: 3 copies -> 1 pair(s)
letter c: 2 copies -> 1 pair(s)
pairs = 3
sorted lengths: 1 2 2 3 4
len 1 needs 0 pair(s): take, pairs left 3, made = 1
len 2 needs 1 pair(s): take, pairs left 2, made = 2
len 2 needs 1 pair(s): take, pairs left 1, made = 3
len 3 needs 1 pair(s): take, pairs left 0, made = 4
len 4 needs 2 pair(s), only 0 left: stop
answer 4
4 palindromes
```

</details>

### Cost and edge cases {#lc3035-cost}

**Time.** Counting the letters visits every letter of every word once. With at most 1000 words of at most 100 letters, that is at most $10^5$ letters. Adding the pairs takes 26 steps. Sorting the $n$ lengths costs $O(n \log n)$, and the greedy pass is one loop over the $n$ lengths. The total is $O(L + n \log n)$ where $L$ is the number of letters, compared with $O(2^n)$ for the brute force. **Space.** The 26 counters and the array of $n$ lengths give $O(n)$.

**Edge cases.**
- A one-letter word costs 0 pairs and is always a palindrome. The list "x" gives the answer 1.
- The list "ab" has no pair in its pool, so the answer is 0. The list "ab ba" has the pool a a b b with 2 pairs, and both words are made, so the answer is 2.
- Different letters give no pairs. The words "abc" and "def" have six different letters, so the answer is 0.
- One letter only. The words zz, zzz, zzzz and z hold 10 copies of z, which is 5 pairs. They need $1 + 1 + 2 + 0 = 4$ pairs, so all 4 words are made.
- An empty list gives 0.
- Taking the longest word first gives wrong answers. For abcd, ae, cf and x the pool has 2 pairs. Spending both on abcd and then adding x gives 2 words, while the shortest-first order takes x, ae and cf for 3 words.

<Quiz id="q3" />

<Quiz id="q4" />

> [!NOTE] Interview corner
> **Say aloud.** "All the letters form one pool. A palindrome of length $L$ costs $\lfloor L/2 \rfloor$ pairs, and its middle letter is free. I count the pairs in the pool, sort the word lengths and pay for the shortest words first until the pairs run out. That is linear in the number of letters plus a sort of the lengths."
>
> **Usual follow-ups.**
> - Why can the middle letter never fail. The letters left after placing the pairs of the chosen words are at least the number of odd chosen words, because the chosen words are a part of the pool.
> - Why shortest first. The exchange argument above.
> - Swaps allowed only inside each word. Then each word is separate, and a word can be a palindrome exactly when at most one letter has an odd count.
> - Capital letters or digits. Use a larger counter array, or a real hash map from character to count.
>
> **Classic mistakes.**
> - Counting pairs inside each word instead of in the pooled counts.
> - Charging $\lceil L/2 \rceil$ pairs for an odd word, which pays for the middle letter. Integer division `len / 2` is the correct cost.
> - Taking the words in the order given. On our example that returns 2 instead of 4.
> - Returning the number of words that are already palindromes.

## What the two problems share {#shared}

Both solutions turn a question about the whole input into a question about one key. The row problem asks which numbers stand next to a number, and the map answers in one lookup, so the quadratic scans disappear. The palindrome problem asks how many pairs of letters exist, and the 26 counters answer after one pass over the letters. In both problems the map is a counter or a small list for each key, and the rest of the solution is a short loop over it.

The two problems also show that the kind of table follows the keys. Numbers that can be negative or large need a hash table with a home-slot computation, and this table needs a way to mark an empty slot that no key can imitate. Letters from a fixed alphabet need only an array.

As a last exercise, change the palindrome program so that it also prints how many words could be made if only swaps inside a word were allowed. For each word, count its letters and check that at most one letter has an odd count. Test it on the five words of the example.

<Quiz id="q5" />
