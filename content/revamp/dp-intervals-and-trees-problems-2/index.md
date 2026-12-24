---
title: "DP Intervals and Trees 2: Longest Palindromic Subsequence"
slug: "dp-intervals-and-trees-problems-2"
date: "2026-12-24"
updated: "2026-12-24"
description: "How to find the longest palindrome hidden inside a word by choosing letters in order, using a table over pieces of the string that is filled from short pieces to long ones."
tags: [data-structures, algorithms, interview-problems, dp-intervals-and-trees, c]
series: "Data Structures and Algorithms"
series_order: 171
teaches: [lc516-longest-palindromic-subsequence]
mentions: [longest-common-subsequence]
prerequisites: [dynamic-programming-patterns, dp-intervals-and-trees-problems-1]
merged_from: []
---

Some dynamic programming tables are indexed by a prefix of one string or by a pair of prefixes, as in [the longest common subsequence](/dp-strings-and-sequences-problems-2#lc1143). Other problems keep one string and ask about a piece of it, from position $i$ to position $j$. A piece of a string is an interval, and the table has one cell for every interval. A cell of such a table depends on smaller intervals inside it, so it must be filled from short intervals to long ones, the same order used for [matrix-chain multiplication](/dynamic-programming-patterns#matrix-chain). The [previous chapter](/dp-intervals-and-trees-problems-1) applied the pattern to trees. This chapter has one problem, the longest palindrome that can be read out of a word, and it is the first interval table on a plain string.

## A palindrome hidden in a word {#lc516}

Practise it on LeetCode: 516. Longest Palindromic Subsequence.

A subsequence of a word keeps some of its letters in their original order and may skip any of the others. A palindrome reads the same from left to right and from right to left. Given a word, find the length of its longest subsequence that is a palindrome.

Take the word CHARACTER, which has 9 letters at positions 0 to 8. The letters C at positions 0 and 5, A at positions 2 and 4, and R at position 3 give the subsequence C A R A C, which reads the same in both directions and has 5 letters. No palindrome of 6 or more letters can be read out of this word, so the answer is 5. A subsequence may skip letters but may not reorder them, which is why the H, T, E and the last R are left out.

### Brute force {#lc516-brute}

The direct method looks at every subsequence. Each of the $n$ letters is either kept or skipped, so there are $2^n$ subsequences. For each one the program builds the kept letters and compares them from both ends, which takes about $n$ steps, so the total cost is $\Theta(n \cdot 2^n)$. For CHARACTER that is $2^9 = 512$ subsequences, which is instant. For a word of 40 letters it is $2^{40}$, more than $10^{12}$ subsequences, which is out of reach. The program in the box is limited to $n \le 20$ and prints 5 for our word.

<details><summary>Brute force program</summary>

```c title="pal_subseq_brute.c"
#include <stdio.h>
#include <string.h>

/* Brute force: every subsequence of s (2 to the power n
   choices of letters, n <= 20), keep the ones that read
   the same from both ends, remember the longest. */
int pal_subseq_brute(const char *s)
{
    int n = (int)strlen(s), best = 0, i, len, ok;
    unsigned long mask;
    char u[32];
    for (mask = 0; mask < (1UL << n); mask++) {
        len = 0;
        for (i = 0; i < n; i++)
            if (mask >> i & 1UL)
                u[len++] = s[i];
        ok = 1;
        for (i = 0; i < len / 2 && ok; i++)
            ok = u[i] == u[len - 1 - i];
        if (ok && len > best)
            best = len;
    }
    return best;
}

int main(void)
{
    printf("%d\n", pal_subseq_brute("CHARACTER"));
    return 0;
}
```

```text output-of="pal_subseq_brute.c"
5
```

</details>

### The key observation {#lc516-idea}

Look at the two end letters of a piece $s[i..j]$ and let $t[i][j]$ be the length of the longest palindromic subsequence inside that piece. There are two cases.

- If $s[i]$ and $s[j]$ are the same letter, they can wrap the best palindrome of the inside. The inside is the piece $s[i+1..j-1]$, so $t[i][j] = t[i+1][j-1] + 2$.
- If the two letters differ, a palindrome cannot use both of them as its outer pair, so at least one of them is unused. Then the answer is the better of dropping the left end and dropping the right end, $t[i][j] = \max(t[i+1][j],\ t[i][j-1])$.

A piece with one letter is a palindrome of length 1, and an empty piece has length 0. In the equal case it is safe to use both letters. Take a longest palindrome inside the piece. If it uses neither end letter, adding both makes it longer, which is a contradiction. If it uses only one of them, say $s[i]$ as its first letter, then its last letter is the same letter as $s[j]$, and moving that last letter to position $j$ gives a palindrome of the same length that uses both ends. This is the sentence to say aloud in an interview: the state is a piece of the string from $i$ to $j$, equal ends wrap the inside, different ends drop one side.

Every cell reads cells for shorter pieces: $t[i+1][j-1]$, $t[i+1][j]$ and $t[i][j-1]$ all describe pieces shorter than $s[i..j]$. The table is therefore filled by increasing length. A plain pair of loops over $i$ and $j$ in reading order would read cells that have not been computed yet, so the outer loop runs over the length of the piece and the inner loop over its starting position.

<Quiz id="q1" />

### The solution in C {#lc516-code}

The function first zeroes the table and puts 1 on the diagonal. It then fills one length at a time. The array has two more rows and columns than the word needs, so that a piece of length 2 can read $t[i+1][j-1]$, the empty piece between its two letters, as 0.

The core of the function is the double loop. The outer loop gives the length `len` of the piece, from 2 up to $n$. The inner loop gives the start `i`, and `j = i + len - 1` is the end, so every piece of that length is visited once.

```c id="lc516-core"
#define MAXS 40

/* t[i][j] = length of the longest palindromic subsequence
   inside s[i..j]. Short pieces are solved first. */
int pal_subseq(const char *s)
{
    int t[MAXS + 2][MAXS + 2];
    int n = (int)strlen(s), i, j, len;
    for (i = 0; i <= n + 1; i++)
        for (j = 0; j <= n + 1; j++)
            t[i][j] = 0;
    for (i = 0; i < n; i++)
        t[i][i] = 1;
    for (len = 2; len <= n; len++)
        for (i = 0; i + len - 1 < n; i++) {
            j = i + len - 1;
            if (s[i] == s[j])
                t[i][j] = t[i + 1][j - 1] + 2;
            else if (t[i + 1][j] >= t[i][j - 1])
                t[i][j] = t[i + 1][j];
            else
                t[i][j] = t[i][j - 1];
        }
    return n == 0 ? 0 : t[0][n - 1];
}
```

<details><summary>Full program</summary>

```c title="pal_subseq.c"
#include <stdio.h>
#include <string.h>

#define MAXS 40

/* t[i][j] = length of the longest palindromic subsequence
   inside s[i..j]. Short pieces are solved first. */
int pal_subseq(const char *s)
{
    int t[MAXS + 2][MAXS + 2];
    int n = (int)strlen(s), i, j, len;
    for (i = 0; i <= n + 1; i++)
        for (j = 0; j <= n + 1; j++)
            t[i][j] = 0;
    for (i = 0; i < n; i++)
        t[i][i] = 1;
    for (len = 2; len <= n; len++)
        for (i = 0; i + len - 1 < n; i++) {
            j = i + len - 1;
            if (s[i] == s[j])
                t[i][j] = t[i + 1][j - 1] + 2;
            else if (t[i + 1][j] >= t[i][j - 1])
                t[i][j] = t[i + 1][j];
            else
                t[i][j] = t[i][j - 1];
        }
    return n == 0 ? 0 : t[0][n - 1];
}

int main(void)
{
    printf("%d\n", pal_subseq("CHARACTER"));
    return 0;
}
```

</details>

```text id="lc516-out" output-of="pal_subseq.c"
5
```

<SeeLink src="verify/see/pal_subseq.c" output="lc516-out" label="Step through this in See" />

<Quiz id="q2" />

### Trace on our example {#lc516-trace}

The trace prints every cell in the order the program fills it. The first band, length 2, has 8 cells, and every pair of neighbouring letters in CHARACTER is different, so each cell takes the larger of its two neighbours, which is 1. For example, $t[4][5]$ is the piece AC, and both smaller pieces A and C give 1.

At length 3 the piece $t[2][4]$ is ARA. Its ends are equal, the inside is the single letter R with $t[3][3] = 1$, and the cell becomes $1 + 2 = 3$. This is the first palindrome longer than one letter. The cells that contain it, $t[1][4]$ (HARA) and $t[2][5]$ (ARAC), copy the 3 because their ends differ and dropping one end leaves ARA.

At length 6 the piece $t[0][5]$ is CHARAC. The ends are both C, the inside is $t[1][4] = 3$, and the cell becomes $3 + 2 = 5$, which is the palindrome CARAC. Every later cell that contains this piece copies 5 forward, and the final piece $t[0][8]$, from C to R, has different ends, so it takes the larger of $t[1][8] = 3$ and $t[0][7] = 5$. The answer is 5, and the table printed at the end of the trace shows the row for C reading 1 1 1 1 3 5 5 5 5.

<details><summary>Trace of the run</summary>

```text id="lc516-trace" output-of="pal_subseq_trace.c"
length 1: every t[i][i] = 1
length 2
  t[0][1] (C..H): ends differ, drop left t[1][1] = 1, drop right t[0][0] = 1, max = 1
  t[1][2] (H..A): ends differ, drop left t[2][2] = 1, drop right t[1][1] = 1, max = 1
  t[2][3] (A..R): ends differ, drop left t[3][3] = 1, drop right t[2][2] = 1, max = 1
  t[3][4] (R..A): ends differ, drop left t[4][4] = 1, drop right t[3][3] = 1, max = 1
  t[4][5] (A..C): ends differ, drop left t[5][5] = 1, drop right t[4][4] = 1, max = 1
  t[5][6] (C..T): ends differ, drop left t[6][6] = 1, drop right t[5][5] = 1, max = 1
  t[6][7] (T..E): ends differ, drop left t[7][7] = 1, drop right t[6][6] = 1, max = 1
  t[7][8] (E..R): ends differ, drop left t[8][8] = 1, drop right t[7][7] = 1, max = 1
length 3
  t[0][2] (C..A): ends differ, drop left t[1][2] = 1, drop right t[0][1] = 1, max = 1
  t[1][3] (H..R): ends differ, drop left t[2][3] = 1, drop right t[1][2] = 1, max = 1
  t[2][4] (A..A): ends equal, inside t[3][3] = 1, + 2 = 3
  t[3][5] (R..C): ends differ, drop left t[4][5] = 1, drop right t[3][4] = 1, max = 1
  t[4][6] (A..T): ends differ, drop left t[5][6] = 1, drop right t[4][5] = 1, max = 1
  t[5][7] (C..E): ends differ, drop left t[6][7] = 1, drop right t[5][6] = 1, max = 1
  t[6][8] (T..R): ends differ, drop left t[7][8] = 1, drop right t[6][7] = 1, max = 1
length 4
  t[0][3] (C..R): ends differ, drop left t[1][3] = 1, drop right t[0][2] = 1, max = 1
  t[1][4] (H..A): ends differ, drop left t[2][4] = 3, drop right t[1][3] = 1, max = 3
  t[2][5] (A..C): ends differ, drop left t[3][5] = 1, drop right t[2][4] = 3, max = 3
  t[3][6] (R..T): ends differ, drop left t[4][6] = 1, drop right t[3][5] = 1, max = 1
  t[4][7] (A..E): ends differ, drop left t[5][7] = 1, drop right t[4][6] = 1, max = 1
  t[5][8] (C..R): ends differ, drop left t[6][8] = 1, drop right t[5][7] = 1, max = 1
length 5
  t[0][4] (C..A): ends differ, drop left t[1][4] = 3, drop right t[0][3] = 1, max = 3
  t[1][5] (H..C): ends differ, drop left t[2][5] = 3, drop right t[1][4] = 3, max = 3
  t[2][6] (A..T): ends differ, drop left t[3][6] = 1, drop right t[2][5] = 3, max = 3
  t[3][7] (R..E): ends differ, drop left t[4][7] = 1, drop right t[3][6] = 1, max = 1
  t[4][8] (A..R): ends differ, drop left t[5][8] = 1, drop right t[4][7] = 1, max = 1
length 6
  t[0][5] (C..C): ends equal, inside t[1][4] = 3, + 2 = 5
  t[1][6] (H..T): ends differ, drop left t[2][6] = 3, drop right t[1][5] = 3, max = 3
  t[2][7] (A..E): ends differ, drop left t[3][7] = 1, drop right t[2][6] = 3, max = 3
  t[3][8] (R..R): ends equal, inside t[4][7] = 1, + 2 = 3
length 7
  t[0][6] (C..T): ends differ, drop left t[1][6] = 3, drop right t[0][5] = 5, max = 5
  t[1][7] (H..E): ends differ, drop left t[2][7] = 3, drop right t[1][6] = 3, max = 3
  t[2][8] (A..R): ends differ, drop left t[3][8] = 3, drop right t[2][7] = 3, max = 3
length 8
  t[0][7] (C..E): ends differ, drop left t[1][7] = 3, drop right t[0][6] = 5, max = 5
  t[1][8] (H..R): ends differ, drop left t[2][8] = 3, drop right t[1][7] = 3, max = 3
length 9
  t[0][8] (C..R): ends differ, drop left t[1][8] = 3, drop right t[0][7] = 5, max = 5
table t[i][j], i down, j across (blank = i > j)
     C H A R A C T E R
  C: 1 1 1 1 3 5 5 5 5
  H:   1 1 1 3 3 3 3 3
  A:     1 1 3 3 3 3 3
  R:       1 1 1 1 1 3
  A:         1 1 1 1 1
  C:           1 1 1 1
  T:             1 1 1
  E:               1 1
  R:                 1
answer 5
```

</details>

<Quiz id="q3" />

### Cost and edge cases {#lc516-cost}

**Cost.** The table covers every pair $i \le j$, which is $n(n+1)/2$ cells, 45 for $n = 9$. Each cell is computed with one comparison and at most one maximum, so the time is $\Theta(n^2)$ and the space is $\Theta(n^2)$. For 40 letters that is 820 cells instead of $2^{40}$ subsequences. If only the length is needed, the space can be reduced to $O(n)$ because the cell $t[i][j]$ reads only row $i+1$ and its own row.

**Another way to see it.** The longest palindromic subsequence of a word is the longest common subsequence of the word and its reverse. Any palindrome read out of the word is a common subsequence of the two, and the table of the [longest common subsequence](/dp-strings-and-sequences-problems-2#lc1143) finds it in the same $\Theta(n^2)$ time. The interval table needs no second string.

**Edge cases.**

- The empty word returns 0, which is why the function tests `n == 0` before reading the corner cell.
- A one-letter word gives 1, and the two-letter word AA gives 2.
- A word with all different letters, such as ABCDEFG, gives 1, because any single letter is a palindrome.
- A word that is already a palindrome, such as ABCBA, gives its own length, 5.
- Skipped letters in the middle are allowed: for BBBAB the answer is 4, the palindrome BBBB with the A skipped. The same word has a longest palindromic substring of only 3 letters (BBB), because a substring must be contiguous.
- The table has room for words of up to 40 letters, as set by `MAXS`.

> [!NOTE] Interview corner
> **What to say aloud.** The state is $t[i][j]$, the longest palindromic subsequence of the piece from $i$ to $j$. If the end letters are equal the answer is the inside plus 2. If they differ it is the better of dropping the left end and dropping the right end. A single letter is 1 and an empty piece is 0. I fill by increasing length because each cell reads shorter pieces, and the answer is $t[0][n-1]$. The time and space are both $n^2$.
>
> **Usual follow-ups.** Print the palindrome itself: walk back from $(0, n-1)$, taking both letters when the ends are equal and moving to the larger neighbour otherwise. Reduce the space to $O(n)$ by keeping one row. Find the fewest letters to insert to turn the word into a palindrome, which is $n$ minus the answer, so 4 for CHARACTER. Solve it as the longest common subsequence with the reverse. Longest palindromic substring is a different problem, solved by expanding around each centre.
>
> **Classic mistakes.** Looping over $i$ and $j$ in reading order, which reads cells that are not ready. Forgetting that a piece of length 2 reads an empty inside, so the table must hold 0 there. Confusing subsequence with substring. Returning $t[n-1][0]$, which lies in the unused lower triangle.

<Quiz id="q4" />

## Reading the table by length {#lc516-order}

The idea of this chapter is the order of the loops. When the state is a piece of a string, the cell for a long piece is built from cells for shorter pieces, so the table is filled by length. Once that order is clear, the recurrence for the longest palindromic subsequence has only three lines: equal ends wrap the inside, different ends drop one side, and a single letter is 1.

A good exercise is to run the program on BBBAB and write out the table by hand. Check that the answer is 4, then use the walk-back from the corner to print BBBB and confirm that it reads the same both ways.

<Quiz id="q5" />
