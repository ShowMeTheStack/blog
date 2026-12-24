---
title: "Strings, Round 2, 5: Zigzag Row Reading and Describing the Previous Term"
slug: "strings-problems-5"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two string problems that read a string in a new order: a zigzag over rows is read row by row by jumping through the string with a fixed period, and the say-what-you-see sequence is built term by term by describing runs of equal digits."
tags: [data-structures, algorithms, interview-problems, strings, c]
series: "Data Structures and Algorithms"
series_order: 284
teaches: [lc6-zigzag-conversion, lc38-count-and-say]
mentions: [string-matching-problem, naive-matching, rabin-karp, rolling-hash]
prerequisites: [string-matching, strings-problems-4]
merged_from: []
---

Both problems in this chapter belong to the same family as the earlier ones in this series: a C string is an array of characters ended by `'\0'`, `s[i]` is one character, and the solution is one pass in which each character, together with its neighbour or a counter, decides what to write. The [string matching](/string-matching#naive) chapter compared a pattern with a text one character at a time, and [the previous chapter](/strings-problems-4) wrote a number as Roman numerals and parsed a number from text. Here the characters are written out in a new order. The first problem prints a string row by row after it has been laid out in a zigzag, and the second describes a string run by run, again and again.

## Writing a string in zigzag rows and reading them back {#lc6}

Practise it on LeetCode: 6. Zigzag Conversion.

Write a string on a page in a zigzag. The first character goes at the top of the first column, and each following character goes one row lower, until the last row is reached. From there the writing climbs a diagonal, one row up and one column to the right per character, until the top row is reached, and then it goes down again. When all characters are written, the answer is the page read row by row, left to right.

Take the string `ALGORITHMS`, which has 10 characters, and 3 rows. The letters A, L and G go down the first column, O climbs the diagonal, R, I and T go down the next column, H climbs, and M and S go down the last one. The page looks like this:

```text
A   R   M
L O I H S
G   T
```

Reading the rows in order gives `ARM`, then `LOIHS`, then `GT`, so the answer is `ARMLOIHSGT`. With 4 rows the same string gives `ATLIHGRMOS`, and with 1 row nothing zigzags at all and the answer is the string itself.

### Brute force {#lc6-brute}

The statement can be followed literally. Allocate a grid with `r` rows and `n` columns filled with blanks, keep a current row and column and a flag that says whether the writing goes down or up, and place the characters one at a time. Going down, the row increases; at the last row the direction flips and each step moves up one row and right one column; at row 0 it flips back. Finally, read each row of the grid and skip the blanks.

The cost is the size of the grid. The grid has $r \cdot n$ cells, every cell is cleared and every cell is visited when the rows are read, so the time is $\Theta(rn)$ and so is the memory. For `ALGORITHMS` in 3 rows that is 30 cells for 10 letters, which is harmless. A string of 1000 characters in 1000 rows would need a million cells to produce an answer of only 1000 characters.

<details><summary>Brute force program</summary>

```c title="zigzag_brute.c"
/* Brute force: draw the zigzag for real in an r x n grid of
   characters (a blank where nothing is written), one
   character at a time, moving down a column and then up
   the diagonal; then read the grid row by row, skipping
   the blanks. Theta(r n) cells written and read. */
#include <stdio.h>
#include <string.h>

#define MAXR 64
#define MAXN 256

void zigzag_brute(const char *s, int r, char *out)
{
    static char grid[MAXR][MAXN];
    int n = (int)strlen(s), row = 0, col = 0, down = 1;
    int i, k, m = 0;

    memset(grid, ' ', sizeof grid);
    for (i = 0; i < n; i++) {
        grid[row][col] = s[i];
        if (r == 1) {
            col++;
            continue;
        }
        if (down) {
            if (row == r - 1) {
                down = 0;
                row--;
                col++;
            } else
                row++;
        } else {
            if (row == 0) {
                down = 1;
                row++;
            } else {
                row--;
                col++;
            }
        }
    }
    for (k = 0; k < r; k++)
        for (i = 0; i <= col && i < n; i++)
            if (grid[k][i] != ' ')
                out[m++] = grid[k][i];
    out[m] = '\0';
}

int main(void)
{
    char out[64];

    zigzag_brute("ALGORITHMS", 3, out);
    printf("ALGORITHMS in 3 rows: %s\n", out);
    zigzag_brute("ALGORITHMS", 4, out);
    printf("ALGORITHMS in 4 rows: %s\n", out);
    zigzag_brute("ALGORITHMS", 1, out);
    printf("ALGORITHMS in 1 row:  %s\n", out);
    return 0;
}
```

```text output-of="zigzag_brute.c"
ALGORITHMS in 3 rows: ARMLOIHSGT
ALGORITHMS in 4 rows: ATLIHGRMOS
ALGORITHMS in 1 row:  ALGORITHMS
```

</details>

### The key observation {#lc6-idea}

The zigzag repeats. One trip down the first column and one climb up the diagonal write $r$ characters going down and $r - 2$ characters going up, because the top and bottom rows are not written twice. So the picture has a period of

$$\text{cycle} = r + (r - 2) = 2r - 2$$

characters. For 3 rows the period is 4, and for 4 rows it is 6. Characters whose indices differ by a multiple of the period sit in the same row.

That fixes where every row gets its characters. Row 0 receives `s[0]`, `s[cycle]`, `s[2*cycle]` and so on. The last row, `r - 1`, receives `s[r-1]`, `s[r-1+cycle]` and so on. A middle row `k` receives two characters per period. The first is the down-stroke character `s[j]` at index `j = k + t * cycle`. The second is the up-stroke character of the same period, which sits $k$ places before the end of the period, at index `(t + 1) * cycle - k`. In terms of `j` this is `j + cycle - 2k`, because $j + \text{cycle} - 2k = (k + t \cdot \text{cycle}) + \text{cycle} - 2k = (t+1)\,\text{cycle} - k$.

So the grid is unnecessary. For each row in turn, jump through the string by `cycle` and copy the characters, adding the up-stroke character on middle rows. Two cases need care. With 1 row the period is 0 and a jump by 0 would never end, and with `r >= n` every character is alone in its own row of the first column. In both cases the answer is the string unchanged.

<Quiz id="q1" />

### The solution in C {#lc6-code}

The function follows that description. It computes the period, handles the two special cases first, and then fills `out` row by row.

The outer loop runs over the rows `k`. The inner loop starts at `j = k`, the first down-stroke character of that row, and adds `cycle` each time. Every down-stroke character is copied. The index `i = j + cycle - 2 * k` is the up-stroke character of the same period. It exists only on middle rows, which is what `k > 0 && k < r - 1` tests, and only if it lies inside the string, which is what `i < n` tests. Without the second test the last, partial period would read past the end of the string. The final line ends the output with `'\0'`.

```c id="lc6-core"
void zigzag(const char *s, int r, char *out)
{
    int n = (int)strlen(s);
    int cycle = 2 * r - 2, k, j, i, m = 0;

    if (r == 1 || r >= n) {
        strcpy(out, s);
        return;
    }
    for (k = 0; k < r; k++) {
        for (j = k; j < n; j += cycle) {
            out[m++] = s[j];
            i = j + cycle - 2 * k;
            if (k > 0 && k < r - 1 && i < n)
                out[m++] = s[i];
        }
    }
    out[m] = '\0';
}
```

<details><summary>Full program</summary>

```c title="zigzag.c"
/* Writes s in r zigzag rows (down a column, then up the
   diagonal) and reads the rows one after another. The
   pattern repeats every cycle = 2r - 2 characters: row k
   holds s[j] for j = k, k + cycle, ... and the middle rows
   also hold the up-stroke character s[j + cycle - 2k]. */
#include <stdio.h>
#include <string.h>

void zigzag(const char *s, int r, char *out)
{
    int n = (int)strlen(s);
    int cycle = 2 * r - 2, k, j, i, m = 0;

    if (r == 1 || r >= n) {
        strcpy(out, s);
        return;
    }
    for (k = 0; k < r; k++) {
        for (j = k; j < n; j += cycle) {
            out[m++] = s[j];
            i = j + cycle - 2 * k;
            if (k > 0 && k < r - 1 && i < n)
                out[m++] = s[i];
        }
    }
    out[m] = '\0';
}

int main(void)
{
    char out[64];

    zigzag("ALGORITHMS", 3, out);
    printf("ALGORITHMS in 3 rows: %s\n", out);
    zigzag("ALGORITHMS", 4, out);
    printf("ALGORITHMS in 4 rows: %s\n", out);
    zigzag("ALGORITHMS", 1, out);
    printf("ALGORITHMS in 1 row:  %s\n", out);
    return 0;
}
```

</details>

```text id="lc6-out" output-of="zigzag.c"
ALGORITHMS in 3 rows: ARMLOIHSGT
ALGORITHMS in 4 rows: ATLIHGRMOS
ALGORITHMS in 1 row:  ALGORITHMS
```

<SeeLink src="verify/see/zigzag.c" output="lc6-out" label="Step through this in See" />

### Trace on our example {#lc6-trace}

The trace follows row after row on `ALGORITHMS` with 3 rows, so `n` is 10 and the period is 4. The top of the trace redraws the page for comparison.

Row 0 starts at `j = 0` and jumps by 4, so it copies `s[0]`, `s[4]` and `s[8]`, which are `A`, `R` and `M`. Row 0 is not a middle row, so no up-stroke characters are added.

Row 1 is a middle row. At `j = 1` the down-stroke character is `L`, and the up-stroke index is $1 + 4 - 2 = 3$, which holds `O`. At `j = 5` the characters are `I` and, at index $5 + 4 - 2 = 7$, `H`. At `j = 9` the character is `S`, and the up-stroke index would be $9 + 4 - 2 = 11$, which is past the end of the string, so nothing is added. Row 1 contributed `LOIHS`.

Row 2 is the last row. It starts at `j = 2` and jumps by 4 to `j = 6`, copying `G` and `T`. The next index, 10, is outside the string, so the loop ends and the result is `ARMLOIHSGT`, the string we read off the page.

<details><summary>Trace of the run</summary>

```text id="lc6-trace" output-of="zigzag_trace.c"
ALGORITHMS, r=3: n=10, cycle=2r-2=4
  row 0: A R M
  row 1: LOIHS
  row 2: G T  
row k=0
  j=0 down stroke: out[0] = s[0] = A
  j=4 down stroke: out[1] = s[4] = R
  j=8 down stroke: out[2] = s[8] = M
  out so far: ARM
row k=1
  j=1 down stroke: out[3] = s[1] = L
  i=j+cycle-2k=3 up stroke: out[4] = s[3] = O
  j=5 down stroke: out[5] = s[5] = I
  i=j+cycle-2k=7 up stroke: out[6] = s[7] = H
  j=9 down stroke: out[7] = s[9] = S
  i=j+cycle-2k=11 is past the end, nothing
  out so far: ARMLOIHS
row k=2
  j=2 down stroke: out[8] = s[2] = G
  j=6 down stroke: out[9] = s[6] = T
  out so far: ARMLOIHSGT
ALGORITHMS in 3 rows: ARMLOIHSGT
```

</details>

### Cost and edge cases {#lc6-cost}

Every index of the string belongs to exactly one row and one stroke, so the loops copy each character exactly once. That makes $n$ copies, plus a little work to start each of the $r$ rows, for $O(n + r)$ time. When $r \ge n$ the function returns immediately after one copy, so $r$ never exceeds $n$ in the loop and the time is $O(n)$. Besides the output the function uses a few integers, so the extra space is $O(1)$. The grid version needs $\Theta(rn)$ for both.

The cases to test are these.

- The empty string. Here $n = 0$, so `r >= n` holds and the empty string is copied.
- One character. The same shortcut applies for any number of rows.
- One row. The period would be 0, and the special case copies the string.
- Two rows. The period is 2 and there are no middle rows, so the answer is every even index followed by every odd index. For `ABCDEF` that is `ACEBDF`.
- As many rows as characters, or more. The string comes back unchanged.
- All characters equal. Any rearrangement of equal letters is the same string, which makes a convenient test.
- Zero or negative rows are outside the problem. Say aloud that you would reject them.

> [!NOTE] Interview corner
> **Say aloud.** "The zigzag repeats every $2r - 2$ characters, so the characters of one row sit at a fixed stride, and I jump by the period instead of drawing the grid. Middle rows get a second character per period, at $j + \text{cycle} - 2k$. The time is linear and the extra space is constant. One row and `r >= n` return the string unchanged."
>
> **Follow-ups.** Rebuild the original string from the row-by-row reading: compute the same index pattern and write the characters back to those indices. Solve it with `r` row buffers by walking the string once with a row counter that bounces between the top and the bottom and appending each character to its row's buffer; that is also linear, but the buffers need $O(n)$ extra memory. Stream a very long string: the period method produces the output row by row and never holds a grid.
>
> **Classic mistakes.** Leaving out the one-row case, so that `j += cycle` with a period of 0 loops forever. Forgetting `i < n` on the up-stroke index. Adding an up-stroke character on the first and last rows, which writes the same character twice. Writing the up-stroke index as `j + cycle - k` instead of `j + cycle - 2 * k`. Forgetting the final `'\0'`.

<Quiz id="q2" />

## Describing the previous term aloud, n times {#lc38}

Practise it on LeetCode: 38. Count and Say.

A sequence of digit strings begins with `1`. Each later term is made by reading the previous term aloud, one run of equal digits at a time: say how many digits are in the run, then say which digit it is. The term `1` is one 1, which is written `11`. The term `11` is two 1s, written `21`. The term `21` is one 2 and one 1, written `1211`. Then come `111221` and `312211`. Given $n$, return the $n$-th term.

The chain for $n = 6$ is therefore `1`, `11`, `21`, `1211`, `111221`, `312211`, and the answer is `312211`. To read `111221` aloud, group it into the runs `111`, `22` and `1`: three 1s, two 2s and one 1, which is written `31`, `22`, `11`, joined as `312211`.

### Brute force {#lc38-brute}

A direct way to follow the definition is recursion. The term $n$ is the description of the term $n - 1$, which is the description of the term $n - 2$, and so on down to `1`. Every recursion level keeps its own buffer for the term it received, so $n$ buffers are alive at the deepest point. The description itself can be written so that it notices the end of a run when the next character differs, and then counts the run by walking backwards from that last character.

This works and produces the same terms. It does extra work: each run is visited a second time on the way back, so a term of length $L$ costs up to about $2L$ steps instead of $L$, and the memory is $n$ buffers instead of two. The idea is right and the bookkeeping is clumsy.

<details><summary>Brute force program</summary>

```c title="count_say_brute.c"
/* Brute force: the n-th term by recursion, term(n) = describe(term(n - 1)) with n buffers on the
   call stack, and a run measured by looking BACK from its last character: for a term of length L
   that is up to L * L steps instead of L. */
#include <stdio.h>
#include <string.h>

#ifndef MAXLEN
#define MAXLEN 8192
#endif

/* out = the run description of s; a run is noticed at its LAST character and then counted backwards */
void describe_brute(const char *s, char *out)
{
    int n = (int)strlen(s), i, j, count, m = 0;

    for (i = 0; i < n; i++) {
        if (s[i + 1] == s[i])
            continue;                 /* not the end of a run yet */
        count = 0;
        for (j = i; j >= 0 && s[j] == s[i]; j--)
            count++;
        m += sprintf(out + m, "%d", count);
        out[m++] = s[i];
    }
    out[m] = '\0';
}

void count_say_brute(int n, char *out)
{
    static char prev[32][MAXLEN];    /* one buffer per recursion level, n <= 31 */

    if (n <= 1) {
        strcpy(out, "1");
        return;
    }
    count_say_brute(n - 1, prev[n]);
    describe_brute(prev[n], out);
}

int main(void)
{
    static char out[MAXLEN];
    int n;

    for (n = 1; n <= 6; n++) {
        count_say_brute(n, out);
        printf("term %d: %s\n", n, out);
    }
    count_say_brute(10, out);
    printf("term 10: %s\n", out);
    return 0;
}
```

```text output-of="count_say_brute.c"
term 1: 1
term 2: 11
term 3: 21
term 4: 1211
term 5: 111221
term 6: 312211
term 10: 13211311123113112211
```

</details>

### The key observation {#lc38-idea}

Describing a string is a run-length encoding: stand at index `i`, count how many equal characters follow, write the count and the character, and jump forward by the count. Each character is looked at once. The terms are then produced in order from `1`, with one buffer for the term being read and one for the term being written. There is no formula that gives term $n$ directly, so the $n - 1$ descriptions have to be carried out.

One side fact explains why the counts stay single digits. Starting from `1`, no term contains a run of four equal digits. Each term is a sequence of pairs, a count followed by a digit, and two consecutive pairs never have the same digit, because they would have been one run in the previous term. Four equal digits in a row always contain the digit slots of two consecutive pairs, whichever way the run lines up with the pairs. So every count is at most 3. The code still prints the count with `%d`, so it works for any string.

### The solution in C {#lc38-code}

The solution has two functions. `describe` writes the description of one string, and `count_say` calls it $n - 1$ times.

```c id="lc38-describe"
/* out = the run description of s */
void describe(const char *s, char *out)
{
    int i = 0, count, m = 0;

    while (s[i] != '\0') {
        count = 1;
        while (s[i + count] == s[i])
            count++;
        m += sprintf(out + m, "%d", count);
        out[m++] = s[i];
        i += count;
    }
    out[m] = '\0';
}
```

The loop `while (s[i + count] == s[i])` extends the run. It needs no length check, because the terminating `'\0'` is never equal to a digit and so stops the loop at the end of the string. The call `sprintf(out + m, "%d", count)` writes the count at the end of the output and returns the number of characters written, and `m` is moved past them. The digit follows, and `i` jumps by `count` to the start of the next run. The constant `MAXLEN`, defined as 8192, is the size of each buffer.

The driver starts with `a` holding `"1"`. Each round describes `a` into `b` and copies `b` back into `a`, so `a` always holds the latest term, and after $n - 1$ rounds it holds term $n$. Copying with `strcpy` keeps the code short; swapping two pointers would avoid the copy.

```c id="lc38-core"
/* the n-th term: start from "1", describe n - 1 times */
void count_say(int n, char *out)
{
    static char a[MAXLEN], b[MAXLEN];
    int k;

    strcpy(a, "1");
    for (k = 1; k < n; k++) {
        describe(a, b);
        strcpy(a, b);
    }
    strcpy(out, a);
}
```

<details><summary>Full program</summary>

```c title="count_say.c"
/* The say-what-you-see sequence: term 1 is "1", and every
   next term reads the runs of the previous one aloud,
   "how many" then "which digit": 1, 11, 21, 1211, 111221,
   312211, ... count_say(n, out) writes the n-th term. */
#include <stdio.h>
#include <string.h>

#define MAXLEN 8192

/* out = the run description of s */
void describe(const char *s, char *out)
{
    int i = 0, count, m = 0;

    while (s[i] != '\0') {
        count = 1;
        while (s[i + count] == s[i])
            count++;
        m += sprintf(out + m, "%d", count);
        out[m++] = s[i];
        i += count;
    }
    out[m] = '\0';
}

/* the n-th term: start from "1", describe n - 1 times */
void count_say(int n, char *out)
{
    static char a[MAXLEN], b[MAXLEN];
    int k;

    strcpy(a, "1");
    for (k = 1; k < n; k++) {
        describe(a, b);
        strcpy(a, b);
    }
    strcpy(out, a);
}

int main(void)
{
    static char out[MAXLEN];
    int n;

    for (n = 1; n <= 6; n++) {
        count_say(n, out);
        printf("term %d: %s\n", n, out);
    }
    count_say(10, out);
    printf("term 10: %s\n", out);
    return 0;
}
```

</details>

```text id="lc38-out" output-of="count_say.c"
term 1: 1
term 2: 11
term 3: 21
term 4: 1211
term 5: 111221
term 6: 312211
term 10: 13211311123113112211
```

<SeeLink src="verify/see/count_say.c" output="lc38-out" label="Step through this in See" />

### Trace on our example {#lc38-trace}

The trace lists every step of every description for $n = 6$. Term 1 is `1`. Describing it finds one 1, so the next term is `11`. Describing `11` finds a run of two 1s, which gives `21`. Describing `21` finds a 2 at index 0 that repeats once, written `12`, and then a 1 at index 1 that repeats once, written `11`, so the output grows from `12` to `1211`.

Describing `1211` takes three steps. The 1 at index 0 repeats once, which writes `11`. The 2 at index 1 repeats once, which writes `12`, and the output is `1112`. The 1 at index 2 repeats twice, which writes `21`, and the output is `111221`.

The last description is the one we read aloud earlier. At index 0 the digit 1 repeats three times, and `31` is written. Index jumps by 3 to index 3, where the digit 2 repeats twice and `22` is written. The index jumps by 2 to index 5, where the digit 1 repeats once and `11` is written. The output is `312211`, the answer for $n = 6$. The jumps 3, 2 and 1 add up to 6, the length of the term, which shows that every character was consumed exactly once.

<Quiz id="q3" />

<details><summary>Trace of the run</summary>

```text id="lc38-trace" output-of="count_say_trace.c"
term 1: 1
describe 1:
  i=0: digit 1 repeats 1 time(s), write "11", out so far 11
term 2: 11
describe 11:
  i=0: digit 1 repeats 2 time(s), write "21", out so far 21
term 3: 21
describe 21:
  i=0: digit 2 repeats 1 time(s), write "12", out so far 12
  i=1: digit 1 repeats 1 time(s), write "11", out so far 1211
term 4: 1211
describe 1211:
  i=0: digit 1 repeats 1 time(s), write "11", out so far 11
  i=1: digit 2 repeats 1 time(s), write "12", out so far 1112
  i=2: digit 1 repeats 2 time(s), write "21", out so far 111221
term 5: 111221
describe 111221:
  i=0: digit 1 repeats 3 time(s), write "31", out so far 31
  i=3: digit 2 repeats 2 time(s), write "22", out so far 3122
  i=5: digit 1 repeats 1 time(s), write "11", out so far 312211
term 6: 312211
answer for n = 6: 312211
```

</details>

### Cost and edge cases {#lc38-cost}

A description reads each character of the term once: the index jumps over each run, and the inner loop walks along that run. For a term of length $L$ the cost is $O(L)$. The driver performs $n - 1$ descriptions. The lengths of the terms grow by roughly a constant factor from one term to the next: the lengths of terms 1 to 6 are 1, 2, 2, 4, 6 and 6, and term 10 already has 20 digits. Because the lengths grow geometrically, the last description dominates the total, and the time is $O(L_n)$, proportional to the size of the answer, where $L_n$ is the length of term $n$. The space is two buffers of that size, $O(L_n)$.

The cases to test are these.

- $n = 1$. The loop does not run and the answer is `1`.
- Small $n$, up to 6, can be checked against the chain by hand.
- Buffer size. The buffers must be at least as long as the longest term needed, and the terms grow quickly, so a large $n$ needs a larger `MAXLEN`.
- A run at the end of the string. The loop must stop at `'\0'` and not read beyond it.
- Runs longer than 9 do not occur in this sequence, but a general describe function should still write a multi-digit count, which is why `%d` is used.

> [!NOTE] Interview corner
> **Say aloud.** "The next term is the run-length encoding of the previous one. At index `i` I count the equal characters, write the count and the digit, and jump by the count. I do this $n - 1$ times with two buffers. There is no closed form, so the time is proportional to the size of the answer."
>
> **Follow-ups.** The same description function can be used for run-length compression of any string; then counts above 9 matter. Decode a term back to the previous one by reading pairs: repeat each digit as many times as its count. Return only the length of the $n$-th term, or only its first few digits; the terms still have to be built in order, but the last description can stop early. Why the counts stay at most 3 (the argument above).
>
> **Classic mistakes.** Stepping `i` by 1 instead of by the run length, which describes the same run again and again. Writing the digit `s[0]` instead of `s[i]`. Reading `s[i + count]` without relying on the terminating `'\0'` and running past the end. Starting the loop at term 1 with $n$ descriptions instead of $n - 1$. Buffers too small for the later terms.

<Quiz id="q4" />

## Two ways to read a string in a new order {#reading-order}

Both problems replaced a picture by arithmetic on indices. In the zigzag, the period $2r - 2$ gave the index of every character of a row, so the grid could be skipped. In the description sequence, a run was found by comparing a character with its next neighbour, and the index jumped by the run's length so that nothing was read twice. The cost in both cases is linear in the size of the string, and in both cases the brute force was the literal reading of the statement, the grid in one case and the recursion in the other.

For the next problems the same habit helps. Ask which indices end up next to each other in the answer, and whether they follow a fixed stride or a run boundary. When they do, a single loop with a jump replaces the extra structure.
