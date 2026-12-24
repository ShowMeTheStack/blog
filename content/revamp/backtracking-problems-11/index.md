---
title: "Backtracking, Round 2, 11: All Sentence Splits"
slug: "backtracking-problems-11"
date: "2026-12-24"
updated: "2026-12-24"
description: "Print every way to cut a string into dictionary words, each sentence once. Backtracking over the end of the next word, with a table filled from the right that removes every dead end."
tags: [data-structures, algorithms, interview-problems, backtracking, c]
series: "Data Structures and Algorithms"
series_order: 327
teaches: [lc140-word-break-ii]
mentions: [word-search-grid]
prerequisites: [backtracking, backtracking-problems-10]
merged_from: []
---

Every backtracking function has the same three lines. It **chooses** one option and adds it to a single shared partial answer, **explores** the rest of the problem by calling itself, and **unchooses** by restoring the shared answer to what it was. The whole search is a depth-first walk of a tree of choices, and **pruning** means never stepping into a node that cannot lead to an answer. [Choose, explore, unchoose](/backtracking#choose-explore-unchoose) explains the pattern, and [the previous chapter](/backtracking-problems-10) applied it to repairing a bracket string.

This chapter has one problem: list every way to split a string into dictionary words. The choice at each step is where the next word ends, and the pruning rule needs one extra piece of knowledge, a yes-or-no table computed once from the right-hand end of the string.

## Every way to cut a string into dictionary words {#lc140}

Practise it on LeetCode: 140. Word Break II.

We are given a string `s` of at most 20 lower-case letters and a dictionary of `d` words. Any word may be used any number of times. The task is to put single spaces into `s` so that every piece is a dictionary word, and to produce every sentence that can be made this way, each one once, in alphabetical order. If no sentence exists, the answer is empty. The empty string has exactly one sentence, the empty one.

Our example is `s = "sunflowerpot"`, which has 12 letters, and a dictionary of 6 words: `sun`, `flow`, `flower`, `pot`, `sunflower` and `flowerpot`. A cut can only go in a gap between two letters, and 12 letters have 11 gaps. Numbering the positions 0 to 12, with position 0 before the first letter and position 12 after the last, a piece is the text between two positions. The string has 3 sentences:

```text
sun flower pot
sun flowerpot
sunflower pot
```

The start `sun flow` looks promising, since both pieces are words, but the remainder `erpot` is not a word and cannot be cut into words, so that branch produces nothing.

### Brute force {#lc140-brute}

Between two neighbouring letters there is either a cut or no cut. A string of $n$ letters has $n - 1$ gaps with two choices each, so there are $2 \cdot 2 \cdots 2 = 2^{n-1}$ ways to cut it. The brute force numbers them with a mask from 0 to $2^{n-1} - 1$, where bit $b$ set means a cut after letter $b$. For each mask it walks along the letters, tests every piece against the dictionary, and keeps the cutting only when every piece is a word.

For our 12 letters that is 2048 cuttings, and the program below finds that only 3 of them are sentences. The cost is $2^{n-1}$ cuttings times up to $n$ letters to check each one, and it is paid every time, whether or not any sentence exists. At $n = 20$ there are 524288 cuttings, and the same short piece is tested against the dictionary again and again. The sentences also come out in mask order, which is not alphabetical.

<details><summary>Brute force program</summary>

```c title="word_splits_brute.c"
#include <stdio.h>
#include <string.h>

#define MAXN 20
#define MAXS (2 * MAXN)

/* Same task by brute force. Between two neighbouring letters there is
   a cut or no cut, so n letters give 2^(n-1) ways to cut; try every
   one and keep those whose every piece is a word. */
static int piece_is_word(const char *p, int len,
                         const char *dict[], int d)
{
    int k;
    for (k = 0; k < d; k++)
        if ((int)strlen(dict[k]) == len
            && strncmp(p, dict[k], (size_t)len) == 0)
            return 1;
    return 0;
}

int word_splits_brute(const char *s, const char *dict[], int d,
                      char dest[][MAXS])
{
    int n = (int)strlen(s), count = 0, i, start, len, ok;
    unsigned mask;
    char *o;
    if (n == 0) {              /* the empty string: one empty sentence */
        dest[0][0] = '\0';
        return 1;
    }
    for (mask = 0; mask < (1u << (n - 1)); mask++) {
        ok = 1;                /* bit b of mask set: a cut after letter b */
        o = dest[count];
        len = 0;
        start = 0;
        for (i = 0; i < n && ok; i++) {
            if (i < n - 1 && !((mask >> i) & 1))
                continue;      /* no cut here: the piece goes on */
            if (!piece_is_word(s + start, i + 1 - start, dict, d)) {
                ok = 0;
                break;
            }
            if (len > 0)
                o[len++] = ' ';
            memcpy(o + len, s + start, (size_t)(i + 1 - start));
            len += i + 1 - start;
            start = i + 1;
        }
        if (ok) {
            o[len] = '\0';
            count++;
        }
    }
    return count;
}

int main(void)
{
    static char res[64][MAXS];
    const char *dict[] = {"sun", "flow", "flower", "pot",
                          "sunflower", "flowerpot"};
    const char *s = "sunflowerpot";
    int k, i;
    k = word_splits_brute(s, dict, 6, res);
    for (i = 0; i < k; i++)
        printf("%s\n", res[i]);
    printf("%d sentences from %u cuttings tried\n", k,
           1u << (strlen(s) - 1));
    return 0;
}
```

```text output-of="word_splits_brute.c"
sun flowerpot
sunflower pot
sun flower pot
3 sentences from 2048 cuttings tried
```

</details>

<Quiz id="q1" />

### The key observation {#lc140-idea}

Build the sentence from the left. Standing at position `i`, with `str[0..i-1]` already placed in the sentence, the next word is any dictionary word that starts at `i`. Trying every end position `j` from `i + 1` to `n` and asking whether `str[i..j-1]` is a word covers all the choices. This is choose, explore, unchoose on one shared sentence buffer.

The remaining trouble is dead ends. Take the string `aaaaaaab` with the words `a`, `aa` and `aaa`. The letter `b` can never be covered, yet the search happily tries every way to cut the seven letters `a` before discovering this, and it makes 96 calls to find nothing. The fix is to know in advance which positions are hopeless. Define `can[i]` to be true when the part of the string from `i` to the end can be cut into words. Then `can[n]` is true, because nothing is left to cut, and `can[i]` is true when some word runs from `i` to a position `j` with `can[j]` true. The table is filled from the right, because each entry depends on entries further right.

The walk now steps to `j` only when `can[j]` is true. Every call that is made can reach at least one complete sentence, so no work is spent on dead ends, and the running time is proportional to the size of the output.

<Quiz id="q2" />

### The solution in C {#lc140-code}

The solution is built from four small functions, listed in the full program below. `is_word(i, j)` returns true when `str[i..j-1]` equals a dictionary word, comparing lengths first. `fill_can()` builds the table from the right. `walk(i)` is the backtracking function, and `word_splits` sets up the globals, fills the table and calls `walk(0)`. The visible part is the entry point, since the idea is in the order of its last two calls.

In `fill_can`, the inner loop stops at the first `j` that works, because one way to finish is enough to set `can[i]`. In `walk`, the loop over `j` skips a `j` when `can[j]` is false or when the piece is not a word. Otherwise it appends a space (only when the sentence is not empty) and the letters of the piece, calls `walk(j)`, and then sets `slen = saved`, which cuts the buffer back to its old length. That single assignment is the unchoose step.

The loop runs over end positions and not over dictionary entries. A word that appears twice in the dictionary therefore cannot produce the same sentence twice. Because ends are tried from shortest to longest, the sentences come out in alphabetical order: two different sentences first differ at some cut, and the one with the shorter piece has a space where the other has a letter, and a space sorts before every letter.

```c id="lc140-core"
/* Stores every way to cut s into dictionary words in dest, one
   sentence per row, and returns how many there are. s has at
   most MAXN letters; any word may be used again. */
int word_splits(const char *s, const char *dict[], int d,
                char dest[][MAXS])
{
    str = s;
    n = (int)strlen(s);
    words = dict;
    nwords = d;
    out = dest;
    count = 0;
    slen = 0;
    fill_can();
    walk(0);
    return count;
}
```

<details><summary>Full program</summary>

```c title="word_splits.c"
#include <stdio.h>
#include <string.h>

#define MAXN 20                /* letters in the string */
#define MAXS (2 * MAXN)        /* letters and spaces of a sentence */

const char *str;               /* the string being cut */
int n;                         /* its length */
const char **words;            /* the dictionary */
int nwords;
int can[MAXN + 1];             /* can[i]: str[i..n-1] cuts into words */
char sent[MAXS];               /* the sentence built so far */
int slen;                      /* its length */
char (*out)[MAXS];             /* the finished sentences */
int count;

int is_word(int i, int j)      /* 1 if str[i..j-1] is a word */
{
    int k;
    for (k = 0; k < nwords; k++)
        if ((int)strlen(words[k]) == j - i
            && strncmp(str + i, words[k],
                       (size_t)(j - i)) == 0)
            return 1;
    return 0;
}

void fill_can(void)            /* yes or no table, from the right */
{
    int i, j;
    can[n] = 1;                /* nothing left to cut */
    for (i = n - 1; i >= 0; i--) {
        can[i] = 0;
        for (j = i + 1; j <= n; j++)
            if (can[j] && is_word(i, j)) {
                can[i] = 1;
                break;
            }
    }
}

void walk(int i)               /* str[0..i-1] is already in sent */
{
    int j, saved = slen;
    if (i == n) {              /* all cut: one sentence */
        sent[slen] = '\0';
        strcpy(out[count++], sent);
        return;
    }
    for (j = i + 1; j <= n; j++) {
        if (!can[j] || !is_word(i, j))
            continue;          /* no word, or a dead end after it */
        if (slen > 0)
            sent[slen++] = ' ';
        memcpy(sent + slen, str + i,
               (size_t)(j - i));    /* choose the word */
        slen += j - i;
        walk(j);               /* explore */
        slen = saved;          /* unchoose */
    }
}

/* Stores every way to cut s into dictionary words in dest, one
   sentence per row, and returns how many there are. s has at
   most MAXN letters; any word may be used again. */
int word_splits(const char *s, const char *dict[], int d,
                char dest[][MAXS])
{
    str = s;
    n = (int)strlen(s);
    words = dict;
    nwords = d;
    out = dest;
    count = 0;
    slen = 0;
    fill_can();
    walk(0);
    return count;
}

int main(void)
{
    static char res[64][MAXS];
    const char *dict[] = {"sun", "flow", "flower", "pot",
                          "sunflower", "flowerpot"};
    int k, i;
    k = word_splits("sunflowerpot", dict, 6, res);
    for (i = 0; i < k; i++)
        printf("%s\n", res[i]);
    printf("%d sentences\n", k);
    return 0;
}
```

</details>

```text id="lc140-out" output-of="word_splits.c"
sun flower pot
sun flowerpot
sunflower pot
3 sentences
```

<SeeLink src="verify/see/word_splits.c" output="lc140-out" label="Step through this in See" />

<Quiz id="q3" />

### Trace on our example {#lc140-trace}

The trace below starts with the table. At `i = 12` there is nothing left, so `can[12] = 1`. Positions 11 and 10 start with `t` and `o`, and no word starts with those letters, so both entries are 0. At `i = 9` the word `pot` ends at 12 and `can[12] = 1`, so `can[9] = 1`. Positions 8 down to 4 begin with `r`, `e`, `w`, `o` and `l`, and none of them starts a word, so those entries are 0. At `i = 3` the loop meets `flow` first, which ends at 7, but `can[7] = 0`. It continues to `flower`, which ends at 9 where `can[9] = 1`, so `can[3] = 1` and the loop stops. Positions 2 and 1 start no word. At `i = 0` the word `sun` ends at 3 and `can[3] = 1`, so `can[0] = 1`. The finished table is `1 0 0 1 0 0 0 0 0 1 0 0 1`, and the positions holding 1 are exactly the places where a cut may fall.

The walk then follows the table. Call 1 is `walk(0)` with an empty sentence. Two words start at 0, `sun` (ending at 3) and `sunflower` (ending at 9), and both are allowed. It chooses `sun`, and call 2 is `walk(3)`. Three words start at 3. `flow` is skipped because `can[7] = 0`, and `flower` is chosen, giving call 3 at position 9 with the sentence `sun flower`. There `pot` is chosen, and call 4 at position 12 reaches the end and records result 1, `sun flower pot`. Returning, each level unchooses its word: the sentence goes back to `sun flower`, then to `sun`. Back in call 2 the word `flowerpot` is chosen, and call 5 at position 12 records result 2, `sun flowerpot`. Then call 2 is finished and the sentence returns to the empty string.

Back in call 1 the word `sunflower` is chosen. Call 6 at position 9 chooses `pot`, and call 7 at position 12 records result 3, `sunflower pot`. The search ends after 7 calls and 3 sentences, and the only skipped word was `flow`.

<details><summary>Trace of the run</summary>

```text id="lc140-trace" output-of="word_splits_trace.c"
table from the right: can[12]=1
i=11: no word starts at t -> can[11]=0
i=10: no word starts at o -> can[10]=0
i=9: pot ends at 12, can[12]=1 -> can[9]=1
i=8: no word starts at r -> can[8]=0
i=7: no word starts at e -> can[7]=0
i=6: no word starts at w -> can[6]=0
i=5: no word starts at o -> can[5]=0
i=4: no word starts at l -> can[4]=0
i=3: flow ends at 7, can[7]=0 flower ends at 9, can[9]=1 -> can[3]=1
i=2: no word starts at n -> can[2]=0
i=1: no word starts at u -> can[1]=0
i=0: sun ends at 3, can[3]=1 -> can[0]=1
can = 1 0 0 1 0 0 0 0 0 1 0 0 1
call 1: walk(0) sent = ""
        choose sun, sent = "sun"
call 2:   walk(3) sent = "sun"
          skip flow, can[7]=0
          choose flower, sent = "sun flower"
call 3:     walk(9) sent = "sun flower"
            choose pot, sent = "sun flower pot"
call 4:       walk(12) result 1: "sun flower pot"
            unchoose, sent = "sun flower"
          unchoose, sent = "sun"
          choose flowerpot, sent = "sun flowerpot"
call 5:     walk(12) result 2: "sun flowerpot"
          unchoose, sent = "sun"
        unchoose, sent = ""
        choose sunflower, sent = "sunflower"
call 6:   walk(9) sent = "sunflower"
          choose pot, sent = "sunflower pot"
call 7:     walk(12) result 3: "sunflower pot"
          unchoose, sent = "sunflower"
        unchoose, sent = ""
3 sentences, 7 calls
```

</details>

<Quiz id="q4" />

### Cost and edge cases {#lc140-cost}

**Table.** For each of the $n$ start positions, the loop tries up to $n$ ends, and each `is_word` call compares against up to $d$ words of length at most $L$. This gives $O(n^2 d L)$ time, which for $n = 20$ and $d = 6$ is a few thousand steps, and $O(n)$ space.

**Walk.** Because of the table, every call lies on the path to at least one sentence. If there are $S$ sentences, each with at most $n$ words, there are at most $S \cdot n$ calls, and each call does a loop of $n$ ends costing $O(dL)$ each. The total is $O(S \, n^2 d L)$, which grows with the output. No algorithm can do better in general, since all $S$ sentences, each up to $2n$ characters, have to be written. The sentence buffer needs $2n$ characters for letters and spaces, and the recursion is at most $n$ deep.

$S$ itself can be large. A string of $n$ letters `a` with the words `a`, `aa`, `aaa` and so on up to length $n$ has $2^{n-1}$ sentences, one for each cutting. The brute force pays $2^{n-1}$ always, and the table version pays it only when the answers exist. With only `a`, `aa` and `aaa` as words, 16 letters give 10609 sentences, fewer than $2^{15} = 32768$ because a piece has at most 3 letters.

**Edge cases.**
- The empty string gives one empty sentence: `can[0] = can[n] = 1`, and the first call is already at the end.
- A word longer than the string never fits, so `sun` with the dictionary `sunflower`, `sun` gives just `sun`.
- A string with no split, such as `aaaaaaab`, prints nothing and costs one call, because `can[0] = 0` and the walk loop skips every `j`.
- A repeated dictionary word, such as `pot` twice, does not repeat a sentence, for the reason given above.

> [!NOTE] Interview corner
> **Say aloud.** "The number of answers can be exponential, so I cannot beat the size of the output. I do backtracking over the end of the next word: choose a dictionary word that starts here, explore the rest, and unchoose by cutting the buffer back to its old length. To avoid wasted work I first compute `can[i]` from the right, which says whether the suffix from `i` can be split at all, and I only enter position `j` when `can[j]` is true. Every call then produces at least one sentence."
>
> **Usual follow-ups.**
> 1. Only say whether a split exists: the table `can` alone answers it in $O(n^2)$ time with a hash set of words. To count the splits, use `ways[i]`, the sum of `ways[j]` over the words from `i` to `j`.
> 2. A dictionary of 100000 words: store the words in a hash set or a trie, and stop extending a piece as soon as no word has that prefix, instead of the linear scan in `is_word`.
> 3. Memoise on `i` instead of using the table: store the list of sentences of each suffix. Repeated suffixes are then computed once, at the cost of more memory.
> 4. Any order is allowed: then the argument about alphabetical order is not needed.
>
> **Classic mistakes.** Forgetting `slen = saved`, so that sentences grow into each other. Adding a leading or trailing space instead of testing `slen > 0`. Returning duplicates by looping over dictionary entries instead of end positions. Running the plain search on a string like `aaaaaaab` and exceeding the time limit. A sentence buffer smaller than $2n$ characters.

## What the table saves {#table-payoff}

The answers of the search do not depend on the table, which only removes calls that lead nowhere. On our example it saves one call, 8 without it and 7 with it. On `aaaaaaab` with the words `a`, `aa` and `aaa`, the search without the table makes 96 calls and finds nothing, and with the table it makes 1 call. Longer strings widen the gap quickly: a string of 24 letters `a` followed by `b` and the same words makes more than a million calls without the table, and still 1 with it.

A short summary of the chapter: the choice at each step is the end of the next word, the shared buffer is restored with `slen = saved`, and `can[i]`, filled once from the right, guarantees that every call ends in a sentence. The brute force examines $2^{n-1}$ cuttings regardless of the answer, whereas the table version works in time proportional to the output.

To practise, try changing the program to count the sentences without listing them, to print only the longest sentence, or to stop after the first five.

<Quiz id="q5" />
