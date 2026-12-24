---
title: "Sliding Window 3: Longest Window After K Replacements and Longest Ones After K Flips"
slug: "sliding-window-problems-3"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two sliding-window problems where the window may change up to k cells: the longest run of equal letters after k repaints, and the longest run of 1s after k flips. Each is solved in one pass over the input."
tags: [data-structures, algorithms, interview-problems, sliding-window, c]
series: "Data Structures and Algorithms"
series_order: 36
teaches: [lc424-longest-repeating-character-replacement, lc1004-max-consecutive-ones-iii]
mentions: [sliding-window-fixed, sliding-window-variable]
prerequisites: [array-problem-patterns, sliding-window-problems-2]
merged_from: []
---

A [variable-size window](/array-problem-patterns#variable-window) keeps a small summary of the cells between a left and a right end. The right end moves forward one cell at a time and adds that cell to the summary. While the window breaks its rule, the left end moves forward and removes cells. After each step the window is valid, and its length is a candidate for the answer. The [previous chapter](/sliding-window-problems-2) used rules such as "the sum has reached the target" and "no letter repeats". The rule in this chapter is "at most k cells inside the window need to change".

Two problems follow. The first asks for the longest run of equal letters in a string after at most k letters are repainted, and its summary is a table of 26 letter counts. The second asks for the longest run of 1s in a 0/1 array after at most k zeros are flipped, and its summary is a single counter.

## The longest run after k repaints {#lc424}

Practise it on LeetCode: 424. Longest Repeating Character Replacement.

A fence has $n$ boards, and each board is painted with one capital letter from A to Z, so the fence is a string. You may repaint at most $k$ boards, each to any letter you like. After the repainting, what is the length of the longest run of neighbouring boards that all show the same letter? Only the length is wanted.

Our example is the fence `AABABBAC` with $k = 2$, so $n = 8$. Boards 0 to 4 read `AABAB`. Repainting the two Bs to A turns them into `AAAAA`, a run of 5. A run of 6 is impossible: it would need some letter to appear at least 4 times inside it (the other 2 boards are the repaints), and every piece of length 6 has its most common letter at most 3 times. The answer is 5.

### Brute force {#lc424-brute}

The direct method tries every start and every end. For each piece it counts the letters, finds the most common one by checking all 26 counters, and accepts the piece when its length minus that highest count is at most $k$ (the reason is explained in the next section). The program below does this.

A string of length $n$ has $n(n+1)/2$ pieces, and each costs 26 checks, which is about $13n^2$ steps in all. For $n = 100000$ that is more than a hundred billion steps, far too slow.

<details><summary>Brute force program</summary>

```c title="repaint_run_brute.c"
#include <stdio.h>

/* Brute force: tries every start and every end, counts the letters of that piece,
   and accepts it when length minus the most common letter is at most k. */
int repaint_run_brute(const char *s, int k)
{
    int i, j, c, m, best = 0;
    int count[26];
    for (i = 0; s[i] != '\0'; i++) {
        for (c = 0; c < 26; c++)
            count[c] = 0;
        for (j = i; s[j] != '\0'; j++) {
            count[s[j] - 'A']++;
            m = 0;
            for (c = 0; c < 26; c++)
                if (count[c] > m)
                    m = count[c];
            if (j - i + 1 - m <= k && j - i + 1 > best)
                best = j - i + 1;
        }
    }
    return best;
}

int main(void)
{
    printf("longest run %d\n", repaint_run_brute("AABABBAC", 2));
    return 0;
}
```

```text output-of="repaint_run_brute.c"
longest run 5
```

</details>

### The key observation {#lc424-idea}

Suppose we want the boards of one piece to end up with the same letter. The cheapest way is to keep the most common letter of the piece and repaint every other board. So a piece needs

$$\text{repaints} = \text{length} - \text{highest count}$$

and it is allowed when this number is at most $k$. In `AABAB` the length is 5, the highest count is 3 (the letter A), and 2 repaints are needed.

An allowed piece stays allowed when a board is removed from either end. The length falls by 1, and the highest count falls by at most 1, so the number of repaints does not rise. Because the rule keeps holding for smaller pieces, a window works: the right end adds a board, and when the repaints needed exceed $k$, the left end moves forward.

There is one subtle point. When a board leaves the window, the highest count may drop, but the code never lowers `maxf`. The next section explains why this is safe.

<Quiz id="q1" />

### The solution in C {#lc424-code}

The summary of the window is `count[26]`, one counter per letter, together with `maxf`, the highest count seen. The loop body has four parts.

1. `count[c]++` adds the new board, and the next two lines raise `maxf` if this letter's count has become the highest.
2. `right - left + 1 - maxf` is the number of repaints the window needs. The `+ 1` is needed because the window holds `right - left + 1` boards.
3. When that number exceeds `k`, one board leaves from the left: its counter goes down and `left` moves forward. The code uses `if` and not `while`, so the window slides by one and keeps its length.
4. The length is compared with `best`.

The array of 26 counters costs a constant amount of memory, whatever the length of the string.

```c id="lc424-core"
int repaint_run(const char *s, int k)
{
    int count[26] = {0};
    int left = 0, right, maxf = 0, best = 0, c;
    for (right = 0; s[right] != '\0'; right++) {
        c = s[right] - 'A';
        count[c]++;
        if (count[c] > maxf)
            maxf = count[c];
        if (right - left + 1 - maxf > k) {
            count[s[left] - 'A']--;
            left++;
        }
        if (right - left + 1 > best)
            best = right - left + 1;
    }
    return best;
}
```

<details><summary>Full program</summary>

```c title="repaint_run.c"
#include <stdio.h>

/* s has only the letters A to Z. Length of the longest run of s that becomes
   a single letter after at most k letters of the run are replaced. */
int repaint_run(const char *s, int k)
{
    int count[26] = {0};
    int left = 0, right, maxf = 0, best = 0, c;
    for (right = 0; s[right] != '\0'; right++) {
        c = s[right] - 'A';
        count[c]++;
        if (count[c] > maxf)
            maxf = count[c];
        if (right - left + 1 - maxf > k) {
            count[s[left] - 'A']--;
            left++;
        }
        if (right - left + 1 > best)
            best = right - left + 1;
    }
    return best;
}

int main(void)
{
    printf("longest run %d\n", repaint_run("AABABBAC", 2));
    return 0;
}
```

</details>

```text id="lc424-out" output-of="repaint_run.c"
longest run 5
```

<SeeLink src="verify/see/repaint_run.c" output="lc424-out" label="Step through this in See" />

### Trace on our example {#lc424-trace}

The trace shows the window after each step. The window grows without any drop while the rule holds, and this is the case for `right` from 0 to 4. The letters added are A, A, B, A, B, so `maxf` goes 1, 2, 2, 3, 3, and length minus `maxf` goes 0, 0, 1, 1, 2. The window is `AABAB` and `best` is 5, the repainting we found by hand.

At `right = 5` the board B joins. The window `AABABB` has length 6 and `maxf` is 3, so 3 repaints would be needed and 3 is greater than $k = 2$. The board at `left = 0` (an A) is dropped. At `right = 6` an A joins and the same thing happens: the window `ABABBA` is too expensive, and the A at position 1 leaves. At `right = 7` the C joins, the window is `BABBAC` and the B at position 2 leaves, leaving `ABBAC` at positions 3 to 7. The window length stays at 5, so `best` stays at 5.

Look at that last window. Its true highest count is 2 (two As and two Bs), while `maxf` still says 3, the value left over from an earlier window. The stale `maxf` does no harm. After every step the window satisfies length minus `maxf` at most $k$. A window can grow only in a step where nothing is dropped, and then it must be that adding the new board did not push the repaints over $k$. Once the window is full, with length minus `maxf` equal to $k$, the next board makes the repaints exceed $k$ unless it raises `maxf`. Raising `maxf` means the count of that letter in the current window has become the highest count ever seen, so at that moment `maxf` is the true highest count. A stale `maxf` therefore cannot produce an invalid longer window. Recomputing the maximum over the 26 counters at each step gives the same answers, and costs 26 checks per step.

<details><summary>Trace of the run</summary>

```text id="lc424-trace" output-of="repaint_run_trace.c"
right = 0: add A, maxf = 1, length 1, length - maxf = 0
   window 0..0, length 1, best = 1
right = 1: add A, maxf = 2, length 2, length - maxf = 0
   window 0..1, length 2, best = 2
right = 2: add B, maxf = 2, length 3, length - maxf = 1
   window 0..2, length 3, best = 3
right = 3: add A, maxf = 3, length 4, length - maxf = 1
   window 0..3, length 4, best = 4
right = 4: add B, maxf = 3, length 5, length - maxf = 2
   window 0..4, length 5, best = 5
right = 5: add B, maxf = 3, length 6, length - maxf = 3
   3 > 2: drop s[0] = A
   window 1..5, length 5, best = 5
right = 6: add A, maxf = 3, length 6, length - maxf = 3
   3 > 2: drop s[1] = A
   window 2..6, length 5, best = 5
right = 7: add C, maxf = 3, length 6, length - maxf = 3
   3 > 2: drop s[2] = B
   window 3..7, length 5, best = 5
longest run 5
```

</details>

<Quiz id="q2" />

### Cost and edge cases {#lc424-cost}

Each pass of the loop does a constant amount of work: one counter update, a few comparisons and at most one drop. There is no inner loop, and `right` visits each board once. So the time is $\Theta(n)$, against about $13n^2$ for the brute force. The space is the 26 counters, which is $\Theta(1)$.

Edge cases:

- An empty string never enters the loop and the answer is 0.
- With $k = 0$ no board may change, so the answer is the longest run of equal letters already present. The fence `ABAB` with $k = 0$ gives 1.
- When $k$ is at least $n - 1$ the whole fence can be made one letter. The fence `ABCD` with $k = 3$ gives 4, and a larger $k$ gives the same answer because the window cannot grow past the string.
- A string that already has one letter, such as `AAAA`, never needs a drop, and the answer is $n$.

> [!NOTE] Interview corner
> **Say aloud.** A piece needs its length minus its highest letter count in repaints, and it is allowed when that is at most k. Smaller pieces inside an allowed piece stay allowed, so I keep a window: the right end adds a board, and when the window needs more than k repaints the left end moves by one. The highest count may be stale, but the window only grows when the count has truly risen. The time is O(n) and the space is O(1), since the counters number 26.
>
> **Usual follow-ups.** Why is a stale `maxf` safe, and what is the version that recomputes it from 26 counters? How would you return the repainted string? (Remember `left` and `right` of the best window.) What changes for a 0/1 array? (That is the next problem.)
>
> **Classic mistakes.** Writing `>= k` instead of `> k` gives 4 and not 5 on our example. Forgetting to decrease the counter of the board that leaves. Writing `right - left - maxf` without the `+ 1`.

<Quiz id="q3" />

## The longest run of 1s after k flips {#lc1004}

Practise it on LeetCode: 1004. Max Consecutive Ones III.

A machine log has $n$ cells, each 1 (on) or 0 (off). You may flip at most $k$ of the 0s to 1, where $k \ge 0$. After the flips, what is the length of the longest run of consecutive 1s?

Our example is the log `1 0 1 1 0 1 0 1 1 1` with $n = 10$ and $k = 2$. The 0s sit at positions 1, 4 and 6. Cells 2 to 9 contain only the 0s at positions 4 and 6, so flipping those two gives eight 1s in a row. Cells 0 to 5 contain the 0s at positions 1 and 4 and give only 6. Any run of 9 or 10 cells holds all three 0s, which is one too many. The answer is 8. With $k = 0$ this is the plain longest run of 1s.

### Brute force {#lc1004-brute}

From every start $i$, extend $j$ to the right and count the 0s. Stop as soon as more than $k$ are inside, and keep the longest piece seen. The program below does this.

When the array has no zero, or $k$ is large, each start walks to the end of the array, which costs $n + (n-1) + \dots + 1 = n(n+1)/2$ steps, so $\Theta(n^2)$. For $n = 100000$ that is about five billion steps. On our example the ten starts walk 7, 6, 8, 7, 6, 5, 4, 3, 2 and 1 cells, 49 in all.

<details><summary>Brute force program</summary>

```c title="ones_after_flips_brute.c"
#include <stdio.h>

/* Brute force: from every start, extend right and count the 0s; stop when
   more than k 0s are inside, keep the longest piece seen. */
int ones_after_flips_brute(const int a[], int n, int k)
{
    int i, j, zeros, best = 0;
    for (i = 0; i < n; i++) {
        zeros = 0;
        for (j = i; j < n; j++) {
            if (a[j] == 0)
                zeros++;
            if (zeros > k)
                break;
            if (j - i + 1 > best)
                best = j - i + 1;
        }
    }
    return best;
}

int main(void)
{
    int a[] = {1, 0, 1, 1, 0, 1, 0, 1, 1, 1};
    printf("longest run after 2 flips: %d\n", ones_after_flips_brute(a, 10, 2));
    return 0;
}
```

```text output-of="ones_after_flips_brute.c"
longest run after 2 flips: 8
```

</details>

### The key observation {#lc1004-idea}

A piece is allowed when it holds at most $k$ zeros, because those zeros are exactly the flips it needs. A smaller piece inside an allowed piece holds no more zeros, so it is allowed too. The rule keeps holding when a cell is removed from an end, and that is the property a window needs.

So the right end adds `a[right]` and counts it when it is a 0. While the window holds more than $k$ zeros, the left end drops `a[left]` and uncounts it when it is a 0. Then the length is recorded. Each end only moves forward.

Compared with the previous problem, the summary is one counter, `zeros`, and nothing in it can be stale. The loop here uses `while`, because after adding a 0 the window may have to drop several cells before it is valid again.

### The solution in C {#lc1004-code}

The loop has the same shape as before. `zeros` is the number of 0s inside the window. When `a[right]` is 0 the counter goes up. The `while` loop runs as long as the window needs more flips than allowed: it removes `a[left]`, lowers `zeros` if that cell was a 0, and moves `left` forward. When the loop ends the window is valid, and `right - left + 1` is a candidate for `best`. The code needs no array of counts, only the variables `left`, `zeros` and `best`.

```c title="ones_after_flips.c"
#include <stdio.h>

/* a[0..n-1] holds only 0 and 1. Length of the longest run of consecutive cells
   that becomes all 1s after at most k of its 0s are flipped to 1. */
int ones_after_flips(const int a[], int n, int k)
{
    int left = 0, right, zeros = 0, best = 0;
    for (right = 0; right < n; right++) {
        if (a[right] == 0)
            zeros++;
        while (zeros > k) {
            if (a[left] == 0)
                zeros--;
            left++;
        }
        if (right - left + 1 > best)
            best = right - left + 1;
    }
    return best;
}

int main(void)
{
    int a[] = {1, 0, 1, 1, 0, 1, 0, 1, 1, 1};
    printf("longest run after 2 flips: %d\n", ones_after_flips(a, 10, 2));
    return 0;
}
```

```text id="lc1004-out" output-of="ones_after_flips.c"
longest run after 2 flips: 8
```

<SeeLink src="verify/see/ones_after_flips.c" output="lc1004-out" label="Step through this in See" />

### Trace on our example {#lc1004-trace}

For `right` from 0 to 5 the window only grows. The 0 at position 1 gives `zeros = 1` and the 0 at position 4 gives `zeros = 2`, which equals $k$ and is still allowed. At `right = 5` the window is cells 0 to 5, its length is 6 and `best` is 6.

At `right = 6` the 0 at position 6 joins and `zeros` becomes 3, which is more than $k = 2$. The `while` loop runs twice. The first pass drops `a[0]`, a 1, so `zeros` stays 3 and `left` becomes 1. The second pass drops `a[1]`, a 0, so `zeros` falls to 2 and `left` becomes 2. The window is cells 2 to 6 with length 5, and `best` stays 6.

Then `right = 7`, 8 and 9 add three 1s, and the window grows to cells 2 to 9. Its length goes 6, 7, 8, and `best` ends at 8, the answer we found by hand.

<details><summary>Trace of the run</summary>

```text id="lc1004-trace" output-of="ones_after_flips_trace.c"
right = 0: a[0] = 1, zeros = 0
   window 0..0, length 1, best = 1
right = 1: a[1] = 0, zeros = 1
   window 0..1, length 2, best = 2
right = 2: a[2] = 1, zeros = 1
   window 0..2, length 3, best = 3
right = 3: a[3] = 1, zeros = 1
   window 0..3, length 4, best = 4
right = 4: a[4] = 0, zeros = 2
   window 0..4, length 5, best = 5
right = 5: a[5] = 1, zeros = 2
   window 0..5, length 6, best = 6
right = 6: a[6] = 0, zeros = 3
   zeros 3 > 2: drop a[0] = 1, zeros = 3, left = 1
   zeros 3 > 2: drop a[1] = 0, zeros = 2, left = 2
   window 2..6, length 5, best = 6
right = 7: a[7] = 1, zeros = 2
   window 2..7, length 6, best = 6
right = 8: a[8] = 1, zeros = 2
   window 2..8, length 7, best = 7
right = 9: a[9] = 1, zeros = 2
   window 2..9, length 8, best = 8
longest run after 2 flips: 8
```

</details>

<Quiz id="q4" />

### Cost and edge cases {#lc1004-cost}

The right end moves $n$ times. The left end only moves forward and never passes the right end, so it moves at most $n$ times in the whole call. Every move is a comparison and a counter update, so the time is $\Theta(n)$ even though a `while` sits inside the `for`: the two ends together make at most $2n$ moves. On our example the right end moves 10 times and the left end 2 times, 12 moves, against 49 cells walked by the brute force. The space is $\Theta(1)$.

Edge cases:

- An empty array gives 0.
- With all 0s and $k = 0$ the window is empty after the `while`, and the answer is 0. With all 0s and $k = 2$ on three cells the answer is 2, which is the flips themselves. With $k$ larger than the array the answer is $n$ and no special case is needed.
- With all 1s the window never shrinks and the answer is $n$.
- With $k = 0$ on our example the answer is 3, the plain longest run of 1s.
- Two 0s side by side with one flip allowed, as in `1 1 0 0 1 1`, give 3: the window must drop a 0 to be valid again.
- A negative $k$ is outside the problem. With $k < 0$ the loop could not stop even on an empty window, so check $k \ge 0$ first.

> [!NOTE] Interview corner
> **Say aloud.** A run is allowed when it holds at most k zeros, since those zeros are the flips. That rule holds for smaller pieces too, so I grow on the right and count zeros, shrink from the left while there are more than k, and record the length. Each end moves at most n times, so the time is O(n) and the space is O(1).
>
> **Usual follow-ups.** What if k is 0? (The same code gives the plain longest run of 1s.) Which zeros should be flipped? (The ones inside the best window: store `left` and `right` when `best` improves.) Does `if` work instead of `while`? (Yes: the window then never shrinks below the best size and only grows when a valid longer window appears, which is the argument of the previous problem.) What if one element must be deleted instead of flipping? (Use at most one zero in the window and subtract 1 from the length.)
>
> **Classic mistakes.** Writing `zeros >= k`, which allows only $k - 1$ flips. Forgetting `zeros--` when the dropped cell is a 0, so the window never recovers. Writing `right - left` without the `+ 1`. Recounting the zeros of the window with a loop, which brings back $\Theta(n^2)$.

<Quiz id="q5" />

## What the two windows share {#shared}

Both problems ask for the longest window in which at most $k$ cells disagree with the rest, and both use the same loop: add on the right, repair on the left, record the length. What differs is the summary that tells how many changes the window needs. For letters it is the length minus the highest of 26 counters. For a 0/1 array it is the number of zeros, one counter. Both give $\Theta(n)$ time because the ends only move forward.

A last exercise: run `ones_after_flips` by hand on the log `1 0 1 1 0 1 0 1 1 1` with $k = 1$ and then with $k = 3$.

> [!SOLUTION] Show solution
> 1. With $k = 1$ the window may hold one 0. The best window is cells 5 to 9, which holds the single 0 at position 6, so the answer is 5.
> 2. With $k = 3$ the window may hold all three 0s, so the whole log of 10 cells is valid and the answer is 10.
