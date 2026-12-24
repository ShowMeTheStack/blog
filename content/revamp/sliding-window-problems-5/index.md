---
title: "Sliding Window 5: Longest Window with K Kinds and Window That Is a Permutation"
slug: "sliding-window-problems-5"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two sliding window problems in C: the longest substring with at most k different characters, solved with a window that grows and shrinks, and a search for a window of the text that is a rearrangement of a pattern, solved with a fixed window of letter counts."
tags: [data-structures, algorithms, interview-problems, sliding-window, c]
series: "Data Structures and Algorithms"
series_order: 38
teaches: [lc340-longest-substring-with-at-most-k-distinct-characters, lc567-permutation-in-string]
mentions: [sliding-window-fixed, sliding-window-variable]
prerequisites: [array-problem-patterns, sliding-window-problems-4]
merged_from: []
---

A sliding window keeps two indices, `lo` and `hi`, that mark a run of neighbouring elements, and it moves them forward without ever stepping back. The [array patterns chapter](/array-problem-patterns#variable-window) describes two shapes. In a variable window the right end grows, and the left end moves up while the rule of the problem is broken. In a [fixed window](/array-problem-patterns#fixed-window) the length stays the same, and each step lets one element enter and one leave, so whatever we remember about the window can be updated in constant time instead of being rebuilt. The [previous chapter](/sliding-window-problems-4) counted different kinds of characters with a small count array for the case of at most 2 kinds.

This chapter has two problems. The first is the variable window with the kinds counter generalised from 2 to any number k. The second is the fixed window, with letter counts as the thing we keep up to date.

## The longest substring with at most k different characters {#lc340}

Practise it on LeetCode: 340. Longest Substring with At Most K Distinct Characters.

We are given a string `s` and a number k that is zero or more. A substring is a run of neighbouring characters of `s`. We want the length of the longest substring that contains at most k different characters. Repeats are allowed, and capital and small letters count as different characters.

Take `s = "abaccbbcbd"`, which has 10 characters, and k = 2. The substring `ccbbcb`, which is `s[3..8]`, uses only the characters c and b and has length 6. No longer substring has two or fewer kinds, so the answer is 6. With k = 1 the answer is 2 (`cc` or `bb`), with k = 4 it is 10 because the whole string uses only a, b, c and d, and with k = 0 it is 0 because no character is allowed at all.

### Brute force {#lc340-brute}

The direct method looks at every substring `s[lo..hi]`, counts its different characters from scratch with a `seen` array of 256 flags, and keeps the longest one whose count is at most k. Our string has 55 substrings. In general a string of length n has $n(n+1)/2$ of them, and each is scanned in time proportional to its length. For n = 1000 that is 500,500 substrings, and the total work grows like $n^3/6$, so the method is cubic in n and far too slow once n reaches the tens of thousands.

<details><summary>Brute force program</summary>

```c title="k_kinds_brute.c"
#include <stdio.h>
#include <string.h>

/* Every substring s[lo..hi]: count its characters from
   scratch, keep the longest with at most k kinds. */
int k_kinds_brute(const char *s, int k)
{
    int n = (int)strlen(s);
    int lo, hi, i, len, best = 0;
    for (lo = 0; lo < n; lo++) {
        for (hi = lo; hi < n; hi++) {
            int seen[256] = {0}, kinds = 0;
            for (i = lo; i <= hi; i++) {
                int c = (unsigned char)s[i];
                if (!seen[c])
                    kinds++;
                seen[c] = 1;
            }
            len = hi - lo + 1;
            if (kinds <= k && len > best)
                best = len;
        }
    }
    return best;
}

int main(void)
{
    printf("longest with 2 kinds: %d\n", k_kinds_brute("abaccbbcbd", 2));
    return 0;
}
```

```text output-of="k_kinds_brute.c"
longest with 2 kinds: 6
```

</details>

### The key observation {#lc340-idea}

The property "at most k different characters" survives shrinking. If a window has it, then every window inside it has it too, because removing characters can only remove kinds. This is the same situation as in the [variable window section](/array-problem-patterns#variable-window): when the rule breaks after we add a character on the right, removing characters on the left repairs it, and the repaired window is the longest valid window that ends at the current position.

To test the rule quickly we keep `count[c]` for every character in the window and a number `kinds` that says how many entries of `count` are above zero. When a character enters and its count goes from 0 to 1, `kinds` goes up by one. When a character leaves and its count goes from 1 to 0, `kinds` goes down by one. Every other change to a count leaves `kinds` alone. Both indices only move forward, so no character enters more than once or leaves more than once.

<Quiz id="q1" />

### The solution in C {#lc340-code}

The function walks `hi` over the string. The line `int c = (unsigned char)s[hi];` turns the character into a number from 0 to 255 so that it is a safe index into `count`; a plain `char` can be negative for bytes above 127 on some machines. If `count[c]` is zero before the increment, a new kind has entered, so `kinds` is increased. The `while` loop then removes characters from the left for as long as `kinds` exceeds k: it lowers `count[d]`, lowers `kinds` when that count reaches zero, and moves `lo` up by one. After the loop the window `s[lo..hi]` has at most k kinds and is the longest such window ending at `hi`, so its length `hi - lo + 1` is compared with `best`.

```c id="lc340-core"
int k_kinds(const char *s, int k)
{
    int count[256] = {0};  /* per char */
    int lo = 0, hi, kinds = 0, best = 0;
    for (hi = 0; s[hi] != '\0'; hi++) {
        int c = (unsigned char)s[hi];
        if (count[c] == 0)
            kinds++;  /* new kind */
        count[c]++;
        while (kinds > k) {  /* shrink */
            int d = (unsigned char)s[lo];
            count[d]--;
            if (count[d] == 0)
                kinds--;  /* kind gone */
            lo++;
        }
        if (hi - lo + 1 > best)
            best = hi - lo + 1;
    }
    return best;
}
```

<details><summary>Full program</summary>

```c title="k_kinds.c"
#include <stdio.h>

/* Length of the longest substring of s that holds
   at most k different characters. */
int k_kinds(const char *s, int k)
{
    int count[256] = {0};  /* per char */
    int lo = 0, hi, kinds = 0, best = 0;
    for (hi = 0; s[hi] != '\0'; hi++) {
        int c = (unsigned char)s[hi];
        if (count[c] == 0)
            kinds++;  /* new kind */
        count[c]++;
        while (kinds > k) {  /* shrink */
            int d = (unsigned char)s[lo];
            count[d]--;
            if (count[d] == 0)
                kinds--;  /* kind gone */
            lo++;
        }
        if (hi - lo + 1 > best)
            best = hi - lo + 1;
    }
    return best;
}

int main(void)
{
    printf("longest with 2 kinds: %d\n", k_kinds("abaccbbcbd", 2));
    return 0;
}
```

</details>

```text id="lc340-out" output-of="k_kinds.c"
longest with 2 kinds: 6
```

<SeeLink src="verify/see/k_kinds.c" output="lc340-out" label="Step through this in See" />

### Trace on our example {#lc340-trace}

The first table below follows the loop on `abaccbbcbd` with k = 2. Read each row after the shrink step has finished.

At `hi` = 0, 1 and 2 the characters a, b and a enter. Only two kinds appear, so nothing leaves and `best` grows to 3 with the window `aba`. At `hi` = 3 the character c enters and `kinds` becomes 3, which is too many. The loop removes a and then b: the first removal only lowers `count[a]` from 2 to 1, and the second takes `count[b]` from 1 to 0, so `kinds` returns to 2. The window is `ac`, with `lo` = 2, and `best` stays at 3.

At `hi` = 5 the character b enters, again making 3 kinds, and the loop removes one a, which was the only a left in the window, so `kinds` returns to 2. From `hi` = 6 to `hi` = 8 the characters b, c and b enter without any trouble, and `best` rises to 4, 5 and 6 with the window `ccbbcb`. At `hi` = 9 the character d enters and 3 kinds appear. To get rid of one kind the loop must remove five characters, c, c, b, b and c, before the count of c reaches zero, which leaves the window `bd`. The answer stays at 6. Over the whole run 8 characters left the window, and the program prints the same value as the brute force.

<details><summary>Trace of the run</summary>

```text id="lc340-trace" output-of="k_kinds_trace.c"
s = abaccbbcbd, k = 2
hi s[hi] kinds  shrink (leaves)  lo  window      a b c d  len  best
 0   a      1   none             0  a           1 0 0 0    1     1
 1   b      2   none             0  ab          1 1 0 0    2     2
 2   a      2   none             0  aba         2 1 0 0    3     3
 3   c      3   ab               2  ac          1 0 1 0    2     3
 4   c      2   none             2  acc         1 0 2 0    3     3
 5   b      3   a                3  ccb         0 1 2 0    3     3
 6   b      2   none             3  ccbb        0 2 2 0    4     4
 7   c      2   none             3  ccbbc       0 2 3 0    5     5
 8   b      2   none             3  ccbbcb      0 3 3 0    6     6
 9   d      3   ccbbc            8  bd          0 1 0 1    2     6
longest with 2 kinds: 6
```

</details>

<Quiz id="q2" />

### Cost and edge cases {#lc340-cost}

**Complexity.** The index `hi` moves n times. The index `lo` moves forward at most n times in total, because it never moves back and can never pass `hi`. Each move changes one count and perhaps `kinds`, which takes constant time. The loop therefore does at most $2n$ moves, which is $\Theta(n)$ time. In our run `hi` moved 10 times and `lo` moved 8 times. The inner `while` may run for many iterations at a single `hi`, as it did for 5 iterations at the last position, but those iterations are paid for by the characters that entered earlier. The extra space is the 256 counters, which does not depend on n, so it is $\Theta(1)$.

**Edge cases.** All of these give the results in the table, which comes from running the same function.

| `s` | k | answer |
|---|---|---|
| `abaccbbcbd` | 0 | 0 |
| (empty string) | 2 | 0 |
| `z` | 1 | 1 |
| `aaaaa` | 1 | 5 |
| `abcdef` | 3 | 3 |
| `aAaAa` | 1 | 1 |

With k = 0 every entering character makes `kinds` exceed 0, the loop removes it again, and the window is always empty. A string of repeated characters counts as one kind, and a k larger than the number of different characters in `s` returns the length of the whole string. Because case matters, `aAaAa` has two kinds, so with k = 1 the longest window is a single character.

> [!NOTE] Interview corner
> **Say aloud.** "The longest window with a property that survives shrinking, so I grow on the right and shrink on the left. I keep a frequency array and a count of different characters that changes only when a count goes from 0 to 1 or from 1 to 0. Each index moves forward at most n times, so the time is linear, and the space is constant for a fixed alphabet."
>
> **Usual follow-ups.**
> - Return the substring itself: remember `lo` whenever `best` is updated.
> - Count all substrings with at most k kinds: add `hi - lo + 1` to a total after each shrink, since every window ending at `hi` and starting at or after `lo` is valid.
> - Exactly k kinds: the answer for at most k, compared with the answer for at most k - 1, gives a way to count them; a second window is the other way.
> - A large alphabet such as Unicode: replace the array with a table that maps each character to its count, and keep the same logic.
>
> **Classic mistakes.** Using `if` instead of `while` for the shrink, so the window can stay invalid. Changing `kinds` every time a count changes instead of only at 0 and 1, which makes `kinds` wrong and lets `lo` run past the end of the string. Using a signed `char` as an array index. Forgetting k = 0. Recording `best` before the shrink has finished.

<Quiz id="q3" />

## A window that is a rearrangement of the pattern {#lc567}

Practise it on LeetCode: 567. Permutation in String.

We are given a pattern `p` of length m and a text `s` of length n, both made of lowercase letters. A rearrangement of `p` has the same letters with the same counts in any order. We want to know whether some window of `s` of length m is a rearrangement of `p`. Our function returns the start position of the first such window, or -1 when there is none, so a yes or no answer is "the result is at least 0". If m is larger than n, the answer is -1.

Our example is `p = "abc"`, so m = 3, and `s = "aabbbcbacb"` with n = 10. There are $n - m + 1 = 8$ windows of length 3. The windows `aab`, `abb`, `bbb`, `bbc` and `bcb` each lack a letter or repeat one. The window `cba`, which is `s[5..7]`, has one a, one b and one c, so the answer is 5. The later windows `bac` and `acb` would match too, but we stop at the first.

### Brute force {#lc567-brute}

For every start `i` the program counts the letters of `p` and of `s[i..i+m-1]` from scratch and compares the 26 counts. That is about $2m + 26$ steps for each of the $n - m + 1$ starts. With n = 10,000 and m = 5000 there are 5001 starts, each costing 10,026 steps, which is 50,140,026 steps in all. Sorting every window and comparing it with the sorted pattern would be slower still.

<details><summary>Brute force program</summary>

```c title="perm_window_brute.c"
#include <stdio.h>
#include <string.h>

/* Every start i: count the letters of p and of s[i..i+m-1]
   from scratch and compare all 26. */
int perm_window_brute(const char *p,
                      const char *s)
{
    int m = (int)strlen(p);
    int n = (int)strlen(s), i, j, c;
    for (i = 0; i + m <= n; i++) {
        int need[26] = {0}, have[26] = {0};
        int ok = 1;
        for (j = 0; j < m; j++) {
            need[p[j] - 'a']++;
            have[s[i + j] - 'a']++;
        }
        for (c = 0; c < 26; c++)
            if (need[c] != have[c])
                ok = 0;
        if (ok)
            return i;
    }
    return -1;
}

int main(void)
{
    printf("window found at %d\n", perm_window_brute("abc", "aabbbcbacb"));
    return 0;
}
```

```text output-of="perm_window_brute.c"
window found at 5
```

</details>

### The key observation {#lc567-idea}

Two strings are rearrangements of each other exactly when their 26 letter counts agree. A set of letters is not enough, because `aab` and `abb` use the same letters with different counts. Since the window always has length m, a slide by one position removes one letter on the left and adds one on the right, which changes exactly two counters. We compare the window's 26 counts with the pattern's counts after each slide and report the first window where they agree.

<Quiz id="q4" />

### The solution in C {#lc567-code}

The program uses two arrays of 26 counters. `need` holds the letter counts of `p` and never changes, and `have` holds the letter counts of the current window. The helper `same` returns 1 when all 26 pairs of counters agree (its code is in the full program below). After the guard for m larger than n, the first loop fills `need` from `p` and `have` from the first m letters of `s`. The first window is tested before the main loop, and if it matches the answer is 0.

In the main loop `i` is the index of the letter that enters. The letter `s[i]` is counted in, the letter `s[i - m]` is counted out, and the window is now `s[i-m+1..i]`. If the counts agree, its start is `i - m + 1`. Writing `i - m` there would be off by one, and starting the loop at 0 instead of m would read before the string.

```c id="lc567-core"
/* p and s hold lowercase letters. Returns the start of the
   first window of s that is a rearrangement of p, or -1. */
int perm_window(const char *p, const char *s)
{
    int need[26] = {0}, have[26] = {0};
    int m = (int)strlen(p);
    int n = (int)strlen(s), i;
    if (m > n)
        return -1;
    for (i = 0; i < m; i++) {
        need[p[i] - 'a']++;
        have[s[i] - 'a']++;
    }
    if (same(need, have))
        return 0;
    for (i = m; i < n; i++) {  /* slide */
        have[s[i] - 'a']++;  /* enters */
        have[s[i - m] - 'a']--; /* leaves */
        if (same(need, have))
            return i - m + 1;
    }
    return -1;
}
```

<details><summary>Full program</summary>

```c title="perm_window.c"
#include <stdio.h>
#include <string.h>

/* 1 if the two letter counts agree for all 26 letters. */
static int same(const int *x, const int *y)
{
    int c;
    for (c = 0; c < 26; c++)
        if (x[c] != y[c])
            return 0;
    return 1;
}

/* p and s hold lowercase letters. Returns the start of the
   first window of s that is a rearrangement of p, or -1. */
int perm_window(const char *p, const char *s)
{
    int need[26] = {0}, have[26] = {0};
    int m = (int)strlen(p);
    int n = (int)strlen(s), i;
    if (m > n)
        return -1;
    for (i = 0; i < m; i++) {
        need[p[i] - 'a']++;
        have[s[i] - 'a']++;
    }
    if (same(need, have))
        return 0;
    for (i = m; i < n; i++) {  /* slide */
        have[s[i] - 'a']++;  /* enters */
        have[s[i - m] - 'a']--; /* leaves */
        if (same(need, have))
            return i - m + 1;
    }
    return -1;
}

int main(void)
{
    printf("window found at %d\n", perm_window("abc", "aabbbcbacb"));
    return 0;
}
```

</details>

```text id="lc567-out" output-of="perm_window.c"
window found at 5
```

<SeeLink src="verify/see/perm_window.c" output="lc567-out" label="Step through this in See" />

### Trace on our example {#lc567-trace}

Step 0 is the first window, `aab`, whose counts are a = 2, b = 1 and c = 0. They differ from `need`, which is one of each. Step 1 reads `s[3]`, a b, and drops `s[0]`, an a, giving `abb` with a = 1, b = 2 and c = 0. Step 2 adds another b and drops an a, which gives `bbb`. Step 3 brings in the first c at index 5 and drops a b, leaving `bbc`. Step 4 adds a b and drops a b, so the counts of `bcb` equal those of `bbc`. Step 5 adds the a at index 7 and drops a b, and the window `cba` has one of each letter. The comparison now says yes, and the function returns $7 - 3 + 1 = 5$. The 23 letters that do not appear in either string have counter 0 on both sides, so the comparison always passes for them.

<details><summary>Trace of the run</summary>

```text id="lc567-trace" output-of="perm_window_trace.c"
p = abc (m = 3), s = aabbbcbacb (n = 10)
need: a=1 b=1 c=1
step  i enters leaves  window  have a b c  same
   0  -   -      -       aab     2 1 0    no
   1  3   b      a       abb     1 2 0    no
   2  4   b      a       bbb     0 3 0    no
   3  5   c      b       bbc     0 2 1    no
   4  6   b      b       bcb     0 2 1    no
   5  7   a      b       cba     1 1 1    yes
window found at 5
```

</details>

### Cost and edge cases {#lc567-cost}

**Complexity.** Counting `p` and the first window takes m steps. Each of the remaining $n - m$ slides does 2 counter updates and one comparison of 26 counters, so the total is at most $m + 28(n - m)$, which is below $28n$. That is $\Theta(n)$ time, and the 26 is a constant. The space is two arrays of 26 integers. A refinement keeps a running number of letters whose counts currently agree, which removes the 26-step comparison; the simple comparison is already linear.

**Edge cases.** The results below come from running the same function.

| `p` | `s` | result |
|---|---|---|
| `abc` | `aabbbcbcbb` | -1 |
| `a` | `a` | 0 |
| `ab` | `a` | -1 |
| `aab` | `baa` | 0 |
| `aab` | `abab` | 0 |
| `abc` | (empty text) | -1 |
| `zz` | `azzb` | 1 |

A pattern longer than the text is rejected by the guard, so no letter beyond the end of `s` is read. A pattern equal to the text matches at 0. Repeated letters in the pattern need no special code, because `need` records two a's for `aab`. In the near miss `abc` against `aabbbcbcbb` the letter c appears but never within three positions of an a, so no window matches. We assume m is at least 1.

> [!NOTE] Interview corner
> **Say aloud.** "Two strings are rearrangements when their letter counts are equal. I slide a window of the pattern's length over the text, update the counts when one letter enters and one leaves, and compare the 26 counts after each slide. That is linear time and constant space."
>
> **Usual follow-ups.**
> - Avoid the 26-step comparison: keep a counter of how many letters already agree and adjust it when a count changes.
> - Uppercase letters or any byte: use 256 counters, or a table from character to count.
> - Return every matching position: do not stop at the first match, record each start instead.
> - Sorting each window: this works but costs $m \log m$ per window, which is slower.
>
> **Classic mistakes.** Comparing sets of letters instead of counts. Forgetting to remove the leaving letter. Returning `i` or `i - m` in place of `i - m + 1`. Skipping the test of the first window. Reading past the text when m is larger than n.

<Quiz id="q5" />

## Two windows, two kinds of memory {#shapes}

In both problems the window moves forward and a small table of counts describes what is inside it. In the first problem the window length varies and the table is read through the single number `kinds`. In the second the length is fixed at m and the table is compared with a second table. A useful habit before coding is to ask which of the two shapes the statement describes: "longest" or "shortest" with a rule that shrinking preserves suggests a variable window, while "every window of length m" suggests a fixed one.

As an exercise, change the first function so that it returns the number of substrings with at most k different characters. After the shrink, every substring that ends at `hi` and starts between `lo` and `hi` is valid, which is `hi - lo + 1` of them.

<Quiz id="q6" />
