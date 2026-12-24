---
title: "Prefix Sums, Round 2, 5: Rectangle Sums by Two-Dimensional Prefixes and Counting Vowel Strings in Ranges"
slug: "prefix-sums-problems-5"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two prefix-sum problems beyond the plain array: the sum of any rectangle of a grid in constant time after one build, and the number of words in a range that start and end with a vowel."
tags: [data-structures, algorithms, interview-problems, prefix-sums, c]
series: "Data Structures and Algorithms"
series_order: 259
teaches: [lc304-range-sum-query-2d-immutable, lc2559-count-vowel-strings-in-ranges]
mentions: [prefix-sums, range-sum-query, prefix-sums-2d, subarray-sum-problems]
prerequisites: [prefix-sums-and-subarray-problems, prefix-sums-problems-4]
merged_from: []
---

Prefix sums answer many range questions on a fixed array after one pass over it. The earlier chapters used them for [range sums and subarray counting](/prefix-sums-and-subarray-problems#prefix-sums) and for [subarrays whose sum has a given remainder](/prefix-sums-problems-4). Here the same idea leaves the one-dimensional array twice. The first problem asks for the sum of a rectangle inside a grid, which needs the [two-dimensional version](/prefix-sums-and-subarray-problems#prefix-sums-2d) of the table. The second asks how many words in a range have a property, and a count of that kind is a sum of zeros and ones.

Recall the one-dimensional facts: `P[0] = 0`, `P[i + 1] = P[i] + a[i]`, and the sum of `a[l..r]` is `P[r + 1] - P[l]`. One pass builds the table and every later question costs a single subtraction.

## The sum of any rectangle {#lc304}

Practise it on LeetCode: 304. Range Sum Query 2D - Immutable.

A grid `g` with $R$ rows and $C$ columns holds integers that never change. Many questions arrive, and each names a rectangle by its top row `r1`, bottom row `r2`, left column `c1` and right column `c2`, counted from 0 with all four ends included. The answer to a question is the sum of the cells inside the rectangle. After a setup that is done once, each question should cost a constant amount of work.

Our example is a grid with 3 rows and 4 columns.

```text
2 1 4 3
5 0 2 6
1 3 7 2
```

Three questions are asked. Rows 1 to 2 and columns 1 to 2 cover the cells 0, 2, 3 and 7, so the answer is 12. Rows 0 to 1 and columns 2 to 3 cover 4, 3, 2 and 6, so the answer is 15. Rows 2 to 2 and columns 3 to 3 form a single cell, 2.

### Brute force {#lc304-brute}

Each question can add the cells of its rectangle again. A rectangle of $h$ rows and $w$ columns costs $h \cdot w$ additions, and in the worst case that is all $R \cdot C$ cells. With $q$ questions the total is $O(q \cdot R \cdot C)$. For a grid of 200 by 200 cells and 10000 questions the count is $200 \cdot 200 \cdot 10000 = 4 \times 10^{8}$ additions, which is slow enough to matter.

<details><summary>Brute force program</summary>

```c title="rect_sum_brute.c"
#include <stdio.h>

#define MAXC 8

/* Add every cell of the rectangle again: (r2 - r1 + 1)
   times (c2 - c1 + 1) additions for each question. */
long rect_brute(int g[][MAXC], int r1, int c1,
                int r2, int c2)
{
    long sum = 0;
    int i, j;
    for (i = r1; i <= r2; i++)
        for (j = c1; j <= c2; j++)
            sum += g[i][j];
    return sum;
}

int main(void)
{
    int g[3][MAXC] = {{2, 1, 4, 3}, {5, 0, 2, 6}, {1, 3, 7, 2}};
    int q[3][4] = {{1, 1, 2, 2}, {0, 2, 1, 3}, {2, 3, 2, 3}};
    int t;

    for (t = 0; t < 3; t++)
        printf("rows %d..%d, cols %d..%d: %ld\n", q[t][0], q[t][2],
               q[t][1], q[t][3],
               rect_brute(g, q[t][0], q[t][1], q[t][2], q[t][3]));
    return 0;
}
```

```text output-of="rect_sum_brute.c"
rows 1..2, cols 1..2: 12
rows 0..1, cols 2..3: 15
rows 2..2, cols 3..3: 2
```

</details>

### The key observation {#lc304-idea}

Let `S[i][j]` be the sum of the block that holds the first `i` rows and the first `j` columns of the grid, so that the block ends just above row `i` and just left of column `j`. Row 0 and column 0 of `S` stand for empty blocks and hold 0. The table `S` therefore has $R + 1$ rows and $C + 1$ columns.

The table is built cell by cell. The block ending at cell `g[i][j]` consists of the cell itself, the block above it, which is `S[i][j + 1]`, and the block to its left, which is `S[i + 1][j]`. Those two blocks both contain the block `S[i][j]`, so adding them counts that corner twice, and one copy is subtracted:

$$S[i+1][j+1] = g[i][j] + S[i][j+1] + S[i+1][j] - S[i][j].$$

For the cell in row 1 and column 2 of our grid the value is 2 for the cell, plus 7 for the block above, plus 8 for the block to the left, minus 3 for the corner, which gives 14.

A question uses the same inclusion and exclusion with four terms. Start with the big block that ends at the bottom right corner of the rectangle, `S[r2 + 1][c2 + 1]`. Remove the strip above the rectangle, `S[r1][c2 + 1]`, and the strip to its left, `S[r2 + 1][c1]`. The two strips overlap in the block `S[r1][c1]`, which was removed twice, so it is added back once:

$$\text{sum} = S[r_2+1][c_2+1] - S[r_1][c_2+1] - S[r_2+1][c_1] + S[r_1][c_1].$$

For rows 1 to 2 and columns 1 to 2 the four blocks are 25, 7, 8 and 2, and $25 - 7 - 8 + 2 = 12$. In the one-dimensional case a question needed two terms, and in two dimensions it needs four.

The extra row and column of zeros remove the special cases. A rectangle that touches the top edge has `r1 = 0`, and the strip above it is `S[0][...]`, which is 0 by construction. The same holds for the left edge.

<Quiz id="q1" />

### The solution in C {#lc304-code}

The function `rs2_build` fills `S` from the grid, and `rs2_query` answers one question from four entries of `S`. The table uses `long` because a sum of many cells can be larger than an `int`.

The first function clears row 0, then for every grid row clears the first entry and fills the rest with the recurrence. Each cell reads three entries that are already final: the one above, the one to the left and the diagonal one. The second function is the four-term formula written out.

```c id="lc304-core"
#define MAXC 8

/* S[i][j] = sum of every cell above row i and left of
   column j. S has R + 1 rows and C + 1 columns;
   row 0 and column 0 are the empty sums, 0. */
void rs2_build(int g[][MAXC], int R, int C,
               long S[][MAXC + 1])
{
    int i, j;
    for (j = 0; j <= C; j++)
        S[0][j] = 0;
    for (i = 0; i < R; i++) {
        S[i + 1][0] = 0;
        for (j = 0; j < C; j++)
            S[i + 1][j + 1] = g[i][j] + S[i][j + 1]
                + S[i + 1][j] - S[i][j];
    }
}

/* Sum of rows r1..r2, columns c1..c2, ends included. */
long rs2_query(long S[][MAXC + 1], int r1, int c1,
               int r2, int c2)
{
    return S[r2 + 1][c2 + 1] - S[r1][c2 + 1]
        - S[r2 + 1][c1] + S[r1][c1];
}
```

<details><summary>Full program</summary>

```c title="rect_sum.c"
#include <stdio.h>

#define MAXC 8

/* S[i][j] = sum of every cell above row i and left of
   column j. S has R + 1 rows and C + 1 columns;
   row 0 and column 0 are the empty sums, 0. */
void rs2_build(int g[][MAXC], int R, int C,
               long S[][MAXC + 1])
{
    int i, j;
    for (j = 0; j <= C; j++)
        S[0][j] = 0;
    for (i = 0; i < R; i++) {
        S[i + 1][0] = 0;
        for (j = 0; j < C; j++)
            S[i + 1][j + 1] = g[i][j] + S[i][j + 1]
                + S[i + 1][j] - S[i][j];
    }
}

/* Sum of rows r1..r2, columns c1..c2, ends included. */
long rs2_query(long S[][MAXC + 1], int r1, int c1,
               int r2, int c2)
{
    return S[r2 + 1][c2 + 1] - S[r1][c2 + 1]
        - S[r2 + 1][c1] + S[r1][c1];
}

int main(void)
{
    int g[3][MAXC] = {{2, 1, 4, 3}, {5, 0, 2, 6}, {1, 3, 7, 2}};
    long S[4][MAXC + 1];
    int q[3][4] = {{1, 1, 2, 2}, {0, 2, 1, 3}, {2, 3, 2, 3}};
    int i, j, t;

    rs2_build(g, 3, 4, S);
    for (i = 0; i <= 3; i++)
        for (j = 0; j <= 4; j++)
            printf("%ld%c", S[i][j], j < 4 ? ' ' : '\n');
    for (t = 0; t < 3; t++)
        printf("rows %d..%d, cols %d..%d: %ld\n", q[t][0], q[t][2],
               q[t][1], q[t][3],
               rs2_query(S, q[t][0], q[t][1], q[t][2], q[t][3]));
    return 0;
}
```

</details>

```text id="lc304-out" output-of="rect_sum.c"
0 0 0 0 0
0 2 3 7 10
0 7 8 14 23
0 8 12 25 36
rows 1..2, cols 1..2: 12
rows 0..1, cols 2..3: 15
rows 2..2, cols 3..3: 2
```

<SeeLink src="verify/see/rect_sum.c" output="lc304-out" label="Step through this in See" />

### Trace on our example {#lc304-trace}

The first row of `S` is the running sum of grid row 0, because the block above is empty and the corner is 0: the values are 2, 3, 7 and 10. In the second grid row the first cell of `S` is 7, which is the grid value 5 plus the block above it, 2.

The first cell where the corner matters is `S[2][2]`. The grid cell is 0, the block above holds 3, the block to the left holds 7, and the corner is 2. Adding gives $0 + 3 + 7 = 10$, and removing the double-counted corner leaves 8. The next cell, `S[2][3]`, is $2 + 7 + 8 - 3 = 14$, the same cell used in the derivation above, and the last cell of the row, `S[2][4]`, is $6 + 10 + 14 - 7 = 23$. In the last grid row the cells are 8, 12, 25 and 36, and the final value 36 is the sum of the whole grid, since that block reaches the bottom right corner.

The query for rows 1 to 2 and columns 1 to 2 then reads four entries: 25 from `S[3][3]`, 7 from `S[1][3]`, 8 from `S[3][1]` and 2 from `S[1][1]`. The result is $25 - 7 - 8 + 2 = 12$, which matches the answer found by adding the four cells by hand.

<details><summary>Trace of the run</summary>

```text id="lc304-trace" output-of="rect_sum_trace.c"
row 0 of S: 0 0 0 0 0
i=0 j=0 S[1][1] = g 2 + above 0 + left 0 - corner 0 = 2
i=0 j=1 S[1][2] = g 1 + above 0 + left 2 - corner 0 = 3
i=0 j=2 S[1][3] = g 4 + above 0 + left 3 - corner 0 = 7
i=0 j=3 S[1][4] = g 3 + above 0 + left 7 - corner 0 = 10
i=1 j=0 S[2][1] = g 5 + above 2 + left 0 - corner 0 = 7
i=1 j=1 S[2][2] = g 0 + above 3 + left 7 - corner 2 = 8
i=1 j=2 S[2][3] = g 2 + above 7 + left 8 - corner 3 = 14
i=1 j=3 S[2][4] = g 6 + above 10 + left 14 - corner 7 = 23
i=2 j=0 S[3][1] = g 1 + above 7 + left 0 - corner 0 = 8
i=2 j=1 S[3][2] = g 3 + above 8 + left 8 - corner 7 = 12
i=2 j=2 S[3][3] = g 7 + above 14 + left 12 - corner 8 = 25
i=2 j=3 S[3][4] = g 2 + above 23 + left 25 - corner 14 = 36
query rows 1..2 cols 1..2: S[3][3]=25 - S[1][3]=7 - S[3][1]=8 + S[1][1]=2 = 12
```

</details>

### Cost and edge cases {#lc304-cost}

Building the table visits each of the $R \cdot C$ cells once and does three additions or subtractions on it, so the build takes $\Theta(R \cdot C)$ time. The table holds $(R+1)(C+1)$ values, which is $\Theta(R \cdot C)$ space. A question reads four entries and does three operations, so it takes $\Theta(1)$ time regardless of the size of the rectangle. For $q$ questions the total is $\Theta(R \cdot C + q)$ compared with $\Theta(q \cdot R \cdot C)$ for the brute force. With the earlier numbers the table costs 40000 cells and the questions 10000 more, against $4 \times 10^{8}$ additions.

Several edge cases are worth checking. A grid with one cell, say the value 7, gives a table of 2 rows and 2 columns and the query returns $7 - 0 - 0 + 0 = 7$. A grid with one row is the one-dimensional problem again, with `r1 = r2 = 0`. Negative values need no special care, because the formulas only add and subtract: the whole grid with rows $-3, 2, -5$ and $4, -1, -6$ sums to $-9$. A grid of zeros gives a table of zeros, and a question for the whole grid uses `S[R][C]` and the zero entries of row 0 and column 0.

The table can overflow an `int`. A grid of 200 by 200 cells with values near 100000 has a total near $4 \times 10^{9}$, which does not fit in a 32-bit `int`, so `S` uses a wide type.

> [!NOTE] Interview corner
> **What to say aloud.** `S[i][j]` is the sum of the top left block of `i` rows and `j` columns, with an empty row and column of zeros in front. Each cell is the grid value plus the block above plus the block to the left minus the corner that both blocks contain. A question is the big block, minus the strip above, minus the strip to the left, plus the corner back. The build is $\Theta(R \cdot C)$ once and each question is $\Theta(1)$.
>
> **Usual follow-ups.** If the grid changes between questions, a two-dimensional [Fenwick tree](/segment-trees-and-fenwick-trees#fenwick-tree) answers and updates in $O(\log R \cdot \log C)$. Counting the cells equal to a given value in a rectangle uses the same table over a grid of ones and zeros, which is the idea of the next problem. In three dimensions a query has 8 corner terms, and in $d$ dimensions it has $2^d$. The table can also be built in two passes, running sums along each row first and then down each column, with the same cost.
>
> **Classic mistakes.** Forgetting the final `+ S[r1][c1]`. Swapping the row and column indices of a corner. Using a table without the extra zero row and column, which forces special cases for `r1 = 0` and `c1 = 0`. Storing `S` in an `int`. Adding the rectangle again inside the query, which is the brute force.

<Quiz id="q2" />

## Words with vowels at both ends {#lc2559}

Practise it on LeetCode: 2559. Count Vowel Strings in Ranges.

A list of $n$ words made of lowercase letters is given, and many questions follow. Each question names positions `l` and `r`, counted from 0 with both ends included, and asks how many words in that range start with a vowel and also end with a vowel. The vowels are a, e, i, o and u, so y does not count. A word with one letter, such as "a", counts because its first and last letter are the same letter. Every word has at least one letter. After one setup pass each question should cost a constant amount of work.

Our example has 8 words: apple, tree, idea, sky, echo, noon, a and area. Three questions are asked. Words 0 to 2 are apple, tree and idea, and two of them qualify, so the answer is 2. Words 1 to 3 are tree, idea and sky, with one qualifying word, so the answer is 1. Words 4 to 7 are echo, noon, a and area, and three of them qualify, so the answer is 3.

### Brute force {#lc2559-brute}

For each question the brute force looks at every word in `l..r`, finds its last letter and tests both ends. That is $r - l + 1$ words per question, up to $n$ in the worst case, so $q$ questions cost $O(n \cdot q)$ checks. With $n = q = 10^{5}$ that is $10^{10}$ checks.

<details><summary>Brute force program</summary>

```c title="vowel_ranges_brute.c"
#include <stdio.h>
#include <string.h>

static int is_vowel_b(char c)
{
    return c == 'a' || c == 'e' || c == 'i'
        || c == 'o' || c == 'u';
}

/* Look at every word of w[l..r] again for each question:
   r - l + 1 words, each checked at both ends. */
int vr_brute(const char *w[], int l, int r)
{
    int i, count = 0;
    for (i = l; i <= r; i++) {
        int last = (int)strlen(w[i]) - 1;
        if (is_vowel_b(w[i][0])
            && is_vowel_b(w[i][last]))
            count++;
    }
    return count;
}

int main(void)
{
    const char *w[8] = {"apple", "tree", "idea", "sky",
                        "echo", "noon", "a", "area"};
    int q[3][2] = {{0, 2}, {1, 3}, {4, 7}};
    int t;

    for (t = 0; t < 3; t++)
        printf("words %d..%d: %d\n", q[t][0], q[t][1],
               vr_brute(w, q[t][0], q[t][1]));
    return 0;
}
```

```text output-of="vowel_ranges_brute.c"
words 0..2: 2
words 1..3: 1
words 4..7: 3
```

</details>

### The key observation {#lc2559-idea}

Whether a word qualifies depends on the word alone and never on the question. Turn each word into a flag, 1 if it starts and ends with a vowel and 0 otherwise. For the example the flags are 1, 0, 1, 0, 1, 0, 1, 1, since tree starts with t, sky with s and noon with n. Counting qualifying words in a range is then the sum of the flags in that range, and range sums are what prefix sums answer.

Let `P[i]` be the number of qualifying words among the first `i` words, with `P[0] = 0`. Then `P[i + 1] = P[i] + flag`, and the count for positions `l` to `r` is `P[r + 1] - P[l]`. For the example the table is 0, 1, 1, 2, 2, 3, 3, 4, 5. Each word is read once, and only its two end letters are looked at.

<Quiz id="q3" />

### The solution in C {#lc2559-code}

The helper `is_vowel` tests one letter. The function `vr_build` computes the flag of every word and extends the running count, and `vr_query` is the subtraction from the idea above.

In `vr_build`, `last` is the index of the final letter, found with `strlen`. The flag `ok` is 1 only when both ends are vowels, because `&&` gives 1 or 0 in C, and adding it to `P[i]` gives `P[i + 1]`. The table has $n + 1$ slots, one more than the number of words, so that `P[0]` can hold the empty count.

```c id="lc2559-core"
static int is_vowel(char c)
{
    return c == 'a' || c == 'e' || c == 'i'
        || c == 'o' || c == 'u';
}

/* P[i] = how many of the first i words start AND end
   with a vowel. P[0] = 0. P has n + 1 slots. */
void vr_build(const char *w[], int n, int P[])
{
    int i;
    P[0] = 0;
    for (i = 0; i < n; i++) {
        int last = (int)strlen(w[i]) - 1;
        int ok = is_vowel(w[i][0])
              && is_vowel(w[i][last]);
        P[i + 1] = P[i] + ok;
    }
}

/* Such words among w[l..r], both ends included. */
int vr_query(const int P[], int l, int r)
{
    return P[r + 1] - P[l];
}
```

<details><summary>Full program</summary>

```c title="vowel_ranges.c"
#include <stdio.h>
#include <string.h>

static int is_vowel(char c)
{
    return c == 'a' || c == 'e' || c == 'i'
        || c == 'o' || c == 'u';
}

/* P[i] = how many of the first i words start AND end
   with a vowel. P[0] = 0. P has n + 1 slots. */
void vr_build(const char *w[], int n, int P[])
{
    int i;
    P[0] = 0;
    for (i = 0; i < n; i++) {
        int last = (int)strlen(w[i]) - 1;
        int ok = is_vowel(w[i][0])
              && is_vowel(w[i][last]);
        P[i + 1] = P[i] + ok;
    }
}

/* Such words among w[l..r], both ends included. */
int vr_query(const int P[], int l, int r)
{
    return P[r + 1] - P[l];
}

int main(void)
{
    const char *w[8] = {"apple", "tree", "idea", "sky",
                        "echo", "noon", "a", "area"};
    int P[9];
    int q[3][2] = {{0, 2}, {1, 3}, {4, 7}};
    int i, t;

    vr_build(w, 8, P);
    for (i = 0; i <= 8; i++)
        printf("%d%c", P[i], i < 8 ? ' ' : '\n');
    for (t = 0; t < 3; t++)
        printf("words %d..%d: %d\n", q[t][0], q[t][1],
               vr_query(P, q[t][0], q[t][1]));
    return 0;
}
```

</details>

```text id="lc2559-out" output-of="vowel_ranges.c"
0 1 1 2 2 3 3 4 5
words 0..2: 2
words 1..3: 1
words 4..7: 3
```

<SeeLink src="verify/see/vowel_ranges.c" output="lc2559-out" label="Step through this in See" />

### Trace on our example {#lc2559-trace}

The build starts with `P[0] = 0`. Apple starts with a and ends with e, so its flag is 1 and `P[1]` is 1. Tree ends with a vowel but starts with t, so the flag is 0 and the count stays at 1. Idea raises it to 2, sky leaves it at 2, echo raises it to 3, noon leaves it at 3, and the one-letter word a and the word area raise it to 4 and then to 5.

The question for words 4 to 7 reads `P[8]`, which is 5, and `P[4]`, which is 2. The difference is $5 - 2 = 3$: the words echo, noon, a and area, of which three qualify. The value `P[4]` is the number of qualifying words before position 4, and removing those from the total leaves the ones inside the range.

<details><summary>Trace of the run</summary>

```text id="lc2559-trace" output-of="vowel_ranges_trace.c"
P[0] = 0
i=0 apple: first a last e flag 1 P[1]=1
i=1 tree: first t last e flag 0 P[2]=1
i=2 idea: first i last a flag 1 P[3]=2
i=3 sky: first s last y flag 0 P[4]=2
i=4 echo: first e last o flag 1 P[5]=3
i=5 noon: first n last n flag 0 P[6]=3
i=6 a: first a last a flag 1 P[7]=4
i=7 area: first a last a flag 1 P[8]=5
query l=4 r=7: P[8]=5 minus P[4]=2 = 3
```

</details>

### Cost and edge cases {#lc2559-cost}

The build reads the two ends of every word. Finding the last letter with `strlen` walks the word once, so the build takes time proportional to the total number of letters, which is $\Theta(n)$ when every word is shorter than a fixed limit. The table holds $n + 1$ integers. A question is one subtraction and takes $\Theta(1)$ time, so $q$ questions cost $\Theta(n + q)$ instead of $\Theta(n \cdot q)$.

A list with one word "a" gives the table 0, 1 and the answer for words 0 to 0 is 1. A single consonant such as "b" gives 0. A word such as "ab" does not count, because only one end is a vowel. If every word qualifies, as in eye, io and u, the answer for the whole list is 3, and if none does the table stays at 0. An empty word has no last letter and would make `w[i][-1]` an invalid read, so the problem promise of at least one letter matters. Uppercase letters need a conversion to lowercase on the two ends first.

> [!NOTE] Interview corner
> **What to say aloud.** Each word becomes a flag of 0 or 1, and a count over a range is a sum of flags over that range. `P[0]` is 0, `P[i + 1]` is `P[i]` plus the flag, and the answer is `P[r + 1] - P[l]`. The build is $\Theta(n)$, each question is $\Theta(1)$, and only the two end letters of each word are read.
>
> **Usual follow-ups.** If words are changed between questions, a [Fenwick tree](/segment-trees-and-fenwick-trees#fenwick-tree) over the flags supports updates and range counts. Counting words of a given length uses the same method with a different flag, and so does a vowel at either end. Uppercase input needs `tolower` on the two end letters.
>
> **Classic mistakes.** Calling `strlen` and testing the ends inside the question loop, which is the brute force. Writing `P[r] - P[l]` instead of `P[r + 1] - P[l]`. Counting y as a vowel, or forgetting that a one-letter word can count. Allocating `P` with $n$ slots and no leading 0.

<Quiz id="q4" />

## What carries over from the line to the grid and to flags {#carry-over}

Both problems turn a stream of questions into a table lookup. The grid problem keeps the table of top left blocks and replaces the two-term difference of a line with a four-term difference. The vowel problem turns a property of each element into a flag first, so that counting becomes summing. The same step handles any yes or no property that can be tested for one element alone, for example whether a number is even or whether a word has a given length. A change in the data between questions breaks the method, and a Fenwick tree is the usual replacement.

<Quiz id="q5" />
