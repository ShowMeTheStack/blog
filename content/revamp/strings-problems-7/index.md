---
title: "Strings, Round 2, 7: Justifying Lines of Text"
slug: "strings-problems-7"
date: "2026-12-24"
updated: "2026-12-24"
description: "Pack words greedily into lines of a fixed width, then share the leftover spaces over the gaps so that every line is exactly as wide as the column. The chapter derives the packing test, the division that sizes the gaps and the two lines that are left aligned."
tags: [data-structures, algorithms, interview-problems, strings, c]
series: "Data Structures and Algorithms"
series_order: 286
teaches: [lc68-text-justification]
mentions: [string-matching-problem, naive-matching, rabin-karp, rolling-hash]
prerequisites: [string-matching, strings-problems-6]
merged_from: []
---

Every problem so far in this pattern has been solved by one pass over a string in which a running count decides what happens next. A [C string](/strings-in-c-are-special#null-terminated) is a `char` array that ends with a zero byte, `strlen` walks to that byte, and the simple loops of [string matching](/string-matching) compare characters one position at a time. This chapter has a single, harder problem, the one that interviewers use to see whether a candidate can handle many small cases carefully: laying out text in a column of fixed width, the way a newspaper does. The running count is the number of letters already placed on the current line.

The chapter first sets the problem and a brute force, then separates the work into two decisions, packing and spacing, and finally traces the code on a small text.

## Justifying lines of text to a fixed width {#lc68}

Practise it on LeetCode: 68. Text Justification.

We are given a list of words and a width $w$. No word contains a space, and every word has at most $w$ letters. The output is a list of lines, and every line is exactly $w$ characters wide. The rules are:

1. Fill each line with as many words as fit, with at least one space between neighbouring words.
2. Stretch the line to width $w$ by spreading the spaces that are left over across the gaps between words, as evenly as possible. When they do not divide evenly, the gaps on the left get one more space than the gaps on the right.
3. A line that holds a single word, and the last line of the text, are not stretched. They have single spaces between words and blanks at the end to reach the width.

Our example is the eight words "Data structures in C are fun to learn" with $w = 14$. The program prints each line between two bars so that the width is visible, and the result is the four lines in the output block below. Line 1 holds only "Data", because adding "structures" would need 15 characters. Line 2 holds two words and has two spaces to share over its one gap. Line 3 holds four words with 9 letters, so $14 - 9 = 5$ spaces go into 3 gaps, and the gaps become 2, 2 and 1. Line 4 is the last line and is left aligned.

Stop here for a moment and try line 3 yourself: how should 5 spaces be shared over 3 gaps? The answer is worked out in the key observation.

### Brute force {#lc68-brute}

The simulation that comes to mind first follows the rules literally. To find out whether one more word fits on the line, it builds the candidate line for real, with `strcat` and single spaces, and measures the result with `strlen`. When the line is settled, it deals the missing spaces one at a time. It keeps a gap size for every gap, starting at 1, adds one space to the first gap, then one to the second, and so on, returning to the first gap after the last, until the line is $w$ wide. Then it builds the line once more with the final gap sizes.

On line 3 the gaps start as 1, 1, 1 and the line is 12 characters wide. Dealing adds a space to the first gap (2, 1, 1) and one to the second (2, 2, 1), and the line is 14 wide. The output equals the output of the fast version, which is why this program is also a reliable referee for it.

The cost comes from the rebuilding. Every fit test copies the whole candidate line again, so a line of $k$ words costs about $k^2$ character copies. The dealing takes one step for every missing space, up to $w$ steps per line, while a single division can compute the same gap sizes.

<details><summary>Brute force program</summary>

```c title="justify_brute.c"
/* Brute force, the simulation: build each candidate line for real with strcat and measure it with
   strlen to see whether the next word fits (the line is rebuilt for every word tried), and then
   deal the missing spaces one at a time, cycling over the gaps from the left, until the line is w
   wide. Correct, but O(k^2) characters per line for the rebuilding and O(w) steps for the dealing,
   against one division in the formula. */
#include <stdio.h>
#include <string.h>

#ifndef MAXW
#define MAXW 80
#endif

/* words i .. j-1 with gap[g] spaces after word i+g; the line goes into out */
static void build(const char *words[], int i, int j, const int gap[], char *out)
{
    int k;

    out[0] = '\0';
    for (k = i; k < j; k++) {
        int g;
        strcat(out, words[k]);
        if (k < j - 1)
            for (g = 0; g < gap[k - i]; g++)
                strcat(out, " ");
    }
}

int justify_brute(const char *words[], int n, int w, char lines[][MAXW + 1])
{
    int gap[MAXW + 1];
    char tmp[4 * MAXW];
    int i = 0, j, g, count = 0, gaps, len;

    while (i < n) {
        j = i + 1;
        for (g = 0; g <= MAXW; g++)
            gap[g] = 1;
        while (j < n) {                              /* does one more word still fit? build and see */
            build(words, i, j + 1, gap, tmp);
            if ((int)strlen(tmp) > w)
                break;
            j++;
        }
        gaps = j - i - 1;
        if (j == n || gaps == 0) {                   /* last line or one word: blanks at the end */
            build(words, i, j, gap, lines[count]);
            len = (int)strlen(lines[count]);
            while (len < w)
                lines[count][len++] = ' ';
            lines[count][len] = '\0';
        } else {                                     /* deal the spaces one by one, left to right */
            build(words, i, j, gap, lines[count]);
            len = (int)strlen(lines[count]);
            g = 0;
            while (len < w) {
                gap[g]++;
                len++;
                g = (g + 1) % gaps;
            }
            build(words, i, j, gap, lines[count]);
        }
        count++;
        i = j;
    }
    return count;
}

int main(void)
{
    static const char *words[] = { "Data", "structures", "in", "C",
                                   "are", "fun", "to", "learn" };
    static char lines[16][MAXW + 1];
    int count, k;

    count = justify_brute(words, 8, 14, lines);
    for (k = 0; k < count; k++)
        printf("|%s|\n", lines[k]);
    printf("%d lines of width 14\n", count);
    return 0;
}
```

```text output-of="justify_brute.c"
|Data          |
|structures  in|
|C  are  fun to|
|learn         |
4 lines of width 14
```

</details>

### The key observation {#lc68-idea}

The problem contains two separate decisions, and each one can be made without building any strings.

**Packing is forced.** The rules say that every line takes as many words as fit. A line that starts at word $i$ therefore takes the words $i, i+1, \dots, j-1$, where $j$ is the first word that does not fit. Word $j$ fits when

$$\text{letters} + (j - i) + \text{len}(\text{word } j) \le w,$$

where $\text{letters}$ is the number of letters in the words already on the line. The term $j - i$ is the number of words already on the line, and it equals the number of single spaces needed between them and the new word. This is one running count, and no string needs to be built.

**Spacing is arithmetic.** A full line with $g$ gaps and $L$ letters has $w - L$ spaces to place. Every gap gets $\lfloor (w - L)/g \rfloor$ spaces, and the first $(w - L) \bmod g$ gaps get one more. For line 3 this is $5 / 3 = 1$ with remainder 2, so every gap gets 1 and the first two gaps get one more, giving 2, 2, 1.

The two exceptions share one branch. A line with one word has no gap to stretch, and the last line is not stretched by the rules. Both are written with single spaces and padded with blanks up to $w$. The test is `j == n || gaps == 0`, and it also protects the division from a line with zero gaps.

<Quiz id="q1" />

### The solution in C {#lc68-code}

The function receives the words, the number of words `n`, the width `w` and an array `lines` of rows. Each row is a character array of `MAXW + 1` cells, which holds a line of up to `MAXW` characters and the zero byte. The first part finds where the current line ends. The variable `i` is the first word of the line, `letters` is the number of letters taken so far, and the inner loop applies the fit test from the key observation, stopping at the first word that does not fit. After the loop the line holds the words `i` to `j - 1`, and `gaps` is one less than the number of words.

```c id="lc68-core"
int justify(const char *words[], int n, int w,
            char lines[][MAXW + 1])
{
    int i = 0, j, k, len, letters, gaps, each, extra;
    int count = 0;
    char *p;

    while (i < n) {
        letters = (int)strlen(words[i]);
        j = i + 1;
        while (j < n) {
            len = (int)strlen(words[j]);
            if (letters + (j - i) + len > w)
                break;
            letters += len;
            j++;
        }
        gaps = j - i - 1;
```

The second part writes the line. The helper `put` copies a word to the position `p` and returns the new end, and `pad` writes a given number of blanks and returns the new end. Both are in the full program below. The first branch handles the last line and the one-word line, and the second branch handles a stretched line.

```c id="lc68-core-2"
        p = lines[count];
        if (j == n || gaps == 0) {
            for (k = i; k < j; k++) {
                p = put(p, words[k]);
                if (k < j - 1)
                    p = pad(p, 1);
            }
            p = pad(p, w - (int)(p - lines[count]));
        } else {
            each = (w - letters) / gaps;
            extra = (w - letters) % gaps;
            for (k = i; k < j; k++) {
                p = put(p, words[k]);
                if (k < j - 1)
                    p = pad(p, each + (k - i < extra));
            }
        }
        *p = '\0';
        count++;
        i = j;
    }
    return count;
}
```

The program prints the output below on our example. The complete listing, with the two helpers and `main`, is in the box.

<details><summary>Full program</summary>

```c title="justify.c"
/* Packs words into lines of exactly width w: as many
   words per line as fit with 1 space between them, then
   the w - letters spaces are spread over the gaps, the
   left gaps getting one more when they do not divide
   evenly. The last line, and a line with a single word,
   is left aligned: single spaces, blanks at the end.
   Returns the number of lines written. */
#include <stdio.h>
#include <string.h>

#define MAXW 80

static char *put(char *p, const char *s)
{
    while (*s != '\0')
        *p++ = *s++;
    return p;
}

static char *pad(char *p, int count)
{
    while (count-- > 0)
        *p++ = ' ';
    return p;
}

int justify(const char *words[], int n, int w,
            char lines[][MAXW + 1])
{
    int i = 0, j, k, len, letters, gaps, each, extra;
    int count = 0;
    char *p;

    while (i < n) {
        letters = (int)strlen(words[i]);
        j = i + 1;
        while (j < n) {
            len = (int)strlen(words[j]);
            if (letters + (j - i) + len > w)
                break;
            letters += len;
            j++;
        }
        gaps = j - i - 1;
        p = lines[count];
        if (j == n || gaps == 0) {
            for (k = i; k < j; k++) {
                p = put(p, words[k]);
                if (k < j - 1)
                    p = pad(p, 1);
            }
            p = pad(p, w - (int)(p - lines[count]));
        } else {
            each = (w - letters) / gaps;
            extra = (w - letters) % gaps;
            for (k = i; k < j; k++) {
                p = put(p, words[k]);
                if (k < j - 1)
                    p = pad(p, each + (k - i < extra));
            }
        }
        *p = '\0';
        count++;
        i = j;
    }
    return count;
}

int main(void)
{
    static const char *words[] = { "Data", "structures", "in", "C",
                                   "are", "fun", "to", "learn" };
    static char lines[16][MAXW + 1];
    int count, k;

    count = justify(words, 8, 14, lines);
    for (k = 0; k < count; k++)
        printf("|%s|\n", lines[k]);
    printf("%d lines of width 14\n", count);
    return 0;
}
```

</details>

```text id="lc68-out" output-of="justify.c"
|Data          |
|structures  in|
|C  are  fun to|
|learn         |
4 lines of width 14
```

<SeeLink src="verify/see/justify.c" output="lc68-out" label="Step through this in See" />

<Quiz id="q2" />

### Trace on our example {#lc68-trace}

Each block of the trace is one line of output. The tests have the form letters plus minimum spaces plus the length of the next word, compared with the width.

Line 1 starts at "Data" with 4 letters. Trying "structures" gives $4 + 1 + 10 = 15$, which is more than 14, so the line stops with one word and no gap. It is a one-word line, so the program writes "Data" and pads 10 blanks. Line 2 starts at "structures" with 10 letters. Adding "in" gives $10 + 1 + 2 = 13$, which fits, so the letters become 12. Trying "C" gives $12 + 2 + 1 = 15$, which does not fit. The line has 2 words, 12 letters and 1 gap, so there are 2 spaces to place, every gap gets 2 and no gap gets an extra one.

Line 3 starts at "C" with 1 letter. The tests give $1 + 1 + 3 = 5$ for "are", $4 + 2 + 3 = 9$ for "fun" and $7 + 3 + 2 = 12$ for "to". All three fit, and the letters grow to 9. Then "learn" gives $9 + 4 + 5 = 18$, which is more than 14, so the line ends with 4 words and 3 gaps. There are 5 spaces to place, every gap gets 1 and the first 2 gaps get one more, so the gaps hold 2, 2 and 1 spaces. Line 4 starts at "learn", which is the last word, so the loop of the first part ends with `j == n`. The line is left aligned and padded with 9 blanks.

<details><summary>Trace of the run</summary>

```text id="lc68-trace" output-of="justify_trace.c"
line 1: starts with word 0 "Data", letters 4
  try "structures": 4 + 1 space(s) + 10 = 15 > 14, stop
  1 word(s), 0 gap(s), one word: left aligned, single spaces, pad 10 at the end
  -> |Data          |
line 2: starts with word 1 "structures", letters 10
  try "in": 10 + 1 space(s) + 2 = 13 <= 14, take it
  try "C": 12 + 2 space(s) + 1 = 15 > 14, stop
  2 words, letters 12, 1 gaps, 2 spaces: each gap 2, the first 0 gap(s) one more
  gap 1 after "structures": 2 space(s)
  -> |structures  in|
line 3: starts with word 3 "C", letters 1
  try "are": 1 + 1 space(s) + 3 = 5 <= 14, take it
  try "fun": 4 + 2 space(s) + 3 = 9 <= 14, take it
  try "to": 7 + 3 space(s) + 2 = 12 <= 14, take it
  try "learn": 9 + 4 space(s) + 5 = 18 > 14, stop
  4 words, letters 9, 3 gaps, 5 spaces: each gap 1, the first 2 gap(s) one more
  gap 1 after "C": 2 space(s)
  gap 2 after "are": 2 space(s)
  gap 3 after "fun": 1 space(s)
  -> |C  are  fun to|
line 4: starts with word 7 "learn", letters 5
  1 word(s), 0 gap(s), last line: left aligned, single spaces, pad 9 at the end
  -> |learn         |
|Data          |
|structures  in|
|C  are  fun to|
|learn         |
4 lines of width 14
```

</details>

### Cost and edge cases {#lc68-cost}

**Time.** In the packing loop every word is tested once as the candidate that may fit and then moves onto a line, so the loop does $O(n)$ steps for $n$ words, and `strlen` reads each word once. Writing a line costs $w$ character writes, because every line is exactly $w$ wide. With $m$ lines the total is $O(T + m \cdot w)$, where $T$ is the total number of letters. On our example $T = 4 + 10 + 2 + 1 + 3 + 3 + 2 + 5 = 30$, and the output has $4 \cdot 14 = 56$ characters. The time is proportional to the size of the output, and no algorithm can do better because it has to write every character. The brute force adds about $k^2$ rebuilding steps for each line of $k$ words and up to $w$ dealing steps per line.

**Space.** The function keeps a few integers besides the output. Only the characters of the current line are needed at any time, so the working memory is $O(w)$ when the lines are printed as they are made.

**Edge cases.**

- One word that is exactly $w$ letters long gives one line with no blanks. With $w = 8$ the word "abcdefgh" gives `|abcdefgh|`. With $w = 12$ the same word is padded and gives `|abcdefgh    |`.
- Width 1 with the four words a, b, c, d gives four lines, and each is a one-word line.
- Two words that fill the line exactly, such as "ab" and "cd" with $w = 5$, fit on one line. It is the last line, so there is a single space and no stretching.
- A full line with one gap, such as "abc" and "de" with $w = 9$, puts all $9 - 5 = 4$ spaces into that gap and gives `|abc    de|`. The next line "fgh ij" is the last line and is padded with 4 blanks.
- When all the words fit on one line, that line is the last line, so it is left aligned even if there is room to stretch. The words "a", "bb", "ccc" with $w = 20$ give single spaces and 12 blanks at the end.
- No words give no lines, because the outer loop never runs.

<Quiz id="q3" />

> [!NOTE] Interview corner
> **What to say aloud.** "I make two decisions. Packing is forced by the rules, so I keep a running count of the letters on the line, and a word fits when letters plus the spaces between the words so far plus its own length is at most $w$. Spacing is a division: a line with $g$ gaps and $L$ letters gives each gap $(w - L)/g$ spaces, and the first $(w - L) \bmod g$ gaps get one more. The single-word line and the last line share one branch that writes single spaces and pads the end. The time is the size of the output."
>
> **Usual follow-ups.** Right aligned or centred text uses the same packing and a different amount of padding. Minimising the raggedness of the whole paragraph is a different optimisation problem, because this one is greedy by definition. A word longer than $w$ needs hyphenation, which the problem excludes. Tabs or wide Unicode characters require the display width in place of the byte count. For streaming input only the words of the current line must be kept.
>
> **Classic mistakes.** Leaving out the minimum spaces in the fit test, or counting one space too many. Stretching the last line, or dividing by zero gaps on a one-word line. Giving the extra spaces to the right gaps in place of the left ones. A trailing blank on a full line. Forgetting the zero byte after each line, or declaring the row with $w$ cells in place of $w + 1$.

## Where the case analysis hides {#cases}

The core of the solution is two formulas, the fit test and the division. The rest of the work is care about the lines that differ from the others: the last line, the one-word line and the line whose spaces do not divide evenly. A reliable way to build such code is to write the plain rule first, here a loop that deals the spaces one at a time, and to compare the faster version with it on many small random texts. A deliberate change that dropped the remainder, so that every gap received the same share, was caught at once, because the first line it broke came out one space short.

As a last exercise, change the program so that the text is right aligned: every line has single spaces between its words and the blanks at the front. Only the padding changes, and the packing stays the same.

<Quiz id="q4" />
