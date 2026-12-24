---
title: "DP Strings and Sequences, Round 2, 6: Wildcard Matching"
slug: "dp-strings-and-sequences-problems-6"
date: "2026-12-24"
updated: "2026-12-24"
description: "Decide whether a pattern with ? and * matches a whole text. A table over prefixes of the text and the pattern answers it quickly, where plain recursion repeats the same work again and again."
tags: [data-structures, algorithms, interview-problems, dp-strings-and-sequences, c]
series: "Data Structures and Algorithms"
series_order: 338
teaches: [lc44-wildcard-matching]
mentions: [zero-one-knapsack, unbounded-knapsack, longest-common-subsequence, edit-distance]
prerequisites: [dynamic-programming-patterns, dp-strings-and-sequences-problems-5]
merged_from: []
---

Many string problems share one shape: a table whose cell (i, j) answers a question about the first i letters of one string and the first j letters of another, as in [longest common subsequence](/dynamic-programming-patterns#lcs) and [edit distance](/dynamic-programming-patterns#edit-distance). [The previous chapter](/dp-strings-and-sequences-problems-5#lc115) filled such a table with counts. This chapter fills it with yes and no answers, to decide whether a pattern that contains wildcard marks matches a text. There is one problem, wildcard matching.

## Matching with ? and * {#lc44}

Practise it on LeetCode: 44. Wildcard Matching.

A text s and a pattern p are both strings of lowercase letters, except that the pattern may also contain two special marks. The mark `?` stands for exactly one letter, any letter. The mark `*` stands for any run of letters, including an empty run. The pattern has to match the whole text, not only a piece of it, and the answer is yes or no.

Our example text is abcab, which has 5 letters, and our first pattern is a*?b, which has 4 characters. The answer is yes, because the pattern can be laid over the text like this: the letter a matches the first a, the star takes the two letters bc, the question mark takes the second a, and the letter b matches the last b. The second pattern, a*c, gives no. The star can absorb any middle part of the text, but the pattern ends in c and the text ends in b, so the last characters can never be paired.

### Brute force {#lc44-brute}

The direct method is a recursion on two positions, one in the text and one in the pattern. When the pattern is used up, the text must be used up as well. When the pattern starts with a letter or a `?`, that character has to fit the next letter of the text, and both positions move on by one. When the pattern starts with a `*`, there are two choices: the star matches nothing, so the pattern moves on and the text stays, or the star eats one letter of the text and stays in place for the next round.

The recursion has no memory. Two different choices of what the earlier stars ate can lead to the same pair of positions, and then everything after that pair is worked out twice. Every star doubles the number of routes to explore, so the number of calls grows exponentially with the number of stars. A text made of many letters a followed by one b, matched against a pattern like `*a*a*a*a*a*a*c`, shows the worst of it. The final c can never be matched, but the recursion finds that out only after it has tried every way of sharing the letters a among the stars.

The number of different pairs of positions is small. A text of n letters and a pattern of m characters give only `(n + 1)` times `(m + 1)` pairs, so remembering the answer for each pair removes all the repetition.

<details><summary>Brute force program</summary>

```c title="wildcard_brute.c"
#include <stdio.h>

/* Brute force: plain recursion on the two strings.
   A '*' either matches nothing (move on in p) or
   eats one letter of s and stays. No memory, so the
   same (s, p) pair is tried again and again. */
static int go(const char *s, const char *p)
{
    if (*p == '\0')
        return *s == '\0';
    if (*p == '*')
        return go(s, p + 1)
            || (*s != '\0' && go(s + 1, p));
    if (*s != '\0' && (*p == '?' || *p == *s))
        return go(s + 1, p + 1);
    return 0;
}

int wildcard_brute(const char *s, const char *p)
{
    return go(s, p);
}

int main(void)
{
    printf("a*?b matches abcab: %s\n",
           wildcard_brute("abcab", "a*?b") ? "yes" : "no");
    printf("a*c matches abcab: %s\n",
           wildcard_brute("abcab", "a*c") ? "yes" : "no");
    return 0;
}
```

```text output-of="wildcard_brute.c"
a*?b matches abcab: yes
a*c matches abcab: no
```

</details>

<Quiz id="q1" />

### The key observation {#lc44-idea}

Let `ok[i][j]` be `1` when the first i letters of the text match the first j characters of the pattern completely, and `0` otherwise. The answer to the problem is `ok[n][m]`. To fill a cell, look at the last character of the pattern prefix, which is `p[j - 1]`, and split into three cases.

1. If `p[j - 1]` is a letter, the last letter of the text prefix, `s[i - 1]`, must be the same letter, and everything before them must match. That is the diagonal cell `ok[i - 1][j - 1]`. If the letters differ, the cell is `0`.
2. If `p[j - 1]` is `?`, it matches any one letter, so `s[i - 1]` is accepted and the cell copies the diagonal cell `ok[i - 1][j - 1]`.
3. If `p[j - 1]` is `*`, there are two exits. The star matches nothing, and then the prefix without the star must already match: that is the cell to the left, `ok[i][j - 1]`. Or the star eats the last letter of the text prefix and stays available for earlier letters: that is the cell above, `ok[i - 1][j]`. The cell is `1` when either exit is `1`.

The first row and the first column need their own values. The empty text prefix with the empty pattern prefix matches, so `ok[0][0]` = `1`. A non-empty text can never match an empty pattern, so `ok[i][0]` = `0` for i above `0`. For the empty text and a non-empty pattern prefix, only a prefix made entirely of stars can match, because a star may be empty. So `ok[0][j]` is `1` exactly when `p[j - 1]` is a star and `ok[0][j - 1]` is `1`.

<Quiz id="q2" />

### The solution in C {#lc44-code}

The program is a direct translation of those cases. The table is a fixed array of ints with room for texts and patterns of up to 64 characters each. The first block sets up the table and fills row `0`.

```c id="lc44-core"
/* Does pattern p match the whole text s? '?' stands
   for any one letter and '*' for any run of letters,
   even none. ok[i][j] = 1 when the first i letters
   of s match the first j letters of p. */
int wildcard(const char *s, const char *p)
{
    int ok[MAXN + 1][MAXM + 1];
    int n = (int)strlen(s), m = (int)strlen(p), i, j;
    ok[0][0] = 1;
    for (j = 1; j <= m; j++)
        ok[0][j] = p[j - 1] == '*' && ok[0][j - 1];
```

The second block fills the remaining rows one by one and returns the corner cell. Each row starts with a `0` in column `0`. A star cell is the OR of the left cell and the upper cell, a letter or `?` cell takes the diagonal cell, and two different letters give `0`. Reading `p[j - 1]` and `s[i - 1]` with the minus one is deliberate: row i of the table describes i letters, and the last of them sits at index i - `1`.

```c id="lc44-core2"
    for (i = 1; i <= n; i++) {
        ok[i][0] = 0;
        for (j = 1; j <= m; j++) {
            if (p[j - 1] == '*')
                ok[i][j] = ok[i][j - 1]
                    || ok[i - 1][j];
            else if (p[j - 1] == '?'
                     || p[j - 1] == s[i - 1])
                ok[i][j] = ok[i - 1][j - 1];
            else
                ok[i][j] = 0;
        }
    }
    return ok[n][m];
}
```

<details><summary>Full program</summary>

```c title="wildcard.c"
#include <stdio.h>
#include <string.h>

#define MAXN 64
#define MAXM 64

/* Does pattern p match the whole text s? '?' stands
   for any one letter and '*' for any run of letters,
   even none. ok[i][j] = 1 when the first i letters
   of s match the first j letters of p. */
int wildcard(const char *s, const char *p)
{
    int ok[MAXN + 1][MAXM + 1];
    int n = (int)strlen(s), m = (int)strlen(p), i, j;
    ok[0][0] = 1;
    for (j = 1; j <= m; j++)
        ok[0][j] = p[j - 1] == '*' && ok[0][j - 1];
    for (i = 1; i <= n; i++) {
        ok[i][0] = 0;
        for (j = 1; j <= m; j++) {
            if (p[j - 1] == '*')
                ok[i][j] = ok[i][j - 1]
                    || ok[i - 1][j];
            else if (p[j - 1] == '?'
                     || p[j - 1] == s[i - 1])
                ok[i][j] = ok[i - 1][j - 1];
            else
                ok[i][j] = 0;
        }
    }
    return ok[n][m];
}

int main(void)
{
    printf("a*?b matches abcab: %s\n",
           wildcard("abcab", "a*?b") ? "yes" : "no");
    printf("a*c matches abcab: %s\n",
           wildcard("abcab", "a*c") ? "yes" : "no");
    return 0;
}
```

</details>

```text id="lc44-out" output-of="wildcard.c"
a*?b matches abcab: yes
a*c matches abcab: no
```

<SeeLink src="verify/see/wildcard.c" output="lc44-out" label="Step through this in See" />

### Trace on our example {#lc44-trace}

The trace has one row of the table per text letter. Row `0`, for the empty text, is `1 0 0 0 0`. Only `ok[0][0]` is `1`, because the pattern a*?b starts with a letter and no pattern prefix after that is made only of stars.

Row `1` is for the letter a. The pattern letter a matches it, so `ok[1][1]` copies the diagonal cell `ok[0][0]` and is `1`. For the star in column 2 the left cell is `1`, so `ok[1][2]` is `1` as well: the pattern a* matches the text a, with the star empty. The question mark in column 3 takes the diagonal cell `ok[0][2]`, which is `0`, and the last pattern letter b is different from a, so row `1` is `0 1 1 0 0`.

Row 2 is for the letter b and comes out as `0 0 1 1 0`. Column `1` is `0` because a differs from b. The star in column 2 takes the upper cell, which is `1`, because the star can eat the b. The question mark in column 3 takes the diagonal cell `ok[1][2]` = `1`, so a*? matches ab. Column 4 asks for a b to match, but the diagonal cell `ok[1][3]` is `0`.

Rows 3 and 4 are for the letters c and a, and both are `0 0 1 1 0`. In each of them the star keeps eating a letter by copying the upper cell, and the question mark takes the diagonal cell from a star that has just eaten. In row 4 the pattern letter a equals the text letter a, but its diagonal cell `ok[3][0]` is `0`, so column `1` stays `0`. Column 4 stays `0` because the text letter a is different from b.

Row 5 is for the last letter b and is `0 0 1 1 1`. Now the letter b of the pattern equals the text letter b, and the diagonal cell `ok[4][3]` is `1`, so the corner cell `ok[5][4]` is `1`. The answer is yes.

To see why, walk back from the corner. The diagonal step to `ok[4][3]` pairs the two letters b. The diagonal step to `ok[3][2]` pairs the question mark with the second a. Then two steps up, to `ok[2][2]` and `ok[1][2]`, mean that the star ate the letters c and b. A step left to `ok[1][1]` and a diagonal step to `ok[0][0]` pair the first a with the pattern letter a. Read forward, this is the match described at the start: a, then the star takes bc, then ? takes a, then b.

<details><summary>Trace of the run</summary>

```text id="lc44-trace" output-of="wildcard_trace.c"
s = abcab (n = 5), p = a*?b (m = 4)
row 0 (empty prefix of s): ok[0][0] = 1
  j = 1, p[0] = a: not a star, nothing to match it, ok[0][1] = 0
  j = 2, p[1] = *: a star can match nothing, copy the left cell, ok[0][2] = 0
  j = 3, p[2] = ?: not a star, nothing to match it, ok[0][3] = 0
  j = 4, p[3] = b: not a star, nothing to match it, ok[0][4] = 0
row 1, s[0] = a, ok[1][0] = 0 (empty pattern, letters left)
  j = 1, p[0] = a matches a: diagonal 1, ok[1][1] = 1
  j = 2, p[1] = *: left 1 or up 0, ok[1][2] = 1
  j = 3, p[2] = ? matches a: diagonal 0, ok[1][3] = 0
  j = 4, p[3] = b is not a: ok[1][4] = 0
  row 1: 0 1 1 0 0
row 2, s[1] = b, ok[2][0] = 0 (empty pattern, letters left)
  j = 1, p[0] = a is not b: ok[2][1] = 0
  j = 2, p[1] = *: left 0 or up 1, ok[2][2] = 1
  j = 3, p[2] = ? matches b: diagonal 1, ok[2][3] = 1
  j = 4, p[3] = b matches b: diagonal 0, ok[2][4] = 0
  row 2: 0 0 1 1 0
row 3, s[2] = c, ok[3][0] = 0 (empty pattern, letters left)
  j = 1, p[0] = a is not c: ok[3][1] = 0
  j = 2, p[1] = *: left 0 or up 1, ok[3][2] = 1
  j = 3, p[2] = ? matches c: diagonal 1, ok[3][3] = 1
  j = 4, p[3] = b is not c: ok[3][4] = 0
  row 3: 0 0 1 1 0
row 4, s[3] = a, ok[4][0] = 0 (empty pattern, letters left)
  j = 1, p[0] = a matches a: diagonal 0, ok[4][1] = 0
  j = 2, p[1] = *: left 0 or up 1, ok[4][2] = 1
  j = 3, p[2] = ? matches a: diagonal 1, ok[4][3] = 1
  j = 4, p[3] = b is not a: ok[4][4] = 0
  row 4: 0 0 1 1 0
row 5, s[4] = b, ok[5][0] = 0 (empty pattern, letters left)
  j = 1, p[0] = a is not b: ok[5][1] = 0
  j = 2, p[1] = *: left 0 or up 1, ok[5][2] = 1
  j = 3, p[2] = ? matches b: diagonal 1, ok[5][3] = 1
  j = 4, p[3] = b matches b: diagonal 1, ok[5][4] = 1
  row 5: 0 0 1 1 1
answer yes
```

</details>

<Quiz id="q3" />

### Cost and edge cases {#lc44-cost}

The table has `(n + 1)` rows and `(m + 1)` columns, and each cell is computed with one comparison and one OR from three neighbours. The time is therefore proportional to n times m, and so is the memory. For our example the table has 6 rows and 5 columns, 30 cells. A text of 2000 letters and a pattern of 2000 characters give about 4 million cells, which is quick, while the plain recursion would be hopeless on a pattern with many stars. Each cell reads only the left cell, the upper cell and the diagonal cell, so a single row would be enough when only the yes or no answer is needed, but the full table keeps the walk back through the cells available.

The edge cases all follow from the base values. An empty text against an empty pattern is yes, since `ok[0][0]` is `1`. An empty text against `*` is yes, because the star may be empty, and against `?` it is no, because the question mark needs a letter. A non-empty text against an empty pattern is no. A pattern like `***` matches every text, because several stars in a row behave like one. A star at the end of the pattern is free, and a star at the start can eat any beginning. The pattern `*a` against abc is no, since the pattern has to match the whole text and the last letter c is not a.

> [!NOTE] Interview corner
> **Say aloud.** The plain recursion branches twice at every star and repeats pairs of positions, so it is exponential. The state is `ok[i][j]`, the first i letters of the text against the first j characters of the pattern. A letter or `?` takes the diagonal cell. A star is the OR of the left cell, where it matches nothing, and the upper cell, where it eats one more letter. Row `0` is `1` only while the pattern prefix is all stars, and column `0` is `0` below the corner. The time and the space are proportional to n times m.
>
> **Follow-ups.**
> - Use less memory. One row is enough, because each cell reads only the current row and the row above.
> - A greedy method with two pointers needs only constant extra space. It walks through the text and the pattern together, remembers the position of the last star and the text position where that star started, and when a mismatch occurs it goes back to the last star and lets it eat one more letter. Only the last star ever needs this retry, because an earlier star can always take less and leave more for a later one.
> - Print one matching. Walk back through the table as in the trace.
> - Count the matchings. Add the two exits of a star instead of taking their OR, as in the [previous chapter](/dp-strings-and-sequences-problems-5#lc115).
>
> **Classic mistakes.**
> - Leaving row `0` as all zeros. Then the text abc against the pattern `*abc` wrongly gives no, because the leading star must be able to match the empty text.
> - Treating `*` as at least one letter.
> - Returning any cell of the last row. The pattern has to match the whole text, so the answer is the corner cell only.
> - Mixing up the left and upper cells for a star.
> - Reading `p[j]` and `s[i]` where the table needs `p[j - 1]` and `s[i - 1]`.

## Wildcard matching in one table {#lc44-summary}

Wildcard matching is solved by a table whose cell `ok[i][j]` says whether the first i letters of the text match the first j characters of the pattern. A letter or `?` copies the diagonal cell when the characters fit. A star takes the left cell or the upper cell. Row `0` is `1` only for patterns made of stars, and column `0` is `0` below the corner. The recursion without memory is exponential in the number of stars and the table needs time and space proportional to the product of the two lengths, with a two-pointer greedy method as the constant-space follow-up.

<Quiz id="q4" />

<Quiz id="q5" />
