---
title: "Hash Maps 2: Intersection of Two Arrays, Consistent Letter Mapping and More"
slug: "hash-maps-problems-2"
date: "2026-12-24"
updated: "2026-12-24"
description: "Three hash-table problems solved in C: the values two arrays have in common, whether one text can be rewritten letter by letter into another, and whether a list of words follows a pattern. Each one is reduced to a membership or one-to-one test that a hash table answers in a single step."
tags: [data-structures, algorithms, interview-problems, hash-maps, c]
series: "Data Structures and Algorithms"
series_order: 64
teaches: [lc349-intersection-of-two-arrays, lc205-isomorphic-strings, lc290-word-pattern]
mentions: [open-addressing, linear-probing, primary-clustering, quadratic-probing]
prerequisites: [open-addressing, hash-maps-problems-1]
merged_from: []
---

A hash table turns a key into a slot number, and [open addressing](/open-addressing#linear-probing) stores every key in the table itself: if the slot is taken by a different key, the search steps to the next slot and stops at the key or at an empty slot. The same steps that store a key later find it again, so the question "have I seen this key?" costs a few steps instead of a scan of the whole array. The [previous chapter](/hash-maps-problems-1) used this for pairs that add up to a target, repeated values, anagrams and the first lonely letter. The [chapter on hashing](/hashing#hash-functions) explains how a hash function picks the slot.

A set stores keys only. A map stores a value next to each key, such as a count, a position or a partner letter. This chapter has three problems. The first asks which values two arrays share, and a set answers it. The second asks whether one text can be rewritten into another letter by letter, which needs two maps that are inverses of each other. The third asks the same question for whole words, so one of the two maps needs strings as keys.

## Values common to two arrays {#lc349}

Practise it on LeetCode: 349. Intersection of Two Arrays.

We are given two integer arrays `a` and `b`, in any order and possibly with repeated values. The task is to list every value that occurs in both arrays, each value once. The order of the answer is free, and our program lists the values in the order in which they first appear in `b`.

Our example has `a` = 40, 15, 40, 251, 6, 15 with 6 values and `b` = 251, 9, 15, 251, 7, 40, 251, 15 with 8 values. The values 251, 15 and 40 occur in both, so the answer is 251, 15, 40, which is 3 values. The value 6 occurs only in `a`, and 9 and 7 occur only in `b`. The value 251 occurs 3 times in `b` but must be listed once.

### Brute force {#lc349-brute}

The direct way follows the question. For each value of `b`, scan all of `a` to see whether it occurs there, and scan the answer built so far to see whether the value was already listed. One value of `b` costs about $n + k$ comparisons, where $n$ is the length of `a` and $k$ the number of values listed so far, so the whole job costs about $n \cdot m$ comparisons for arrays of lengths $n$ and $m$. For two arrays of 1000 values each that is 1000 × 1000 = 1000000 comparisons for the membership tests alone.

Sorting both arrays and walking them with two pointers also works. It costs time for the sorting and rearranges the data. A hash table needs no sorting and keeps the order of `b`.

<details><summary>Brute force program</summary>

```c title="common_once_brute.c"
#include <stdio.h>

/* Same answer, no hashing: for every value of b, scan
   a for it and scan out to see whether it was already
   reported. */
int common_once_brute(const int a[], int n,
                      const int b[], int m, int out[])
{
    int i, j, t, k = 0;
    for (j = 0; j < m; j++) {
        int inA = 0, seen = 0;
        for (i = 0; i < n; i++)
            if (a[i] == b[j])
                inA = 1;
        for (t = 0; t < k; t++)
            if (out[t] == b[j])
                seen = 1;
        if (inA && !seen)
            out[k++] = b[j];
    }
    return k;
}

int main(void)
{
    int a[] = {40, 15, 40, 251, 6, 15};
    int b[] = {251, 9, 15, 251, 7, 40, 251, 15};
    int out[8], i, k;
    k = common_once_brute(a, 6, b, 8, out);
    for (i = 0; i < k; i++)
        printf("%d ", out[i]);
    printf("\n%d values\n", k);
    return 0;
}
```

```text output-of="common_once_brute.c"
251 15 40 
3 values
```

</details>

### The key observation {#lc349-idea}

The only question asked about each value of `b` is whether it occurs in `a`, and a hash set answers that in one step. So the plan has two phases. First put every value of `a` into a set. Then walk through `b` once and list a value the first time it is found in the set.

To avoid listing a value twice, the program marks its slot as done. It does not delete the key. Deleting a key from an open-addressing table can cut the chain of probes that other keys rely on, as the section on [deletion](/open-addressing#deletion) shows, and a mark has no such side effect.

This is correct because after the first phase the set holds exactly the distinct values of `a`. During the second phase, `b[j]` is listed exactly when it is in the set and its mark is not yet set. Every common value is therefore listed once, at its first appearance in `b`.

### The solution in C {#lc349-code}

The table is three arrays of `M` = 211 entries. `key` holds the stored values, `used` says whether a slot is occupied and `done` says whether the value in it was listed. The function `find` returns the slot of `x`, or the empty slot where `x` would go, so one function serves for both inserting and searching. The cast to `unsigned` before the remainder keeps the slot between 0 and 210 even for negative values.

The function `common_once` clears `used` and `done` first, because static arrays keep their contents between calls. The first loop puts every `a[i]` into its slot. The second loop looks up each `b[i]`: when the slot is used and not yet done, the value is marked and appended to `out`.

The comment names the one condition on the input: at most 100 distinct values in `a`. Then the table is under half full, and the load is 100/211, about 0.47, so every probe sequence is short. A completely full table would make `find` loop forever, because it would never meet an empty slot.

```c id="lc349-core"
/* Stores in out the values found in both a and b, each
   once, in the order they first appear in b. Returns
   how many. Needs n <= 100 (table size M). */
int common_once(const int a[], int n,
                const int b[], int m,
                int out[])
{
    int i, h, k = 0;
    for (h = 0; h < M; h++)
        used[h] = done[h] = 0;
    for (i = 0; i < n; i++) {
        h = find(a[i]);
        used[h] = 1;
        key[h] = a[i];
    }
    for (i = 0; i < m; i++) {
        h = find(b[i]);
        if (used[h] && !done[h]) {
            done[h] = 1;
            out[k++] = b[i];
        }
    }
    return k;
}
```

<details><summary>Full program</summary>

```c title="common_once.c"
#include <stdio.h>

#define M 211  /* table size, prime */
static int key[M], used[M], done[M];

/* the slot of x, or the empty slot where x goes */
static int find(int x)
{
    int h = (int)((unsigned)x % M);
    while (used[h] && key[h] != x)
        h = (h + 1) % M;
    return h;
}

/* Stores in out the values found in both a and b, each
   once, in the order they first appear in b. Returns
   how many. Needs n <= 100 (table size M). */
int common_once(const int a[], int n,
                const int b[], int m,
                int out[])
{
    int i, h, k = 0;
    for (h = 0; h < M; h++)
        used[h] = done[h] = 0;
    for (i = 0; i < n; i++) {
        h = find(a[i]);
        used[h] = 1;
        key[h] = a[i];
    }
    for (i = 0; i < m; i++) {
        h = find(b[i]);
        if (used[h] && !done[h]) {
            done[h] = 1;
            out[k++] = b[i];
        }
    }
    return k;
}

int main(void)
{
    int a[] = {40, 15, 40, 251, 6, 15};
    int b[] = {251, 9, 15, 251, 7, 40, 251, 15};
    int out[8], i, k;
    k = common_once(a, 6, b, 8, out);
    for (i = 0; i < k; i++)
        printf("%d ", out[i]);
    printf("\n%d values\n", k);
    return 0;
}
```

</details>

```text id="lc349-out" output-of="common_once.c"
251 15 40 
3 values
```

<SeeLink src="verify/see/common_once.c" output="lc349-out" label="Step through this in See" />

### Trace on our example {#lc349-trace}

The trace has 14 steps. The first 6 build the table from `a`, and the 8 after that walk `b`. Each line shows the start slot, which is the value modulo 211, and the slot where `find` stopped.

Steps 1 and 2 store 40 and 15 in their own start slots. Step 3 finds 40 already there. Step 4 is the interesting one: 251 has the remainder 40, so it starts at slot 40, finds a different key there and steps on to slot 41. Step 5 stores 6, and step 6 finds 15 again. The table now holds the four distinct values of `a` in slots 6, 15, 40 and 41.

The walk over `b` starts at step 7. The value 251 starts at slot 40, steps to slot 41, finds itself there and is listed. At step 8 the value 9 lands on an empty slot, so it is not in `a`. Step 9 lists 15. At step 10, 251 is found again but its mark is set, so it is skipped. Step 11 sees that 7 is missing, step 12 lists 40, and the last two steps skip 251 and 15, which were listed before. The answer is 251, 15, 40.

<details><summary>Trace of the run</summary>

```text id="lc349-trace" output-of="trace_common_once.c"
build the table from a (start slot is x mod 211)
step  i  a[i] start slot  action
   1  0    40    40   40  stored
   2  1    15    15   15  stored
   3  2    40    40   40  already there
   4  3   251    40   41  stored after a probe
   5  4     6     6    6  stored
   6  5    15    15   15  already there
walk b
step  j  b[j] start slot  found done  action        out
   7  0   251    40   41    yes   no  report         [251]
   8  1     9     9    9     no   no  not in a        [251]
   9  2    15    15   15    yes   no  report         [251 15]
  10  3   251    40   41    yes  yes  already reported [251 15]
  11  4     7     7    7     no   no  not in a        [251 15]
  12  5    40    40   40    yes   no  report         [251 15 40]
  13  6   251    40   41    yes  yes  already reported [251 15 40]
  14  7    15    15   15    yes  yes  already reported [251 15 40]
table slots in use: slot 6 holds 6; slot 15 holds 15; slot 40 holds 40; slot 41 holds 251;
```

</details>

### Cost and edge cases {#lc349-cost}

**Time.** The first phase makes $n$ calls to `find` and the second makes $m$. While the table is under half full, a call takes a few steps on average, so the total is $\Theta(n + m)$ expected time. This is far below the $n \cdot m$ of the brute force: for 1000 and 1000 values it is about 2000 table operations in place of 1000000 comparisons. **Space.** The table grows with the number of distinct values of `a`, so it is $\Theta(n)$.

The expected time rests on the keys spreading out. If every key starts in the same slot, which happens for 211, 422, 633 and every other multiple of 211, each call walks past all the keys stored before it and the cost becomes $O(n(n + m))$. A good hash function and a table that grows when it fills keep this away.

**Edge cases.** The sizes run from empty arrays to extreme values, and all of these were tested:

- One element in each array gives that element. An array filled with one repeated value gives one value in the answer.
- No common value gives an empty answer. An empty `a` or an empty `b` also gives an empty answer.
- Negative values work. The extreme values -2147483648 and 2147483647 get valid slots through the cast to `unsigned`.

> [!NOTE] Interview corner
> **Say aloud.** "The brute force scans `a` for every element of `b`, which is $n \cdot m$. I put one array into a hash set and walk the other, testing membership. That is $n + m$ expected time and $n$ extra space. To report each value once I mark it as reported."
>
> **Follow-ups.** If both arrays are sorted, two pointers need no extra space. If one array is tiny and the other huge, put the tiny one into the set. If the values are small integers, a boolean array does the same job without probing. If repeated values must count as many times as they occur in both arrays, store counts in the table and decrement on each match.
>
> **Classic mistakes.** Listing a value every time it is found in `b`. Deleting keys from an open-addressing table while looking things up. Stopping `find` at the first slot instead of at an empty slot. Calling a double loop linear. Forgetting to clear the table between calls.

<Quiz id="q1" />

## Letter by letter rewriting {#lc205}

Practise it on LeetCode: 205. Isomorphic Strings.

Given two texts `s` and `t`, can each letter of `s` be replaced by one fixed letter so that `s` turns into `t`? The rule has two parts: the same letter must always be replaced by the same letter, and two different letters must never be replaced by the same letter. A letter may stay as it is. Texts of different lengths cannot match. The function returns 1 for yes and 0 for no.

For `s` = paper and `t` = title the answer is yes: p becomes t, a becomes i, e becomes l and r becomes e. For `s` = badc and `t` = baba the answer is no. The letters b and a stay as they are, and then d would also have to become b, which b already owns.

### Brute force {#lc205-brute}

The definition gives a direct test. The two texts match when, for every pair of positions, the letters of `s` at those positions are equal exactly when the letters of `t` at those positions are equal. For a text of length $n$ there are $n(n-1)/2$ pairs. At $n = 1000$ that is 499500 pair checks, and for 100000 letters it is about 5 billion.

<details><summary>Brute force program</summary>

```c title="iso_brute.c"
#include <stdio.h>
#include <string.h>

/* Same answer from the definition: for every pair of places,
   s has equal letters there exactly when t has. */
int iso_brute(const char s[], const char t[])
{
    int n = (int)strlen(s), i, j;
    if ((int)strlen(t) != n)
        return 0;
    for (i = 0; i < n; i++)
        for (j = i + 1; j < n; j++)
            if ((s[i] == s[j]) != (t[i] == t[j]))
                return 0;
    return 1;
}

int main(void)
{
    printf("paper title: %d\n", iso_brute("paper", "title"));
    printf("badc baba: %d\n", iso_brute("badc", "baba"));
    return 0;
}
```

```text output-of="iso_brute.c"
paper title: 1
badc baba: 0
```

</details>

### The key observation {#lc205-idea}

Replacing letters is a one-to-one correspondence between letters of `s` and letters of `t`, so one table is not enough. With only a table from `s` to `t`, the texts ab and aa pass: a goes to a and b goes to a. Two different letters now share a target, which the rule forbids. The program therefore keeps two tables, one from `s` letters to `t` letters and one from `t` letters to `s` letters.

Walk through both texts together. If neither letter has a partner yet, pair them in both tables. Otherwise the two stored partners must be exactly the current pair. Any other combination breaks the one-to-one rule: one letter free and the other taken, or both taken by other letters.

Letters are bytes, so each table is an array indexed by the letter itself. This is a hash table whose hash is the identity: a table as big as the key range needs no probing, because no two keys share a slot.

### The solution in C {#lc205-code}

The arrays `st` and `ts` hold 256 entries each, one per byte value, and start at -1, which means "no partner yet". The expression `s[i] & 255` turns a `char`, which may be negative, into an index from 0 to 255. The loop runs while both texts continue. In the first branch both letters are free, so the pair is recorded in both arrays. In the second branch at least one letter has a partner, and the function returns 0 unless both partners match the current letters.

The last line, `return s[i] == t[i]`, is true only when both texts ended at the same position, because both characters are then the terminating zero. This handles texts of different lengths.

```c title="iso.c"
#include <stdio.h>

/* 1 if each letter of s can be replaced by one fixed
   letter, never one for two letters, to give t. */
int isomorphic(const char s[],
               const char t[])
{
    int st[256], ts[256], i;
    for (i = 0; i < 256; i++)
        st[i] = ts[i] = -1;
    for (i = 0; s[i] && t[i]; i++) {
        int x = s[i] & 255, y = t[i] & 255;
        if (st[x] == -1 && ts[y] == -1) {
            st[x] = y;
            ts[y] = x;
        } else if (st[x] != y || ts[y] != x)
            return 0;
    }
    return s[i] == t[i];   /* ended together */
}

int main(void)
{
    printf("paper title: %d\n", isomorphic("paper", "title"));
    printf("badc baba: %d\n", isomorphic("badc", "baba"));
    return 0;
}
```

```text id="lc205-out" output-of="iso.c"
paper title: 1
badc baba: 0
```

<SeeLink src="verify/see/iso.c" output="lc205-out" label="Step through this in See" />

### Trace on our example {#lc205-trace}

For paper and title, steps 0 and 1 pair p with t and a with i. At step 2 the letters are p and t again. Both tables already hold this pair, shown as t and p in the trace, so the step passes. Steps 3 and 4 add e with l and r with e. Both texts end together, so the answer is 1.

For badc and baba, steps 0 and 1 pair b with b and a with a. At step 2 the letters are d and b. The table from `s` has no partner for d, but the table from `t` says that b is already taken by b, which is not d. This is a clash, and the answer is 0.

<details><summary>Trace of the run</summary>

```text id="lc205-trace" output-of="trace_iso.c"
s = paper, t = title
i s[i] t[i]  st[s[i]] ts[t[i]]  action
0    p    t         -        -  new pair p <-> t
1    a    i         -        -  new pair a <-> i
2    p    t         t        p  same pair again, fine
3    e    l         -        -  new pair e <-> l
4    r    e         -        -  new pair r <-> e
end of both, answer 1
s = badc, t = baba
i s[i] t[i]  st[s[i]] ts[t[i]]  action
0    b    b         -        -  new pair b <-> b
1    a    a         -        -  new pair a <-> a
2    d    b         -        b  clash, answer 0
```

</details>

### Cost and edge cases {#lc205-cost}

**Time.** The loop runs at most $n$ times and each step reads two array cells, so the time is $\Theta(n)$, compared with $\Theta(n^2)$ for the pair test. **Space.** The two arrays have 256 entries each, which is 512 entries whatever the length of the texts, so the space is constant.

**Edge cases.**

- Two empty texts match, and so do two single letters.
- Texts of different lengths do not match, which the final comparison detects.
- The pair ab and aa is caught by the table from `t`, and the pair aa and ab is caught by the table from `s`.
- A repeating text such as abab with xyxy matches.
- Bytes above 127 are safe because of the mask with 255.

> [!NOTE] Interview corner
> **Say aloud.** "The replacement must be one to one, so one map is not enough. I keep a map from `s` to `t` and a map from `t` to `s`. At each position, if both letters are free I pair them, and otherwise both partners must agree. That is linear time and constant space because the alphabet is fixed."
>
> **Follow-ups.** One map plus a set of used target letters does the same work. For Unicode text, replace the arrays with a real hash map from code point to code point. Another route replaces every letter by the position where it first occurs and compares the two sequences of positions. Because the loop stops at the first clash, long texts that fail early are cheap.
>
> **Classic mistakes.** Checking only the direction from `s` to `t`. Comparing only the counts of distinct letters. Forgetting the length test. Indexing an array with a negative `char`. Initialising the maps to 0 when the byte 0 can be a letter.

<Quiz id="q2" />

## Words that follow a pattern {#lc290}

Practise it on LeetCode: 290. Word Pattern.

A pattern is a string of lowercase letters such as xyyx, and we are given a list of $n$ words. The list follows the pattern when the pattern has exactly $n$ letters, the same letter always stands for the same word, and the same word always stands for the same letter. This is the previous problem with whole words on one side. Our function takes the words as an array of strings. If the words arrive as one sentence, split it at the spaces first.

With the pattern xyyx, the words red, blue, blue, red follow it: x is red and y is blue. The words red, blue, blue, green do not, because x was red and would now be green. With the pattern ab, the words go, go do not follow it either: two different letters would stand for the same word.

### Brute force {#lc290-brute}

Use the definition once more. The list follows the pattern when, for every pair of positions, the pattern letters are equal exactly when the words are equal. Each word comparison is a `strcmp` of up to $L$ characters, so the cost is $n(n-1)/2$ comparisons of $L$ characters each, which is $\Theta(n^2 L)$.

<details><summary>Brute force program</summary>

```c title="word_pattern_brute.c"
#include <stdio.h>
#include <string.h>

/* Same answer from the definition: for every pair of
   places, the pattern has equal letters there exactly
   when the words are equal. */
int word_pattern_brute(const char pat[],
                       const char *w[], int n)
{
    int i, j, same;
    if ((int)strlen(pat) != n)
        return 0;
    for (i = 0; i < n; i++)
        for (j = i + 1; j < n; j++) {
            same = strcmp(w[i], w[j]) == 0;
            if ((pat[i] == pat[j]) != same)
                return 0;
        }
    return 1;
}

int main(void)
{
    const char *a[] = {"red", "blue", "blue", "red"};
    const char *b[] = {"red", "blue", "blue", "green"};
    const char *c[] = {"go", "go"};
    printf("xyyx red blue blue red: %d\n", word_pattern_brute("xyyx", a, 4));
    printf("xyyx red blue blue green: %d\n", word_pattern_brute("xyyx", b, 4));
    printf("ab go go: %d\n", word_pattern_brute("ab", c, 2));
    return 0;
}
```

```text output-of="word_pattern_brute.c"
xyyx red blue blue red: 1
xyyx red blue blue green: 0
ab go go: 0
```

</details>

### The key observation {#lc290-idea}

The rule is the same one-to-one rule as before, so both directions are needed. The letter side is an array of 26 flags saying which letters are taken. The word side needs a hash map with strings as keys, because words cannot index an array.

For each word, look it up in the table. If the word is new, its letter must be unused, and then the program records the pair. If the word is known, the letter stored with it must equal the current letter. The table stores, for every distinct word seen so far, the letter it was first paired with. Together with the flags for used letters, this gives the two maps of the previous problem.

The cases are complete. A new word with a free letter is a new pair. A new word with a taken letter means that another word owns the letter, which is a clash. A known word with a different letter is a clash. A known word with its own letter is consistent.

### The solution in C {#lc290-code}

A string needs a hash function that looks at every character. The function `slot` starts from 5381 and, for each character, multiplies by 33 and adds the character, so equal words always give equal numbers. The result modulo `M` = 128 is the start slot. One hash costs time proportional to the length of the word.

The table keeps `own[h]`, the index of the first word with the text in that slot, or -1 for an empty slot, and `let[h]`, the letter that word was paired with. The function `find` follows the same linear probing as before, but compares the words with `strcmp`, because two different words may share a start slot. The function `word_pattern` first checks that the pattern length equals the number of words. In the loop, `own[h] == -1` means a new word. It then checks `used[c]`, records the pair, and moves on. For a known word, only the stored letter is compared. The table needs fewer than 128 distinct words.

```c id="lc290-core"
/* pat[i] is the letter for word i. 1 if one letter
   always means one word and one word one letter. */
int word_pattern(const char pat[],
                 const char *w[], int n)
{
    int used[26] = {0}, h, i;
    if ((int)strlen(pat) != n)
        return 0;
    for (h = 0; h < M; h++)
        own[h] = -1;
    for (i = 0; i < n; i++) {
        int c = pat[i] - 'a';
        h = find(w, w[i]);
        if (own[h] == -1) {    /* a new word */
            if (used[c])
                return 0;
            used[c] = 1;
            own[h] = i;
            let[h] = c;
        } else if (let[h] != c)
            return 0;
    }
    return 1;
}
```

<details><summary>Full program</summary>

```c title="word_pattern.c"
#include <stdio.h>
#include <string.h>

#define M 128  /* table size, n < M */
/* first word with this text, and its letter */
static int own[M], let[M];

/* a string hash: h = h * 33 + c for each letter */
static int slot(const char *x)
{
    unsigned h = 5381;
    while (*x)
        h = h * 33 + (unsigned char)*x++;
    return (int)(h % M);
}

/* the slot of word x, or the empty slot for it */
static int find(const char *w[],
                const char *x)
{
    int h = slot(x);
    while (own[h] != -1 &&
           strcmp(w[own[h]], x) != 0)
        h = (h + 1) % M;
    return h;
}

/* pat[i] is the letter for word i. 1 if one letter
   always means one word and one word one letter. */
int word_pattern(const char pat[],
                 const char *w[], int n)
{
    int used[26] = {0}, h, i;
    if ((int)strlen(pat) != n)
        return 0;
    for (h = 0; h < M; h++)
        own[h] = -1;
    for (i = 0; i < n; i++) {
        int c = pat[i] - 'a';
        h = find(w, w[i]);
        if (own[h] == -1) {    /* a new word */
            if (used[c])
                return 0;
            used[c] = 1;
            own[h] = i;
            let[h] = c;
        } else if (let[h] != c)
            return 0;
    }
    return 1;
}

int main(void)
{
    const char *a[] = {"red", "blue", "blue", "red"};
    const char *b[] = {"red", "blue", "blue", "green"};
    const char *c[] = {"go", "go"};
    printf("xyyx red blue blue red: %d\n", word_pattern("xyyx", a, 4));
    printf("xyyx red blue blue green: %d\n", word_pattern("xyyx", b, 4));
    printf("ab go go: %d\n", word_pattern("ab", c, 2));
    return 0;
}
```

</details>

```text id="lc290-out" output-of="word_pattern.c"
xyyx red blue blue red: 1
xyyx red blue blue green: 0
ab go go: 0
```

<SeeLink src="verify/see/word_pattern.c" output="lc290-out" label="Step through this in See" />

### Trace on our example {#lc290-trace}

The trace runs the three examples. In the first, the pattern xyyx meets red, which is new with a free letter x, so x and red are paired. Then blue is new with a free letter y, so they are paired. The second blue is known with the letter y, which matches. The second red is known with the letter x, which matches. All 4 places agree and the answer is 1. The start slots are 64 for red and 13 for blue, so these words do not collide.

In the second example the first three places are the same, and the fourth word is green with start slot 86. It is new, but the letter x is already used by red, so the answer is 0.

In the third example, the pattern ab meets go twice. The first go starts at slot 123 and is paired with a. The second go is a known word with the letter a, but the pattern now says b, so the answer is 0. Here the table from word to letter catches the clash; the flags catch the opposite case.

<details><summary>Trace of the run</summary>

```text id="lc290-trace" output-of="trace_word_pattern.c"
pattern xyyx
i letter word  start slot  action
0     x    red    64   64  new word, letter x is free: remember x <-> red
1     y   blue    13   13  new word, letter y is free: remember y <-> blue
2     y   blue    13   13  word seen before with the same letter, fine
3     x    red    64   64  word seen before with the same letter, fine
all 4 places agree, answer 1
pattern xyyx
i letter word  start slot  action
0     x    red    64   64  new word, letter x is free: remember x <-> red
1     y   blue    13   13  new word, letter y is free: remember y <-> blue
2     y   blue    13   13  word seen before with the same letter, fine
3     x  green    86   86  new word, but letter x is already used, answer 0
pattern ab
i letter word  start slot  action
0     a     go   123  123  new word, letter a is free: remember a <-> go
1     b     go   123  123  word seen with letter a, now letter b, answer 0
```

</details>

### Cost and edge cases {#lc290-cost}

**Time.** Each of the $n$ words is hashed in time proportional to its length and found in a few probes on average, and every probe compares strings. The expected time is therefore proportional to the total number of characters in the words, which is linear in the size of the input. The brute force is $\Theta(n^2 L)$. **Space.** The table holds up to $n$ words, so the space is $\Theta(n)$.

**Edge cases.**

- A pattern with a different number of letters than words gives 0, for example ab with the three words a, b, a.
- Equal words with one letter give 1, but the same two words with two letters give 0.
- One word per letter gives 1.
- An empty pattern with an empty list gives 1.
- An empty word is a legal key. The pattern xy with two empty words gives 0, because two letters would stand for one word.

> [!NOTE] Interview corner
> **Say aloud.** "This is the isomorphic strings problem with words instead of letters. I need both directions, letter to word and word to letter. The word side is a hash map keyed by the string and the letter side is an array of 26 flags. It is a single pass."
>
> **Follow-ups.** For a sentence, split it into words first, which takes time proportional to its length. To hash a string, use a polynomial such as the one in `slot`. If all words land in one slot the cost grows to $n^2 L$, so a good hash and a growing table matter. For capital letters or other symbols, enlarge the flag array to 256.
>
> **Classic mistakes.** Mapping only from letters to words. Comparing the number of distinct letters with the number of distinct words: the pattern abab with red, blue, blue, red has 2 of each but fails. Skipping the length test. Comparing words with `==` on pointers instead of `strcmp`. Hashing only the first letter.

<Quiz id="q3" />

## What the three problems share {#shared}

Each problem asked for an exact match between two collections and each reduced to a table. A set answered "does this value occur in the other array?", an identity-hashed array of bytes gave two inverse maps for letters, and a string-keyed table did the same for words. In all three, one pass over the input replaced the double loop of the brute force, so the cost fell from $n^2$ or $n \cdot m$ to linear.

Here is a last exercise. Replace every letter of a text by the position where that letter first appears, so paper becomes the sequence 0, 1, 0, 3, 4. Two texts match in the sense of the second problem exactly when their sequences are equal. Write this with a table from letters to first positions and test it against `isomorphic`. Then change the first problem so that a value is listed as many times as it occurs in both arrays, taking the smaller of the two counts.

<Quiz id="q4" />
