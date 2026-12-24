---
title: "Backtracking, Round 2, 7: Word Path in a Grid and Four Equal Sides from Sticks"
slug: "backtracking-problems-7"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two backtracking problems whose answer is yes or no: finding a word in a grid of letters, and laying all the sticks as the four sides of a square. Both stop at the first success and undo every choice that fails."
tags: [data-structures, algorithms, interview-problems, backtracking, c]
series: "Data Structures and Algorithms"
series_order: 323
teaches: [lc79-word-search, lc473-matchsticks-to-square]
mentions: [word-search-grid]
prerequisites: [backtracking, advanced-dynamic-programming, backtracking-problems-6]
merged_from: []
---

Backtracking builds an answer one choice at a time. The search chooses, explores everything that can follow, and unchooses when the branch fails, as described in [choose, explore, unchoose](/backtracking#choose-explore-unchoose). The [previous chapter](/backtracking-problems-6) cut strings into pieces and listed every valid way. Here both problems ask only whether an answer exists, so the search can stop at the first success and hand a 1 back through all the calls that are waiting.

The undo step needs care in these two problems. A letter is put back in the grid and a stick is taken off a side, because the next branch will try the same cell or the same side again. The chapter first finds a word hidden in a grid of letters, then decides whether a set of sticks can be laid as the four equal sides of a square.

## A word hidden in a letter grid {#lc79}

Practise it on LeetCode: 79. Word Search.

A rectangle of capital letters and a word are given. The word is hidden in the grid if it can be read letter by letter along a path that starts at any cell and moves each time to the cell directly above, below, left or right. Diagonal moves are not allowed, and one reading may use each cell at most once. The answer is found or not found.

Our grid has three rows and four columns:

```text
T T E N
E A A N
N A R R
```

The word TEAR is found. Start at the second T of the top row, step right to the E, down to the A below it, and down again to the R. The word TEARS is not found, because the grid has no S at all. The word NANA is less obvious, since N and A both appear several times. The N at the end of the top row has no A beside it. The N below it has an A to its left, but the other neighbours of that A are E, R and A, so no unused N is left. The N in the bottom-left corner has the A to its right, and that A touches only A, R and the N already used.

### Brute force {#lc79-brute}

The direct method writes down every path of the right length that never repeats a cell, starting from every cell, and compares its letters with the word at the end. A path has four choices for its first step and at most three for each later one, because the cell it came from is already on the path. For our grid and a four-letter word that is at most 12 starts, times 4, times 3, times 3, which is 432 paths. The numbers grow quickly with the length. On a grid of 6 by 6 cells and a word of 10 letters the same count is $36 \cdot 4 \cdot 3^8 = 944{,}784$ paths. The brute force also keeps extending a path after its first letter is already wrong.

<details><summary>Brute force program</summary>

```c title="word_search_brute.c"
#include <stdio.h>
#include <string.h>

#define MAXC 8

/* Writes down every path of len cells that starts at (r, c)
   and never uses a cell twice, and compares the letters of
   the path with the word only when the path is complete. */
static int all_paths(char g[][MAXC], int rows,
                     int cols, int r, int c,
                     int depth, int len,
                     int used[][MAXC], char buf[],
                     const char *w)
{
    static const int dr[4] = {1, -1, 0, 0};
    static const int dc[4] = {0, 0, 1, -1};
    int d, nr, nc, found = 0;
    used[r][c] = 1;
    buf[depth] = g[r][c];
    if (depth + 1 == len) {
        buf[len] = '\0';
        found = strcmp(buf, w) == 0;
    }
    for (d = 0; d < 4 && !found; d++) {
        nr = r + dr[d];
        nc = c + dc[d];
        if (depth + 1 == len || nr < 0 || nr >= rows
            || nc < 0 || nc >= cols || used[nr][nc])
            continue;
        found = all_paths(g, rows, cols, nr, nc,
                          depth + 1, len,
                          used, buf, w);
    }
    used[r][c] = 0;
    return found;
}

int word_search_brute(char g[][MAXC], int rows,
                      int cols, const char *w)
{
    int used[MAXC][MAXC] = {{0}}, r, c;
    int len = (int)strlen(w);
    char buf[64];
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            if (all_paths(g, rows, cols, r, c, 0,
                          len, used, buf, w))
                return 1;
    return 0;
}

int main(void)
{
    char g[3][MAXC] = {"TTEN", "EAAN", "NARR"};
    printf("TEAR: %s\n", word_search_brute(g, 3, 4, "TEAR") ? "found" : "not found");
    printf("TEARS: %s\n", word_search_brute(g, 3, 4, "TEARS") ? "found" : "not found");
    printf("NANA: %s\n", word_search_brute(g, 3, 4, "NANA") ? "found" : "not found");
    return 0;
}
```

```text output-of="word_search_brute.c"
TEAR: found
TEARS: not found
NANA: not found
```

</details>

### The key observation {#lc79-idea}

The word itself says which letter is needed at every step, so no path has to be explored blindly. At a cell the search asks two questions. Is the cell inside the grid? Does its letter equal the letter the word needs now? If either answer is no, this branch ends at once. If both are yes and the letter was the last one of the word, the word is found. Otherwise the search marks the cell as used, tries the four neighbours with the rest of the word, and restores the cell before it returns.

This check removes almost every branch, because only a path that spells a prefix of the word is ever extended. The mark is made inside the grid itself by overwriting the letter with `#`. A capital letter never equals `#`, so a marked cell can never match and is never used twice, and no separate array of visited cells is needed.

### The solution in C {#lc79-code}

The helper `walk` answers one question: can the rest of the word, starting with the letter `*w`, be read starting at cell `(r, c)`? Passing `w + 1` hands the remaining letters to the next level, and `w[1] == '\0'` means the current letter is the last one.

```c id="lc79-walk"
/* Can the rest of the word w be read starting at cell (r, c)?
   A cell on the current path is overwritten with '#', so it
   can never match a letter and is not used twice. */
static int walk(char g[][MAXC], int rows, int cols,
                int r, int c, const char *w)
{
    char saved;
    int found;
    if (r < 0 || r >= rows || c < 0 || c >= cols)
        return 0;
    if (g[r][c] != *w)
        return 0;
    if (w[1] == '\0')
        return 1;
    saved = g[r][c];
    g[r][c] = '#';
    found = walk(g, rows, cols, r + 1, c, w + 1)
         || walk(g, rows, cols, r - 1, c, w + 1)
         || walk(g, rows, cols, r, c + 1, w + 1)
         || walk(g, rows, cols, r, c - 1, w + 1);
    g[r][c] = saved;
    return found;
}
```

The bounds test comes first, so the grid is never read outside its limits. The four calls are joined with `||`, and C stops evaluating a chain of `||` after the first operand that is 1. The first direction that finds the rest of the word therefore ends the search, and the remaining directions are not tried. The restore line comes after the chain, so the cell stays marked for the whole time its neighbours are being explored.

The restore matters because a cell that led nowhere from one start may be needed by another path. Take the word EATEN in our grid. The first E that the search meets is the one at the top of the third column. Its only A neighbour has no T beside it, so this start fails. Another path, starting at the E at the left of the middle row, reads E, A, T, E, N and uses that same top E as its fourth letter. If the failed start had left a `#` there, the search would wrongly answer not found. The driver tries every cell as a start:

```c id="lc79-core"
/* 1 if the word (at least one letter, capital letters) can
   be read along a path of cells that touch side by side,
   using no cell twice; else 0. The grid is restored. */
int word_search(char g[][MAXC], int rows, int cols,
                const char *w)
{
    int r, c;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            if (walk(g, rows, cols, r, c, w))
                return 1;
    return 0;
}
```

<details><summary>Full program</summary>

```c title="word_search.c"
#include <stdio.h>

#define MAXC 8

/* Can the rest of the word w be read starting at cell (r, c)?
   A cell on the current path is overwritten with '#', so it
   can never match a letter and is not used twice. */
static int walk(char g[][MAXC], int rows, int cols,
                int r, int c, const char *w)
{
    char saved;
    int found;
    if (r < 0 || r >= rows || c < 0 || c >= cols)
        return 0;
    if (g[r][c] != *w)
        return 0;
    if (w[1] == '\0')
        return 1;
    saved = g[r][c];
    g[r][c] = '#';
    found = walk(g, rows, cols, r + 1, c, w + 1)
         || walk(g, rows, cols, r - 1, c, w + 1)
         || walk(g, rows, cols, r, c + 1, w + 1)
         || walk(g, rows, cols, r, c - 1, w + 1);
    g[r][c] = saved;
    return found;
}

/* 1 if the word (at least one letter, capital letters) can
   be read along a path of cells that touch side by side,
   using no cell twice; else 0. The grid is restored. */
int word_search(char g[][MAXC], int rows, int cols,
                const char *w)
{
    int r, c;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            if (walk(g, rows, cols, r, c, w))
                return 1;
    return 0;
}

int main(void)
{
    char g[3][MAXC] = {"TTEN", "EAAN", "NARR"};
    printf("TEAR: %s\n", word_search(g, 3, 4, "TEAR") ? "found" : "not found");
    printf("TEARS: %s\n", word_search(g, 3, 4, "TEARS") ? "found" : "not found");
    printf("NANA: %s\n", word_search(g, 3, 4, "NANA") ? "found" : "not found");
    return 0;
}
```

</details>

```text id="lc79-out" output-of="word_search.c"
TEAR: found
TEARS: not found
NANA: not found
```

<SeeLink src="verify/see/word_search.c" output="lc79-out" label="Step through this in See" />

<Quiz id="q1" />

### Trace on our example {#lc79-trace}

The trace below follows the search for TEAR. Each line is one call, and the indentation shows how deep the recursion is. The first start cell is the T in the top-left corner. Call 1 matches the T and marks it, and call 2 moves down to the E, which also matches. Call 2 then tries its neighbours. The cell below is an N, not the A the word needs, and the cell above is the marked T, which matches nothing. Call 5 moves right to an A, which matches. The word now needs only R, and none of the four neighbours of that A is an unmarked R, so calls 6 to 9 fail and the A is restored. The last neighbour of the E is outside the grid. Call 2 therefore fails and restores its E, and the three remaining neighbours of the first T (calls 11 to 13) fail as well. This start used 13 calls and left the grid as it was.

The second start cell is the next T of the top row. Call 14 marks it, calls 15 and 16 fail, and call 17 moves right to the E. Call 18 moves down to the A, and call 19 finds the R below it. Because R is the last letter, call 19 returns 1 without marking anything. Each waiting call restores its cell and passes the 1 upward through the `||` chain, so the search ends after 19 calls with only 2 of the 12 possible start cells tried.

<details><summary>Trace of the run</summary>

```text id="lc79-trace" output-of="trace_word_search.c"
start cell (0,0)
call 1: (r=0,c=0) w="TEAR" g[r][c]='T' *w='T' same, mark '#': [#TEN EAAN NARR]
  call 2: (r=1,c=0) w="EAR" g[r][c]='E' *w='E' same, mark '#': [#TEN #AAN NARR]
    call 3: (r=2,c=0) w="AR" g[r][c]='N' *w='A' different -> 0
    call 4: (r=0,c=0) w="AR" g[r][c]='#' *w='A' different -> 0
    call 5: (r=1,c=1) w="AR" g[r][c]='A' *w='A' same, mark '#': [#TEN ##AN NARR]
      call 6: (r=2,c=1) w="R" g[r][c]='A' *w='R' different -> 0
      call 7: (r=0,c=1) w="R" g[r][c]='T' *w='R' different -> 0
      call 8: (r=1,c=2) w="R" g[r][c]='A' *w='R' different -> 0
      call 9: (r=1,c=0) w="R" g[r][c]='#' *w='R' different -> 0
    call 5: found=0, restore g[1][1]='A' [#TEN #AAN NARR] -> 0
    call 10: (r=1,c=-1) w="AR" outside the grid -> 0
  call 2: found=0, restore g[1][0]='E' [#TEN EAAN NARR] -> 0
  call 11: (r=-1,c=0) w="EAR" outside the grid -> 0
  call 12: (r=0,c=1) w="EAR" g[r][c]='T' *w='E' different -> 0
  call 13: (r=0,c=-1) w="EAR" outside the grid -> 0
call 1: found=0, restore g[0][0]='T' [TTEN EAAN NARR] -> 0
start cell (0,1)
call 14: (r=0,c=1) w="TEAR" g[r][c]='T' *w='T' same, mark '#': [T#EN EAAN NARR]
  call 15: (r=1,c=1) w="EAR" g[r][c]='A' *w='E' different -> 0
  call 16: (r=-1,c=1) w="EAR" outside the grid -> 0
  call 17: (r=0,c=2) w="EAR" g[r][c]='E' *w='E' same, mark '#': [T##N EAAN NARR]
    call 18: (r=1,c=2) w="AR" g[r][c]='A' *w='A' same, mark '#': [T##N EA#N NARR]
      call 19: (r=2,c=2) w="R" g[r][c]='R' *w='R' same and last letter -> 1
    call 18: found=1, restore g[1][2]='A' [T##N EAAN NARR] -> 1
  call 17: found=1, restore g[0][2]='E' [T#EN EAAN NARR] -> 1
call 14: found=1, restore g[0][1]='T' [TTEN EAAN NARR] -> 1
TEAR: found, 19 calls
```

</details>

### Cost and edge cases {#lc79-cost}

Count the calls from one start cell. The first call has four neighbours to try. Every later call has at most three, because one neighbour is the cell it came from and that cell is marked. A word of $L$ letters therefore causes at most about $4 \cdot 3^{L-1}$ calls from one start, each doing a constant amount of work, and trying all $R \cdot C$ start cells gives

$$O(R \cdot C \cdot 3^L).$$

This is the worst case, and it needs a grid in which many cells match the next letter for a long time, for example a grid full of A with the word AAAAB. On ordinary letters a wrong letter ends a branch at once. The brute force always pays $O(R \cdot C \cdot 4^L \cdot L)$. The extra space is $O(L)$ for the recursion, because the marks live in the grid itself.

The edge cases follow from the rules. A word with one letter is found as soon as a cell holds that letter. A word longer than the number of cells can never be found, since a path cannot reuse a cell, and the search can return 0 at once without looking. A grid with one cell and the word AA gives not found for the same reason. A grid made only of A, with two rows and three columns, finds a word of six A and rejects seven. Diagonal neighbours do not count, so in a grid of 3 by 3 letters ABC, DEF, GHI the word AEI is not found although the letters lie on a diagonal. The statement asks for at least one letter in the word, because the code reads `*w` before anything else.

> [!NOTE] Interview corner
> **Say aloud.** "I start a depth-first search from every cell. At each cell I check the bounds and the letter. I mark the cell by overwriting it, restore it on the way back, and join the four directions with `||` so the search stops at the first success. Time is O(R C 3^L), and the extra space is O(L)." Mention that `#` works as a mark because the word has only capital letters. With other letters, a separate visited array is needed.
>
> **Follow-ups.** Several words at once: store the words in a trie and walk the grid once, giving up a path when the trie node has no children. Quick rejections: the word is longer than the grid, or a letter occurs more often in the word than in the grid. Start from the rarer end of the word, reading it backwards if its last letter is rarer. Diagonal moves mean eight directions. Returning the path needs an array of the cells on it.
>
> **Classic mistakes.** Forgetting the restore, which passes on the first start cell and fails on a later one. Reading `g[r][c]` before the bounds test. Restoring the cell before the `||` chain has finished. Comparing the whole word at every level instead of one letter. Allowing a cell to be used twice. Swapping the row and column indices.

<Quiz id="q2" />

## Four equal sides from all the sticks {#lc473}

Practise it on LeetCode: 473. Matchsticks to Square.

A list of sticks is given, each with a whole-number length above 0. Can all of them be laid as the four sides of a square? Every stick is used exactly once and is never broken, and a side is one stick or several sticks laid end to end. The answer is yes or no.

Our sticks have the lengths 2, 3, 7, 2, 3, 2, 7 and 2, in this order. They add up to 28, so each side of a square must be 28 / 4 = 7 long. One solution uses the two 7s as two sides and gives the other two sides the sticks 3, 2, 2 each. The sticks 5, 5, 5, 5 and 4 add up to 24, which divides by 4, so the side would be 6. The answer is still no, because every 5 would need a stick of length 1 next to it and there is none. The two 3s of the first list cannot share a side either. They would make 3 + 3 = 6, and the only sticks left are 2s, so the side would stay below 7 or jump to 8.

### Brute force {#lc473-brute}

The direct method gives every stick a side number from 0 to 3, adds up the four sides for each assignment, and answers yes when the four sums are equal. With $n$ sticks there are $4^n$ assignments, and adding them up costs $O(n)$ each, so the total is $O(n \cdot 4^n)$. For 8 sticks that is 65,536 assignments. On our two lists the brute force below looked at 1199 assignments before it found a square, and at all 1024 assignments of the second list before it said no. For 15 sticks, the largest list in the statement, $4^{15}$ is 1,073,741,824, which is far too many. The method also adds up whole assignments even when a side is already too long after the first few sticks.

<details><summary>Brute force program</summary>

```c title="square_sticks_brute.c"
#include <stdio.h>

/* Tries every way to give each stick a side number 0 to
   3 (an odometer with n digits in base 4, 4^n of them)
   and answers 1 as soon as the 4 sides come out equal.
   *tried counts the assignments looked at. */
int square_sticks_brute(const int a[], int n, int *tried)
{
    int who[16], side[4], i, j;
    *tried = 0;
    if (n < 1)
        return 0;
    for (i = 0; i < n; i++)
        who[i] = 0;
    for (;;) {
        (*tried)++;
        for (j = 0; j < 4; j++)
            side[j] = 0;
        for (i = 0; i < n; i++)
            side[who[i]] += a[i];
        if (side[0] == side[1] && side[1] == side[2]
            && side[2] == side[3])
            return 1;
        i = n - 1;
        while (i >= 0 && who[i] == 3)
            who[i--] = 0;
        if (i < 0)
            break;
        who[i]++;
    }
    return 0;
}

static void show(const int a[], int n)
{
    int i, tried, ok;
    for (i = 0; i < n; i++)
        printf(i ? " %d" : "%d", a[i]);
    ok = square_sticks_brute(a, n, &tried);
    printf(": %s, %d assignments tried\n",
           ok ? "a square" : "no square", tried);
}

int main(void)
{
    int a[] = {2, 3, 7, 2, 3, 2, 7, 2};
    int b[] = {5, 5, 5, 5, 4};
    show(a, 8);
    show(b, 5);
    return 0;
}
```

```text output-of="square_sticks_brute.c"
2 3 7 2 3 2 7 2: a square, 1199 assignments tried
5 5 5 5 4: no square, 1024 assignments tried
```

</details>

### The key observation {#lc473-idea}

The search lays one stick at a time and keeps four running side lengths. Four ideas make it fast.

1. Cheap checks first. The total must divide by 4, so every side is the same wanted length, and no stick may be longer than that length. With fewer than four sticks there is no square either.
2. Sort the sticks from longest to shortest. A long stick has few places where it fits, so a wrong choice for it shows up after few calls. Short sticks laid first would fill the sides with pieces and fail only deep in the search.
3. For stick $k$ try each of the four sides. The stick is laid on a side only if it does not make the side longer than the wanted length.
4. Two sides that have the same length so far are the same choice, because swapping them gives the same picture. The search skips a side whose length equals that of an earlier side. When all four sides are empty, the first stick therefore has one choice instead of four.

If a stick is laid and the rest of the search fails, the stick is taken off again. This is the undo. The answer is yes or no, so the first complete layout returns 1 through all waiting calls.

### The solution in C {#lc473-code}

The recursive function `lay` carries the idea. The sticks are in `a`, the next stick to lay is `a[k]`, `L` is the wanted side length and `side[j]` is the length already on side `j`. The remaining operations are small helpers that sit in the Full program box: `cmp_desc` compares two numbers so that `qsort` puts the longest first, and `total_of` adds up the lengths.

```c id="lc473-core"
/* Lays stick k and all later sticks onto the 4 sides.
   side[j] is the length already on side j, L the side
   wanted. Returns 1 if every stick finds a place. */
static int lay(const int a[], int n, int k, int L,
               int side[])
{
    int j, t, same;
    if (k == n)
        return 1;
    for (j = 0; j < 4; j++) {
        if (side[j] + a[k] > L)
            continue;
        same = 0;
        for (t = 0; t < j; t++)
            if (side[t] == side[j])
                same = 1;
        if (same)
            continue;
        side[j] += a[k];
        if (lay(a, n, k + 1, L, side))
            return 1;
        side[j] -= a[k];
    }
    return 0;
}

```

When `k == n`, every stick has found a place, and the function returns 1. Inside the loop, the first test skips a side that would become too long. The inner loop over `t` compares the side with the earlier ones, and `same` is 1 when an earlier side has the same length, in which case this side is skipped. The remaining three lines are choose, explore and unchoose. The line `side[j] += a[k]` lays the stick, the recursive call handles the later sticks and returns at once with 1 if they all fit, and `side[j] -= a[k]` takes the stick off when they did not. If no side works, the function returns 0.

The driver does the cheap checks, sorts and starts the search at stick 0:

```c id="lc473-core2"
/* 1 if all n sticks (lengths above 0) can be laid as
   the 4 sides of a square, each stick used once and
   whole; else 0. Sorts the sticks longest first. */
int square_sticks(int a[], int n)
{
    int side[4] = {0, 0, 0, 0};
    int total = total_of(a, n);
    if (n < 4 || total % 4 != 0)
        return 0;
    qsort(a, n, sizeof a[0], cmp_desc);
    if (a[0] > total / 4)
        return 0;
    return lay(a, n, 0, total / 4, side);
}
```

The array is sorted in place, so the caller's list ends up ordered from longest to shortest. After the sort, `a[0]` is the longest stick. The total of 15 sticks of at most $10^8$ each stays below $2^{31}$, so it fits in an `int` for the sizes in the statement.

<details><summary>Full program</summary>

```c title="square_sticks.c"
#include <stdio.h>
#include <stdlib.h>

static int cmp_desc(const void *x, const void *y)
{
    int u = *(const int *)x, v = *(const int *)y;
    return (u < v) - (u > v);
}

/* Lays stick k and all later sticks onto the 4 sides.
   side[j] is the length already on side j, L the side
   wanted. Returns 1 if every stick finds a place. */
static int lay(const int a[], int n, int k, int L,
               int side[])
{
    int j, t, same;
    if (k == n)
        return 1;
    for (j = 0; j < 4; j++) {
        if (side[j] + a[k] > L)
            continue;
        same = 0;
        for (t = 0; t < j; t++)
            if (side[t] == side[j])
                same = 1;
        if (same)
            continue;
        side[j] += a[k];
        if (lay(a, n, k + 1, L, side))
            return 1;
        side[j] -= a[k];
    }
    return 0;
}

/* The total length of the n sticks. */
static int total_of(const int a[], int n)
{
    int i, t = 0;
    for (i = 0; i < n; i++)
        t += a[i];
    return t;
}

/* 1 if all n sticks (lengths above 0) can be laid as
   the 4 sides of a square, each stick used once and
   whole; else 0. Sorts the sticks longest first. */
int square_sticks(int a[], int n)
{
    int side[4] = {0, 0, 0, 0};
    int total = total_of(a, n);
    if (n < 4 || total % 4 != 0)
        return 0;
    qsort(a, n, sizeof a[0], cmp_desc);
    if (a[0] > total / 4)
        return 0;
    return lay(a, n, 0, total / 4, side);
}

static void print_sticks(const int a[], int n)
{
    int i;
    for (i = 0; i < n; i++)
        printf(i ? " %d" : "%d", a[i]);
}

int main(void)
{
    int a[] = {2, 3, 7, 2, 3, 2, 7, 2};
    int b[] = {5, 5, 5, 5, 4};
    print_sticks(a, 8);
    if (square_sticks(a, 8))
        printf(": a square of side %d\n", total_of(a, 8) / 4);
    else
        printf(": no square\n");
    print_sticks(b, 5);
    if (square_sticks(b, 5))
        printf(": a square of side %d\n", total_of(b, 5) / 4);
    else
        printf(": no square\n");
    return 0;
}
```

</details>

```text id="lc473-out" output-of="square_sticks.c"
2 3 7 2 3 2 7 2: a square of side 7
5 5 5 5 4: no square
```

<SeeLink src="verify/see/square_sticks.c" output="lc473-out" label="Step through this in See" />

### Trace on our example {#lc473-trace}

After sorting, the sticks are 7, 7, 3, 3, 2, 2, 2, 2, the total is 28 and the wanted side is 7. The trace prints the four sums as `sides` at the start of every call.

Call 1 lays the first 7 on side 0. Call 2 finds that the second 7 does not fit on side 0, since 7 + 7 is above 7, so it goes to side 1. Call 3 holds the first 3, which fits neither full side and goes to the empty side 2. Call 4 holds the second 3, and the first side that accepts it is again side 2, which now holds 6. This is the choice that cannot work, as the problem statement showed. Calls 5 to 7 lay the first three 2s on side 3, which grows to 2, 4 and 6. Call 8 holds the last 2, and every side is too short for it: the sides hold 7, 7, 6 and 6, and a 2 would make 8. Call 8 returns 0.

Now the undos begin. Calls 7, 6 and 5 each take their 2 off side 3 and find no other side, so each returns 0 in turn. Call 4 takes its 3 off side 2, which is back to 3, and tries side 3, which is empty. The sides are now 7, 7, 3 and 3, the shape that works. Call 9 lays a 2 on side 2, making 5. Call 10 lays a 2 on side 2 again, making 7. Call 11 finds sides 0 to 2 full and lays its 2 on side 3, making 5, and call 12 makes it 7. Call 13 has $k = 8 = n$, so every stick is laid and it returns 1. Calls 12 down to 1 pass the 1 back, and the whole search used 13 calls. The first attempt, with both 3s on one side, is the dead end that the undos unwind. The brute force needed 1199 assignments for the same answer.

<details><summary>Trace of the run</summary>

```text id="lc473-trace" output-of="square_sticks_trace.c"
sticks sorted longest first: [7 7 3 3 2 2 2 2], total 28, side 7
call 1: k=0 sides=[0 0 0 0] stick a[0]=7
call 1: lay 7 on side 0, now 7
  call 2: k=1 sides=[7 0 0 0] stick a[1]=7
  call 2: side 0 has 7, plus 7 is above 7, skip
  call 2: lay 7 on side 1, now 7
    call 3: k=2 sides=[7 7 0 0] stick a[2]=3
    call 3: side 0 has 7, plus 3 is above 7, skip
    call 3: side 1 has 7, plus 3 is above 7, skip
    call 3: lay 3 on side 2, now 3
      call 4: k=3 sides=[7 7 3 0] stick a[3]=3
      call 4: side 0 has 7, plus 3 is above 7, skip
      call 4: side 1 has 7, plus 3 is above 7, skip
      call 4: lay 3 on side 2, now 6
        call 5: k=4 sides=[7 7 6 0] stick a[4]=2
        call 5: side 0 has 7, plus 2 is above 7, skip
        call 5: side 1 has 7, plus 2 is above 7, skip
        call 5: side 2 has 6, plus 2 is above 7, skip
        call 5: lay 2 on side 3, now 2
          call 6: k=5 sides=[7 7 6 2] stick a[5]=2
          call 6: side 0 has 7, plus 2 is above 7, skip
          call 6: side 1 has 7, plus 2 is above 7, skip
          call 6: side 2 has 6, plus 2 is above 7, skip
          call 6: lay 2 on side 3, now 4
            call 7: k=6 sides=[7 7 6 4] stick a[6]=2
            call 7: side 0 has 7, plus 2 is above 7, skip
            call 7: side 1 has 7, plus 2 is above 7, skip
            call 7: side 2 has 6, plus 2 is above 7, skip
            call 7: lay 2 on side 3, now 6
              call 8: k=7 sides=[7 7 6 6] stick a[7]=2
              call 8: side 0 has 7, plus 2 is above 7, skip
              call 8: side 1 has 7, plus 2 is above 7, skip
              call 8: side 2 has 6, plus 2 is above 7, skip
              call 8: side 3 has 6, plus 2 is above 7, skip
              call 8: no side works, return 0
            call 7: undo, take 2 off side 3, back to 4
            call 7: no side works, return 0
          call 6: undo, take 2 off side 3, back to 2
          call 6: no side works, return 0
        call 5: undo, take 2 off side 3, back to 0
        call 5: no side works, return 0
      call 4: undo, take 3 off side 2, back to 3
      call 4: lay 3 on side 3, now 3
        call 9: k=4 sides=[7 7 3 3] stick a[4]=2
        call 9: side 0 has 7, plus 2 is above 7, skip
        call 9: side 1 has 7, plus 2 is above 7, skip
        call 9: lay 2 on side 2, now 5
          call 10: k=5 sides=[7 7 5 3] stick a[5]=2
          call 10: side 0 has 7, plus 2 is above 7, skip
          call 10: side 1 has 7, plus 2 is above 7, skip
          call 10: lay 2 on side 2, now 7
            call 11: k=6 sides=[7 7 7 3] stick a[6]=2
            call 11: side 0 has 7, plus 2 is above 7, skip
            call 11: side 1 has 7, plus 2 is above 7, skip
            call 11: side 2 has 7, plus 2 is above 7, skip
            call 11: lay 2 on side 3, now 5
              call 12: k=7 sides=[7 7 7 5] stick a[7]=2
              call 12: side 0 has 7, plus 2 is above 7, skip
              call 12: side 1 has 7, plus 2 is above 7, skip
              call 12: side 2 has 7, plus 2 is above 7, skip
              call 12: lay 2 on side 3, now 7
                call 13: k=8 sides=[7 7 7 7] -> every stick is laid, return 1
              call 12: return 1
            call 11: return 1
          call 10: return 1
        call 9: return 1
      call 4: return 1
    call 3: return 1
  call 2: return 1
call 1: return 1
a square of side 7, 13 calls
```

</details>

### Cost and edge cases {#lc473-cost}

Each stick has at most four sides to try, so the search tree has at most $4^n$ leaves, and the number of calls is below twice that. Every call does a constant amount of work, because it tests four sides and each test compares at most three earlier sides. The time is therefore $O(4^n)$ in the worst case. The three prunings cut the tree heavily. The fit test stops a side that is too long, sorting makes the failures appear early, and the equal-side skip removes mirrored layouts. A list such as 3, 3, 2, 2, 2, 2, 2, 2, 2 passes the cheap checks and still ends after a few dead ends. Our example needed only 13 calls instead of the 65,536 assignments of the brute force. The extra space is $O(n)$ for the recursion plus the four sums. The brute force, in contrast, always costs $O(n \cdot 4^n)$ for a "no".

The edge cases are the checks at the top of `square_sticks`:

- Fewer than four sticks, an empty list or a single stick, give no square, which the test `n < 4` catches.
- A total that does not divide by 4 gives no square at once. The sticks 1 to 10 add up to 55, and 55 leaves the remainder 3.
- A stick longer than the side gives no square. The list 8, 1, 1, 1, 1 has the total 12, so the side is 3, and the 8 does not fit.
- A total that divides by 4 can still fail. The list 5, 5, 5, 5, 4 passes both cheap checks, and the search then finds no layout.
- When all sticks are equal, a list of 12 sticks of length 1 gives sides of 3 sticks each. The equal-side skip keeps this case fast.

> [!NOTE] Interview corner
> **Say aloud.** "First the cheap checks: the total divides by 4 and the longest stick is at most a side. Then I sort the sticks from longest to shortest, so that dead ends come early. Stick by stick I try the four sides. The stick must fit, and the side must not have the same length as an earlier side. I lay it, recurse and take it off again. The answer is yes or no, so the first success returns at once. The worst case is O(4^n) with heavy pruning, and the recursion needs O(n) stack."
>
> **Follow-ups.** Splitting into $k$ equal groups instead of four uses the same search with $k$ sums. For the worst case at 15 sticks, remember which subsets of sticks cannot be completed, with a bit mask of $n$ bits. This gives $O(n \cdot 2^n)$, the idea of [subset dynamic programming](/advanced-dynamic-programming#subset-states). Longest first works because a long stick has the fewest places, so a wrong choice is found after few calls.
>
> **Classic mistakes.** Forgetting the undo `side[j] -= a[k]`, which reports a real square as no square on some inputs. Skipping the equal-side test, so that every rearrangement of equal sides is tried again. Testing the total but not the longest stick, or accepting fewer than four sticks.

<Quiz id="q3" />

## Put it back before the next try {#put-it-back}

Both problems ask for a yes or no, so each search returns the first success through all the waiting calls, and neither lists or counts anything. In both, the choice is written into shared data: a `#` in the grid, a length added to a side. That data belongs to every branch of the search, so a failing branch has to restore it with the matching line, `g[r][c] = saved` for the letter and `side[j] -= a[k]` for the stick. The pruning differs. The word rejects a branch at the first letter that does not match, and the sticks reject a branch when a side would be too long, with sorting and the equal-side skip removing the rest.

As an exercise, change `word_search` to return the path as a list of cells, and decide which line of `walk` should record a cell and which should remove it.

<Quiz id="q4" />
