---
title: "Hash Maps, Round 2, 7: Checking a Sudoku Board with Sets and Fixing Letter Counts Between Strings"
slug: "hash-maps-problems-7"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two problems on a sudoku board check and on turning one string into a rearrangement of another, both solved with a table indexed directly by a small key."
tags: [data-structures, algorithms, interview-problems, hash-maps, c]
series: "Data Structures and Algorithms"
series_order: 241
teaches: [lc36-valid-sudoku, lc1347-minimum-number-of-steps-to-make-two-strings-anagram]
mentions: [deletion-with-tombstones]
prerequisites: [open-addressing, hash-maps-problems-6]
merged_from: []
---

A hash set answers the question "have I seen this key" in constant time, and a hash map stores a value, such as a count, next to each key. The chapter on [hashing](/hashing) built both with chaining, and the chapter on [open addressing](/open-addressing) built them inside one array with probing. Both chapters start from the simplest table of all, the one in which the key is the index (see [direct addressing](/hashing#direct-addressing)): when the keys are digits 1 to 9 or letters a to z, no hash function and no collision handling is needed. This chapter uses that table in two forms. The first problem keeps a set of digits as the bits of a single `int`. The second keeps one signed count for each of the 26 letters.

The first problem asks whether a sudoku board contains a repeated digit. The second asks for the fewest letter replacements that turn one string into a rearrangement of another.

## Repeats on a sudoku board {#lc36}

Practise it on LeetCode: 36. Valid Sudoku.

A sudoku board has 9 rows and 9 columns of cells, and the board is also cut into nine boxes of 3 by 3 cells. Each cell holds a digit from 1 to 9 or is empty, and we write an empty cell as a dot. The board is fine when no digit appears twice in the same row, twice in the same column or twice in the same box. Only the filled cells matter, and the board does not have to be solvable. The function returns 1 for a fine board and 0 when some digit repeats.

Rows and columns are numbered from 0 to 8, and the boxes are numbered 0, 1, 2 across the top band, 3, 4, 5 across the middle band and 6, 7, 8 across the bottom band. Our first board has 14 filled cells:

``text
5 . 3 . . 7 . . .
6 . . 1 . 5 . . .
. 9 . . . . . . .
8 . . . . . 6 . .
. . . . 3 . . . 1
. . . . . . . . .
. . . . . . 2 . .
. . . 4 . . . . 5
. . . . . . . . .
``

It is fine. Our second board is the same except that the 9 in row 2, column 1 is replaced by a 5. That cell is alone in its row and its column, but it shares box 0 with the 5 in the top left corner, so the second board has a repeat.

### Brute force {#lc36-brute}

Take every filled cell and compare it with every other cell of the board. If the other cell holds the same digit and lies in the same row, the same column or the same box, the board is wrong. The helper `same_unit` makes the three position tests. For a full board this compares 81 cells with 81 cells, which is 6561 pairs, and each pair costs one digit comparison and up to three position comparisons. For a board of $n$ by $n$ cells the cost grows as $n^4$.

<details><summary>Brute force program</summary>

```c title="board_ok_brute.c"
#include <stdio.h>

/* 1 if the two cells share a row, a column or a box */
static int same_unit(int r1, int c1, int r2, int c2)
{
    return r1 == r2 || c1 == c2 ||
           (r1 / 3 == r2 / 3 && c1 / 3 == c2 / 3);
}

/* Brute force: compare every filled cell with every
   other filled cell. */
int board_ok_brute(const char *b[9])
{
    int r1, c1, r2, c2;
    for (r1 = 0; r1 < 9; r1++)
        for (c1 = 0; c1 < 9; c1++) {
            if (b[r1][c1] == '.')
                continue;
            for (r2 = 0; r2 < 9; r2++)
                for (c2 = 0; c2 < 9; c2++) {
                    if (r2 == r1 && c2 == c1)
                        continue;
                    if (b[r2][c2] != b[r1][c1])
                        continue;
                    if (same_unit(r1, c1, r2, c2))
                        return 0;
                }
        }
    return 1;
}

int main(void)
{
    const char *b1[9] = {
        "5.3..7...", "6..1.5...", ".9.......",
        "8.....6..", "....3...1", ".........",
        "......2..", "...4....5", "........."};
    const char *b2[9] = {
        "5.3..7...", "6..1.5...", ".5.......",
        "8.....6..", "....3...1", ".........",
        "......2..", "...4....5", "........."};
    printf("board 1 ok: %d\n", board_ok_brute(b1));
    printf("board 2 ok: %d\n", board_ok_brute(b2));
    return 0;
}
```

```text output-of="board_ok_brute.c"
board 1 ok: 1
board 2 ok: 0
```

</details>

### The key observation {#lc36-idea}

Every cell belongs to exactly three groups: its row, its column and its box. A digit repeats exactly when some group receives it twice. So we keep one set of digits for each group, nine row sets, nine column sets and nine box sets, which is 27 sets in all, and we walk over the 81 cells once. For a filled cell with digit $d$ we ask the three sets of its groups whether $d$ is already there. If any of them says yes, we return 0. Otherwise we put $d$ into all three sets and move on.

This finds every repeat. The first copy of a repeated digit is inserted into its group's set when its cell is visited. Whenever the second copy is visited later, that set already holds the digit, so the test fires. If the board has no repeat, no test ever fires, and the function reaches the end and returns 1.

The sets are tiny, because a set holds only digits 1 to 9. Such a set fits in one `int` in which bit $d$ means "digit $d$ is in the set". The number `1 << d` has only bit $d$ set. To ask whether $d$ is in a set we compute the AND of the set with that number, and to insert $d$ we OR it in. The only formula left is the box number. Dividing the row and the column by 3 gives the band and the stack of the box, so the box of cell $(r, c)$ is `(r / 3) * 3 + c / 3`.

### The solution in C {#lc36-code}

The arrays `row`, `col` and `box` are the 27 sets. A dot is skipped before any set is touched. For a digit character, `b[r][c] - '0'` is the digit as a number, and `bit` is the digit's own bit. Then `all` is the union of the three sets of this cell, so `all & bit` is nonzero exactly when the digit is already present in the row, the column or the box.

```c id="lc36-core"
int board_ok(const char *b[9])
{
    int row[9] = {0}, col[9] = {0}, box[9] = {0};
    int r, c, k, bit, all;
    for (r = 0; r < 9; r++)
        for (c = 0; c < 9; c++) {
            if (b[r][c] == '.')
                continue;
            bit = 1 << (b[r][c] - '0');
            k = (r / 3) * 3 + c / 3;
            all = row[r] | col[c] | box[k];
            if (all & bit)
                return 0;
            row[r] |= bit;
            col[c] |= bit;
            box[k] |= bit;
        }
    return 1;
}
```

<details><summary>Full program</summary>

```c title="board_ok.c"
#include <stdio.h>

/* b is a 9 by 9 board of digits '1'..'9'; '.' marks an
   empty cell. 1 if no digit repeats in any row, any
   column or any 3 by 3 box. row[r], col[c] and box[k]
   are sets of digits kept as bits: bit d means digit d
   is already there. */
int board_ok(const char *b[9])
{
    int row[9] = {0}, col[9] = {0}, box[9] = {0};
    int r, c, k, bit, all;
    for (r = 0; r < 9; r++)
        for (c = 0; c < 9; c++) {
            if (b[r][c] == '.')
                continue;
            bit = 1 << (b[r][c] - '0');
            k = (r / 3) * 3 + c / 3;
            all = row[r] | col[c] | box[k];
            if (all & bit)
                return 0;
            row[r] |= bit;
            col[c] |= bit;
            box[k] |= bit;
        }
    return 1;
}

int main(void)
{
    const char *b1[9] = {
        "5.3..7...", "6..1.5...", ".9.......",
        "8.....6..", "....3...1", ".........",
        "......2..", "...4....5", "........."};
    const char *b2[9] = {
        "5.3..7...", "6..1.5...", ".5.......",
        "8.....6..", "....3...1", ".........",
        "......2..", "...4....5", "........."};
    printf("board 1 ok: %d\n", board_ok(b1));
    printf("board 2 ok: %d\n", board_ok(b2));
    return 0;
}
```

</details>

```text id="lc36-out" output-of="board_ok.c"
board 1 ok: 1
board 2 ok: 0
```

<SeeLink src="verify/see/board_ok.c" output="lc36-out" label="Step through this in See" />

### Trace on our example {#lc36-trace}

The trace lists, for each filled cell of board 1 in the order the loop meets them, the row `r`, the column `c`, the digit `d` and the box number. The three sets are printed as they are before the cell is handled.

Step 1 is the 5 at row 0, column 0 in box 0. All sets are empty, so the 5 is added to the row set, the column set and the box set. Step 2 is the 3 at row 0, column 2. The row set of row 0 is now `{5}` and the box set of box 0 is `{5}`, neither contains 3, and the column set of column 2 is empty, so the 3 goes into all three. Step 3 is the 7 at row 0, column 5, which lies in box 1, so its box set is empty and only the row set `{3 5}` is nonempty. In step 4 the 6 at row 1, column 0 meets the column set `{5}` and the box set `{3 5}`, which belong to the cells above it, and neither contains 6.

Step 6 deserves a second look. The 5 at row 1, column 5 is a digit that was seen before, but the first 5 sits in row 0, column 0 and box 0. Row 1 holds `{1 6}`, column 5 holds `{7}` and box 1 holds `{1 7}`, so none of the three groups of this cell has a 5. A digit may appear in many groups, and a repeat counts only inside one group. In step 7 the 9 at row 2, column 1 meets the box set `{3 5 6}` of box 0, which has no 9, so it is added. The other 7 cells are handled in the same way, and after step 14 the function returns 1.

For board 2 the first six steps are the same. In step 7 the digit at row 2, column 1 is a 5, and box 0 already holds `{3 5 6}`. The AND finds bit 5 set, the function returns 0, and the remaining cells are never looked at. In `bit` terms, the 5 is the number 32, because $2^5 = 32$, and that bit was put into the box set of box 0 in step 1.

<details><summary>Trace of the run</summary>

```text id="lc36-trace" output-of="board_ok_trace.c"
board 1
step r c d box  row set     col set     box set     action
   1 0 0 5  0  {}          {}          {}          add 5 to all three
   2 0 2 3  0  {5}         {}          {5}         add 3 to all three
   3 0 5 7  1  {3 5}       {}          {}          add 7 to all three
   4 1 0 6  0  {}          {5}         {3 5}       add 6 to all three
   5 1 3 1  1  {6}         {}          {7}         add 1 to all three
   6 1 5 5  1  {1 6}       {7}         {1 7}       add 5 to all three
   7 2 1 9  0  {}          {}          {3 5 6}     add 9 to all three
   8 3 0 8  3  {}          {5 6}       {}          add 8 to all three
   9 3 6 6  5  {8}         {}          {}          add 6 to all three
  10 4 4 3  4  {}          {}          {}          add 3 to all three
  11 4 8 1  5  {3}         {}          {6}         add 1 to all three
  12 6 6 2  8  {}          {6}         {}          add 2 to all three
  13 7 3 4  7  {}          {1}         {}          add 4 to all three
  14 7 8 5  8  {4}         {1}         {2}         add 5 to all three
every filled cell placed, answer 1
board 1 ok: 1
board 2
step r c d box  row set     col set     box set     action
   1 0 0 5  0  {}          {}          {}          add 5 to all three
   2 0 2 3  0  {5}         {}          {5}         add 3 to all three
   3 0 5 7  1  {3 5}       {}          {}          add 7 to all three
   4 1 0 6  0  {}          {5}         {3 5}       add 6 to all three
   5 1 3 1  1  {6}         {}          {7}         add 1 to all three
   6 1 5 5  1  {1 6}       {7}         {1 7}       add 5 to all three
   7 2 1 5  0  {}          {}          {3 5 6}     5 already in the box, answer 0
board 2 ok: 0
```

</details>

### Cost and edge cases {#lc36-cost}

The loop visits 81 cells once. A filled cell costs one OR of three ints, one AND and three insertions with OR, which is about 6 operations, so the whole check takes about $6 \times 81 = 486$ operations, against 6561 cell pairs for the brute force. The extra memory is 27 ints. For an $n$ by $n$ board with boxes of side $\sqrt{n}$ the same code works with $n$ digits per set. It takes $O(n^2)$ time, because there are $n^2$ cells, against $O(n^4)$ for the brute force, and $n$ sets for each kind of group, each of $n$ bits. For 9 by 9 both costs are constants, and the difference between 486 and 6561 is the difference between looking at each cell once and comparing everything with everything.

Edge cases:

- Empty board: no cell is touched, so the answer is 1. A fine board does not have to be solvable.
- A repeat in a row only, for example two 1s in row 0, is caught by the row set. Two 7s in column 4 are caught by the column set. Two 8s at row 3, column 3 and row 5, column 5 lie in different rows and different columns and are caught only by the box set of box 4. A version that forgets the boxes accepts this board.
- The digit 9 placed nine times, once in every row, every column and every box, is fine, because the sets belong to groups and not to the whole board.
- A full board whose only repeat is in the very last cell, row 8, column 8, needs the loop to run to the end.
- A dot must be skipped before the digit is computed, since `'.' - '0'` is not a digit. Forgetting the `- '0'` makes the bit number 49 or more for a digit character, which does not fit in an `int`.

> [!NOTE] Interview corner
> **What to say aloud.** "Every cell is in three groups, its row, its column and its box. I keep one set of digits per group, 27 sets, and make one pass over the cells. A set of digits 1 to 9 fits in one int, where bit $d$ means digit $d$ is present; I test with AND and insert with OR. The box number is `(r / 3) * 3 + c / 3`."
>
> **Usual follow-ups.** Memory: 27 ints here, or three tables of 9 by 9 flags, which is 243 bytes. An $n$ by $n$ board with boxes of side $\sqrt{n}$: the same code, $O(n^2)$ time. Returning which group fails, as "row 2", "column 5" or "box 0", by testing the three sets one at a time. Whether a fine board is always solvable: it is not, since two empty cells of one row can each be left with the same single candidate.
>
> **Classic mistakes.** Writing the box number as `r / 3 + c / 3`, which gives the same number to boxes 1 and 3. Checking rows and columns and forgetting the boxes. Using the character code as the bit number without subtracting `'0'`, or treating the dot as a digit.

<Quiz id="q1" />

<Quiz id="q2" />

<Quiz id="q3" />

## Fewest changes to match letters {#lc1347}

Practise it on LeetCode: 1347. Minimum Number of Steps to Make Two Strings Anagram.

Two strings `s` and `t` have the same length $n$ and contain small letters only. One step replaces one letter of `t` by any letter. What is the fewest number of steps after which `t` is a rearrangement of `s`, meaning that it has the same letters with the same counts in any order?

Our example is `s` = papaya and `t` = banana, with $n = 6$. The string `s` has the letters p, p, a, a, a, y and `t` has b, a, a, a, n, n. The three a's match, so `t` must turn its b, n and n into p, p and y. That takes 3 steps, and the result can be papaya itself or any other order of those letters. A second example is `s` = listen and `t` = silent. They already hold the same letters, so the answer is 0.

### Brute force {#lc1347-brute}

Cross out letters. For every letter of `s`, look through a copy of `t` for an equal letter that is not crossed out yet, and cross it out. A letter of `s` that finds no partner has to be produced by a replacement, so it adds one step. On papaya and banana the first p finds no partner, the first a crosses out an a, the second p finds none, the second a crosses out another a, the y finds none and the last a crosses out the last a, which gives 3 steps. For each of the $n$ letters of `s` the scan looks through up to $n$ letters of `t`, so the cost is $O(n^2)$. For $n = 6$ that is at most 36 comparisons, and for $n = 50{,}000$ it would be $2.5 \times 10^9$.

<details><summary>Brute force program</summary>

```c title="fix_letters_brute.c"
#include <stdio.h>
#include <string.h>

/* Brute force: for every letter of s look for a letter
   of t that is equal and not yet crossed out; the
   letters of s left without a partner must be made by
   replacing letters of t. */
int fix_letters_brute(const char s[], const char t[])
{
    int n = (int)strlen(s), i, j, steps = 0;
    char u[100];
    strcpy(u, t);
    for (i = 0; i < n; i++) {
        for (j = 0; j < n; j++)
            if (u[j] == s[i]) {
                u[j] = '*';    /* crossed out */
                break;
            }
        if (j == n)
            steps++;
    }
    return steps;
}

int main(void)
{
    printf("papaya from banana: %d\n",
           fix_letters_brute("papaya", "banana"));
    printf("listen from silent: %d\n",
           fix_letters_brute("listen", "silent"));
    return 0;
}
```

```text output-of="fix_letters_brute.c"
papaya from banana: 3
listen from silent: 0
```

</details>

### The key observation {#lc1347-idea}

The positions of the letters do not matter, only the counts. Count every letter of `s` with plus one and every letter of `t` with minus one, so that `cnt[x]` is how many more copies of letter `x` the string `s` has than `t`. A letter with a positive count is missing from `t`, and a letter with a negative count is in surplus in `t`. The two strings have equal length, so the total of the surplus equals the total of the deficit.

One replacement removes one surplus letter and creates one missing letter, so it reduces the total deficit by at most 1. Fewer steps than the total deficit cannot work. The total deficit is also enough, because each step can replace a surplus letter by a missing letter, and surplus and deficit are used up together. The answer is therefore the sum of the positive counts. Equivalently it is $n$ minus the number of letters that already match, which is the sum over all letters of the smaller of the two counts.

### The solution in C {#lc1347-code}

The 26 counters form a table indexed by the letter, so `s[i] - 'a'` is the index of a letter, 0 for a and 25 for z. One loop walks over both strings at the same time, adding to the counter of `s[i]` and subtracting from the counter of `t[i]`. The strings have the same length, so the end of `s` is also the end of `t`. A second loop adds up the positive counters. The program below is complete.

```c title="fix_letters.c"
#include <stdio.h>

/* s and t have the same length and small letters only.
   One step replaces 1 letter of t by any letter. Returns
   the fewest steps after which t is a rearrangement of
   s. cnt[x] = how many more x s has than t. */
int fix_letters(const char s[], const char t[])
{
    int cnt[26] = {0}, i, steps = 0;
    for (i = 0; s[i] != '\0'; i++) {
        cnt[s[i] - 'a']++;
        cnt[t[i] - 'a']--;
    }
    for (i = 0; i < 26; i++)
        if (cnt[i] > 0)
            steps += cnt[i];
    return steps;
}

int main(void)
{
    printf("papaya from banana: %d\n",
           fix_letters("papaya", "banana"));
    printf("listen from silent: %d\n",
           fix_letters("listen", "silent"));
    return 0;
}
```

```text id="lc1347-out" output-of="fix_letters.c"
papaya from banana: 3
listen from silent: 0
```

<SeeLink src="verify/see/fix_letters.c" output="lc1347-out" label="Step through this in See" />

### Trace on our example {#lc1347-trace}

The trace prints the letters that have a nonzero count after each step. In step 1 the letters are p and b, so p becomes 1 and b becomes $-1$. In step 2 both strings have an a, and the plus one and the minus one cancel, so the counts do not change. Step 3 adds the p of `s` and removes the n of `t`, which gives p 2 and n $-1$. Step 4 is another a against an a. Step 5 adds the y and removes another n, so the counts are y 1 and n $-2$, and step 6 is the last a against an a. At the end p has 2 and y has 1, which are the letters `t` still needs, and their sum is 3. The negative counts, b with $-1$ and n with $-2$, also add up to 3 in absolute value, which is the surplus of `t`.

<details><summary>Trace of the run</summary>

```text id="lc1347-trace" output-of="fix_letters_trace.c"
s = papaya, t = banana
step i s[i] t[i]  nonzero counts after the step
   1 0   p    b   b -1, p 1
   2 1   a    a   b -1, p 1
   3 2   p    n   b -1, n -1, p 2
   4 3   a    a   b -1, n -1, p 2
   5 4   y    n   b -1, n -2, p 2, y 1
   6 5   a    a   b -1, n -2, p 2, y 1
positive counts, letters t still needs: p 2 y 1
steps 3
```

</details>

### Cost and edge cases {#lc1347-cost}

The first loop runs $n$ times with two counter updates each, and the second loop reads 26 counters, so the time is $O(n + 26) = O(n)$ and the extra space is 26 ints. For $n = 50{,}000$ that is about $10^5$ operations, against $2.5 \times 10^9$ for the crossing out method.

Edge cases:

- Empty strings: both loops do nothing useful and the answer is 0.
- One letter: a from b needs 1 step, and a from a needs 0.
- Nothing in common, as in aaaa from bbbb: every letter changes, so the answer is $n$, which is 4 here.
- A surplus of copies: for abc from ccc the counts are a 1, b 1 and c $-2$, so the answer is 2. Adding the absolute values of all counts would give 4, which is twice the answer.
- A rearrangement with repeated letters, such as abcabc from cbacba, gives 0, even though many positions differ.
- Half the letters wrong in an alternating pattern, such as a string of twenty z's against a string that alternates a and z, needs 10 steps.
- Strings of different lengths are another problem. Replacements alone can never make the lengths equal.

> [!NOTE] Interview corner
> **What to say aloud.** "Positions do not matter, only counts. I add one for every letter of `s` and subtract one for every letter of `t`, in one pass. The lengths are equal, so the surplus in `t` equals the deficit, each replacement fixes one letter of the deficit, and the answer is the sum of the positive counts. It is linear time with 26 counters."
>
> **Usual follow-ups.** Different lengths, where replacements are not enough and deletions or insertions enter the count. Uppercase letters, digits or Unicode, which need a hash map from character to count in place of the 26 cells. Why $n$ minus the sum of the smaller counts gives the same number, since each smaller count is a group of letters that already match. Printing one possible result string, by replacing each surplus letter of `t` with a missing one.
>
> **Classic mistakes.** Adding the absolute values of all the counts, which doubles the answer. Counting the positions where `s[i]` differs from `t[i]`, which ignores that `t` may be rearranged. Counting `t` with plus in place of minus.

<Quiz id="q4" />

<Quiz id="q5" />

## Two small tables, two kinds of counting {#tables}

Both problems rest on the same fact: when the keys are a handful of small values, the table is an array indexed by the key, with no hash function and no collisions. The sudoku check packs a yes-or-no value for each of nine digits into the bits of one `int`, so one table of 27 ints holds all 27 sets. The letter problem keeps an integer for each of 26 letters and lets it go negative, so a single table records both what is missing and what is in surplus. The cost of each is one pass over the input.

As a last exercise, change the board check to a 16 by 16 board with boxes of 4 by 4 and digits 1 to 16, and decide whether each set still fits in one `int`. Then extend the letter problem so that it also prints one string that `t` can become.
