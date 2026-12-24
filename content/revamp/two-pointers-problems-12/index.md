---
title: "Two Pointers, Round 2, 12: Counting Palindromes by Expanding and Longest Palindrome by Expanding"
slug: "two-pointers-problems-12"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two problems solved by expanding two pointers outward from every centre of a string: counting all palindromic substrings and finding the longest one, each with its brute force, a traced example, the cost, edge cases and interview points."
tags: [data-structures, algorithms, interview-problems, two-pointers, c]
series: "Data Structures and Algorithms"
series_order: 204
teaches: [lc647-palindromic-substrings, lc5-longest-palindromic-substring]
mentions: [two-pointers, opposite-end-pointers, read-write-pointers, two-sum-sorted]
prerequisites: [array-problem-patterns, two-pointers-problems-11]
merged_from: []
---

In the earlier chapters of this pattern a palindrome was checked with two pointers that start at the two ends of a string and move inward (see [Same forwards and backwards?](/two-pointers-problems-1#lc125) and [Palindrome after one deletion](/two-pointers-problems-4#lc680)); the general idea of two indices that approach each other is in the [two-pointer section of the array patterns chapter](/array-problem-patterns#two-sum-sorted). This chapter turns the direction around. The pointers start together on a centre of the string and move apart for as long as the letters on both sides agree.

The first problem counts every palindromic substring of a string, and the second finds the longest one. Both use the same loop. Only the use of the place where the pointers stop differs.

## Counting all palindromes {#lc647}

Practise it on LeetCode: 647. Palindromic Substrings.

A string $s$ of lower-case letters is given. Count its substrings that read the same forwards and backwards. A single letter is a palindrome. Substrings at different positions are counted separately, even when they look alike.

Our example is `abaab`, with positions numbered from 0. It has 8 palindromic substrings: the five single letters a, b, a, a and b, then `aa` at positions 2 to 3, `aba` at positions 0 to 2 and `baab` at positions 1 to 4. The answer is 8.

### Brute force {#lc647-brute}

The direct method looks at every substring `s[i..j]` and tests each one from scratch by comparing letters from its two ends, as in the earlier palindrome check. A string of $n$ letters has $n(n+1)/2$ substrings, which is 15 for our example. Each test can run up to the middle of the substring, so the work for all of them adds up to about $n^3/12$ comparisons. For a string of 1000 equal letters, where every test succeeds and runs to the middle, the exact count is about 83 million comparisons. The cost grows as $n^3$, so a string ten times longer takes a thousand times as long.

The program is in the box below and prints the correct answer for our example.

<details><summary>Brute force program</summary>

```c title="count_pal_brute.c"
#include <stdio.h>
#include <string.h>

/* 1 if s[i..j] reads the same both ways. */
static int is_pal(const char s[], int i, int j)
{
    while (i < j) {
        if (s[i] != s[j])
            return 0;
        i++;
        j--;
    }
    return 1;
}

/* Brute force: every substring s[i..j],
   each one checked from scratch. */
int count_pal_brute(const char s[])
{
    int n = (int)strlen(s), i, j, count = 0;
    for (i = 0; i < n; i++)
        for (j = i; j < n; j++)
            count += is_pal(s, i, j);
    return count;
}

int main(void)
{
    const char *s = "abaab";
    printf("%s: %d palindromes\n", s,
           count_pal_brute(s));
    return 0;
}
```

```text output-of="count_pal_brute.c"
abaab: 8 palindromes
```

</details>

### The key observation {#lc647-idea}

Instead of asking of each substring whether it is a palindrome, ask of each centre how far the palindrome around it reaches. Every palindrome has exactly one centre. For a palindrome of odd length it is the middle letter, and for a palindrome of even length it is the gap between the two middle letters.

Put two pointers `l` and `r` on a centre and move them apart while `s[l]` equals `s[r]`. Every successful step gives one more palindrome around this centre, so we count it. The expansion for this centre stops at the first mismatch, or when a pointer leaves the string. That is the right place to stop, because a palindrome around a centre has to match at every distance from the centre. Once one distance fails, every larger distance fails with it.

A string of $n$ letters has $n$ letters and $n - 1$ gaps between them, so it has $2n - 1$ centres. For `abaab` that is 5 + 4 = 9. Number the centres `c = 0, 1, ..., 2n - 2` from left to right. For centre `c` the pointers start at `l = c / 2` (integer division) and `r = l + c % 2`. An even `c` gives `l == r`, a letter. An odd `c` gives `r == l + 1`, the gap just after letter `l`. Since a palindrome has only one centre, no palindrome is counted twice.

### The solution in C {#lc647-code}

The outer loop visits the centres. For each one, the two lines inside set the starting pointers, and the `while` loop widens them. The test `l >= 0 && r < n` comes first, so `s[l]` and `s[r]` are read only when both indices lie inside the string. Each pass through the loop body is one palindrome, so it adds one to `count`.

For the empty string the bound `2 * n - 1` is -1, so the loop never runs and the answer is 0.

```c title="count_pal.c"
#include <stdio.h>
#include <string.h>

/* Counts the substrings of s that read the
   same from both ends. Equal looking substrings
   at different positions count separately. */
int count_pal(const char s[])
{
    int n = (int)strlen(s), c, count = 0;
    for (c = 0; c < 2 * n - 1; c++) {
        int l = c / 2, r = l + c % 2;
        while (l >= 0 && r < n && s[l] == s[r]) {
            count++;
            l--;
            r++;
        }
    }
    return count;
}

int main(void)
{
    const char *s = "abaab";
    printf("%s: %d palindromes\n", s,
           count_pal(s));
    return 0;
}
```

```text id="lc647-out" output-of="count_pal.c"
abaab: 8 palindromes
```

<SeeLink src="verify/see/count_pal.c" output="lc647-out" label="Step through this in See" />

### Trace on our example {#lc647-trace}

Here is the trace of the run on `abaab`. A line with a number in the first column is one palindrome found, and a line starting with `stop` says why the centre ended.

Centre 0 is the letter at position 0. The pointers are on it, the letters agree, and the count becomes 1. The next step would move `l` to -1, outside the string, so the centre ends. Centre 1 is the gap between positions 0 and 1. The letters a and b differ, so nothing is found. Centre 2 is the letter b at position 1. It counts as a palindrome of its own (count 2). The pointers move to positions 0 and 2, where both letters are a, so `aba` is counted (count 3), and then `l` leaves the string. Centre 3 is the gap between b and a, which differ.

Centre 4 is the letter a at position 2 (count 4). Moving out gives b on the left and a on the right, which differ, so it stops. Centre 5 is the gap between positions 2 and 3, and both letters are a, so `aa` is counted (count 5). One step further, positions 1 and 4 both hold b, so `baab` is counted (count 6). The next pair has `l` at 0 and `r` at 5, which is past the end of the string, so the centre ends. Centre 6 is the letter a at position 3 (count 7), and the next pair a and b differs. Centre 7 is the gap between a and b, which differ. Centre 8 is the last letter, b, and it counts as the last palindrome (count 8) before `r` leaves the string.

The answer is 8. The run made 13 letter comparisons in all, the 8 successful ones that count palindromes and 5 failed ones, one at each centre that ended on a mismatch. Running off the end of the string costs no comparison.

<details><summary>Trace of the run</summary>

```text id="lc647-trace" output-of="trace_count_pal.c"
s = abaab (n = 5), 9 centers
center  l  r  kind    found (each line is one palindrome)   count
     0  0  0  letter  s[0..0] = a                             1
          stop: ran off the end (l = -1, r = 1)
     1  0  1  gap     s[0] != s[1]: nothing here
     2  1  1  letter  s[1..1] = b                             2
     2  0  2  letter  s[0..2] = aba                           3
          stop: ran off the end (l = -1, r = 3)
     3  1  2  gap     s[1] != s[2]: nothing here
     4  2  2  letter  s[2..2] = a                             4
          stop: s[1] = b != s[3] = a
     5  2  3  gap     s[2..3] = aa                            5
     5  1  4  gap     s[1..4] = baab                          6
          stop: ran off the end (l = 0, r = 5)
     6  3  3  letter  s[3..3] = a                             7
          stop: s[2] = a != s[4] = b
     7  3  4  gap     s[3] != s[4]: nothing here
     8  4  4  letter  s[4..4] = b                             8
          stop: ran off the end (l = 3, r = 5)
answer 8
```

</details>

### Cost and edge cases {#lc647-cost}

**Time.** There are $2n - 1$ centres. A pass through the loop body at a centre is one palindrome, and a palindrome is fixed by its two end positions, so the loop body runs at most $n(n+1)/2$ times over the whole function. Each centre also makes at most one failing comparison, which adds at most $2n - 1$ more. The total is therefore at most about $n^2/2$ plus a term linear in $n$. A string of equal letters reaches this bound, because every substring of it is a palindrome. So the worst case is $\Theta(n^2)$, against $\Theta(n^3)$ for the brute force. For our example the brute force looks at 15 substrings and the centre method at 9 centres.

**Space.** The function keeps `c`, `l`, `r` and `count`, so the extra space is $\Theta(1)$.

**Overflow.** The count is at most $n(n+1)/2$. For $n = 1000$ that is 500500, far below the largest `int`, so no wider type is needed for strings of reasonable length.

**Edge cases.** The empty string has no centres, so the answer is 0. The string `a` has one centre and gives 1. For `ab` the gap centre fails at once, so only the two letters count, giving 2, and `abc` gives 3 in the same way. For `aa` the gap centre succeeds once, giving 3, and `aaa` gives 6, which is 3 + 2 + 1. A string of five equal letters gives 15, the maximum for $n = 5$. In `abccba` the middle gap grows to `cc`, `bccb` and `abccba`, and with the six single letters the total is 9.

> [!NOTE] Interview corner
> **What to say aloud.** "Every palindrome has exactly one centre, a letter or a gap, so there are $2n - 1$ centres. From each centre I move two pointers apart while the letters match and count every success. Nothing is counted twice. The time is quadratic in the worst case and the extra space is constant."
>
> **Usual follow-ups.** Can it be faster? A linear-time algorithm exists, and it is worth saying that the centre method is the usual first answer. Count only distinct palindromic substrings? Then equal-looking pieces count once, so the plain counter is no longer enough and some way of recognising repeats is needed. Find the longest one instead of the count? That is the next problem, with the same loop. What about capital letters or punctuation? Normalise the string first, as in the earlier palindrome check.
>
> **Classic mistakes.** Visiting only the letter centres, which misses `aa` and `baab` in our example. Running the outer loop to `2 * n` instead of `2 * n - 1`. Reading `s[r]` before checking `r < n`. Counting a palindrome again from its other end. Worrying about overflow for strings where the count fits an `int` easily.

<Quiz id="q1" />

<Quiz id="q2" />

<Quiz id="q3" />

## The longest palindrome {#lc5}

Practise it on LeetCode: 5. Longest Palindromic Substring.

A string $s$ of lower-case letters is given. Find its longest substring that is a palindrome. Report its length and the position where it starts. When several substrings share the longest length, report the leftmost one.

Our example is `bananas`. The longest palindromic substring is `anana`, which has length 5 and starts at position 1. Its centre is the letter a at position 3, and the two shorter palindromes `ana` at positions 1 to 3 and 3 to 5 sit inside or beside it.

### Brute force {#lc5-brute}

The brute force is the one from the first problem. It looks at every substring, tests each from scratch with the two-ended check and remembers the first longest one. The strict comparison `>` keeps the leftmost of several palindromes of equal length. A palindrome shorter than the best so far is skipped without a test, which does not change the worst case. A string of equal letters still makes every longer substring pass the test after a walk to its middle, so the cost is $\Theta(n^3)$ as before.

The program in the box finds `anana` for our example.

<details><summary>Brute force program</summary>

```c title="longest_pal_brute.c"
#include <stdio.h>
#include <string.h>

/* 1 if s[i..j] reads the same both ways. */
static int is_pal(const char s[], int i, int j)
{
    while (i < j) {
        if (s[i] != s[j])
            return 0;
        i++;
        j--;
    }
    return 1;
}

/* Brute force: every substring s[i..j], each
   one checked from scratch; keeps the first
   longest one. */
int longest_pal_brute(const char s[], int *start)
{
    int n = (int)strlen(s), i, j, best = 0;
    *start = 0;
    for (i = 0; i < n; i++)
        for (j = i; j < n; j++)
            if (j - i + 1 > best
                && is_pal(s, i, j)) {
                best = j - i + 1;
                *start = i;
            }
    return best;
}

int main(void)
{
    const char *s = "bananas";
    int t, start;
    int len = longest_pal_brute(s, &start);
    printf("%s: length %d, starts at %d: ",
           s, len, start);
    for (t = start; t < start + len; t++)
        putchar(s[t]);
    printf("\n");
    return 0;
}
```

```text output-of="longest_pal_brute.c"
bananas: length 5, starts at 1: anana
```

</details>

### The key observation {#lc5-idea}

The expansion is the same as before, but now we read where it stops instead of counting its steps. When the `while` loop ends, `l` and `r` are one step outside the largest palindrome around the centre. That palindrome is `s[l + 1 .. r - 1]`, and its length is `r - l - 1`. We keep the best length and the position `l + 1` where that palindrome starts.

Two details are worth checking. A gap centre whose two letters differ never moves the pointers, so `r - l - 1` is 0 and it can never beat the best length. And the test `>` keeps the leftmost palindrome on ties, because the centres are visited from left to right and a palindrome of the same length around a later centre starts further to the right.

### The solution in C {#lc5-code}

The function is the previous loop with the counting replaced by a comparison of lengths. The full program with `main` is in the box below the function, followed by its output.

```c id="lc5-core"
int longest_pal(const char s[], int *start)
{
    int n = (int)strlen(s), c, best = 0;
    *start = 0;
    for (c = 0; c < 2 * n - 1; c++) {
        int l = c / 2, r = l + c % 2;
        while (l >= 0 && r < n && s[l] == s[r]) {
            l--;
            r++;
        }
        /* s[l + 1 .. r - 1] is the palindrome */
        if (r - l - 1 > best) {
            best = r - l - 1;
            *start = l + 1;
        }
    }
    return best;
}
```

<details><summary>Full program</summary>

```c title="longest_pal.c"
#include <stdio.h>
#include <string.h>

/* Finds the longest substring of s that reads
   the same from both ends. Returns its length
   and stores where it starts in *start (the
   leftmost one when several are longest). */
int longest_pal(const char s[], int *start)
{
    int n = (int)strlen(s), c, best = 0;
    *start = 0;
    for (c = 0; c < 2 * n - 1; c++) {
        int l = c / 2, r = l + c % 2;
        while (l >= 0 && r < n && s[l] == s[r]) {
            l--;
            r++;
        }
        /* s[l + 1 .. r - 1] is the palindrome */
        if (r - l - 1 > best) {
            best = r - l - 1;
            *start = l + 1;
        }
    }
    return best;
}

int main(void)
{
    const char *s = "bananas";
    int t, start, len = longest_pal(s, &start);
    printf("%s: length %d, starts at %d: ",
           s, len, start);
    for (t = start; t < start + len; t++)
        putchar(s[t]);
    printf("\n");
    return 0;
}
```

</details>

```text id="lc5-out" output-of="longest_pal.c"
bananas: length 5, starts at 1: anana
```

<SeeLink src="verify/see/longest_pal.c" output="lc5-out" label="Step through this in See" />

### Trace on our example {#lc5-trace}

The trace has one line per centre. For each centre it shows where the pointers started, how many times the loop body ran (the expansions), the palindrome found and the best so far.

Centre 0 is the letter b, with one expansion, so the first best is length 1 starting at position 0. Because `bananas` has no two equal neighbours, every gap centre fails at once and gives length 0, and they leave the best unchanged. Centre 2 is the letter a at position 1, length 1, which does not beat the best 1 because the comparison is strict. Centre 4 is the letter n at position 2. It expands twice, to `n` and then to `ana` at positions 1 to 3, so the best becomes length 3 starting at position 1. Centre 6 is the letter a at position 3. It expands three times, to `a`, `nan` and `anana`, and the fourth attempt compares b with s and stops. The pointers are then at 0 and 6, so the length is $6 - 0 - 1 = 5$ and the start is 0 + 1 = 1, the new best. Centres 8 to 12 find `ana` at positions 3 to 5 and then single letters, none of them longer than 5.

The answer is length 5 starting at position 1, which is `anana`.

<details><summary>Trace of the run</summary>

```text id="lc5-trace" output-of="trace_longest_pal.c"
s = bananas (n = 7), 13 centers
center  kind    l  r   expansions  palindrome s[l+1..r-1]   len   best (start)
     0  letter  0  0        1      s[0..0] = b           1   new best 1 (start 0)
     1  gap     0  1        0      s[1..0] = (empty)     0   best stays 1 (start 0)
     2  letter  1  1        1      s[1..1] = a           1   best stays 1 (start 0)
     3  gap     1  2        0      s[2..1] = (empty)     0   best stays 1 (start 0)
     4  letter  2  2        2      s[1..3] = ana         3   new best 3 (start 1)
     5  gap     2  3        0      s[3..2] = (empty)     0   best stays 3 (start 1)
     6  letter  3  3        3      s[1..5] = anana       5   new best 5 (start 1)
     7  gap     3  4        0      s[4..3] = (empty)     0   best stays 5 (start 1)
     8  letter  4  4        2      s[3..5] = ana         3   best stays 5 (start 1)
     9  gap     4  5        0      s[5..4] = (empty)     0   best stays 5 (start 1)
    10  letter  5  5        1      s[5..5] = a           1   best stays 5 (start 1)
    11  gap     5  6        0      s[6..5] = (empty)     0   best stays 5 (start 1)
    12  letter  6  6        1      s[6..6] = s           1   best stays 5 (start 1)
answer: length 5, start 1: anana
```

</details>

### Cost and edge cases {#lc5-cost}

**Time.** The work is that of the first problem: 13 centres for our example, one pass of the loop body per palindrome, and one failing comparison per centre at most. In the trace the expansions at the 13 centres are 1, 0, 1, 0, 2, 0, 3, 0, 2, 0, 1, 0 and 1, which makes 11 in all. In general the worst case is $\Theta(n^2)$, reached by a string of equal letters, and the extra space is $\Theta(1)$. The brute force costs $\Theta(n^3)$.

**Edge cases.** For the empty string the function returns length 0 with start 0. The string `a` gives length 1 at 0. In `ab` and `abc` no palindrome has two letters, so the answer is the first letter, length 1 at 0. The string `aa` gives length 2 at 0 through its gap centre, and `abba` gives length 4 at 0, the whole string, which needs the even centres. In `aaaa` the middle gap reaches both ends, giving length 4 at 0. In `xabbay` the palindrome `abba` is inside the string, with length 4 at 1. The string `abaxcdc` has two palindromes of length 3, `aba` and `cdc`, and the answer is the leftmost, `aba` at 0.

> [!NOTE] Interview corner
> **What to say aloud.** "I expand around each of the $2n - 1$ centres. When the expansion stops, the pointers are one step outside the palindrome, so it is `s[l + 1 .. r - 1]` with length `r - l - 1`. I keep the best length and its start. The time is quadratic and the extra space is constant."
>
> **Usual follow-ups.** Linear time? An algorithm with that bound exists, and the usual interview answer is the centre method. How do you return the substring itself in C? Copy it with `memcpy` into a buffer and add the terminating zero character, or return the start and length as here. Never return a pointer to a local array. What if a tie should go to the rightmost palindrome? Use `>=` instead of `>`. What about the longest palindromic subsequence, where the letters need not be neighbours? That is a different problem, and this loop does not solve it.
>
> **Classic mistakes.** Computing the length as `r - l + 1` after the loop, when the pointers are already outside the palindrome. Storing `l` as the start instead of `l + 1`. Forgetting the even centres, so that `abba` gives 1. Returning 0 for a one-letter string. Reusing `l` and `r` from the previous centre without resetting them.

<Quiz id="q4" />

<Quiz id="q5" />

## What the two problems share {#centres}

Both problems rest on one fact: a palindrome is determined by its centre and its radius, and a string of $n$ letters has $2n - 1$ centres, the letters and the gaps. From each centre two pointers move apart while the letters match. The first problem counts the successful steps. The second reads the length from the place where the pointers stop.

The cost is quadratic in the worst case and the memory is constant, against the cubic cost of testing every substring. The earlier pattern, with pointers that start at the two ends, fits a question about a whole string. The pattern of this chapter fits questions about the palindromes inside a string, because their centres can lie anywhere.
