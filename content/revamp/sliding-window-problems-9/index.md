---
title: "Sliding Window, Round 2, 9: Longest Window with Every Letter Repeated and Window with Bounded Range Using Two Deques"
slug: "sliding-window-problems-9"
date: "2026-12-24"
updated: "2026-12-24"
description: "A variable window needs a monotone rule before it can shrink safely. This chapter makes the rule that every letter appears at least k times monotone by fixing the number of different letters, and keeps the largest and smallest value of a window with two monotonic deques."
tags: [data-structures, algorithms, interview-problems, sliding-window, c]
series: "Data Structures and Algorithms"
series_order: 210
teaches: [lc395-longest-substring-with-at-least-k-repeating-characters, lc1438-longest-continuous-subarray-with-absolute-diff-less-than-or-equal-to-limit]
mentions: [two-pointers, two-sum-sorted, sliding-window-fixed, sliding-window-variable]
prerequisites: [array-problem-patterns, monotonic-stack-and-queue, sliding-window-problems-8]
merged_from: []
---

A variable-size window grows on the right and shrinks on the left, and the [variable-window section](/array-problem-patterns#variable-window) showed why this works: when a window is allowed, every window inside it is allowed too, so the left end never has to move back. The [previous chapter](/sliding-window-problems-8) used that idea on a sorted array and on counting. Today two rules need a little more help before the window can be used. The first rule is not monotone at all, and the second one is monotone but needs the largest and the smallest value of the window at every step, which is the job of the monotonic deque from [window maxima with a deque](/monotonic-stack-and-queue#window-max).

The two problems are the longest stretch of a string in which every letter present appears at least $k$ times, and the longest window of an array whose largest and smallest values differ by at most a given limit.

## The longest stretch where every letter present appears at least k times {#lc395}

Practise it on LeetCode: 395. Longest Substring with At Least K Repeating Characters.

The string $s$ holds lowercase letters and $k \ge 1$. We want the length of the longest stretch of consecutive letters in which every letter that appears in the stretch appears at least $k$ times inside the stretch. If no stretch qualifies, the answer is 0. For $k = 1$ the whole string qualifies.

Our example is $s$ = `cadcbabacc` with $k = 2$. The letter `d` at position 2 occurs only once in the whole string, so no stretch that contains it can qualify. The stretch `cbabacc` at positions 3 to 9 has three `c`, two `b` and two `a`, all at least 2, and its length is 7. Smaller qualifying stretches are `cc` (positions 8 to 9), `baba` (positions 4 to 7) and `cbabac` (positions 3 to 8). The answer is 7.

### Brute force {#lc395-brute}

Try every start $i$ and every end $j$, keep the 26 letter counts of the stretch while $j$ moves right, and accept the stretch when no letter has a count between 1 and $k-1$. A string of $n$ letters has $n(n+1)/2$ stretches, and each one costs a check of 26 counters. For $n$ = 10,000 that is 50,005,000 stretches and about 1.3 billion counter checks.

<details><summary>Brute force program</summary>

```c title="letters_k_times_brute.c"
#include <stdio.h>
#include <string.h>

/* Brute force: every start i, every end j; keep the 26
   counts of s[i..j] and check that no letter present
   has a count below k. Longest such stretch. */
int letters_k_times_brute(const char *s,
                          int k)
{
    int n = (int)strlen(s);
    int i, j, c, best = 0;
    for (i = 0; i < n; i++) {
        int cnt[26] = {0};
        for (j = i; j < n; j++) {
            int ok = 1;
            cnt[s[j] - 'a']++;
            for (c = 0; c < 26; c++)
                if (cnt[c] && cnt[c] < k)
                    ok = 0;
            if (ok && j - i + 1 > best)
                best = j - i + 1;
        }
    }
    return best;
}

int main(void)
{
    printf("longest: %d\n", letters_k_times_brute("cadcbabacc", 2));
    return 0;
}
```

```text output-of="letters_k_times_brute.c"
longest: 7
```

</details>

### The key observation {#lc395-idea}

A variable window shrinks while its rule is broken. Here the rule is true for `cbabac`, false when `d` enters on the left, and can become true again later, so the answer to "does the window qualify?" goes back and forth as the window grows. The shrinking step has no safe moment to act.

One quantity does behave. The number of different letters inside a window can only grow when the window grows, so the rule "at most $t$ different letters" is monotone for every fixed $t$. The plan is to fix $t$ and run one pass of the window for each possible value of $t$, from 1 up to the number of different letters in the string. In pass $t$ the window keeps at most $t$ different letters, and a second counter, `full`, counts how many letters inside have at least $k$ copies. A window qualifies when it has exactly $t$ different letters and `full` equals $t$, because then every letter in it is full.

Why does the best stretch get found? Suppose the best stretch has exactly $t$ different letters. In pass $t$ the left end $i$ only moves right when the window holds more than $t$ letters, so when $j$ reaches the right end of the best stretch, $i$ is at or before its left end. The window $i..j$ then contains the best stretch, has at most $t$ letters, and so has exactly the same $t$ letters, with at least as many copies of each. It is recorded and it is at least as long.

<Quiz id="q1" />

### The solution in C {#lc395-code}

The function `letters_k_times` below finds the number of different letters, `total`, and then runs the helper `pass_t` once for each $t$ from 1 to `total`. Looping to `total` is enough, because a pass with a larger $t$ could never have exactly $t$ letters inside. The helper is in the full program further down.

```c id="lc395-core"
/* s holds lowercase letters, k >= 1. Length of the
   longest stretch of s in which every letter that
   appears does so at least k times; 0 if none. */
int letters_k_times(const char *s, int k)
{
    int n = (int)strlen(s), seen[26] = {0};
    int i, t, total = 0, best = 0, b;
    for (i = 0; i < n; i++)
        seen[s[i] - 'a'] = 1;
    for (i = 0; i < 26; i++)
        total += seen[i]; /* letters in s */
    for (t = 1; t <= total; t++) {
        b = pass_t(s, n, k, t);
        if (b > best)
            best = b;
    }
    return best;
}
```

<details><summary>Full program</summary>

```c title="letters_k_times.c"
#include <stdio.h>
#include <string.h>

/* One pass that allows exactly t different letters in the
   window: grow on the right, shrink while more than t
   letters are inside, and record the window when all t
   letters have count >= k. Returns the longest such. */
static int pass_t(const char *s, int n,
                  int k, int t)
{
    int cnt[26] = {0};
    int i = 0, j, c, kinds = 0, full = 0;
    int best = 0;
    for (j = 0; j < n; j++) {
        c = s[j] - 'a';   /* enters */
        cnt[c]++;
        if (cnt[c] == 1)
            kinds++;
        if (cnt[c] == k)
            full++;
        while (kinds > t) {
            c = s[i] - 'a'; /* leaves */
            if (cnt[c] == k)
                full--;
            cnt[c]--;
            if (cnt[c] == 0)
                kinds--;
            i++;
        }
        if (kinds == t && full == t
            && j - i + 1 > best)
            best = j - i + 1;
    }
    return best;
}

/* s holds lowercase letters, k >= 1. Length of the
   longest stretch of s in which every letter that
   appears does so at least k times; 0 if none. */
int letters_k_times(const char *s, int k)
{
    int n = (int)strlen(s), seen[26] = {0};
    int i, t, total = 0, best = 0, b;
    for (i = 0; i < n; i++)
        seen[s[i] - 'a'] = 1;
    for (i = 0; i < 26; i++)
        total += seen[i]; /* letters in s */
    for (t = 1; t <= total; t++) {
        b = pass_t(s, n, k, t);
        if (b > best)
            best = b;
    }
    return best;
}

int main(void)
{
    printf("longest: %d\n", letters_k_times("cadcbabacc", 2));
    return 0;
}
```

</details>

```text id="lc395-out" output-of="letters_k_times.c"
longest: 7
```

<SeeLink src="verify/see/letters_k_times.c" output="lc395-out" label="Step through this in See" />

### Trace on our example {#lc395-trace}

The helper `pass_t` holds the counts `cnt`, the number of different letters `kinds` and the number of full letters `full`. When a letter enters, its count rises, `kinds` rises if the count became 1, and `full` rises if the count became exactly $k$. When a letter leaves, `full` falls if its count is exactly $k$ before the decrement, and `kinds` falls if the count becomes 0 after it. The order matters: `full` is tested after the increment on entering and before the decrement on leaving, so that a letter is counted as full during exactly the time its count is at least $k$.

Our string has 4 different letters, so there are 4 passes. Pass $t$ = 1 can only accept a stretch of one repeated letter, and it finds `cc` at positions 8 to 9, length 2. Pass $t$ = 2 finds `baba` at positions 4 to 7, length 4. Pass $t$ = 4 allows the whole string, but `d` never reaches 2 copies, so `full` stays at 3 and the pass gives 0. The winning pass is $t$ = 3, which the trace below follows.

- At $j$ = 0 to 3 the window grows to `cadc` with three different letters. At $j$ = 3 the second `c` arrives, its count becomes 2 and `full` becomes 1.
- At $j$ = 4 the letter `b` enters and `kinds` becomes 4, which is more than $t$ = 3. The window shrinks: `c` leaves, its count drops from 2 to 1 and `full` goes back to 0, then `a` leaves and `kinds` is 3 again. The window is `dcb` at positions 2 to 4.
- At $j$ = 5 the letter `a` enters, `kinds` is 4 again, `d` leaves and the window is `cba` at positions 3 to 5. The troublemaker `d` is gone for good.
- At $j$ = 6 and 7 the counts of `b` and `a` reach 2, so `full` rises to 1 and then 2.
- At $j$ = 8 the letter `c` reaches 2 copies and `full` is 3, equal to $t$. The window `cbabac` of length 6 qualifies.
- At $j$ = 9 another `c` enters and the window `cbabacc` of length 7 qualifies. This is the best of the pass.

The four passes give 2, 4, 7 and 0, and the largest is 7, the printed answer.

<details><summary>Trace of the run</summary>

```text id="lc395-trace" output-of="letters_k_times_trace.c"
s = "cadcbabacc" (n = 10), k = 2, 4 different letters, so 4 passes
pass t = 1 (at most 1 different letters)
  j = 0: c enters (cnt 1), kinds = 1, full = 0; window 0..0 "c", best = 0
  j = 1: a enters (cnt 1), kinds = 2, full = 0; c leaves (cnt 0), kinds = 1, full = 0; window 1..1 "a", best = 0
  j = 2: d enters (cnt 1), kinds = 2, full = 0; a leaves (cnt 0), kinds = 1, full = 0; window 2..2 "d", best = 0
  j = 3: c enters (cnt 1), kinds = 2, full = 0; d leaves (cnt 0), kinds = 1, full = 0; window 3..3 "c", best = 0
  j = 4: b enters (cnt 1), kinds = 2, full = 0; c leaves (cnt 0), kinds = 1, full = 0; window 4..4 "b", best = 0
  j = 5: a enters (cnt 1), kinds = 2, full = 0; b leaves (cnt 0), kinds = 1, full = 0; window 5..5 "a", best = 0
  j = 6: b enters (cnt 1), kinds = 2, full = 0; a leaves (cnt 0), kinds = 1, full = 0; window 6..6 "b", best = 0
  j = 7: a enters (cnt 1), kinds = 2, full = 0; b leaves (cnt 0), kinds = 1, full = 0; window 7..7 "a", best = 0
  j = 8: c enters (cnt 1), kinds = 2, full = 0; a leaves (cnt 0), kinds = 1, full = 0; window 8..8 "c", best = 0
  j = 9: c enters (cnt 2), kinds = 1, full = 1; window 8..9 "cc" qualifies, best = 2
  pass t = 1 gives 2
pass t = 2 (at most 2 different letters)
  j = 0: c enters (cnt 1), kinds = 1, full = 0; window 0..0 "c", best = 0
  j = 1: a enters (cnt 1), kinds = 2, full = 0; window 0..1 "ca", best = 0
  j = 2: d enters (cnt 1), kinds = 3, full = 0; c leaves (cnt 0), kinds = 2, full = 0; window 1..2 "ad", best = 0
  j = 3: c enters (cnt 1), kinds = 3, full = 0; a leaves (cnt 0), kinds = 2, full = 0; window 2..3 "dc", best = 0
  j = 4: b enters (cnt 1), kinds = 3, full = 0; d leaves (cnt 0), kinds = 2, full = 0; window 3..4 "cb", best = 0
  j = 5: a enters (cnt 1), kinds = 3, full = 0; c leaves (cnt 0), kinds = 2, full = 0; window 4..5 "ba", best = 0
  j = 6: b enters (cnt 2), kinds = 2, full = 1; window 4..6 "bab", best = 0
  j = 7: a enters (cnt 2), kinds = 2, full = 2; window 4..7 "baba" qualifies, best = 4
  j = 8: c enters (cnt 1), kinds = 3, full = 2; b leaves (cnt 1), kinds = 3, full = 1; a leaves (cnt 1), kinds = 3, full = 0; b leaves (cnt 0), kinds = 2, full = 0; window 7..8 "ac", best = 4
  j = 9: c enters (cnt 2), kinds = 2, full = 1; window 7..9 "acc", best = 4
  pass t = 2 gives 4
pass t = 3 (at most 3 different letters)
  j = 0: c enters (cnt 1), kinds = 1, full = 0; window 0..0 "c", best = 0
  j = 1: a enters (cnt 1), kinds = 2, full = 0; window 0..1 "ca", best = 0
  j = 2: d enters (cnt 1), kinds = 3, full = 0; window 0..2 "cad", best = 0
  j = 3: c enters (cnt 2), kinds = 3, full = 1; window 0..3 "cadc", best = 0
  j = 4: b enters (cnt 1), kinds = 4, full = 1; c leaves (cnt 1), kinds = 4, full = 0; a leaves (cnt 0), kinds = 3, full = 0; window 2..4 "dcb", best = 0
  j = 5: a enters (cnt 1), kinds = 4, full = 0; d leaves (cnt 0), kinds = 3, full = 0; window 3..5 "cba", best = 0
  j = 6: b enters (cnt 2), kinds = 3, full = 1; window 3..6 "cbab", best = 0
  j = 7: a enters (cnt 2), kinds = 3, full = 2; window 3..7 "cbaba", best = 0
  j = 8: c enters (cnt 2), kinds = 3, full = 3; window 3..8 "cbabac" qualifies, best = 6
  j = 9: c enters (cnt 3), kinds = 3, full = 3; window 3..9 "cbabacc" qualifies, best = 7
  pass t = 3 gives 7
pass t = 4 (at most 4 different letters)
  j = 0: c enters (cnt 1), kinds = 1, full = 0; window 0..0 "c", best = 0
  j = 1: a enters (cnt 1), kinds = 2, full = 0; window 0..1 "ca", best = 0
  j = 2: d enters (cnt 1), kinds = 3, full = 0; window 0..2 "cad", best = 0
  j = 3: c enters (cnt 2), kinds = 3, full = 1; window 0..3 "cadc", best = 0
  j = 4: b enters (cnt 1), kinds = 4, full = 1; window 0..4 "cadcb", best = 0
  j = 5: a enters (cnt 2), kinds = 4, full = 2; window 0..5 "cadcba", best = 0
  j = 6: b enters (cnt 2), kinds = 4, full = 3; window 0..6 "cadcbab", best = 0
  j = 7: a enters (cnt 3), kinds = 4, full = 3; window 0..7 "cadcbaba", best = 0
  j = 8: c enters (cnt 3), kinds = 4, full = 3; window 0..8 "cadcbabac", best = 0
  j = 9: c enters (cnt 4), kinds = 4, full = 3; window 0..9 "cadcbabacc", best = 0
  pass t = 4 gives 0
longest: 7
```

</details>

### Cost and edge cases {#lc395-cost}

Each pass moves $j$ over $n$ positions and $i$ over at most $n$ positions, and every move does a constant amount of work on 26 counters. A pass therefore takes at most $2n$ moves, and there are at most 26 passes, so the time is at most $26 \cdot 2n$ moves, which is $\Theta(n)$ with a constant factor. For $n$ = 10,000 that is at most 520,000 moves, compared with about 1.3 billion for the brute force. The space is two arrays of 26 integers, which is $\Theta(1)$.

Edge cases, with the values the program gives:

- $k = 1$ accepts the whole string, since every letter is full as soon as it enters. For our example the answer is 10.
- $k = 3$ on our example gives 0. The letter `c` has three copies, but any stretch holding all three also holds `a` and `b` with only two copies each.
- `aaa` with $k = 2$ gives 3, and with $k = 4$ gives 0, because $k$ is larger than the length.
- `aabbc` with $k = 2$ gives 4: the single `c` spoils any stretch that contains it.
- `xyz` with $k = 2$ gives 0, and an empty string gives 0 because the loop over $t$ never runs.
- There is no overflow, since all counts are at most $n$.

> [!NOTE] Interview corner
> **What to say aloud.** The rule is not monotone, so a plain window cannot decide when to shrink. I add a loop over the number of different letters allowed, $t$ from 1 to the number of letters in the string. For each $t$ the window keeps at most $t$ different letters and counts how many of them have at least $k$ copies. The window qualifies when both numbers equal $t$. That is at most 26 linear passes and constant extra space.
>
> **Usual follow-ups.**
> - Divide and conquer: a letter that appears fewer than $k$ times in a piece cannot be inside any qualifying stretch of that piece, so split the piece at every copy of it and solve the parts. In our example `d` is the split point. The worst case is also about 26 levels of linear work.
> - Why loop to the number of different letters and not to 26: a pass with larger $t$ can never reach exactly $t$ letters, so it only wastes time. Using 26 is still correct.
> - Uppercase letters or digits: bigger count tables, the same loop.
> - Why not shrink when some letter is not full: the letter may become full later, so shrinking there could discard the answer. Shrinking is safe only for the rule "at most $t$ letters".
>
> **Classic mistakes.**
> - Running one pass only.
> - Recording a window when `kinds == t` without testing `full == t`.
> - Updating `full` after the decrement on leaving, or before the increment on entering.
> - Treating "at least $k$ copies" as a property of the whole string and not of the stretch.

<Quiz id="q2" />

## The longest window whose values stay within a given spread {#lc1438}

Practise it on LeetCode: 1438. Longest Continuous Subarray With Absolute Diff Less Than or Equal to Limit.

An integer array $a$ of $n$ values (any sign) and a limit $L \ge 0$ are given. We want the length of the longest window of consecutive values whose largest value minus smallest value is at most $L$. For $n = 0$ the answer is 0.

Our example is $a$ = 8 3 5 7 4 9 2 6 with $L = 4$. The window 3 5 7 4 at positions 1 to 4 has largest value 7 and smallest value 3, a spread of 4, so it is allowed and has length 4. Adding the 9 on its right gives a spread of 6, and adding the 8 on its left gives a spread of 5. No window of length 5 is allowed, so the answer is 4.

### Brute force {#lc1438-brute}

Try every start $i$, extend the end $j$ while carrying the largest and smallest value along, and stop extending when the spread exceeds the limit, because it can only grow. When all values are equal nothing stops the inner loop, and the work is $n(n+1)/2$ steps. For $n$ = 100,000 that is about 5 billion steps.

<details><summary>Brute force program</summary>

```c title="bounded_window_brute.c"
#include <stdio.h>

/* Brute force: every start i, every end j; carry the
   largest and smallest value of a[i..j] along and test
   the spread. Longest window that passes. */
int bounded_window_brute(const int a[],
                         int n, int limit)
{
    int i, j, big, small, best = 0;
    for (i = 0; i < n; i++) {
        big = a[i];
        small = a[i];
        for (j = i; j < n; j++) {
            if (a[j] > big)
                big = a[j];
            if (a[j] < small)
                small = a[j];
            if (big - small > limit)
                break;
            if (j - i + 1 > best)
                best = j - i + 1;
        }
    }
    return best;
}

int main(void)
{
    int a[] = {8, 3, 5, 7, 4, 9, 2, 6};
    printf("longest: %d\n", bounded_window_brute(a, 8, 4));
    return 0;
}
```

```text output-of="bounded_window_brute.c"
longest: 4
```

</details>

### The key observation {#lc1438-idea}

The rule "largest minus smallest is at most $L$" is monotone: taking values away from a window can lower the largest value or raise the smallest one, so the spread never grows. A window inside an allowed window is therefore allowed, and the grow-and-shrink scheme applies. The only difficulty is that after the left end moves, the window needs its new largest and smallest value, and a scan of the window at every step would bring back the $n^2$ cost.

The answer is to keep candidates for the largest value in a deque of indices, and the candidates for the smallest value in a second deque. In the first deque, called `hi`, the values fall from front to back. When $a[j]$ enters, every index at the back whose value is smaller than $a[j]$ is removed: it is older than $a[j]$, so it leaves the window first, and while it is inside, $a[j]$ is bigger, so it can never be the largest again. Then $j$ is pushed at the back. The front of `hi` is always the largest value of the window. The deque `lo` is the mirror image: its values rise from front to back, indices with larger values are removed from the back, and its front is the smallest value.

When the spread at the two fronts is more than $L$, the left end $i$ moves right by one. If a front index has now fallen out of the window, that is, it is smaller than $i$, it is removed from the front. Each index is pushed once and removed at most once from each deque, which gives linear time.

### The solution in C {#lc1438-code}

The first part of `bounded_window` sets up the two deques as arrays with a head and a tail counter, so the deque `hi` is the part `hi[hh..ht-1]`. No wrap-around is needed, because each index is pushed only once. The loop over `j` first updates `hi` and `lo` with the entering value. The pop tests use strict comparisons, so equal values stay in the deque, which is also correct.

```c id="lc1438-core"
/* Length of the longest window of a[0..n-1] (n <= MAXN)
   whose largest and smallest values differ by at most
   limit (limit >= 0). hi[] and lo[] are deques of
   indices: hi keeps the candidates for the maximum
   (values falling from front to back), lo the
   candidates for the minimum (values rising). */
int bounded_window(const int a[], int n,
                   int limit)
{
    int hi[MAXN], lo[MAXN];
    int hh = 0, ht = 0, lh = 0, lt = 0;
    int i = 0, j, best = 0;
    for (j = 0; j < n; j++) {
        while (ht > hh && a[hi[ht - 1]] < a[j])
            ht--;       /* beaten, drop it */
        hi[ht++] = j;
        while (lt > lh && a[lo[lt - 1]] > a[j])
            lt--;
        lo[lt++] = j;
```

The second part moves the left end. It cannot run on an empty deque, because $j$ itself is in both deques, and `i` never passes $j$: a window with one value has spread 0, which is at most $L$.

```c id="lc1438-core-b"
        while (a[hi[hh]] - a[lo[lh]] > limit) {
            i++;        /* a[i] leaves */
            if (hi[hh] < i)
                hh++;
            if (lo[lh] < i)
                lh++;
        }
        if (j - i + 1 > best)
            best = j - i + 1;
    }
    return best;
}
```

<details><summary>Full program</summary>

```c title="bounded_window.c"
#include <stdio.h>
#define MAXN 1000

/* Length of the longest window of a[0..n-1] (n <= MAXN)
   whose largest and smallest values differ by at most
   limit (limit >= 0). hi[] and lo[] are deques of
   indices: hi keeps the candidates for the maximum
   (values falling from front to back), lo the
   candidates for the minimum (values rising). */
int bounded_window(const int a[], int n,
                   int limit)
{
    int hi[MAXN], lo[MAXN];
    int hh = 0, ht = 0, lh = 0, lt = 0;
    int i = 0, j, best = 0;
    for (j = 0; j < n; j++) {
        while (ht > hh && a[hi[ht - 1]] < a[j])
            ht--;       /* beaten, drop it */
        hi[ht++] = j;
        while (lt > lh && a[lo[lt - 1]] > a[j])
            lt--;
        lo[lt++] = j;
        while (a[hi[hh]] - a[lo[lh]] > limit) {
            i++;        /* a[i] leaves */
            if (hi[hh] < i)
                hh++;
            if (lo[lh] < i)
                lh++;
        }
        if (j - i + 1 > best)
            best = j - i + 1;
    }
    return best;
}

int main(void)
{
    int a[] = {8, 3, 5, 7, 4, 9, 2, 6};
    printf("longest: %d\n", bounded_window(a, 8, 4));
    return 0;
}
```

</details>

```text id="lc1438-out" output-of="bounded_window.c"
longest: 4
```

<SeeLink src="verify/see/bounded_window.c" output="lc1438-out" label="Step through this in See" />

### Trace on our example {#lc1438-trace}

The trace below lists, for each $j$, the deques as values from front to back.

- At $j$ = 0 the value 8 enters both deques, and the spread is 0. The best is 1.
- At $j$ = 1 the value 3 enters. In `lo` the 8 is larger than 3 and is removed from the back, so `lo` holds 3. In `hi` the 3 is smaller than 8 and stays, so `hi` holds 8 3. The spread is 8 - 3 = 5, which is more than 4, so the left end moves: the 8 leaves, its index 0 is below the new $i$ = 1, so it is removed from the front of `hi`. The spread is 3 - 3 = 0 and the window is position 1 alone.
- At $j$ = 2 the value 5 enters. It removes the 3 from the back of `hi`. The deques are `hi` = 5 and `lo` = 3 5, the spread is 2, and the window 1..2 has length 2.
- At $j$ = 3 the value 7 removes the 5 from `hi`, and the spread is 7 - 3 = 4, allowed. The window 1..3 has length 3.
- At $j$ = 4 the value 4 removes 7 and then 5 from the back of `lo`, because neither can be the smallest while 4 is inside. The spread is still 7 - 3 = 4, and the window 1..4 has length 4. This is the best of the whole run.
- At $j$ = 5 the value 9 removes 4 and 7 from `hi`, and the spread is 9 - 3 = 6. The left end moves four times. When the 3 leaves, the front of `lo` is removed and the smallest is 4, giving a spread of 5. The 5 and the 7 leave next without any front change, since they were removed from the deques earlier. When the 4 leaves, the front of `lo` goes and the spread is 9 - 9 = 0. The window is position 5 alone.
- At $j$ = 6 the value 2 enters. The spread 9 - 2 = 7 is too big, so the 9 leaves, and the window is the position 6 alone.
- At $j$ = 7 the value 6 removes the 2 from `hi`, the spread is 6 - 2 = 4, and the window 6..7 has length 2.

The best length stays 4, which is the printed answer.

<details><summary>Trace of the run</summary>

```text id="lc1438-trace" output-of="bounded_window_trace.c"
n = 8, limit = 4
j = 0: 8 enters; hi = 8 lo = 8; max 8 - min 8 = 0; window 0..0, length 1, best = 1
j = 1: 3 enters; lo drops 8; hi = 8 3 lo = 3; max 8 - min 3 = 5; > 4 so 8 leaves (hi front 8 gone), max 3 - min 3 = 0; window 1..1, length 1, best = 1
j = 2: 5 enters; hi drops 3; hi = 5 lo = 3 5; max 5 - min 3 = 2; window 1..2, length 2, best = 2
j = 3: 7 enters; hi drops 5; hi = 7 lo = 3 5 7; max 7 - min 3 = 4; window 1..3, length 3, best = 3
j = 4: 4 enters; lo drops 7; lo drops 5; hi = 7 4 lo = 3 4; max 7 - min 3 = 4; window 1..4, length 4, best = 4
j = 5: 9 enters; hi drops 4; hi drops 7; hi = 9 lo = 3 4 9; max 9 - min 3 = 6; > 4 so 3 leaves (lo front 3 gone), max 9 - min 4 = 5; > 4 so 5 leaves, max 9 - min 4 = 5; > 4 so 7 leaves, max 9 - min 4 = 5; > 4 so 4 leaves (lo front 4 gone), max 9 - min 9 = 0; window 5..5, length 1, best = 4
j = 6: 2 enters; lo drops 9; hi = 9 2 lo = 2; max 9 - min 2 = 7; > 4 so 9 leaves (hi front 9 gone), max 2 - min 2 = 0; window 6..6, length 1, best = 4
j = 7: 6 enters; hi drops 2; hi = 6 lo = 2 6; max 6 - min 2 = 4; window 6..7, length 2, best = 4
longest: 4
```

</details>

<Quiz id="q3" />

### Cost and edge cases {#lc1438-cost}

The index $j$ moves $n$ times and the index $i$ moves at most $n$ times. Each index is pushed once into each deque and removed at most once from each, from the back or from the front, so the deques perform at most $4n$ moves. The total is $\Theta(n)$ time. The two arrays hold up to $n$ indices each, so the space is $\Theta(n)$. The brute force needs up to $n(n+1)/2$ steps.

Edge cases:

- $L = 0$ asks for the longest run of equal values. For our example it gives 1, for 5 5 5 1 it gives 3, for 4 4 4 4 it gives 4 and for 1 10 1 10 it gives 1.
- A very large $L$, such as 100 on our example, gives $n$ = 8.
- One value, such as 7 with $L = 0$, gives 1.
- An increasing array such as 1 2 3 4 5 with $L = 2$ gives 3.
- Negative values are fine: for -3 -1 -4 2 with $L = 3$ the window -3 -1 -4 has largest value -1 and smallest value -4, a spread of 3, so the answer is 3.
- With 10 1 2 3 10 and $L = 2$ the answer is 3, the middle part.
- An empty array gives 0, because the loop never runs.
- Overflow: the difference of two `int` values near the ends of the range can overflow, so use `long` for the difference when values can span the whole range. The code in this chapter assumes moderate values.
- The array size: the two arrays hold `MAXN` entries, which is 1000 here. For $n$ = 100,000 allocate them with `malloc`.

> [!NOTE] Interview corner
> **What to say aloud.** The rule is monotone, so I use a grow-and-shrink window. The window needs its largest and smallest value in constant time, so I keep two monotonic deques of indices: falling values for the largest, rising values for the smallest. A new value removes the beaten candidates from the back, and an index that has left the window is removed from the front. Each index enters and leaves each deque once, so the time is linear and the space is linear.
>
> **Usual follow-ups.**
> - Why a removed candidate can never matter again: it is older than the value that beat it, so it leaves the window first.
> - One deque instead of two: the largest and the smallest need opposite orders, so one deque is not enough.
> - A balanced tree or a multiset of the window: $O(n \log n)$ and also accepted, while the deques give the linear answer.
> - The largest value of every fixed-length window: the same `hi` deque alone.
> - Why `i` never passes `j`: a single value has spread 0, which is at most $L$.
>
> **Classic mistakes.**
> - A pop test in the wrong direction for one of the deques.
> - Removing the front when its index equals $i$ and not when it is below $i$, which throws away an index that is still in the window.
> - Recording `j - i` and not `j - i + 1`.
> - Scanning the window for the largest and smallest value at every step, which is $n^2$.
> - Storing values and not indices, so that the front cannot tell which copy has left.

<Quiz id="q4" />

## What the two problems share {#shared}

Both problems started from a window rule that the plain scheme could not handle. The letter rule was not monotone, and fixing the number of different letters, then looping over that number, made it monotone at the price of up to 26 passes. The spread rule was monotone but needed the largest and smallest value of the window at every step, and two monotonic deques supplied them in constant amortised time. In both cases the question to ask first is whether a smaller window inside an allowed window is always allowed, and the second question is what the window must remember to test the rule quickly.

As an exercise, solve the first problem by divide and conquer: find a letter with fewer than $k$ copies in the current piece, split the piece at its copies, and compare the result with the passes above. In the second problem, print the largest value of every window of length 3 using the `hi` deque alone.

<Quiz id="q5" />
