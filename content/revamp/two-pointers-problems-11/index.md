---
title: "Two Pointers, Round 2, 11: Strings One Edit Apart and Longest Mountain Run"
slug: "two-pointers-problems-11"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two forward-moving pointers solve two string and array problems in linear time: deciding whether two strings are exactly one edit apart, and finding the longest mountain in an array."
tags: [data-structures, algorithms, interview-problems, two-pointers, c]
series: "Data Structures and Algorithms"
series_order: 203
teaches: [lc161-one-edit-distance, lc845-longest-mountain-in-array]
mentions: [two-pointers, opposite-end-pointers, read-write-pointers, two-sum-sorted]
prerequisites: [array-problem-patterns, two-pointers-problems-10]
merged_from: []
---

Two strings or one array can be scanned with two indices that both move forward. The idea comes from the [two pointers](/array-problem-patterns#two-sum-sorted) chapter, and the [read and write pointers](/array-problem-patterns#read-write) section covers the case where both indices travel in the same direction. This chapter has two problems of that kind. In the first, one pointer walks each of two strings in step, and the only freedom is a single skip. In the second, a base pointer marks where a mountain may start and a second pointer walks over it, after which the base jumps to the place where the walk stopped.

## Exactly one edit apart {#lc161}

Practise it on LeetCode: 161. One Edit Distance.

Given two strings $s$ and $t$, decide whether $t$ is exactly one edit away from $s$. One edit is the insertion of one character, the deletion of one character, or the replacement of one character by a different one. Equal strings are zero edits apart, so for them the answer is no.

For $s$ = `banana` and $t$ = `banna` the answer is yes: deleting the `a` at position 3 of `banana` gives `banna`. The lengths are 6 and 5. Before reading on, ask which of the three kinds of edit can possibly work for these lengths, and where in the string it has to happen. Only a deletion from $s$ can shorten it by one, and the next sections show that it has to happen at the first position where the two strings differ.

### Brute force {#lc161-brute}

The direct method builds every string that is one edit away from $s$ and compares each with $t$. There are 25 replacements per position (the other 25 letters of the alphabet; replacing a letter by itself would make equal strings answer yes), 26 insertions at each of the $n + 1$ gaps, and $n$ deletions. That makes $25n + 26(n + 1) + n = 52n + 26$ candidates. For $n = 6$ the program below prints 338. Each candidate takes $\Theta(n)$ time to build and compare, so the total is $\Theta(n^2)$, which is wasteful when a single pass over the two strings can decide.

<details><summary>Brute force program</summary>

```c title="one_edit_brute.c"
#include <stdio.h>
#include <string.h>

#define MAXN 64

/* Brute force: build every string that is
   exactly one edit away from s (replace a
   letter by a different one, insert a letter,
   delete a letter) and compare each one with
   t. Lower case letters only. */
int one_edit_brute(const char s[],
                   const char t[])
{
    char u[MAXN + 2];
    int n = (int)strlen(s), i, c;
    for (i = 0; i < n; i++)    /* replace */
        for (c = 'a'; c <= 'z'; c++) {
            if (c == s[i])
                continue;  /* s itself */
            strcpy(u, s);
            u[i] = (char)c;
            if (strcmp(u, t) == 0)
                return 1;
        }
    for (i = 0; i <= n; i++)   /* insert */
        for (c = 'a'; c <= 'z'; c++) {
            memcpy(u, s, (size_t)i);
            u[i] = (char)c;
            strcpy(u + i + 1, s + i);
            if (strcmp(u, t) == 0)
                return 1;
        }
    for (i = 0; i < n; i++) {  /* delete */
        memcpy(u, s, (size_t)i);
        strcpy(u + i, s + i + 1);
        if (strcmp(u, t) == 0)
            return 1;
    }
    return 0;
}

int main(void)
{
    const char *s = "banana", *t = "banna";
    int n = (int)strlen(s);
    printf("%s and %s: %s\n", s, t,
           one_edit_brute(s, t) ? "yes" : "no");
    printf("candidates tried at most: %d\n",
           25 * n + 26 * (n + 1) + n);
    return 0;
}
```

```text output-of="one_edit_brute.c"
banana and banna: yes
candidates tried at most: 338
```

</details>

### The key observation {#lc161-idea}

If the lengths differ by 2 or more, no single edit can bridge them, so the answer is no. Otherwise walk $i$ over $s$ and $j$ over $t$ together while the characters agree. The one edit has to sit at the first mismatch. An edit made earlier would change a part that already matches. An edit made later leaves `s[i]` and `t[j]` facing each other with different values, and one edit cannot repair that as well. So the first mismatch pins the edit down, and there is nothing to try.

At the mismatch there are three cases. If $s$ is longer, `s[i]` is the extra character, so skip it by moving $i$. If $t$ is longer, `t[j]` is the extra one, so move $j$. If the lengths are equal, the edit is a replacement, so move both. The edit is now used up, which means the two remaining tails must be identical, and a second walk checks that. The answer is yes when both pointers reach the ends of their strings together.

Two special cases fall out of the same logic. If the first walk finds no mismatch and the lengths differ by 1, the extra character is the last one and the answer is yes. If it finds no mismatch and the lengths are equal, the strings are the same, and the answer is no.

### The solution in C {#lc161-code}

The function is shown in two parts. The first part measures the lengths, rejects lengths that are too far apart and walks to the first mismatch.

```c id="lc161-core"
int one_edit(const char s[], const char t[])
{
    int n = (int)strlen(s);
    int m = (int)strlen(t);
    int i = 0, j = 0;
    if (n - m > 1 || m - n > 1)
        return 0;
    while (i < n && j < m && s[i] == t[j]) {
        i++;
        j++;
    }
    if (i == n && j == m)
        return 0;         /* equal */
```

The second part spends the one edit and checks that the tails agree. The comment on each branch says which edit it stands for.

```c id="lc161-core-b"
    if (n > m)
        i++;              /* delete s[i] */
    else if (m > n)
        j++;              /* insert t[j] */
    else {
        i++;              /* replace s[i] */
        j++;
    }
    while (i < n && j < m && s[i] == t[j]) {
        i++;
        j++;
    }
    return i == n && j == m;
}
```

<details><summary>Full program</summary>

```c title="one_edit.c"
#include <stdio.h>
#include <string.h>

/* 1 if exactly one edit (insert one character,
   delete one, or replace one) turns s into t.
   Equal strings give 0: that is 0 edits. */
int one_edit(const char s[], const char t[])
{
    int n = (int)strlen(s);
    int m = (int)strlen(t);
    int i = 0, j = 0;
    if (n - m > 1 || m - n > 1)
        return 0;
    while (i < n && j < m && s[i] == t[j]) {
        i++;
        j++;
    }
    if (i == n && j == m)
        return 0;         /* equal */
    if (n > m)
        i++;              /* delete s[i] */
    else if (m > n)
        j++;              /* insert t[j] */
    else {
        i++;              /* replace s[i] */
        j++;
    }
    while (i < n && j < m && s[i] == t[j]) {
        i++;
        j++;
    }
    return i == n && j == m;
}

int main(void)
{
    const char *s = "banana", *t = "banna";
    printf("%s and %s: %s\n", s, t,
           one_edit(s, t) ? "yes" : "no");
    return 0;
}
```

</details>

```text id="lc161-out" output-of="one_edit.c"
banana and banna: yes
```

<SeeLink src="verify/see/one_edit.c" output="lc161-out" label="Step through this in See" />

### Trace on our example {#lc161-trace}

The program prints yes for the example. The trace below follows the pointers on `banana` and `banna`. The first three steps compare `b`, `a` and `n`, which agree, so both pointers move. At step 4 the pointers are $i = 3$ and $j = 3$, where `s[3]` is `a` and `t[3]` is `n`. The strings differ, and $s$ is the longer one, so the `a` in $s$ is the deleted character and only $i$ moves. After that the edit is used up. Steps 5 and 6 compare `n` with `n` and `a` with `a`, both equal. At the end $i = 6$ equals the length of $s$ and $j = 5$ equals the length of $t$, so both strings are used up together and the answer is yes.

<details><summary>Trace of the run</summary>

```text id="lc161-trace" output-of="trace_one_edit.c"
s = banana (n = 6), t = banna (m = 5)
lengths differ by 1: possible
step  i  j  s[i] t[j]  action
   1  0  0   b    b   equal, both move
   2  1  1   a    a   equal, both move
   3  2  2   n    n   equal, both move
   4  3  3   a    n   differ, s is longer: delete s[3], i++
the one edit is used; the rest must match exactly
   5  4  3   n    n   equal, both move
   6  5  4   a    a   equal, both move
end: i = 6 (n = 6), j = 5 (m = 5): both used up, yes
```

</details>

### Cost and edge cases {#lc161-cost}

Both pointers only move forward, and every step moves at least one of them. The two walks therefore take at most $n + m$ steps in total, plus the two calls to `strlen`, so the time is $\Theta(n + m)$ and the extra memory is $\Theta(1)$. The brute force needed $\Theta(n^2)$.

The edge cases all follow from the loop conditions, which test `i < n && j < m` before reading a character:

- Two empty strings are equal, so the answer is no. The empty string and `a` give yes, because one insertion or one deletion does it.
- `a` and `b` give yes (one replacement), and `a` and `a` give no.
- `ab` and `ba` give no: a swap of neighbours costs two edits.
- `abc` and `abcd` give yes. The walk finds no mismatch, and the length difference of 1 decides. `abc` and `xabc` give yes too, with the mismatch at position 0.
- `abc` and `a` differ in length by 2, so the answer is no without any walk.
- `aaa` and `aaaa` give yes. The walk finds no mismatch, and the extra `a` counts as being at the end.
- `abcde` and `abxde` give yes (one replacement in the middle), while `abcde` and `abxye` give no (two replacements).

> [!NOTE] Interview corner
> **What to say aloud.** If the lengths differ by 2 or more, the answer is no. Otherwise I walk both strings to the first mismatch, because the edit must be there. I skip one character in the longer string, or one in each string for a replacement, then the tails must be identical and both pointers must end together. This takes $O(n + m)$ time and $O(1)$ space.
>
> **Follow-ups.** Exactly $k$ edits is the edit distance problem, which needs dynamic programming. Returning which edit it was is easy, since the branch taken at the mismatch tells you. Comparing the tails with `strncmp` is equally fast, and the explicit loop keeps the two pointers visible. For a case-insensitive comparison, lower-case both characters inside each comparison. For Unicode text, compare code points, because a multi-byte character would otherwise count as several edits.
>
> **Classic mistakes.** Answering yes for equal strings. Skipping the length check and then reading past the shorter string. Moving only one pointer in the replacement case. Comparing the tails from the old $i$ and $j$ instead of the skipped positions. Calling `strlen` inside the loop condition, which makes the loop quadratic.

<Quiz id="q1" />
<Quiz id="q2" />

## The longest mountain run {#lc845}

Practise it on LeetCode: 845. Longest Mountain in Array.

An array of integers is given. A mountain is a piece of 3 or more neighbouring elements that strictly rises up to a peak and then strictly falls. The peak is neither the first nor the last element of the piece, and equal neighbours break a mountain. The task is to return the length of the longest mountain, or 0 if there is none.

Take the array `2 1 4 7 3 2 5 6 1 1`, which has 10 elements. The piece `1 4 7 3 2` at indices 1 to 5 is a mountain of length 5 with its peak 7 at index 3. A second mountain, `2 5 6 1` at indices 5 to 8, has length 4. The 2 at index 5 ends the first mountain and starts the second. The answer is 5. The piece of the first mountain ends at index 5, so ask where the next mountain can start. Indices 2, 3 and 4 lie on the slopes of the first mountain, and the only possible start is the valley itself.

### Brute force {#lc845-brute}

The brute force tests every piece $a[i..j]$ with at least 3 elements and scans each from scratch: climb while the values rise, check that the peak is strictly inside, then fall to the end. There are about $n^2/2$ pieces and each scan costs up to $n$ steps, so the total is $\Theta(n^3)$. A smarter version scans once per start $i$, climbing and then descending, and costs $\Theta(n^2)$. On a strictly rising array every start walks to the end, so even that version stays quadratic.

<details><summary>Brute force program</summary>

```c title="longest_mountain_brute.c"
#include <stdio.h>

/* 1 if a[i..j] rises strictly to a peak
   strictly inside, then falls strictly to
   the end. */
static int is_mountain(const int a[],
                       int i, int j)
{
    int k = i;
    while (k < j && a[k] < a[k + 1])
        k++;
    if (k == i || k == j)
        return 0;
    while (k < j && a[k] > a[k + 1])
        k++;
    return k == j;
}

/* Brute force: every piece a[i..j] of length
   3 or more, each one scanned from scratch. */
int longest_mountain_brute(const int a[],
                           int n)
{
    int i, j, best = 0;
    for (i = 0; i < n; i++)
        for (j = i + 2; j < n; j++)
            if (j - i + 1 > best
                && is_mountain(a, i, j))
                best = j - i + 1;
    return best;
}

int main(void)
{
    int a[] = {2, 1, 4, 7, 3, 2, 5, 6, 1, 1};
    printf("longest mountain: %d\n",
           longest_mountain_brute(a, 10));
    return 0;
}
```

```text output-of="longest_mountain_brute.c"
longest mountain: 5
```

</details>

### The key observation {#lc845-idea}

Keep a `base` pointer where a mountain could start, and a walking pointer `i`. If `a[base]` is not below `a[base + 1]`, no mountain starts here, so `base` moves one step. Otherwise `i` climbs while the values rise and stops at the peak. If the values fall after the peak, `i` descends while they fall and stops in the valley, and the piece from `base` to `i` is a mountain whose length is recorded.

The valley is the only place where the next mountain can begin. Everything between the old base and the valley lies on a slope of this mountain, and a mountain starting on a slope would be a part of this one or would have to climb again from the valley. So `base` jumps straight to `i`. When a climb ends at a plateau or at the end of the array, there is no mountain, and `base` still jumps to `i`, since no mountain can start between the old base and the peak either. Every element is passed by `i` a constant number of times and `base` never moves backwards, so the whole scan is linear.

### The solution in C {#lc845-code}

The loop runs while at least 3 elements remain from `base`, because a mountain needs 3. The function is shown in one piece.

```c id="lc845-core"
int longest_mountain(const int a[], int n)
{
    int base = 0, best = 0;
    while (base + 2 < n) {
        int i = base;
        if (a[i] >= a[i + 1]) {
            base++;             /* no climb here */
            continue;
        }
        while (i + 1 < n && a[i] < a[i + 1])
            i++;                /* climb */
        if (i + 1 < n && a[i] > a[i + 1]) {
            while (i + 1 < n && a[i] > a[i + 1])
                i++;            /* descend */
            if (i - base + 1 > best)
                best = i - base + 1;
        }
        base = i;               /* the valley */
    }
    return best;
}
```

<details><summary>Full program</summary>

```c title="longest_mountain.c"
#include <stdio.h>

/* A mountain is a piece of 3 or more
   neighbouring values that strictly rises,
   then strictly falls. Returns the length of
   the longest one, 0 if there is none. */
int longest_mountain(const int a[], int n)
{
    int base = 0, best = 0;
    while (base + 2 < n) {
        int i = base;
        if (a[i] >= a[i + 1]) {
            base++;             /* no climb here */
            continue;
        }
        while (i + 1 < n && a[i] < a[i + 1])
            i++;                /* climb */
        if (i + 1 < n && a[i] > a[i + 1]) {
            while (i + 1 < n && a[i] > a[i + 1])
                i++;            /* descend */
            if (i - base + 1 > best)
                best = i - base + 1;
        }
        base = i;               /* the valley */
    }
    return best;
}

int main(void)
{
    int a[] = {2, 1, 4, 7, 3, 2, 5, 6, 1, 1};
    printf("longest mountain: %d\n",
           longest_mountain(a, 10));
    return 0;
}
```

</details>

```text id="lc845-out" output-of="longest_mountain.c"
longest mountain: 5
```

<SeeLink src="verify/see/longest_mountain.c" output="lc845-out" label="Step through this in See" />

### Trace on our example {#lc845-trace}

The program prints 5 for the example. Following the trace, round 1 starts at `base` = 0, where `a[0]` is 2 and `a[1]` is 1. The 2 is not below the 1, so there is no climb and `base` moves to 1.

Round 2 starts at `base` = 1. The climb passes 1 < 4 and 4 < 7, so `i` reaches 3, the peak with value 7. The descent passes 7 > 3 and 3 > 2, so `i` stops at 5. The piece `a[1..5]` has length $5 - 1 + 1 = 5$, which becomes the best so far, and `base` jumps to 5.

Round 3 starts at `base` = 5 with the value 2. The climb passes 2 < 5 and 5 < 6, reaching the peak at index 7. The descent passes 6 > 1 and stops at index 8, because `a[9]` is also 1 and equal neighbours end a mountain. The piece `a[5..8]` has length 4, so the best stays 5, and `base` jumps to 8. Now `base + 2` is 10, which is not below $n = 10$, so fewer than 3 elements remain and the loop stops with the answer 5.

<details><summary>Trace of the run</summary>

```text id="lc845-trace" output-of="trace_longest_mountain.c"
a = 2 1 4 7 3 2 5 6 1 1   (n = 10)
round 1: base = 0 (a[0] = 2)
  a[0] = 2 is not below a[1] = 1: no climb here
  next base = 1
round 2: base = 1 (a[1] = 1)
  climb: a[1] = 1 < a[2] = 4, i = 2
  climb: a[2] = 4 < a[3] = 7, i = 3
  peak at i = 3 (a[3] = 7)
  descend: a[3] = 7 > a[4] = 3, i = 4
  descend: a[4] = 3 > a[5] = 2, i = 5
  mountain a[1..5], length 5, new best 5
  next base = 5
round 3: base = 5 (a[5] = 2)
  climb: a[5] = 2 < a[6] = 5, i = 6
  climb: a[6] = 5 < a[7] = 6, i = 7
  peak at i = 7 (a[7] = 6)
  descend: a[7] = 6 > a[8] = 1, i = 8
  mountain a[5..8], length 4, best stays 5
  next base = 8
base + 2 = 10 is not below n = 10: stop
answer 5
```

</details>

### Cost and edge cases {#lc845-cost}

The pointer `i` only moves forward. Each round of the outer loop either moves `base` by one step or moves `base` to `i`, and in both cases `base` ends strictly further along than before, never beyond $n$. The inner loops advance `i` and are bounded by the same positions, so each element is read a constant number of times. The time is $\Theta(n)$, and the memory is $\Theta(1)$ for `base`, `i` and `best`. The brute force needed $\Theta(n^3)$, and the version with one scan per start $\Theta(n^2)$. The result is at most $n$, so an `int` is enough, and the values are only compared, never added, so they cannot overflow.

The edge cases:

- An empty array and an array with fewer than 3 elements give 0, because the loop never runs.
- `1 2 3` has only a climb and `3 2 1` has only a descent, so both give 0.
- `1 3 1` is the smallest mountain and gives 3.
- `1 2 2 1` gives 0, since a flat top is not a peak. All equal values, such as `5 5 5 5`, also give 0.
- `1 2 3 2 1 2 3 4 1` has two mountains that share the valley at index 4, and the answer is 5.
- `2 3 1 3 2` has two mountains of length 3 sharing the valley, so the answer is 3.
- The zigzag `0 1 0 1 0 1 0` gives 3: every other element is a valley, and each valley is the next base.

> [!NOTE] Interview corner
> **What to say aloud.** I use a base pointer and a walking pointer. From the base I climb while the values rise and descend while they fall, and if both happened the piece is a mountain. The next base is where the walk stopped, because nothing on the slopes can start a longer mountain. Each element is visited a constant number of times, so the time is $O(n)$ and the space is $O(1)$.
>
> **Follow-ups.** To count the mountains, count each completed descent. To allow equal neighbours on a slope, change `<` and `>` to `<=` and `>=` and say what a flat top means. To return the indices, remember `base` and `i` whenever `best` is updated. A harder variant asks for the fewest removals that turn the whole array into a mountain, which needs dynamic programming. The per-start brute force is quadratic because a strictly rising array makes every start climb to the end.
>
> **Classic mistakes.** Restarting the search at `base + 1` instead of the valley gives a correct but quadratic scan. Restarting at `i + 1` skips the valley, which may be the next base, and `2 3 1 3 2` would lose its second mountain. Accepting a plateau as a peak, counting a climb without a descent, reporting a length of 2, and reading `a[i + 1]` at the last index are the other usual errors.

<Quiz id="q3" />
<Quiz id="q4" />

## Two forward-moving pointers {#close}

Both problems keep two indices that only move forward, and in both the position of the second index is forced by what the first one found. In the string problem the first mismatch decides where the single edit is, and the remaining work is a plain comparison of the tails. In the mountain problem the end of a descent decides where the next search begins, which avoids restarting from every position. Each solution runs in linear time with constant extra memory, where the brute force needed quadratic or cubic time.

For practice, change the first problem so that it reports which edit was used, and change the second so that it counts all mountains, or so that equal neighbours are allowed on the slopes.
