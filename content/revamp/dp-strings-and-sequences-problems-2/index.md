---
title: "DP Strings and Sequences 2: Longest Shared Subsequence and Converting One Word to Another"
slug: "dp-strings-and-sequences-problems-2"
date: "2026-12-24"
updated: "2026-12-24"
description: "The longest common subsequence of two words and the fewest edits that turn one word into another, both solved with a table that has one string on each side. Each problem goes from brute force to the table, with a trace, the cost and the interview points."
tags: [data-structures, algorithms, interview-problems, dp-strings-and-sequences, c]
series: "Data Structures and Algorithms"
series_order: 165
teaches: [lc1143-longest-common-subsequence, lc72-edit-distance]
mentions: [zero-one-knapsack, longest-common-subsequence, edit-distance]
prerequisites: [dynamic-programming-patterns, dp-strings-and-sequences-problems-1]
merged_from: []
---

Both problems in this chapter use the same picture. With one string, the [dynamic programming patterns chapter](/dynamic-programming-patterns) and the [previous chapter](/dp-strings-and-sequences-problems-1) gave each position a small question, such as "the best run that ends here". With two strings x and y the question carries a pair of positions: $t[i][j]$ answers it for the first $i$ letters of x and the first $j$ letters of y. The table is a grid with one word along each side. Row 0 and column 0 stand for empty prefixes and hold the base cases. Cell $(i, j)$ reads only three neighbours, the cell up and to the left, the cell above and the cell to the left, so a double loop from the top row down and from left to right fills every cell after its neighbours. The answer is in the bottom-right corner.

The theory behind the two problems is in the sections on the [longest common subsequence](/dynamic-programming-patterns#lcs) and on [edit distance](/dynamic-programming-patterns#edit-distance). Here we solve one example of each from start to finish: first the length of the longest sequence of letters two words share in the same order, then the fewest edits that turn one word into the other.

## What two words share, in order {#lc1143}

Practise it on LeetCode: 1143. Longest Common Subsequence.

A **subsequence** of a word keeps some of its letters, in their original order, and skips the rest. The skipped letters need not be next to each other, so a subsequence is more general than a substring. Given two words, the task is to find the length of the longest word that is a subsequence of both. The program below also prints one such word.

Our example is x = PLANTED, which has 7 letters, and y = PLATES, which has 6 letters. The answer is 5, and the shared word is PLATE. In PLANTED the letters P, L, A, T and E appear in this order with the N skipped and the D left out at the end. In PLATES the same five letters appear in the same order and only the final S is left out. The whole of PLATES cannot be shared, because PLANTED has no S.

### Brute force {#lc1143-brute}

Choose every subset of the positions of x, which gives every subsequence of x, and keep the ones that are also a subsequence of y. The longest survivor is the answer. A word with m letters has $2^m$ subsets. Each subset takes about m steps to build and about n steps to test against y, so the total work is proportional to $2^m (m + n)$. For PLANTED that is only 128 subsets, which is fine. For two words of 40 letters the loop would need more than a trillion subsets, and the program would not finish in any useful time.

<details><summary>Brute force program</summary>

```c title="lcs_brute.c"
#include <stdio.h>
#include <string.h>

/* Brute force: every subsequence of x (2 to the power
   m choices of letters, m <= 20), keep it when it is
   also a subsequence of y, remember the longest. */
static int is_subseq(const char *s, int len, const char *y)
{
    int i = 0;
    while (*y != '\0' && i < len) {
        if (*y == s[i])
            i++;
        y++;
    }
    return i == len;
}

int lcs_brute(const char *x, const char *y)
{
    int m = (int)strlen(x), best = 0, i, len;
    unsigned long mask;
    char s[32];
    for (mask = 0; mask < (1UL << m); mask++) {
        len = 0;
        for (i = 0; i < m; i++)
            if (mask >> i & 1UL)
                s[len++] = x[i];
        if (len > best && is_subseq(s, len, y))
            best = len;
    }
    return best;
}

int main(void)
{
    printf("%d\n", lcs_brute("PLANTED", "PLATES"));
    return 0;
}
```

```text output-of="lcs_brute.c"
5
```

</details>

### The key observation {#lc1143-idea}

Look at the last letters of the two prefixes, x[i - 1] and y[j - 1]. The shift by one is there because C counts letters from 0 while the table counts prefix lengths from 1.

If the two letters are equal, that letter can end the best common subsequence of the two prefixes, and what comes before it is a best common subsequence of the two shorter prefixes. So $t[i][j] = t[i-1][j-1] + 1$. If the letters differ, at least one of them is not used in the answer. Either the last letter of x is dropped, which leaves $t[i-1][j]$, or the last letter of y is dropped, which leaves $t[i][j-1]$. The better of the two is the answer for the cell. An empty word shares nothing with any word, so row 0 and column 0 are all zero.

Every prefix pair is solved once and each answer is written down, so the exponential search collapses into a table with $(m+1)(n+1)$ cells.

### The solution in C {#lc1143-code}

The function fills the table and then, if the caller passes a buffer, walks back through it to write out one shared word. The program defines the size limit `MAXS` as 40, so the words may have up to 40 letters. The first part sets the base cases and fills the table.

```c id="lc1143-core"
/* t[i][j] = length of the longest common subsequence
   of the first i letters of x and the first j of y.
   If out is not NULL, one such subsequence is
   written there. Returns the length. */
int lcs(const char *x, const char *y, char *out)
{
    int t[MAXS + 1][MAXS + 1];
    int m = (int)strlen(x), n = (int)strlen(y);
    int i, j, k;
    for (i = 0; i <= m; i++)
        t[i][0] = 0;
    for (j = 0; j <= n; j++)
        t[0][j] = 0;
    for (i = 1; i <= m; i++)
        for (j = 1; j <= n; j++)
            if (x[i - 1] == y[j - 1])
                t[i][j] = t[i - 1][j - 1] + 1;
            else if (t[i - 1][j] >= t[i][j - 1])
                t[i][j] = t[i - 1][j];
            else
                t[i][j] = t[i][j - 1];
```

The second part walks back from the corner. At a cell where the letters match, that letter belongs to the answer, so it is stored from the end of the buffer towards the front and the walk moves diagonally. At a cell where they differ, the walk moves to whichever neighbour holds the larger value, and prefers the cell above when the two are equal. A different tie rule would give another word of the same length.

```c id="lc1143-core-b"
    if (out != NULL) {
        k = t[m][n];
        out[k] = '\0';
        i = m;
        j = n;
        while (i > 0 && j > 0)
            if (x[i - 1] == y[j - 1]) {
                out[--k] = x[i - 1];
                i--;
                j--;
            } else if (t[i - 1][j] >= t[i][j - 1])
                i--;
            else
                j--;
    }
    return t[m][n];
}
```

<details><summary>Full program</summary>

```c title="lcs.c"
#include <stdio.h>
#include <string.h>

#define MAXS 40

/* t[i][j] = length of the longest common subsequence
   of the first i letters of x and the first j of y.
   If out is not NULL, one such subsequence is
   written there. Returns the length. */
int lcs(const char *x, const char *y, char *out)
{
    int t[MAXS + 1][MAXS + 1];
    int m = (int)strlen(x), n = (int)strlen(y);
    int i, j, k;
    for (i = 0; i <= m; i++)
        t[i][0] = 0;
    for (j = 0; j <= n; j++)
        t[0][j] = 0;
    for (i = 1; i <= m; i++)
        for (j = 1; j <= n; j++)
            if (x[i - 1] == y[j - 1])
                t[i][j] = t[i - 1][j - 1] + 1;
            else if (t[i - 1][j] >= t[i][j - 1])
                t[i][j] = t[i - 1][j];
            else
                t[i][j] = t[i][j - 1];
    if (out != NULL) {
        k = t[m][n];
        out[k] = '\0';
        i = m;
        j = n;
        while (i > 0 && j > 0)
            if (x[i - 1] == y[j - 1]) {
                out[--k] = x[i - 1];
                i--;
                j--;
            } else if (t[i - 1][j] >= t[i][j - 1])
                i--;
            else
                j--;
    }
    return t[m][n];
}

int main(void)
{
    char s[MAXS + 1];
    int len = lcs("PLANTED", "PLATES", s);
    printf("%d %s\n", len, s);
    return 0;
}
```

</details>

```text id="lc1143-out" output-of="lcs.c"
5 PLATE
```

<SeeLink src="verify/see/lcs.c" output="lc1143-out" label="Step through this in See" />

### Trace on our example {#lc1143-trace}

The trace lists every cell in the order the loops fill it. Row 1 is the letter P of PLANTED. The first cell $t[1][1]$ compares P with P, which match, so it takes the diagonal value 0 and adds 1. The rest of row 1 sees P against L, A, T, E and S. These differ, so each cell copies the larger of up and left, which keeps the 1 going to the right.

The next matches lie on a diagonal. L matches the second letter of PLATES, so $t[2][2] = t[1][1] + 1 = 2$, and A matches the third letter, so $t[3][3] = 3$. The N of PLANTED matches nothing, so row 4 repeats row 3. The T in row 5 meets the T of PLATES at column 4, and $t[5][4] = t[4][3] + 1 = 4$. The E in row 6 meets the E at column 5 and gives $t[6][5] = t[5][4] + 1 = 5$. The D in row 7 matches nothing, so the corner $t[7][6]$ is 5.

The walk back starts at that corner. D differs from S, and the cell above holds 5 while the cell to the left also holds 5, so the tie rule moves up. E differs from S, and now the left neighbour holds 5 against 4 above, so the walk moves left. At $(6, 5)$ the letters are both E, which is the last letter of the answer. Then T matches T, N differs from A and the walk moves up, and A, L and P each match in turn. Reading the taken letters from the last to the first gives PLATE.

<details><summary>Trace of the run</summary>

```text id="lc1143-trace" output-of="lcs_trace.c"
t[1][1]: x[0] = P, y[0] = P: same, t[0][0] + 1 = 1
t[1][2]: x[0] = P, y[1] = L: different, up t[0][2] = 0, left t[1][1] = 1, max = 1
t[1][3]: x[0] = P, y[2] = A: different, up t[0][3] = 0, left t[1][2] = 1, max = 1
t[1][4]: x[0] = P, y[3] = T: different, up t[0][4] = 0, left t[1][3] = 1, max = 1
t[1][5]: x[0] = P, y[4] = E: different, up t[0][5] = 0, left t[1][4] = 1, max = 1
t[1][6]: x[0] = P, y[5] = S: different, up t[0][6] = 0, left t[1][5] = 1, max = 1
t[2][1]: x[1] = L, y[0] = P: different, up t[1][1] = 1, left t[2][0] = 0, max = 1
t[2][2]: x[1] = L, y[1] = L: same, t[1][1] + 1 = 2
t[2][3]: x[1] = L, y[2] = A: different, up t[1][3] = 1, left t[2][2] = 2, max = 2
t[2][4]: x[1] = L, y[3] = T: different, up t[1][4] = 1, left t[2][3] = 2, max = 2
t[2][5]: x[1] = L, y[4] = E: different, up t[1][5] = 1, left t[2][4] = 2, max = 2
t[2][6]: x[1] = L, y[5] = S: different, up t[1][6] = 1, left t[2][5] = 2, max = 2
t[3][1]: x[2] = A, y[0] = P: different, up t[2][1] = 1, left t[3][0] = 0, max = 1
t[3][2]: x[2] = A, y[1] = L: different, up t[2][2] = 2, left t[3][1] = 1, max = 2
t[3][3]: x[2] = A, y[2] = A: same, t[2][2] + 1 = 3
t[3][4]: x[2] = A, y[3] = T: different, up t[2][4] = 2, left t[3][3] = 3, max = 3
t[3][5]: x[2] = A, y[4] = E: different, up t[2][5] = 2, left t[3][4] = 3, max = 3
t[3][6]: x[2] = A, y[5] = S: different, up t[2][6] = 2, left t[3][5] = 3, max = 3
t[4][1]: x[3] = N, y[0] = P: different, up t[3][1] = 1, left t[4][0] = 0, max = 1
t[4][2]: x[3] = N, y[1] = L: different, up t[3][2] = 2, left t[4][1] = 1, max = 2
t[4][3]: x[3] = N, y[2] = A: different, up t[3][3] = 3, left t[4][2] = 2, max = 3
t[4][4]: x[3] = N, y[3] = T: different, up t[3][4] = 3, left t[4][3] = 3, max = 3
t[4][5]: x[3] = N, y[4] = E: different, up t[3][5] = 3, left t[4][4] = 3, max = 3
t[4][6]: x[3] = N, y[5] = S: different, up t[3][6] = 3, left t[4][5] = 3, max = 3
t[5][1]: x[4] = T, y[0] = P: different, up t[4][1] = 1, left t[5][0] = 0, max = 1
t[5][2]: x[4] = T, y[1] = L: different, up t[4][2] = 2, left t[5][1] = 1, max = 2
t[5][3]: x[4] = T, y[2] = A: different, up t[4][3] = 3, left t[5][2] = 2, max = 3
t[5][4]: x[4] = T, y[3] = T: same, t[4][3] + 1 = 4
t[5][5]: x[4] = T, y[4] = E: different, up t[4][5] = 3, left t[5][4] = 4, max = 4
t[5][6]: x[4] = T, y[5] = S: different, up t[4][6] = 3, left t[5][5] = 4, max = 4
t[6][1]: x[5] = E, y[0] = P: different, up t[5][1] = 1, left t[6][0] = 0, max = 1
t[6][2]: x[5] = E, y[1] = L: different, up t[5][2] = 2, left t[6][1] = 1, max = 2
t[6][3]: x[5] = E, y[2] = A: different, up t[5][3] = 3, left t[6][2] = 2, max = 3
t[6][4]: x[5] = E, y[3] = T: different, up t[5][4] = 4, left t[6][3] = 3, max = 4
t[6][5]: x[5] = E, y[4] = E: same, t[5][4] + 1 = 5
t[6][6]: x[5] = E, y[5] = S: different, up t[5][6] = 4, left t[6][5] = 5, max = 5
t[7][1]: x[6] = D, y[0] = P: different, up t[6][1] = 1, left t[7][0] = 0, max = 1
t[7][2]: x[6] = D, y[1] = L: different, up t[6][2] = 2, left t[7][1] = 1, max = 2
t[7][3]: x[6] = D, y[2] = A: different, up t[6][3] = 3, left t[7][2] = 2, max = 3
t[7][4]: x[6] = D, y[3] = T: different, up t[6][4] = 4, left t[7][3] = 3, max = 4
t[7][5]: x[6] = D, y[4] = E: different, up t[6][5] = 5, left t[7][4] = 4, max = 5
t[7][6]: x[6] = D, y[5] = S: different, up t[6][6] = 5, left t[7][5] = 5, max = 5
table, row i = 0..7, column j = 0..6
  -: 0 0 0 0 0 0 0
  P: 0 1 1 1 1 1 1
  L: 0 1 2 2 2 2 2
  A: 0 1 2 3 3 3 3
  N: 0 1 2 3 3 3 3
  T: 0 1 2 3 4 4 4
  E: 0 1 2 3 4 5 5
  D: 0 1 2 3 4 5 5
walk back from (7,6)
  (7,6): D != S, up is 5 >= left 5, go up to (6,6)
  (6,6): E != S, left is 5 > up 4, go left to (6,5)
  (6,5): E = E, take it, go to (5,4)
  (5,4): T = T, take it, go to (4,3)
  (4,3): N != A, up is 3 >= left 2, go up to (3,3)
  (3,3): A = A, take it, go to (2,2)
  (2,2): L = L, take it, go to (1,1)
  (1,1): P = P, take it, go to (0,0)
answer 5 PLATE
```

</details>

### Cost and edge cases {#lc1143-cost}

The table has $(m+1)(n+1)$ cells, which is 56 for our example because the grid is 8 rows by 7 columns, and each cell takes a constant number of steps. The time is therefore $\Theta(mn)$, compared with $2^m (m + n)$ for the brute force. The table needs $\Theta(mn)$ space. When only the length is wanted, row $i$ depends only on row $i - 1$, so two rows are enough and the space drops to the length of the shorter word, but the walk back needs the whole table.

Edge cases are easy to check by hand with the program's rules.

- Two empty words, or one empty word, give 0, because row 0 and column 0 are zero.
- The words A and A give 1. The words A and B give 0, since nothing is shared.
- AAAA and AA give 2. Repeated letters cost nothing extra: the shorter word is already a subsequence.
- ABC and CBA give 1. Each letter is shared, but only one of them can be kept without breaking the order.
- Two identical words give their whole length.

> [!NOTE] Interview corner
> **Say aloud:** "The state is $t[i][j]$, the longest common subsequence of the first $i$ letters of x and the first $j$ letters of y. If the last letters match, take the diagonal and add 1. Otherwise take the larger of up and left. An empty prefix gives 0 and the answer is the corner. Time and space are both m times n."
>
> **Follow-ups:** print the subsequence itself (the walk back above). Cut the space to one or two rows (the walk back is then lost). Longest common substring, where a mismatch resets the cell to 0 and the answer is the largest cell. The shortest word that has both as subsequences, which has $m + n - t[m][n]$ letters. The fewest insertions and deletions that make the words equal, which is $m + n - 2\,t[m][n]$.
>
> **Classic mistakes:** reading x[i] where x[i - 1] is meant, which runs one letter past the end. Making the table m by n and not $(m+1)$ by $(n+1)$. Mixing up subsequence with substring. Leaving out the tie rule in the walk back.

<Quiz id="q1" />

<Quiz id="q2" />

## The fewest edits {#lc72}

Practise it on LeetCode: 72. Edit Distance.

An **edit** is one of three operations on a word: insert a letter anywhere, delete a letter, or replace one letter by another. The task is to find the fewest edits that turn a word x into a word y.

Our example turns x = CASTLE into y = CRATES, two words of 6 letters each. The answer is 4. A first guess is to replace the letters that disagree position by position: C A S T L E against C R A T E S differ in 4 positions, so 4 replacements work. The table shows that nothing shorter exists, and the brute force below agrees.

Insertions and deletions matter when the words are shifted against each other. PLANTED becomes PLATES with 2 edits, delete the N and replace the D by an S, while replacing position by position would change almost every letter.

### Brute force {#lc72-brute}

Look at the last letters of the two words. If they are equal they cost nothing, and the problem shrinks to the words without them. If they differ, the last edit is one of three: replace (drop both letters), delete the last letter of x (drop it from x only), or insert the last letter of y (drop it from y only). Try all three and keep the cheapest, plus 1. When one word is empty, the cost is the length of the other, because the remaining letters are all deleted or all inserted.

The program has no memory, so it solves the same pair of prefixes over and over. Every mismatch makes 3 calls. For two words of 6 letters with no letter in common, the program makes 13,483 calls, for 10 letters 12,146,179 calls, and for 20 letters about 390 trillion. Yet there are only 49 different pairs of prefixes at length 6, since each word has 7 prefixes counting the empty one, and only 441 at length 20.

<details><summary>Brute force program</summary>

```c title="edit_distance_brute.c"
#include <stdio.h>
#include <string.h>

/* Brute force: look at the last letters. If they are
   equal drop both. If not, try all three edits and
   keep the cheapest. No memory, so the same pair of
   prefixes is solved again and again. */
static int edit(const char *x, int m, const char *y, int n)
{
    int a, b, c, best;
    if (m == 0)
        return n;
    if (n == 0)
        return m;
    if (x[m - 1] == y[n - 1])
        return edit(x, m - 1, y, n - 1);
    a = edit(x, m - 1, y, n - 1);
    b = edit(x, m - 1, y, n);
    c = edit(x, m, y, n - 1);
    best = a < b ? a : b;
    if (c < best)
        best = c;
    return best + 1;
}

int edit_distance_brute(const char *x, const char *y)
{
    return edit(x, (int)strlen(x), y, (int)strlen(y));
}

int main(void)
{
    printf("%d\n", edit_distance_brute("CASTLE", "CRATES"));
    return 0;
}
```

```text output-of="edit_distance_brute.c"
4
```

</details>

### The key observation {#lc72-idea}

This is the same observation as before, with a number in the cell. Let $t[i][j]$ be the fewest edits that turn the first $i$ letters of x into the first $j$ letters of y.

If the last letters are equal, they need no edit and $t[i][j] = t[i-1][j-1]$. Otherwise the last operation is one of three. A replace costs $t[i-1][j-1]$ for the rest, a delete of x's last letter costs $t[i-1][j]$, and an insert of y's last letter costs $t[i][j-1]$. Take the smallest and add 1 for the operation itself.

The base cases have a meaning too. Turning $i$ letters into nothing takes $i$ deletes, so $t[i][0] = i$. Turning nothing into $j$ letters takes $j$ inserts, so $t[0][j] = j$. In the table, the diagonal neighbour is the replace, the cell above is the delete and the cell to the left is the insert.

### The solution in C {#lc72-code}

The function sets the two base cases, then fills the grid with the double loop. `MAXS` is again 40.

```c id="lc72-core"
/* t[i][j] = fewest edits that turn the first i letters
   of x into the first j letters of y. An edit is one
   insert, one delete or one replace of a letter. */
int edit_distance(const char *x, const char *y)
{
    int t[MAXS + 1][MAXS + 1];
    int m = (int)strlen(x), n = (int)strlen(y);
    int i, j, best;
    for (i = 0; i <= m; i++)
        t[i][0] = i;
    for (j = 0; j <= n; j++)
        t[0][j] = j;
```

When the letters match, the cell copies its diagonal neighbour. Otherwise the code starts from the diagonal value, lowers it if the cell above or the cell to the left is smaller, and adds 1.

```c id="lc72-core-b"
    for (i = 1; i <= m; i++)
        for (j = 1; j <= n; j++)
            if (x[i - 1] == y[j - 1])
                t[i][j] = t[i - 1][j - 1];
            else {
                best = t[i - 1][j - 1];
                if (t[i - 1][j] < best)
                    best = t[i - 1][j];
                if (t[i][j - 1] < best)
                    best = t[i][j - 1];
                t[i][j] = best + 1;
            }
    return t[m][n];
}
```

<details><summary>Full program</summary>

```c title="edit_distance.c"
#include <stdio.h>
#include <string.h>

#define MAXS 40

/* t[i][j] = fewest edits that turn the first i letters
   of x into the first j letters of y. An edit is one
   insert, one delete or one replace of a letter. */
int edit_distance(const char *x, const char *y)
{
    int t[MAXS + 1][MAXS + 1];
    int m = (int)strlen(x), n = (int)strlen(y);
    int i, j, best;
    for (i = 0; i <= m; i++)
        t[i][0] = i;
    for (j = 0; j <= n; j++)
        t[0][j] = j;
    for (i = 1; i <= m; i++)
        for (j = 1; j <= n; j++)
            if (x[i - 1] == y[j - 1])
                t[i][j] = t[i - 1][j - 1];
            else {
                best = t[i - 1][j - 1];
                if (t[i - 1][j] < best)
                    best = t[i - 1][j];
                if (t[i][j - 1] < best)
                    best = t[i][j - 1];
                t[i][j] = best + 1;
            }
    return t[m][n];
}

int main(void)
{
    printf("%d\n", edit_distance("CASTLE", "CRATES"));
    return 0;
}
```

</details>

```text id="lc72-out" output-of="edit_distance.c"
4
```

<SeeLink src="verify/see/edit_distance.c" output="lc72-out" label="Step through this in See" />

### Trace on our example {#lc72-trace}

The first column and the first row hold the base cases 0 to 6, so the loop begins at $t[1][1]$. C meets C there and the cell copies the diagonal value 0. In the next cell C meets R. The replace option costs 1, the delete option 2 and the insert option 0, so the cell is $0 + 1 = 1$. The insert option is cheap here because C has already been matched, and R is the one extra letter.

Matches appear where the words line up. A meets A at $t[2][3]$ and copies $t[1][2] = 1$. S meets S at $t[3][6]$ and copies $t[2][5] = 3$. T meets T at $t[4][4]$ and copies $t[3][3] = 2$. E meets E at $t[6][5]$ and copies $t[5][4] = 3$. Everywhere else the cell takes the cheapest of three neighbours and adds 1.

The last cell $t[6][6]$ compares E with S. The replace option costs 3, the delete option 4 and the insert option 3, so the smallest is 3 and the cell holds 4. That is the answer.

<details><summary>Trace of the run</summary>

```text id="lc72-trace" output-of="edit_distance_trace.c"
t[1][1]: x[0] = C, y[0] = C: same, copy diagonal t[0][0] = 0
t[1][2]: x[0] = C, y[1] = R: different, replace 1, delete 2, insert 0, min + 1 = 1
t[1][3]: x[0] = C, y[2] = A: different, replace 2, delete 3, insert 1, min + 1 = 2
t[1][4]: x[0] = C, y[3] = T: different, replace 3, delete 4, insert 2, min + 1 = 3
t[1][5]: x[0] = C, y[4] = E: different, replace 4, delete 5, insert 3, min + 1 = 4
t[1][6]: x[0] = C, y[5] = S: different, replace 5, delete 6, insert 4, min + 1 = 5
t[2][1]: x[1] = A, y[0] = C: different, replace 1, delete 0, insert 2, min + 1 = 1
t[2][2]: x[1] = A, y[1] = R: different, replace 0, delete 1, insert 1, min + 1 = 1
t[2][3]: x[1] = A, y[2] = A: same, copy diagonal t[1][2] = 1
t[2][4]: x[1] = A, y[3] = T: different, replace 2, delete 3, insert 1, min + 1 = 2
t[2][5]: x[1] = A, y[4] = E: different, replace 3, delete 4, insert 2, min + 1 = 3
t[2][6]: x[1] = A, y[5] = S: different, replace 4, delete 5, insert 3, min + 1 = 4
t[3][1]: x[2] = S, y[0] = C: different, replace 2, delete 1, insert 3, min + 1 = 2
t[3][2]: x[2] = S, y[1] = R: different, replace 1, delete 1, insert 2, min + 1 = 2
t[3][3]: x[2] = S, y[2] = A: different, replace 1, delete 1, insert 2, min + 1 = 2
t[3][4]: x[2] = S, y[3] = T: different, replace 1, delete 2, insert 2, min + 1 = 2
t[3][5]: x[2] = S, y[4] = E: different, replace 2, delete 3, insert 2, min + 1 = 3
t[3][6]: x[2] = S, y[5] = S: same, copy diagonal t[2][5] = 3
t[4][1]: x[3] = T, y[0] = C: different, replace 3, delete 2, insert 4, min + 1 = 3
t[4][2]: x[3] = T, y[1] = R: different, replace 2, delete 2, insert 3, min + 1 = 3
t[4][3]: x[3] = T, y[2] = A: different, replace 2, delete 2, insert 3, min + 1 = 3
t[4][4]: x[3] = T, y[3] = T: same, copy diagonal t[3][3] = 2
t[4][5]: x[3] = T, y[4] = E: different, replace 2, delete 3, insert 2, min + 1 = 3
t[4][6]: x[3] = T, y[5] = S: different, replace 3, delete 3, insert 3, min + 1 = 4
t[5][1]: x[4] = L, y[0] = C: different, replace 4, delete 3, insert 5, min + 1 = 4
t[5][2]: x[4] = L, y[1] = R: different, replace 3, delete 3, insert 4, min + 1 = 4
t[5][3]: x[4] = L, y[2] = A: different, replace 3, delete 3, insert 4, min + 1 = 4
t[5][4]: x[4] = L, y[3] = T: different, replace 3, delete 2, insert 4, min + 1 = 3
t[5][5]: x[4] = L, y[4] = E: different, replace 2, delete 3, insert 3, min + 1 = 3
t[5][6]: x[4] = L, y[5] = S: different, replace 3, delete 4, insert 3, min + 1 = 4
t[6][1]: x[5] = E, y[0] = C: different, replace 5, delete 4, insert 6, min + 1 = 5
t[6][2]: x[5] = E, y[1] = R: different, replace 4, delete 4, insert 5, min + 1 = 5
t[6][3]: x[5] = E, y[2] = A: different, replace 4, delete 4, insert 5, min + 1 = 5
t[6][4]: x[5] = E, y[3] = T: different, replace 4, delete 3, insert 5, min + 1 = 4
t[6][5]: x[5] = E, y[4] = E: same, copy diagonal t[5][4] = 3
t[6][6]: x[5] = E, y[5] = S: different, replace 3, delete 4, insert 3, min + 1 = 4
table, row i = 0..6, column j = 0..6
  -: 0 1 2 3 4 5 6
  C: 1 0 1 2 3 4 5
  A: 2 1 1 1 2 3 4
  S: 3 2 2 2 2 3 3
  T: 4 3 3 3 2 3 4
  L: 5 4 4 4 3 3 4
  E: 6 5 5 5 4 3 4
answer 4
```

</details>

### Cost and edge cases {#lc72-cost}

There are $(m+1)(n+1)$ cells and each is filled with a constant number of comparisons, so the time is $\Theta(mn)$ and the table takes the same amount of space. As with the first problem, row $i$ depends only on row $i - 1$, so two rows are enough when only the number is needed. The brute force makes about three times as many calls at every extra letter, which is exponential in $m + n$.

Edge cases follow from the base rows.

- An empty word to ABC costs 3 inserts, and ABC to an empty word costs 3 deletes.
- Two identical words cost 0, since every cell copies its diagonal.
- A to B costs 1, one replace.
- AAAA to AA costs 2, two deletes.
- ABC to CBA costs 2, replacing the first and the last letter. A greedy rule that fixes the first wrong letter and moves on is not a proof, so the table is needed to be sure no shorter plan exists.

> [!NOTE] Interview corner
> **Say aloud:** "The state is $t[i][j]$, the fewest edits from the first $i$ letters of x to the first $j$ letters of y. Equal last letters copy the diagonal. Otherwise take the smallest of replace, delete and insert, which are the diagonal, up and left cells, and add 1. The first row and column hold the lengths of the prefixes. The answer is the corner, in time and space m times n."
>
> **Follow-ups:** print the edits themselves by walking back from the corner and following the neighbour that gave each minimum. Reduce the space to two rows. Give the three operations different costs, which only changes the numbers added. Allow only insertions and deletions, in which case the answer is $m + n - 2$ times the length of the longest common subsequence.
>
> **Classic mistakes:** setting the first row and column to 0 when they should hold the prefix lengths. Adding 1 when the letters are equal. Forgetting one of the three neighbours. Reading x[i] instead of x[i - 1].

<Quiz id="q3" />

<Quiz id="q4" />

<Quiz id="q5" />

## One grid, two questions {#two-strings}

Both problems build a grid with one word on each side and fill it from its three upper-left neighbours. The longest common subsequence adds 1 along a diagonal when the letters match and takes the larger neighbour when they do not, so its base cells are 0. Edit distance copies the diagonal when the letters match and takes the smallest neighbour plus 1 when they do not, so its base cells are the prefix lengths. For PLANTED and PLATES the first grid gives a shared length of 5 and the second gives 2 edits. In both cases the work drops from exponential to proportional to $mn$.

A good practice exercise is to take SUNDAY and SATURDAY, fill both tables by hand and compare the results with the program. The two tables are related, which makes a useful check: if only inserts and deletes are allowed, the cost is $m + n - 2\,t[m][n]$ using the first table.
