---
title: "Sliding Window, Round 2, 12: Windows Made of Concatenated Words"
slug: "sliding-window-problems-12"
date: "2026-12-24"
updated: "2026-12-24"
description: "Find every index where the text holds all the words of a list, glued together in any order. The chapter reads the text in chunks of one word length, slides a window of words over each of the possible chunk cuts, and keeps counts per word."
tags: [data-structures, algorithms, interview-problems, sliding-window, c]
series: "Data Structures and Algorithms"
series_order: 213
teaches: [lc30-substring-with-concatenation-of-all-words]
mentions: [two-pointers, opposite-end-pointers, read-write-pointers, two-sum-sorted]
prerequisites: [array-problem-patterns, sliding-window-problems-11]
merged_from: []
---

A [sliding window](/array-problem-patterns#fixed-window) keeps a summary of the elements between two ends, so that moving an end costs one update instead of a recount. A fixed window of length $k$ lets one element enter and one leave. A [variable window](/array-problem-patterns#variable-window) lets the right end take in an element and then moves the left end while the window breaks a rule. The [previous chapter](/sliding-window-problems-11) used that second shape with letter counts to find the shortest text window holding every letter of a pattern.

This chapter keeps the same machinery and changes the unit. The window no longer holds letters. It holds whole words, so a step of the window is a step of $w$ letters, where $w$ is the common length of the words. The one new difficulty is that a text can be cut into chunks of $w$ letters in $w$ different ways, and the window has to be run once for each way. The chapter has one problem.

## Windows made of all the words glued together {#lc30}

Practise it on LeetCode: 30. Substring with Concatenation of All Words.

You are given a text `s` and a list of $k$ words that all have the same length $w$. The list may contain a word more than once. Find every index $i$ such that the piece of `s` that starts at $i$ and has $k \cdot w$ letters is exactly the $k$ words glued together in some order, with each word used as often as it appears in the list and nothing else in between.

Our example is the text `abababcdxcdabab`, which has 15 letters, and the list `ab`, `cd`, `ab`. Here $k = 3$, $w = 2$, and a hit is a piece of 6 letters. The answer is the two indices 2 and 9.

- At index 2 the piece is `ababcd`, which is `ab`, `ab`, `cd`: the list in a different order.
- At index 9 the piece is `cdabab`, which is `cd`, `ab`, `ab`.
- Index 0 is not a hit. The piece `ababab` is `ab` three times, but the list contains `ab` only twice.
- Index 4 is not a hit. The piece `abcdxc` ends in the chunk `xc`, which is not a word.

Notice that index 9 is odd. A hit can start at any index of the text, including indices that are not multiples of $w$. At index 9 the chunks are cut differently from the cut that starts at index 0, and this is what the solution has to handle.

### Brute force {#lc30-brute}

The direct method tries every start. There are $n - kw + 1$ of them, where $n$ is the length of `s`, because a piece of $kw$ letters must fit in the text. For our example that is $15 - 6 + 1 = 10$ starts. At each start the program cuts the piece into $k$ chunks of $w$ letters. For each chunk it scans the list for the first word that matches and has not been used yet, and marks that word as used. If a chunk finds no free word, the start is rejected. The brute force program below does exactly this and prints `starts: 2 9`.

The cost of one start is $k$ chunks, each compared with up to $k$ words of $w$ letters, which is about $k^2 w$ letter comparisons. All starts together cost about $n k^2 w$. With a text of 10,000 letters and a list of 100 words of 5 letters, that is already about $10{,}000 \cdot 10{,}000 \cdot 5 = 500{,}000{,}000$ comparisons. A hash table that finds the matching word in $O(w)$ time reduces one start to $kw$, but every start still rebuilds its counts from nothing, so the total remains about $nkw$.

The waste is easy to see. The starts 0 and 2 in our example share the chunks `ab` and `ab` at positions 2 to 5, and the brute force looks at them twice. Neighbouring starts that use the same cut share almost all their chunks, and that is the situation in which a window pays off.

<details><summary>Brute force program</summary>

```c title="glued_words_brute.c"
#include <stdio.h>
#include <string.h>

#define MAXW 16                   /* at most 16 words */

/* Is s[i..i + k*w) the k words glued in some order?
   Each chunk of w letters must match a word that is
   not used yet (used[] marks the taken ones). */
static int is_glued(const char *p,
        const char *const words[], int k, int w)
{
    int used[MAXW], j, c;
    for (j = 0; j < k; j++)
        used[j] = 0;
    for (c = 0; c < k; c++) {           /* chunk c */
        for (j = 0; j < k; j++)
            if (!used[j] && strncmp(p + c * w,
                    words[j], (size_t)w) == 0)
                break;
        if (j == k)
            return 0;           /* no free word */
        used[j] = 1;
    }
    return 1;
}

/* Every start i: n - k*w + 1 starts, each checked
   with k chunks against up to k words of w letters. */
int glued_words_brute(const char s[],
        const char *const words[], int k, int w,
        int out[])
{
    int i, m = 0, n = (int)strlen(s);
    if (k < 1 || k > MAXW || w < 1)
        return 0;
    for (i = 0; i + k * w <= n; i++)
        if (is_glued(s + i, words, k, w))
            out[m++] = i;
    return m;
}

int main(void)
{
    const char *s = "abababcdxcdabab";
    const char *words[] = {"ab", "cd", "ab"};
    int out[32], i, m = glued_words_brute(s, words, 3, 2, out);
    printf("starts:");
    for (i = 0; i < m; i++)
        printf(" %d", out[i]);
    printf("\n");
    return 0;
}
```

```text output-of="glued_words_brute.c"
starts: 2 9
```

</details>

<Quiz id="q1" />

### The key observation {#lc30-idea}

Fix one cut of the text into chunks of $w$ letters. The cut with offset $r$ puts chunk boundaries at the indices $r, r + w, r + 2w$, and so on. In that cut the text is a sequence of chunks, and a hit is a run of $k$ consecutive chunks that are exactly the list in some order. That is a window problem over words, in which the window moves by $w$ letters at a time and we keep counts per word, as the previous chapter kept counts per letter.

A start $i$ belongs to the cut with offset $i \bmod w$, because the chunks of that cut begin at $i$. There are only $w$ cuts, with offsets $0, 1, \dots, w - 1$, so running the window once per offset covers every possible start. For our example $w = 2$ and there are two passes. The pass with offset 0 can find index 2, and the pass with offset 1 can find index 9.

Inside one pass the window keeps three things. `need[id]` is how many times word `id` occurs in the list. `have[id]` is how many times it occurs in the window. `cnt` is the number of words in the window. Each new chunk is handled by one of three rules.

1. The chunk is not a word of the list. Every window that contains it is useless, so the counts are cleared and the window restarts just after the chunk.
2. The chunk is a word and enters the window. If its count now exceeds its need, words leave from the left until the count fits again. Because the left end only ever moves right, this is the shrink step of a variable window.
3. After entering, if `cnt` equals $k$, the window holds exactly the list: no count exceeds its need, and $k$ words fill $k$ places. The left index is a hit. Then the leftmost word leaves, so that the window can keep sliding and find hits that overlap this one.

Repeated words need one detail. The function that identifies a chunk returns the index of the first equal word in the list. Both copies of `ab` therefore get the id 0, and `need[0]` becomes 2. If the two copies had different ids, the window could never fill both, because every chunk `ab` would map to the first id.

<Quiz id="q2" />

### The solution in C {#lc30-code}

The code has two functions. The helper `word_id` compares the $w$ letters at a given position with each word of the list and returns the index of the first equal word, or $-1$ when the chunk is not a word. The constant `MAXW` is 16 in this version, so a list may hold at most 16 words; a production version would size the two count tables from $k$. The first part of `glued_words` checks the arguments and builds `need`.

```c id="lc30-core"
/* Every start i where s[i..i + k*w) is the k words
   (all of length w) glued in some order, each used
   as often as it is in the list. Starts go to out[]
   grouped by offset; returns how many. */
int glued_words(const char s[],
        const char *const words[], int k, int w,
        int out[])
{
    int need[MAXW], have[MAXW];
    int i, r, lo, hi, id, cnt, m = 0;
    int n = (int)strlen(s);
    if (k < 1 || k > MAXW || w < 1)
        return 0;
    for (i = 0; i < k; i++)
        need[i] = 0;
    for (i = 0; i < k; i++)
        need[word_id(words[i], words, k, w)]++;
```

The second part is the loop over the offsets. For each offset it clears `have`, puts `lo` at the offset and walks `hi` forward by $w$ letters. A chunk that is not a word restarts the window.

```c id="lc30-core-2"
    for (r = 0; r < w; r++) {    /* each offset */
        for (i = 0; i < k; i++)
            have[i] = 0;
        lo = r;
        cnt = 0;
        for (hi = r; hi + w <= n; hi += w) {
            id = word_id(s + hi, words, k, w);
            if (id < 0) {     /* not a word: restart */
                for (i = 0; i < k; i++)
                    have[i] = 0;
                cnt = 0;
                lo = hi + w;
                continue;
            }
```

The rest of the loop body handles a chunk that is a word. It enters the window, extra copies leave from the left, and a full window is recorded.

```c id="lc30-core-3"
            have[id]++;
            cnt++;
            /* too many of it: drop from the left */
            while (have[id] > need[id]) {
                have[word_id(s + lo, words, k, w)]--;
                cnt--;
                lo += w;
            }
            if (cnt == k) {   /* all k words: a hit */
                out[m++] = lo;
                have[word_id(s + lo, words, k, w)]--;
                cnt--;
                lo += w;
            }
        }
    }
    return m;
}
```

The full program, with `word_id` and a `main` that runs our example, is below.

<details><summary>Full program</summary>

```c title="glued_words.c"
#include <stdio.h>
#include <string.h>

#define MAXW 16                   /* at most 16 words */

/* Which word starts at p? The index of the first
   equal word in the list, or -1 if none. Repeated
   words share one id, so counts add up. */
static int word_id(const char *p,
        const char *const words[], int k, int w)
{
    int i;
    for (i = 0; i < k; i++)
        if (strncmp(p, words[i], (size_t)w) == 0)
            return i;
    return -1;
}

/* Every start i where s[i..i + k*w) is the k words
   (all of length w) glued in some order, each used
   as often as it is in the list. Starts go to out[]
   grouped by offset; returns how many. */
int glued_words(const char s[],
        const char *const words[], int k, int w,
        int out[])
{
    int need[MAXW], have[MAXW];
    int i, r, lo, hi, id, cnt, m = 0;
    int n = (int)strlen(s);
    if (k < 1 || k > MAXW || w < 1)
        return 0;
    for (i = 0; i < k; i++)
        need[i] = 0;
    for (i = 0; i < k; i++)
        need[word_id(words[i], words, k, w)]++;
    for (r = 0; r < w; r++) {    /* each offset */
        for (i = 0; i < k; i++)
            have[i] = 0;
        lo = r;
        cnt = 0;
        for (hi = r; hi + w <= n; hi += w) {
            id = word_id(s + hi, words, k, w);
            if (id < 0) {     /* not a word: restart */
                for (i = 0; i < k; i++)
                    have[i] = 0;
                cnt = 0;
                lo = hi + w;
                continue;
            }
            have[id]++;
            cnt++;
            /* too many of it: drop from the left */
            while (have[id] > need[id]) {
                have[word_id(s + lo, words, k, w)]--;
                cnt--;
                lo += w;
            }
            if (cnt == k) {   /* all k words: a hit */
                out[m++] = lo;
                have[word_id(s + lo, words, k, w)]--;
                cnt--;
                lo += w;
            }
        }
    }
    return m;
}

int main(void)
{
    const char *s = "abababcdxcdabab";
    const char *words[] = {"ab", "cd", "ab"};
    int out[32], i, m = glued_words(s, words, 3, 2, out);
    printf("starts:");
    for (i = 0; i < m; i++)
        printf(" %d", out[i]);
    printf("\n");
    return 0;
}
```

</details>

```text id="lc30-out" output-of="glued_words.c"
starts: 2 9
```

<SeeLink src="verify/see/glued_words.c" output="lc30-out" label="Step through this in See" />

### Trace on our example {#lc30-trace}

The run prints `starts: 2 9`. The trace below shows how. Before the passes, `need` is `ab:2` and `cd:1`, from the list `ab`, `cd`, `ab`.

**Pass with offset 0.** The chunks are `ab ab ab cd xc da ba`, and the left end `lo` starts at 0.

1. At $hi = 0$ the chunk `ab` enters. Now `cnt` is 1 and `ab` has 1 of its 2 allowed copies.
2. At $hi = 2$ another `ab` enters. `cnt` is 2 and `ab` has 2 of 2.
3. At $hi = 4$ a third `ab` enters. Now `ab` has 3 against a need of 2, so the shrink step runs: the `ab` at index 0 leaves, `lo` becomes 2 and `cnt` drops to 2.
4. At $hi = 6$ the chunk `cd` enters. `cnt` is 3, which equals $k$. The window is `ababcd`, a hit at index 2. The leftmost word, `ab` at index 2, leaves, so `lo` becomes 4 and `cnt` drops to 2.
5. At $hi = 8$ the chunk is `xc`, which is not a word. The counts are cleared and `lo` jumps to 10. The chunks `da` at index 10 and `ba` at index 12 are not words either, so each of them restarts the window again. The loop ends there, because the last letter, at index 14, has no partner to form a chunk.

**Pass with offset 1.** The chunks are `ba ba bc dx cd ab ab`, and the leftover letter at index 0 is not part of this cut.

1. The chunks `ba`, `ba`, `bc` and `dx` at indices 1, 3, 5 and 7 are not words. Each one restarts the window, and after the last of them `lo` is 9.
2. At $hi = 9$ the chunk `cd` enters with `cnt` equal to 1.
3. At $hi = 11$ the chunk `ab` enters, and `cnt` is 2.
4. At $hi = 13$ the chunk `ab` enters again. `ab` has 2 of 2 and `cd` has 1 of 1, so `cnt` is 3 and the window `cdabab` is a hit at index 9.

The two passes report 2 and 9, in that order. The output is grouped by offset, not sorted, so a caller who wants increasing order must sort the hits afterwards. In this example the two orders agree.

Index 0 is not reported because the third `ab` pushed the count of `ab` above its need, and the shrink step removed the first `ab` at once. Index 4 is not reported because the chunk `xc` cleared the window.

<details><summary>Trace of the run</summary>

```text id="lc30-trace" output-of="trace_glued_words.c"
s = abababcdxcdabab (n = 15), words = ab cd ab (k = 3, w = 2, a hit is 6 letters)
need ab:2 cd:1
offset 0: chunks ab ab ab cd xc da ba
  hi = 0, chunk ab: word 0 enters, cnt = 1, have/need ab:1/2 cd:0/1
  hi = 2, chunk ab: word 0 enters, cnt = 2, have/need ab:2/2 cd:0/1
  hi = 4, chunk ab: word 0 enters, cnt = 3, have/need ab:3/2 cd:0/1
    too many ab: ab at 0 leaves, lo = 2, cnt = 2
  hi = 6, chunk cd: word 1 enters, cnt = 3, have/need ab:2/2 cd:1/1
    cnt = 3 = k: HIT at 2 (ababcd); ab at 2 leaves, lo = 4, cnt = 2
  hi = 8, chunk xc: not a word, restart: lo = 10, cnt = 0
  hi = 10, chunk da: not a word, restart: lo = 12, cnt = 0
  hi = 12, chunk ba: not a word, restart: lo = 14, cnt = 0
offset 1: chunks ba ba bc dx cd ab ab
  hi = 1, chunk ba: not a word, restart: lo = 3, cnt = 0
  hi = 3, chunk ba: not a word, restart: lo = 5, cnt = 0
  hi = 5, chunk bc: not a word, restart: lo = 7, cnt = 0
  hi = 7, chunk dx: not a word, restart: lo = 9, cnt = 0
  hi = 9, chunk cd: word 1 enters, cnt = 1, have/need ab:0/2 cd:1/1
  hi = 11, chunk ab: word 0 enters, cnt = 2, have/need ab:1/2 cd:1/1
  hi = 13, chunk ab: word 0 enters, cnt = 3, have/need ab:2/2 cd:1/1
    cnt = 3 = k: HIT at 9 (cdabab); cd at 9 leaves, lo = 11, cnt = 2
starts: 2 9
```

</details>

<Quiz id="q3" />

### Cost and edge cases {#lc30-cost}

**Time.** In one pass the right end visits about $n / w$ chunks, and every chunk enters the window once and leaves at most once. Over the $w$ passes that is about $n$ chunk visits. Each visit calls `word_id`, which compares the chunk with up to $k$ words of $w$ letters, so the total is $\Theta(nkw)$ with this linear lookup. With a hash table from word to id, a lookup costs $O(w)$ and the total drops to $\Theta(nw)$. The brute force costs about $nk^2w$, so the window saves a factor of $k$ even before the hash table.

For the example, each of the 2 passes visits 7 chunks and the 14 visits cover the 15 letters except the single letter that the cut leaves over. Each chunk is looked at once per pass, and no letter is compared again and again as the brute force does.

**Space.** The two count tables hold one entry per word of the list, so the space is $\Theta(k)$. The output array is separate and can hold up to $n$ indices.

**Overflow.** Counts never exceed $k$ and indices never exceed $n$, so ordinary `int` is enough. The loop condition `hi + w <= n` stops the right end before a chunk would reach past the end of the text, so `strncmp` never reads beyond the string.

**Edge cases.**

- An empty text, or a text shorter than $kw$ letters, has no starts. The loop never runs and the answer is empty.
- One word of one letter: the text `a` with the list `a` gives index 0.
- A repeated word: the text `abab` with the list `ab`, `ab` gives index 0, because `need` for `ab` is 2.
- Overlapping hits: the text `ababab` with the list `ab`, `ab` gives 0 and 2. This works because only the leftmost word leaves after a hit. Clearing the whole window after a hit would find only index 0.
- Any order: the text `abba` with the list `a`, `b` gives 0 and 2, since `ab` and `ba` are both arrangements of the list.
- A hit that only a later offset finds: in `xabcd` with the list `ab`, `cd`, the hit is at index 1, found by the pass with offset 1.
- A word that never occurs in the text gives an empty answer, and a near miss such as `abd` in place of `abc` is rejected because its count never matches.

<Quiz id="q4" />

> [!NOTE] Interview corner
> **What to say aloud.** "Cutting the text into chunks of $w$ letters turns this into a window of words that slides by $w$. There are $w$ ways to cut, so I run the window once per offset, and every start index belongs to exactly one offset. I keep `need` and `have` per word and a count of words in the window. A chunk that is not a word restarts the window. A count above its need shrinks the window from the left. When the count of words equals $k$ I record a hit and let the leftmost word leave. Every chunk enters and leaves once per pass, so the time is $O(nw)$ with a hash table for the words and the memory is $O(k)$."
>
> **Usual follow-ups.**
> - Why $w$ offsets and not $n$ starts? A start $i$ is visited by the pass whose offset is $i \bmod w$, and the window shares work between neighbouring starts of the same cut.
> - What if the words have different lengths? The chunk idea no longer works, because the cut depends on which words are chosen. The problem then needs backtracking or a different technique.
> - How would you look a chunk up quickly? Put the words in a hash table that maps each word to its id, which makes a lookup $O(w)$.
> - In what order are hits reported? They come out grouped by offset. Sort them if increasing order is required.
> - What if $kw$ is larger than $n$? There are no starts, the loop does not run and the answer is empty.
>
> **Classic mistakes.**
> - Trying every start and rebuilding the counts each time, which costs about $nk^2w$.
> - Running only the offset 0 pass, which misses index 9 in our example.
> - Clearing the whole window after a hit, which misses overlapping hits such as the index 2 in `ababab`.
> - Giving the copies of a repeated word different ids, so that the window can never fill.
> - Forgetting to clear the counts after a chunk that is not a word, so that stale counts leak into the next window.
> - Shrinking with `if` where `while` is needed, or reading past the end of the text without the `hi + w <= n` guard.

## What carries over to other problems {#carry}

The solution has three ideas that apply beyond this problem. First, when the natural unit of a window is larger than one element, cut the input into units and slide by one unit. Second, when the cut is not unique, run the window once per cut; the number of cuts is the unit length, which is small. Third, the window logic itself is the familiar one: a count per kind of item, a restart when something impossible enters, a shrink from the left when a count is too high, and a hit when the number of items equals what the pattern needs.

