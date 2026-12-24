---
title: "DP Strings and Sequences 1: Longest Rising Subsequence and Longest Word Chain"
slug: "dp-strings-and-sequences-problems-1"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two dynamic programming problems on sequences: the longest strictly rising run that can be picked from a row of numbers, and the longest chain of words in which each word is the previous one with one letter inserted. Both build a table of the best answer that ends at each position."
tags: [data-structures, algorithms, interview-problems, dp-strings-and-sequences, c]
series: "Data Structures and Algorithms"
series_order: 164
teaches: [lc300-longest-increasing-subsequence, lc1048-longest-string-chain]
mentions: [longest-common-subsequence, matrix-chain-multiplication]
prerequisites: [dynamic-programming-patterns]
merged_from: []
---

A dynamic programming answer is a table of small questions in which every cell is computed from cells that are already filled. The chapter on [dynamic programming patterns](/dynamic-programming-patterns#lcs) filled such tables for two strings, with one cell for every pair of prefixes. The [longest increasing subsequence](/dynamic-programming#lis) section of the dynamic programming chapter used a different state for a single row of numbers: the best run that ends exactly at position $i$. This chapter opens the group of problems on strings and sequences with two problems that use the second kind of state. The first finds the longest rising run in a row of numbers. The second finds the longest chain of words in which every word is the previous word with one letter added.

## How to recognise this pattern {#recognise}

These signs in a problem statement point to dynamic programming on a sequence or on two strings.

- The input is one sequence or two strings, and the question asks for a subsequence, which keeps the order of the chosen elements and skips the rest, or asks for the longest, the fewest or the number of ways.
- The answer for the whole input is built from answers for shorter pieces. For one sequence the piece is a prefix, or "the best choice that ends at position $i$". For two strings the piece is a pair of prefixes.
- The last element decides how a cell is built: compare `a[i]` with an earlier `a[j]`, or compare the last letters of two prefixes.
- The brute force tries every subset of the positions, which is two to the power $n$ choices, and asks the same question about the same prefix again and again.

A contiguous subarray or substring points elsewhere, usually to a sliding window. A question about choosing numbers whose sum hits a target, with the order irrelevant, is a knapsack problem. The state of a subsequence problem remembers a position, because the order of the elements matters.

## The longest rising run {#lc300}

Practise it on LeetCode: 300. Longest Increasing Subsequence.

Given a row of $n$ integers, find the length of the longest strictly increasing subsequence. A subsequence keeps some of the numbers in their original order and skips the others. Strictly increasing means every chosen number is larger than the one chosen before it.

Our example is the row 5, 2, 8, 6, 3, 7, 9, 1 with $n = 8$. Choosing 2, 3, 7, 9 gives a rising run of length 4, and so does 5, 6, 7, 9. No run of length 5 exists, so the answer is 4.

### Brute force {#lc300-brute}

Every position is either chosen or skipped, so there are $2^n$ choices to examine. For each choice the program checks that the chosen numbers rise, which takes up to $n$ comparisons. For our row of $n = 8$ there are 256 choices, which is easy, but for $n = 20$ there are more than a million and each position added doubles the work.

<details><summary>Brute force program</summary>

```c title="lis_brute.c"
#include <stdio.h>

/* Brute force: try every subset of the positions
   (2 to the power n of them, n <= 20), keep the
   ones that increase, remember the biggest. */
int lis_brute(const int a[], int n)
{
    unsigned long mask;
    int best = 0, i, last, count, ok;
    for (mask = 0; mask < (1UL << n); mask++) {
        ok = 1;
        count = 0;
        last = 0;
        for (i = 0; i < n && ok; i++)
            if (mask >> i & 1UL) {
                if (count > 0 && a[i] <= last)
                    ok = 0;
                last = a[i];
                count++;
            }
        if (ok && count > best)
            best = count;
    }
    return best;
}

int main(void)
{
    int a[] = {5, 2, 8, 6, 3, 7, 9, 1};
    printf("%d\n", lis_brute(a, 8));
    return 0;
}
```

```text output-of="lis_brute.c"
4
```

</details>

### The key observation {#lc300-idea}

A run is extended by its last number, so the useful question concerns where a run ends. Let `len[i]` be the length of the longest rising run that ends exactly at `a[i]`. A run that ends at `a[i]` is either `a[i]` alone, with length 1, or a run that ends at some earlier `a[j]` with `a[j] < a[i]` followed by `a[i]`. Hence

$$\text{len}[i] = 1 + \max\{\text{len}[j] : j < i,\ a[j] < a[i]\}$$

where the maximum over an empty set counts as 0. Every `len[j]` with $j < i$ is already known when `len[i]` is computed. The answer is the largest entry of the whole table, because the best run may end anywhere. The last entry alone is not enough: a table that stores only the best run among the first $i$ numbers has no recurrence, since whether `a[i]` can extend a run depends on that run's last number, and the stored length does not say what it is.

### The solution in C {#lc300-code}

The function keeps the table in the array `len`. The outer loop visits each position `i` and starts `len[i]` at 1, which is the run consisting of `a[i]` alone. The inner loop looks at every earlier position `j`. When `a[j] < a[i]` the run ending at `a[j]` can be extended by `a[i]`, and when this beats the current value the program stores `len[j] + 1`. After the inner loop `len[i]` is final, and the variable `best` keeps the largest value seen so far. The constant `MAXN` only sets the size of the table.

```c title="lis.c"
#include <stdio.h>

#define MAXN 64

/* Length of the longest strictly increasing
   subsequence. len[i] = longest one that ends
   exactly at a[i]. */
int lis(const int a[], int n)
{
    int len[MAXN], i, j, best = 0;
    for (i = 0; i < n; i++) {
        len[i] = 1;
        for (j = 0; j < i; j++)
            if (a[j] < a[i] && len[j] + 1 > len[i])
                len[i] = len[j] + 1;
        if (len[i] > best)
            best = len[i];
    }
    return best;
}

int main(void)
{
    int a[] = {5, 2, 8, 6, 3, 7, 9, 1};
    printf("%d\n", lis(a, 8));
    return 0;
}
```

```text id="lc300-out" output-of="lis.c"
4
```

<SeeLink src="verify/see/lis.c" output="lc300-out" label="Step through this in See" />

### Trace on our example {#lc300-trace}

The trace shows every comparison. For `i = 0` there is no earlier number, so `len[0]` is 1. For `i = 1`, the number 2 has only the larger 5 before it, so `len[1]` is 1. The number 8 at `i = 2` can follow 5 or 2, both with run length 1, so `len[2]` is 2. The 6 at `i = 3` can follow 5 or 2 but not the 8, so `len[3]` is 2, and the 3 at `i = 4` can follow only the 2, so `len[4]` is 2.

The number 7 at `i = 5` is the first with a longer predecessor. The 5, 2, 6 and 3 are all smaller than 7, and the largest `len` among them is 2, at the 6 and the 3, so `len[5]` is 3. The 8 is not smaller than 7 and is skipped. The number 9 at `i = 6` has every earlier number below it, and the best predecessor is the 7 with run length 3, so `len[6]` is 4. The last number, 1, has nothing smaller before it, so `len[7]` is 1.

The final row is 1, 1, 2, 2, 2, 3, 4, 1 and the largest entry is 4. To read a run back, follow the predecessor that gave each maximum: the 9 came from the 7, the 7 from the 6 and the 6 from the 5, which gives the run 5, 6, 7, 9. The last entry is 1, which shows why the answer must be the largest entry.

<details><summary>Trace of the run</summary>

```text id="lc300-trace" output-of="lis_trace.c"
i = 0, a[i] = 5, len[i] = 1
  len[0] = 1, best = 1
i = 1, a[i] = 2, len[i] = 1
  j = 0, a[j] = 5, len[j] = 1: 5 is not below 2, skip
  len[1] = 1, best = 1
i = 2, a[i] = 8, len[i] = 1
  j = 0, a[j] = 5, len[j] = 1: 5 < 8 and 2 > old, len[i] = 2
  j = 1, a[j] = 2, len[j] = 1: 1 + 1 does not beat len[i] = 2, skip
  len[2] = 2, best = 2
i = 3, a[i] = 6, len[i] = 1
  j = 0, a[j] = 5, len[j] = 1: 5 < 6 and 2 > old, len[i] = 2
  j = 1, a[j] = 2, len[j] = 1: 1 + 1 does not beat len[i] = 2, skip
  j = 2, a[j] = 8, len[j] = 2: 8 is not below 6, skip
  len[3] = 2, best = 2
i = 4, a[i] = 3, len[i] = 1
  j = 0, a[j] = 5, len[j] = 1: 5 is not below 3, skip
  j = 1, a[j] = 2, len[j] = 1: 2 < 3 and 2 > old, len[i] = 2
  j = 2, a[j] = 8, len[j] = 2: 8 is not below 3, skip
  j = 3, a[j] = 6, len[j] = 2: 6 is not below 3, skip
  len[4] = 2, best = 2
i = 5, a[i] = 7, len[i] = 1
  j = 0, a[j] = 5, len[j] = 1: 5 < 7 and 2 > old, len[i] = 2
  j = 1, a[j] = 2, len[j] = 1: 1 + 1 does not beat len[i] = 2, skip
  j = 2, a[j] = 8, len[j] = 2: 8 is not below 7, skip
  j = 3, a[j] = 6, len[j] = 2: 6 < 7 and 3 > old, len[i] = 3
  j = 4, a[j] = 3, len[j] = 2: 2 + 1 does not beat len[i] = 3, skip
  len[5] = 3, best = 3
i = 6, a[i] = 9, len[i] = 1
  j = 0, a[j] = 5, len[j] = 1: 5 < 9 and 2 > old, len[i] = 2
  j = 1, a[j] = 2, len[j] = 1: 1 + 1 does not beat len[i] = 2, skip
  j = 2, a[j] = 8, len[j] = 2: 8 < 9 and 3 > old, len[i] = 3
  j = 3, a[j] = 6, len[j] = 2: 2 + 1 does not beat len[i] = 3, skip
  j = 4, a[j] = 3, len[j] = 2: 2 + 1 does not beat len[i] = 3, skip
  j = 5, a[j] = 7, len[j] = 3: 7 < 9 and 4 > old, len[i] = 4
  len[6] = 4, best = 4
i = 7, a[i] = 1, len[i] = 1
  j = 0, a[j] = 5, len[j] = 1: 5 is not below 1, skip
  j = 1, a[j] = 2, len[j] = 1: 2 is not below 1, skip
  j = 2, a[j] = 8, len[j] = 2: 8 is not below 1, skip
  j = 3, a[j] = 6, len[j] = 2: 6 is not below 1, skip
  j = 4, a[j] = 3, len[j] = 2: 3 is not below 1, skip
  j = 5, a[j] = 7, len[j] = 3: 7 is not below 1, skip
  j = 6, a[j] = 9, len[j] = 4: 9 is not below 1, skip
  len[7] = 1, best = 4
len: 1 1 2 2 2 3 4 1
answer 4
```

</details>

### Cost and edge cases {#lc300-cost}

The outer loop runs $n$ times and the inner loop for position $i$ runs $i$ times, so the program makes $0 + 1 + \dots + (n - 1) = n(n - 1)/2$ comparisons of `a[j]` with `a[i]`. For $n = 8$ that is 28, which is the number of `j =` lines in the trace. The time is $\Theta(n^2)$ and the extra space is the table, $\Theta(n)$. The $2^n$ of the brute force has become a quadratic count because each of the $n$ questions "what is the best run ending here" is answered once and reused. A faster method with a sorted array of run ends and a binary search brings the time down to $\Theta(n \log n)$; it is described in the [dynamic programming chapter](/dynamic-programming#lis).

Edge cases follow from the loops.

- Empty row: neither loop runs and the answer stays 0.
- One number: `len[0]` is 1 and the answer is 1.
- Equal numbers: the test is strict, so the row 4, 4, 4, 4 gives 1. The test `a[j] <= a[i]` would answer a different question, the longest non-decreasing run, and give 4.
- A strictly decreasing row such as 9, 7, 5, 3, 1 gives 1, and an increasing row 1, 2, 3, 4, 5 gives 5.
- Negative numbers need no special handling, since only comparisons are used. The row $-3$, $-3$, $-2$, $-5$, 0, $-1$ gives 3.
- The length of a run is at most $n$, so there is no overflow. The table has room for 64 numbers, and a longer row needs a larger `MAXN`.

> [!NOTE] Interview corner
> **What to say aloud.** "A brute force tries every subset, which is $2^n$. I define `len[i]` as the longest rising run that ends at `a[i]`. It is 1 plus the best `len[j]` over earlier smaller numbers, or 1 if there are none. The answer is the maximum of the table. That is two nested loops, $O(n^2)$ time and $O(n)$ space."
>
> **Usual follow-ups.** Return the run itself, by storing the index of the best predecessor for every position and walking back from the position with the largest `len`. Reach $O(n \log n)$ with the array of smallest run ends and a binary search. Count the runs of the longest length, which keeps a second table of counts. Ask for non-decreasing runs, which changes the strict test. Ask for the fewest numbers to delete to make the row increasing, which is $n$ minus the answer.
>
> **Classic mistakes.** Returning `len[n - 1]` instead of the maximum. Starting `len[i]` at 0 instead of 1. Using `<=` when the problem says strictly increasing. Confusing a subsequence with a contiguous subarray. Treating the array of run ends in the faster method as the run itself.

<Quiz id="q1" />

<Quiz id="q2" />

## Growing a word one letter at a time {#lc1048}

Practise it on LeetCode: 1048. Longest String Chain.

You are given a list of different words made of lowercase letters. A chain is a sequence of words from the list in which every word is the previous word with exactly one extra letter inserted somewhere. The old letters keep their order, and the new letter may go at the front, at the end or in between. A single word is a chain of length 1. Find the length of the longest chain.

Our example has 9 words in this order: cart, at, dog, chart, a, cat, art, chat, carts. The answer is 5. One longest chain is a, at, art, cart, carts. Other chains of length 5 are a, at, cat, cart, chart and a, at, cat, chat, chart. The word dog is in no chain longer than 1. A tempting chain is at, art, chart, but going from art to chart inserts two letters, c and h, so a step of that kind is not allowed.

### Brute force {#lc1048-brute}

Write a test `one_more(a, b)` that decides whether `b` is `a` with one letter inserted, and use it to extend chains recursively: from each word try every word in the list that is exactly one letter longer. The test walks both words with two fingers. Equal letters advance both fingers, and the first mismatch skips one letter of `b`; a second mismatch fails.

The pair test alone costs about $n^2 L$ letter comparisons for $n$ words of up to $L$ letters. The recursion adds a worse problem. It has no memory, so the longest chain from a word is recomputed for every chain that reaches that word, and the number of chains grows exponentially with their length. The pair test is also wasteful in itself, since a word of $L$ letters has at most $L$ possible predecessors and the program inspects all $n$ words to find them.

<details><summary>Brute force program</summary>

```c title="word_chain_brute.c"
#include <stdio.h>
#include <string.h>

/* Brute force. Is b the word a with exactly one more
   letter inserted somewhere? Walk both words; one
   letter of b may be skipped. */
static int one_more(const char *a, const char *b)
{
    int i = 0, j = 0, skipped = 0;
    if (strlen(b) != strlen(a) + 1)
        return 0;
    while (a[i] != '\0') {
        if (a[i] == b[j]) {
            i++;
            j++;
        } else if (skipped) {
            return 0;
        } else {
            skipped = 1;
            j++;
        }
    }
    return 1;
}

/* Longest chain that starts at word i: try every
   word that is one letter longer. No memory, so the
   same word is explored again and again. */
static int from(const char *w[], int n, int i)
{
    int best = 1, j, c;
    for (j = 0; j < n; j++)
        if (one_more(w[i], w[j])) {
            c = 1 + from(w, n, j);
            if (c > best)
                best = c;
        }
    return best;
}

int word_chain_brute(const char *w[], int n)
{
    int i, best = 0, c;
    for (i = 0; i < n; i++) {
        c = from(w, n, i);
        if (c > best)
            best = c;
    }
    return best;
}

int main(void)
{
    const char *words[] = {"cart", "at", "dog", "chart", "a",
                           "cat", "art", "chat", "carts"};
    printf("%d\n", word_chain_brute(words, 9));
    return 0;
}
```

```text output-of="word_chain_brute.c"
5
```

</details>

### The key observation {#lc1048-idea}

Sort the words by length, shortest first. In a chain every word is one letter longer than the word before it, so when the loop reaches a word, every word that could come before it has already been handled. A predecessor of $w$ is $w$ with one letter removed, and there are only as many candidates as $w$ has letters. The program removes each letter in turn and looks the candidate up in the sorted list. Then

$$\text{best}[w] = 1 + \max \text{ of best[candidate] over the candidates that are words}$$

and best is 1 when no candidate is a word. This is the rising-run idea again: `best[i]` is the longest chain that ends at word `i`, and "may come before" means "is this word with one letter removed". The answer is the largest `best`, since a longest chain can end at any word.

### The solution in C {#lc1048-code}

The solution has three parts: the comparator `by_len` that orders words by length and then alphabetically, the function `find` that looks a candidate up, and `word_chain` itself. The helpers are in the full program below the second block. The comparator returns a negative number, zero or a positive number as `qsort` expects, and it makes shorter words come first. The function `find` is the closed-range loop of the [binary search chapter](/binary-search#algorithm), with the comparator in place of the plain comparison, and it returns the index of the word or $-1$.

The first block of `word_chain` prepares the work. It copies the pointers into a local array `w`, so the caller's array is not reordered, and sorts the copy with `qsort`.

```c id="lc1048-core"
/* Longest chain in which every word is the previous
   word with one letter inserted somewhere.
   best[i] = longest chain that ends at word i. */
int word_chain(const char *words[], int n)
{
    const char *w[MAXW];
    int best[MAXW], i, p, j, len, answer = 0;
    char cand[MAXL + 1];
    for (i = 0; i < n; i++)
        w[i] = words[i];
    qsort(w, (size_t)n, sizeof w[0], by_len);
```

The second block is the dynamic programming loop. Each word starts with `best[i]` equal to 1. For every position `p` in the word, `memcpy` copies the letters before `p` into `cand`, and `strcpy` appends the letters after `p`, including the end mark, because `w[i] + p + 1` skips exactly the letter at `p`. The call to `find` looks the candidate up. A found candidate sits at an index below `i`, because it is shorter, so its `best` is already final, and `best[i]` becomes the larger of its old value and `best[j] + 1`. The variable `answer` keeps the largest value.

```c id="lc1048-core2"
    for (i = 0; i < n; i++) {
        best[i] = 1;
        len = (int)strlen(w[i]);
        for (p = 0; p < len; p++) {
            memcpy(cand, w[i], (size_t)p);
            strcpy(cand + p, w[i] + p + 1);
            j = find(w, n, cand);
            if (j >= 0 && best[j] + 1 > best[i])
                best[i] = best[j] + 1;
        }
        if (best[i] > answer)
            answer = best[i];
    }
    return answer;
}
```

<details><summary>Full program</summary>

```c title="word_chain.c"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAXW 64
#define MAXL 16

/* Sorting rule: shorter words first, and words of
   one length in dictionary order. */
static int by_len(const void *p, const void *q)
{
    const char *a = *(const char *const *)p;
    const char *b = *(const char *const *)q;
    int la = (int)strlen(a), lb = (int)strlen(b);
    if (la != lb)
        return la - lb;
    return strcmp(a, b);
}

/* Binary search for s in the sorted array w:
   its position, or -1 when s is not a word. */
static int find(const char *w[], int n,
                const char *s)
{
    int lo = 0, hi = n - 1, mid, c;
    while (lo <= hi) {
        mid = (lo + hi) / 2;
        c = by_len(&w[mid], &s);
        if (c == 0)
            return mid;
        if (c < 0)
            lo = mid + 1;
        else
            hi = mid - 1;
    }
    return -1;
}

/* Longest chain in which every word is the previous
   word with one letter inserted somewhere.
   best[i] = longest chain that ends at word i. */
int word_chain(const char *words[], int n)
{
    const char *w[MAXW];
    int best[MAXW], i, p, j, len, answer = 0;
    char cand[MAXL + 1];
    for (i = 0; i < n; i++)
        w[i] = words[i];
    qsort(w, (size_t)n, sizeof w[0], by_len);
    for (i = 0; i < n; i++) {
        best[i] = 1;
        len = (int)strlen(w[i]);
        for (p = 0; p < len; p++) {
            memcpy(cand, w[i], (size_t)p);
            strcpy(cand + p, w[i] + p + 1);
            j = find(w, n, cand);
            if (j >= 0 && best[j] + 1 > best[i])
                best[i] = best[j] + 1;
        }
        if (best[i] > answer)
            answer = best[i];
    }
    return answer;
}

int main(void)
{
    const char *words[] = {"cart", "at", "dog", "chart", "a",
                           "cat", "art", "chat", "carts"};
    printf("%d\n", word_chain(words, 9));
    return 0;
}
```

</details>

```text id="lc1048-out" output-of="word_chain.c"
5
```

<SeeLink src="verify/see/word_chain.c" output="lc1048-out" label="Step through this in See" />

### Trace on our example {#lc1048-trace}

The sorted list is a, at, art, cat, dog, cart, chat, carts, chart. The loop fills the table from left to right.

The word a has one candidate, the empty word, which is not in the list, so its `best` is 1. For at the candidate "t" is missing and the candidate "a" is word 0 with `best` 1, so `best` is 2. For art, dropping the letter r gives "at" with `best` 2, which makes `best` 3, and the other two candidates are missing. For cat, dropping the letter c gives "at", so `best` is also 3. The word dog is the decoy: all three of its candidates are missing and `best` stays 1.

The word cart has two hits. Dropping the c gives art with `best` 3, so `best[cart]` becomes 4. Dropping the r gives cat, also with `best` 3, and 3 + 1 does not beat the current 4, so nothing changes. The word chat has one hit, cat, so its `best` is 4. For carts only the last letter gives a word, cart with `best` 4, so `best` is 5. For chart, cart gives 5 and chat does not beat it.

The final row is 1, 2, 3, 3, 1, 4, 4, 5, 5 for the words in sorted order, and the answer is 5. Reading back from carts through the predecessor that gave each value gives carts, cart, art, at, a. In total the loop made 30 lookups, one for each letter of the 9 words.

<details><summary>Trace of the run</summary>

```text id="lc1048-trace" output-of="word_chain_trace.c"
sorted: a at art cat dog cart chat carts chart
i = 0, word a (1 letters), best[i] = 1
  drop letter 0 (a): "" is not a word
  best[0] = 1, answer = 1
i = 1, word at (2 letters), best[i] = 1
  drop letter 0 (a): "t" is not a word
  drop letter 1 (t): "a" is word 0, best[0] = 1, so best[i] = 2
  best[1] = 2, answer = 2
i = 2, word art (3 letters), best[i] = 1
  drop letter 0 (a): "rt" is not a word
  drop letter 1 (r): "at" is word 1, best[1] = 2, so best[i] = 3
  drop letter 2 (t): "ar" is not a word
  best[2] = 3, answer = 3
i = 3, word cat (3 letters), best[i] = 1
  drop letter 0 (c): "at" is word 1, best[1] = 2, so best[i] = 3
  drop letter 1 (a): "ct" is not a word
  drop letter 2 (t): "ca" is not a word
  best[3] = 3, answer = 3
i = 4, word dog (3 letters), best[i] = 1
  drop letter 0 (d): "og" is not a word
  drop letter 1 (o): "dg" is not a word
  drop letter 2 (g): "do" is not a word
  best[4] = 1, answer = 3
i = 5, word cart (4 letters), best[i] = 1
  drop letter 0 (c): "art" is word 2, best[2] = 3, so best[i] = 4
  drop letter 1 (a): "crt" is not a word
  drop letter 2 (r): "cat" is word 3, best[3] + 1 = 4 does not beat 4
  drop letter 3 (t): "car" is not a word
  best[5] = 4, answer = 4
i = 6, word chat (4 letters), best[i] = 1
  drop letter 0 (c): "hat" is not a word
  drop letter 1 (h): "cat" is word 3, best[3] = 3, so best[i] = 4
  drop letter 2 (a): "cht" is not a word
  drop letter 3 (t): "cha" is not a word
  best[6] = 4, answer = 4
i = 7, word carts (5 letters), best[i] = 1
  drop letter 0 (c): "arts" is not a word
  drop letter 1 (a): "crts" is not a word
  drop letter 2 (r): "cats" is not a word
  drop letter 3 (t): "cars" is not a word
  drop letter 4 (s): "cart" is word 5, best[5] = 4, so best[i] = 5
  best[7] = 5, answer = 5
i = 8, word chart (5 letters), best[i] = 1
  drop letter 0 (c): "hart" is not a word
  drop letter 1 (h): "cart" is word 5, best[5] = 4, so best[i] = 5
  drop letter 2 (a): "chrt" is not a word
  drop letter 3 (r): "chat" is word 6, best[6] + 1 = 5 does not beat 5
  drop letter 4 (t): "char" is not a word
  best[8] = 5, answer = 5
best: a=1 at=2 art=3 cat=3 dog=1 cart=4 chat=4 carts=5 chart=5
one longest chain, read back from carts: carts cart art at a
answer 5
```

</details>

<Quiz id="q3" />

### Cost and edge cases {#lc1048-cost}

Let $n$ be the number of words and $L$ the length of the longest word. Sorting takes $O(n \log n)$ comparisons, each of up to $L$ letters, so $O(nL \log n)$. The loop visits $n$ words and removes each of up to $L$ letters. Building a candidate costs $O(L)$, and the binary search makes $O(\log n)$ comparisons of up to $L$ letters each, so one lookup costs $O(L \log n)$. The total is $O(n L^2 \log n)$. With a hash table keyed by the whole word a lookup costs $O(L)$ on average and the loop takes $O(nL^2)$; the [hashing chapter](/hashing) describes such tables. The extra space is the copy `w`, the table `best` and one candidate string, which is $O(n + L)$.

Edge cases.

- No words: the loop does not run and the answer is 0.
- One word, or words that all have the same length: nothing can grow, so the answer is 1.
- Words given longest first, such as abcd, abc, ab, a: the sort puts them in order and the answer is 4.
- The words ab and abcd: the answer is 1, because two letters are inserted at once.
- The words x, y, xy, xyz, zxy: the answer is 3. The chain x, xy, xyz is one, and x, xy, zxy is another, because the new letter may go anywhere.
- The code assumes different words. With a duplicate, both copies get the same `best`, which is harmless here, but an interviewer should hear that duplicates would be removed first.
- The arrays hold at most 64 words of at most 16 letters, so larger input needs larger constants. The answer never exceeds $n$, so overflow cannot occur.

> [!NOTE] Interview corner
> **What to say aloud.** "Chains only grow by one letter, so I sort by length. For each word I remove each letter in turn and look the result up. `best[w]` is 1 plus the best predecessor, and the answer is the maximum. That is $O(nL^2 \log n)$ with binary search, or $O(nL^2)$ with a hash table."
>
> **Usual follow-ups.** Print the chain, by remembering which candidate gave each `best`. Replace the binary search with a hash table. Allow a step to add any number of letters, where the test becomes "is a subsequence of" and the pair comparison of the brute force returns, since the removal trick no longer finds all predecessors. Ask whether the pairwise method is fast enough for 1000 words of 16 letters: its pair tests cost about 16 million letter steps, so with memory it is, but the removal trick is the better answer.
>
> **Classic mistakes.** Testing whether `a` is a subsequence of `b` instead of `b` being `a` plus exactly one letter, which accepts two-letter jumps. Skipping the sort and reading the `best` of a word that is not computed yet. Building the candidate with the wrong offset or dropping the end mark. Returning the `best` of the last word instead of the largest. Starting `best` at 0, when a single word is already a chain of 1.

<Quiz id="q4" />

## What the two problems share {#lc-share}

Both problems fill a table in which each entry is the best answer that ends at one position, and each entry is built from earlier entries that satisfy a test. For the numbers the test is `a[j] < a[i]`, and for the words it is "is this word with one letter removed". In both problems the answer is the largest entry of the table, and the brute force is replaced by a table of $n$ values.

As a last exercise, solve the words read, bread, a, bead, ba, bad by hand. Sort them, fill the table, and read one chain back. Then check the row 3, 10, 2, 1, 20 for the first problem.

> [!SOLUTION] Show solution
> 1. The sorted list is a, ba, bad, bead, read, bread. The table is 1, 2, 3, 4, 1, 5, since bead comes from bad by inserting e, and bread comes from bead by inserting r.
> 2. The longest chain is a, ba, bad, bead, bread, of length 5. The word read starts only the chain read, bread of length 2.
> 3. For the row 3, 10, 2, 1, 20 the table is 1, 2, 1, 1, 3 and the answer is 3, for example 3, 10, 20.

<Quiz id="q5" />

