---
title: "Strings, Round 2, 10: Splitting Balanced Strings Recursively"
slug: "strings-problems-10"
date: "2026-12-24"
updated: "2026-12-24"
description: "Makes the largest string reachable from a balanced string of ones and zeros by swapping neighbouring balanced pieces: cut it into blocks with a running balance, improve every block by recursion and put the largest block first."
tags: [data-structures, algorithms, interview-problems, strings, c]
series: "Data Structures and Algorithms"
series_order: 289
teaches: [lc761-special-binary-string]
mentions: [string-matching-problem]
prerequisites: [string-matching, strings-problems-9]
merged_from: []
---

The chapter on [recursion](/recursion-in-c#recursive-thinking) taught the habit of trusting the smaller call, and the [stack chapter](/introduction-to-stacks#balanced-brackets) checked brackets with a counter that goes up on an opener and down on a closer. The [previous chapter](/strings-problems-9) used the prefix table from [string matching](/string-matching) to build a palindrome. This last chapter of the strings problems brings the counter and the recursion together on a string of ones and zeros that is cut into blocks, repaired from the inside and put back in the best order. It has one problem: the largest string that can be reached by swapping neighbouring balanced pieces.

## The largest block arrangement {#lc761}

Practise it on LeetCode: 761. Special Binary String.

A string of the characters `1` and `0` is **balanced** when it has as many ones as zeros and no prefix has more zeros than ones. Read `1` as an opening bracket and `0` as a closing bracket, and a balanced string is a properly matched row of brackets, such as `()(()())`. The input is a balanced string of at most 50 characters. One move chooses two balanced substrings that sit side by side, with the second starting exactly where the first ends, and swaps them. Any number of moves is allowed. The answer is the largest string that can be produced, where "largest" means the order of `strcmp`: the first position where two strings differ decides, and the string with `1` there is larger.

Our example is `101101011000`, which has 12 characters. Its answer is `111001010010`. A small case shows the idea. In `101100` the pieces `10` and `1100` are both balanced and side by side. Swapping them gives `110010`, which is larger because position 1 now holds `1` instead of `0`. No other move is possible there, so `110010` is the answer.

### Brute force {#lc761-brute}

The direct method is a breadth first search over strings. Start with `s` in a list of strings seen so far. Take a string from the list, try every pair of side by side balanced pieces, swap them and add each new string to the list. When no new string appears, the largest string in the list is the answer. Testing whether a piece is balanced walks along it, so one string costs about $n^3$ steps for the three loops over the two cut points and the end of the second piece, plus the balance test.

The real cost is the number of strings. The number of balanced strings with $p$ pairs of brackets is the Catalan number $C_p$, and the reachable strings can be a large part of them. For our 12 characters ($p = 6$) there are 132 balanced strings in all, yet the search reaches only 6 of them. For 50 characters ($p = 25$) there are about 4.9 trillion balanced strings, far too many to list. The program in the box below is useful only for short strings, and it makes a good independent judge for the fast solution.

<details><summary>Brute force program</summary>

```c title="balanced_blocks_brute.c"
#include <stdio.h>
#include <string.h>

/* Brute force: from s, try EVERY swap of two neighbouring balanced
   blocks, keep every new string, and repeat from each new string
   until nothing new appears (a breadth first search over strings).
   The largest string seen is the answer. Only for short strings:
   the number of reachable strings grows like the Catalan numbers. */
#define BMAXN 16
#define BMAXS 5000

static char seen[BMAXS][BMAXN + 1];
static int nseen;

/* 1 if t[i..j-1] is balanced: as many 1 as 0, no prefix with more 0 */
static int balanced(const char *t, int i, int j)
{
    int bal = 0, k;

    for (k = i; k < j; k++) {
        bal += t[k] == '1' ? 1 : -1;
        if (bal < 0)
            return 0;
    }
    return bal == 0;
}

static int known(const char *t)
{
    int k;

    for (k = 0; k < nseen; k++)
        if (strcmp(seen[k], t) == 0)
            return 1;
    return 0;
}

void largest_blocks_brute(const char *s, int n, char *out)
{
    char t[BMAXN + 1];
    int head = 0, i, j, k, cut;
    const char *cur;

    nseen = 0;
    strcpy(seen[nseen++], s);
    while (head < nseen) {                     /* the queue is seen[head..nseen-1] */
        cur = seen[head++];
        for (i = 0; i < n; i++)                /* first block cur[i..j-1] */
            for (j = i + 2; j <= n; j += 2) {
                if (!balanced(cur, i, j))
                    continue;
                for (k = j + 2; k <= n; k += 2) {   /* second block cur[j..k-1], right after it */
                    if (!balanced(cur, j, k))
                        continue;
                    strncpy(t, cur, (size_t)i);
                    cut = i;
                    strncpy(t + cut, cur + j, (size_t)(k - j));
                    cut += k - j;
                    strncpy(t + cut, cur + i, (size_t)(j - i));
                    cut += j - i;
                    strcpy(t + cut, cur + k);
                    if (!known(t) && nseen < BMAXS)
                        strcpy(seen[nseen++], t);
                }
            }
    }
    strcpy(out, seen[0]);
    for (k = 1; k < nseen; k++)
        if (strcmp(seen[k], out) > 0)
            strcpy(out, seen[k]);
}

int main(void)
{
    static const char *s[] = { "101101011000", "101100", "111000", "10" };
    char out[BMAXN + 1];
    int i;

    for (i = 0; i < 4; i++) {
        largest_blocks_brute(s[i], (int)strlen(s[i]), out);
        printf("%s -> %s (%d strings reachable)\n", s[i], out, nseen);
    }
    return 0;
}
```

```text output-of="balanced_blocks_brute.c"
101101011000 -> 111001010010 (6 strings reachable)
101100 -> 110010 (2 strings reachable)
111000 -> 111000 (1 strings reachable)
10 -> 10 (1 strings reachable)
```

</details>

### The key observation {#lc761-idea}

Walk along the string with a counter `bal` that adds 1 for a `1` and subtracts 1 for a `0`. For a balanced string the counter never goes below 0 and ends at 0. Every time it returns to 0, one block has ended. So a balanced string is a row of blocks, and each block has the form `1`, then a balanced string (its inside), then `0`. Our example is a row of two blocks: `10`, whose inside is empty, and `1101011000`, whose inside is `10101100`.

The first fact is that a swap never cuts a block. A balanced substring cannot start in the middle of a block and end outside it, because that would make its counter negative or leave it unfinished. So the two pieces of a swap are either whole blocks of one row or runs of neighbouring blocks of one row. Either way a swap only changes the order of blocks that share the same parent. Swapping neighbours repeatedly can produce every order of a row, in the same way that bubble sort can reach every permutation. So the reachable strings are exactly those obtained by ordering the blocks of every row freely, at every depth, independently.

The second fact tells how to pick the best choice. A block is `1`, its inside and `0`, and blocks being compared inside one row have to be compared as whole strings. Two different blocks are never a prefix of each other, because a block ends at the first moment the counter returns to 0, so the comparison is settled before either of them ends. Therefore the largest result puts the largest block first, then the next largest, and so on. And since the surrounding `1` and `0` are the same, the largest block is the one with the largest inside. This gives three steps.

1. Cut the string into blocks where `bal` returns to 0.
2. Replace the inside of each block by its own best arrangement, found by the same function on the shorter string.
3. Sort the blocks in decreasing `strcmp` order and write them one after the other.

<Quiz id="q1" />

### The solution in C {#lc761-code}

The function `largest_blocks` receives `s` and its length `n`, because an inside is a piece in the middle of `s` and is never copied before the call. The array `blk` holds the repaired blocks, at most `MAXN / 2` of them since every block uses at least two characters, and `inner` receives the answer of one recursive call. The counter `bal` is the running balance, `start` is where the current block began and `nb` counts the blocks. The first part is the setup.

```c id="lc761-core"
/* s[0..n-1] is balanced. out = the largest
   string reachable by swapping neighbouring
   balanced blocks, any number of times. */
void largest_blocks(const char *s, int n,
                    char *out)
{
    char blk[MAXN / 2][MAXN + 1];
    char inner[MAXN + 1];
    int bal = 0, start = 0, nb = 0, i;

    out[0] = '\0';
```

The loop walks the string. When `bal` returns to 0 at index `i`, a block `s[start..i]` has ended. Its inside begins at `start + 1` and has `i - start - 1` characters, and the recursive call writes the repaired inside into `inner`. The line `blk[nb][0] = '1'` starts the block row, `strcpy` appends the inside and `strcat` adds the closing `0`. Then `start` moves to `i + 1` for the next block. After the loop, `qsort` orders the rows with `by_desc`, which is `strcmp` with its arguments swapped so that the largest row comes first, and the last loop appends the rows to `out`. The size given to `qsort` is `sizeof blk[0]`, the size of one row of 51 bytes. The helper `by_desc` and a `main` that runs our examples are in the Full program box below.

```c id="lc761-core-2"
    for (i = 0; i < n; i++) {
        bal += s[i] == '1' ? 1 : -1;
        if (bal == 0) {   /* a block ends */
            largest_blocks(s + start + 1,
                i - start - 1, inner);
            blk[nb][0] = '1';
            strcpy(blk[nb] + 1, inner);
            strcat(blk[nb], "0");
            nb++;
            start = i + 1;
        }
    }
    qsort(blk, (size_t)nb, sizeof blk[0],
          by_desc);
    for (i = 0; i < nb; i++)
        strcat(out, blk[i]);
}
```

<details><summary>Full program</summary>

```c title="balanced_blocks.c"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAXN 50

/* strcmp the other way: biggest first */
static int by_desc(const void *x,
                   const void *y)
{
    return strcmp((const char *)y,
                  (const char *)x);
}

/* s[0..n-1] is balanced. out = the largest
   string reachable by swapping neighbouring
   balanced blocks, any number of times. */
void largest_blocks(const char *s, int n,
                    char *out)
{
    char blk[MAXN / 2][MAXN + 1];
    char inner[MAXN + 1];
    int bal = 0, start = 0, nb = 0, i;

    out[0] = '\0';
    for (i = 0; i < n; i++) {
        bal += s[i] == '1' ? 1 : -1;
        if (bal == 0) {   /* a block ends */
            largest_blocks(s + start + 1,
                i - start - 1, inner);
            blk[nb][0] = '1';
            strcpy(blk[nb] + 1, inner);
            strcat(blk[nb], "0");
            nb++;
            start = i + 1;
        }
    }
    qsort(blk, (size_t)nb, sizeof blk[0],
          by_desc);
    for (i = 0; i < nb; i++)
        strcat(out, blk[i]);
}

int main(void)
{
    static const char *s[] = { "101101011000", "101100", "111000", "10" };
    char out[MAXN + 1];
    int i;

    for (i = 0; i < 4; i++) {
        largest_blocks(s[i], (int)strlen(s[i]), out);
        printf("%s -> %s\n", s[i], out);
    }
    return 0;
}
```

</details>

```text id="lc761-out" output-of="balanced_blocks.c"
101101011000 -> 111001010010
101100 -> 110010
111000 -> 111000
10 -> 10
```

<SeeLink src="verify/see/balanced_blocks.c" output="lc761-out" label="Step through this in See" />

<Quiz id="q2" />

### Trace on our example {#lc761-trace}

The first call gets the whole string with `n` equal to 12. At `i = 0` the balance is 1 and at `i = 1` it is 0, so the first block is `s[0..1]`, which is `10`. Its inside is empty, so the recursive call returns the empty string at once, and `blk[0]` is `10`. From `i = 2` to `i = 10` the balance climbs up to 3 and comes back down to 1, so no block ends. At `i = 11` the balance is 0 again and the second block `s[2..11]` ends. Its inside is `s[3..10]`, which is `10101100`, with 8 characters.

The call on `10101100` finds three blocks. The balance returns to 0 at `i = 1` and at `i = 3`, giving two blocks `10` with empty insides. From `i = 4` to `i = 7` the balance goes 1, 2, 1, 0 and the third block is `1100`. Its inside `10` is handled by one more call, which finds a single block `10` and returns `10`, so the block stays `1100`. Before sorting, the three blocks are `10`, `10` and `1100`. Sorted from the largest, they are `1100`, `10`, `10`, and the call returns `11001010`.

Back in the first call, the block `blk[1]` is rebuilt as `1`, then `11001010`, then `0`, which is `1110010100`. The two blocks are `10` and `1110010100`. They differ at position 1, where the second has `1`, so the second goes first and the answer is `111001010010`. The calls form a tree with one node for every block, plus a call on an empty inside for the blocks that have nothing inside. This run makes 7 calls in all.

<details><summary>Trace of the run</summary>

```text id="lc761-trace" output-of="balanced_blocks_trace.c"
largest_blocks("101101011000", n=12)
i=0 s[i]=1 bal=1
i=1 s[i]=0 bal=0  -> block 0 = s[0..1] = "10", inside ""
  largest_blocks("", n=0)
  empty: out = ""
blk[0] = 1 + "" + 0 = "10"
i=2 s[i]=1 bal=1
i=3 s[i]=1 bal=2
i=4 s[i]=0 bal=1
i=5 s[i]=1 bal=2
i=6 s[i]=0 bal=1
i=7 s[i]=1 bal=2
i=8 s[i]=1 bal=3
i=9 s[i]=0 bal=2
i=10 s[i]=0 bal=1
i=11 s[i]=0 bal=0  -> block 1 = s[2..11] = "1101011000", inside "10101100"
  largest_blocks("10101100", n=8)
  i=0 s[i]=1 bal=1
  i=1 s[i]=0 bal=0  -> block 0 = s[0..1] = "10", inside ""
    largest_blocks("", n=0)
    empty: out = ""
  blk[0] = 1 + "" + 0 = "10"
  i=2 s[i]=1 bal=1
  i=3 s[i]=0 bal=0  -> block 1 = s[2..3] = "10", inside ""
    largest_blocks("", n=0)
    empty: out = ""
  blk[1] = 1 + "" + 0 = "10"
  i=4 s[i]=1 bal=1
  i=5 s[i]=1 bal=2
  i=6 s[i]=0 bal=1
  i=7 s[i]=0 bal=0  -> block 2 = s[4..7] = "1100", inside "10"
    largest_blocks("10", n=2)
    i=0 s[i]=1 bal=1
    i=1 s[i]=0 bal=0  -> block 0 = s[0..1] = "10", inside ""
      largest_blocks("", n=0)
      empty: out = ""
    blk[0] = 1 + "" + 0 = "10"
    1 blocks before sort: 10
    sorted, biggest first: 10
    out = "10"
  blk[2] = 1 + "10" + 0 = "1100"
  3 blocks before sort: 10 10 1100
  sorted, biggest first: 1100 10 10
  out = "11001010"
blk[1] = 1 + "11001010" + 0 = "1110010100"
2 blocks before sort: 10 1110010100
sorted, biggest first: 1110010100 10
out = "111001010010"
```

</details>

> [!STRUX] Practice in Strux
> - [Matching brackets](strux:topic/app-brackets) shows the stack height of a bracket string; type `()(()()(()))`, which is our example with each `1` written as `(`, and watch the height rise and fall like `bal`.
> - [Recursion](strux:topic/app-recursion) shows the call stack of a recursive function, a model for the nested calls of `largest_blocks`.

<Quiz id="q3" />

### Cost and edge cases {#lc761-cost}

Count the work of one call on a string of length $m$. The loop reads each character once, which is $O(m)$. The call sorts at most $m/2$ blocks whose lengths add up to less than $m$, and a comparison stops at the first position where two blocks differ, so the comparisons cost $O(m \log m)$ in total. One call costs $O(m \log m)$ without counting the recursive calls below it.

Next, count how often a character is read. A character is in the call for its own block and in the calls for every block that contains that one. Each level of nesting removes two characters, so the depth is at most $n/2$, which is 25 for $n = 50$. The deepest input is a string of 25 ones followed by 25 zeros. A character therefore appears in at most $n/2$ calls, and the sum of the lengths of all calls is at most $n \cdot n/2 = n^2/2$, which is 1250 for $n = 50$. The total time is $O(n^2 \log n)$, and for $n = 50$ this is a few thousand steps. The brute force needs a number of steps comparable to the number of reachable strings, which can be about 4.9 trillion.

The space is the stack of calls. Each call holds `blk`, which has 25 rows of 51 characters and takes 1275 bytes, and up to 26 calls are active at once, the last for an empty inside. That gives 33150 bytes, about 33 thousand, and `inner` adds a little more. For a string of 50 characters this is small, and for much longer strings the arrays would have to be sized from `n`.

The edge cases need no special code.

- The empty string has no blocks, the loop does not run, and `out` stays empty.
- The string `10` is one block with an empty inside, and it stays `10`.
- A single block such as `1100` has nothing to reorder, and the answer is the string itself. The same holds for `111000` and `1111100000`, where every level holds one block.
- Equal blocks, as in `1010` and `10101010`, give the same string in every order, so nothing changes.
- A string whose blocks are already sorted, such as `110010`, is its own answer.
- The string `1011010100` has the blocks `10` and `11010100`. The inside `101010` is already best, so only the top row changes, and the answer is `1101010010`. The brute force finds that only 2 strings are reachable.

> [!NOTE] Interview corner
> **What to say aloud.** "A balanced string is a row of blocks, and a block ends where the running balance returns to 0. A swap never cuts a block, so it only reorders blocks with the same parent. Every order is reachable by swapping neighbours, as in bubble sort. So I repair each inside by recursion, wrap it again in a `1` and a `0`, and sort the blocks in decreasing order. No block is a prefix of another, so plain `strcmp` decides. Time $O(n^2 \log n)$, and the recursion goes at most $n/2$ deep."
>
> **Usual follow-ups.** Why every order of blocks is reachable. The smallest reachable string, which sorts the blocks in increasing order. How many distinct strings are reachable, which is a count of arrangements of blocks, level by level. A faster method for long strings, which keeps each block as a pair of indexes into the input and compares ranges in place instead of copying strings.
>
> **Classic mistakes.** Sorting in increasing order. Sorting before the insides are repaired. Calling the function on `s + start` instead of `s + start + 1`, which includes the opening `1` in the inside. Giving `qsort` the size of a pointer instead of the size of a row of `blk`. The section on [sorting with qsort](/function-pointers-are-easy#qsort) shows how the comparison function is written.

<Quiz id="q4" />

## From blocks to a largest string {#shape}

The solution has three parts that each came from an earlier chapter. The balance counter splits a string where the counter returns to 0, as the bracket check does. The recursion treats the inside of a block as the same problem on a shorter string. The sort puts the largest block first, and it is correct because no block is a prefix of another. Together they turn a search over a number of strings that grows like the Catalan numbers into a computation of order $n^2 \log n$.

As a last exercise, change the program so that it returns the smallest reachable string. Decide which single line changes, run it on `101101011000` and on `101100`, and check the answers against the brute force with the final comparison reversed.

<Quiz id="q5" />
