---
title: "DP Strings and Sequences, Round 2, 10: Ways to Build a Target from Columns"
slug: "dp-strings-and-sequences-problems-10"
date: "2026-12-24"
updated: "2026-12-24"
description: "Counting the ways to spell a target word by taking one letter at a time from columns of equal-length words, moving left to right. A one-row table updated column by column gives the answer modulo 1000000007."
tags: [data-structures, algorithms, interview-problems, dp-strings-and-sequences, c]
series: "Data Structures and Algorithms"
series_order: 342
teaches: [lc1639-number-of-ways-to-form-a-target-string-given-a-dictionary]
mentions: [zero-one-knapsack, unbounded-knapsack, longest-common-subsequence, edit-distance]
prerequisites: [dynamic-programming-patterns, dp-strings-and-sequences-problems-9]
merged_from: []
---

Dynamic programming on strings and sequences keeps a table indexed by positions: a position in one string, in two strings, or in a string and a list of choices. The chapters on [the longest common subsequence](/dynamic-programming-patterns#lcs) and on [edit distance](/dynamic-programming-patterns#edit-distance) fill such a table cell by cell, and [the previous chapter](/dp-strings-and-sequences-problems-9) counted subsequences by remembering how many letters of each kind lie on the left and on the right. This chapter counts too. The question is how many different ways a target word can be spelled by taking letters out of the columns of a stack of words, and the answer is so large that it is reported modulo 1000000007.

This chapter has one problem. It needs a one-dimensional table that is updated once per column, and a modular product that does not overflow an `int`.

## Ways to build a target from columns {#lc1639}

Practise it on LeetCode: 1639. Number of Ways to Form a Target String Given a Dictionary.

Several words of the same length are written one under the other, so that they form columns, numbered from 0 on the left. A target word has to be spelled letter by letter. Each letter is taken from some word in some column, and the word must have exactly that letter in that column. After a letter has been taken from column $c$, the next letter has to come from a column strictly to the right of $c$. A column may be skipped, and two words that show the same letter in a column count as two different choices. Two ways are different when at least one letter comes from a different column or from a different word. The task is to count the ways, modulo 1000000007, because the true count can be astronomically large. Both the number of words and their length can be as large as 1000.

Our example uses the three words cab, abc and acb, and the target ab. Written one under the other, the columns read

```text
column 0:  c a a
column 1:  a b c
column 2:  b c b
```

Counting by hand is possible here. The letter a can come from column 0, where two words have it, or from column 1, where one word has it. If a comes from column 0, the letter b may come from column 1, which has one b, or from column 2, which has two, so there are 3 choices for b and the pair gives 2 times 3, which is 6 ways. If a comes from column 1, the letter b must come from column 2, which has two b letters, and that gives 1 times 2, which is 2 ways. The total is 6 plus 2, which is 8 ways.

### Brute force {#lc1639-brute}

The direct method is a recursion. For letter $i$ of the target it tries every column from the first one that is still allowed, and in each column every word. Whenever the word has the right letter there, it recurses on letter $i+1$ with the allowed columns starting one to the right. Reaching the end of the target counts as one complete way. On our example this makes 24 looks at a pair of a column and a word and finds the 8 ways that were listed by hand. The program prints the eight ways in the box below.

The cost is the trouble. The recursion visits every partial way, and the final answer is the number of complete ways, so the running time is at least as large as the answer. Take 3 words made only of the letter a, each with 20 letters, and the target aaaaaaaaaa of 10 letters. There are 184756 ways to choose 10 columns out of 20, and each chosen column offers 3 words, which gives $3^{10} = 59049$ choices of words, so the number of ways is 184756 times 59049, more than 10 billion. At the real limits the count has hundreds of digits, which no program can reach by counting one way at a time. The recursion also repeats itself: the same pair of a letter number and a first allowed column is reached again and again through different earlier choices. Removing that repetition is the job of the table.

<details><summary>Brute force program</summary>

```c title="target_ways_brute.c"
#include <stdio.h>
#include <string.h>

/* Brute force: try every explicit choice. For letter i of
   the target try every column c after the one used before,
   and every word that has the letter there; count the
   complete choice sequences (no modulus: small inputs). */
static int tries;           /* (column, word) looks */

static int build(const char *words[], int k, int m,
                 const char *target, int i, int from)
{
    int c, w, total = 0;
    if (target[i] == '\0')
        return 1;           /* every letter placed */
    for (c = from; c < m; c++)
        for (w = 0; w < k; w++) {
            tries++;
            if (words[w][c] == target[i])
                total += build(words, k, m, target,
                               i + 1, c + 1);
        }
    return total;
}

int target_ways_brute(const char *words[], int k,
                      const char *target)
{
    tries = 0;
    return build(words, k, (int)strlen(words[0]),
                 target, 0, 0);
}

/* the same walk, printing every complete way (for main) */
static void list_ways(const char *words[], int k, int m,
                      const char *target, int i, int from,
                      char line[])
{
    int c, w, len;
    if (target[i] == '\0') {
        printf("  %s\n", line);
        return;
    }
    for (c = from; c < m; c++)
        for (w = 0; w < k; w++)
            if (words[w][c] == target[i]) {
                len = (int)strlen(line);
                sprintf(line + len, "%s%c from column %d of %s",
                        len ? ", " : "", target[i], c, words[w]);
                list_ways(words, k, m, target, i + 1, c + 1,
                          line);
                line[len] = '\0';
            }
}

int main(void)
{
    const char *words[] = {"cab", "abc", "acb"};
    char line[200] = "";
    int ways = target_ways_brute(words, 3, "ab");
    printf("target ab from cab abc acb: %d ways, %d looks\n",
           ways, tries);
    list_ways(words, 3, 3, "ab", 0, 0, line);
    return 0;
}
```

```text output-of="target_ways_brute.c"
target ab from cab abc acb: 8 ways, 24 looks
  a from column 0 of abc, b from column 1 of abc
  a from column 0 of abc, b from column 2 of cab
  a from column 0 of abc, b from column 2 of acb
  a from column 0 of acb, b from column 1 of abc
  a from column 0 of acb, b from column 2 of cab
  a from column 0 of acb, b from column 2 of acb
  a from column 1 of cab, b from column 2 of cab
  a from column 1 of cab, b from column 2 of acb
```

</details>

### The key observation {#lc1639-idea}

Which word supplies a letter does not matter for what happens afterwards. Only the number of choices matters. So for each column it is enough to know, for each letter, how many words have that letter in that column. In column 0 of our example the letter a has count 2 and the letter c has count 1.

Now go through the columns from left to right and keep one table, where `ways[i]` is the number of ways to spell the first $i$ letters of the target using only the columns seen so far. The empty target is spelled in exactly 1 way, by taking nothing, so `ways[0]` is 1 and all other entries start at 0.

When a new column arrives, `ways[i]` can grow in one way. Letter $i$ of the target, which is `target[i - 1]` in C, is taken from this column. Then the first $i-1$ letters were spelled from earlier columns, which is the old value of `ways[i - 1]`, and the new letter can be chosen in as many ways as there are words with that letter in this column. The ways that do not use this column are already counted in `ways[i]`. This gives the update

$$\text{ways}[i] \leftarrow \text{ways}[i] + \text{ways}[i-1] \cdot \text{cnt}[\text{target}[i-1]]$$

where `cnt` holds the letter counts of the current column. The update needs the old value of `ways[i - 1]`, the one from before this column. If `i` runs upward, `ways[i - 1]` has already been changed by the same column, and the same column could then supply two letters in a row, which the rules forbid. Running `i` from $n$ down to 1 keeps `ways[i - 1]` untouched when it is read. This is the same trick as the one-row table of the [knapsack](/dynamic-programming-patterns#knapsack-one-row), where a scan from the right avoids using an item twice.

The numbers get large, so every addition and product is taken modulo $M = 1000000007$. The product of a table entry below $M$ and a count up to 1000 can reach about $10^{12}$, which does not fit in an `int`. The solution therefore uses a helper `mulmod`, which doubles one factor and halves the other and only ever adds, as in [products without a wider type](/math-and-number-theory#mulmod-doubling). Every value then stays below $2M$, which is 2000000014, and that is below 2147483647, the largest `int`.

<Quiz id="q1" />

### The solution in C {#lc1639-code}

The function first sets up the table, with `ways[0] = 1` and all other entries 0. The helpers `addmod` and `mulmod` are in the full program below the listing.

```c id="lc1639-core"
/* k words of the same length, and a target. The target is
   built letter by letter: letter i comes from a column to
   the RIGHT of the column that gave letter i - 1, out of
   any word that has this letter in that column. How many
   ways, modulo M? ways[i] = ways to build the first i
   letters of the target from the columns seen so far. */
int target_ways(const char *words[], int k,
                const char *target)
{
    int m = (int)strlen(words[0]);
    int n = (int)strlen(target);
    int ways[MAXT + 1], cnt[26];
    int i, j, w, c;
    for (i = 0; i <= n; i++)
        ways[i] = 0;
    ways[0] = 1;                 /* the empty target */
```

The main loop then visits the columns. For each column it counts the letters of the words, and then updates the table from the back to the front.

```c id="lc1639-core2"
    for (j = 0; j < m; j++) {    /* column by column */
        for (c = 0; c < 26; c++)
            cnt[c] = 0;
        for (w = 0; w < k; w++)
            cnt[words[w][j] - 'a']++;
        for (i = n; i >= 1; i--) {   /* back to front */
            c = cnt[target[i - 1] - 'a'];
            c = mulmod(ways[i - 1], c);
            ways[i] = addmod(ways[i], c);
        }
    }
    return ways[n];
}
```

<details><summary>Full program</summary>

```c title="target_ways.c"
#include <stdio.h>
#include <string.h>

#define MAXT 1000          /* letters in the target */
#define M 1000000007

/* a + b modulo M, both already below M (from the number
   theory episode: 2 * M still fits in an int) */
static int addmod(int a, int b)
{
    int s = a + b;
    return s >= M ? s - M : s;
}

/* a * b modulo M with no value above 2 * M: double a,
   halve b */
static int mulmod(int a, int b)
{
    int r = 0;
    while (b > 0) {
        if (b % 2 == 1)
            r = addmod(r, a);
        a = addmod(a, a);
        b = b / 2;
    }
    return r;
}

/* k words of the same length, and a target. The target is
   built letter by letter: letter i comes from a column to
   the RIGHT of the column that gave letter i - 1, out of
   any word that has this letter in that column. How many
   ways, modulo M? ways[i] = ways to build the first i
   letters of the target from the columns seen so far. */
int target_ways(const char *words[], int k,
                const char *target)
{
    int m = (int)strlen(words[0]);
    int n = (int)strlen(target);
    int ways[MAXT + 1], cnt[26];
    int i, j, w, c;
    for (i = 0; i <= n; i++)
        ways[i] = 0;
    ways[0] = 1;                 /* the empty target */
    for (j = 0; j < m; j++) {    /* column by column */
        for (c = 0; c < 26; c++)
            cnt[c] = 0;
        for (w = 0; w < k; w++)
            cnt[words[w][j] - 'a']++;
        for (i = n; i >= 1; i--) {   /* back to front */
            c = cnt[target[i - 1] - 'a'];
            c = mulmod(ways[i - 1], c);
            ways[i] = addmod(ways[i], c);
        }
    }
    return ways[n];
}

int main(void)
{
    const char *words[] = {"cab", "abc", "acb"};
    printf("target ab from cab abc acb: %d ways\n",
           target_ways(words, 3, "ab"));
    return 0;
}
```

</details>

```text id="lc1639-out" output-of="target_ways.c"
target ab from cab abc acb: 8 ways
```

<SeeLink src="verify/see/target_ways.c" output="lc1639-out" label="Step through this in See" />

### Trace on our example {#lc1639-trace}

The trace prints the table after every column. At the start `ways` is 1, 0, 0, which means that the empty target can be spelled in one way and nothing else yet.

Column 0 holds the letters c, a and a, so the letter a has count 2 and the letter b has count 0. The loop begins at $i = 2$, the letter b. The update adds `ways[1]` times 0, and `ways[1]` is still 0, so `ways[2]` stays 0. Then $i = 1$, the letter a, adds `ways[0]` times 2, which is 1 times 2, so `ways[1]` becomes 2. The table is 1, 2, 0: there are 2 ways to take an a from column 0.

Column 1 holds a, b and c, so both counts are 1. At $i = 2$ the old `ways[1]` is 2, and 2 times 1 is added to `ways[2]`, which becomes 2. These are the two ways that take a from column 0 and b from column 1. At $i = 1$ the value `ways[1]` grows from 2 to 3, because column 1 gives one more way to take an a. The table is 1, 3, 2.

Column 2 holds b, c and b, so a has count 0 and b has count 2. At $i = 2$ the old `ways[1]` is 3, and 3 times 2 is 6 is added to the 2 that were there, which gives 8. At $i = 1$ the count of a is 0, so `ways[1]` stays 3. The final table is 1, 3, 8, and the answer `ways[2]` is 8, the same as the hand count. The 6 ways added in the last column come from the 3 ways of placing an a earlier, two in column 0 and one in column 1, each combined with the 2 words that have a b in column 2.

<details><summary>Trace of the run</summary>

```text id="lc1639-trace" output-of="target_ways_trace.c"
target "ab" (n = 2), 3 words of 3 letters: cab abc acb
start: ways = [1 0 0]  (ways[i] = ways to build the first i letters from the columns seen so far)
column 0: letters c a a -> count of a = 2, count of b = 0
  i = 2 (letter b): ways[2] = 0 + ways[1] * 0 = 0 + 0 * 0 = 0
  i = 1 (letter a): ways[1] = 0 + ways[0] * 2 = 0 + 1 * 2 = 2
  after column 0: ways = [1 2 0]
column 1: letters a b c -> count of a = 1, count of b = 1
  i = 2 (letter b): ways[2] = 0 + ways[1] * 1 = 0 + 2 * 1 = 2
  i = 1 (letter a): ways[1] = 2 + ways[0] * 1 = 2 + 1 * 1 = 3
  after column 1: ways = [1 3 2]
column 2: letters b c b -> count of a = 0, count of b = 2
  i = 2 (letter b): ways[2] = 2 + ways[1] * 2 = 2 + 3 * 2 = 8
  i = 1 (letter a): ways[1] = 3 + ways[0] * 0 = 3 + 1 * 0 = 3
  after column 2: ways = [1 3 8]
answer ways[2] = 8
```

</details>

<Quiz id="q2" />

### Cost and edge cases {#lc1639-cost}

Each column costs one pass over the $k$ words to fill the counters, and clearing 26 counters. Then the update runs for $n$ letters, and each step is one `mulmod` and one `addmod`. The `mulmod` halves its second argument, a count of at most $k$, which has at most 10 binary digits when $k \le 1000$, so it makes at most 10 additions. The time is $O(m(k + n))$ in the number of steps, with a factor of at most 10 for the `mulmod`. For $k = m = n = 1000$ this is 1000 times (1000 + 1000), which is 2000000 steps, or about 20000000 additions with the factor. The brute force takes time proportional to the number of ways, which is exponential. The space is the table of $n + 1$ entries plus 26 counters, so $O(n)$.

The edge cases all agree with the brute force:

- Words ab and target ba: the answer is 0, because b lies to the left of a and the order is fixed.
- Words abc and target abcd: the answer is 0, since the target is longer than the words, and no way can take 4 letters from 3 columns.
- Words zzz and target a: the answer is 0, because the letter does not occur.
- Words aaa and target a: the answer is 3, one for each column.
- Words ab, ab, ab and target ab: the answer is 9, which is 3 times 3, since each of the two columns offers 3 words.
- Words ab and target ab: the answer is 1.
- An empty target is spelled in 1 way. The limits promise a target of at least one letter, but the table gives 1, which fits the meaning of `ways[0]`.
- When every letter is the same, the answer is huge, and the modulus matters. With 1000 words of 10 letters a and a target aaa, the true count is $\binom{10}{3} \cdot 1000^3$ and the program prints 999999167 after the reduction. Equal words are never a problem, since duplicates only raise the counts.

<Quiz id="q3" />

> [!NOTE] Interview corner
> **What to say aloud.** "Only the number of words with each letter in each column matters, so I count the letters of a column. I keep `ways[i]`, the number of ways to spell the first `i` letters from the columns seen so far, with `ways[0]` equal to 1. For each column I update `i` from the end of the target down to 1, adding `ways[i - 1]` times the count of `target[i - 1]`, so that a column serves at most one letter. Every operation is modulo 1000000007. The time is $O(m(k + n))$ and the space is $O(n)$."
>
> **Usual follow-ups.** Allow two letters from the same column: the update then runs from the front, or a second transition inside the column is added. Allow words of different lengths: count a word in a column only if it is long enough. Build the two-dimensional table of the first $i$ letters from the first $j$ columns, which uses $O(mn)$ space, and then roll it into one row. Count distinct spelled strings instead of ways: the choices overlap, so this is a different problem. Handle a very large number of words: the counting pass costs $O(k)$ per column and the memory stays at 26 counters.
>
> **Classic mistakes.** Running `i` upward, which lets one column supply two letters and gives a count that is too large. Forgetting the modulus, or taking it only at the end. Multiplying two values below $M$ in an `int`. Forgetting that `ways[0]` is 1, which leaves the whole table at 0. Requiring a column to the right of the previous letter's column, and then using the same column by mistake. Mixing up `target[i]` and `target[i - 1]` when the table has $n + 1$ entries.

## Counting by columns {#lc1639-close}

The chapter turned a count with an astronomical answer into a table of $n + 1$ numbers. Three decisions made that possible. Words were replaced by their letter counts per column, because the identity of the word does not change the future. The table `ways[i]` was defined over the columns seen so far, so that a new column only adds to it. The update was written from the back to the front, so that each column is used by at most one letter.

As a last exercise, count the ways to spell ab from the two words aba and aab by hand, and then follow the table column by column. The three columns are a a, b a and a b.

> [!SOLUTION] Show solution
> 1. The letter a is in column 0 of both words and in column 1 of the second word. The letter b is in column 1 of the first word and in column 2 of the second word.
> 2. A from column 0 has 2 choices. Then b from column 1 has 1 choice and b from column 2 has 1 choice, so the pair gives 2 times 2, which is 4 ways. A from column 1 has 1 choice and then b from column 2 has 1 choice, which is 1 way. The total is 5 ways.
> 3. The table starts as 1, 0, 0. After column 0 it is 1, 2, 0. After column 1 it is 1, 3, 2, and after column 2 it is 1, 4, 5. The last entry is the answer, 5.

<Quiz id="q4" />
