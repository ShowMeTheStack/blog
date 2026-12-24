---
title: "Sliding Window, Round 2, 11: Shortest Window Containing All Letters"
slug: "sliding-window-problems-11"
date: "2026-12-24"
updated: "2026-12-24"
description: "Find the shortest stretch of a text that contains every letter of a pattern, repeats included, with two count tables and one counter of missing letters."
tags: [data-structures, algorithms, interview-problems, sliding-window, c]
series: "Data Structures and Algorithms"
series_order: 212
teaches: [lc76-minimum-window-substring]
mentions: [sliding-window-fixed, sliding-window-variable]
prerequisites: [array-problem-patterns, sliding-window-problems-10]
merged_from: []
---

A sliding window keeps a summary of the elements between two pointers and updates it in constant time when a pointer moves. The [fixed window](/array-problem-patterns#fixed-window) moves both pointers together. The [variable window](/array-problem-patterns#variable-window) moves the right pointer to take in an element and the left pointer to drop one, and neither pointer ever moves left, so the two together make at most 2n moves. In the previous chapter the window held at most one zero. In this chapter the summary is a table of letter counts, and the left pointer moves while the window is still valid, because the goal is the shortest valid window.

This chapter has one problem, a hard one: find the shortest part of a text that contains every letter of a pattern.

## The shortest window covering the pattern {#lc76}

Practise it on LeetCode: 76. Minimum Window Substring.

We are given a text s and a pattern t, both strings, and capital and small letters count as different. We want the shortest window of s, a run of neighbouring characters, that contains every letter of t. Repeats count: if t holds two a's, the window needs two a's. The letters may come in any order, and other letters may sit between them. We report the start and the length of the window. A length of 0 means that no window works, and if several windows are equally short we report the leftmost.

Our example is s = acbbaca, which has 7 letters, and t = aba. The pattern needs 2 a's and 1 b. The window acbba, from index 0 to 4, has 2 a's and 2 b's, so it is valid and has length 5. The window cbba, from index 1 to 4, has only one a, so it is not valid. The window baca, from index 3 to 6, has 2 a's and 1 b and has length 4. No window of length 3 is valid, so the answer is start 3 and length 4.

### Brute force {#lc76-brute}

For every start lo we grow the end hi one letter at a time. A table have counts the letters of the current window, and after each new letter we compare have with the table need built from t, letter by letter. The first hi that passes the test gives the shortest window starting at lo, so we stop there. We replace the best answer only by a strictly shorter window, which keeps the leftmost one when lengths tie.

There are about n²/2 pairs (lo, hi), and each check looks at the m letters of t, so the cost is Θ(n²m). For n = 100000 and m = 1000 that is about 5 × 10¹² steps, far too many. The check repeats nearly the same comparisons for every window, and the fix is to learn in constant time whether the window is valid.

<details><summary>Brute force program</summary>

```c title="shortest_cover_brute.c"
#include <stdio.h>
#include <string.h>

/* Every window s[lo..hi]: grow hi one letter at a
   time, counting the window's letters in have[];
   after each letter check every letter of t. About
   n squared by 2 windows, each check m letters:
   n squared times m. */
static int covers(const int have[], const int need[],
                  const char t[])
{
    int i;
    for (i = 0; t[i] != '\0'; i++)
        if (have[(unsigned char)t[i]]
            < need[(unsigned char)t[i]])
            return 0;
    return 1;
}

int shortest_cover_brute(const char s[],
                         const char t[], int *start)
{
    int need[256], have[256];
    int i, lo, hi, best = 0;
    int n = (int)strlen(s);
    *start = 0;
    if (t[0] == '\0')
        return 0;
    memset(need, 0, sizeof need);
    for (i = 0; t[i] != '\0'; i++)
        need[(unsigned char)t[i]]++;
    for (lo = 0; lo < n; lo++) {
        memset(have, 0, sizeof have);
        for (hi = lo; hi < n; hi++) {
            have[(unsigned char)s[hi]]++;
            if (covers(have, need, t)) {
                if (best == 0 || hi - lo + 1 < best) {
                    best = hi - lo + 1;
                    *start = lo;
                }
                break;      /* longer ones lose */
            }
        }
    }
    return best;
}

int main(void)
{
    const char *s = "acbbaca", *t = "aba";
    int start, len = shortest_cover_brute(s, t, &start);
    if (len == 0)
        printf("no window of %s covers %s\n", s, t);
    else
        printf("shortest window: %.*s\nstart %d, length %d\n",
               len, s + start, start, len);
    return 0;
}
```

```text output-of="shortest_cover_brute.c"
shortest window: baca
start 3, length 4
```

</details>

### The key observation {#lc76-idea}

Keep two tables of 256 counters, one slot per byte value. The table need[c] is how many copies of letter c the pattern asks for, and have[c] is how many the window holds now. Keep also one number, missing, the count of distinct letters of t that the window does not yet cover. A letter c is covered when have[c] is at least need[c].

The number missing changes only at the moment a count crosses its need. When a letter enters and have[c] becomes exactly need[c], one letter less is missing. When a letter leaves and have[c] was exactly need[c] before it left, that letter is missing again. A letter that is not in t has need 0, so it never changes missing. The window is valid exactly when missing is 0, which is one comparison and not 256.

Now the window itself. The right end hi enters one letter at a time. While the window is valid, we record it and let the left end lo leave, because for this hi a larger lo that is still valid gives a shorter window. When the window stops being valid, only a larger hi can repair it. Both ends move only to the right, so there are at most 2n moves. A window of the same length that appears later has a larger start, and we replace the best only when strictly shorter, so the leftmost shortest window is the one we keep.

<Quiz id="q1" />

### The solution in C {#lc76-code}

The function returns the length of the best window, or 0 if there is none, and stores its start through the pointer start. The first block prepares the tables.

```c id="lc76-setup"
int shortest_cover(const char s[], const char t[],
                   int *start)
{
    int need[256], have[256];
    int i, c, lo = 0, hi, missing = 0, best = 0;
    int n = (int)strlen(s);
    memset(need, 0, sizeof need);
    memset(have, 0, sizeof have);
    for (i = 0; t[i] != '\0'; i++)
        if (need[(unsigned char)t[i]]++ == 0)
            missing++;        /* distinct letters */
    *start = 0;
    if (missing == 0)
        return 0;                 /* empty pattern */
```

The setup counts the letters of t. The test need[c]++ == 0 is true the first time a letter is seen, so missing ends as the number of distinct letters. With an empty pattern there is nothing to cover, and the function returns 0 by our convention. The indices are cast to unsigned char because a plain char can be negative for bytes above 127.

The second block is the window loop.

```c id="lc76-loop"
    for (hi = 0; hi < n; hi++) {
        c = (unsigned char)s[hi];
        if (++have[c] == need[c])
            missing--;        /* c is covered now */
        while (missing == 0) {    /* valid: shrink */
            if (best == 0 || hi - lo + 1 < best) {
                best = hi - lo + 1;
                *start = lo;
            }
            c = (unsigned char)s[lo];
            if (have[c]-- == need[c])
                missing++;    /* c short again */
            lo++;
        }
    }
    return best;
}
```

<details><summary>Full program</summary>

```c title="shortest_cover.c"
#include <stdio.h>
#include <string.h>

/* Shortest window of s that holds every letter of t,
   repeats included. Returns its length (0 if none)
   and puts its start index in *start. */
int shortest_cover(const char s[], const char t[],
                   int *start)
{
    int need[256], have[256];
    int i, c, lo = 0, hi, missing = 0, best = 0;
    int n = (int)strlen(s);
    memset(need, 0, sizeof need);
    memset(have, 0, sizeof have);
    for (i = 0; t[i] != '\0'; i++)
        if (need[(unsigned char)t[i]]++ == 0)
            missing++;        /* distinct letters */
    *start = 0;
    if (missing == 0)
        return 0;                 /* empty pattern */
    for (hi = 0; hi < n; hi++) {
        c = (unsigned char)s[hi];
        if (++have[c] == need[c])
            missing--;        /* c is covered now */
        while (missing == 0) {    /* valid: shrink */
            if (best == 0 || hi - lo + 1 < best) {
                best = hi - lo + 1;
                *start = lo;
            }
            c = (unsigned char)s[lo];
            if (have[c]-- == need[c])
                missing++;    /* c short again */
            lo++;
        }
    }
    return best;
}

int main(void)
{
    const char *s = "acbbaca", *t = "aba";
    int start, len = shortest_cover(s, t, &start);
    if (len == 0)
        printf("no window of %s covers %s\n", s, t);
    else
        printf("shortest window: %.*s\nstart %d, length %d\n",
               len, s + start, start, len);
    return 0;
}
```

</details>

```text id="lc76-out" output-of="shortest_cover.c"
shortest window: baca
start 3, length 4
```

<SeeLink src="verify/see/shortest_cover.c" output="lc76-out" label="Step through this in See" />

### Trace on our example {#lc76-trace}

In the loop, ++have[c] == need[c] is true exactly when the entering letter reaches its need, and have[c]-- == need[c] is true exactly when the leaving letter drops below its need. Each test compares the count with need at the single moment that matters. The loop around the shrinking step is a while, because one new letter can make several left moves possible.

The trace below starts with need a:2 and b:1, so missing is 2. The letters a and c enter first. The a gives have a = 1, which is below 2, and the c is not in t, so missing stays 2. At hi = 2 the first b enters and covers b, so missing becomes 1. At hi = 3 a second b enters, have b becomes 2, and nothing changes, because the crossing happened earlier. At hi = 4 the second a enters, a is covered, and missing is 0. The window 0..4 is acbba, with length 5, the first best.

Now lo moves. The a at index 0 leaves, have a falls to 1 which is below its need, and missing is 1 again. At hi = 5 a letter c enters and changes nothing. At hi = 6 an a enters and missing is 0 again, so the window 1..6 is valid with length 6, which does not beat 5. The shrinking continues in three steps. The c at index 1 leaves and the window stays valid. The window 2..6, bbaca, has length 5, which ties the best and is not strictly shorter, so it is not recorded. The b at index 2 leaves, and the window 3..6, baca, has length 4, a new best at start 3. Then the b at index 3 leaves, have b is 0, and missing is 1. The loop ends with the answer of length 4 at start 3.

<details><summary>Trace of the run</summary>

```text id="lc76-trace" output-of="trace_shortest_cover.c"
s = acbbaca (n = 7), t = aba: need a:2 b:1, missing = 2 distinct letters
hi = 0, 'a' enters: have/need a:1/2 b:0/1, missing = 2
hi = 1, 'c' enters: not in t, have/need a:1/2 b:0/1, missing = 2
hi = 2, 'b' enters: 'b' covered, have/need a:1/2 b:1/1, missing = 1
hi = 3, 'b' enters: have/need a:1/2 b:2/1, missing = 1
hi = 4, 'a' enters: 'a' covered, have/need a:2/2 b:2/1, missing = 0
  valid window [0..4] = acbba, length 5: new best 5 at 0
  shrink: 'a' at 0 leaves, lo = 1, 'a' is short again, have/need a:1/2 b:2/1, missing = 1
hi = 5, 'c' enters: not in t, have/need a:1/2 b:2/1, missing = 1
hi = 6, 'a' enters: 'a' covered, have/need a:2/2 b:2/1, missing = 0
  valid window [1..6] = cbbaca, length 6: best stays 5
  shrink: 'c' at 1 leaves, lo = 2, have/need a:2/2 b:2/1, missing = 0
  valid window [2..6] = bbaca, length 5: best stays 5
  shrink: 'b' at 2 leaves, lo = 3, have/need a:2/2 b:1/1, missing = 0
  valid window [3..6] = baca, length 4: new best 4 at 3
  shrink: 'b' at 3 leaves, lo = 4, 'b' is short again, have/need a:2/2 b:0/1, missing = 1
answer: length 4 at start 3, baca
```

</details>

<Quiz id="q2" />

### Cost and edge cases {#lc76-cost}

**Time.** Building need takes Θ(m) steps for a pattern of m letters. The pointer hi moves n times. The pointer lo moves at most n times, since it never passes hi + 1. Every move costs O(1) because of missing, so the total is Θ(n + m). Compared with Θ(n²m) of the brute force, the example sizes n = 100000 and m = 1000 need about 2 × 10⁵ moves and 10³ steps for need instead of 5 × 10¹² steps.

**Space.** The two tables have 256 slots each regardless of the input, so the extra memory is Θ(1). The counts never exceed n, so there is no overflow.

**Edge cases.**
- An empty text has no window, so the length is 0. An empty pattern also gives 0 by our convention, because missing is 0 before the loop starts.
- If t has more letters than s, or a letter of t never appears in s, missing never reaches 0 and the answer is 0.
- Repeats count: s = a and t = aa gives 0, while s = aa and t = aa gives the whole text.
- Order does not matter: s = ab and t = ba gives the window ab, from 0 with length 2.
- Case matters: in s = Aa with t = a the answer is the window at index 1.
- When every letter is equal, as in s = aaaa with t = a, four windows of length 1 tie and the leftmost, at 0, wins.
- When the pattern is the whole text, the answer is the whole text.

> [!NOTE] Interview corner
> **What to say aloud.** "I keep need from the pattern, have for the window, and missing, the number of distinct letters still short. The number missing changes only when a count crosses its need, so the validity test is one comparison. The right end enters a letter. While the window is valid I record it and let the left end leave. Both pointers only move right, so the time is O(n + m) and the extra space is O(1) with a fixed table of 256 counters."
>
> **Follow-ups.**
> - Why the leftmost shortest window? The best answer is replaced only by a strictly shorter window, so the first one found stays.
> - A huge alphabet or Unicode? Use a hash map from code point to count in place of the table of 256.
> - Return the substring itself? It starts at s + start and has length letters, or it can be copied out.
> - All shortest windows? Also record a window when its length equals best.
> - A pattern longer than the text? missing never reaches 0, so the answer is 0.
>
> **Classic mistakes.**
> - Changing missing whenever have is at most need, instead of exactly at the crossing. Counting twice makes missing wrong.
> - Shrinking with if instead of while. This misses shorter windows for the same hi, as at hi = 6 in our trace.
> - Testing the whole table for validity at every step. The answer stays correct but the cost is 256 comparisons per step.
> - Indexing the tables with a signed char.
> - Using hi - lo for the length instead of hi - lo + 1.
> - Treating "no window" as a huge number and printing it.

<Quiz id="q3" />

<Quiz id="q4" />

## What to remember about the shortest window {#summary}

The shortest window that covers a pattern needs a valid-or-not test that costs O(1). Two count tables and the number of distinct letters still missing give it: a window is valid when missing is 0, and missing changes only when a count crosses its need. The right end enters letters, and while the window is valid the left end records the window and leaves. Strict comparison keeps the leftmost shortest window, and the whole scan takes Θ(n + m) time with a table of fixed size.

The same two-table idea applies whenever a window must hold given letter counts, whether the goal is the shortest window, the longest one or the number of windows.
