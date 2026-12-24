---
title: "Two Pointers 4: Palindrome with One Deletion, Subsequence Check and More"
slug: "two-pointers-problems-4"
date: "2026-12-24"
updated: "2026-12-24"
description: "Palindromes with one deletion, one string hidden inside another, and counting balanced blocks of 0s and 1s: three string problems solved by walking pointers over the characters."
tags: [data-structures, algorithms, interview-problems, two-pointers, c]
series: "Data Structures and Algorithms"
series_order: 32
teaches: [lc680-valid-palindrome-ii, lc392-is-subsequence, lc696-count-binary-substrings]
mentions: [two-pointers, opposite-end-pointers, read-write-pointers, two-sum-sorted]
prerequisites: [array-problem-patterns, two-pointers-problems-3]
merged_from: []
---

The [two-pointer pattern](/array-problem-patterns#two-sum-sorted) has two common shapes. In the first, one pointer starts at each end and the two move toward each other, so every comparison settles one end of the array for good. In the second, [read and write pointers](/array-problem-patterns#read-write) travel in the same direction, with the writer never ahead of the reader. The earlier chapters in this group, [Two Pointers 1](/two-pointers-problems-1), [Two Pointers 2](/two-pointers-problems-2) and [Two Pointers 3](/two-pointers-problems-3), used both shapes on arrays and on strings.

This chapter stays with strings and has three problems. The first walks inward from both ends and allows one deletion. The second walks two strings in the same direction, one pointer on each. The third keeps one pointer and remembers the length of the run of equal characters that came just before.

## Palindrome after one deletion {#lc680}

Practise it on LeetCode: 680. Valid Palindrome II.

A string is a palindrome when it reads the same from both ends, as abcdcba does. Given a string, decide whether it is a palindrome or can become one by dropping at most one character. Answer yes or no.

Take s = abcdcbxa. It is not a palindrome, because its first and last characters match but its second and second-to-last characters, b and x, differ. Dropping the x leaves abcdcba, which is a palindrome, so the answer is yes. Dropping the b at position 1 instead would leave acdcbxa, which is not a palindrome. The choice of which character to drop matters, and the solution has to find the right one without guessing.

### Brute force {#lc680-brute}

The direct method first tests the whole string. If that fails, it tries every position d in turn: build a copy of the string without s[d] and test the copy with the ordinary palindrome check. That is $n + 1$ candidate strings, and building and testing each one takes time proportional to $n$, so the total is $\Theta(n^2)$. For a string of 100000 characters this is about $10^{10}$ steps, far too slow for an interview or a judge.

The program below is this idea in C. It is only for comparison with the solution, so it sits in a box.

<details><summary>Brute force program</summary>

```c title="pal_skip1_brute.c"
#include <stdio.h>
#include <string.h>

/* 1 if t is a palindrome. */
static int whole_pal(const char t[], int n)
{
    int i;
    for (i = 0; i < n / 2; i++)
        if (t[i] != t[n - 1 - i])
            return 0;
    return 1;
}

/* Brute force: try dropping nothing, then try dropping
   each position d in turn, and test the whole string. */
int pal_skip1_brute(const char s[])
{
    char t[64];
    int n = (int)strlen(s), d, i, k;
    if (whole_pal(s, n))
        return 1;
    for (d = 0; d < n; d++) {
        k = 0;
        for (i = 0; i < n; i++)
            if (i != d)
                t[k++] = s[i];
        if (whole_pal(t, k))
            return 1;
    }
    return 0;
}

int main(void)
{
    const char *s = "abcdcbxa";
    printf("%s: %s\n", s, pal_skip1_brute(s) ? "yes" : "no");
    return 0;
}
```

```text output-of="pal_skip1_brute.c"
abcdcbxa: yes
```

</details>

### The key observation {#lc680-idea}

Walk the ordinary palindrome check from both ends. While s[i] equals s[j], nothing needs to be dropped, so both pointers move inward. Suppose the first mismatch happens at some pair $(i, j)$. The one allowed deletion has to repair this pair, and only two deletions can do that. Dropping a character outside the range $i$ to $j$ leaves the pair $(s[i], s[j])$ facing each other as before. Dropping a character strictly inside the range leaves s[i] and s[j] at the two ends of what remains, and they still differ. Only dropping s[i] or dropping s[j] removes the mismatch.

After that the deletion budget is used up, so the rest of the string must be an exact palindrome. The answer is therefore yes when s[i+1..j] is a plain palindrome or s[i..j-1] is a plain palindrome. If the pointers meet without any mismatch, the string was a palindrome already and nothing was dropped.

### The solution in C {#lc680-code}

The helper is_pal checks the part of the string between two given indices, inclusive, without copying anything. This removes the temporary strings of the brute force. The main function walks inward with i and j. At the first mismatch it returns at once with the result of the two trial checks, joined by `||`, so the second check runs only when the first one fails. The early return matters: if the loop kept going after a mismatch, it would silently allow more than one deletion.

The cast `(int)strlen(s)` is there because strlen returns an unsigned type. For the empty string, subtracting 1 from an unsigned 0 would wrap around to a huge number instead of giving -1.

```c id="lc680-core"
static int is_pal(const char s[], int i, int j)
{
    while (i < j) {
        if (s[i] != s[j])
            return 0;
        i++;
        j--;
    }
    return 1;
}

/* 1 if s is a palindrome, or becomes one when at most
   one character is dropped. */
int pal_skip1(const char s[])
{
    int i = 0, j = (int)strlen(s) - 1;
    while (i < j) {
        if (s[i] != s[j])
            return is_pal(s, i + 1, j)
                || is_pal(s, i, j - 1);
        i++;
        j--;
    }
    return 1;
}
```

<details><summary>Full program</summary>

```c title="pal_skip1.c"
#include <stdio.h>
#include <string.h>

/* 1 if s[i..j] reads the same from both ends. */
static int is_pal(const char s[], int i, int j)
{
    while (i < j) {
        if (s[i] != s[j])
            return 0;
        i++;
        j--;
    }
    return 1;
}

/* 1 if s is a palindrome, or becomes one when at most
   one character is dropped. */
int pal_skip1(const char s[])
{
    int i = 0, j = (int)strlen(s) - 1;
    while (i < j) {
        if (s[i] != s[j])
            return is_pal(s, i + 1, j)
                || is_pal(s, i, j - 1);
        i++;
        j--;
    }
    return 1;
}

int main(void)
{
    const char *s = "abcdcbxa";
    printf("%s: %s\n", s, pal_skip1(s) ? "yes" : "no");
    return 0;
}
```

</details>

```text id="lc680-out" output-of="pal_skip1.c"
abcdcbxa: yes
```

<SeeLink src="verify/see/pal_skip1.c" output="lc680-out" label="Step through this in See" />

### Trace on our example {#lc680-trace}

On abcdcbxa the walk starts at i = 0 and j = 7. The characters a and a are equal, so both pointers move. At i = 1 and j = 6 the characters are b and x, which differ, so the two trials begin.

The first trial drops s[i], which leaves the range 2 to 6, the letters cdcbx. Its first comparison is c against x, and they differ, so this trial returns 0. The second trial drops s[j], which leaves the range 1 to 5, the letters bcdcb. Now b matches b, then c matches c, and the pointers meet at index 3, the middle letter d, which always matches itself. This trial returns 1, so the answer is yes, obtained by dropping the x.

The whole run needed five comparisons of two characters, against the many string copies of the brute force.

<details><summary>Trace of the run</summary>

```text id="lc680-trace" output-of="trace_pal_skip1.c"
s = abcdcbxa, n = 8
step i j s[i] s[j]
   1 0 7  a    a   equal, both move
   2 1 6  b    x   differ: one try on each side
  is_pal(2, 6), drop s[i]: s[2..6] = "cdcbx"
    i=2 j=6  s[i]=c s[j]=x  differ: return 0
  is_pal(1, 5), drop s[j]: s[1..5] = "bcdcb"
    i=1 j=5  s[i]=b s[j]=b  equal
    i=2 j=4  s[i]=c s[j]=c  equal
    i=3 j=3  met: return 1
result 1 (yes)
```

</details>

### Cost and edge cases {#lc680-cost}

The outer walk makes at most $n/2$ comparisons before the first mismatch, because the pointers meet after that many steps. Each trial then walks a range that is smaller than the whole string, so it also makes at most $n/2$ comparisons. Only one mismatch can occur in the outer walk, since it returns there. In all there are at most $n/2 + n/2 + n/2 = 3n/2$ comparisons, which is $\Theta(n)$ time. The only variables are i, j and the loop counters of is_pal, so the extra memory is $\Theta(1)$. The brute force needs $\Theta(n^2)$ time, so the saving is a whole factor of $n$.

Cases worth checking by hand:

- The empty string gives j = -1, the loop never runs, and the answer is yes.
- A single character is a palindrome, and so is any string that is one already, like aba.
- Two different letters, as in ab, give yes, because dropping either one leaves a single letter.
- The string abc gives no: a and c differ, and neither bc nor ab is a palindrome.
- The string abca gives yes: after a matches a, the pair b and c differ, and dropping the b leaves the single letter c.
- A mismatch can sit deep inside the string, as in aaaaba, where dropping the b repairs it.

Nothing can overflow here. Only the unsigned subtraction in the empty case needs care, and the cast handles it.

> [!NOTE] Interview corner
> **What to say aloud.** "I run the ordinary two-pointer palindrome check from both ends. At the first mismatch I have exactly two choices, drop the left character or drop the right one. After that no deletion is left, so each choice is a plain palindrome check. The time is linear and the extra space is constant."
>
> **Follow-ups.** What if up to k deletions are allowed? The same idea becomes a recursion that branches two ways at each mismatch, and the cost grows with k. How would you return which character to drop? Return the index from the trial that succeeded. How would you ignore case and punctuation? Skip those characters with the same pointers.
>
> **Classic mistakes.** Continuing the outer loop after a mismatch, which allows more deletions than permitted. Trying only one side. Calling is_pal with i + 1 and j - 1 together, which drops two characters. Forgetting that the empty string and a single character are palindromes.

<Quiz id="q1" />

<Quiz id="q2" />

## One string hidden inside another {#lc392}

Practise it on LeetCode: 392. Is Subsequence.

Given two strings s and t, decide whether s can be obtained from t by deleting some characters of t, possibly none, and keeping the rest in their original order. Such an s is called a subsequence of t. Its letters need not be next to each other in t, but they must appear in the same order.

Take s = cat and t = concatenate. The letter c can be taken at position 0 of t, the a at position 4 and the t at position 5, so the answer is yes. The string t has two copies of c, at positions 0 and 3, and two copies of a, at positions 4 and 8. A solution has to decide which copy to use, and the key observation below shows that the choice never matters.

### Brute force {#lc392-brute}

The direct method tries every way of matching. At position j of t, if t[j] equals the letter s[i] that is needed, the method tries using it and moving both pointers on. Whether or not that works out, it also tries skipping t[j]. It succeeds when all of s is used up and fails when t is used up first.

This explores the ways to choose the positions of s inside t, and there can be very many of them. For our example, choosing 3 positions out of 11 gives $\binom{11}{3} = 165$ ways. For s made of 15 letters a and t made of 30 letters a followed by a mismatch, the number of paths is $\binom{30}{15}$, about 155 million. The cost is exponential in the worst case.

<details><summary>Brute force program</summary>

```c title="is_subseq_brute.c"
#include <stdio.h>

/* Brute force: at every t[j] either use it for s[i]
   (when they are equal) or skip it; try both ways. */
static int sub(const char s[], int i, const char t[], int j)
{
    if (s[i] == '\0')
        return 1;
    if (t[j] == '\0')
        return 0;
    if (s[i] == t[j] && sub(s, i + 1, t, j + 1))
        return 1;
    return sub(s, i, t, j + 1);
}

int is_subseq_brute(const char s[], const char t[])
{
    return sub(s, 0, t, 0);
}

int main(void)
{
    const char *s = "cat", *t = "concatenate";
    printf("%s in %s: %s\n", s, t,
           is_subseq_brute(s, t) ? "yes" : "no");
    return 0;
}
```

```text output-of="is_subseq_brute.c"
cat in concatenate: yes
```

</details>

### The key observation {#lc392-idea}

A greedy walk is enough. Use one pointer j to walk through t once, and keep a second pointer i on the next letter of s that is still needed. Whenever t[j] equals s[i], take it immediately and move i forward. The string s is hidden in t exactly when i reaches the end of s.

Taking the earliest possible match is safe by an exchange argument. Suppose some valid matching uses a later copy of a letter, at position q, while an earlier copy sits at position p with $p < q$ and is free. Replace q by p in that matching. The remaining letters of s were matched to positions after q, so they are also after p, and the matching stays valid. Hence if any matching exists, one that takes the earliest copies exists as well, and the greedy walk finds it. This exchange argument is the sentence an interviewer wants to hear.

### The solution in C {#lc392-code}

The function has one loop over t. The loop stops when t runs out or when s runs out, whichever comes first, which is what the two tests in its condition say. At each position the only work is one comparison, and a match moves i. After the loop, the answer is yes exactly when s[i] is the terminating zero character, which means every letter of s has been matched.

```c title="is_subseq.c"
#include <stdio.h>

/* 1 if the characters of s appear in t in the same
   order, not necessarily next to each other. */
int is_subseq(const char s[], const char t[])
{
    int i = 0, j;
    for (j = 0; t[j] != '\0' && s[i] != '\0'; j++)
        if (t[j] == s[i])
            i++;
    return s[i] == '\0';
}

int main(void)
{
    const char *s = "cat", *t = "concatenate";
    printf("%s in %s: %s\n", s, t,
           is_subseq(s, t) ? "yes" : "no");
    return 0;
}
```

```text id="lc392-out" output-of="is_subseq.c"
cat in concatenate: yes
```

<SeeLink src="verify/see/is_subseq.c" output="lc392-out" label="Step through this in See" />

### Trace on our example {#lc392-trace}

The trace lists one row per letter of t that the loop visits. The first letter c matches s[0], so i becomes 1. The letters o, n and c do not match the needed a, so i stays at 1; the second c is skipped, which is the choice discussed above. At j = 4 the letter a matches and i becomes 2. At j = 5 the letter t matches and i becomes 3.

Now s[3] is the terminating zero, so the loop condition fails and the loop stops with j = 6. Six letters of t have been looked at, and the five letters enate are never read. The answer is yes.

<details><summary>Trace of the run</summary>

```text id="lc392-trace" output-of="trace_is_subseq.c"
s = cat (n = 3), t = concatenate (m = 11)
step j t[j] i s[i] action        i after
   1 0  c   0  c   match, i++    1
   2 1  o   1  a   no match      1
   3 2  n   1  a   no match      1
   4 3  c   1  a   no match      1
   5 4  a   1  a   match, i++    2
   6 5  t   2  t   match, i++    3
loop stops: j = 6, i = 3, s[i] is '\0': yes
```

</details>

### Cost and edge cases {#lc392-cost}

Each round of the loop moves j forward by 1 and j never goes past the end of t, so there are at most $m$ rounds, each with one comparison, where $m$ is the length of t. The time is $\Theta(m)$, or $\Theta(n + m)$ if reading s is counted, and the extra memory is $\Theta(1)$. The brute force is exponential in the worst case.

Cases worth checking:

- An empty s is hidden in every string, including the empty one, because s[0] is already the terminating zero and the loop does not run.
- A non-empty s in an empty t gives no.
- Equal strings give yes.
- When s is longer than t, as in aab inside ab, the answer is no.
- The same letters in the wrong order, like aec inside abcde, give no, while ace inside abcde gives yes.
- Repeated letters work because the earliest copies are used: aaa inside aaaa gives yes.

The test for s[i] being the terminating zero in the loop condition keeps i from running past the end of s.

> [!NOTE] Interview corner
> **What to say aloud.** "I keep one pointer on each string and walk t once, moving the pointer in s at every match. Greedy is safe because using the earliest copy of a letter never closes a door that a later copy would have kept open. It takes linear time in the length of t and constant space."
>
> **Follow-ups.** Many different strings s tested against the same long t? Precompute, for every position of t and every letter, where that letter occurs next. Then each query takes one jump per letter of s. What if t arrives as a stream? The greedy walk reads t once and in order, so it works on a stream.
>
> **Classic mistakes.** Looking for s as a contiguous block, for example with strstr. Restarting the pointer in s after a mismatch. Leaving out the test for the end of s in the loop condition. Calling strlen inside the loop.

<Quiz id="q3" />

<Quiz id="q4" />

## Balanced blocks of 0s and 1s {#lc696}

Practise it on LeetCode: 696. Count Binary Substrings.

Given a string of 0s and 1s, count the substrings that contain equally many 0s and 1s, with all the 0s together and all the 1s together. Examples are 0011 and 10. Substrings at different positions count separately, even when they look the same.

Take s = 0001101100. It splits into runs of equal characters: 000, 11, 0, 11 and 00, with lengths 3, 2, 1, 2 and 2. The answer is 6. Between 000 and 11 there are the blocks 01 and 0011. Between 11 and 0 there is the block 10. Between 0 and 11 there is the block 01. Between 11 and 00 there are the blocks 10 and 1100.

### Brute force {#lc696-brute}

The direct method looks at every substring s[i..j] with $j > i$. For each one it scans the characters, counting the 0s, the 1s and the changes between neighbours. The substring is a balanced block when the counts are equal and there is exactly one change. A string of 10 characters has $10 \cdot 9 / 2 = 45$ such substrings, and each scan can take up to $n$ steps, so the total is $\Theta(n^3)$. For $n = 1000$ this is about 170 million character reads. Keeping running counts while j grows lowers the cost to $\Theta(n^2)$, which is still slow for 50000 characters.

<details><summary>Brute force program</summary>

```c title="binary_runs_brute.c"
#include <stdio.h>

/* 1 if s[i..j] has as many 0s as 1s, with all the 0s
   together and all the 1s together (one change inside). */
static int balanced(const char s[], int i, int j)
{
    int zeros = 0, ones = 0, changes = 0, k;
    for (k = i; k <= j; k++) {
        if (s[k] == '0')
            zeros++;
        else
            ones++;
        if (k > i && s[k] != s[k - 1])
            changes++;
    }
    return zeros == ones && changes == 1;
}

/* Brute force: test every substring s[i..j]. */
int binary_runs_brute(const char s[])
{
    int n = 0, i, j, count = 0;
    while (s[n] != '\0')
        n++;
    for (i = 0; i < n; i++)
        for (j = i + 1; j < n; j++)
            if (balanced(s, i, j))
                count++;
    return count;
}

int main(void)
{
    const char *s = "0001101100";
    printf("%s: %d\n", s, binary_runs_brute(s));
    return 0;
}
```

```text output-of="binary_runs_brute.c"
0001101100: 6
```

</details>

### The key observation {#lc696-idea}

A balanced block always lies across the border between two neighbouring runs. Since the 0s are together, the 1s are together and the counts are equal, the block is the last $k$ characters of one run followed by the first $k$ characters of the next run, for some $k \ge 1$. Take a border between a run of length $p$ and a run of length $q$. The value of $k$ can be 1, 2 and so on up to $\min(p, q)$, so that border holds exactly $\min(p, q)$ blocks. For example, a run of 3 next to a run of 2 holds 2 blocks.

Every balanced block contains exactly one border, so no block is counted twice. The answer is the sum of $\min(p, q)$ over all borders. This sum can be built in one pass by remembering the length of the previous run and the length of the current run.

### The solution in C {#lc696-code}

The variable cur is the length of the run that is being read, and prev is the length of the run before it. They start at 0 and 1: prev is 0 because there is no earlier run yet, and cur is 1 because the first character already forms a run of length 1. Whenever s[i] equals the previous character, the run grows. When the character changes, a border has been found, so the code adds the smaller of prev and cur to count, moves cur into prev and starts a new run of length 1. The last border has no change after it to trigger the addition, so the final return adds that last pair.

```c id="lc696-core"
int binary_runs(const char s[])
{
    int prev = 0, cur = 1, count = 0, i;
    if (s[0] == '\0')
        return 0;
    for (i = 1; s[i] != '\0'; i++) {
        if (s[i] == s[i - 1])
            cur++;
        else {
            count += prev < cur ? prev : cur;
            prev = cur;
            cur = 1;
        }
    }
    return count + (prev < cur ? prev : cur);
}
```

<details><summary>Full program</summary>

```c title="binary_runs.c"
#include <stdio.h>

/* s holds only '0' and '1'. Counts the substrings with
   equally many 0s and 1s where all the 0s are together
   and all the 1s are together. */
int binary_runs(const char s[])
{
    int prev = 0, cur = 1, count = 0, i;
    if (s[0] == '\0')
        return 0;
    for (i = 1; s[i] != '\0'; i++) {
        if (s[i] == s[i - 1])
            cur++;
        else {
            count += prev < cur ? prev : cur;
            prev = cur;
            cur = 1;
        }
    }
    return count + (prev < cur ? prev : cur);
}

int main(void)
{
    const char *s = "0001101100";
    printf("%s: %d\n", s, binary_runs(s));
    return 0;
}
```

</details>

```text id="lc696-out" output-of="binary_runs.c"
0001101100: 6
```

### Trace on our example {#lc696-trace}

At the start prev = 0, cur = 1 and count = 0. At i = 1 and i = 2 the characters repeat, so cur grows to 3. At i = 3 the character changes from 0 to 1. The border adds $\min(0, 3) = 0$, because prev started at 0 and there is no earlier run, then prev becomes 3 and cur restarts at 1. This is the reason prev starts at 0.

At i = 4 the run of 1s grows to 2. At i = 5 the character changes to 0, so the border between 000 and 11 adds $\min(3, 2) = 2$, giving count = 2. At i = 6 another change adds $\min(2, 1) = 1$, and count becomes 3. At i = 7 the run of 1s grows to 2. At i = 8 the change adds $\min(1, 2) = 1$, which makes count 4. At i = 9 the run of 0s grows to 2. The string ends there, so the final return adds the last pair, $\min(2, 2) = 2$, and the answer is $4 + 2 = 6$.

<details><summary>Trace of the run</summary>

```text id="lc696-trace" output-of="trace_binary_runs.c"
s = 0001101100
start: prev = 0, cur = 1 (s[0] = 0), count = 0
 i s[i] s[i-1] action                 prev cur count
 1  0    0    same run, cur++           0   2    0
 2  0    0    same run, cur++           0   3    0
 3  1    0    run ends, add min = 0     3   1    0
 4  1    1    same run, cur++           3   2    0
 5  0    1    run ends, add min = 2     2   1    2
 6  1    0    run ends, add min = 1     1   1    3
 7  1    1    same run, cur++           1   2    3
 8  0    1    run ends, add min = 1     2   1    4
 9  0    0    same run, cur++           2   2    4
end: last pair adds min(2, 2) = 2, answer 6
```

</details>

### Cost and edge cases {#lc696-cost}

The loop visits each position once and does a comparison and a few constant-time updates, so the time is $\Theta(n)$. The extra memory is three integers, which is $\Theta(1)$. The brute force needs $\Theta(n^3)$ or, with running counts, $\Theta(n^2)$.

Cases worth checking:

- The empty string returns 0 through the early test, which also protects the read of s[0].
- A single character is one run with no border, so the answer is 0.
- A string with one run, like 00000, has no border and gives 0.
- The string 01 gives 1, the smallest possible block.
- The string 0101 has four runs of length 1 and three borders, each adding $\min(1, 1) = 1$, so the answer is 3.
- The string 000111 has one border with $\min(3, 3) = 3$, giving the blocks 01, 0011 and 000111.
- A string that starts with 1, like 1100, works the same way, because the code compares neighbours and never looks at which digit it is.

The count cannot overflow an int for any realistic input: every term $\min(p, q)$ is at most the length of the run $p$, so the total is at most the length of the string.

> [!NOTE] Interview corner
> **What to say aloud.** "Every balanced block sits across the border of two neighbouring runs, and a border between runs of length p and q holds exactly min(p, q) blocks. I walk the string once, keep the length of the previous run and the current run, and add the minimum at each border. Linear time, constant space."
>
> **Follow-ups.** What if the two characters are letters other than 0 and 1? The code compares only neighbours, so it works unchanged. What if the blocks themselves must be printed? The same walk knows where each border is, so the blocks can be written out. What if the 0s and 1s need not be grouped? That is a different problem and needs a different idea.
>
> **Classic mistakes.** Counting each border once instead of min(p, q) times. Starting prev at 1, which adds a block that does not exist at the first border. Forgetting the final pair after the loop. Using the quadratic or cubic scan on long inputs.

<Quiz id="q5" />

<Quiz id="q6" />

## Three walks over strings {#habits}

Each problem here makes one pass, and each pass keeps a small amount of state. The palindrome walk keeps two pointers and tries just the two repairs that can work at the first mismatch. The subsequence walk keeps one pointer in each string and takes every match at once, because the earliest match is never worse. The balanced-blocks walk keeps one pointer and two run lengths, because each answer depends only on two neighbouring runs.

When a string problem has an obvious brute force that tries many candidates, it is worth asking which of those candidates can be ruled out by a single comparison. In the first problem a mismatch rules out all but two deletions. In the second, a match rules out every later copy of the same letter. In the third, the structure of runs rules out every substring that does not cross a border.
