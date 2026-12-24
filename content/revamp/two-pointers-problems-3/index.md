---
title: "Two Pointers 3: Intersection with Counts, Swapping Vowels from Both Ends and More"
slug: "two-pointers-problems-3"
date: "2026-12-24"
updated: "2026-12-24"
description: "Three string and array problems solved with two pointers: common values of two arrays with repeats, reversing only the vowels of a string, and weaving two strings together."
tags: [data-structures, algorithms, interview-problems, two-pointers, c]
series: "Data Structures and Algorithms"
series_order: 31
teaches: [lc350-intersection-of-two-arrays-ii, lc345-reverse-vowels-of-a-string, lc1768-merge-strings-alternately]
mentions: [two-pointers, two-sum-sorted]
prerequisites: [array-problem-patterns, two-pointers-problems-2]
merged_from: []
---

Two pointers is the habit of keeping two indices into the data and moving them by a rule, so that every move settles something for good. The [array patterns chapter](/array-problem-patterns#two-sum-sorted) showed two pointers walking inward from both ends of a sorted array, and [read and write pointers](/array-problem-patterns#read-write) moving in one direction. The [previous chapter of problems](/two-pointers-problems-2) used both shapes to remove duplicates and to square a sorted array.

This chapter has three problems that give the inward walk new forms. In the first, one pointer walks on each of two separate arrays. In the second, both pointers walk on one string, and each skips the characters that do not matter. In the third, two read pointers feed one write pointer.

## Common values, with repeats {#lc350}

Practise it on LeetCode: 350. Intersection of Two Arrays II.

You get two arrays of integers, in any order. Find the values that occur in both. A value that occurs $x$ times in the first array and $y$ times in the second must appear $\min(x, y)$ times in the answer. The answer may come in any order; we print it in increasing order.

Our example is a = {4, 2, 2, 7, 2, 4} and b = {2, 4, 4, 9, 2}. The first array holds the value 2 three times and the value 4 twice. The second holds 2 twice and 4 twice. So 2 goes into the answer twice, 4 goes in twice, and the answer is 2 2 4 4, which has 4 values. The 7 occurs only in a and the 9 only in b, so neither is in the answer. Notice that 2 appears twice in the answer although a holds it three times: the smaller of the two counts decides.

### Brute force {#lc350-brute}

The direct method takes each element of a in turn and scans b for a copy that has not been used yet. When it finds one, it marks that copy as used and writes the value to the answer. The mark is what makes repeats work: the second 2 of a must find a different 2 of b than the first one did.

The cost is a scan of b for each of the n elements of a, which is about $n \times m$ steps for arrays of lengths n and m. For two arrays of 1000 elements that is up to 1000000 comparisons.

<details><summary>Brute force program</summary>

```c title="common_brute.c"
#include <stdio.h>

/* Brute force: for every a[i] look for a b[j] that is
   not used yet. Stores the matches in a's order. */
int common_brute(const int a[], int n,
                 const int b[], int m, int out[])
{
    int used[64], i, j, k = 0;
    for (j = 0; j < m; j++)
        used[j] = 0;
    for (i = 0; i < n; i++)
        for (j = 0; j < m; j++)
            if (!used[j] && b[j] == a[i]) {
                used[j] = 1;
                out[k++] = a[i];
                break;
            }
    return k;
}

int main(void)
{
    int a[] = {4, 2, 2, 7, 2, 4};
    int b[] = {2, 4, 4, 9, 2};
    int out[5], k, i;
    k = common_brute(a, 6, b, 5, out);
    for (i = 0; i < k; i++)
        printf("%d ", out[i]);
    printf("\n%d common\n", k);
    return 0;
}
```

```text output-of="common_brute.c"
4 2 2 4 
4 common
```

</details>

### The key observation {#lc350-idea}

Suppose both arrays are sorted. Then equal values sit next to each other in runs, and one pointer on each array is enough. Look at the two front values a[i] and b[j]. If a[i] is smaller, it is smaller than everything still unread in b, so it can never match, and we throw it away by moving i. If b[j] is smaller, the same argument throws it away. If the two are equal, we have found a match: we write the value once and move both pointers, which uses up exactly one copy from each side. Repeating this for a run of x equal values in a and y in b produces min(x, y) matches, because the runs are consumed together and the shorter run runs out first.

### The solution in C {#lc350-code}

The function sorts both arrays with the library function `qsort`, then runs the walk. The comparison function returns `(u > v) - (u < v)`, which is -1, 0 or 1. Writing `u - v` instead would overflow for values such as a large positive number against a large negative one. The loop stops as soon as either pointer reaches the end of its array, because nothing can match after that.

The three branches of the loop are the three cases of the observation: `a[i] < b[j]` moves i, `a[i] > b[j]` moves j, and equal fronts are written to `out` before both pointers move. Note that `qsort` reorders the caller's arrays; the code comment says so.

```c id="lc350-core"
/* Sorts a and b (so it reorders them), then stores every
   common value, as many times as both arrays hold it,
   in out in increasing order. Returns how many. */
int common(int a[], int n, int b[], int m,
           int out[])
{
    int i = 0, j = 0, k = 0;
    qsort(a, n, sizeof a[0], cmp_int);
    qsort(b, m, sizeof b[0], cmp_int);
    while (i < n && j < m) {
        if (a[i] < b[j])
            i++;
        else if (a[i] > b[j])
            j++;
        else {
            out[k++] = a[i];
            i++;
            j++;
        }
    }
    return k;
}
```

<details><summary>Full program</summary>

```c title="common.c"
#include <stdio.h>
#include <stdlib.h>

static int cmp_int(const void *x, const void *y)
{
    int u = *(const int *)x, v = *(const int *)y;
    return (u > v) - (u < v);
}

/* Sorts a and b (so it reorders them), then stores every
   common value, as many times as both arrays hold it,
   in out in increasing order. Returns how many. */
int common(int a[], int n, int b[], int m,
           int out[])
{
    int i = 0, j = 0, k = 0;
    qsort(a, n, sizeof a[0], cmp_int);
    qsort(b, m, sizeof b[0], cmp_int);
    while (i < n && j < m) {
        if (a[i] < b[j])
            i++;
        else if (a[i] > b[j])
            j++;
        else {
            out[k++] = a[i];
            i++;
            j++;
        }
    }
    return k;
}

int main(void)
{
    int a[] = {4, 2, 2, 7, 2, 4};
    int b[] = {2, 4, 4, 9, 2};
    int out[5], k, i;
    k = common(a, 6, b, 5, out);
    for (i = 0; i < k; i++)
        printf("%d ", out[i]);
    printf("\n%d common\n", k);
    return 0;
}
```

</details>

```text id="lc350-out" output-of="common.c"
2 2 4 4 
4 common
```

### Trace on our example {#lc350-trace}

The program prints the common values in increasing order and the count, as the output above shows. Here is the walk on our example. After sorting, a is 2 2 2 4 4 7 and b is 2 2 4 4 9.

In steps 1 and 2 the fronts are both 2, so each step writes a 2 and moves both pointers. After step 2 the answer is 2 2, and the pointers stand at i = 2 and j = 2. In step 3 the front of a is 2 and the front of b is 4. The 2 is smaller, so it is thrown away and only i moves. This is the third 2 of a, which has no partner left in b. In steps 4 and 5 the fronts are 4 and 4, so two 4s are written. Now j is 4, at the 9, and i is 5, at the 7. In step 6 the 7 is smaller than 9, so i moves to 6, which is the end of a. The loop stops with a count of 4, and the 9 was never needed.

<details><summary>Trace of the run</summary>

```text id="lc350-trace" output-of="trace_common.c"
sorted a: 2 2 2 4 4 7
sorted b: 2 2 4 4 9
step i j a[i] b[j] action        k out
   1 0 0    2    2 take, i++ j++ 1 2
   2 1 1    2    2 take, i++ j++ 2 2 2
   3 2 2    2    4 i++           2 2 2
   4 3 2    4    4 take, i++ j++ 3 2 2 4
   5 4 3    4    4 take, i++ j++ 4 2 2 4 4
   6 5 4    7    9 i++           4 2 2 4 4
stopped: i = 6, j = 4, count 4
```

</details>

### Cost and edge cases {#lc350-cost}

Sorting costs $\Theta(n \log n + m \log m)$. The walk moves at least one of the two pointers in every round, so it makes at most $n + m$ rounds, each taking constant time. The sorting dominates, so the total is $\Theta(n \log n + m \log m)$, much better than the $n \times m$ of the brute force. The walk itself needs only a few integer variables besides the answer array. If the arrays arrive already sorted, the whole job is $\Theta(n + m)$.

The edge cases all work without special code. If either array is empty, the loop condition is false at once and the count is 0. If the arrays share no value, the pointers pass each other without a match. If a is {1, 1, 1} and b is {1, 1}, the answer holds two 1s, because the shorter run ends first. Negative values need no care because the comparison never subtracts.

> [!NOTE] Interview corner
> **Say aloud.** "The brute force marks used elements of b and costs n times m. If I sort both arrays, the smaller front value can never match anything, so I discard it. On equal fronts I take the value and advance both pointers, which gives min(x, y) copies."
>
> **Follow-ups.** The arrays are already sorted: skip the sorting and the time is $\Theta(n + m)$. One array is tiny and the other huge: sort the tiny one and binary search each element of the large one. The second array does not fit in memory: count the values of the first array in a hash table, then stream the second array and decrease the counts.
>
> **Classic mistakes.** Moving only one pointer after a match, which counts one copy twice. Forgetting that `qsort` reorders the caller's arrays. Writing the comparison as `u - v`, which can overflow.

<Quiz id="q1" />

<Quiz id="q2" />

## Swap the vowels from both ends {#lc345}

Practise it on LeetCode: 345. Reverse Vowels of a String.

You get a string. Reverse the order of its vowels in place, where the vowels are a, e, i, o, u in either case. Every other character stays where it is.

Our example is "education". Its vowels from left to right are e, u, a, i, o, at positions 0, 2, 4, 6 and 7. Reversed, they are o, i, a, u, e, and they are written back into those same five positions. The consonants d, c, t and n do not move. The result is "odicatuen". Only the vowel positions can change, and the letter at position 0 becomes the last vowel of the string, which is o.

### Brute force {#lc345-brute}

One pass copies every vowel into a second array. A second pass walks the string again and, at each vowel position, writes back the vowels from the end of the second array. Both passes take time proportional to the length n, so the time is already linear. The cost is the extra array, which in the worst case, a string made only of vowels, is as long as the string. An interviewer asks for the version that works in place with constant extra memory, and that is the point of the problem.

The helper `is_vowel` uses `strchr` on the string "aeiouAEIOU". It first rejects the terminating zero character, because `strchr` also finds the zero at the end of the vowel string and would report it as a vowel.

<details><summary>Brute force program</summary>

```c title="reverse_vowels_brute.c"
#include <stdio.h>
#include <string.h>

/* 1 if c is a vowel, in either case. */
static int is_vowel(char c)
{
    if (c == '\0')
        return 0;
    return strchr("aeiouAEIOU", c) != NULL;
}

/* Brute force: copy every vowel into a second array,
   then write them back from the last to the first. */
void reverse_vowels_brute(char s[])
{
    char v[64];
    int n = (int)strlen(s), k = 0, i;
    for (i = 0; i < n; i++)
        if (is_vowel(s[i]))
            v[k++] = s[i];
    for (i = 0; i < n; i++)
        if (is_vowel(s[i]))
            s[i] = v[--k];
}

int main(void)
{
    char s[] = "education";
    reverse_vowels_brute(s);
    printf("%s\n", s);
    return 0;
}
```

```text output-of="reverse_vowels_brute.c"
odicatuen
```

</details>

### The key observation {#lc345-idea}

A string is a char array, so this is the reverse-in-place walk with one change: each pointer first skips to its next vowel. Pointer i walks right until it stands on a vowel, and pointer j walks left until it stands on a vowel. Then the two vowels are swapped and both pointers move inward. A consonant is never touched, and each vowel is swapped at most once.

Why this gives the reversed order: let the vowels in order be $v_0, v_1, \dots, v_{k-1}$, at increasing positions. The pointers meet them in the pairs $(v_0, v_{k-1})$, $(v_1, v_{k-2})$ and so on, and each swap puts the right letter in both places. The loop stops when i is no longer less than j. If k is odd, the middle vowel is left alone, which is correct because it is its own mirror image.

### The solution in C {#lc345-code}

The loop has three branches, tried in this order. If s[i] is not a vowel, i moves right. Otherwise, if s[j] is not a vowel, j moves left. Otherwise both are vowels, and they are swapped before both pointers move. The first two branches move one pointer only, since the other pointer is already waiting on a vowel. For an empty string, `strlen(s) - 1` is -1, so j starts below i and the loop never runs.

```c id="lc345-core"
static int is_vowel(char c)
{
    if (c == '\0')
        return 0;
    return strchr("aeiouAEIOU", c) != NULL;
}

/* Reverses the order of the vowels of s, in place.
   Every other character stays where it is. */
void reverse_vowels(char s[])
{
    int i = 0, j = (int)strlen(s) - 1;
    while (i < j) {
        if (!is_vowel(s[i]))
            i++;
        else if (!is_vowel(s[j]))
            j--;
        else {
            char t = s[i];
            s[i] = s[j];
            s[j] = t;
            i++;
            j--;
        }
    }
}
```

<details><summary>Full program</summary>

```c title="reverse_vowels.c"
#include <stdio.h>
#include <string.h>

/* 1 if c is a vowel, in either case. */
static int is_vowel(char c)
{
    if (c == '\0')
        return 0;
    return strchr("aeiouAEIOU", c) != NULL;
}

/* Reverses the order of the vowels of s, in place.
   Every other character stays where it is. */
void reverse_vowels(char s[])
{
    int i = 0, j = (int)strlen(s) - 1;
    while (i < j) {
        if (!is_vowel(s[i]))
            i++;
        else if (!is_vowel(s[j]))
            j--;
        else {
            char t = s[i];
            s[i] = s[j];
            s[j] = t;
            i++;
            j--;
        }
    }
}

int main(void)
{
    char s[] = "education";
    reverse_vowels(s);
    printf("%s\n", s);
    return 0;
}
```

</details>

```text id="lc345-out" output-of="reverse_vowels.c"
odicatuen
```

<SeeLink src="verify/see/reverse_vowels.c" output="lc345-out" label="Step through this in See" />

### Trace on our example {#lc345-trace}

The trace lists the string after each step. The pointers start at i = 0 and j = 8. In step 1, s[0] is e, a vowel, but s[8] is n, which is not, so j moves left. In step 2, s[7] is o, so e and o are swapped and the string becomes "oducatien". Both pointers move: i = 1 and j = 6. In step 3, s[1] is d, so i moves. In step 4, s[2] is u and s[6] is i, so they are swapped, giving "odicatuen", and the pointers become i = 3 and j = 5. In step 5, s[3] is c and i moves. In step 6, s[5] is t and j moves. Now both pointers are at 4, the middle vowel a, and the loop stops because i is not less than j. Six rounds were enough for nine characters, and exactly two swaps happened, for five vowels.

<details><summary>Trace of the run</summary>

```text id="lc345-trace" output-of="trace_reverse_vowels.c"
step i j s[i] s[j] action      s
   1 0 8  e    n   j--         education
   2 0 7  e    o   swap, i++ j-- oducatien
   3 1 6  d    i   i++         oducatien
   4 2 6  u    i   swap, i++ j-- odicatuen
   5 3 5  c    t   i++         odicatuen
   6 4 5  a    t   j--         odicatuen
stopped: i = 4, j = 4, result odicatuen
```

</details>

### Cost and edge cases {#lc345-cost}

Each round moves i right, j left, or both, and the two pointers start n - 1 apart and stop when they meet, so there are at most n - 1 rounds, each of constant cost. The time is $\Theta(n)$ and the extra memory is the three variables i, j and t. The brute force is also linear in time, but it needs the second array and makes two passes.

Edge cases from the tests: the empty string and a one-letter string come back unchanged. A string without vowels, such as "xyz", is left alone, with i walking all the way up to j. A string of only vowels, such as "aeiou", becomes "uoiea", an ordinary reversal. Upper-case vowels count, so "AbcE" becomes "EbcA". Punctuation is not a vowel, so "U.S.A" becomes "A.S.U". If two swapped vowels are equal, as in "ee", the swap changes nothing.

> [!NOTE] Interview corner
> **Say aloud.** "A string is a char array, so I use the reverse-in-place walk. Each pointer skips forward to the next vowel, then I swap and move both inward. One pass, constant extra memory, and every vowel moves at most once."
>
> **Follow-ups.** Ask what counts as a vowel: here both cases, and y is excluded. Doing it without `strchr`: a small `switch` or a table of flags indexed by the character. Reversing the consonants instead: the same loop with the test flipped. Unicode text: the code works on single-byte characters, so for other text you would use a proper library.
>
> **Classic mistakes.** Testing only lower-case vowels. Moving only one pointer after a swap, so the same vowel is swapped again. Forgetting that `strchr` finds the terminating zero. Calling `strlen` inside the loop condition, which turns a linear walk into a quadratic one.

<Quiz id="q3" />

## Weave two strings together {#lc1768}

Practise it on LeetCode: 1768. Merge Strings Alternately.

You get two strings a and b. Build a new string that takes the first letter of a, then the first letter of b, then the second letter of a, then the second of b, and so on. When one string runs out, the rest of the other follows.

Our example is a = "abcd" and b = "WXYZUV". The lower-case letters come from a and the upper-case letters from b, so the weaving is visible: the answer is "aWbXcYdZUV". After the d of a there is nothing left in a, so the remaining letters U and V of b follow together.

### Brute force {#lc1768-brute}

The beginner's version works in rounds. In round k it appends the k-th letter of a and then the k-th letter of b to the answer with `strncat`. That function must first find the end of the answer by scanning it from the start, so round k rereads about 2k letters. Over all rounds the work grows like $0 + 2 + 4 + \dots$, which is quadratic in the total length. For two strings of 10000 letters each, that is roughly 200 million letter reads to produce 20000 letters of output.

<details><summary>Brute force program</summary>

```c title="merge_alt_brute.c"
#include <stdio.h>
#include <string.h>

/* Brute force: round k appends the k-th letter of a and
   then of b with strncat, which rescans out every time. */
void merge_alt_brute(const char a[], const char b[],
                     char out[])
{
    int k, n = (int)strlen(a), m = (int)strlen(b);
    out[0] = '\0';
    for (k = 0; k < n || k < m; k++) {
        if (k < n)
            strncat(out, a + k, 1);
        if (k < m)
            strncat(out, b + k, 1);
    }
}

int main(void)
{
    char out[16];
    merge_alt_brute("abcd", "WXYZUV", out);
    printf("%s\n", out);
    return 0;
}
```

```text output-of="merge_alt_brute.c"
aWbXcYdZUV
```

</details>

### The key observation {#lc1768-idea}

The quadratic cost comes from searching for the end of the answer again and again, and we already know where the end is: it is the number of letters written so far. So keep a write pointer k and two read pointers, i on a and j on b. While both strings still have letters, one round writes a[i], then b[j], and moves all three pointers. When one string ends, the loop stops, and the leftover of the other string is copied by one more walk. Each input letter is read once and each output letter is written once, so the work is linear.

The loop stops at the first round r where a[r] or b[r] is the terminating zero, which is exactly when one string has run out. After r full rounds the answer holds the first r letters of a and of b interleaved, and i = j = r. Only one of the two tail loops does any work. The final assignment of the zero character closes the answer as a string.

### The solution in C {#lc1768-code}

The solution is a single function, shown here with its test program. It takes the answer array as an argument, and the caller must provide room for both strings plus the terminating zero. The first loop runs while both strings have a letter. The two loops after it handle the tails: if a is longer, the first tail loop copies its rest, and if b is longer, the second one does.

```c title="merge_alt.c"
#include <stdio.h>

/* Writes into out the letters of a and b taken in turns,
   a first. When one string ends, the rest of the other
   follows. out needs room for both plus the '\0'. */
void merge_alt(const char a[],
               const char b[], char out[])
{
    int i = 0, j = 0, k = 0;
    while (a[i] != '\0' && b[j] != '\0') {
        out[k++] = a[i++];
        out[k++] = b[j++];
    }
    while (a[i] != '\0')
        out[k++] = a[i++];
    while (b[j] != '\0')
        out[k++] = b[j++];
    out[k] = '\0';
}

int main(void)
{
    char out[16];
    merge_alt("abcd", "WXYZUV", out);
    printf("%s\n", out);
    return 0;
}
```

```text id="lc1768-out" output-of="merge_alt.c"
aWbXcYdZUV
```

### Trace on our example {#lc1768-trace}

After the program prints the answer, here is the walk on our example. In steps 1 and 2 the first round writes a, then W, so k is 2. In steps 3 and 4 the second round writes b and X; steps 5 and 6 write c and Y; steps 7 and 8 write d and Z. After step 8 the answer is "aWbXcYdZ", k is 8, and i = j = 4. The test of the first loop now fails, because a[4] is the terminating zero, while b[4] is U. The tail loop for a does nothing. The tail loop for b writes U in step 9 and V in step 10, and k reaches 10, the total number of letters, 4 + 6.

<details><summary>Trace of the run</summary>

```text id="lc1768-trace" output-of="trace_merge_alt.c"
step i j k from  out
   1 1 0 1 a[0]  a
   2 1 1 2 b[0]  aW
   3 2 1 3 a[1]  aWb
   4 2 2 4 b[1]  aWbX
   5 3 2 5 a[2]  aWbXc
   6 3 3 6 b[2]  aWbXcY
   7 4 3 7 a[3]  aWbXcYd
   8 4 4 8 b[3]  aWbXcYdZ
first loop stops: a[4] is '\0', b[4] is 'U'
   9 4 5 9 b[4]  aWbXcYdZU
  10 4 6 10 b[5]  aWbXcYdZUV
done: k = 10, out = aWbXcYdZUV
```

</details>

### Cost and edge cases {#lc1768-cost}

The loop moves k by one for every letter written, and every letter of a and b is written exactly once, so the time is $\Theta(n + m)$ for string lengths n and m, with only three index variables as extra memory besides the answer. The brute force is quadratic because of the repeated search for the end.

Edge cases: two empty strings give an empty answer. If one string is empty, the answer is a copy of the other, through a tail loop. If the strings have equal length, both tail loops do nothing. A one-letter string against a longer one, such as "a" and "bcdef", gives "abcdef". If a is longer, as in "abcd" and "W", the result is "aWbcd". The answer array needs one more place than the total number of letters, for the zero character; forgetting that is the usual cause of a buffer overrun here.

> [!NOTE] Interview corner
> **Say aloud.** "I keep one read pointer per string and one write pointer for the answer. I alternate while both have letters, then copy what is left. Linear time, and I never search for the end of the answer."
>
> **Follow-ups.** Weave three strings: take the letters in turns while any string has one, skipping the strings that are finished. Do it with linked lists: the same pointers, moving along the nodes. Start with b instead of a: swap the order of the two writes.
>
> **Classic mistakes.** Using `strcat` or `strncat` in the loop, which makes it quadratic. Stopping the first loop at the longer length and reading past the end of the shorter string. Forgetting the terminating zero, or an answer array that is one place too short.

<Quiz id="q4" />

## What the three problems have in common {#common-ideas}

In all three problems the pointers move by a rule that settles one thing at each step. In the first, the smaller of two fronts cannot match anything and is discarded. In the second, a character that is not a vowel is skipped and a pair of vowels is swapped for good. In the third, a letter is written once and never revisited. Sorting is needed only in the first problem, because the rule about the smaller front depends on order.

A useful test before choosing the method is to ask what each pointer would do for one comparison, and whether that decision can be taken back later. If it never needs to be taken back, a single pass with two pointers is enough, and the brute force with nested loops or a second array can be dropped.

To practise, try changing the vowel problem so that it reverses only the consonants, and the common-values problem so that the arrays arrive already sorted. Both are short edits of the code above.

<Quiz id="q5" />
