---
title: "DP Strings and Sequences, Round 2, 7: Pattern Matching with Star"
slug: "dp-strings-and-sequences-problems-7"
date: "2026-12-24"
updated: "2026-12-24"
description: "Decide whether a pattern with dots and stars matches a whole text. A table over pairs of prefixes answers it in time proportional to the product of the two lengths, where plain recursion grows exponentially."
tags: [data-structures, algorithms, interview-problems, dp-strings-and-sequences, c]
series: "Data Structures and Algorithms"
series_order: 339
teaches: [lc10-regular-expression-matching]
mentions: [zero-one-knapsack, unbounded-knapsack, longest-common-subsequence, edit-distance]
prerequisites: [dynamic-programming-patterns, dp-strings-and-sequences-problems-6]
merged_from: []
---

The [dynamic programming patterns](/dynamic-programming-patterns#lcs) chapter showed that two strings give a table with one cell for every pair of prefixes: the cell $(i, j)$ answers a small question about the first $i$ letters of one string and the first $j$ characters of the other, and each cell is computed from neighbours that are already filled. The previous chapter used this grid for [wildcard matching](/dp-strings-and-sequences-problems-6#lc44), where a star stands for any run of letters. This chapter keeps the grid and changes the meaning of the star, which now belongs to the element in front of it. There is one problem: matching a text against a pattern made of letters, dots and stars.

## Does the pattern with dots and stars match the whole text? {#lc10}

Practise it on LeetCode: 10. Regular Expression Matching.

We are given a text `s` and a pattern `p`, both written with capital letters, and `p` may also contain dots and stars. A dot stands for any one letter. A star means that the element just before it, which is a letter or a dot, may appear zero times, once, twice or any number of times. A star never comes first in the pattern and never follows another star. The pattern has to match the whole text, so matching only a part of it does not count.

Our example text is `BBD`. The pattern `C*B*.` matches it: `C*` takes zero letters, `B*` takes the two letters `B`, and the dot takes the `D`. The pattern `C*BD` does not match it: `C*` takes zero letters, the single `B` takes the first `B`, and the `D` of the pattern then meets the second `B` of the text.

### Brute force {#lc10-brute}

The brute force works on the rest of each string. The function `go(s, p)` asks whether the remaining text matches the remaining pattern. If the pattern is used up, the answer is yes exactly when the text is used up too. Otherwise the function checks whether the first letter of the text fits the first element of the pattern. If the second character of the pattern is a star, there are two ways to go on: skip the element and its star, which means zero copies, or let the element take the first letter and stay in front of the same star. Without a star, the first letter must fit and both strings move on by one.

Every star is a fork into two calls, and the same pair of rests is solved again and again by different routes. The program is in the box below. On our example it makes 10 calls for `C*B*.` on `BBD`. A harder input is a text of $n$ letters `A` against the pattern `A*` repeated $n$ times followed by a `B`. The final `B` fails only when everything else has been tried, so every way of splitting the letters among the stars is explored. The number of calls then grows as follows.

| $n$ | characters in the pattern | calls of the brute force | cells of the table |
|---|---|---|---|
| 3 | 7 | 54 | 32 |
| 5 | 11 | 713 | 72 |
| 8 | 17 | 37179 | 162 |
| 10 | 21 | 537471 | 242 |
| 12 | 25 | 7904455 | 338 |

For the small example the table is larger than the brute force, which needs 10 calls against 24 cells. The picture changes with the length: every 2 extra letters multiply the calls by about 15, and at $n = 12$ the brute force makes more than 7.9 million calls where the table has 338 cells. The number of different pairs (rest of the text, rest of the pattern) is only $(n+1)(m+1)$ for a pattern of $m$ characters, and this is the number of cells in the table that follows.

<details><summary>Brute force program</summary>

```c title="regex_match_brute.c"
#include <stdio.h>

/* Brute force: match the rest of s against the rest of
   p by recursion, with no memory. At a star we try both
   ways: skip the element (0 copies), or eat one letter
   and stay on the same element. The same pair of rests
   is solved again and again. */
static int go(const char *s, const char *p)
{
    int first;
    if (p[0] == '\0')
        return s[0] == '\0';
    first = s[0] != '\0'
         && (p[0] == '.' || p[0] == s[0]);
    if (p[1] == '*')
        return go(s, p + 2)
            || (first && go(s + 1, p));
    return first && go(s + 1, p + 1);
}

int regex_match_brute(const char *s, const char *p)
{
    return go(s, p);
}

int main(void)
{
    int r1 = regex_match_brute("BBD", "C*B*.");
    int r2 = regex_match_brute("BBD", "C*BD");
    printf("C*B*. on BBD: %s\n", r1 ? "yes" : "no");
    printf("C*BD on BBD: %s\n", r2 ? "yes" : "no");
    return 0;
}
```

```text output-of="regex_match_brute.c"
C*B*. on BBD: yes
C*BD on BBD: no
```

</details>

### The key observation {#lc10-idea}

A star is not a free wildcard as in the previous chapter, because it belongs to the element before it. So the table looks at the last character of the pattern. Let `t[i][j]` be 1 when the first `i` letters of the text match the first `j` characters of the pattern, and 0 otherwise.

If the last character `p[j-1]` is a letter or a dot, it has to take the last letter `s[i-1]`. The cell is 1 when `s[i-1]` fits the element and `t[i-1][j-1]` is 1, which is the diagonal neighbour.

If the last character is a star, the element in front of it, `e = p[j-2]`, has two choices. With zero copies the element and its star are dropped together, and the cell equals `t[i][j-2]`, two columns to the left. With one more copy, the letter `s[i-1]` must fit `e` and the rest of the text must match the same prefix of the pattern, so the cell needs `t[i-1][j]`, the cell directly above. It stays in the same column because the star may still take further letters. The cell is the OR of the two choices.

The base cases are `t[0][0] = 1` for the empty text against the empty pattern, and 0 for the rest of column 0, because an empty pattern matches nothing else. Row 0 is not all zeros. The pattern `A*B*` matches the empty text, and the star rule produces this by itself through its zero-copies choice, `t[0][j-2]`. Compared with the wildcard problem, where the star cell looked at the left neighbour and the cell above, the star here looks back two columns.

<Quiz id="q1" />

### The solution in C {#lc10-code}

The function `fits(e, c)` in the full program answers whether the element `e` takes the letter `c`: it is true for a dot or for an equal letter. The table has one row for every prefix of the text and one column for every prefix of the pattern, and the program limits both strings to 40 characters. The first part below declares the table and fills column 0.

```c id="lc10-core"
/* 1 if the whole text s matches the pattern p. In p a
   dot takes any one letter, and a star means that the
   element before it may appear 0 or more times. A star
   never comes first and never follows a star.
   t[i][j] = 1 when the first i letters of s match the
   first j characters of p. */
int regex_match(const char *s, const char *p)
{
    int t[MAXS + 1][MAXS + 1];
    int n = (int)strlen(s);
    int m = (int)strlen(p);
    int i, j, star, ok;
    char e;
    for (i = 0; i <= n; i++)
        t[i][0] = (i == 0);
```

The second part is the double loop that fills the other cells row by row. The line `star = ...` tells whether the current character is a star, and `e` is the element that the star belongs to: the character two places back for a star, the character itself otherwise. The guard `i > 0` in the definition of `ok` stops the program from reading `s[-1]` in row 0.

```c id="lc10-core-2"
    for (i = 0; i <= n; i++)
        for (j = 1; j <= m; j++) {
            star = p[j - 1] == '*';
            e = star ? p[j - 2] : p[j - 1];
            ok = i > 0 && fits(e, s[i - 1]);
            if (star)
                t[i][j] = t[i][j - 2] ||
                    (ok && t[i - 1][j]);
            else
                t[i][j] = ok &&
                    t[i - 1][j - 1];
        }
    return t[n][m];
}
```

<details><summary>Full program</summary>

```c title="regex_match.c"
#include <stdio.h>
#include <string.h>

#define MAXS 40

/* does pattern element e take the letter c? */
static int fits(char e, char c)
{
    return e == '.' || e == c;
}

/* 1 if the whole text s matches the pattern p. In p a
   dot takes any one letter, and a star means that the
   element before it may appear 0 or more times. A star
   never comes first and never follows a star.
   t[i][j] = 1 when the first i letters of s match the
   first j characters of p. */
int regex_match(const char *s, const char *p)
{
    int t[MAXS + 1][MAXS + 1];
    int n = (int)strlen(s);
    int m = (int)strlen(p);
    int i, j, star, ok;
    char e;
    for (i = 0; i <= n; i++)
        t[i][0] = (i == 0);
    for (i = 0; i <= n; i++)
        for (j = 1; j <= m; j++) {
            star = p[j - 1] == '*';
            e = star ? p[j - 2] : p[j - 1];
            ok = i > 0 && fits(e, s[i - 1]);
            if (star)
                t[i][j] = t[i][j - 2] ||
                    (ok && t[i - 1][j]);
            else
                t[i][j] = ok &&
                    t[i - 1][j - 1];
        }
    return t[n][m];
}

int main(void)
{
    int r1 = regex_match("BBD", "C*B*.");
    int r2 = regex_match("BBD", "C*BD");
    printf("C*B*. on BBD: %s\n", r1 ? "yes" : "no");
    printf("C*BD on BBD: %s\n", r2 ? "yes" : "no");
    return 0;
}
```

</details>

```text id="lc10-out" output-of="regex_match.c"
C*B*. on BBD: yes
C*BD on BBD: no
```

<SeeLink src="verify/see/regex_match.c" output="lc10-out" label="Step through this in See" />

### Trace on our example {#lc10-trace}

The text is `BBD` with $n = 3$ and the pattern is `C*B*.` with $m = 5$, so the table has 4 rows and 6 columns. The trace below the table lists every cell with the reason for its value. The finished table appears at the end of the trace box, with `-` standing for the empty prefix.

Row 0 is the empty text. The cell `t[0][2]` is 1 because `C*` may take zero copies, and it copies `t[0][0]`. The cell `t[0][4]` is 1 for the same reason: `B*` takes zero copies and the cell copies `t[0][2]`. The plain characters `C`, `B` and `.` in row 0 give 0, since each of them needs a letter and the text has none.

In row 1 the letter is the first `B`. The cell `t[1][3]` is 1: the pattern character `B` fits the letter, and the diagonal neighbour `t[0][2]` is 1. The cell `t[1][4]` is 1 as well. The star after `B` can take this letter, and the cell above, `t[0][4]`, is 1. The cell `t[1][5]` is 1 because the dot fits `B` and the diagonal `t[0][4]` is 1. This says that the text `B` matches `C*B*.`, with the dot taking the `B`.

In row 2 the letter is the second `B`. The interesting cell is `t[2][4]`, which is 1. Zero copies would give `t[2][2]`, which is 0, but one more copy works: `B` fits `B` and the cell above, `t[1][4]`, is 1. The same star has taken a second letter, which is the reason the cell above is in the same column. The cell `t[2][3]` is 0, because the single `B` of the pattern can take only one letter. Then `t[2][5]` is 1, with the dot taking the second `B` and the diagonal `t[1][4]` being 1.

In row 3 the letter is `D`. The cell `t[3][4]` is 0: zero copies gives `t[3][2]`, which is 0, and `D` does not fit `B`. The last cell `t[3][5]` is 1, because the dot fits `D` and the diagonal `t[2][4]` is 1. The corner is 1, so the answer is yes, as the output of the program shows.

Walking back from the corner shows who took each letter. The dot took `D`, so the walk goes diagonally to `(2,4)`. The star after `B` took the second `B` and then the first, and each step goes up one row. At `(0,4)` the star takes no more letters, so two columns to the left lead to `(0,2)`, and `C*` with zero copies leads to `(0,0)`.

For the pattern `C*BD` the same rules give the second table in the trace box. Its corner is 0, because the `D` of the pattern would have to take the second `B`, so the answer is no.

<details><summary>Trace of the run</summary>

```text id="lc10-trace" output-of="regex_match_trace.c"
s = BBD (n = 3), p = C*B*. (m = 5)
column 0 (empty pattern): t[0][0] = 1, every other row 0
t[0][1]: p[0] = C; no letter of s left; cell = 0
t[0][2]: p[1] = * after C; 0 copies: t[0][0] = 1; one more copy: no letter of s; cell = 1
t[0][3]: p[2] = B; no letter of s left; cell = 0
t[0][4]: p[3] = * after B; 0 copies: t[0][2] = 1; one more copy: no letter of s; cell = 1
t[0][5]: p[4] = .; no letter of s left; cell = 0
t[1][1]: p[0] = C; s[0] = B does not fit C and diagonal t[0][0] = 1; cell = 0
t[1][2]: p[1] = * after C; 0 copies: t[1][0] = 0; one more copy: s[0] = B does not fit C and up t[0][2] = 1; cell = 0
t[1][3]: p[2] = B; s[0] = B fits B and diagonal t[0][2] = 1; cell = 1
t[1][4]: p[3] = * after B; 0 copies: t[1][2] = 0; one more copy: s[0] = B fits B and up t[0][4] = 1; cell = 1
t[1][5]: p[4] = .; s[0] = B fits . and diagonal t[0][4] = 1; cell = 1
t[2][1]: p[0] = C; s[1] = B does not fit C and diagonal t[1][0] = 0; cell = 0
t[2][2]: p[1] = * after C; 0 copies: t[2][0] = 0; one more copy: s[1] = B does not fit C and up t[1][2] = 0; cell = 0
t[2][3]: p[2] = B; s[1] = B fits B and diagonal t[1][2] = 0; cell = 0
t[2][4]: p[3] = * after B; 0 copies: t[2][2] = 0; one more copy: s[1] = B fits B and up t[1][4] = 1; cell = 1
t[2][5]: p[4] = .; s[1] = B fits . and diagonal t[1][4] = 1; cell = 1
t[3][1]: p[0] = C; s[2] = D does not fit C and diagonal t[2][0] = 0; cell = 0
t[3][2]: p[1] = * after C; 0 copies: t[3][0] = 0; one more copy: s[2] = D does not fit C and up t[2][2] = 0; cell = 0
t[3][3]: p[2] = B; s[2] = D does not fit B and diagonal t[2][2] = 0; cell = 0
t[3][4]: p[3] = * after B; 0 copies: t[3][2] = 0; one more copy: s[2] = D does not fit B and up t[2][4] = 1; cell = 0
t[3][5]: p[4] = .; s[2] = D fits . and diagonal t[2][4] = 1; cell = 1
table, row i = 0..3 (letters of s), column j = 0..5 (characters of p)
      - C * B * .
  -: 1 0 1 0 1 0
  B: 0 0 0 1 1 1
  B: 0 0 0 0 1 1
  D: 0 0 0 0 0 1
corner t[3][5] = 1: answer yes
walk back from the corner (3,5):
  s[2] = D taken by ., go diagonal to (2,4)
  s[1] = B taken by B*, go up to (1,4)
  s[0] = B taken by B*, go up to (0,4)
  B* takes no more letters, go left 2 to (0,2)
  C* takes no more letters, go left 2 to (0,0)

s = BBD (n = 3), p = C*BD (m = 4)
column 0 (empty pattern): t[0][0] = 1, every other row 0
t[0][1]: p[0] = C; no letter of s left; cell = 0
t[0][2]: p[1] = * after C; 0 copies: t[0][0] = 1; one more copy: no letter of s; cell = 1
t[0][3]: p[2] = B; no letter of s left; cell = 0
t[0][4]: p[3] = D; no letter of s left; cell = 0
t[1][1]: p[0] = C; s[0] = B does not fit C and diagonal t[0][0] = 1; cell = 0
t[1][2]: p[1] = * after C; 0 copies: t[1][0] = 0; one more copy: s[0] = B does not fit C and up t[0][2] = 1; cell = 0
t[1][3]: p[2] = B; s[0] = B fits B and diagonal t[0][2] = 1; cell = 1
t[1][4]: p[3] = D; s[0] = B does not fit D and diagonal t[0][3] = 0; cell = 0
t[2][1]: p[0] = C; s[1] = B does not fit C and diagonal t[1][0] = 0; cell = 0
t[2][2]: p[1] = * after C; 0 copies: t[2][0] = 0; one more copy: s[1] = B does not fit C and up t[1][2] = 0; cell = 0
t[2][3]: p[2] = B; s[1] = B fits B and diagonal t[1][2] = 0; cell = 0
t[2][4]: p[3] = D; s[1] = B does not fit D and diagonal t[1][3] = 1; cell = 0
t[3][1]: p[0] = C; s[2] = D does not fit C and diagonal t[2][0] = 0; cell = 0
t[3][2]: p[1] = * after C; 0 copies: t[3][0] = 0; one more copy: s[2] = D does not fit C and up t[2][2] = 0; cell = 0
t[3][3]: p[2] = B; s[2] = D does not fit B and diagonal t[2][2] = 0; cell = 0
t[3][4]: p[3] = D; s[2] = D fits D and diagonal t[2][3] = 0; cell = 0
table, row i = 0..3 (letters of s), column j = 0..4 (characters of p)
      - C * B D
  -: 1 0 1 0 0
  B: 0 0 0 1 0
  B: 0 0 0 0 0
  D: 0 0 0 0 0
corner t[3][4] = 0: answer no
```

</details>

<Quiz id="q2" />

### Cost and edge cases {#lc10-cost}

The table has $n + 1$ rows and $m + 1$ columns. Every cell does a constant amount of work: one test of `fits` and one or two lookups of cells that exist already. The time is therefore $O(nm)$, and the table needs $O(nm)$ space. For our example this is $4 \times 6 = 24$ cells. The brute force, with a two-way fork at every star, takes exponential time, as the table of calls showed.

A cell uses only its own row, which holds the cell two columns to the left, and the row above. Keeping 2 rows reduces the space to $O(m)$.

These edge cases behave correctly. In the list a pattern and a text are written in quotation marks, and a pair of quotation marks with nothing between them is the empty string.

- The empty text matches the empty pattern, and it also matches `A*` and `A*B*`, because every star may take zero copies. This is the reason row 0 is computed with the same rule as the other rows.
- The pattern `A` does not match the empty text, and the empty pattern does not match the text `A`.
- A dot needs exactly one letter, so `.` matches `A` and does not match `AB`.
- The whole text must be matched: `A` does not match `AA`.
- The pattern `.*` matches any text, so it matches `AAA`, and `.*C` matches `ABC`.
- The order of the elements is kept: `A*B*C*` matches `AB`, and `B*A*` does not match `AB`.

> [!NOTE] Interview corner
> **What to say aloud.** A star belongs to the character before it, so I read `X*` as one unit. I define `t[i][j]` as whether the first `i` letters of the text match the first `j` characters of the pattern. At a star there are two choices: zero copies, which looks two columns back, or one more copy, which looks one row up in the same column when the letter fits. Row 0 is not all false, because `A*B*` matches the empty text, so I fill it with the same rule.
>
> **Follow-ups.** Keep only 2 rows to use $O(m)$ memory. Write the top-down version with a memo on the pair `(i, j)`, which has the same $O(nm)$ cost. Explain the difference from wildcard matching, where a star stands alone and takes any run. To support `+`, read `x+` as `xx*`, and to support `?` allow 0 or 1 copy of the element. A star in the first position is invalid input and has to be rejected. Real regular expression engines are automata, and this table simulates such an automaton on all positions of the pattern at once.
>
> **Classic mistakes.** Treating the star like the wildcard of the previous chapter. Reading `p[j-2]` when `j` is 1, which the rule that a pattern never starts with a star avoids. Reading `s[i-1]` when `i` is 0, which the guard `i > 0` prevents. Setting row 0 to all zeros, so that `A*B*` fails on the empty text. Matching greedily: `A*A` on the text `A` needs the star to take zero copies, so a greedy star fails. Using `t[i-1][j-1]` after a star, which lets the star take only one letter. Returning any cell of the last row instead of the corner, because the whole text has to be consumed.

<Quiz id="q3" />

## A star that looks two columns back {#lc10-close}

Matching with dots and stars uses the same grid as the other problems on two strings, with one cell for every pair of prefixes. The only new idea is the rule for the star. A star ties itself to the element in front of it, and the cell for a star has two sources: the cell two columns to the left, which stands for zero copies, and the cell above, which stands for one more copy. A plain character takes the diagonal neighbour. The answer is the corner cell, and the work is $O(nm)$ for a text of $n$ letters and a pattern of $m$ characters.

As an exercise, run the table by hand for the text `AAB` and the pattern `A*B`, and then for the text `A` and the pattern `A*A`. In the second case the star has to take zero copies, which is the choice a greedy matcher misses.

<Quiz id="q4" />

