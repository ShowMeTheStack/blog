---
title: "Sliding Window 2: Shortest Window with a Given Sum and Longest Window Without Repeats"
slug: "sliding-window-problems-2"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two variable-size sliding window problems: the fewest consecutive days whose pay reaches a target, and the longest run of characters with no repeat. Each is solved in one pass with two indices that only move forward."
tags: [data-structures, algorithms, interview-problems, sliding-window, c]
series: "Data Structures and Algorithms"
series_order: 35
teaches: [lc209-minimum-size-subarray-sum, lc3-longest-substring-without-repeating-characters]
mentions: [two-sum-sorted, three-sum, sliding-window-fixed, sliding-window-variable]
prerequisites: [array-problem-patterns, sliding-window-problems-1]
merged_from: []
---

The [variable-size window](/array-problem-patterns#variable-window) keeps two indices, `left` and `right`, around a stretch of the array together with one summary of that stretch, such as its sum or a count of each character. The right end moves forward to take in a new element. Whenever the stretch breaks the rule of the problem, or can be made smaller while still obeying it, the left end moves forward to drop an element. Neither index ever moves back, so the whole scan takes a number of steps proportional to the length of the input. The [fixed-size window](/sliding-window-problems-1) of the previous chapter had one element entering and one leaving at each step; here the size changes as the scan goes on.

This chapter has two problems. The first asks for the shortest stretch of positive numbers whose sum reaches a target, and the summary is a running sum. The second asks for the longest run of characters in which no character appears twice, and the summary is a table that counts how often each character occurs in the window. Both rules have the same useful property: a piece of a good window is still good, so dropping elements from the left always moves a bad window towards a good one.

## The shortest stretch to the target {#lc209}

Practise it on LeetCode: 209. Minimum Size Subarray Sum.

A worker is paid a positive amount on each of $n$ days. Given the amounts and a target $T \ge 1$, find the smallest number of consecutive days whose total pay is at least $T$. If no stretch of days reaches $T$, the answer is 0.

Our example has the seven amounts 5 1 3 2 7 1 4 and the target 10. The stretches that just reach the target are 5 + 1 + 3 + 2 = 11 over 4 days, 3 + 2 + 7 = 12 over 3 days, 2 + 7 + 1 = 10 over 3 days and 7 + 1 + 4 = 12 over 3 days. No stretch of 2 days reaches 10, because the best pair is 2 + 7 = 9. The answer is therefore 3.

### Brute force {#lc209-brute}

Try every starting day $i$. From it, add the following days one by one until the running sum reaches the target, and remember the shortest length found. The program below does this, and its output on our example is 3.

A start near the left can walk across almost the whole array before it reaches the target, so the work is at most $1 + 2 + \dots + n = n(n+1)/2$ additions, which is $\Theta(n^2)$. For $n = 100000$ days that is about 5 billion additions.

<details><summary>Brute force program</summary>

```c title="short_stretch_brute.c"
#include <stdio.h>

/* Brute force: from every start, extend until the sum reaches target. */
int short_stretch_brute(const int a[], int n, int target)
{
    int i, j, s, best = 0;
    for (i = 0; i < n; i++) {
        s = 0;
        for (j = i; j < n; j++) {
            s += a[j];
            if (s >= target) {
                if (best == 0 || j - i + 1 < best)
                    best = j - i + 1;
                break;
            }
        }
    }
    return best;
}

int main(void)
{
    int a[] = {5, 1, 3, 2, 7, 1, 4};
    printf("shortest length %d\n", short_stretch_brute(a, 7, 10));
    return 0;
}
```

```text output-of="short_stretch_brute.c"
shortest length 3
```

</details>

### The key observation {#lc209-idea}

All the amounts are positive. Adding a day on the right can therefore only raise the sum, and removing a day on the left can only lower it. This gives a plan with two phases for each right end.

First extend: move `right` one day forward and add its amount to the sum `s`. If `s` is still below the target, nothing more can be done for this right end. If `s` has reached the target, the window from `left` to `right` is a candidate, so record its length. Then shrink: drop the day at `left`, which lowers the sum, and check again whether the window still reaches the target. Each time it does, it is a shorter candidate that ends at the same place. Only when the sum falls below the target is it time to extend again.

It is safe never to move `left` backwards. Once the window from `left` to `right` has been recorded and `left` has moved on, every window that starts before the new `left` and ends at `right` or later is longer than the one just recorded, so it cannot improve the answer.

The argument depends on positivity. With negative amounts, dropping a day on the left could raise the sum, and the rule that shrinking only lowers the sum no longer holds.

<Quiz id="q1" />

### The solution in C {#lc209-code}

The function keeps `left`, `right`, the window sum `s` and the best length so far, with 0 meaning that nothing has been found yet. The `for` loop moves `right`. The `while` loop runs for as long as the window still reaches the target: it records the length `right - left + 1`, subtracts `a[left]` from the sum and then moves `left` forward. The subtraction has to come before the increment, because `a[left]` must be the value that is leaving.

```c title="short_stretch.c"
#include <stdio.h>

/* All values are positive and target >= 1. Returns the length of the shortest
   run of consecutive values whose sum is at least target, or 0 if none. */
int short_stretch(const int a[], int n, int target)
{
    int left = 0, right, s = 0, best = 0;
    for (right = 0; right < n; right++) {
        s += a[right];
        while (s >= target) {
            if (best == 0 || right - left + 1 < best)
                best = right - left + 1;
            s -= a[left];
            left++;
        }
    }
    return best;
}

int main(void)
{
    int a[] = {5, 1, 3, 2, 7, 1, 4};
    printf("shortest length %d\n", short_stretch(a, 7, 10));
    return 0;
}
```

```text id="lc209-out" output-of="short_stretch.c"
shortest length 3
```

<SeeLink src="verify/see/short_stretch.c" output="lc209-out" label="Step through this in See" />

### Trace on our example {#lc209-trace}

The trace below shows each step on our example, and it is worth reading line by line next to the code.

For `right` from 0 to 3 the sum grows to 5, 6, 9 and then 11. At `right = 3` the sum reaches the target, so the window of 4 days is recorded as the best so far. The first day, worth 5, is dropped and the sum falls to 6.

At `right = 4` the sum is 13. The window from day 1 to day 4 has length 4, which ties with the best, and dropping the 1 leaves 12. That is still at least 10, so the `while` loop runs again: the window from day 2 to day 4 has length 3, a new best, and dropping the 3 leaves 9. Only now does the loop stop. This second pass in one step is the reason the inner loop is a `while` and not an `if`.

At `right = 5` the sum becomes 10, which reaches the target exactly. The length is 3, and dropping the 2 leaves 8. At `right = 6` the sum is 12, the length is again 3, and dropping the 7 leaves 5. The scan ends with the best length 3, matching the output.

<details><summary>Trace of the run</summary>

```text id="lc209-trace" output-of="short_stretch_trace.c"
right = 0: add a[0] = 5, s = 5, left = 0
right = 1: add a[1] = 1, s = 6, left = 0
right = 2: add a[2] = 3, s = 9, left = 0
right = 3: add a[3] = 2, s = 11, left = 0
   s >= 10: length 4, best = 4, drop a[0] = 5
   now s = 6, left = 1
right = 4: add a[4] = 7, s = 13, left = 1
   s >= 10: length 4, best = 4, drop a[1] = 1
   now s = 12, left = 2
   s >= 10: length 3, best = 3, drop a[2] = 3
   now s = 9, left = 3
right = 5: add a[5] = 1, s = 10, left = 3
   s >= 10: length 3, best = 3, drop a[3] = 2
   now s = 8, left = 4
right = 6: add a[6] = 4, s = 12, left = 4
   s >= 10: length 3, best = 3, drop a[4] = 7
   now s = 5, left = 5
shortest length 3
```

</details>

### Cost and edge cases {#lc209-cost}

Each of the two indices only moves forward. `right` takes the values 0 to $n-1$ once each, which is $n$ moves, and `left` can advance at most $n$ times in total because it never passes `right` plus one. The loop body therefore runs at most $2n$ times altogether, and the time is $\Theta(n)$. In our run `right` moved 7 times and `left` moved 5 times. The function uses four integer variables whatever the size of the input, so the extra space is $\Theta(1)$.

The inner `while` loop does not make the code quadratic. A single right end may drop many days, but every dropped day is dropped once for the whole scan, so the drops add up to at most $n$.

Edge cases to check:

- A single day with the target equal to its amount, such as the amounts 4 with target 4, gives 1. The same day with target 5 gives 0.
- Amounts 1 1 1 1 with target 4 need the whole array, so the answer is 4.
- Amounts 1 2 3 4 5 with target 100 never reach it, and the answer is 0.
- An empty array gives 0.
- A single amount that is already at least the target gives 1, as in 7 2 9 1 with target 9.
- The sum of a large array can exceed the range of `int`. Use `long long` for `s` when the amounts or the length of the array are large.

> [!NOTE] Interview corner
> **What to say aloud.** "The amounts are positive, so extending the window raises the sum and shrinking it lowers the sum. I extend `right` one day at a time. While the sum is at least the target, I record the length and shrink from the left. Each index moves at most $n$ times, so the time is $O(n)$ and the space is $O(1)$."
>
> **Usual follow-ups.**
> - What if the amounts can be negative? The window argument fails, and a different method based on prefix sums is needed.
> - Return the stretch itself and not only its length: store `left` and `right` whenever `best` improves.
> - Ask for a sum equal to the target instead of at least the target: with positive values the same window works with an equality test.
>
> **Classic mistakes.**
> - Writing `if` where `while` is needed. On our example the program would then report 4 and not 3.
> - Moving `left` before subtracting `a[left]`, which subtracts the wrong value.
> - Returning a sentinel such as $n + 1$ when nothing is found, where the problem asks for 0.

<Quiz id="q2" />

## The longest run without a repeat {#lc3}

Practise it on LeetCode: 3. Longest Substring Without Repeating Characters.

Given a string `s`, find the length of the longest run of neighbouring characters in which no character appears twice. Any character code is allowed, a space counts as a character, and the empty string gives 0.

Our example is `stressed`, which has 8 characters. The runs without a repeat include `str` of length 3, `tres` of length 4 (positions 1 to 4) and `sed` of length 3. The longest has length 4, so the answer is 4.

### Brute force {#lc3-brute}

For every start $i$, walk forward with a table `seen` of 256 flags, one for each possible byte, and stop at the first character already marked. The length reached is the longest repeat-free run that starts at $i$, and the answer is the largest of these lengths. The program does this and prints 4 on our example.

For each of the $n$ starts the table must be cleared, which costs 256 steps, and then the walk costs at most the length of the longest run. When the alphabet is as large as the input, as it is if the symbols are words and not bytes, this is $\Theta(n^2)$. Checking every piece of the string for a repeat from scratch is worse still and costs $\Theta(n^3)$. The brute force also forgets everything between starts, although the run that starts at $i + 1$ overlaps almost entirely with the run that starts at $i$.

<details><summary>Brute force program</summary>

```c title="distinct_run_brute.c"
#include <stdio.h>

/* Brute force: from every start, extend until a character repeats. */
int distinct_run_brute(const char *s)
{
    int i, j, c, best = 0;
    int seen[256];
    for (i = 0; s[i] != '\0'; i++) {
        for (c = 0; c < 256; c++)
            seen[c] = 0;
        for (j = i; s[j] != '\0'; j++) {
            if (seen[(unsigned char)s[j]])
                break;
            seen[(unsigned char)s[j]] = 1;
        }
        if (j - i > best)
            best = j - i;
    }
    return best;
}

int main(void)
{
    printf("longest distinct run %d\n", distinct_run_brute("stressed"));
    return 0;
}
```

```text output-of="distinct_run_brute.c"
longest distinct run 4
```

</details>

### The key observation {#lc3-idea}

A piece without a repeat stays without a repeat when characters are taken away from it. So it is enough to keep a window that is always repeat free. Add the next character on the right. If that makes a repeat, remove characters from the left until the repeat is gone. The longest window that ever appears during the scan is the answer.

To know whether a character is repeated, the window keeps an array `count`, where `count[c]` is the number of times the character `c` occurs in the window. The summary of the previous problem was a sum; here it is a table of counts. A repeat exists exactly when some count is above 1. Only the character just added can have caused it, because the window was repeat free before, so the test needs a single look at `count[s[right]]`.

<Quiz id="q3" />

### The solution in C {#lc3-code}

The array `count` has 256 entries, one for each value of an `unsigned char`. The cast to `unsigned char` matters because plain `char` may be negative for some characters, and a negative index would fall outside the array. The `for` loop adds `s[right]`. The `while` loop runs as long as that character occurs more than once, and each pass removes the character at `left` from the counts and moves `left` forward. When the loop ends the window is repeat free, and its length `right - left + 1` is compared with the best so far.

```c title="distinct_run.c"
#include <stdio.h>

/* Length of the longest run of consecutive characters of s that are all different. */
int distinct_run(const char *s)
{
    int count[256] = {0};
    int left = 0, right, best = 0;
    for (right = 0; s[right] != '\0'; right++) {
        count[(unsigned char)s[right]]++;
        while (count[(unsigned char)s[right]] > 1) {
            count[(unsigned char)s[left]]--;
            left++;
        }
        if (right - left + 1 > best)
            best = right - left + 1;
    }
    return best;
}

int main(void)
{
    printf("longest distinct run %d\n", distinct_run("stressed"));
    return 0;
}
```

```text id="lc3-out" output-of="distinct_run.c"
longest distinct run 4
```

<SeeLink src="verify/see/distinct_run.c" output="lc3-out" label="Step through this in See" />

### Trace on our example {#lc3-trace}

The trace follows `stressed` from left to right. At `right = 0` to 3 the characters s, t, r and e are added, each with a count of 1, and the window grows to length 4. That is the first best.

At `right = 4` the second `s` arrives and its count becomes 2. One removal is enough: dropping `s[0]` takes the count of `s` back to 1. The window is now positions 1 to 4, which spells `tres`, and its length is still 4.

At `right = 5` the third `s` arrives, and the count of `s` is again 2. The window `tres` already contains an `s` at position 4, so this time the `while` loop must remove characters up to and including that `s`. It drops `t`, `r`, `e` and finally the `s` at position 4, which is 4 removals in a single step. The window shrinks to the one character at position 5.

At `right = 6` the character `e` is added and the window is 5 to 6. At `right = 7` the character `d` is added and the window `sed`, 5 to 7, has length 3. The best stays at 4, and the program prints it.

<details><summary>Trace of the run</summary>

```text id="lc3-trace" output-of="distinct_run_trace.c"
right = 0: add 's', count['s'] = 1
   window 0..0, length 1, best = 1
right = 1: add 't', count['t'] = 1
   window 0..1, length 2, best = 2
right = 2: add 'r', count['r'] = 1
   window 0..2, length 3, best = 3
right = 3: add 'e', count['e'] = 1
   window 0..3, length 4, best = 4
right = 4: add 's', count['s'] = 2
   's' twice: drop s[0] = 's'
   window 1..4, length 4, best = 4
right = 5: add 's', count['s'] = 2
   's' twice: drop s[1] = 't'
   's' twice: drop s[2] = 'r'
   's' twice: drop s[3] = 'e'
   's' twice: drop s[4] = 's'
   window 5..5, length 1, best = 4
right = 6: add 'e', count['e'] = 1
   window 5..6, length 2, best = 4
right = 7: add 'd', count['d'] = 1
   window 5..7, length 3, best = 4
longest distinct run 4
```

</details>

### Cost and edge cases {#lc3-cost}

Each character is added once, when `right` passes it, and removed at most once, when `left` passes it. On `stressed` there are 8 additions and 5 removals, a total of 13 moves, and no input of this length can need more than $2n = 16$. The time is $\Theta(n)$. The space is the table of 256 counts, which does not depend on $n$, so it is $O(1)$ for a fixed alphabet. If the alphabet is lower-case letters only, a table of 26 entries indexed by `c - 'a'` is enough.

Edge cases to check:

- The empty string gives 0, because the `for` loop never runs.
- A single character gives 1.
- A string of equal characters such as `aaaa` gives 1, because the window shrinks to one character each time.
- A string with no repeat such as `abcdef` gives 6, the whole string.
- The repeat can be inside the window and not at its left end: for `abba` the answer is 2, and at the second `a` the window `bb` has already been reduced to `b`, so `left` must not move backwards.
- A space is a character, so `a b a` gives 3.

> [!NOTE] Interview corner
> **What to say aloud.** "A piece without a repeat remains without a repeat when it is shortened, so a window works. I add `s[right]` to a table of counts. While that character now occurs twice, I remove `s[left]`. Every character enters once and leaves at most once, so the time is $O(n)$, and the extra space is the size of the alphabet."
>
> **Usual follow-ups.**
> - Only lower-case letters: use 26 counters and index with `c - 'a'`.
> - A single pass that remembers the last position of each character and jumps `left` directly past the earlier copy. This needs the guard that the earlier copy lies at or after `left`; without it `left` can move backwards on a string like `abba`.
> - At most $k$ different characters: keep the number of distinct characters in the window and shrink while it exceeds $k$.
>
> **Classic mistakes.**
> - Using `if` where `while` is needed: `stressed` needs 4 removals at one step.
> - Forgetting to decrement the count of the character that leaves.
> - Forgetting the $+1$ in `right - left + 1`.

<Quiz id="q4" />

## Record inside the loop or after it {#common}

Both problems use the same loop. `right` moves forward through the input, a summary of the window is updated, and a `while` loop moves `left` forward as long as the window can be shortened or must be repaired. The summary was a sum in the first problem and a table of counts in the second. In the first problem the window is recorded while it is valid and shrunk to find shorter valid windows. In the second problem the window is repaired when it becomes invalid and recorded afterwards.

The shape of the code tells which case applies. For the shortest valid window, record inside the `while` loop. For the longest valid window, record after it. In both cases the argument that makes the scan correct is that a smaller piece of a good window is still good, and the argument that makes it fast is that every element enters once and leaves once.

As a last exercise, change the second problem so that the window may hold at most two different characters, and decide which values must be updated when a character leaves.

<Quiz id="q5" />
