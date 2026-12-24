---
title: "DP Strings and Sequences 3: Interleaving Two Strings"
slug: "dp-strings-and-sequences-problems-3"
date: "2026-12-24"
updated: "2026-12-24"
description: "Decide whether a third word can be made by merging two words while each keeps its letter order, using a yes or no table with one side per word."
tags: [data-structures, algorithms, interview-problems, dp-strings-and-sequences, c]
series: "Data Structures and Algorithms"
series_order: 166
teaches: [lc97-interleaving-string]
mentions: [zero-one-knapsack, unbounded-knapsack, longest-common-subsequence, edit-distance]
prerequisites: [dynamic-programming-patterns, dp-strings-and-sequences-problems-2]
merged_from: []
---

The earlier chapters of this pattern filled a table with one side per string. In [longest common subsequence](/dynamic-programming-patterns#lcs) and [edit distance](/dynamic-programming-patterns#edit-distance), cell $(i, j)$ stood for the first $i$ letters of one string and the first $j$ letters of the other, and the last letters of those two prefixes decided the cell. The [previous chapter](/dp-strings-and-sequences-problems-2) used the same idea for two problems about a pair of words.

This chapter has one problem, and it is a full one. The cell holds a yes or a no, and a third word enters the picture: its position is $i + j$, because that many letters of it have been produced when $i$ letters of the first word and $j$ letters of the second word have been used.

## Shuffling two words into a third {#lc97}

Practise it on LeetCode: 97. Interleaving String.

You are given three words $a$, $b$ and $c$ made of capital letters. Can $c$ be built by merging $a$ and $b$? Merging means taking letters from the fronts of $a$ and $b$ in any mixture, so that the letters of $a$ appear in $c$ in their own order, the letters of $b$ appear in their own order, and every letter of both words is used exactly once. A good picture is two stacks of cards riffled together: each stack keeps its order, and the two stacks may alternate in any pattern.

Our example is $a$ = ABC, $b$ = ABD and $c$ = AABDBC. The answer is yes. Take A from $b$, A from $a$, B from $b$, D from $b$, B from $a$ and C from $a$. A second merge also works: A from $a$, A from $b$, B from $b$, D from $b$, B from $a$ and C from $a$.

For a case with answer no, keep the same $a$ and $b$ and use $c$ = DABCAB. This word has exactly the same letters as the first one, only in another order, so comparing letter counts cannot decide the problem. Here the first letter D is neither the first letter of $a$ nor the first letter of $b$, so no merge can even begin.

Before building the table, try the obvious greedy rule on the first example: whenever the next letter of $c$ equals the next letter of $a$, take it from $a$, and otherwise take it from $b$. The first A comes from $a$, which leaves BC. The second A does not match B, so it comes from $b$, which leaves BD. The B of $c$ matches the B of $a$, so greedy takes it from $a$, which leaves C. Now $c$ asks for D, while $a$ offers C and $b$ offers B, and greedy is stuck. The true answer is yes, because that B should have come from $b$. When a letter appears at the front of both words, a local rule cannot know which word should supply it, so both choices have to stay alive.

### Brute force {#lc97-brute}

The direct way to keep both choices alive is recursion. Let $i$ letters of $a$ and $j$ letters of $b$ be used so far, so the next letter to produce is the one at position $i + j$ of $c$. If it equals the next letter of $a$, try going on with one more letter of $a$ used. If that does not lead to an answer and it equals the next letter of $b$, try one more letter of $b$. When $c$ is used up, every letter of $a$ and $b$ has been used as well, because the program first checks that the lengths add up.

The program below does exactly this, with no memory. Whenever a letter matches in both words the recursion forks, so in the worst case the number of calls doubles at each of the $m + n$ letters, about $2^{m+n}$ calls. Yet only $(m + 1)(n + 1)$ different pairs $(i, j)$ exist, so the same pair is solved again and again. A concrete worst case is $a$ and $b$ made only of A, and $c$ made of A except for a B at the end, so that the answer no is found only after all the forks. With 12 letters in each of $a$ and $b$ the recursion makes 7,696,443 calls for only 169 different pairs.

<details><summary>Brute force program</summary>

```c title="interleave_brute.c"
#include <stdio.h>
#include <string.h>

/* Brute force: the next letter of c comes either
   from a or from b. Try both ways, with no memory,
   so the same pair (i, j) is solved many times. */
static int go(const char *a, const char *b,
              const char *c, int i, int j)
{
    if (c[i + j] == '\0')
        return 1;
    if (a[i] != '\0' && a[i] == c[i + j]
        && go(a, b, c, i + 1, j))
        return 1;
    if (b[j] != '\0' && b[j] == c[i + j]
        && go(a, b, c, i, j + 1))
        return 1;
    return 0;
}

int interleave_brute(const char *a, const char *b,
                     const char *c)
{
    if (strlen(a) + strlen(b) != strlen(c))
        return 0;
    return go(a, b, c, 0, 0);
}

int main(void)
{
    int r1 = interleave_brute("ABC", "ABD", "AABDBC");
    int r2 = interleave_brute("ABC", "ABD", "DABCAB");
    printf("AABDBC: %s\n", r1 ? "yes" : "no");
    printf("DABCAB: %s\n", r2 ? "yes" : "no");
    return 0;
}
```

```text output-of="interleave_brute.c"
AABDBC: yes
DABCAB: no
```

</details>

<Quiz id="q1" />

### The key observation {#lc97-idea}

Let $t[i][j]$ be yes when the first $i$ letters of $a$ and the first $j$ letters of $b$ can be merged into the first $i + j$ letters of $c$. Look at the last of those $i + j$ letters. It came either from $a$ or from $b$.

- If it came from $a$, it must equal the $i$-th letter of $a$, and the earlier letters must have been merged from $i - 1$ letters of $a$ and $j$ letters of $b$, which is the cell $t[i-1][j]$ above.
- If it came from $b$, it must equal the $j$-th letter of $b$, and the cell $t[i][j-1]$ to the left must be yes.

The cell is yes when at least one of the two ways works. The corner $t[0][0]$ is yes, since nothing taken makes nothing. The answer is the cell $t[m][n]$ in the far corner. Before any of this, if the lengths of $a$ and $b$ do not add up to the length of $c$, the answer is no.

Unlike the edit distance table, the first row and first column are not constants. Cell $t[0][j]$ is yes only while the first $j$ letters of $b$ equal the first $j$ letters of $c$, and column zero behaves the same way for $a$.

<Quiz id="q2" />

### The solution in C {#lc97-code}

The function starts with the length check and the corner. C stores letters from the first index, so the last letter of the prefix of length $i + j$ sits at index `i + j - 1`. Because of that shift, the letter of $a$ that is compared is `a[i - 1]` and the letter of $b$ is `b[j - 1]`.

```c id="lc97-core"
/* 1 if c can be made by merging a and b so that the
   letters of a keep their order and the letters of b
   keep theirs. t[i][j] = 1 when the first i letters
   of a and the first j letters of b make the first
   i + j letters of c. */
int interleave(const char *a, const char *b,
               const char *c)
{
    int t[MAXS + 1][MAXS + 1];
    int m = (int)strlen(a);
    int n = (int)strlen(b);
    int i, j, fa, fb;
    char ch;
    if ((int)strlen(c) != m + n)
        return 0;
    t[0][0] = 1;
```

Next come the two nested loops. The outer loop moves down the rows, the inner loop moves along a row, and both start at the first value, so the cell above and the cell to the left are always filled before the cell that needs them. The pair $(0, 0)$ is skipped because it was set before the loops. The two variables `fa` and `fb` are yes or no values: `fa` says that the letter of $c$ could be the next letter of $a$, and `fb` says the same for $b$. A cell is yes when `fa` holds and the cell above is yes, or `fb` holds and the cell to the left is yes. The function returns the far corner.

```c id="lc97-core-2"
    for (i = 0; i <= m; i++)
        for (j = 0; j <= n; j++) {
            if (i + j == 0)
                continue;
            ch = c[i + j - 1];
            fa = i > 0 && a[i - 1] == ch;
            fb = j > 0 && b[j - 1] == ch;
            t[i][j] = (fa && t[i - 1][j])
                   || (fb && t[i][j - 1]);
        }
    return t[m][n];
}
```

<details><summary>Full program</summary>

```c title="interleave.c"
#include <stdio.h>
#include <string.h>

#define MAXS 40

/* 1 if c can be made by merging a and b so that the
   letters of a keep their order and the letters of b
   keep theirs. t[i][j] = 1 when the first i letters
   of a and the first j letters of b make the first
   i + j letters of c. */
int interleave(const char *a, const char *b,
               const char *c)
{
    int t[MAXS + 1][MAXS + 1];
    int m = (int)strlen(a);
    int n = (int)strlen(b);
    int i, j, fa, fb;
    char ch;
    if ((int)strlen(c) != m + n)
        return 0;
    t[0][0] = 1;
    for (i = 0; i <= m; i++)
        for (j = 0; j <= n; j++) {
            if (i + j == 0)
                continue;
            ch = c[i + j - 1];
            fa = i > 0 && a[i - 1] == ch;
            fb = j > 0 && b[j - 1] == ch;
            t[i][j] = (fa && t[i - 1][j])
                   || (fb && t[i][j - 1]);
        }
    return t[m][n];
}

int main(void)
{
    int r1 = interleave("ABC", "ABD", "AABDBC");
    int r2 = interleave("ABC", "ABD", "DABCAB");
    printf("AABDBC: %s\n", r1 ? "yes" : "no");
    printf("DABCAB: %s\n", r2 ? "yes" : "no");
    return 0;
}
```

</details>

```text id="lc97-out" output-of="interleave.c"
AABDBC: yes
DABCAB: no
```

<SeeLink src="verify/see/interleave.c" output="lc97-out" label="Step through this in See" />

### Trace on our example {#lc97-trace}

The program prints "yes" for AABDBC and "no" for DABCAB, which is what we expected. The trace below shows how the table for the first example is filled. Rows belong to the letters of $a$ (with a dash for "no letters yet") and columns belong to the letters of $b$:

| | - | A | B | D |
|---|---|---|---|---|
| **-** | 1 | 1 | 0 | 0 |
| **A** | 1 | 1 | 1 | 1 |
| **B** | 0 | 1 | 0 | 1 |
| **C** | 0 | 0 | 0 | 1 |

Row zero asks which prefixes of $c$ can be made from $b$ alone. The first letter A of $c$ equals the first letter A of $b$, so that cell is yes. The next letter of $c$ is another A, while $b$ continues with B, so the cell is no, and the later cells in the row stay no.

The first column does the same for $a$ alone. Its first letter A matches, so the cell is yes. The next letter of $c$ is A, but $a$ continues with B, so the cell is no and stays no below.

In the cell for one letter of each word, the letter of $c$ is A and both words offer A. Both ways are open, one using the cell above and one using the cell to the left, and both of those cells are yes. This is the place where the greedy rule had to guess; the table keeps both. The next cell along row A is the letter B of $c$, which can only come from $b$, and the cell to its left is yes, so it is yes. The cell after that asks for D, which $b$ supplies, and again the left cell is yes.

Row B of the table is more mixed. Its cell in the first column is no because the second letter of $c$ is A while $a$ offers B. In the next cell the letter of $c$ is B, $a$ offers B and the cell above is yes, so it is yes. In the cell after that, $c$ asks for D, but both words offer B at that point, so both ways fail and the cell is no. This cell is a dead end, and it is correct that some cells are no even though the final answer is yes. In the last column of row B, the letter is B, $a$ offers B and the cell above is yes, so it is yes.

The last row only matters in its final cell. There the letter of $c$ is C, $a$ offers C and the cell above is yes, which makes the corner yes. The answer is yes.

A merge can be read back from the table. Start at the corner and ask which word supplied the last letter of $c$: if the way "from $a$" was open, go up, otherwise go left. The walk gives the sources b, a, b, b, a, a for the six letters, from the first to the last. That is exactly the first merge listed at the start of the chapter.

For DABCAB only the top-left cell is yes. The first letter D matches neither word, so nothing can start, and the far corner is no.

<details><summary>Trace of the run</summary>

```text id="lc97-trace" output-of="interleave_trace.c"
a = ABC (m = 3), b = ABD (n = 3), c = AABDBC (6 letters)
t[0][0] = 1 (nothing taken, nothing made)
t[0][1]: c[0] = A; from a: nothing of a taken; from b: b[0] = A matches and left t[0][0] = 1; cell = 1
t[0][2]: c[1] = A; from a: nothing of a taken; from b: b[1] = B differs and left t[0][1] = 1; cell = 0
t[0][3]: c[2] = B; from a: nothing of a taken; from b: b[2] = D differs and left t[0][2] = 0; cell = 0
t[1][0]: c[0] = A; from a: a[0] = A matches and up t[0][0] = 1; from b: nothing of b taken; cell = 1
t[1][1]: c[1] = A; from a: a[0] = A matches and up t[0][1] = 1; from b: b[0] = A matches and left t[1][0] = 1; cell = 1
t[1][2]: c[2] = B; from a: a[0] = A differs and up t[0][2] = 0; from b: b[1] = B matches and left t[1][1] = 1; cell = 1
t[1][3]: c[3] = D; from a: a[0] = A differs and up t[0][3] = 0; from b: b[2] = D matches and left t[1][2] = 1; cell = 1
t[2][0]: c[1] = A; from a: a[1] = B differs and up t[1][0] = 1; from b: nothing of b taken; cell = 0
t[2][1]: c[2] = B; from a: a[1] = B matches and up t[1][1] = 1; from b: b[0] = A differs and left t[2][0] = 0; cell = 1
t[2][2]: c[3] = D; from a: a[1] = B differs and up t[1][2] = 1; from b: b[1] = B differs and left t[2][1] = 1; cell = 0
t[2][3]: c[4] = B; from a: a[1] = B matches and up t[1][3] = 1; from b: b[2] = D differs and left t[2][2] = 0; cell = 1
t[3][0]: c[2] = B; from a: a[2] = C differs and up t[2][0] = 0; from b: nothing of b taken; cell = 0
t[3][1]: c[3] = D; from a: a[2] = C differs and up t[2][1] = 1; from b: b[0] = A differs and left t[3][0] = 0; cell = 0
t[3][2]: c[4] = B; from a: a[2] = C differs and up t[2][2] = 0; from b: b[1] = B matches and left t[3][1] = 0; cell = 0
t[3][3]: c[5] = C; from a: a[2] = C matches and up t[2][3] = 1; from b: b[2] = D differs and left t[3][2] = 0; cell = 1
table, row i = 0..3 (letters of a), column j = 0..3 (letters of b)
  -: 1 1 0 0
  A: 1 1 1 1
  B: 0 1 0 1
  C: 0 0 0 1
walk back from the corner (3,3):
  c[5] = C came from a (a[2]), go up to (2,3)
  c[4] = B came from a (a[1]), go up to (1,3)
  c[3] = D came from b (b[2]), go left to (1,2)
  c[2] = B came from b (b[1]), go left to (1,1)
  c[1] = A came from a (a[0]), go up to (0,1)
  c[0] = A came from b (b[0]), go left to (0,0)
sources: babbaa
corner t[3][3] = 1: answer yes

a = ABC (m = 3), b = ABD (n = 3), c = DABCAB (6 letters)
t[0][0] = 1 (nothing taken, nothing made)
t[0][1]: c[0] = D; from a: nothing of a taken; from b: b[0] = A differs and left t[0][0] = 1; cell = 0
t[0][2]: c[1] = A; from a: nothing of a taken; from b: b[1] = B differs and left t[0][1] = 0; cell = 0
t[0][3]: c[2] = B; from a: nothing of a taken; from b: b[2] = D differs and left t[0][2] = 0; cell = 0
t[1][0]: c[0] = D; from a: a[0] = A differs and up t[0][0] = 1; from b: nothing of b taken; cell = 0
t[1][1]: c[1] = A; from a: a[0] = A matches and up t[0][1] = 0; from b: b[0] = A matches and left t[1][0] = 0; cell = 0
t[1][2]: c[2] = B; from a: a[0] = A differs and up t[0][2] = 0; from b: b[1] = B matches and left t[1][1] = 0; cell = 0
t[1][3]: c[3] = C; from a: a[0] = A differs and up t[0][3] = 0; from b: b[2] = D differs and left t[1][2] = 0; cell = 0
t[2][0]: c[1] = A; from a: a[1] = B differs and up t[1][0] = 0; from b: nothing of b taken; cell = 0
t[2][1]: c[2] = B; from a: a[1] = B matches and up t[1][1] = 0; from b: b[0] = A differs and left t[2][0] = 0; cell = 0
t[2][2]: c[3] = C; from a: a[1] = B differs and up t[1][2] = 0; from b: b[1] = B differs and left t[2][1] = 0; cell = 0
t[2][3]: c[4] = A; from a: a[1] = B differs and up t[1][3] = 0; from b: b[2] = D differs and left t[2][2] = 0; cell = 0
t[3][0]: c[2] = B; from a: a[2] = C differs and up t[2][0] = 0; from b: nothing of b taken; cell = 0
t[3][1]: c[3] = C; from a: a[2] = C matches and up t[2][1] = 0; from b: b[0] = A differs and left t[3][0] = 0; cell = 0
t[3][2]: c[4] = A; from a: a[2] = C differs and up t[2][2] = 0; from b: b[1] = B differs and left t[3][1] = 0; cell = 0
t[3][3]: c[5] = B; from a: a[2] = C differs and up t[2][3] = 0; from b: b[2] = D differs and left t[3][2] = 0; cell = 0
table, row i = 0..3 (letters of a), column j = 0..3 (letters of b)
  -: 1 0 0 0
  A: 0 0 0 0
  B: 0 0 0 0
  C: 0 0 0 0
corner t[3][3] = 0: answer no
```

</details>

<Quiz id="q3" />

### Cost and edge cases {#lc97-cost}

**Time.** The table has $(m + 1)(n + 1)$ cells. Each cell does two letter comparisons and two table reads, which is constant work, so the time is proportional to $mn$. For our example this is 16 cells, compared with the many repeated calls of the brute force. The recursion of the brute force is replaced by a loop, and every pair $(i, j)$ is solved once.

**Space.** The full table needs $(m + 1)(n + 1)$ cells. A cell reads only the cell above and the cell to its left, so a single row of $n + 1$ values is enough: when a position of the row is overwritten, its old content is exactly the cell above that the formula needs, and the entry just before it is already the new left neighbour. Putting the shorter word along the row gives space proportional to the smaller of $m$ and $n$. Reading a merge back from the corner needs the whole table, so that version keeps it.

**Edge cases.**

- Three empty words: the answer is yes, since the corner cell is yes before any loop.
- One of $a$ and $b$ empty: the answer is yes exactly when the other word equals $c$.
- One letter in each word, for example A and B: both AB and BA are yes, while AA is no because a letter would be used twice.
- Lengths that do not add up, for example AB and CD into ABC: the answer is no, found by the length check before any table is built.
- All letters equal: the answer is yes whenever the lengths add up, and every cell is yes.
- Order broken inside a word, for example AB and CD into BACD: the answer is no, since B before A breaks the order of $a$.

> [!WARNING]
> The array in the program holds at most 40 letters per word. Longer words would write outside it, so check the lengths first in real code. The cells are only yes or no, so nothing can overflow. Letters are compared as characters, so abc and ABC are different words.

> [!NOTE] Interview corner
> **Say aloud:** "The state is $(i, j)$: can the first $i$ letters of $a$ and the first $j$ letters of $b$ make the first $i + j$ letters of $c$. The last of those letters came from $a$ or from $b$, so the cell is 'from $a$ and the cell above' or 'from $b$ and the cell on the left'. The corner starts as yes, and I check the lengths first. The answer is the far corner, in time $mn$ and with one row of memory."
>
> **Follow-ups.** Print one merge: walk back from the corner. Save memory: one row, as above. Count the merges: replace the "or" by a sum of the two neighbours and the yes and no by counts; the count can grow fast, so use a wide integer type or reduce it by a modulus. For three words, the state becomes $(i, j, k)$ with the target indexed by $i + j + k$.
>
> **Classic mistakes.** Skipping the length check and reading $c$ past its end. Using index `i + j` instead of `i + j - 1`. Treating row zero and column zero as always yes. Using the greedy rule. Running the recursion without memory. Comparing letter counts only, which fails on DABCAB.

## Two fingers, one table {#closing}

The problem keeps the two-prefix table of the earlier chapters and changes what a cell means. The table has one side per word, and the third word is read at position $i + j$. A greedy choice fails when a letter is available from both words, and the table repairs this by keeping both choices as separate cells. The cost drops from about $2^{m+n}$ calls to $(m + 1)(n + 1)$ cells.

As a last exercise, take $a$ = SEA and $b$ = SAT. Fill the 4 by 4 table for each of SSEAAT, SATSEA and SEASTA and decide which can be made.

> [!SOLUTION] Show solution
> 1. SSEAAT: take S from $a$, S from $b$, E from $a$, A from $a$, A from $b$, T from $b$. Yes.
> 2. SATSEA: all of $b$ first, then all of $a$. Yes.
> 3. SEASTA: the first S and the E can only come from $a$, because the first letter of $b$ is S but E is not in $b$ at that point. The next A can come from $a$ only, since $b$ has not yet produced its S. That uses all of $a$ and leaves STA to come from $b$, but $b$ is SAT. No.

<Quiz id="q4" />
