---
title: "Backtracking, Round 2, 6: Splitting Digits into an IP Address and Splitting into Palindromes"
slug: "backtracking-problems-6"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two backtracking problems that cut a string from the left: every way to turn a digit string into a valid IP address, and every way to split a string into palindromes."
tags: [data-structures, algorithms, interview-problems, backtracking, c]
series: "Data Structures and Algorithms"
series_order: 322
teaches: [lc93-restore-ip-addresses, lc131-palindrome-partitioning]
mentions: [state-space-tree, backtracking, pruning, subsets-permutations-generation]
prerequisites: [backtracking, backtracking-problems-5]
merged_from: []
---

This chapter continues the [backtracking](/backtracking#choose-explore-unchoose) routine of choosing, exploring and unchoosing. In the [previous chapter](/backtracking-problems-5) every step wrote one symbol into the next place of the answer. Here the answer is a string that is cut into pieces, and the choice at each step is where the next piece ends. A piece must pass a test before the recursion goes on with the rest of the string, and a complete answer is a cut pattern that uses every character exactly once.

The first problem cuts a string of digits into the four parts of an IP address. The second cuts a string of letters into pieces that each read the same backwards.

## Every way to cut a digit string into a valid IP address {#lc93}

Practise it on LeetCode: 93. Restore IP Addresses.

A string of 1 to 12 digits is given, with no dots in it. We must put exactly 3 dots into it, so that it becomes an IP address: four parts, each part a whole number from 0 to 255 written without a leading zero. The part `0` is allowed, while `01` and `00` are not. Every digit is used, in the original order, and the answers are listed in dictionary order.

Our example is the string `10203040`, which has 8 digits. It can be cut into 3 valid addresses.

### Brute force {#lc93-brute}

A cut is a choice of 3 gaps out of the gaps between neighbouring digits. A string of $n$ digits has $n - 1$ gaps, so there are $\binom{n-1}{3}$ ways to place the dots. For our 8 digits that is $\binom{7}{3} = 35$ placements, and for the longest allowed input of 12 digits it is $\binom{11}{3} = 165$. The brute force program tries all of them with three nested loops and checks the four parts of each placement.

The program below counts the placements it looks at. This count is small because the input has at most 12 digits, so the brute force is fast enough here. It does wasted work all the same. A placement whose first part is already invalid still has its other three parts checked, and the loops allow a part of up to 10 digits although no valid part has more than 3.

<details><summary>Brute force program</summary>

```c title="ip_splits_brute.c"
#include <stdio.h>
#include <string.h>

#define MAXP 20

/* Is s[a..b-1] a valid part: 1 to 3 digits, value 0 to
   255, no leading 0 unless the part is just "0"? */
static int good(const char *s, int a, int b)
{
    int v = 0, i;
    if (b - a < 1 || b - a > 3)
        return 0;
    if (b - a > 1 && s[a] == '0')
        return 0;
    for (i = a; i < b; i++)
        v = v * 10 + (s[i] - '0');
    return v <= 255;
}

/* Tries every place for the 3 dots: after i, j and k
   digits (i < j < k < n), checks all 4 parts of each
   placement, and keeps the good ones. *tried counts the
   placements looked at. */
int ip_splits_brute(const char *s, char out[][MAXP],
                    int *tried)
{
    int n = (int)strlen(s), cnt = 0, i, j, k, t;
    *tried = 0;
    for (i = 1; i < n; i++)
        for (j = i + 1; j < n; j++)
            for (k = j + 1; k < n; k++) {
                (*tried)++;
                if (!good(s, 0, i) || !good(s, i, j)
                    || !good(s, j, k) || !good(s, k, n))
                    continue;
                t = 0;
                memcpy(out[cnt] + t, s, i);
                t += i;
                out[cnt][t++] = '.';
                memcpy(out[cnt] + t, s + i, j - i);
                t += j - i;
                out[cnt][t++] = '.';
                memcpy(out[cnt] + t, s + j, k - j);
                t += k - j;
                out[cnt][t++] = '.';
                memcpy(out[cnt] + t, s + k, n - k);
                out[cnt][t + n - k] = '\0';
                cnt++;
            }
    return cnt;
}

int main(void)
{
    char out[32][MAXP];
    int tried, cnt = ip_splits_brute("10203040", out, &tried), r;
    for (r = 0; r < cnt; r++)
        printf("%s\n", out[r]);
    printf("%d addresses, %d placements tried\n", cnt, tried);
    return 0;
}
```

```text output-of="ip_splits_brute.c"
10.20.30.40
10.203.0.40
102.0.30.40
3 addresses, 35 placements tried
```

</details>

### The key observation {#lc93-idea}

We build the address from the left. At position `pos` we try a part of 1, 2 and then 3 digits, shorter first. Two rules decide whether a part is valid: it must not start with `0` unless it is exactly `0`, and its value must be at most 255. If a part of some length fails, every longer part from the same `pos` fails as well. A leading zero stays a leading zero, and a number above 255 stays above 255 when more digits are appended. The loop over lengths can therefore stop at the first failure.

A valid part gets a dot after it, and the same problem is solved on the rest of the string with one part fewer to place. Before the loop there is a cheap check on the digits that remain: with $p$ parts still to place, the remaining digits must be at least $p$ (one per part) and at most $3p$. Outside that range no choice can succeed, so the call returns at once. When four parts are done and no digit is left, the address is saved.

Shorter parts are tried first, and a dot sorts before every digit. For this reason the addresses come out in dictionary order without any sorting.

<Quiz id="q1" />

### The solution in C {#lc93-code}

The test for one part is a small function. It receives the start of the part and its length, which is 1 to 3.

```c id="lc93-part"
/* Is s[0..len-1] a valid part: value 0 to 255, and no
   leading 0 unless the part is just "0"? */
static int part_ok(const char *s, int len)
{
    int v = 0, i;
    if (len > 1 && s[0] == '0')
        return 0;
    for (i = 0; i < len; i++)
        v = v * 10 + (s[i] - '0');
    return v <= 255;
}
```

The function `cut` does the search. Its arguments are the string `s` with its length `n`, the position `pos` where the next part starts, the number of finished parts `part`, the length `at` of the text built so far in `cur`, and the output array. This first block holds the two stopping rules.

```c id="lc93-core"
/* Cuts the next part from s[pos..]. part parts are done
   and sit in cur[0..at-1], each with a dot after it. */
static void cut(const char *s, int n, int pos,
                int part, int at, char cur[],
                char out[][MAXP], int *cnt)
{
    int len, left = n - pos;
    if (part == 4) {
        if (left == 0) {
            cur[at - 1] = '\0';
            strcpy(out[*cnt], cur);
            (*cnt)++;
        }
        return;
    }
    if (left < 4 - part || left > 3 * (4 - part))
        return;
```

The first rule is the base case. With four parts placed, the call saves `cur` if no digit is left and returns in either case. Saving overwrites the final dot, which `cur[at - 1]` points at, with the end-of-string mark. The second rule is the digit-count check described above: `left < 4 - part` means too few digits for the parts still missing, and `left > 3 * (4 - part)` means too many.

The second half of `cut` is the loop over part lengths.

```c id="lc93-loop"
    for (len = 1; len <= 3 && len <= left; len++) {
        if (!part_ok(s + pos, len))
            break;
        memcpy(cur + at, s + pos, len);
        cur[at + len] = '.';
        cut(s, n, pos + len, part + 1, at + len + 1,
            cur, out, cnt);
    }
}
```

For each length the part is tested, and the first failure ends the loop with `break`. A valid part is copied into `cur` followed by a dot, and the recursion continues at `pos + len` with `part + 1`. Nothing has to be undone afterwards, because the next length overwrites the same cells of `cur`, and a deeper call only reads the first `at` characters. The wrapper `ip_splits` starts the search with `pos`, `part` and `at` all 0, and it is shown in the Full program box together with `main`.

<details><summary>Full program</summary>

```c title="ip_splits.c"
#include <stdio.h>
#include <string.h>

#define MAXP 20

/* Is s[0..len-1] a valid part: value 0 to 255, and no
   leading 0 unless the part is just "0"? */
static int part_ok(const char *s, int len)
{
    int v = 0, i;
    if (len > 1 && s[0] == '0')
        return 0;
    for (i = 0; i < len; i++)
        v = v * 10 + (s[i] - '0');
    return v <= 255;
}

/* Cuts the next part from s[pos..]. part parts are done
   and sit in cur[0..at-1], each with a dot after it. */
static void cut(const char *s, int n, int pos,
                int part, int at, char cur[],
                char out[][MAXP], int *cnt)
{
    int len, left = n - pos;
    if (part == 4) {
        if (left == 0) {
            cur[at - 1] = '\0';
            strcpy(out[*cnt], cur);
            (*cnt)++;
        }
        return;
    }
    if (left < 4 - part || left > 3 * (4 - part))
        return;
    for (len = 1; len <= 3 && len <= left; len++) {
        if (!part_ok(s + pos, len))
            break;
        memcpy(cur + at, s + pos, len);
        cur[at + len] = '.';
        cut(s, n, pos + len, part + 1, at + len + 1,
            cur, out, cnt);
    }
}

/* Stores every way to put 3 dots into the digit string
   s (1 to 12 digits) so that all 4 parts are valid, in
   dictionary order. Returns how many ways there are. */
int ip_splits(const char *s, char out[][MAXP])
{
    char cur[MAXP];
    int cnt = 0;
    cut(s, (int)strlen(s), 0, 0, 0, cur, out, &cnt);
    return cnt;
}

int main(void)
{
    char out[32][MAXP];
    int cnt = ip_splits("10203040", out), r;
    for (r = 0; r < cnt; r++)
        printf("%s\n", out[r]);
    printf("%d addresses\n", cnt);
    return 0;
}
```

</details>

```text id="lc93-out" output-of="ip_splits.c"
10.20.30.40
10.203.0.40
102.0.30.40
3 addresses
```

<SeeLink src="verify/see/ip_splits.c" output="lc93-out" label="Step through this in See" />

### Trace on our example {#lc93-trace}

The trace prints one line for every decision of the search. It makes 27 calls in all, and the three addresses are saved by calls 16, 20 and 27.

The root call tries `1` as the first part. It leads to calls 2 to 7 and yields nothing. Call 2 takes `0` as the second part and call 3 takes `2` as the third part, which leaves 5 digits for the last part, and call 4 returns because one part holds at most 3 digits. Call 3 also tries `20`, which leaves 4 digits, and `203`, which leaves 3. The remaining branches die because the later part `04` has a leading zero, because four parts leave 2 digits unused, or because the second part `02` has a leading zero.

The root then tries `10`, which produces calls 8 to 20. Here the second part `20` leads to the third part `30` and the last part `40`. Call 16 sees 4 parts and no digit left, so it saves the first address, whose parts are 10, 20, 30 and 40. The second part `203` leads to the parts `0` and `40`, and call 20 saves the second address, with the parts 10, 203, 0 and 40. In between, the part `304` is rejected because it is above 255, and the loop stops there without trying `3040`.

The root finally tries `102`, which produces calls 21 to 27. The parts `0`, `30` and `40` follow, and call 27 saves the third address, with the parts 102, 0, 30 and 40. The part `1020` is never examined, because the loop in the root allows at most 3 digits.

<Quiz id="q2" />

<details><summary>Trace of the run</summary>

```text id="lc93-trace" output-of="ip_splits_trace.c"
digits "10203040"
call 1: pos=0 part=0 left=8 cur=""
  call 1: len=1 part "1" valid, next part from pos 1
call 2: pos=1 part=1 left=7 cur="1"
  call 2: len=1 part "0" valid, next part from pos 2
call 3: pos=2 part=2 left=6 cur="1"
  call 3: len=1 part "2" valid, next part from pos 3
call 4: pos=3 part=3 left=5 cur="1" -> 5 digits cannot fill 1 parts of 1 to 3 digits, return
  call 3: back from len=1
  call 3: len=2 part "20" valid, next part from pos 4
call 5: pos=4 part=3 left=4 cur="1" -> 4 digits cannot fill 1 parts of 1 to 3 digits, return
  call 3: back from len=2
  call 3: len=3 part "203" valid, next part from pos 5
call 6: pos=5 part=3 left=3 cur="1"
  call 6: len=1 part "0" valid, next part from pos 6
call 7: pos=6 part=4 left=2 cur="1" -> 4 parts but 2 digit(s) left, return
  call 6: back from len=1
  call 6: len=2 part "04" has a leading 0, longer parts cannot be valid either, stop
  call 6: return
  call 3: back from len=3
  call 3: return
  call 2: back from len=1
  call 2: len=2 part "02" has a leading 0, longer parts cannot be valid either, stop
  call 2: return
  call 1: back from len=1
  call 1: len=2 part "10" valid, next part from pos 2
call 8: pos=2 part=1 left=6 cur="10"
  call 8: len=1 part "2" valid, next part from pos 3
call 9: pos=3 part=2 left=5 cur="10"
  call 9: len=1 part "0" valid, next part from pos 4
call 10: pos=4 part=3 left=4 cur="10" -> 4 digits cannot fill 1 parts of 1 to 3 digits, return
  call 9: back from len=1
  call 9: len=2 part "03" has a leading 0, longer parts cannot be valid either, stop
  call 9: return
  call 8: back from len=1
  call 8: len=2 part "20" valid, next part from pos 4
call 11: pos=4 part=2 left=4 cur="10"
  call 11: len=1 part "3" valid, next part from pos 5
call 12: pos=5 part=3 left=3 cur="10"
  call 12: len=1 part "0" valid, next part from pos 6
call 13: pos=6 part=4 left=2 cur="10" -> 4 parts but 2 digit(s) left, return
  call 12: back from len=1
  call 12: len=2 part "04" has a leading 0, longer parts cannot be valid either, stop
  call 12: return
  call 11: back from len=1
  call 11: len=2 part "30" valid, next part from pos 6
call 14: pos=6 part=3 left=2 cur="10"
  call 14: len=1 part "4" valid, next part from pos 7
call 15: pos=7 part=4 left=1 cur="10" -> 4 parts but 1 digit(s) left, return
  call 14: back from len=1
  call 14: len=2 part "40" valid, next part from pos 8
call 16: pos=8 part=4 left=0 cur="10" -> 4 parts and no digit left, save address number 1, return
  call 14: back from len=2
  call 14: return
  call 11: back from len=2
  call 11: len=3 part "304" is above 255, longer parts cannot be valid either, stop
  call 11: return
  call 8: back from len=2
  call 8: len=3 part "203" valid, next part from pos 5
call 17: pos=5 part=2 left=3 cur="10"
  call 17: len=1 part "0" valid, next part from pos 6
call 18: pos=6 part=3 left=2 cur="10"
  call 18: len=1 part "4" valid, next part from pos 7
call 19: pos=7 part=4 left=1 cur="10" -> 4 parts but 1 digit(s) left, return
  call 18: back from len=1
  call 18: len=2 part "40" valid, next part from pos 8
call 20: pos=8 part=4 left=0 cur="10" -> 4 parts and no digit left, save address number 2, return
  call 18: back from len=2
  call 18: return
  call 17: back from len=1
  call 17: len=2 part "04" has a leading 0, longer parts cannot be valid either, stop
  call 17: return
  call 8: back from len=3
  call 8: return
  call 1: back from len=2
  call 1: len=3 part "102" valid, next part from pos 3
call 21: pos=3 part=1 left=5 cur="102"
  call 21: len=1 part "0" valid, next part from pos 4
call 22: pos=4 part=2 left=4 cur="102"
  call 22: len=1 part "3" valid, next part from pos 5
call 23: pos=5 part=3 left=3 cur="102"
  call 23: len=1 part "0" valid, next part from pos 6
call 24: pos=6 part=4 left=2 cur="102" -> 4 parts but 2 digit(s) left, return
  call 23: back from len=1
  call 23: len=2 part "04" has a leading 0, longer parts cannot be valid either, stop
  call 23: return
  call 22: back from len=1
  call 22: len=2 part "30" valid, next part from pos 6
call 25: pos=6 part=3 left=2 cur="102"
  call 25: len=1 part "4" valid, next part from pos 7
call 26: pos=7 part=4 left=1 cur="102" -> 4 parts but 1 digit(s) left, return
  call 25: back from len=1
  call 25: len=2 part "40" valid, next part from pos 8
call 27: pos=8 part=4 left=0 cur="102" -> 4 parts and no digit left, save address number 3, return
  call 25: back from len=2
  call 25: return
  call 22: back from len=2
  call 22: len=3 part "304" is above 255, longer parts cannot be valid either, stop
  call 22: return
  call 21: back from len=1
  call 21: len=2 part "03" has a leading 0, longer parts cannot be valid either, stop
  call 21: return
  call 1: back from len=3
  call 1: return
3 addresses, 27 calls
```

</details>

### Cost and edge cases {#lc93-cost}

The search tree has 4 levels of parts and each call has at most 3 children, one for each part length. So there are at most $3^4 = 81$ complete cut patterns, and at most $1 + 3 + 9 + 27 + 81 = 121$ calls. These limits do not grow with the input, since the input has at most 12 digits. The work per call is a few comparisons and the copy of a part, and saving an answer copies at most 15 characters. The running time is therefore a constant, and the interviewer mostly wants to hear the bound of 3 choices over 4 levels. The brute force performs about $n^3/6$ placements for $n$ digits, each checked in $O(n)$ time, which is far larger for a growing $n$ but equally small for 12 digits.

The space is the recursion depth of 4 plus the array `cur`, which holds at most 15 characters, a part of 3 digits plus a dot, four times, without the last dot, plus the end mark. The output array is the only memory that depends on the number of answers.

Edge cases follow from the digit-count check.
- A string with fewer than 4 digits, such as `123`, has no address. The check fails in the root, because there are fewer digits than parts.
- A string with more than 12 digits fails the same check from above. Thirteen ones give no address.
- The string `0000` has exactly one address, in which every part is the single digit `0`.
- The string `0100` has exactly one address, with the parts 0, 1, 0 and 0. The part `01` is rejected, so the first part has to be the single digit `0`.
- The string `25525` has 4 addresses. Each of the 4 placements puts the one extra digit into a different part, and every part stays at most 255.
- The empty string has no address.

> [!NOTE] Interview corner
> **What to say aloud.** "I cut the address from the left. At each position I try a part of 1, 2 or 3 digits. A part is valid if it has no leading zero unless it is exactly zero and its value is at most 255. When a part fails, every longer part fails too, so I stop that loop. Before the loop I check that the remaining digits can fill the remaining parts, between 1 and 3 each. With four parts done and no digit left, I save the address. There are at most 3 choices on 4 levels, so the work is bounded by a constant."
>
> **Usual follow-ups.** Return only the number of addresses, by replacing the saving step with a counter. Check whether one given string is a valid address. Do the same for IPv6-style groups, where the part length and the allowed values change and the code keeps its shape.
>
> **Classic mistakes.** Rejecting the single `0` together with parts such as `01`. Computing the value of a part with many digits in an `int` before checking its length, which can overflow. Accepting an answer while digits are still unused. Leaving a dot at the end of the saved string.

## Every way to cut a string into palindrome pieces {#lc131}

Practise it on LeetCode: 131. Palindrome Partitioning.

A string of lowercase letters is given, with 1 to 16 letters. We must cut it into consecutive pieces so that every piece is a palindrome, meaning that it reads the same forwards and backwards. A single letter is a palindrome. Every letter belongs to exactly one piece, the order is kept, and the answers are listed in dictionary order. The pieces are printed with spaces between them.

Our example is `aabaa`. It has 6 ways to be cut.

### Brute force {#lc131-brute}

Between 5 letters there are 4 gaps, and each gap is either cut or not. So there are $2^4 = 16$ cut patterns, and in general $2^{n-1}$ for $n$ letters. The brute force program writes each pattern as a number whose bits say which gaps are cut, checks every piece of the pattern, and keeps the patterns in which all pieces are palindromes. For our example it keeps 6 of the 16.

The cost is $2^{n-1}$ patterns times about $n$ for the checks. The program also works through the whole pattern after an early piece such as `ab` has failed, since it never looks at the pieces until the pattern is complete. With 16 letters the patterns number $2^{15} = 32768$, and most of them contain a piece that is not a palindrome.

<details><summary>Brute force program</summary>

```c title="palin_cuts_brute.c"
#include <stdio.h>
#include <string.h>

#define MAXP 40

static int is_pal(const char *s, int lo, int hi)
{
    while (lo < hi)
        if (s[lo++] != s[hi--])
            return 0;
    return 1;
}

/* Every pattern of cuts is a mask of n - 1 bits (bit i
   set: a cut after letter i). Tries all 2^(n-1) masks,
   checks every piece of each one, and keeps the masks
   whose pieces all read the same backwards. */
int palin_cuts_brute(const char *s, char out[][MAXP])
{
    int n = (int)strlen(s), cnt = 0, mask, i, start, t, ok;
    if (n == 0) {
        out[0][0] = '\0';
        return 1;
    }
    for (mask = 0; mask < (1 << (n - 1)); mask++) {
        ok = 1;
        start = 0;
        t = 0;
        for (i = 0; i < n; i++) {
            out[cnt][t++] = s[i];
            if (i == n - 1 || ((mask >> i) & 1)) {
                if (!is_pal(s, start, i))
                    ok = 0;
                start = i + 1;
                out[cnt][t++] = ' ';
            }
        }
        out[cnt][t - 1] = '\0';
        if (ok)
            cnt++;
    }
    return cnt;
}

int main(void)
{
    char out[64][MAXP];
    int cnt = palin_cuts_brute("aabaa", out), r;
    for (r = 0; r < cnt; r++)
        printf("%s\n", out[r]);
    printf("%d ways out of %d cut patterns\n", cnt, 1 << 4);
    return 0;
}
```

```text output-of="palin_cuts_brute.c"
aabaa
aa b aa
a a b aa
a aba a
aa b a a
a a b a a
6 ways out of 16 cut patterns
```

</details>

### The key observation {#lc131-idea}

We cut from the left again. At position `pos` the next piece ends at some position `end` from `pos` to the last letter. For each `end` we test the piece `s[pos..end]`. If it is a palindrome we write it into the answer and solve the same problem on the rest, starting at `end + 1`. A piece that is not a palindrome is skipped at once, so none of the cut patterns that start with it are ever generated. When `pos` has reached the end of the string, every letter is used and the answer is saved.

The pieces are tried from the shortest, and a space sorts before every letter. This gives dictionary order again. The test for a piece is a plain two-pointer comparison from both ends.

<Quiz id="q3" />

### The solution in C {#lc131-code}

The palindrome test compares the first and the last letter of the piece and moves both ends inward.

```c id="lc131-pal"
/* Does s[lo..hi] read the same backwards? */
static int is_pal(const char *s, int lo, int hi)
{
    while (lo < hi)
        if (s[lo++] != s[hi--])
            return 0;
    return 1;
}
```

The function `cut` carries the search.

```c id="lc131-core"
/* Chooses the next piece s[pos..end], which must be a
   palindrome, then cuts the rest. cur holds the pieces
   so far, each with a space after it; at is its length. */
static void cut(const char *s, int n, int pos,
                int at, char cur[],
                char out[][MAXP], int *cnt)
{
    int end;
    if (pos == n) {
        cur[at ? at - 1 : 0] = '\0';
        strcpy(out[*cnt], cur);
        (*cnt)++;
        return;
    }
    for (end = pos; end < n; end++) {
        if (!is_pal(s, pos, end))
            continue;
        memcpy(cur + at, s + pos, end - pos + 1);
        cur[at + end - pos + 1] = ' ';
        cut(s, n, end + 1, at + end - pos + 2,
            cur, out, cnt);
    }
}
```

The argument `pos` is the first letter of the next piece, `at` is the length of the text in `cur`, and each saved piece is followed by a space. When `pos == n` the answer is complete. The expression `cur[at ? at - 1 : 0]` overwrites the trailing space with the end mark, and for the empty string, where nothing has been written, it simply writes the mark at the start.

Inside the loop, a piece that fails the test is skipped with `continue`. The earlier IP problem could use `break` for an invalid part, because a longer part could never become valid again. Palindromes have no such rule. In `aabaa` the piece `a` is a palindrome, `aa` too, `aab` is not, `aaba` is not, and `aabaa` is again one, so the loop must look at every `end`. The piece is copied into `cur`, followed by a space, and the recursion continues at `end + 1`. Nothing needs to be undone, since the next piece overwrites the same cells. The wrapper `palin_cuts` and `main` are in the Full program box.

<details><summary>Full program</summary>

```c title="palin_cuts.c"
#include <stdio.h>
#include <string.h>

#define MAXP 40

/* Does s[lo..hi] read the same backwards? */
static int is_pal(const char *s, int lo, int hi)
{
    while (lo < hi)
        if (s[lo++] != s[hi--])
            return 0;
    return 1;
}

/* Chooses the next piece s[pos..end], which must be a
   palindrome, then cuts the rest. cur holds the pieces
   so far, each with a space after it; at is its length. */
static void cut(const char *s, int n, int pos,
                int at, char cur[],
                char out[][MAXP], int *cnt)
{
    int end;
    if (pos == n) {
        cur[at ? at - 1 : 0] = '\0';
        strcpy(out[*cnt], cur);
        (*cnt)++;
        return;
    }
    for (end = pos; end < n; end++) {
        if (!is_pal(s, pos, end))
            continue;
        memcpy(cur + at, s + pos, end - pos + 1);
        cur[at + end - pos + 1] = ' ';
        cut(s, n, end + 1, at + end - pos + 2,
            cur, out, cnt);
    }
}

/* Stores every way to cut s (1 to 16 small letters) into
   pieces that all read the same backwards, the pieces
   separated by a space, in dictionary order. Returns how
   many ways there are. */
int palin_cuts(const char *s, char out[][MAXP])
{
    char cur[MAXP];
    int cnt = 0;
    cut(s, (int)strlen(s), 0, 0, cur, out, &cnt);
    return cnt;
}

int main(void)
{
    char out[64][MAXP];
    int cnt = palin_cuts("aabaa", out), r;
    for (r = 0; r < cnt; r++)
        printf("%s\n", out[r]);
    printf("%d ways\n", cnt);
    return 0;
}
```

</details>

```text id="lc131-out" output-of="palin_cuts.c"
a a b a a
a a b aa
a aba a
aa b a a
aa b aa
aabaa
6 ways
```

<SeeLink src="verify/see/palin_cuts.c" output="lc131-out" label="Step through this in See" />

### Trace on our example {#lc131-trace}

The search makes 15 calls on `aabaa` and saves the 6 ways in this order. Call numbers refer to the lines of the trace.

The root chooses `a` as the first piece, and call 2 chooses `a` again. Call 3 chooses `b`, call 4 chooses `a` and call 5 chooses the last `a`. Call 6 starts at the end of the string and saves way 1, `a a b a a`. Back in call 4 the piece `aa` is also a palindrome, and call 7 saves way 2, `a a b aa`. In call 3 the pieces `ba` and `baa` fail the test and are skipped.

Call 2 skips `ab` and accepts `aba`. Call 8 takes the last `a`, and call 9 saves way 3, `a aba a`. The piece `abaa` is skipped.

The root then chooses `aa`. Call 10 takes `b`, call 11 takes `a` and call 12 takes the last `a`, and call 13 saves way 4, `aa b a a`. Call 11 also takes `aa`, and call 14 saves way 5, `aa b aa`. Finally the root skips `aab` and `aaba`, accepts the whole string `aabaa`, and call 15 saves way 6.

Every call except the root was started by a piece that passed the test. The brute force looked at 16 cut patterns, while the search made 15 calls and wrote 6 answers.

<details><summary>Trace of the run</summary>

```text id="lc131-trace" output-of="palin_cuts_trace.c"
string "aabaa"
call 1: pos=0 cur="" rest="aabaa"
  call 1: end=0 piece "a" is a palindrome, cut the rest from 1
call 2: pos=1 cur="a" rest="abaa"
  call 2: end=1 piece "a" is a palindrome, cut the rest from 2
call 3: pos=2 cur="a" rest="baa"
  call 3: end=2 piece "b" is a palindrome, cut the rest from 3
call 4: pos=3 cur="a" rest="aa"
  call 4: end=3 piece "a" is a palindrome, cut the rest from 4
call 5: pos=4 cur="a" rest="a"
  call 5: end=4 piece "a" is a palindrome, cut the rest from 5
call 6: pos=5 cur="a" rest="" -> nothing left to cut, save way number 1, return
  call 5: back from end=4
  call 5: return
  call 4: back from end=3
  call 4: end=4 piece "aa" is a palindrome, cut the rest from 5
call 7: pos=5 cur="a" rest="" -> nothing left to cut, save way number 2, return
  call 4: back from end=4
  call 4: return
  call 3: back from end=2
  call 3: end=3 piece "ba" is not a palindrome, skip
  call 3: end=4 piece "baa" is not a palindrome, skip
  call 3: return
  call 2: back from end=1
  call 2: end=2 piece "ab" is not a palindrome, skip
  call 2: end=3 piece "aba" is a palindrome, cut the rest from 4
call 8: pos=4 cur="a" rest="a"
  call 8: end=4 piece "a" is a palindrome, cut the rest from 5
call 9: pos=5 cur="a" rest="" -> nothing left to cut, save way number 3, return
  call 8: back from end=4
  call 8: return
  call 2: back from end=3
  call 2: end=4 piece "abaa" is not a palindrome, skip
  call 2: return
  call 1: back from end=0
  call 1: end=1 piece "aa" is a palindrome, cut the rest from 2
call 10: pos=2 cur="aa" rest="baa"
  call 10: end=2 piece "b" is a palindrome, cut the rest from 3
call 11: pos=3 cur="aa" rest="aa"
  call 11: end=3 piece "a" is a palindrome, cut the rest from 4
call 12: pos=4 cur="aa" rest="a"
  call 12: end=4 piece "a" is a palindrome, cut the rest from 5
call 13: pos=5 cur="aa" rest="" -> nothing left to cut, save way number 4, return
  call 12: back from end=4
  call 12: return
  call 11: back from end=3
  call 11: end=4 piece "aa" is a palindrome, cut the rest from 5
call 14: pos=5 cur="aa" rest="" -> nothing left to cut, save way number 5, return
  call 11: back from end=4
  call 11: return
  call 10: back from end=2
  call 10: end=3 piece "ba" is not a palindrome, skip
  call 10: end=4 piece "baa" is not a palindrome, skip
  call 10: return
  call 1: back from end=1
  call 1: end=2 piece "aab" is not a palindrome, skip
  call 1: end=3 piece "aaba" is not a palindrome, skip
  call 1: end=4 piece "aabaa" is a palindrome, cut the rest from 5
call 15: pos=5 cur="aabaa" rest="" -> nothing left to cut, save way number 6, return
  call 1: back from end=4
  call 1: return
6 ways, 15 calls
```

</details>

### Cost and edge cases {#lc131-cost}

The worst case is a string whose letters are all equal, because then every piece is a palindrome and every one of the $2^{n-1}$ cut patterns is an answer. The string `aaaa` has $2^3 = 8$ ways, and 16 equal letters have $2^{15} = 32768$. Each answer has about $2n$ characters, so the time is $O(n \cdot 2^n)$, and no algorithm can do better because the output itself has that size. When the letters are different, the search is much cheaper, since it stops at every piece that fails.

The palindrome test costs $O(n)$ for each piece, so each call spends up to $O(n^2)$ in the loop. A common follow-up removes this by filling a table once. Let `pal[i][j]` say whether `s[i..j]` is a palindrome. It is true when `s[i] == s[j]` and either the piece has at most 2 letters or `pal[i+1][j-1]` is true. Filling the table takes $O(n^2)$, and then each test costs $O(1)$.

The space is the recursion depth of at most $n$ plus the array `cur`, which holds the pieces and spaces, so at most $2n$ characters. The answers need additional space.

Edge cases:
- The empty string has exactly one way, the empty list of pieces, and the program saves an empty line.
- A single letter has one way, the letter itself.
- A string of different letters such as `abcd` has exactly one way, every letter alone.
- A string such as `abcba`, which is a palindrome as a whole, has 3 ways: all letters alone, `a bcb a` and `abcba`.
- A string of equal letters has the largest number of ways, as computed above.

> [!NOTE] Interview corner
> **What to say aloud.** "I cut from the left. At position `pos` I try every end for the next piece. If the piece is a palindrome I add it to the current answer and solve the rest of the string from `end + 1`. When `pos` reaches the end of the string, I save the answer. The worst case is a string of equal letters, which has $2^{n-1}$ answers, so exponential time is unavoidable here."
>
> **Usual follow-ups.** Use a table of palindrome flags to make each test constant time. Find only the smallest number of pieces, which is a dynamic programming question that does not list the cuts. Return the count of ways only.
>
> **Classic mistakes.** Using `break` when a piece fails the test, which loses longer palindromes. Forgetting to remove the last space. Starting the next piece at `end` instead of `end + 1`. Treating the empty string as having no answer.

<Quiz id="q4" />

## How the two cuts compare {#cuts}

Both problems are searches over where to end the next piece. The IP problem has at most 3 choices on each of 4 levels, so its tree is small, and a failed part ends its loop because longer parts fail too. The palindrome problem has up to $n$ choices on each level and the tree can reach $2^{n-1}$ answers, so a failed piece is skipped and the loop goes on. Both check a piece before recursing, and both end when the position reaches the end of the string. Both also use the same recording trick: the answer is written into one array, and later choices overwrite earlier ones, so there is no separate undo step.

As a last exercise, change the IP problem to allow parts of 0 to 99 only, and decide which line of `part_ok` and which constant in the check on `left` must change.

The next chapter keeps the same routine with choices in a grid of letters and with sticks that form a square.

<Quiz id="q5" />
