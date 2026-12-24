---
title: "Backtracking, Round 2, 5: Letters from Phone Digits and Well-Formed Brackets"
slug: "backtracking-problems-5"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two backtracking problems that build a string place by place: every letter string a row of phone digits can spell, and every well formed string of n bracket pairs. Each is solved by a recursion that writes one symbol per place and checks the allowed symbols before writing."
tags: [data-structures, algorithms, interview-problems, backtracking, c]
series: "Data Structures and Algorithms"
series_order: 321
teaches: [lc17-letter-combinations-of-a-phone-number, lc22-generate-parentheses]
mentions: [combinations]
prerequisites: [backtracking, backtracking-problems-4]
merged_from: []
---

[Backtracking](/backtracking#choose-explore-unchoose) builds an answer one choice at a time on a single shared array. The function writes a choice, explores everything that can follow it, and then takes the choice back so that the next candidate can use the same place. The calls form a [state space tree](/backtracking#state-space-tree) in which every leaf is a complete candidate, and a branch is cut as soon as it cannot lead to a valid answer ([pruning](/backtracking#combinations)). The first round of this pattern used that scheme for [case variants and subsets](/backtracking-problems-1), [subsets with repeats and choosing k of n](/backtracking-problems-2), [orderings](/backtracking-problems-3) and [combination sums](/backtracking-problems-4). The two problems here have a simpler state: a string that grows by one symbol per call. Because the next symbol overwrites the same place of the array, no explicit undo line is needed.

## How to recognise this pattern {#recognise}

Four signals suggest that a problem is solved by backtracking on a string or a sequence.

1. The statement asks for every string, every combination or every valid sequence, and the answers themselves are wanted, which is more than a count.
2. Each place receives one symbol from a small set, such as the 3 or 4 letters of a phone key or the two brackets. The set can depend on the place or on counters kept so far.
3. A rule has to hold for every prefix of the answer, such as a counter that must stay non-negative. The rule is tested before the symbol is written, so that no invalid prefix is ever extended.
4. The input is tiny and the output is exponentially large. Saying the size of the output aloud, such as 4 letters per place over 4 places, shows the interviewer that the exponential cost is unavoidable.

Two situations look similar and are solved differently. If only the number of strings is wanted, a formula or a counting recurrence is enough and nothing needs to be generated. If one given string must be checked, a single pass with a counter or a stack decides it.

The first problem takes its allowed letters from the input, and the second takes its allowed brackets from two counters.

## Every letter string that a row of phone digits can spell {#lc17}

Practise it on LeetCode: 17. Letter Combinations of a Phone Number.

An old phone keypad carries letters on the digits 2 to 9: 2 has abc, 3 has def, 4 has ghi, 5 has jkl, 6 has mno, 7 has pqrs, 8 has tuv and 9 has wxyz. The input is a row of 1 to 4 such digits. Choose one letter for each digit, in the order of the digits, and list every string that can be formed this way in dictionary order. When there are no digits, there are no strings.

Our example is the digits 27. Digit 2 offers 3 letters and digit 7 offers 4, so there are $3 \times 4 = 12$ strings, from ap to cs. The row 279 would give $3 \times 4 \times 4 = 48$, because each further digit multiplies the count by the size of its key.

### Brute force {#lc17-brute}

A direct approach writes every string of n small letters, from aa up to zz, and keeps those whose letter at each place is printed on the key of the digit at that place. Counting through all the strings like an odometer produces them in dictionary order. There are $26^n$ such strings and each takes up to n comparisons, so the work is $O(n \cdot 26^n)$. For the digits 27 the program tries 676 strings and keeps 12. For 4 digits it would try 456,976 strings to find at most 256, so almost all of the effort goes to strings that no digit allows.

<details><summary>Brute force program</summary>

```c title="phone_letters_brute.c"
#include <stdio.h>
#include <string.h>

#define MAXP 8

static const char *KEYS[10] = {
    "", "", "abc", "def", "ghi", "jkl",
    "mno", "pqrs", "tuv", "wxyz"
};

/* Is the letter ch printed on the key of digit d? */
static int on_key(char ch, char d)
{
    return strchr(KEYS[d - '0'], ch) != NULL;
}

/* Looks at all 26^n strings of n small letters (an
   odometer over a..z, so dictionary order) and keeps
   those whose letter i sits on the key of digits[i]. */
int phone_letters_brute(const char *digits,
                        char out[][MAXP])
{
    int n = (int)strlen(digits), cnt = 0, i, ok;
    char s[MAXP];
    if (n == 0)
        return 0;
    for (i = 0; i < n; i++)
        s[i] = 'a';
    s[n] = '\0';
    for (;;) {
        ok = 1;
        for (i = 0; i < n; i++)
            if (!on_key(s[i], digits[i]))
                ok = 0;
        if (ok) {
            strcpy(out[cnt], s);
            cnt++;
        }
        i = n - 1;
        while (i >= 0 && s[i] == 'z')
            s[i--] = 'a';
        if (i < 0)
            break;
        s[i]++;
    }
    return cnt;
}

int main(void)
{
    char out[256][MAXP];
    int cnt = phone_letters_brute("27", out), r;
    for (r = 0; r < cnt; r++)
        printf(r % 4 == 3 ? "%s\n" : "%s ", out[r]);
    if (cnt % 4 != 0)
        printf("\n");
    printf("%d strings, 676 tried\n", cnt);
    return 0;
}
```

```text output-of="phone_letters_brute.c"
ap aq ar as
bp bq br bs
cp cq cr cs
12 strings, 676 tried
```

</details>

### The key observation {#lc17-idea}

The digit at place pos says which 3 or 4 letters may stand there. The solution therefore builds the string place by place. For every letter of the key it writes the letter into `cur[pos]` and calls itself for place pos + 1. When the digits are used up, the string is complete and is saved. No letter is ever rejected, so every leaf of the tree is an answer and the work is proportional to the size of the output. Because the letters of a key are tried in their printed order, the first place is decided first and the strings come out in dictionary order without any sorting. The next letter simply overwrites `cur[pos]`, so there is no undo step.

### The solution in C {#lc17-code}

The helper `spell` does the work. Its test `digits[pos] == '\0'` detects that every digit has been used, and in that case it ends the string with `'\0'` and copies it into the output. Otherwise it looks up the key of the current digit with `KEYS[digits[pos] - '0']`, which turns the character of the digit into an index, and loops over the letters of that key. The visible function `phone_letters` handles the empty input, which has no strings, and starts the recursion at place 0. The helper and the key table are in the Full program box.

```c id="lc17-core"
/* Stores every string that the phone digits (each 2 to
   9, at most 4 of them) can spell, one letter per digit,
   in dictionary order. No digits give no strings.
   Returns how many strings there are. */
int phone_letters(const char *digits,
                  char out[][MAXP])
{
    char cur[MAXP];
    int cnt = 0;
    if (digits[0] == '\0')
        return 0;
    spell(digits, 0, cur, out, &cnt);
    return cnt;
}
```

<details><summary>Full program</summary>

```c title="phone_letters.c"
#include <stdio.h>
#include <string.h>

#define MAXP 8

/* the letters printed on the keys 2 to 9 of a phone */
static const char *KEYS[10] = {
    "", "", "abc", "def", "ghi", "jkl",
    "mno", "pqrs", "tuv", "wxyz"
};

/* Writes one letter of the key for digits[pos] into
   cur[pos], then fills the places after it. */
static void spell(const char *digits, int pos,
                  char cur[], char out[][MAXP],
                  int *cnt)
{
    const char *k;
    int i;
    if (digits[pos] == '\0') {
        cur[pos] = '\0';
        strcpy(out[*cnt], cur);
        (*cnt)++;
        return;
    }
    k = KEYS[digits[pos] - '0'];
    for (i = 0; k[i] != '\0'; i++) {
        cur[pos] = k[i];
        spell(digits, pos + 1, cur, out, cnt);
    }
}

/* Stores every string that the phone digits (each 2 to
   9, at most 4 of them) can spell, one letter per digit,
   in dictionary order. No digits give no strings.
   Returns how many strings there are. */
int phone_letters(const char *digits,
                  char out[][MAXP])
{
    char cur[MAXP];
    int cnt = 0;
    if (digits[0] == '\0')
        return 0;
    spell(digits, 0, cur, out, &cnt);
    return cnt;
}

int main(void)
{
    char out[256][MAXP];
    int cnt = phone_letters("27", out), r;
    for (r = 0; r < cnt; r++)
        printf(r % 4 == 3 ? "%s\n" : "%s ", out[r]);
    if (cnt % 4 != 0)
        printf("\n");
    printf("%d strings\n", cnt);
    return 0;
}
```

</details>

```text id="lc17-out" output-of="phone_letters.c"
ap aq ar as
bp bq br bs
cp cq cr cs
12 strings
```

<SeeLink src="verify/see/phone_letters.c" output="lc17-out" label="Step through this in See" />

### Trace on our example {#lc17-trace}

The program prints the 12 strings, four to a line, and the count.

The trace shows the same run call by call. Call 1 is at place 0 with an empty string and the key abc of digit 2. It writes a and call 2 starts at place 1 with the key pqrs of digit 7. Call 2 writes p, and call 3 finds that no digit is left, so it saves the string ap as string number 1 and returns. Call 2 then overwrites the same place with q, r and s, which produces aq, ar and as in calls 4, 5 and 6, and the key is exhausted, so call 2 returns. Call 1 moves on to b. Call 7 handles the key of digit 7 again and produces bp, bq, br and bs in calls 8 to 11. The letter c is handled in call 12, which saves the last four strings in calls 13 to 16. In all there are 16 calls: 1 for the empty string, 3 for the strings of one letter and 12 for the complete strings.

<details><summary>Trace of the run</summary>

```text id="lc17-trace" output-of="trace_phone_letters.c"
digits "27"
call 1: pos=0 cur="" digit 2, key "abc"
  call 1: i=0, cur[0]='a'
call 2: pos=1 cur="a" digit 7, key "pqrs"
  call 2: i=0, cur[1]='p'
call 3: pos=2 cur="ap" -> no digit left, save string number 1, return
  call 2: back from i=0
  call 2: i=1, cur[1]='q'
call 4: pos=2 cur="aq" -> no digit left, save string number 2, return
  call 2: back from i=1
  call 2: i=2, cur[1]='r'
call 5: pos=2 cur="ar" -> no digit left, save string number 3, return
  call 2: back from i=2
  call 2: i=3, cur[1]='s'
call 6: pos=2 cur="as" -> no digit left, save string number 4, return
  call 2: back from i=3
  call 2: no more letters on the key, return
  call 1: back from i=0
  call 1: i=1, cur[0]='b'
call 7: pos=1 cur="b" digit 7, key "pqrs"
  call 7: i=0, cur[1]='p'
call 8: pos=2 cur="bp" -> no digit left, save string number 5, return
  call 7: back from i=0
  call 7: i=1, cur[1]='q'
call 9: pos=2 cur="bq" -> no digit left, save string number 6, return
  call 7: back from i=1
  call 7: i=2, cur[1]='r'
call 10: pos=2 cur="br" -> no digit left, save string number 7, return
  call 7: back from i=2
  call 7: i=3, cur[1]='s'
call 11: pos=2 cur="bs" -> no digit left, save string number 8, return
  call 7: back from i=3
  call 7: no more letters on the key, return
  call 1: back from i=1
  call 1: i=2, cur[0]='c'
call 12: pos=1 cur="c" digit 7, key "pqrs"
  call 12: i=0, cur[1]='p'
call 13: pos=2 cur="cp" -> no digit left, save string number 9, return
  call 12: back from i=0
  call 12: i=1, cur[1]='q'
call 14: pos=2 cur="cq" -> no digit left, save string number 10, return
  call 12: back from i=1
  call 12: i=2, cur[1]='r'
call 15: pos=2 cur="cr" -> no digit left, save string number 11, return
  call 12: back from i=2
  call 12: i=3, cur[1]='s'
call 16: pos=2 cur="cs" -> no digit left, save string number 12, return
  call 12: back from i=3
  call 12: no more letters on the key, return
  call 1: back from i=2
  call 1: no more letters on the key, return
12 strings, 16 calls
```

</details>

### Cost and edge cases {#lc17-cost}

**Time.** The tree has one node for every prefix: 1 for the empty string, 3 for the first letters and 12 for the complete strings in our example, which is 16 calls. With keys of size at most 4, the tree for 4 digits has at most $1 + 4 + 16 + 64 + 256 = 341$ calls. Each leaf copies a string of n letters, so the time is $O(n \cdot 4^n)$, which is the size of the output. Compared with the brute force, 4 digits need at most 341 calls for 256 strings, whereas the brute force tries 456,976 strings.

**Space.** The array `cur` and the recursion depth need $O(n)$ extra space, and the output holds at most 256 strings of at most 5 characters each for 4 digits.

**Edge cases.** The empty input has to return 0 strings, and the program does. A single digit gives the letters of its key, 3 for the digit 2 and 4 for the digit 7. The same digit twice, as in 22, gives $3 \times 3 = 9$ strings, because letters may repeat across places. The row 7979 reaches the largest answer, $4^4 = 256$ strings. The digits 0 and 1 have no letters and are outside the statement. Without a letter to write, such a digit would make the recursion produce no strings at all.

> [!NOTE] Interview corner
> **Say aloud.** There is one place per digit, and the key of that digit is the allowed set, so the loop runs over 3 or 4 letters and recurses to the next place. Every leaf is an answer, so no pruning is needed and the time is the output size, $O(n \cdot 4^n)$, with $O(n)$ extra space. Trying the letters of a key in printed order gives dictionary order, and the next letter overwrites `cur[pos]`, so no undo is needed.
>
> **Follow-ups.** Without recursion, keep a list of the strings so far and extend every one of them by the letters of the next digit. If only the count is wanted, multiply the key sizes. If only real words are wanted, walk the digits against a prefix tree of the dictionary, which prunes branches that start no word.
>
> **Classic mistakes.** Returning one empty string for an empty input, when the convention is no strings. Forgetting the end mark before the copy, which leaves letters of an older, longer string. Mixing up `pos`, the place in the digit string, with `i`, the index in the key.

<Quiz id="q1" />

<Quiz id="q2" />

## Every well formed string of n bracket pairs {#lc22}

Practise it on LeetCode: 22. Generate Parentheses.

Given n, list every string made of n opening brackets and n closing brackets that is well formed: reading from left to right, every closing bracket matches an earlier opening bracket, and nothing is left open at the end. List the strings in dictionary order, where the opening bracket comes before the closing one. Our example is n = 3, and the answer has 5 strings, from ((())) to ()()().

### Brute force {#lc22-brute}

Write every string of 2n brackets as a bit pattern, which gives $2^{2n}$ strings, and keep those whose running count of opening minus closing brackets never drops below 0 and ends at 0. For n = 3 this is $2^6 = 64$ strings, of which 5 survive. For n = 10 it is $2^{20} = 1{,}048{,}576$ strings to find 16,796 answers. Each string takes up to 2n steps to check, so the cost is $O(n \cdot 4^n)$, and most strings are written in full and then thrown away.

<details><summary>Brute force program</summary>

```c title="brackets_brute.c"
#include <stdio.h>

#define MAXP 24

/* Looks at all 2^(2n) strings of ( and ) (bit 0 means (, the
   first character is the highest bit, so counting the mask
   up gives dictionary order) and keeps the well formed ones:
   the running count of ( minus ) never drops below 0 and ends
   at 0. */
int brackets_brute(int n, char out[][MAXP])
{
    long mask;
    int len = 2 * n, cnt = 0, i, bit, depth, ok;
    for (mask = 0; mask < (1L << len); mask++) {
        depth = 0;
        ok = 1;
        for (i = 0; i < len; i++) {
            bit = (int)((mask >> (len - 1 - i)) & 1);
            depth += bit ? -1 : 1;
            if (depth < 0)
                ok = 0;
        }
        if (!ok || depth != 0)
            continue;
        for (i = 0; i < len; i++) {
            bit = (int)((mask >> (len - 1 - i)) & 1);
            out[cnt][i] = bit ? ')' : '(';
        }
        out[cnt][len] = '\0';
        cnt++;
    }
    return cnt;
}

int main(void)
{
    char out[16][MAXP];
    int cnt = brackets_brute(3, out), r;
    for (r = 0; r < cnt; r++)
        printf("%s\n", out[r]);
    printf("%d strings\n", cnt);
    return 0;
}
```

```text output-of="brackets_brute.c"
((()))
(()())
(())()
()(())
()()()
5 strings
```

</details>

### The key observation {#lc22-idea}

A prefix of a well formed string is itself easy to describe. It must never have more closing brackets than opening ones, and it must not use more than n opening brackets. Two counters, `open` and `close`, record how many of each are written. An opening bracket is allowed while `open < n`, and a closing bracket is allowed while `close < open`. If only those two moves are ever made, every prefix is valid, so every string of length 2n reached by the recursion is well formed and no filtering at the end is needed. The opening bracket is tried first, which gives dictionary order. As in the first problem, the next write overwrites `cur[pos]`, so there is no undo line.

<Quiz id="q3" />

### The solution in C {#lc22-code}

The function `build` receives the counts `open` and `close`, the place `pos` (which always equals `open + close`) and the shared array `cur`. At `pos == 2 * n` the string is complete, so it is ended with `'\0'` and copied to the output. Otherwise there are two guarded branches, one for each bracket. The visible function `brackets` starts the recursion with all counters at 0, and the helper `build` is in the Full program box.

```c id="lc22-core"
/* Stores every well formed string with n pairs of
   brackets, in dictionary order ( comes before ).
   Returns how many strings there are. */
int brackets(int n, char out[][MAXP])
{
    char cur[MAXP];
    int cnt = 0;
    build(n, 0, 0, 0, cur, out, &cnt);
    return cnt;
}
```

<details><summary>Full program</summary>

```c title="brackets.c"
#include <stdio.h>
#include <string.h>

#define MAXP 24

/* Writes brackets into place pos of cur. open and close count
   how many ( and ) are already written. */
static void build(int n, int open, int close,
                  int pos, char cur[],
                  char out[][MAXP], int *cnt)
{
    if (pos == 2 * n) {
        cur[pos] = '\0';
        strcpy(out[*cnt], cur);
        (*cnt)++;
        return;
    }
    if (open < n) {
        cur[pos] = '(';
        build(n, open + 1, close, pos + 1,
              cur, out, cnt);
    }
    if (close < open) {
        cur[pos] = ')';
        build(n, open, close + 1, pos + 1,
              cur, out, cnt);
    }
}

/* Stores every well formed string with n pairs of
   brackets, in dictionary order ( comes before ).
   Returns how many strings there are. */
int brackets(int n, char out[][MAXP])
{
    char cur[MAXP];
    int cnt = 0;
    build(n, 0, 0, 0, cur, out, &cnt);
    return cnt;
}

int main(void)
{
    char out[16][MAXP];
    int cnt = brackets(3, out), r;
    for (r = 0; r < cnt; r++)
        printf("%s\n", out[r]);
    printf("%d strings\n", cnt);
    return 0;
}
```

</details>

```text id="lc22-out" output-of="brackets.c"
((()))
(()())
(())()
()(())
()()()
5 strings
```

<SeeLink src="verify/see/brackets.c" output="lc22-out" label="Step through this in See" />

### Trace on our example {#lc22-trace}

The program prints the 5 strings in dictionary order. In the trace every call line shows pos, open, close and the string so far, and the indented lines show the two tests.

Calls 1 to 4 write three opening brackets, because `open < n` holds each time. In call 4 `open` has reached 3, so only a closing bracket is allowed, and calls 5 and 6 write the other two. Call 7 sees `pos == 2n` and saves ((())) as string number 1. The recursion returns to call 3, where `open` is 2 and `close` is 0, so the second branch of that call writes a closing bracket and call 8 starts at (() From there call 9 writes an opening bracket, calls 9 and 10 add two closing brackets, and call 11 saves (()()) as string number 2. Back in call 8, the closing branch leads to call 12 at (()), where one more opening bracket is possible and call 13 closes it to give (())(), saved by call 14 as string number 3. Call 12 then finds `close=2 = open=2, no ) allowed`, a cut branch. The returns climb to call 2, whose closing branch starts call 15 at (). Calls 15 to 22 produce the last two strings, ()(()) in call 19 and ()()() in call 22. The whole tree has 22 calls for 5 strings, while the brute force looks at 64 strings.

<details><summary>Trace of the run</summary>

```text id="lc22-trace" output-of="trace_brackets.c"
call 1: pos=0 open=0 close=0 cur=""
  call 1: open=0 < n=3, write ( at 0
call 2: pos=1 open=1 close=0 cur="("
  call 2: open=1 < n=3, write ( at 1
call 3: pos=2 open=2 close=0 cur="(("
  call 3: open=2 < n=3, write ( at 2
call 4: pos=3 open=3 close=0 cur="((("
  call 4: open=3 = n, no more (
  call 4: close=0 < open=3, write ) at 3
call 5: pos=4 open=3 close=1 cur="((()"
  call 5: open=3 = n, no more (
  call 5: close=1 < open=3, write ) at 4
call 6: pos=5 open=3 close=2 cur="((())"
  call 6: open=3 = n, no more (
  call 6: close=2 < open=3, write ) at 5
call 7: pos=6 open=3 close=3 cur="((()))" -> pos==2n, save string number 1, return
  call 6: return
  call 5: return
  call 4: return
  call 3: close=0 < open=2, write ) at 2
call 8: pos=3 open=2 close=1 cur="(()"
  call 8: open=2 < n=3, write ( at 3
call 9: pos=4 open=3 close=1 cur="(()("
  call 9: open=3 = n, no more (
  call 9: close=1 < open=3, write ) at 4
call 10: pos=5 open=3 close=2 cur="(()()"
  call 10: open=3 = n, no more (
  call 10: close=2 < open=3, write ) at 5
call 11: pos=6 open=3 close=3 cur="(()())" -> pos==2n, save string number 2, return
  call 10: return
  call 9: return
  call 8: close=1 < open=2, write ) at 3
call 12: pos=4 open=2 close=2 cur="(())"
  call 12: open=2 < n=3, write ( at 4
call 13: pos=5 open=3 close=2 cur="(())("
  call 13: open=3 = n, no more (
  call 13: close=2 < open=3, write ) at 5
call 14: pos=6 open=3 close=3 cur="(())()" -> pos==2n, save string number 3, return
  call 13: return
  call 12: close=2 = open=2, no ) allowed
  call 12: return
  call 8: return
  call 3: return
  call 2: close=0 < open=1, write ) at 1
call 15: pos=2 open=1 close=1 cur="()"
  call 15: open=1 < n=3, write ( at 2
call 16: pos=3 open=2 close=1 cur="()("
  call 16: open=2 < n=3, write ( at 3
call 17: pos=4 open=3 close=1 cur="()(("
  call 17: open=3 = n, no more (
  call 17: close=1 < open=3, write ) at 4
call 18: pos=5 open=3 close=2 cur="()(()"
  call 18: open=3 = n, no more (
  call 18: close=2 < open=3, write ) at 5
call 19: pos=6 open=3 close=3 cur="()(())" -> pos==2n, save string number 4, return
  call 18: return
  call 17: return
  call 16: close=1 < open=2, write ) at 3
call 20: pos=4 open=2 close=2 cur="()()"
  call 20: open=2 < n=3, write ( at 4
call 21: pos=5 open=3 close=2 cur="()()("
  call 21: open=3 = n, no more (
  call 21: close=2 < open=3, write ) at 5
call 22: pos=6 open=3 close=3 cur="()()()" -> pos==2n, save string number 5, return
  call 21: return
  call 20: close=2 = open=2, no ) allowed
  call 20: return
  call 16: return
  call 15: close=1 = open=1, no ) allowed
  call 15: return
  call 2: return
  call 1: close=0 = open=0, no ) allowed
  call 1: return
5 strings, 22 calls
```

</details>

### Cost and edge cases {#lc22-cost}

**Time.** Every call writes one character, so the tree has 2n levels. The two tests guarantee that every call leads to at least one complete string, so no call is wasted, and the work is at most the number of strings times the length 2n. The number of well formed strings with n pairs is 1, 1, 2, 5, 14 and 42 for n from 0 to 5, and it grows like $4^n / (n\sqrt{n})$, so the time is $O(n \cdot C_n)$ where $C_n$ is that count. For n = 3 the tree has 22 calls, which is below $2n \times 5 = 30$. For n = 10 the count is 16,796.

**Space.** The array `cur` and the recursion take $O(n)$ extra space, plus the output.

**Edge cases.** For n = 1 the only answer is (), and for n = 2 the answers are (()) and ()(). For n = 0 the one answer is the empty string, which lies outside the statement that has n at least 1. The array size `MAXP` is 24 in this program, so n can be at most 11.

> [!NOTE] Interview corner
> **Say aloud.** Keep two counters, open and close. An opening bracket is allowed while open is below n, and a closing bracket while close is below open. Then every prefix is valid and nothing needs filtering. The number of answers is the Catalan number, so the time is $O(n \cdot C_n)$ and the extra space is $O(n)$. Trying the opening bracket first gives sorted output.
>
> **Follow-ups.** Only the count, which a formula or a counting recurrence gives without any recursion. Validating one given string, which is a single pass with a counter. Several kinds of brackets, where checking needs a stack and generation gets a loop over the kinds. The k-th string without listing all of them.
>
> **Classic mistakes.** Allowing a closing bracket when `close == open`, which creates an invalid prefix; changing `close < open` to `close <= open` is caught by a comparison with the brute force. Testing `open <= n`, which writes n + 1 opening brackets. Building all $2^{2n}$ strings and filtering them. Forgetting the string terminator.

<Quiz id="q4" />

## Choosing the allowed symbols at each place {#allowed-sets}

Both solutions have the same shape. A function fills place pos of one shared array with every symbol that is allowed there, calls itself for the next place, and saves the array when the last place is filled. What differs is the source of the allowed set. In the phone problem it is the key of the digit at that place, and no counters are needed. In the bracket problem it comes from the counters open and close, which turn the rule on every prefix into two small comparisons. When the rule is tested before a symbol is written, each call leads to at least one answer, and the running time matches the size of the output. When such a test is hard to find, the fallback is to write all strings and filter them, which the two brute force programs show to be far slower.

As a last exercise, change the second problem so that it also produces strings with two kinds of brackets, round and square, each of which must close in the right order. Decide what the state has to remember, and check how the allowed-set test changes.

<Quiz id="q5" />
