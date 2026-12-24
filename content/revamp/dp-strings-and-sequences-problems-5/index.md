---
title: "DP Strings and Sequences, Round 2, 5: Counting Subsequence Occurrences"
slug: "dp-strings-and-sequences-problems-5"
date: "2026-12-24"
updated: "2026-12-24"
description: "Counts the ways to choose letters of one word, in order, so that they spell a second word, using a table over prefixes of both words."
tags: [data-structures, algorithms, interview-problems, dp-strings-and-sequences, c]
series: "Data Structures and Algorithms"
series_order: 337
teaches: [lc115-distinct-subsequences]
mentions: [longest-common-subsequence]
prerequisites: [dynamic-programming-patterns, dp-strings-and-sequences-problems-4]
merged_from: []
---

The tables of the earlier chapters in this pattern share one shape. Each string gets an index, and a cell holds the answer for a prefix of the first string and a prefix of the second. The [longest common subsequence](/dynamic-programming-patterns#lcs) and the [edit distance](/dynamic-programming-patterns#edit-distance) were filled this way, and the previous chapter, [nesting envelopes](/dp-strings-and-sequences-problems-4), reduced a two-dimensional question to a longest rising subsequence. This chapter has one problem, and its table has the same shape as the longest common subsequence table. The difference is in the question. The longest common subsequence asks for the best of several choices, so the cells take a maximum. Here the question is how many ways there are, so the cells add.


## Counting ways to spell a word {#lc115}

Practise it on LeetCode: 115. Distinct Subsequences.

Two lowercase words are given, a long word `s` and a short word `t`. We may cross out any letters of `s`, possibly none, and read the letters that remain from left to right. In how many ways can we choose the letters to keep so that they spell exactly `t`?

Two ways are different when the sets of kept positions differ, even if the kept letters are the same. Our example is `s = "banana"` with six letters and `t = "ana"` with three letters. The letter a sits at positions 1, 3 and 5 of `s` (counting from 0) and the letter n at positions 2 and 4. We need an a, then an n further right, then an a further right still. That gives four ways, listed by the positions kept.

- Positions 1, 2 and 3.
- Positions 1, 2 and 5.
- Positions 1, 4 and 5.
- Positions 3, 4 and 5.

The answer for this input is therefore 4. If `t` is longer than `s`, the answer is 0. If `t` is the empty word, the answer is 1, because crossing out every letter spells it in exactly one way.


### Brute force {#lc115-brute}

A direct approach looks at every subset of the positions of `s`. Each subset is a choice of which letters to keep. We read the kept letters in order and count the subsets that spell `t`. A word of $n$ letters has $2^n$ subsets, and reading one subset takes up to $n$ steps, so the work is about $2^n \cdot n$. For $n = 20$ there are 1048576 subsets already. A word of 1000 letters has $2^{1000}$ subsets, a number with 302 digits, so no computer can enumerate them. The brute force is still useful as a reference on tiny inputs, and it prints 4 on our example.


<details><summary>Brute force program</summary>

```c title="count_sub_brute.c"
#include <stdio.h>
#include <string.h>

/* Brute force: try every subset of the positions
   of s (2 to the power n of them, n <= 20), read the
   chosen letters in order and count the subsets that
   spell exactly t. k = how many letters of t are
   matched so far; k = -1 marks a wrong letter. */
unsigned long count_sub_brute(const char *s,
                              const char *t)
{
    int n = (int)strlen(s), m = (int)strlen(t), i, k;
    unsigned long mask, count = 0;
    for (mask = 0; mask < (1UL << n); mask++) {
        k = 0;
        for (i = 0; i < n && k >= 0; i++)
            if (mask >> i & 1UL) {
                if (k < m && s[i] == t[k])
                    k++;
                else
                    k = -1;
            }
        if (k == m)
            count++;
    }
    return count;
}

int main(void)
{
    printf("%lu\n",
           count_sub_brute("banana", "ana"));
    return 0;
}
```

```text output-of="count_sub_brute.c"
4
```

</details>

### The key observation {#lc115-idea}

The state is a pair of prefix lengths. Let `ways[i][j]` be the number of ways to choose letters from the first $i$ letters of `s` so that they spell the first $j$ letters of `t`. The answer we want is `ways[n][m]`, where $n$ and $m$ are the lengths of the two words.

To fill a cell, look at the last letter of the prefix of `s`, which is `s[i - 1]`. Every way either leaves that letter out or keeps it, and these are the only two possibilities.

- If the letter is left out, the chosen letters all come from the first $i - 1$ letters of `s` and still spell the first $j$ letters of `t`. That is `ways[i - 1][j]`.
- If the letter is kept, it must be the last letter of the spelled prefix, so it can only happen when `s[i - 1]` equals `t[j - 1]`. The remaining letters then spell the first $j - 1$ letters of `t` from the first $i - 1$ letters of `s`. That is `ways[i - 1][j - 1]`.

A way that keeps the letter and a way that leaves it out are different ways, and every way is one of the two kinds. So the counts are added, and no way is counted twice or missed. When the letters differ, only the first case exists.

Two kinds of cells need a starting value. With $j = 0$ the target is the empty word, which can be spelled in exactly one way (keep nothing), so `ways[i][0]` is 1 for every $i$. With $i = 0$ and $j > 0$ there are no letters left to use, so `ways[0][j]` is 0.

<Quiz id="q1" />


### The solution in C {#lc115-code}

The function below fills the table row by row. The first loop sets row zero, the loop over `i` sets column zero of each row, and the inner loop applies the two cases. The array has room for words of up to 64 letters.


```c id="lc115-core"
#define MAXN 64
#define MAXM 64

/* Number of ways to pick letters of s, keeping
   their order, so that they spell t. ways[i][j] =
   the ways for the first i letters of s and the
   first j letters of t. */
unsigned long count_sub(const char *s,
                        const char *t)
{
    unsigned long ways[MAXN + 1][MAXM + 1];
    int n = (int)strlen(s), m = (int)strlen(t), i, j;
    for (j = 0; j <= m; j++)
        ways[0][j] = (j == 0);
    for (i = 1; i <= n; i++) {
        ways[i][0] = 1;
        for (j = 1; j <= m; j++) {
            ways[i][j] = ways[i - 1][j];
            if (s[i - 1] == t[j - 1])
                ways[i][j] += ways[i - 1][j - 1];
        }
    }
    return ways[n][m];
}
```

<details><summary>Full program</summary>

```c title="count_sub.c"
#include <stdio.h>
#include <string.h>

#define MAXN 64
#define MAXM 64

/* Number of ways to pick letters of s, keeping
   their order, so that they spell t. ways[i][j] =
   the ways for the first i letters of s and the
   first j letters of t. */
unsigned long count_sub(const char *s,
                        const char *t)
{
    unsigned long ways[MAXN + 1][MAXM + 1];
    int n = (int)strlen(s), m = (int)strlen(t), i, j;
    for (j = 0; j <= m; j++)
        ways[0][j] = (j == 0);
    for (i = 1; i <= n; i++) {
        ways[i][0] = 1;
        for (j = 1; j <= m; j++) {
            ways[i][j] = ways[i - 1][j];
            if (s[i - 1] == t[j - 1])
                ways[i][j] += ways[i - 1][j - 1];
        }
    }
    return ways[n][m];
}

int main(void)
{
    printf("%lu\n", count_sub("banana", "ana"));
    return 0;
}
```

</details>

```text id="lc115-out" output-of="count_sub.c"
4
```

<SeeLink src="verify/see/count_sub.c" output="lc115-out" label="Step through this in See" />

### Trace on our example {#lc115-trace}

The table for `banana` and `ana` has seven rows, one for each prefix of `banana` from the empty prefix to the whole word, and four columns, for the prefixes of `ana` from the empty word to `ana`. The trace below prints every cell with the two numbers it adds. Row zero is 1 0 0 0, because only the empty word can be spelled with no letters.

Row one belongs to the letter b. It differs from a, n and a, so each cell copies the cell above and the row stays 1 0 0 0. Row two belongs to the first a. In column one the letters match, so the cell is the cell above (0) plus the diagonal cell (1), which is 1: one way to spell a from the prefix ba. In column three the letters match as well, but the diagonal cell is 0, because ba cannot spell an, so the cell stays 0.

Row three belongs to n. It matches column two, where the cell above is 0 and the diagonal cell is 1, so the cell is 1: the prefix ban spells an by keeping positions 1 and 2. Row four belongs to the second a, and here the first interesting numbers appear. Column one becomes 2 (the a at position 1 or the a at position 3). Column three becomes 1, because the diagonal cell is 1 and the cell above is 0: the prefix bana spells ana in one way.

Row five (the second n) gives column two the value 1 + 2 = 3. These are the three ways to spell an inside banan, namely positions 1 and 2, 1 and 4, and 3 and 4. Row six belongs to the last a. In column three the cell above is 1 and the diagonal cell is 3, so the final cell is 1 + 3 = 4. The 1 counts the ways that do not use the last letter (positions 1, 2 and 3). The 3 counts the ways that end with the last a, each of which is an an-way from banan followed by position 5.

<Quiz id="q2" />


<details><summary>Trace of the run</summary>

```text id="lc115-trace" output-of="count_sub_trace.c"
s = banana (n = 6), t = ana (m = 3)
row 0 (empty prefix of s): 1 0 0 0
row 1, s[0] = b, ways[1][0] = 1
  j = 1, t[0] = a: different, ways[1][1] = up 0
  j = 2, t[1] = n: different, ways[1][2] = up 0
  j = 3, t[2] = a: different, ways[1][3] = up 0
  row 1: 1 0 0 0
row 2, s[1] = a, ways[2][0] = 1
  j = 1, t[0] = a: same, ways[2][1] = up 0 + diagonal 1 = 1
  j = 2, t[1] = n: different, ways[2][2] = up 0
  j = 3, t[2] = a: same, ways[2][3] = up 0 + diagonal 0 = 0
  row 2: 1 1 0 0
row 3, s[2] = n, ways[3][0] = 1
  j = 1, t[0] = a: different, ways[3][1] = up 1
  j = 2, t[1] = n: same, ways[3][2] = up 0 + diagonal 1 = 1
  j = 3, t[2] = a: different, ways[3][3] = up 0
  row 3: 1 1 1 0
row 4, s[3] = a, ways[4][0] = 1
  j = 1, t[0] = a: same, ways[4][1] = up 1 + diagonal 1 = 2
  j = 2, t[1] = n: different, ways[4][2] = up 1
  j = 3, t[2] = a: same, ways[4][3] = up 0 + diagonal 1 = 1
  row 4: 1 2 1 1
row 5, s[4] = n, ways[5][0] = 1
  j = 1, t[0] = a: different, ways[5][1] = up 2
  j = 2, t[1] = n: same, ways[5][2] = up 1 + diagonal 2 = 3
  j = 3, t[2] = a: different, ways[5][3] = up 1
  row 5: 1 2 3 1
row 6, s[5] = a, ways[6][0] = 1
  j = 1, t[0] = a: same, ways[6][1] = up 2 + diagonal 1 = 3
  j = 2, t[1] = n: different, ways[6][2] = up 3
  j = 3, t[2] = a: same, ways[6][3] = up 1 + diagonal 3 = 4
  row 6: 1 3 3 4
answer 4
```

</details>

### Cost and edge cases {#lc115-cost}

**Time.** The table has $(n + 1)(m + 1)$ cells. Each one is filled with a copy and at most one addition, which is constant work, so the running time is $\Theta(nm)$. For our example that is 28 cells. For two words of 1000 letters it is about 1000000 cells, compared with $2^{1000}$ subsets for the brute force.

**Space.** The table also holds $\Theta(nm)$ numbers. A cell reads only the row above, so the table can be shrunk to one row of $m + 1$ numbers. When the row is updated in place, the loop over `j` must run from right to left. The cell `ways[j - 1]` has to hold the old row while `ways[j]` is computed, and a left-to-right loop would have overwritten it already. A left-to-right loop on `banana` and `aa` gives 6 where the correct answer is 3.

**Edge cases.**

- Both words empty give 1, and an empty `t` gives 1 for any `s`, which the column of ones provides.
- An empty `s` with a non-empty `t` gives 0, which row zero provides.
- A `t` longer than `s` gives 0, since the last column of the table never receives a contribution.
- Equal letters make the answer a binomial coefficient. The word `aaaa` and the target `aa` give 6, the number of ways to choose two of four positions. For 20 letters a and a target of 10 letters a the answer is 184756.
- The count can be large. For 64 letters a and a target of 32 letters a the answer is 1832624140942590534, which still fits in an unsigned 64-bit integer and is the largest case that our array sizes allow. For much longer words the true count outgrows 64 bits, so in an interview ask what range the answer has, or whether it should be reported modulo some number.

<Quiz id="q3" />


> [!NOTE] Interview corner
> **Say aloud.** Choosing a subset of positions is exponential, so I need a table. The state is `ways[i][j]`, the number of ways for the first $i$ letters of `s` and the first $j$ letters of `t`. For the last letter of the prefix of `s` there are two cases. I can skip it, which gives `ways[i - 1][j]`. I can use it when it equals the last letter of the prefix of `t`, which adds `ways[i - 1][j - 1]`. The cases are disjoint, so I add. An empty target has one way and an empty source with a non-empty target has none. The time is $O(nm)$ and one row of $m + 1$ numbers is enough.
>
> **Follow-ups.** Reduce the space to one row and explain why `j` runs from right to left. Ask about overflow and the modulus. Explain the difference from the longest common subsequence: that problem takes a maximum, and here the whole of `t` must appear in `s`, so cells are added. If only adjacent letters counted, the problem would become a substring search. Repeated letters in `t` need no change to the code.
>
> **Classic mistakes.** Forgetting to set `ways[i][0]` to 1, which makes every cell 0. Writing `=` where the diagonal term needs `+=`, which drops the skip case. Taking only the diagonal when the letters match and ignoring the cell above. Looping left to right in the one-row version. Swapping the two indexes of the array. Storing the counts in an `int`.


## Choosing between two cases {#cases}

The solution is a table over prefixes of two words, the same table as for the longest common subsequence. The cell for a pair of prefixes looks at the last letter of the first prefix. The letter is either left out, which keeps the second prefix as it is, or used, which is possible only when it matches and shortens both prefixes. Counting questions add the two cases and optimisation questions take the better one. Setting the first row and column correctly decides whether every cell comes out right, and the whole computation costs one step per cell.

A good exercise is to print the four ways for `banana` and `ana` by walking back through the table, starting at the last cell and asking at each step whether the used case contributed.

<Quiz id="q4" />

<Quiz id="q5" />
