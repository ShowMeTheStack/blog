---
title: "Hash Maps, Round 2, 5: Grouping Words by Letter Signature and Voting for More Than a Third"
slug: "hash-maps-problems-5"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two hash map problems from the second round: grouping words that are anagrams by using their sorted letters as a key, and finding the values that occur more than a third of the time with two voting candidates."
tags: [data-structures, algorithms, interview-problems, hash-maps, c]
series: "Data Structures and Algorithms"
series_order: 239
teaches: [lc49-group-anagrams, lc229-majority-element-ii]
mentions: [open-addressing, linear-probing, primary-clustering, quadratic-probing]
prerequisites: [open-addressing, hash-maps-problems-4]
merged_from: []
---

A [hash map](/hashing) keeps a value next to each key and finds it in one expected probe, while [open addressing](/open-addressing#linear-probing) or chaining resolves the collisions. The first round of problems used it to remember what had been seen and to count. The [vote for a value above half](/hash-maps-problems-4#lc169) showed a second idea: sometimes a few counters do the work of a whole table. This round starts with two problems that push both ideas further. The first chooses a key so that things which belong together land in the same slot. The second counts less than a table would.

## How to recognise this pattern {#recognise}

Three signals point to a hash map or to a close relative of it.

- The statement asks to group items that are equal in some sense, such as words with the same letters. The task is then to find a canonical form, one description that is identical for every member of a group and different across groups, and to use it as the key.
- The statement asks for values that occur more than $n/k$ times. At most $k - 1$ values can qualify, so either a count map or $k - 1$ voting candidates will do.
- The data is unsorted and the answer depends on how often something occurs or on whether it occurred earlier.

The pattern does not fit when the answer must be the most frequent value even if its count is small, because the voting argument needs a threshold, and a full count map or a heap is used instead. It also does not fit when the data is already sorted, since equal values then sit next to each other and one scan finds them.

The two problems below are grouping words by their letters and finding the values above a third.

## Words with the same letters {#lc49}

Practise it on LeetCode: 49. Group Anagrams.

We are given $n$ words made of lower case letters, each at most 11 letters long. Two words belong together when one is a rearrangement of the other, that is, when they use the same letters the same number of times. Such words are anagrams. An empty word is an anagram only of another empty word. The task is to give every word a group number so that anagrams share a number, with the groups numbered 0, 1, 2, and so on in the order in which they first appear, and to return the number of groups.

Our words are stone, notes, bat, onset, tab and cat. The words stone, notes and onset all use the letters e, n, o, s, t once each, so they form one group. The words bat and tab form a second group, and cat is alone in a third. The group numbers by word are 0, 0, 1, 0, 1, 2, and the answer is 3 groups.

Before reading on, ask what is the same for stone, notes and onset and different from bat. If a single thing can be written down for each word, a computer can find the groups without comparing every pair.

### Brute force {#lc49-brute}

The direct approach compares each word with every earlier word. For a pair, it counts the letters of both words in 26 counters and checks that all counters agree. The first earlier word that matches gives the group number, and a word that matches nobody starts a new group.

A comparison costs about the length of the words plus 26 steps for the counters. The number of pairs is $n(n-1)/2$, which is 499,500 for 1000 words, so the whole run takes about half a million comparisons for that small input and grows with the square of $n$. The brute force program is below.

<details><summary>Brute force program</summary>

```c title="group_brute.c"
#include <stdio.h>

/* 1 if x and y use the same letters the same number of times */
static int is_anagram(const char *x, const char *y)
{
    int c[26] = {0}, k;
    for (; *x; x++)
        c[*x - 'a']++;
    for (; *y; y++)
        c[*y - 'a']--;
    for (k = 0; k < 26; k++)
        if (c[k] != 0)
            return 0;
    return 1;
}

/* Compare every word with every earlier word. */
int group_brute(const char *w[], int n, int gid[])
{
    int i, j, groups = 0;
    for (i = 0; i < n; i++) {
        gid[i] = -1;
        for (j = 0; j < i && gid[i] < 0; j++)
            if (is_anagram(w[i], w[j]))
                gid[i] = gid[j];
        if (gid[i] < 0)
            gid[i] = groups++;
    }
    return groups;
}

int main(void)
{
    const char *w[] = {"stone", "notes", "bat", "onset", "tab", "cat"};
    int gid[6], g, i, groups = group_brute(w, 6, gid);
    printf("%d groups\n", groups);
    for (g = 0; g < groups; g++) {
        for (i = 0; i < 6; i++)
            if (gid[i] == g)
                printf("%s ", w[i]);
        printf("\n");
    }
    return 0;
}
```

```text output-of="group_brute.c"
3 groups
stone notes onset 
bat tab 
cat 
```

</details>

### The key observation {#lc49-idea}

Anagrams have exactly one thing in common: their letters written in alphabetical order. The words stone, notes and onset all become enost, while bat and tab become abt and cat becomes act. This sorted form is called the signature of a word. Two words are anagrams exactly when their signatures are equal, so the signature can be the key of a hash map that stores a group number for each signature.

A key must be canonical for this to work: the same for every member of a group and different for different groups. The signature has both properties. Other choices fail. The first letter is not canonical, because stone and notes start with different letters. The sum of the letter codes is the same for the words ad and bc, which are not anagrams, so it is not distinct across groups.

The signature does not need a sorting call. One pass over the word fills 26 counters, one for each letter, and a second pass over the counters writes each letter as many times as its counter says, from a to z. This is a counting sort on the letters of one word. It takes time proportional to the word length plus 26 and avoids the extra logarithmic factor of a comparison sort.

The group number is assigned when a signature is seen for the first time. Groups are therefore numbered in order of first appearance, which is the same numbering the brute force produces.

<Quiz id="q1" />

### The solution in C {#lc49-code}

The program has three helpers and the function. The function `signature` builds the sorted letters as described. The function `slot` hashes a string with $h = 33h + c$ for each letter, starting from 5381, and reduces the result modulo the table size 128. The function `find` starts at that slot and moves one step at a time, wrapping around, until it reaches an empty slot or a slot that holds the same signature, which is the linear probing of the [open addressing](/open-addressing#linear-probing) chapter. The table keeps the signature, a flag for a used slot and the group number for each slot. The complete program, including these helpers, is in the box after the function.

The function `group_words` clears the table, then handles each word in turn. It computes the signature and finds the slot. An unused slot means a new signature, so the function stores it and gives it the next group number. In both cases the word receives the group number kept in the slot.

```c id="lc49-core"
/* Words are lower case letters. Anagrams get the same
   number in gid[]; groups are numbered 0, 1, 2 ... by
   first appearance. Returns the number of groups. */
int group_words(const char *w[], int n,
                   int gid[])
{
    char s[L];
    int i, h, groups = 0;
    for (h = 0; h < M; h++)
        used[h] = 0;
    for (i = 0; i < n; i++) {
        signature(w[i], s);
        h = find(s);
        if (!used[h]) {
            used[h] = 1;
            strcpy(sig[h], s);
            grp[h] = groups++;
        }
        gid[i] = grp[h];
    }
    return groups;
}
```

<details><summary>Full program</summary>

```c title="group.c"
#include <stdio.h>
#include <string.h>

#define M 128  /* table size, n < M */
#define L 12  /* at most 11 letters */
static char sig[M][L];  /* signature in a slot */
static int used[M], grp[M];  /* taken, group number */

/* a string hash: h = h * 33 + c for each letter */
static int slot(const char *x)
{
    unsigned h = 5381;
    while (*x)
        h = h * 33 + (unsigned char)*x++;
    return (int)(h % M);
}

/* the slot of signature x, or the empty slot */
static int find(const char *x)
{
    int h = slot(x);
    while (used[h] &&
           strcmp(sig[h], x) != 0)
        h = (h + 1) % M;
    return h;
}

/* the letters of w in alphabetical order */
static void signature(const char *w,
                      char s[])
{
    int cnt[26] = {0}, c, k = 0;
    for (; *w; w++)
        cnt[*w - 'a']++;
    for (c = 0; c < 26; c++)
        while (cnt[c]-- > 0)
            s[k++] = (char)('a' + c);
    s[k] = '\0';
}

/* Words are lower case letters. Anagrams get the same
   number in gid[]; groups are numbered 0, 1, 2 ... by
   first appearance. Returns the number of groups. */
int group_words(const char *w[], int n,
                   int gid[])
{
    char s[L];
    int i, h, groups = 0;
    for (h = 0; h < M; h++)
        used[h] = 0;
    for (i = 0; i < n; i++) {
        signature(w[i], s);
        h = find(s);
        if (!used[h]) {
            used[h] = 1;
            strcpy(sig[h], s);
            grp[h] = groups++;
        }
        gid[i] = grp[h];
    }
    return groups;
}

int main(void)
{
    const char *w[] = {"stone", "notes", "bat", "onset", "tab", "cat"};
    int gid[6], g, i, groups = group_words(w, 6, gid);
    printf("%d groups\n", groups);
    for (g = 0; g < groups; g++) {
        for (i = 0; i < 6; i++)
            if (gid[i] == g)
                printf("%s ", w[i]);
        printf("\n");
    }
    return 0;
}
```

</details>

```text id="lc49-out" output-of="group.c"
3 groups
stone notes onset 
bat tab 
cat 
```

<SeeLink src="verify/see/group.c" output="lc49-out" label="Step through this in See" />

### Trace on our example {#lc49-trace}

The trace shows the start slot, the slot where `find` stopped and the action for each word. Our hash puts the signature enost at slot 46, abt at slot 28 and act at slot 61, and these slots are all different, so no probing is needed in this example.

Word 0, stone, has signature enost. Slot 46 is empty, so the signature is stored there and receives group 0. Word 1, notes, has the same signature, `find` stops at slot 46 because the stored signature matches, and the word gets group 0 without a new entry. Word 2, bat, gives abt, which lands in the empty slot 28 and opens group 1. Word 3, onset, again gives enost and joins group 0. Word 4, tab, gives abt and joins group 1. Word 5, cat, gives act, which lands in the empty slot 61 and opens group 2. The run ends with 3 groups, as the brute force found.

<details><summary>Trace of the run</summary>

```text id="lc49-trace" output-of="trace_group.c"
i  word   signature  start slot  action                 gid
0  stone  enost        46   46    new signature, group 0    0
1  notes  enost        46   46    known signature          0
2  bat    abt          28   28    new signature, group 1    1
3  onset  enost        46   46    known signature          0
4  tab    abt          28   28    known signature          1
5  cat    act          61   61    new signature, group 2    2
3 groups
```

</details>

<Quiz id="q2" />

### Cost and edge cases {#lc49-cost}

Let $L$ be the longest word length, at most 11 here. For each word the signature costs about $L + 26$ steps, hashing costs about $L$ steps, and `find` makes an expected constant number of probes, each of which compares two strings in at most $L$ steps. One word therefore costs about $L + 26$ steps in expectation, and the whole run is $\Theta(n(L + 26))$. The table holds one signature per group, so the space is $\Theta(nL)$ in the worst case. The brute force takes $\Theta(n^2(L + 26))$. With a comparison sort inside the signature, each word would cost $O(L \log L)$ instead of $O(L + 26)$, which is fine for short words and for alphabets too large for counters.

Edge cases that the program handles:

- A single word forms one group.
- Two empty words are anagrams of each other. The empty signature is a key like any other, so they form one group.
- The same word repeated, or a word and its rearrangement, such as ab, ba, ab, gives one group.
- Words with the same letters but different counts are separate: aab and aba are together, and abb is not, because it holds two b's and one a.
- No words at all gives 0 groups.

The table has 128 slots, so the program assumes fewer than 128 words. A real solution would size the table from $n$ or let it grow, as in the [hashing](/hashing#rehashing) chapter.

> [!NOTE] Interview corner
> **Say aloud.** "Anagrams share their letters in sorted order, so I use the sorted word as the key of a hash map. I build the key with a count array, which costs about the word length, and the map gives each word its group in expected constant time. Comparing all pairs would be quadratic."
>
> **Usual follow-ups.** Why not compare pairs? (Quadratic.) Sort or count? (Counting for lower case letters, sorting for general characters.) Can the key be the 26 counts instead? (Yes, written as a string or tuple; it is shorter than the word when words are long.) What about upper case letters, digits or Unicode? (Use 256 counters or sort by code point.) How do I print the groups? (A second pass over the group numbers, as `main` does, or a list per group.) What if the memory is tight? (Store a hash of each signature and verify on a collision.) A product of primes, one prime per letter, is also a canonical key, but it overflows for long words.
>
> **Classic mistakes.** Using the first letter, the length or the sum of the letters as the key. Comparing strings with `==` instead of `strcmp`. Forgetting the terminating zero byte of the signature, or a signature buffer shorter than the word. Not clearing the table between calls. Forgetting the empty word.

## Values that fill more than a third {#lc229}

Practise it on LeetCode: 229. Majority Element II.

We are given an array of $n$ integers and must report every value that occurs more than $n/3$ times, using integer division, in increasing order. There may be none, one or two such values.

Our array is {3, 1, 3, 2, 3, 1, 1, 4, 3, 1}. Here $n$ is 10, so $n/3$ is 3 and a value needs at least 4 copies. The value 3 occurs 4 times and 1 occurs 4 times, while 2 and 4 occur once each. The answer is the two values 1 and 3.

Can three values qualify? If each occurred more than $n/3$ times, together they would fill more than $n$ places, which is impossible. In general, at most $k - 1$ values occur more than $n/k$ times, so here at most 2.

### Brute force {#lc229-brute}

For every distinct value, scan the whole array and count its copies. This is up to $n$ scans of $n$ elements each: on the order of 1,000,000 steps for $n$ = 1000 and ten billion for $n$ = 100,000. The program skips values it has already counted and swaps the two answers into increasing order if necessary.

A hash map improves this. One pass counts every value, a second look at the counts picks those above $n/3$, and the expected time is $\Theta(n)$. It needs space for every distinct value, and it is a good first answer in an interview. The natural follow-up question is whether constant space is possible, and the next section shows that it is.

<details><summary>Brute force program</summary>

```c title="third_brute.c"
#include <stdio.h>

/* Count every distinct value by scanning the whole array. */
int third_brute(const int a[], int n, int out[])
{
    int i, j, k = 0;
    for (i = 0; i < n; i++) {
        int count = 0, first = 1;
        for (j = 0; j < i; j++)
            if (a[j] == a[i])
                first = 0;
        if (!first)
            continue;
        for (j = 0; j < n; j++)
            if (a[j] == a[i])
                count++;
        if (count > n / 3)
            out[k++] = a[i];
    }
    if (k == 2 && out[0] > out[1]) {
        int t = out[0];
        out[0] = out[1];
        out[1] = t;
    }
    return k;
}

int main(void)
{
    int a[] = {3, 1, 3, 2, 3, 1, 1, 4, 3, 1};
    int out[2], i, k;
    k = third_brute(a, 10, out);
    for (i = 0; i < k; i++)
        printf("%d ", out[i]);
    printf("\n%d values\n", k);
    return 0;
}
```

```text output-of="third_brute.c"
1 3 
2 values
```

</details>

### The key observation {#lc229-idea}

The [vote for a majority](/hash-maps-problems-4#lc169) cancelled pairs of different values. Here we cancel triples of three different values. Take any three distinct values out of the array together. A value that occurs more than $n/3$ times can never be removed completely this way, because each removed triple contains at most one copy of it. So after all the removals, every value above a third must still be present, and since at most 2 values can qualify, it is enough to keep 2 candidates with 2 counters.

The rules for each element are these. If it equals the first candidate, add 1 to that counter. Otherwise, if it equals the second candidate, add 1 to that counter. Otherwise, if the first counter is 0, the element becomes the first candidate with count 1. Otherwise, if the second counter is 0, it becomes the second candidate. Otherwise it differs from both busy candidates, so it forms a triple with them and both counters drop by 1.

The invariant behind this is as follows. After reading some elements, they split into removed triples of three different values, plus $n_1$ copies of the first candidate and $n_2$ copies of the second. Suppose a value $v$ occurs more than $n/3$ times and is neither final candidate. Each removed triple holds at most one copy of $v$, and there are at most $n/3$ triples, so $v$ occurs at most $n/3$ times, a contradiction. Hence every value above a third is among the 2 candidates.

The converse is false. A candidate is only a possible answer, so a second pass counts both candidates and keeps those whose count exceeds $n/3$. For the array {1, 2, 3}, the leftover candidates are 1 and 2 with one copy each, and with $n/3 = 1$ neither passes the test.

<Quiz id="q3" />

### The solution in C {#lc229-code}

The solution makes two passes over the array, and the code is shown in two parts. The first part is the voting pass, which applies the five rules above. The tests `n1 > 0 &&` and `n2 > 0 &&` matter: a counter of 0 means its candidate is empty, and an empty candidate must not absorb a matching value.

```c id="lc229-core"
int above_third(const int a[], int n,
                int out[])
{
    int c1 = 0, c2 = 0, n1 = 0, n2 = 0;
    int t1 = 0, t2 = 0, i, k = 0;
    for (i = 0; i < n; i++) {
        if (n1 > 0 && a[i] == c1)
            n1++;
        else if (n2 > 0 && a[i] == c2)
            n2++;
        else if (n1 == 0) {
            c1 = a[i];
            n1 = 1;
        } else if (n2 == 0) {
            c2 = a[i];
            n2 = 1;
        } else {
            n1--;
            n2--;
        }
    }
```

The second block of the function is the confirming pass and the answer. The guard `c2 != c1` handles a stale candidate. When both counters have dropped to 0, the old values stay in `c1` and `c2`. The same value can then come back as a new first candidate while it is still stored as the second. For the array {1, 2, 3, 2} this happens: both candidates end as 2, each count comes out as 2, and without the guard the value 2 would be reported twice. The last lines put the two answers in increasing order.

```c id="lc229-core2"
    for (i = 0; i < n; i++) {
        if (a[i] == c1)
            t1++;
        if (a[i] == c2)
            t2++;
    }
    if (t1 > n / 3)
        out[k++] = c1;
    if (c2 != c1 && t2 > n / 3)
        out[k++] = c2;
    if (k == 2 && out[0] > out[1]) {
        int t = out[0];
        out[0] = out[1];
        out[1] = t;
    }
    return k;
}
```

<details><summary>Full program</summary>

```c title="third.c"
#include <stdio.h>

/* Stores in out, in increasing order, the values that
   occur more than n / 3 times (at most 2). Returns
   how many. Two candidates, 2 passes, no table. */
int above_third(const int a[], int n,
                int out[])
{
    int c1 = 0, c2 = 0, n1 = 0, n2 = 0;
    int t1 = 0, t2 = 0, i, k = 0;
    for (i = 0; i < n; i++) {
        if (n1 > 0 && a[i] == c1)
            n1++;
        else if (n2 > 0 && a[i] == c2)
            n2++;
        else if (n1 == 0) {
            c1 = a[i];
            n1 = 1;
        } else if (n2 == 0) {
            c2 = a[i];
            n2 = 1;
        } else {
            n1--;
            n2--;
        }
    }
    for (i = 0; i < n; i++) {
        if (a[i] == c1)
            t1++;
        if (a[i] == c2)
            t2++;
    }
    if (t1 > n / 3)
        out[k++] = c1;
    if (c2 != c1 && t2 > n / 3)
        out[k++] = c2;
    if (k == 2 && out[0] > out[1]) {
        int t = out[0];
        out[0] = out[1];
        out[1] = t;
    }
    return k;
}

int main(void)
{
    int a[] = {3, 1, 3, 2, 3, 1, 1, 4, 3, 1};
    int out[2], i, k;
    k = above_third(a, 10, out);
    for (i = 0; i < k; i++)
        printf("%d ", out[i]);
    printf("\n%d values\n", k);
    return 0;
}
```

</details>

```text id="lc229-out" output-of="third.c"
1 3 
2 values
```

<SeeLink src="verify/see/third.c" output="lc229-out" label="Step through this in See" />

### Trace on our example {#lc229-trace}

The trace lists each step with the element, the rule used, and the candidates and counters after it. Candidates are `c1` and `c2`, counters `n1` and `n2`.

Step 1 reads 3. The first counter is 0, so 3 becomes the first candidate with count 1. Step 2 reads 1, which matches no candidate and finds the second counter at 0, so 1 becomes the second candidate. Step 3 reads 3 again and raises the first counter to 2. Step 4 reads 2, which differs from both busy candidates, so both counters drop by 1: they become 1 and 0. This is a triple of 3, 1 and 2 leaving the array. Step 5 reads 3 and raises the first counter to 2. Step 6 reads 1; the second counter is 0, so 1 becomes the second candidate once more with count 1. Step 7 reads 1 and raises that counter to 2. Step 8 reads 4, another third value, and both counters drop to 1. Step 9 reads 3 and step 10 reads 1, which raise the counters to 2 each.

The first pass ends with candidates 3 and 1. The counters say 2 and 2, which are smaller than the true counts because cancelled elements were subtracted. The second pass counts again and finds 4 copies of each candidate. Since 4 is more than 3, both are reported, in the order 1, 3.

<details><summary>Trace of the run</summary>

```text id="lc229-trace" output-of="trace_third.c"
pass 1, n = 10
step  i a[i]  action                       c1 n1  c2 n2
   1  0    3  n1 was 0: new c1              3  1   0  0
   2  1    1  n2 was 0: new c2              3  1   1  1
   3  2    3  same as c1: n1+1              3  2   1  1
   4  3    2  third value: n1-1 and n2-1    3  1   1  0
   5  4    3  same as c1: n1+1              3  2   1  0
   6  5    1  n2 was 0: new c2              3  2   1  1
   7  6    1  same as c2: n2+1              3  2   1  2
   8  7    4  third value: n1-1 and n2-1    3  1   1  1
   9  8    3  same as c1: n1+1              3  2   1  1
  10  9    1  same as c2: n2+1              3  2   1  2
pass 2: c1 = 3 occurs 4 times (4 > 3 is yes), c2 = 1 occurs 4 times (4 > 3 is yes)
```

</details>

<Quiz id="q4" />

### Cost and edge cases {#lc229-cost}

The first pass and the second pass each take $n$ steps with constant work per step, so the time is $\Theta(n)$. The space is two candidates and four counters, which is $\Theta(1)$. The hash map version is expected $\Theta(n)$ time and $\Theta(d)$ space for $d$ distinct values, and the brute force is $\Theta(n^2)$. For a threshold of $n/k$, the same method keeps $k - 1$ candidates, so each step searches $k - 1$ slots and the time becomes $\Theta(nk)$ with $\Theta(k)$ space.

Edge cases from the tests:

- An empty array gives no values. A single element gives that element.
- Two different values, such as {1, 2}: $n/3$ is 0, so both occur more than 0 times and both qualify.
- All elements equal, such as {4, 4, 4}, gives that value once.
- Three different values, such as {1, 2, 3}, give nothing, because each occurs once and 1 is not more than 1. Three pairs, such as {1, 1, 2, 2, 3, 3}, also give nothing, because 2 is not more than 2.
- Negative values need no special care, since the counters hold counts and the values are only compared.
- The array {1, 2, 3, 2} is the stale-candidate case above and gives the single value 2.

The comparison `count > n / 3` with integer division agrees with `count > n / 3.0`, because counts are whole numbers.

> [!NOTE] Interview corner
> **Say aloud.** "Brute force counts every value in quadratic time. A hash map counts in one pass with linear time and space. Because the threshold is a third, at most two values can qualify, so I extend Boyer-Moore voting to two candidates, cancelling three different values at a time, and confirm the candidates with a second pass. That is linear time and constant space."
>
> **Usual follow-ups.** More than $n/k$ instead? ($k - 1$ candidates, the Misra-Gries summary, $O(k)$ space.) Why two candidates and not one? (Two different values can both be above a third.) Is the second pass needed? (Yes, unless the problem promises that such values exist.) What if the data is a stream? (The first pass gives candidates; confirm them with a second look at the data, or report them as possible.) In which order are the answers returned? (Any order is usually accepted; here they are sorted.)
>
> **Classic mistakes.** Keeping only one candidate. Skipping the second pass. Letting a candidate with counter 0 absorb a matching value. Reporting the same value twice when both candidates are equal. Using `>= n / 3` instead of `> n / 3`. Decrementing the counters when the element differs from only one candidate. Forgetting the empty array.

<Quiz id="q5" />

## Choosing the key and counting less {#closing}

Both problems saved work by thinking about what the table needs to remember. In the anagram problem the work went into the key: once every word is reduced to its sorted letters, equality of words becomes equality of keys, and the hash map does the rest in expected linear time. In the voting problem the table disappeared. Because a value above a third survives the cancelling of triples, two candidates and a confirming pass replace a count for every distinct value.

To practise, write both functions again from memory. Test the grouping against the brute force on random small words over the letters a, b and c, and test the vote against the brute force on random arrays with values from 1 to 4. Then change the vote to report values above a quarter by keeping three candidates.
