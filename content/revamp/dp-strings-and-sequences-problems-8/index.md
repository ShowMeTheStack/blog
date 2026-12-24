---
title: "DP Strings and Sequences, Round 2, 8: Fewest Palindrome Cuts"
slug: "dp-strings-and-sequences-problems-8"
date: "2026-12-24"
updated: "2026-12-24"
description: "Finding the fewest cuts that split a word into palindromes, with one table that records which pieces are palindromes and a second table that holds the best answer for every prefix."
tags: [data-structures, algorithms, interview-problems, dp-strings-and-sequences, c]
series: "Data Structures and Algorithms"
series_order: 340
teaches: [lc132-palindrome-partitioning-ii]
mentions: [zero-one-knapsack, unbounded-knapsack, longest-common-subsequence, edit-distance]
prerequisites: [dynamic-programming-patterns, dp-strings-and-sequences-problems-7]
merged_from: []
---

Dynamic programming on one string uses one of two kinds of state, as described in [dynamic programming patterns](/dynamic-programming-patterns#edit-distance): a cell can stand for "the first $i$ letters", which gives a one-dimensional array, or for "the piece from letter $i$ to letter $j$", which gives a two-dimensional grid. In Round 1 the easier string problems used one kind at a time. The previous chapter, [pattern matching with star](/dp-strings-and-sequences-problems-7), filled a grid over two strings. This chapter has a single hard problem that needs both kinds together: a grid that records which pieces of the word are palindromes, and an array that uses the grid to find the fewest cuts.

## Cutting a word into palindromes with the fewest cuts {#lc132}

Practise it on LeetCode: 132. Palindrome Partitioning II.

A palindrome is a word that reads the same backwards, such as A, AA, ABA and BAAB. We are given a word $s$ made of capital letters, and we may cut it between two neighbouring letters as many times as we like. Every piece that results must be a palindrome. What is the smallest number of cuts that achieves this?

Take $s$ = ABAAB, which has 5 letters. One cut gives A | BAAB, and both pieces are palindromes, so the answer is 1. The word is not a palindrome itself, so 0 cuts are not enough. The cut ABA | AB fails because AB is not a palindrome, and ABA | A | B works but uses 2 cuts. For $s$ = ABCD no two letters are alike, so every piece must be a single letter and the answer is 3. A word that is already a palindrome needs 0 cuts. Since a single letter is always a palindrome, the answer never exceeds $n - 1$ for a word of $n$ letters.

### Brute force {#lc132-brute}

Think about the first piece. It starts at letter 0 and ends at some letter $j$. We try every $j$ for which the piece is a palindrome, make a cut after it, and solve the same problem for the rest of the word by recursion. The best of all these choices is the answer. The function checks a piece with two indices that move towards each other, and the empty rest returns $-1$, so that the final piece, which needs no cut after it, adds exactly 0.

The cost comes from trying every way of cutting that produces palindromes. When all letters are equal, every piece is a palindrome, so every one of the $2^{n-1}$ ways to choose cut positions is tried. A word of 10 equal letters gives 512 ways, and a word of 22 equal letters gives 2097152. The recursion also repeats itself: the rest of the word after a given cut is solved again every time some other sequence of earlier cuts reaches the same position. On our small example the brute force makes 12 calls, which is cheap, but at 22 equal letters it makes 4194304 calls.

<details><summary>Brute force program</summary>

```c title="fewest_cuts_brute.c"
#include <stdio.h>
#include <string.h>

/* Brute force: the first piece is s[i..j] for every j
   that makes it a palindrome; cut there and solve the
   rest by recursion, with no memory. Every way of cutting
   the word is tried: 2 to the power (n - 1) of them when
   all letters are equal. */
static int is_pal(const char *s, int i, int j)
{
    while (i < j) {
        if (s[i] != s[j])
            return 0;
        i++;
        j--;
    }
    return 1;
}

/* fewest cuts for s[i..n-1]; -1 for the empty rest, so
   that the last piece adds a cut that is not needed */
static int go(const char *s, int n, int i)
{
    int j, c, best = n;
    if (i == n)
        return -1;
    for (j = i; j < n; j++)
        if (is_pal(s, i, j)) {
            c = 1 + go(s, n, j + 1);
            if (c < best)
                best = c;
        }
    return best;
}

int fewest_cuts_brute(const char *s)
{
    int n = (int)strlen(s);
    return n == 0 ? 0 : go(s, n, 0);
}

int main(void)
{
    printf("ABAAB: %d cut(s)\n", fewest_cuts_brute("ABAAB"));
    printf("ABCD: %d cut(s)\n", fewest_cuts_brute("ABCD"));
    return 0;
}
```

```text output-of="fewest_cuts_brute.c"
ABAAB: 1 cut(s)
ABCD: 3 cut(s)
```

</details>

### The key observation {#lc132-idea}

Two questions are asked over and over. The first is whether a piece $s[i..j]$ is a palindrome, which the brute force answers by scanning the piece each time. The second is the fewest cuts for a given rest of the word, which the brute force recomputes. Each question has few distinct instances, so each gets a table.

The first table is $pal[i][j]$, which is 1 when $s[i..j]$ is a palindrome. A piece is a palindrome when its two end letters agree and the inside $s[i+1..j-1]$ is a palindrome. An inside of length 0 or 1 counts as a palindrome, so every piece of length 1 or 2 depends only on its end letters. The inside is shorter than the piece, so we fill the table by increasing length: all pieces of length 1, then length 2, and so on. When a piece of length $L$ is reached, every piece of length $L - 2$ is already known.

The second table is $cut[k]$, the fewest cuts for the first $k$ letters. Suppose the last piece of those $k$ letters is $s[i..k-1]$ for some $i$ from 0 to $k - 1$. If that piece is a palindrome, the first $k$ letters can be cut with $cut[i] + 1$ cuts: the best cuts for the first $i$ letters, plus one cut in front of the last piece. We take the smallest value over all $i$. When the last piece is the whole prefix ($i = 0$) no cut is needed, but the formula would give $cut[0] + 1$. Setting $cut[0] = -1$ makes that value 0, so no special case is required.

<Quiz id="q1" />

### The solution in C {#lc132-code}

The function has two parts. The first part fills the palindrome table by increasing length, and the second part fills the cut array from left to right. The constant `MAXN` is 60 in the full program, so the tables have room for words of up to 60 letters.

```c id="lc132-core"
/* Fewest cuts so that every piece of s is a palindrome
   (reads the same backwards).
   pal[i][j] = 1 when s[i..j] is a palindrome: the two
   end letters agree and the inside is a palindrome.
   cut[k] = fewest cuts for the first k letters;
   cut[0] = -1 so that one whole piece costs 0 cuts. */
int fewest_cuts(const char *s)
{
    int pal[MAXN][MAXN];
    int cut[MAXN + 1];
    int n = (int)strlen(s);
    int i, j, k, len, in;
    for (len = 1; len <= n; len++)
        for (i = 0; i + len <= n; i++) {
            j = i + len - 1;
            in = len < 3 || pal[i + 1][j - 1];
            pal[i][j] = s[i] == s[j] && in;
        }
```

The loop variable `len` is the length of the piece. The line `in = len < 3 || pal[i + 1][j - 1]` says that the inside is automatically a palindrome when it has 0 or 1 letters, which happens for lengths 1 and 2, and otherwise is read from a cell filled in an earlier round. The next part uses the table. Each `cut[k]` starts at its worst value $k - 1$, a cut between every pair of letters, and the inner loop tries every start $i$ of the last piece.

```c id="lc132-core2"
    cut[0] = -1;
    for (k = 1; k <= n; k++) {
        cut[k] = k - 1;
        for (i = 0; i < k; i++)
            if (pal[i][k - 1] &&
                cut[i] + 1 < cut[k])
                cut[k] = cut[i] + 1;
    }
    return n == 0 ? 0 : cut[n];
}
```

<details><summary>Full program</summary>

```c title="fewest_cuts.c"
#include <stdio.h>
#include <string.h>

#define MAXN 60

/* Fewest cuts so that every piece of s is a palindrome
   (reads the same backwards).
   pal[i][j] = 1 when s[i..j] is a palindrome: the two
   end letters agree and the inside is a palindrome.
   cut[k] = fewest cuts for the first k letters;
   cut[0] = -1 so that one whole piece costs 0 cuts. */
int fewest_cuts(const char *s)
{
    int pal[MAXN][MAXN];
    int cut[MAXN + 1];
    int n = (int)strlen(s);
    int i, j, k, len, in;
    for (len = 1; len <= n; len++)
        for (i = 0; i + len <= n; i++) {
            j = i + len - 1;
            in = len < 3 || pal[i + 1][j - 1];
            pal[i][j] = s[i] == s[j] && in;
        }
    cut[0] = -1;
    for (k = 1; k <= n; k++) {
        cut[k] = k - 1;
        for (i = 0; i < k; i++)
            if (pal[i][k - 1] &&
                cut[i] + 1 < cut[k])
                cut[k] = cut[i] + 1;
    }
    return n == 0 ? 0 : cut[n];
}

int main(void)
{
    printf("ABAAB: %d cut(s)\n", fewest_cuts("ABAAB"));
    printf("ABCD: %d cut(s)\n", fewest_cuts("ABCD"));
    return 0;
}
```

</details>

```text id="lc132-out" output-of="fewest_cuts.c"
ABAAB: 1 cut(s)
ABCD: 3 cut(s)
```

<SeeLink src="verify/see/fewest_cuts.c" output="lc132-out" label="Step through this in See" />

<Quiz id="q2" />

### Trace on our example {#lc132-trace}

The trace first fills $pal$ for ABAAB. The five single letters are palindromes. Among the length-2 pieces only AA, at positions 2 to 3, has equal ends, so it is the only one marked 1. For length 3 the piece ABA has equal ends and its inside is the single letter B, so it is a palindrome, while BAA and AAB have different ends. For length 4 the piece ABAA has equal ends, but its inside BA is not a palindrome, so the cell is 0. The piece BAAB has equal ends and its inside AA is a palindrome, so it is 1. The whole word ABAAB has different ends and gets 0. The finished table has 8 cells equal to 1.

The array then fills as $cut$ = $-1, 0, 1, 0, 1, 1$. For $k = 3$ (the letters ABA) the piece from 0 to 2 is a palindrome, and $cut[0] + 1 = 0$, so three letters need no cut. For $k = 4$ (ABAA) the last piece AA gives $cut[2] + 1 = 2$, and then the last piece A gives $cut[3] + 1 = 1$, which is better, so one cut is needed: ABA | A. For $k = 5$ the last piece BAAB, which starts at 1, gives $cut[1] + 1 = 1$, and the last piece B gives $cut[4] + 1 = 2$, so the answer is 1.

The trace ends by walking back from $k = 5$. The winning last piece was BAAB, which leads to $k = 1$, and the winning last piece there was A, which leads to $k = 0$. So the cut lies between A and BAAB. For ABCD the table has only its diagonal equal to 1, every $cut[k]$ equals $k - 1$, and the answer is 3.

<details><summary>Trace of the run</summary>

```text id="lc132-trace" output-of="fewest_cuts_trace.c"
s = ABAAB (n = 5)
pal[0][0] s[0..0] = A: ends A and A agree; cell = 1
pal[1][1] s[1..1] = B: ends B and B agree; cell = 1
pal[2][2] s[2..2] = A: ends A and A agree; cell = 1
pal[3][3] s[3..3] = A: ends A and A agree; cell = 1
pal[4][4] s[4..4] = B: ends B and B agree; cell = 1
pal[0][1] s[0..1] = AB: ends A and B differ; cell = 0
pal[1][2] s[1..2] = BA: ends B and A differ; cell = 0
pal[2][3] s[2..3] = AA: ends A and A agree; cell = 1
pal[3][4] s[3..4] = AB: ends A and B differ; cell = 0
pal[0][2] s[0..2] = ABA: ends A and A agree, inside pal[1][1] = 1; cell = 1
pal[1][3] s[1..3] = BAA: ends B and A differ; cell = 0
pal[2][4] s[2..4] = AAB: ends A and B differ; cell = 0
pal[0][3] s[0..3] = ABAA: ends A and A agree, inside pal[1][2] = 0; cell = 0
pal[1][4] s[1..4] = BAAB: ends B and B agree, inside pal[2][3] = 1; cell = 1
pal[0][4] s[0..4] = ABAAB: ends A and B differ; cell = 0
pal table, row i, column j (only j >= i)
     A B A A B
  A: 1 0 1 0 0
  B: . 1 0 0 1
  A: . . 1 1 0
  A: . . . 1 0
  B: . . . . 1
cut[0] = -1
k = 1 (first 1 letters A): start cut[1] = 0
  last piece s[0..0] = A is a palindrome: cut[0] + 1 = 0 not better
  cut[1] = 0
k = 2 (first 2 letters AB): start cut[2] = 1
  last piece s[0..1] = AB is not a palindrome
  last piece s[1..1] = B is a palindrome: cut[1] + 1 = 1 not better
  cut[2] = 1
k = 3 (first 3 letters ABA): start cut[3] = 2
  last piece s[0..2] = ABA is a palindrome: cut[0] + 1 = 0 < old, cut[3] = 0
  last piece s[1..2] = BA is not a palindrome
  last piece s[2..2] = A is a palindrome: cut[2] + 1 = 2 not better
  cut[3] = 0
k = 4 (first 4 letters ABAA): start cut[4] = 3
  last piece s[0..3] = ABAA is not a palindrome
  last piece s[1..3] = BAA is not a palindrome
  last piece s[2..3] = AA is a palindrome: cut[2] + 1 = 2 < old, cut[4] = 2
  last piece s[3..3] = A is a palindrome: cut[3] + 1 = 1 < old, cut[4] = 1
  cut[4] = 1
k = 5 (first 5 letters ABAAB): start cut[5] = 4
  last piece s[0..4] = ABAAB is not a palindrome
  last piece s[1..4] = BAAB is a palindrome: cut[1] + 1 = 1 < old, cut[5] = 1
  last piece s[2..4] = AAB is not a palindrome
  last piece s[3..4] = AB is not a palindrome
  last piece s[4..4] = B is a palindrome: cut[4] + 1 = 2 not better
  cut[5] = 1
cut array: -1 0 1 0 1 1
answer cut[5] = 1
walk back from k = 5:
  last piece BAAB (s[1..4]), go to k = 1
  last piece A (s[0..0]), go to k = 0

s = ABCD (n = 4)
pal[0][0] s[0..0] = A: ends A and A agree; cell = 1
pal[1][1] s[1..1] = B: ends B and B agree; cell = 1
pal[2][2] s[2..2] = C: ends C and C agree; cell = 1
pal[3][3] s[3..3] = D: ends D and D agree; cell = 1
pal[0][1] s[0..1] = AB: ends A and B differ; cell = 0
pal[1][2] s[1..2] = BC: ends B and C differ; cell = 0
pal[2][3] s[2..3] = CD: ends C and D differ; cell = 0
pal[0][2] s[0..2] = ABC: ends A and C differ; cell = 0
pal[1][3] s[1..3] = BCD: ends B and D differ; cell = 0
pal[0][3] s[0..3] = ABCD: ends A and D differ; cell = 0
pal table, row i, column j (only j >= i)
     A B C D
  A: 1 0 0 0
  B: . 1 0 0
  C: . . 1 0
  D: . . . 1
cut[0] = -1
k = 1 (first 1 letters A): start cut[1] = 0
  last piece s[0..0] = A is a palindrome: cut[0] + 1 = 0 not better
  cut[1] = 0
k = 2 (first 2 letters AB): start cut[2] = 1
  last piece s[0..1] = AB is not a palindrome
  last piece s[1..1] = B is a palindrome: cut[1] + 1 = 1 not better
  cut[2] = 1
k = 3 (first 3 letters ABC): start cut[3] = 2
  last piece s[0..2] = ABC is not a palindrome
  last piece s[1..2] = BC is not a palindrome
  last piece s[2..2] = C is a palindrome: cut[2] + 1 = 2 not better
  cut[3] = 2
k = 4 (first 4 letters ABCD): start cut[4] = 3
  last piece s[0..3] = ABCD is not a palindrome
  last piece s[1..3] = BCD is not a palindrome
  last piece s[2..3] = CD is not a palindrome
  last piece s[3..3] = D is a palindrome: cut[3] + 1 = 3 not better
  cut[4] = 3
cut array: -1 0 1 2 3
answer cut[4] = 3
walk back from k = 4:
  last piece D (s[3..3]), go to k = 3
  last piece C (s[2..2]), go to k = 2
  last piece B (s[1..1]), go to k = 1
  last piece A (s[0..0]), go to k = 0
```

</details>

<Quiz id="q3" />

### Cost and edge cases {#lc132-cost}

The palindrome table has one cell for each pair $i \le j$, which is $n(n+1)/2$ cells, and each cell takes constant time because the inside is already known. For $n = 5$ that is 15 cells. The cut array does, for each $k$, up to $k$ tries, so the number of tries is $1 + 2 + \dots + n = n(n+1)/2$, which is also 15 for our word. The total time is $O(n^2)$. The program stores a square grid, so the space is $O(n^2)$, and the cut array adds only $O(n)$. If the palindrome test were done by scanning the piece inside the cut loop, each of the $n(n+1)/2$ tries would cost up to $n$ steps and the total would become $O(n^3)$, which is the reason for the first table.

Edge cases. The empty word has $n = 0$, and `cut[0]` would be $-1$, so the function returns 0 explicitly. A single letter and a word such as AA need 0 cuts. The word AB needs 1. A word of 20 equal letters needs 0 cuts although it can be cut in $2^{19}$ ways. A palindrome such as ABCBA needs 0, and a word of 8 different letters needs 7, which is $n - 1$. The word ABAB needs 1 cut, A | BAB.

> [!NOTE] Interview corner
> **What to say aloud.** "The brute force tries every first piece that is a palindrome and recurses, which is exponential: $2^{n-1}$ for equal letters. Two questions repeat, whether $s[i..j]$ is a palindrome and the fewest cuts for a prefix, so I use two tables. I fill the palindrome table by increasing length, because a piece depends on its inside. Then $cut[k]$ is the minimum of $cut[i] + 1$ over every $i$ where $s[i..k-1]$ is a palindrome, with $cut[0] = -1$ so that one whole piece costs 0. Time and space are both $O(n^2)$."
>
> **Usual follow-ups.** Print the pieces: store the winning $i$ for each $k$ and walk back, as the trace does. Use less memory: expand around each of the $2n - 1$ centres, odd and even, and relax $cut[end + 1]$ with $cut[start] + 1$ while expanding, which keeps the time at $O(n^2)$ and drops the grid. List every palindrome partition: that is backtracking with exponential output. Longest palindromic substring reads the same table. For a word of 100000 letters the square table does not fit, and a different method is needed.
>
> **Classic mistakes.** Calling the palindrome test inside the cut loop, which gives $O(n^3)$. Filling the grid row by row in the wrong order so the inside is not ready. Setting $cut[0] = 0$ and forgetting to subtract 1 at the end. Counting pieces instead of cuts. Handling lengths 1 and 2 wrongly, which is what `len < 3` covers. Returning `cut[n]` for an empty word. Using a greedy rule that cuts as soon as the current piece stops being a palindrome.

<Quiz id="q4" />

## Two tables, one answer {#lc132-summary}

The fewest cuts for a word comes from two tables that feed each other. The grid $pal$ answers "is this piece a palindrome" for every piece in constant time per cell, filled by increasing length. The array $cut$ answers "how many cuts does this prefix need" by trying every possible last piece and taking the cheapest, with $cut[0] = -1$ absorbing the case where the whole prefix is one piece. The brute force that tries every cutting needs $2^{n-1}$ steps for equal letters, and the tables need about $n^2$. As a practice exercise, trace ABABA by hand and then check that the answer is 0.

<Quiz id="q5" />
