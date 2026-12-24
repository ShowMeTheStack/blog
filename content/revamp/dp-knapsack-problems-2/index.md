---
title: "DP Knapsack 2: Counting Coin Combinations and Segmenting a String into Dictionary Words"
slug: "dp-knapsack-problems-2"
date: "2026-12-24"
updated: "2026-12-24"
description: "Counting the different sets of coins that pay an amount, and deciding whether a string can be cut into dictionary words, each solved with one table filled from small cases to large ones."
tags: [data-structures, algorithms, interview-problems, dp-knapsack, c]
series: "Data Structures and Algorithms"
series_order: 162
teaches: [lc518-coin-change-ii, lc139-word-break]
mentions: [zero-one-knapsack, unbounded-knapsack, longest-common-subsequence, edit-distance]
prerequisites: [dynamic-programming-patterns, dp-knapsack-problems-1]
merged_from: []
---

The [unbounded knapsack](/dynamic-programming-patterns#unbounded) of the dynamic programming chapter has items with a size, unlimited copies of each, and a target, and the table is indexed by the target. The [previous chapter](/dp-knapsack-problems-1) used it to find the fewest coins for an amount, where each cell holds a minimum. This chapter keeps the same table and changes what a cell holds. In the first problem a cell counts the ways to reach its target, so the minimum becomes a sum. In the second problem the targets are the prefixes of a string, a cell holds yes or no, and a cell may depend on any earlier cell instead of a fixed set of smaller targets.

The two problems are the number of different sets of coins that pay an amount, and whether a string can be cut into dictionary words. Each follows the same four questions: what a cell means, how it is computed from smaller cells, which cell is known at the start, and in which order the cells are filled.

## Ways to pay an amount {#lc518}

Practise it on LeetCode: 518. Coin Change II.

A cashier has coins of the values 1, 3 and 4 and as many coins of each value as needed. The task is to count the ways to pay exactly 6. Two payments are the same way when they use the same number of coins of each value, so 1 + 3 + 1 + 1 and 3 + 1 + 1 + 1 are one way. For the amount 6 there are 4 ways:

- six coins of value 1,
- three coins of value 1 and one coin of value 3,
- two coins of value 3,
- two coins of value 1 and one coin of value 4.

Paying 0 has exactly one way, the empty payment, and an amount that no combination of coins reaches has 0 ways.

### Brute force {#lc518-brute}

A direct approach decides the coins one value at a time. Coin value number i is used t times, for every t whose total still fits into the amount that remains, and the later coin values pay the rest. When the remaining amount is 0, one way has been found. When the coins are used up and something remains, the attempt fails. For the coins 1, 3 and 4 the program below answers 4 ways, as the list above says.

This recursion has no memory. After three coins of value 1 and none of value 3, the later coins must pay 3. After no coin of value 1 and one coin of value 3 they must pay 3 as well, and the whole subtree below is explored a second time. A question is a pair: how many coin values are still available, and how much remains to pay. There are only 4 · 7 = 28 different pairs for 3 coin values and the amount 6, while the number of calls multiplies with every added coin value and grows exponentially in the number of coin values.

<details><summary>Brute force program</summary>

```c title="coin_ways_brute.c"
#include <stdio.h>

/* Brute force: coin i is used t times, for every
   t that still fits, and the rest is made from
   the later coins. No memory, so the same
   questions are asked again and again. */
static unsigned long count(const int coin[], int k,
                           int i, int rest)
{
    unsigned long total = 0;
    int t;
    if (rest == 0)
        return 1;
    if (i == k)
        return 0;
    for (t = 0; t * coin[i] <= rest; t++)
        total += count(coin, k, i + 1,
                       rest - t * coin[i]);
    return total;
}

unsigned long coin_ways_brute(const int coin[], int k,
                              int amount)
{
    return count(coin, k, 0, amount);
}

int main(void)
{
    int coin[] = {1, 3, 4};
    printf("%lu ways\n", coin_ways_brute(coin, 3, 6));
    return 0;
}
```

```text output-of="coin_ways_brute.c"
4 ways
```

</details>

### The key observation {#lc518-idea}

Let `ways[a]` be the number of ways to pay `a` using only the coin values brought in so far. At the start no coin has been brought in, so only the empty payment exists: `ways[0]` is 1 and every other cell is 0.

Now bring in a new coin value `c`. A payment of `a` that uses at least one coin of value `c` becomes a payment of `a - c` when one such coin is removed, and the smaller payment may still use `c`. A payment that uses no coin of value `c` was already counted. Therefore

`ways[a] = ways[a] + ways[a - c]`,

where the cell on the right of the equals sign is the old value and `ways[a - c]` already contains coin value `c`. The second condition decides the loop direction. The amounts are visited from small to large, so when `a` is updated, `ways[a - c]` has already received its update for this coin, and a coin value may be used any number of times.

The order of the two loops decides what is counted. With the coin values in the outer loop, every payment is built coin value by coin value: first some coins of value 1, then some of value 3, then some of value 4. Each set of coins is built in exactly one way, so sets are counted. If the amount were the outer loop and the coins the inner loop, 1 + 3 + 1 + 1 and 3 + 1 + 1 + 1 would be built separately, and the table would count ordered sequences. For the coins 1, 3, 4 and the amount 6 that count is 9 instead of 4.

### The solution in C {#lc518-code}

The function clears the array, sets `ways[0] = 1` and runs one pass over the amounts for each coin value. The inner loop starts at `coin[i]`, because a smaller amount cannot contain that coin. The array has room for the amounts up to 200, which is the size `MAXA` fixes.

```c title="coin_ways.c"
#include <stdio.h>

#define MAXA 200

/* Counts the different sets of coins that add up
   to amount. Order does not matter and every coin
   value may be used any number of times. */
unsigned long coin_ways(const int coin[], int k,
                        int amount)
{
    unsigned long ways[MAXA + 1];
    int i, a;
    for (a = 0; a <= amount; a++)
        ways[a] = 0;
    ways[0] = 1;
    for (i = 0; i < k; i++)
        for (a = coin[i]; a <= amount; a++)
            ways[a] += ways[a - coin[i]];
    return ways[amount];
}

int main(void)
{
    int coin[] = {1, 3, 4};
    printf("%lu ways\n", coin_ways(coin, 3, 6));
    return 0;
}
```

```text id="lc518-out" output-of="coin_ways.c"
4 ways
```

<SeeLink src="verify/see/coin_ways.c" output="lc518-out" label="Step through this in See" />

### Trace on our example {#lc518-trace}

The start line of the trace shows the array with a single 1. The pass for coin value 1 turns every cell into 1, since each amount can be paid in one way by coins of value 1 alone. After this pass `ways` reads 1 1 1 1 1 1 1.

The pass for coin value 3 starts at amount 3. The update `ways[3] = 1 + ways[0]` gives 2, the ways 1 + 1 + 1 and 3. The cells for 4 and 5 become 2 in the same way. At amount 6 the update is `ways[6] = 1 + ways[3]`. The cell `ways[3]` is already 2 and contains the way with a coin of value 3, so the sum is 3. These are six coins of value 1, three of value 1 with one of value 3, and two of value 3. The last one only appears because the pass reads a cell that was updated in the same pass.

The pass for coin value 4 starts at amount 4. The cells for 4 and 5 become 3, and `ways[6] = 3 + ways[2]` becomes 4, which adds the way with two coins of value 1 and one coin of value 4. The answer is `ways[6]`, which is 4.

<details><summary>Trace of the run</summary>

```text id="lc518-trace" output-of="coin_ways_trace.c"
start  ways: 1 0 0 0 0 0 0
coin 1 (i = 0)
  a = 1: ways[1] = 0 + ways[0] = 1 -> 1
  a = 2: ways[2] = 0 + ways[1] = 1 -> 1
  a = 3: ways[3] = 0 + ways[2] = 1 -> 1
  a = 4: ways[4] = 0 + ways[3] = 1 -> 1
  a = 5: ways[5] = 0 + ways[4] = 1 -> 1
  a = 6: ways[6] = 0 + ways[5] = 1 -> 1
after coin 1  ways: 1 1 1 1 1 1 1
coin 3 (i = 1)
  a = 3: ways[3] = 1 + ways[0] = 1 -> 2
  a = 4: ways[4] = 1 + ways[1] = 1 -> 2
  a = 5: ways[5] = 1 + ways[2] = 1 -> 2
  a = 6: ways[6] = 1 + ways[3] = 2 -> 3
after coin 3  ways: 1 1 1 2 2 2 3
coin 4 (i = 2)
  a = 4: ways[4] = 2 + ways[0] = 1 -> 3
  a = 5: ways[5] = 2 + ways[1] = 1 -> 3
  a = 6: ways[6] = 3 + ways[2] = 1 -> 4
after coin 4  ways: 1 1 1 2 3 3 4
answer 4
```

</details>

### Cost and edge cases {#lc518-cost}

There are k passes over at most amount cells each, so the time is proportional to k times the amount. In our example the three passes update 6, 4 and 3 cells, 13 updates in all. The recursion explores every combination, and the table answers each of its 28 questions once. The space is one array of amount + 1 cells, 7 here. The two-index table of the knapsack chapter has k + 1 rows, 4 here, and the program keeps only the current row, which is possible because the update reads cells of the same row.

Edge cases deserve a sentence each.

- Amount 0 has 1 way. The function returns `ways[0]`, which is 1, and the loops do nothing useful.
- An amount that cannot be reached, such as 3 with the single coin value 2, has 0 ways. The same happens when every coin is larger than the amount, because the inner loop does not run.
- With no coins at all, the amount 5 has 0 ways and the amount 0 still has 1 way.
- Larger answers appear quickly. The amount 200 with the eight coin values 1, 2, 5, 10, 20, 50, 100 and 200 has 73682 ways. A count can overflow the type, so ask whether the answer is guaranteed to fit or must be given modulo a number.
- The program stores amounts up to 200. For larger amounts allocate amount + 1 cells.
- If a coin value appears twice, the program treats the two entries as different coins. Problems usually promise distinct values.

> [!NOTE] Interview corner
> **What to say aloud.** "Let `ways[a]` be the number of ways to pay `a` with the coins seen so far. The empty payment gives `ways[0] = 1`. For each coin I add `ways[a - c]` into `ways[a]`, scanning `a` upward so that a coin may repeat. Coins form the outer loop so that each set is counted once. The time is k times the amount and the space is the amount."
>
> **Usual follow-ups.**
> - Order matters, so 1 + 3 and 3 + 1 are different: put the amount in the outer loop. For 1, 3, 4 and 6 the answer is 9.
> - The fewest coins instead of the number of ways: replace the sum by a minimum with the value 1 added, as in [the previous chapter](/dp-knapsack-problems-1#lc322), with `ways[0] = 0` and a large value elsewhere.
> - Each coin may be used at most once: scan the amounts downward, which is the [0/1 knapsack](/dynamic-programming-patterns#knapsack).
>
> **Classic mistakes.** Swapping the loops without noticing that the question changed. Writing `ways[0] = 0`, which makes every cell 0. Starting the inner loop at 0, which reads a negative index. Forgetting to clear the array before the first pass.

<Quiz id="q1" />

<Quiz id="q2" />

## Cutting a string into dictionary words {#lc139}

Practise it on LeetCode: 139. Word Break.

A string and a list of words are given, and the words may be used as often as wanted. Can the string be cut into consecutive pieces so that every piece is a word? The answer is yes or no. Our example is the string `rocksolid` with the words `rocks`, `rock`, `solid` and `old`. The answer is yes, because rock + solid works. A tempting rule takes the longest word at the front each time. It takes `rocks`, and the remaining letters `olid` start no word, so the rule gives up although a cut exists.

### Brute force {#lc139-brute}

Try every word that starts the string, and cut the rest of the string in the same way. The recursion returns yes when the rest is empty. For `rocksolid` this is quick: the first word that fits is `rock`, then `solid` fits, and the whole search makes 3 calls.

The cost shows when the answer is no. With the words `a`, `aa` and `aaa` and a string of letters a that ends in a b, every way of splitting the letters a is tried before the search gives up. The program counts the calls: 52 for 7 letters, 2031 for 13 letters, 266079 for 21 letters and 34850335 for 29 letters. Eight more letters multiply the calls by more than 100. The reason is the same as before. A call depends only on which suffix of the string remains, and a string of 29 letters has only 30 different suffixes, but the recursion solves the same suffix over and over.

<details><summary>Brute force program</summary>

```c title="word_cut_brute.c"
#include <stdio.h>
#include <string.h>

static unsigned long calls;

static int has_word(const char *p, int len,
                    const char *dict[], int d)
{
    int k;

    for (k = 0; k < d; k++)
        if ((int)strlen(dict[k]) == len
            && strncmp(p, dict[k], (size_t)len) == 0)
            return 1;
    return 0;
}

/* try every first word, then cut the rest the same way */
int cut_from(const char *s, const char *dict[],
             int d)
{
    int n = (int)strlen(s), len;

    calls++;
    if (n == 0)
        return 1;
    for (len = 1; len <= n; len++)
        if (has_word(s, len, dict, d)
            && cut_from(s + len, dict, d))
            return 1;
    return 0;
}

int word_cut_brute(const char *s, const char *dict[], int d)
{
    return cut_from(s, dict, d);
}

int main(void)
{
    const char *dict[] = {"rocks", "rock", "solid", "old"};
    const char *dict2[] = {"a", "aa", "aaa"};
    const char *t[] = {"aaaaaab", "aaaaaaaaaaaab", "aaaaaaaaaaaaaaaaaaaab",
                       "aaaaaaaaaaaaaaaaaaaaaaaaaaaab"};
    int k, r;

    calls = 0;
    r = word_cut_brute("rocksolid", dict, 4);
    printf("rocksolid: %d, %lu calls\n", r, calls);
    for (k = 0; k < 4; k++) {
        calls = 0;
        r = word_cut_brute(t[k], dict2, 3);
        printf("%lu letters, no cut: %d, %lu calls\n",
               (unsigned long)strlen(t[k]), r, calls);
    }
    return 0;
}
```

```text output-of="word_cut_brute.c"
rocksolid: 1, 3 calls
7 letters, no cut: 0, 52 calls
13 letters, no cut: 0, 2031 calls
21 letters, no cut: 0, 266079 calls
29 letters, no cut: 0, 34850335 calls
```

</details>

### The key observation {#lc139-idea}

Let `ok[i]` be 1 when the first i letters of the string can be cut into words. The empty prefix can be cut, so `ok[0]` is 1. For a longer prefix, look at its last piece. If the last piece is the word `s[j..i-1]`, the prefix can be cut exactly when the first j letters can be cut. Therefore `ok[i]` is 1 when some j below i has `ok[j]` equal to 1 and the piece from j to i - 1 is a word. The answer is `ok[n]` for a string of n letters.

The table keeps every position at which a cut is possible, where the greedy rule commits to one. In `rocksolid` the positions 4 and 5 are both good cut points, and only the position 4 leads to the end. Each cell may use any earlier cell, so the table is filled from left to right and all of it stays in memory.

### The solution in C {#lc139-code}

The function first declares the table `ok` with `MAXN + 1` cells and sets `ok[0] = 1`. For each end position i it clears `ok[i]` and tries every start j below i. A start only counts when `ok[j]` is 1, and then the helper `is_word` tests the piece that begins at `s + j` and has `i - j` letters. The first success sets `ok[i]` and leaves the inner loop with `break`.

The helper, shown in the full program below, compares the length of each dictionary word with the length of the piece first, and compares the letters with `strncmp` only when the lengths agree. The piece is a part of the middle of the string and is not followed by a string terminator, so `strcmp` would compare too much.

```c id="lc139-core"
/* 1 if s can be cut into dictionary words */
int word_cut(const char *s, const char *dict[],
             int d)
{
    int n = (int)strlen(s), ok[MAXN + 1], i, j;

    /* the empty start can always be cut */
    ok[0] = 1;
    for (i = 1; i <= n; i++) {
        ok[i] = 0;
        /* the last word is s[j..i-1] */
        for (j = 0; j < i; j++)
            if (ok[j]
                && is_word(s + j, i - j, dict, d)) {
                ok[i] = 1;
                break;
            }
    }
    return ok[n];
}
```

<details><summary>Full program</summary>

```c title="word_cut.c"
#include <stdio.h>
#include <string.h>

#define MAXN 64

/* 1 if the len letters at p are a word */
static int is_word(const char *p, int len,
                   const char *dict[], int d)
{
    int k;

    for (k = 0; k < d; k++)
        if ((int)strlen(dict[k]) == len
            && strncmp(p, dict[k], (size_t)len) == 0)
            return 1;
    return 0;
}

/* 1 if s can be cut into dictionary words */
int word_cut(const char *s, const char *dict[],
             int d)
{
    int n = (int)strlen(s), ok[MAXN + 1], i, j;

    /* the empty start can always be cut */
    ok[0] = 1;
    for (i = 1; i <= n; i++) {
        ok[i] = 0;
        /* the last word is s[j..i-1] */
        for (j = 0; j < i; j++)
            if (ok[j]
                && is_word(s + j, i - j, dict, d)) {
                ok[i] = 1;
                break;
            }
    }
    return ok[n];
}

int main(void)
{
    const char *dict[] = {"rocks", "rock", "solid", "old"};
    const char *dict2[] = {"a", "aa", "aaa"};

    printf("rocksolid: %d\n", word_cut("rocksolid", dict, 4));
    printf("rocksold: %d\n", word_cut("rocksold", dict, 4));
    printf("rockss: %d\n", word_cut("rockss", dict, 4));
    printf("aaaaaaab: %d\n", word_cut("aaaaaaab", dict2, 3));
    return 0;
}
```

</details>

```text id="lc139-out" output-of="word_cut.c"
rocksolid: 1
rocksold: 1
rockss: 0
aaaaaaab: 0
```

<SeeLink src="verify/see/word_cut.c" output="lc139-out" label="Step through this in See" />

### Trace on our example {#lc139-trace}

Each line of the trace names an end position i, a start j, the cell `ok[j]` and, when `ok[j]` is 1, the piece with its verdict.

- The positions 1, 2 and 3 have only the start 0 to try. The pieces `r`, `ro` and `roc` are not words, so `ok[1]`, `ok[2]` and `ok[3]` are 0. In later lines these starts are skipped.
- At position 4 the piece `rock` is a word, so `ok[4]` is 1 and the loop stops. At position 5 the piece `rocks` is a word and `ok[5]` is 1.
- At positions 6, 7 and 8 the starts 0, 4 and 5 are tried, because only the cells 0, 4 and 5 hold a 1. The pieces are `rockso`, `so` and `o` at position 6, then `rocksol`, `sol` and `ol`, and then `rocksoli`, `soli` and `oli`. None is a word, so the cells for 6, 7 and 8 stay 0. The start 5, which came from the word `rocks`, never reaches the end.
- At position 9 the start 0 gives `rocksolid`, which is not a word, and the start 4 gives `solid`, which is. The cell `ok[9]` is 1.

The final table reads 1 0 0 0 1 1 0 0 0 1 and the answer is 1. Of the 45 pairs of a start and an end, only 16 reached the dictionary test, because the other starts had a 0 in their cell.

<details><summary>Trace of the run</summary>

```text id="lc139-trace" output-of="word_cut_trace.c"
ok[0]=1
i=1 j=0: ok[0]=1, piece "r" is not a word
  ok[1]=0
i=2 j=0: ok[0]=1, piece "ro" is not a word
i=2 j=1: ok[1]=0, skip
  ok[2]=0
i=3 j=0: ok[0]=1, piece "roc" is not a word
i=3 j=1: ok[1]=0, skip
i=3 j=2: ok[2]=0, skip
  ok[3]=0
i=4 j=0: ok[0]=1, piece "rock" is a word
  ok[4]=1
i=5 j=0: ok[0]=1, piece "rocks" is a word
  ok[5]=1
i=6 j=0: ok[0]=1, piece "rockso" is not a word
i=6 j=1: ok[1]=0, skip
i=6 j=2: ok[2]=0, skip
i=6 j=3: ok[3]=0, skip
i=6 j=4: ok[4]=1, piece "so" is not a word
i=6 j=5: ok[5]=1, piece "o" is not a word
  ok[6]=0
i=7 j=0: ok[0]=1, piece "rocksol" is not a word
i=7 j=1: ok[1]=0, skip
i=7 j=2: ok[2]=0, skip
i=7 j=3: ok[3]=0, skip
i=7 j=4: ok[4]=1, piece "sol" is not a word
i=7 j=5: ok[5]=1, piece "ol" is not a word
i=7 j=6: ok[6]=0, skip
  ok[7]=0
i=8 j=0: ok[0]=1, piece "rocksoli" is not a word
i=8 j=1: ok[1]=0, skip
i=8 j=2: ok[2]=0, skip
i=8 j=3: ok[3]=0, skip
i=8 j=4: ok[4]=1, piece "soli" is not a word
i=8 j=5: ok[5]=1, piece "oli" is not a word
i=8 j=6: ok[6]=0, skip
i=8 j=7: ok[7]=0, skip
  ok[8]=0
i=9 j=0: ok[0]=1, piece "rocksolid" is not a word
i=9 j=1: ok[1]=0, skip
i=9 j=2: ok[2]=0, skip
i=9 j=3: ok[3]=0, skip
i=9 j=4: ok[4]=1, piece "solid" is a word
  ok[9]=1
answer: 1
```

</details>

### Cost and edge cases {#lc139-cost}

The two loops visit every pair j below i with i up to n, which is n(n + 1)/2 pairs, and 45 for the 9 letters here. Each pair costs one dictionary test, and a test compares up to d words of up to L letters each. The time is therefore proportional to n squared times d times L, and the space is the n + 1 cells of the table. For the string of 29 letters the table visits 435 pairs, where the recursion made 34850335 calls.

Two speed-ups are common. Starting j no earlier than i minus the length of the longest word skips pieces that are too long to be words. Storing the words in a hash set, or in a trie, makes a dictionary test cost about the length of the piece instead of the length of the whole word list.

Edge cases.

- The empty string can be cut into zero pieces, so the program answers 1.
- A string with a letter that begins no word, such as `rockss` with our words, gives 0.
- A string that is a single word, or the same word repeated, gives 1.
- Words that are prefixes of other words, such as `rock` and `rocks`, are the reason greedy rules fail.
- The program holds strings of up to 64 letters. For longer strings allocate n + 1 cells.

> [!NOTE] Interview corner
> **What to say aloud.** "A greedy cut can strand the rest of the string, so I keep every good cut position. `ok[i]` says the first i letters can be cut, `ok[0] = 1`, and `ok[i]` is 1 when some `ok[j]` is 1 and `s[j..i-1]` is a word. The answer is `ok[n]`. There are about n squared pairs, and each needs a dictionary test."
>
> **Usual follow-ups.**
> - Return one cut: store the j that worked in each cell and walk back from n.
> - Count the cuts or find the cut with the fewest words: add or take a minimum instead of the or, the same change as from the fewest coins to the number of ways in the first problem.
> - Make the dictionary test fast: a hash set of the words, a trie, or a limit on the length of the piece.
>
> **Classic mistakes.** Leaving out `ok[0] = 1`, so every cell stays 0. Comparing the piece with `strcmp`. Making the table n cells instead of n + 1, which writes past its end. Taking the longest word first and calling it a proof.

<Quiz id="q3" />

<Quiz id="q4" />

## Counting and deciding over one table {#tables}

Both problems fill a table from small cases to large ones and answer from its last cell. In the coin problem a cell counts, the coins form the outer loop, and the amounts go upward. The loop order is the whole difference between counting sets and counting sequences, and the sequences of 1, 3 and 4 that sum to 6 number 9 against 4 sets. In the string problem a cell is a yes or a no, it may use any earlier cell, and keeping the whole table is what makes the greedy trap harmless.

A good exercise is to change the string program so that `ok[i]` stores the start j that made it true, and then print one cut of `rocksolid` by walking back from the end. The next chapter in this series keeps the table of this chapter and applies it to problems where each number may be used only once.

<Quiz id="q5" />
