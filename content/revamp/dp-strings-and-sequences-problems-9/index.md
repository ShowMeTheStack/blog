---
title: "DP Strings and Sequences, Round 2, 9: Counting Palindromic Subsequences of Length Five"
slug: "dp-strings-and-sequences-problems-9"
date: "2026-12-24"
updated: "2026-12-24"
description: "Counting the ways to pick five positions of a digit string that read the same backwards, in linear time. Fixing the middle position and keeping two small tables of digit pairs replaces five nested loops."
tags: [data-structures, algorithms, interview-problems, dp-strings-and-sequences, c]
series: "Data Structures and Algorithms"
series_order: 341
teaches: [lc2484-count-palindromic-subsequences]
mentions: [zero-one-knapsack, unbounded-knapsack, longest-common-subsequence, edit-distance]
prerequisites: [dynamic-programming-patterns, dp-strings-and-sequences-problems-8]
merged_from: []
---

A [dynamic programming](/dynamic-programming-patterns#recognise) state is a small question about the part of the input already seen, and a counting problem adds the answers of smaller questions instead of taking a minimum. This chapter has one problem of that kind where the state is tiny. Reading a string of digits from left to right, the only things worth remembering are how many pairs of each pair of digits have appeared so far. The previous chapter, [Fewest Palindrome Cuts](/dp-strings-and-sequences-problems-8), cut a word into palindromes; here we count palindromes of a fixed length hiding inside a digit string. The answer is large, so it is computed modulo a big prime, using the helpers from [the chapter on modular arithmetic](/math-and-number-theory#mulmod-doubling).

## Palindromes of length five hidden in a digit string {#lc2484}

Practise it on LeetCode: 2484. Count Palindromic Subsequences.

A string `s` consists of the digits 0 to 9. Choose five positions `p1 < p2 < p3 < p4 < p5` in it; they do not have to be next to each other. Read the digits at those positions from left to right. The choice is a palindromic pick when the five digits read the same backwards, which means that the first digit equals the fifth and the second equals the fourth, while the middle digit can be anything. Two picks that use different positions are counted separately, even when they spell the same digits. The count can be huge, so the program prints it modulo 1000000007.

Our example is `s = 1221221`, which has 7 digits. Its answer is 9, and the trace below lists all nine picks. For `1234567` no digit repeats, so no pick can have equal outer digits and the answer is 0. Two smaller cases help to check your understanding: `11111` has exactly 1 pick, the only five positions, and `111111` has 6 picks, one for each position left out.

### Brute force {#lc2484-brute}

The direct method chooses the five positions with five nested loops, `i < j < k < l < m`, and counts a choice when `s[i] == s[m]` and `s[j] == s[l]`. The number of choices is the binomial coefficient `C(n, 5)`, which grows like `n^5 / 120`. For our 7 digits that is 21 choices, which is nothing. For 100 digits it is 75287520 choices, already slow, and for 1000 digits it is 8250291250200, far too many for any machine. The solution has to avoid looking at the picks one by one.

<details><summary>Brute force program</summary>

```c title="pal5_count_brute.c"
#include <stdio.h>
#include <string.h>

#define M 1000000007

/* Brute force: five nested loops choose the positions
   i < j < k < l < m; count the choices whose digits read
   the same backwards (s[i] == s[m] and s[j] == s[l]).
   About n to the power 5 divided by 120 choices. */
int pal5_count_brute(const char *s)
{
    int n = (int)strlen(s);
    int i, j, k, l, m, total = 0;
    for (i = 0; i < n; i++)
        for (j = i + 1; j < n; j++)
            for (k = j + 1; k < n; k++)
                for (l = k + 1; l < n; l++)
                    for (m = l + 1; m < n; m++)
                        if (s[i] == s[m] && s[j] == s[l]) {
                            total++;
                            if (total == M)
                                total = 0;
                        }
    return total;
}

int main(void)
{
    printf("1221221: %d\n", pal5_count_brute("1221221"));
    printf("1234567: %d\n", pal5_count_brute("1234567"));
    return 0;
}
```

```text output-of="pal5_count_brute.c"
1221221: 9
1234567: 0
```

</details>

<Quiz id="q1" />

### The key observation {#lc2484-idea}

Fix the middle position `k`. The other four positions split into two on the left of `k` and two on the right. A pick is a palindrome when the outer digits agree, `s[i] == s[m] == a`, and the inner digits agree, `s[j] == s[l] == b`. So the left side only needs to be known as a count of digit pairs: let `left[a][b]` be the number of position pairs `i < j < k` whose digits are `a` and then `b`. Likewise let `right[b][a]` be the number of position pairs `k < l < m` whose digits are `b` and then `a`. The inner digit comes first on the right of `k`, which is the order in which the picks read.

There are only 10 digits, so each table has 10 times 10 = 100 cells, however long the string is. The number of picks with middle `k` is the sum over all `a` and `b` of `left[a][b] * right[b][a]`, because any left pair can be combined with any right pair that has the matching digits.

The tables change a little when `k` moves one step to the right. Keep `cl[a]`, the number of digits `a` before `k`, and `cr[a]`, the number of digits `a` after `k`. When position `k` with digit `c` joins the left side, every earlier digit `a` makes a new pair, so `left[a][c]` grows by `cl[a]`, and then `cl[c]` grows by 1. When position `k` leaves the right side, the pairs that started at `k` disappear, and a pair is named by its first element. Those are the pairs of digit `c` followed by any later digit `a`, so `right[c][a]` shrinks by `cr[a]` after `cr[c]` has been lowered by 1. The right table for the whole string is built once at the start by walking from the end.

<Quiz id="q2" />

### The solution in C {#lc2484-code}

The program uses three helpers `addmod`, `submod` and `mulmod`, shown in the Full program box. They keep every value below 1000000007, and `mulmod` multiplies by doubling, as in [the chapter on modular arithmetic](/math-and-number-theory#mulmod-doubling), so that no value ever exceeds twice the modulus and an `int` is enough. The tables themselves need the modulo too, because for a long string a single cell can reach about `n^2 / 2`. The first part of the function sets the four tables to zero and builds `right` for the whole string by walking `k` from the end of the string to the start.

```c id="lc2484-core"
/* s holds digits '0'..'9'. Counts the ways to pick 5
   positions p1 < p2 < p3 < p4 < p5 whose digits read the
   same backwards, modulo M. The middle position k is the
   loop variable. left[a][b] = pairs i < j < k with digits
   a then b; right[b][a] = pairs k < l < m with digits
   b then a. An outer pair a..a and an inner pair b..b
   fit round k in left[a][b] * right[b][a] ways. */
int pal5_count(const char *s)
{
    int left[10][10], right[10][10];
    int cl[10], cr[10];
    int n = (int)strlen(s);
    int k, a, b, c, add, total = 0;
    memset(left, 0, sizeof left);
    memset(right, 0, sizeof right);
    memset(cl, 0, sizeof cl);
    memset(cr, 0, sizeof cr);
    for (k = n - 1; k >= 0; k--) {
        c = s[k] - '0';
        for (a = 0; a < 10; a++)
            right[c][a] =
                addmod(right[c][a], cr[a]);
        cr[c]++;
    }
```

The second part is the main loop. For each middle `k` it first removes `k` from the right side, then adds up the products of the two tables, and only then adds `k` to the left side, so that the middle belongs to neither side while it is used.

```c id="lc2484-core-b"
    for (k = 0; k < n; k++) {
        c = s[k] - '0';
        cr[c]--;
        for (a = 0; a < 10; a++)
            right[c][a] =
                submod(right[c][a], cr[a]);
        for (a = 0; a < 10; a++)
            for (b = 0; b < 10; b++) {
                add = mulmod(left[a][b],
                             right[b][a]);
                total = addmod(total, add);
            }
        for (a = 0; a < 10; a++)
            left[a][c] =
                addmod(left[a][c], cl[a]);
        cl[c]++;
    }
    return total;
}
```

<details><summary>Full program</summary>

```c title="pal5_count.c"
#include <stdio.h>
#include <string.h>

#define M 1000000007

/* a + b and a - b modulo M, a and b already below M
   (2 * M still fits in an int) */
static int addmod(int a, int b)
{
    int s = a + b;
    return s >= M ? s - M : s;
}

static int submod(int a, int b)
{
    return a >= b ? a - b : a - b + M;
}

/* a * b modulo M with no value above 2 * M: double a, halve b */
static int mulmod(int a, int b)
{
    int r = 0;
    while (b > 0) {
        if (b % 2 == 1)
            r = addmod(r, a);
        a = addmod(a, a);
        b = b / 2;
    }
    return r;
}

/* s holds digits '0'..'9'. Counts the ways to pick 5
   positions p1 < p2 < p3 < p4 < p5 whose digits read the
   same backwards, modulo M. The middle position k is the
   loop variable. left[a][b] = pairs i < j < k with digits
   a then b; right[b][a] = pairs k < l < m with digits
   b then a. An outer pair a..a and an inner pair b..b
   fit round k in left[a][b] * right[b][a] ways. */
int pal5_count(const char *s)
{
    int left[10][10], right[10][10];
    int cl[10], cr[10];
    int n = (int)strlen(s);
    int k, a, b, c, add, total = 0;
    memset(left, 0, sizeof left);
    memset(right, 0, sizeof right);
    memset(cl, 0, sizeof cl);
    memset(cr, 0, sizeof cr);
    for (k = n - 1; k >= 0; k--) {
        c = s[k] - '0';
        for (a = 0; a < 10; a++)
            right[c][a] =
                addmod(right[c][a], cr[a]);
        cr[c]++;
    }
    for (k = 0; k < n; k++) {
        c = s[k] - '0';
        cr[c]--;
        for (a = 0; a < 10; a++)
            right[c][a] =
                submod(right[c][a], cr[a]);
        for (a = 0; a < 10; a++)
            for (b = 0; b < 10; b++) {
                add = mulmod(left[a][b],
                             right[b][a]);
                total = addmod(total, add);
            }
        for (a = 0; a < 10; a++)
            left[a][c] =
                addmod(left[a][c], cl[a]);
        cl[c]++;
    }
    return total;
}

int main(void)
{
    printf("1221221: %d\n", pal5_count("1221221"));
    printf("1234567: %d\n", pal5_count("1234567"));
    return 0;
}
```

</details>

```text id="lc2484-out" output-of="pal5_count.c"
1221221: 9
1234567: 0
```

<SeeLink src="verify/see/pal5_count.c" output="lc2484-out" label="Step through this in See" />


<Quiz id="q3" />

### Trace on our example {#lc2484-trace}

Before the loop, `right` describes the whole string: the pair `11` occurs 3 times, and each of `12`, `21` and `22` occurs 6 times. The left table is empty. The full printout is in the box below; here are the steps that matter.

For `k = 0` and `k = 1` the left side has fewer than two digits, so `left` is empty and nothing is added. At `k = 2` the left side holds the digits 1 and 2, so `left` has one pair, `12`. The right side after removing `k` has the pair `21` twice. The outer digit is `1` and the inner digit is `2`, and the product is 1 times 2 = 2. These are the picks at positions `0 1 2 4 6` and `0 1 2 5 6`, both reading `12221`. The total is 2.

At `k = 3` the left table has `12` twice and `22` once, and the right table has `21` twice and `22` once. The outer `1` with inner `2` gives 2 times 2 = 4, and the outer `2` with inner `2` gives 1 times 1 = 1, so this middle adds 5 and the total is 7. At `k = 4` the left table has `12` twice and the right table has `21` once, which adds 2 and brings the total to 9. For `k = 5` and `k = 6` the right side has fewer than two digits, so the right table is empty and nothing is added. The answer is 9.

Grouped by their middle position, the nine picks are 2 at middle 2, 5 at middle 3 and 2 at middle 4, and 2 + 5 + 2 = 9 matches the numbers added at those steps.

<details><summary>Trace of the run</summary>

```text id="lc2484-trace" output-of="pal5_count_trace.c"
s = 1221221 (n = 7)
right pairs of the whole string, read as (first digit, second digit):
  right: 11 x3 12 x6 21 x6 22 x6
k = 0 (digit 1):
  left : none
  right: 11 x1 12 x2 21 x6 22 x6
  adds 0, total 0
k = 1 (digit 2):
  left : none
  right: 11 x1 12 x2 21 x4 22 x3
  adds 0, total 0
k = 2 (digit 2):
  left : 12 x1
  right: 11 x1 12 x2 21 x2 22 x1
  outer 1, inner 2: left 12 x1 times right 21 x2 = 2
  adds 2, total 2
k = 3 (digit 1):
  left : 12 x2 22 x1
  right: 21 x2 22 x1
  outer 1, inner 2: left 12 x2 times right 21 x2 = 4
  outer 2, inner 2: left 22 x1 times right 22 x1 = 1
  adds 5, total 7
k = 4 (digit 2):
  left : 11 x1 12 x2 21 x2 22 x1
  right: 21 x1
  outer 1, inner 2: left 12 x2 times right 21 x1 = 2
  adds 2, total 9
k = 5 (digit 2):
  left : 11 x1 12 x4 21 x2 22 x3
  right: none
  adds 0, total 9
k = 6 (digit 1):
  left : 11 x1 12 x6 21 x2 22 x6
  right: none
  adds 0, total 9
answer 9
the palindromes, as positions (digits):
  0 1 2 4 6 (12221)
  0 1 2 5 6 (12221)
  0 1 3 4 6 (12121)
  0 1 3 5 6 (12121)
  0 1 4 5 6 (12221)
  0 2 3 4 6 (12121)
  0 2 3 5 6 (12121)
  0 2 4 5 6 (12221)
  1 2 3 4 5 (22122)
```

</details>


<Quiz id="q4" />

### Cost and edge cases {#lc2484-cost}

For each position the program makes 10 updates of `right`, 100 products over all pairs `a` and `b`, and 10 updates of `left`, which is 120 table cells in total, a constant. A product by `mulmod` takes at most 30 doublings, because the numbers are below `2^30`, which is also a constant. With `n` positions the time is `O(n)`. The memory is the four small tables, so the space is `O(1)`. If the alphabet had `d` symbols instead of 10, each position would cost about `d^2` products and the time would be `O(n * d^2)`. For 100 digits the brute force looks at 75287520 picks and this method at about 12000 table cells.

Edge cases: a string shorter than five digits has no pick, and the loops simply never find a middle with two digits on each side, so the answer is 0. The string `11111` gives 1 and ten zeros give `C(10, 5)` = 252. A string with all different digits gives 0. The modulo matters: for 200 equal digits the exact count is 2535650040, which is above 1000000007, and the program prints 535650026, which is 2535650040 minus 2 times 1000000007.

> [!NOTE] Interview corner
> **What to say aloud.** Five nested loops cost `C(n, 5)`, which is too slow for a string of thousands of digits. I fix the middle position. A length-five palindrome is an outer pair `a..a` and an inner pair `b..b` around it. The alphabet has only 10 digits, so I count pairs by digit: `left[a][b]` before the middle and `right[b][a]` after it. At each middle I add the products over all 100 pairs, update the tables in 10 steps, and keep everything modulo 1000000007. That is linear time and constant space.
>
> **Follow-ups.** For length 3 only single digits matter, so prefix and suffix counts of each digit are enough. For length 7 there are three pairs, so the tables hold triples, 1000 cells. For lowercase letters the tables have 676 cells. You may be asked why the modulo is needed and how to multiply two numbers below 1000000007 in an `int`, which is the doubling `mulmod`. Counting distinct palindromic strings instead of position picks is a different problem.
>
> **Classic mistakes.** Writing `right[a][b]` instead of `right[b][a]` gives wrong answers, because the inner digit comes first on the right. Removing `k` from the right after using the tables lets the middle count as a member of a side. Forgetting the modulo on the table cells, or multiplying two large cells in an `int`, overflows for long strings.


<Quiz id="q5" />

## Fixing a middle turns a long search into small tables {#middle}

The brute force chooses five positions at once. The solution chooses one position, the middle, and describes each side by the counts of digit pairs, a table of 100 numbers that changes in a few steps when the middle moves. The same habit as in other dynamic programming problems applies: define what must be remembered, update it one position at a time, and add up the answers. As practice, write the version for length 3, then the version for lowercase letters, and compare each with a five-loop brute force on random strings.

