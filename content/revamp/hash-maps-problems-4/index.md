---
title: "Hash Maps 4: Longest Palindrome from Letters, Detecting a Cycle by Remembering Values and More"
slug: "hash-maps-problems-4"
date: "2026-12-24"
updated: "2026-12-24"
description: "Three hash map problems: the longest palindrome that can be built from a bag of letters, deciding whether a walk of digit-square sums reaches 1, and finding the value that fills more than half of an array. The first two use a count table and a visited set, and the third needs no table at all."
tags: [data-structures, algorithms, interview-problems, hash-maps, c]
series: "Data Structures and Algorithms"
series_order: 66
teaches: [lc409-longest-palindrome, lc202-happy-number, lc169-majority-element]
mentions: [open-addressing, linear-probing, primary-clustering, quadratic-probing]
prerequisites: [open-addressing, hash-maps-problems-3]
merged_from: []
---

The earlier chapters of this pattern used one idea again and again: a hash table answers the question "have I seen this value?" in about one step, however many values it holds, as long as it is not too full ([hashing](/hashing#in-practice) and [open addressing](/open-addressing#expected-probes) explain why). A hash set stores values. A hash map stores a number next to each value, usually a count. When the values are small, such as letters, the table can be a plain array indexed by the value itself, which is the direct addressing of [hashing](/hashing#direct-addressing) and never has a collision. The [previous chapter](/hash-maps-problems-3) used count maps to match letters, count pairs and find the values with the top count.

This chapter closes the pattern with three problems. The first builds the longest palindrome from a bag of letters, using a count table. The second follows a walk of numbers and uses a visited set to find out whether the walk runs in a circle. The third finds the value that fills more than half of an array, first by counting and then with no table at all.

## A palindrome from given letters {#lc409}

Practise it on LeetCode: 409. Longest Palindrome.

We are given a text of letters and want the longest palindrome that can be built from them. Each letter of the text may be used at most once, the letters may be placed in any order, and only the length of the palindrome is needed. Upper and lower case are different letters, so `A` and `a` cannot form a pair.

Take s = `abracadabra`, which has 11 letters: a occurs 5 times, b and r twice each, c and d once each. One palindrome of length 9 is `abracarba`. It uses four a's, both b's, both r's and a single c in the middle. For the text `Aa` the answer is 1: the two letters are different, so only one of them can stand alone.

### Brute force {#lc409-brute}

The most direct method tries arrangements. The 11 letters of `abracadabra` can be put in $11! = 39{,}916{,}800$ orders, and a palindrome may use any subset of the letters, so testing every arrangement for the palindrome property is hopeless even for a short text.

A smarter search follows the shape of a palindrome. Pick a letter for the two outermost places (it needs two copies), then build the inside from what remains in the same way. The program below tries the full length first and then shorter lengths. It gives correct answers, but it branches on the letter at every level, so its running time grows exponentially with the number of pairs.

<details><summary>Brute force program</summary>

```c title="longest_palindrome_brute.c"
#include <stdio.h>
#include <string.h>

/* Can a palindrome of length len be built from the
   letters counted in cnt? Choose the letter for the
   two outer places (it needs 2 copies), then fill
   the inside the same way. A search, exponential. */
static int can_build(int cnt[], int len)
{
    int c;
    if (len == 0)
        return 1;
    if (len == 1) {
        for (c = 0; c < 256; c++)
            if (cnt[c] > 0)
                return 1;
        return 0;
    }
    for (c = 0; c < 256; c++)
        if (cnt[c] >= 2) {
            int ok;
            cnt[c] -= 2;
            ok = can_build(cnt, len - 2);
            cnt[c] += 2;
            if (ok)
                return 1;
        }
    return 0;
}

/* Same answer by search: try the full length first,
   then shorter and shorter. */
int longest_palindrome_brute(const char s[])
{
    int cnt[256] = {0}, i, len;
    for (i = 0; s[i]; i++)
        cnt[(unsigned char)s[i]]++;
    for (len = (int)strlen(s); len > 0; len--)
        if (can_build(cnt, len))
            return len;
    return 0;
}

int main(void)
{
    printf("abracadabra: %d\n", longest_palindrome_brute("abracadabra"));
    printf("Aa: %d\n", longest_palindrome_brute("Aa"));
    return 0;
}
```

```text output-of="longest_palindrome_brute.c"
abracadabra: 9
Aa: 1
```

</details>

### The key observation {#lc409-idea}

Look at what a palindrome is made of. Every letter except possibly one has a partner of the same letter at the mirror position. A palindrome is therefore a left half, the same half reversed on the right, and at most one letter alone in the middle when the length is odd.

A letter that occurs $c$ times can supply $\lfloor c/2 \rfloor$ pairs, which is $2\lfloor c/2 \rfloor$ letters of the palindrome. The middle can take one more letter if some letter has a copy left over, which happens exactly when some count is odd. The length is therefore

$$\text{length} = \sum_{\text{letters}} 2\left\lfloor \frac{c}{2} \right\rfloor + \begin{cases} 1 & \text{if some count is odd,} \\ 0 & \text{otherwise.} \end{cases}$$

This is both a limit and a construction. It is a limit because every letter off the middle needs a partner, so a letter cannot appear more than $2\lfloor c/2 \rfloor$ times outside the middle, and the middle holds one letter at most. It is reachable because the pairs can be placed symmetrically in any order with the leftover letter in the middle. For `abracadabra` the pairs are two of a, one of b and one of r, which is 8 letters, and counts such as 5, 1 and 1 are odd, so the middle adds one letter: 9.

Only the counts matter, and the order of the letters in the text is irrelevant. A `char` has just 256 possible values, so the count table is an array of 256 cells indexed by the letter itself. This is the direct addressing from the opener.

### The solution in C {#lc409-code}

The first loop counts every letter. The cast `(unsigned char)` turns a `char`, which may be negative on some machines, into an index between 0 and 255. The second loop visits all 256 cells. The expression `cnt[i] / 2 * 2` is an integer division followed by a multiplication, so it rounds the count down to an even number: 5 gives 4, 2 gives 2 and 1 gives 0. The flag `odd` becomes 1 as soon as one count is odd and is added once at the end, so the middle place is counted a single time however many letters could fill it.

```c title="longest_palindrome.c"
#include <stdio.h>

/* Length of the longest palindrome that can be built
   from the letters of s, each letter used at most
   once. 'A' and 'a' are different letters. */
int longest_palindrome(const char s[])
{
    int cnt[256] = {0}, i, len = 0, odd = 0;
    for (i = 0; s[i]; i++)
        cnt[(unsigned char)s[i]]++;
    for (i = 0; i < 256; i++) {
        len += cnt[i] / 2 * 2;    /* every pair */
        if (cnt[i] % 2 == 1)
            odd = 1;          /* for the middle */
    }
    return len + odd;
}

int main(void)
{
    printf("abracadabra: %d\n", longest_palindrome("abracadabra"));
    printf("Aa: %d\n", longest_palindrome("Aa"));
    return 0;
}
```

```text id="lc409-out" output-of="longest_palindrome.c"
abracadabra: 9
Aa: 1
```

<SeeLink src="verify/see/longest_palindrome.c" output="lc409-out" label="Step through this in See" />

### Trace on our example {#lc409-trace}

The trace shows the two phases. Counting takes 11 steps, one per letter of `abracadabra`, and ends with `cnt[a] = 5`, `cnt[b] = 2`, `cnt[r] = 2`, `cnt[c] = 1` and `cnt[d] = 1`. The walk then visits the letters that occurred, in alphabetical order. Letter a has count 5, which gives 2 pairs, so `len` grows by 4 and `odd` becomes 1. Letter b has count 2, one pair, and `len` becomes 6. Letters c and d have no pair and leave `len` at 6. Letter r adds one more pair and `len` reaches 8. The answer is 8 + 1 = 9.

For `Aa` there are two steps of counting. Upper case sorts before lower case, so `A` is visited first. Both counts are 1, no pair is formed, `len` stays 0 and `odd` is 1, so the answer is 0 + 1 = 1.

<details><summary>Trace of the run</summary>

```text id="lc409-trace" output-of="trace_longest_palindrome.c"
s = abracadabra
count the letters
step  i s[i]  count after
   1  0   a    cnt[a] = 1
   2  1   b    cnt[b] = 1
   3  2   r    cnt[r] = 1
   4  3   a    cnt[a] = 2
   5  4   c    cnt[c] = 1
   6  5   a    cnt[a] = 3
   7  6   d    cnt[d] = 1
   8  7   a    cnt[a] = 4
   9  8   b    cnt[b] = 2
  10  9   r    cnt[r] = 2
  11 10   a    cnt[a] = 5
walk the counts (only letters with a count above 0)
step letter count  pairs add  len  odd  note
  12    a       5      2   4    4    1  odd count, one copy can take the middle
  13    b       2      1   2    6    1  even count, all copies pair up
  14    c       1      0   0    6    1  odd count, one copy can take the middle
  15    d       1      0   0    6    1  odd count, one copy can take the middle
  16    r       2      1   2    8    1  even count, all copies pair up
answer 8 + 1 = 9
s = Aa
count the letters
step  i s[i]  count after
   1  0   A    cnt[A] = 1
   2  1   a    cnt[a] = 1
walk the counts (only letters with a count above 0)
step letter count  pairs add  len  odd  note
   3    A       1      0   0    0    1  odd count, one copy can take the middle
   4    a       1      0   0    0    1  odd count, one copy can take the middle
answer 0 + 1 = 1
```

</details>

### Cost and edge cases {#lc409-cost}

The counting loop runs once for each of the $n$ letters and the second loop runs 256 times, each step taking constant time. The time is $\Theta(n + 256) = \Theta(n)$. The table has 256 cells whatever the text, so the extra space is constant. The search of the brute force program is exponential.

The edge cases fall out of the formula. The empty text has no counts, so the answer is 0. A single letter gives 1, and `aa` gives 2. For `abc` all counts are 1, no pair exists, and the answer is 1: only the middle place is filled. The text `abab` has two pairs and can be rearranged to `abba`, giving 4. In `aaabb` the counts are 3 and 2 and all five letters can be used, as in `baaab`. In general all letters can be used exactly when at most one count is odd, as in `Mississippi`, where i and s occur 4 times, p twice and M once, so all 11 letters fit. Case matters, so `Aa` gives 1 because the two letters are different. The answer never exceeds $n$, so overflow is not a concern.

> [!NOTE] Interview corner
> **Say aloud.** A palindrome is pairs mirrored around the middle plus at most one letter alone. Only the letter counts matter: each count gives two letters per pair, and one extra letter if any count is odd. A count array indexed by the letter gives linear time and constant space.
>
> **Follow-ups.**
> - Build the palindrome itself: write the pairs from both ends inward and the middle letter last, which is one more pass over the table.
> - Do it in one pass: keep a set of letters that are waiting for a partner. When a letter arrives and is already waiting, remove it and add 2 to the length. At the end, a nonempty set means one letter can go in the middle. This works on a stream, because it never needs the second loop over the counts.
> - Letters beyond one byte: replace the array by a hash map from code point to count.
> - The longest palindromic substring is a different problem, because the letters must stay in place.
>
> **Classic mistakes.** Adding 1 for every odd count instead of at most one (`abc` would give 3). Treating `A` and `a` as the same letter. Returning $n$ whenever some count is odd. Indexing the array with a signed `char`.

<Quiz id="q1" />

## The digit square walk {#lc202}

Practise it on LeetCode: 202. Happy Number.

Start with a positive whole number $n$ and replace it by the sum of the squares of its digits. Repeat. Either the numbers reach 1, after which they stay at 1 because 1 squared is 1, or they never reach 1. We return 1 if the walk reaches 1 and 0 otherwise.

For n = 19 the steps are 1 + 81 = 82, then 64 + 4 = 68, then 36 + 64 = 100, then 1 + 0 + 0 = 1, so the answer is 1. For n = 2 the walk goes 2, 4, 16, 37, 58, 89, 145, 42, 20 and then back to 4. It circles through eight values and never reaches 1, so the answer is 0.

A program that follows the second walk would run forever. The question is how it can tell a walk that is stuck from one that is only slow.

### Brute force {#lc202-brute}

Keep a list of every value met so far. Before each new step, scan the whole list for the current value, and report a loop if it is there. If the walk has $L$ values, step $i$ scans about $i$ entries, so the total is about $L^2/2$ comparisons. The bound derived below shows $L \le 811$, which gives at most about 330,000 comparisons: harmless for one $n$, but quadratic, and the list is a set implemented badly.

Another idea is to run a fixed number of steps, say 10,000, and see whether the value is 1. That works here only because of the bound below, so it is not an argument that can stand on its own.

<details><summary>Brute force program</summary>

```c title="happy_brute.c"
#include <stdio.h>

int digit_squares(int n)
{
    int s = 0;
    while (n > 0) {
        int d = n % 10;
        s += d * d;
        n /= 10;
    }
    return s;
}

/* Keep every value met so far in a list and scan the whole
   list before each new step: a repeat means a loop. */
int happy_brute(int n)
{
    int hist[2000], len = 0, i;
    while (n != 1) {
        for (i = 0; i < len; i++)
            if (hist[i] == n)
                return 0;
        hist[len++] = n;
        n = digit_squares(n);
    }
    return 1;
}

int main(void)
{
    printf("19: %d\n", happy_brute(19));
    printf("2: %d\n", happy_brute(2));
    return 0;
}
```

```text output-of="happy_brute.c"
19: 1
2: 0
```

</details>

### The key observation {#lc202-idea}

The walk is deterministic: the next value depends only on the current one. If it never reaches 1, it keeps producing values, and if only finitely many values are possible, some value must come back. From then on the walk repeats the same stretch forever. So we remember every value seen in a set and stop in one of two situations. The current value is 1, and the number is happy. The current value is already in the set, which is a loop that does not contain 1, and the number is not happy. A set lookup is one step.

The set stays small, and this is the part worth deriving. A number with $d$ digits has each digit at most 9, so the sum of squares is at most $81d$. For $d = 4$ this is 324, smaller than the smallest four-digit number, 1000, and from four digits on the result is always smaller than the number itself. A three-digit number gives at most $3 \cdot 81 = 243$. A 32-bit `int` has at most 10 digits, so after one step every value is at most $10 \cdot 81 = 810$.

The walk therefore lives among the values 0 to 810, which are 811 values, and within 811 steps it either reaches 1 or repeats. The set can be a plain array `seen[811]` indexed by the value itself, which is direct addressing again, with the identity as the hash function. The first step is taken before the loop so that a large start value, such as two billion, never indexes the array.

### The solution in C {#lc202-code}

The helper `digit_squares` peels off the last digit with `n % 10`, adds its square, and drops it with `n /= 10`. The function `is_happy` makes the first step, then loops while the value is not 1 and has not been seen. Each round marks the value and takes the next step. When the loop ends, the value is either 1 or a repeat, so `return n == 1` answers the question.

The invariant is that `seen[v]` is 1 exactly for the values the walk has passed through after its first step and before the current `n`. Since the walk is deterministic, a value found in `seen` means the walk is on a loop, and that loop cannot contain 1, because reaching 1 would have ended the loop.

```c id="lc202-core"
int digit_squares(int n)
{
    int s = 0;
    while (n > 0) {
        int d = n % 10;
        s += d * d;
        n /= 10;
    }
    return s;
}

/* n >= 1. Repeat n = digit_squares(n). Returns 1
   if it reaches 1, 0 if it falls into a loop. After
   one step every value is at most 810, so seen[]
   can be indexed by the value itself. */
int is_happy(int n)
{
    char seen[811] = {0};
    n = digit_squares(n);
    while (n != 1 && !seen[n]) {
        seen[n] = 1;
        n = digit_squares(n);
    }
    return n == 1;
}
```

<details><summary>Full program</summary>

```c title="happy.c"
#include <stdio.h>

/* the sum of the squares of n's digits */
int digit_squares(int n)
{
    int s = 0;
    while (n > 0) {
        int d = n % 10;
        s += d * d;
        n /= 10;
    }
    return s;
}

/* n >= 1. Repeat n = digit_squares(n). Returns 1
   if it reaches 1, 0 if it falls into a loop. After
   one step every value is at most 810, so seen[]
   can be indexed by the value itself. */
int is_happy(int n)
{
    char seen[811] = {0};
    n = digit_squares(n);
    while (n != 1 && !seen[n]) {
        seen[n] = 1;
        n = digit_squares(n);
    }
    return n == 1;
}

int main(void)
{
    printf("19: %d\n", is_happy(19));
    printf("2: %d\n", is_happy(2));
    return 0;
}
```

</details>

```text id="lc202-out" output-of="happy.c"
19: 1
2: 0
```

<SeeLink src="verify/see/happy.c" output="lc202-out" label="Step through this in See" />

### Trace on our example {#lc202-trace}

For n = 19 the first step, made before the loop, gives 82. In the first round 82 is not seen, so it is marked and the next value is 68. The second round marks 68 and moves on to 100. The third round marks 100 and moves on to 1. In the fourth round the loop condition fails because the value is 1, and the answer is 1. The array holds the three marked values 68, 82 and 100.

For n = 2 the first step gives 4. Rounds one to eight mark 4, 16, 37, 58, 89, 145, 42 and 20 in turn, and the last of these moves on to 4. In round nine the value 4 is already marked, so the loop stops with the answer 0. The array now holds the eight values of the loop. The ninth round shows the detection: the walk came back to a value it had marked, so it is circling.

<details><summary>Trace of the run</summary>

```text id="lc202-trace" output-of="trace_happy.c"
start 19, the first step gives 82
step    n  seen[n]  action
   1   82  no       mark it, next value 68
   2   68  no       mark it, next value 100
   3  100  no       mark it, next value 1
   4    1           stop, reached 1, answer 1
seen holds: 68 82 100
start 2, the first step gives 4
step    n  seen[n]  action
   1    4  no       mark it, next value 16
   2   16  no       mark it, next value 37
   3   37  no       mark it, next value 58
   4   58  no       mark it, next value 89
   5   89  no       mark it, next value 145
   6  145  no       mark it, next value 42
   7   42  no       mark it, next value 20
   8   20  no       mark it, next value 4
   9    4  yes      stop, already seen, a loop, answer 0
seen holds: 4 16 20 37 42 58 89 145
```

</details>

### Cost and edge cases {#lc202-cost}

The loop body runs at most 811 times before a value repeats or 1 appears. After the first step every value is at most 810, so each later call to `digit_squares` handles at most three digits and takes constant time. The first call handles all digits of $n$, about $\log_{10} n$ of them. The total time is therefore $\Theta(\log n)$ plus a constant, and the space is the 811 bytes of `seen`, a constant. For a general walk over $S$ possible states, a set gives $O(S)$ time and space, while the list of the brute force gives $O(S^2)$.

The edge cases are few. For n = 1 the first step gives 1 and the loop does not run, so the answer is 1. The numbers 7, 10 and 100 are happy, and 4 is on the loop, so it is not. Large inputs are safe because of the first step: 999999999 goes to $9 \cdot 81 = 729$, and 2147483647, the largest 32-bit `int`, goes to 260. Both are below 811, and both walks end in the loop. The code assumes $n \ge 1$.

> [!NOTE] Interview corner
> **Say aloud.** The sequence is deterministic, so if it does not reach 1 it must repeat a value. I keep a set of the values seen and stop on 1 or on a repeat. After one step every value is at most 810, so a boolean array is enough.
>
> **Follow-ups.**
> - No extra memory: the walk is a linked list in which the next node of a value is `digit_squares` of it. Floyd's slow and fast pointers find the loop in constant space; see [Floyd's algorithm](/dsa-linked-lists#floyd).
> - Why does the walk end at all: the bound of 810 and the pigeonhole principle.
> - Is there a shortcut: every unhappy number ends in the loop 4, 16, 37, 58, 89, 145, 42, 20, so testing whether the walk reaches 4 also works.
> - Another base or another power: the same code with a different digit function, and a different bound.
>
> **Classic mistakes.** Looping without a seen check, which runs forever on 2. Indexing `seen` with the start value, which is out of bounds for 2147483647. Checking for 1 one step too late. Believing that 1 is not happy.

<Quiz id="q2" />

<Quiz id="q3" />

## The value that fills more than half {#lc169}

Practise it on LeetCode: 169. Majority Element.

We are given an array of $n$ integers and want a value that occurs more than $n/2$ times, using integer division, or the report that there is none. Such a value is called the majority element. The function returns 1 and the value, or 0.

Our array is {1, 3, 3, 1, 3, 2, 3, 3, 1}. Here $n$ is 9, so a majority needs more than 4 occurrences, which means at least 5. The value 3 occurs 5 times, so it is the majority. The value 1 occurs 3 times and 2 occurs once.

Can two different values both be majorities? Together they would need more than $n$ places, so there is at most one. With four elements, two copies of each of two values give no majority, because 2 is not more than half of 4.

### Brute force {#lc169-brute}

For every element, scan the whole array and count its copies. That is $n$ scans of $n$ elements: 81 comparisons for our array, 1,000,000 for $n$ = 1000 and ten billion for $n$ = 100,000.

Two quick improvements exist. Sorting the array puts a majority at index $n/2$, so the middle element is the only candidate, and it still has to be checked; the cost is $\Theta(n \log n)$. A hash map that counts in one pass runs in expected $\Theta(n)$ time. It can stop as soon as one count passes $n/2$, but it needs space for every distinct value.

### The key observation {#lc169-idea}

The goal is one pass and constant space. The key observation is that pairs of different elements can be cancelled. Take any two different values and throw both away. A value that occurs more than half the time can never be thrown away completely, because each thrown pair holds at most one copy of it, and the copies of the majority outnumber everything else together. So after all cancelling, whatever is left must be the only possible majority.

The code does the cancelling without storing the thrown pairs. It keeps one candidate and a counter. A new element equal to the candidate adds 1 to the counter. A different element cancels one copy of the candidate, so the counter drops by 1. When the counter is zero, nothing is left unpaired, and the next element becomes the new candidate.

Here is why the candidate is right whenever a majority exists. After reading the first $i$ elements, they split into cancelled pairs of different values and $c$ unpaired copies of the candidate. Suppose the value $v$ occurs more than $n/2$ times in the whole array but the final candidate is not $v$. Each cancelled pair contains at most one copy of $v$ and the unpaired copies are not $v$, so $v$ occurs at most $(n - c)/2 \le n/2$ times, which contradicts the assumption.

### The solution in C {#lc169-code}

### Trace on our example {#lc169-trace}

On {1, 3, 3, 1, 3, 2, 3, 3, 1} the first loop goes as follows. The first element, 1, finds the counter at zero and becomes the candidate with counter 1. The next element, 3, differs, so the counter drops to zero: the 3 and the 1 cancel. The following 3 finds the counter at zero and becomes the candidate with counter 1. The next 1 cancels it and the counter returns to zero. The next 3 becomes the candidate again with counter 1, and the 2 that follows cancels it, giving zero. The next 3 becomes the candidate once more, with counter 1. The following 3 equals the candidate and raises the counter to 2. The last element, 1, cancels one copy and leaves the counter at 1.

The candidate is 3. The second loop counts 5 elements equal to 3, and since 5 > 4 the function returns 1 and the result is 3.

The array {1, 2, 3} shows why the second loop is needed. The first loop ends with candidate 3 and counter 1, although 3 occurs once. In the second loop the total is 1 and $n/2$ is 1, so the test 1 > 1 fails and the function reports no majority.

```c id="lc169-core"
int majority_vote(const int a[], int n,
                  int *res)
{
    int i, cand = 0, c = 0, total = 0;
    for (i = 0; i < n; i++) {
        if (c == 0) {
            cand = a[i];
            c = 1;
        } else if (a[i] == cand)
            c++;
        else
            c--;
    }
    for (i = 0; i < n; i++)
        if (a[i] == cand)
            total++;
    *res = cand;
    return total > n / 2;
}
```

<details><summary>Full program</summary>

```c title="majority_vote.c"
#include <stdio.h>

/* Boyer-Moore voting. Returns 1 and stores in *res a
   value that occurs more than n / 2 times, or 0.
   No table: 2 counters and 2 passes. */
int majority_vote(const int a[], int n,
                  int *res)
{
    int i, cand = 0, c = 0, total = 0;
    for (i = 0; i < n; i++) {
        if (c == 0) {
            cand = a[i];
            c = 1;
        } else if (a[i] == cand)
            c++;
        else
            c--;
    }
    for (i = 0; i < n; i++)
        if (a[i] == cand)
            total++;
    *res = cand;
    return total > n / 2;
}

int main(void)
{
    int a[] = {1, 3, 3, 1, 3, 2, 3, 3, 1};
    int r;
    if (majority_vote(a, 9, &r))
        printf("majority %d\n", r);
    else
        printf("no majority\n");
    return 0;
}
```

</details>

```text id="lc169-out" output-of="majority_vote.c"
majority 3
```

<SeeLink src="verify/see/majority_vote.c" output="lc169-out" label="Step through this in See" />

The first loop is the voting just described. The second loop is required whenever the array might have no majority: the candidate is then just some value, and counting its copies decides. The final test `total > n / 2` avoids the form `2 * total > n`, which overflows an `int` when $n$ is above $2^{30}$. The function stores the candidate in `*res` and returns 1 only if the count passes half.

### Cost and edge cases {#lc169-cost}

The vote makes two passes of $n$ steps, so the time is $\Theta(n)$, and it keeps two counters and a candidate, so the space is $\Theta(1)$. The hash map version has expected time $\Theta(n)$ and space $\Theta(d)$, where $d$ is the number of distinct values. The scan of the brute force costs $\Theta(n^2)$ and sorting costs $\Theta(n \log n)$.

The edge cases show the difference between "most frequent" and "more than half". For a single element {5} the element is the majority. For {7, 7} and {3, 3, 3, 3} the value is the majority. For {1, 2} each value occurs once and $n/2$ is 1, so there is none. A tie of exactly half, as in {1, 1, 2, 2}, is not a majority: the vote ends with candidate 1 and the second loop finds 2 copies, and 2 > 2 fails. In {2, 2, 1, 1, 2} the value 2 occurs 3 times, which is more than 2, and it is found although it is not at the start. Negative values work like any others, as in {-5, 4, -5, 4, -5}. For {9, 8, 9, 8, 7} the candidate is 7, which the second loop rejects. For the empty array both loops are skipped, the total is 0, and 0 > 0 fails, so the answer is no majority.

> [!NOTE] Interview corner
> **Say aloud.** The brute force counts every element in $\Theta(n^2)$. A hash map counts in one pass with $\Theta(n)$ space. Boyer-Moore voting uses constant space: cancel pairs of different elements, so the majority is what survives, and then make a second pass to confirm.
>
> **Follow-ups.**
> - The problem guarantees a majority: the second pass can be left out, and it is good to say so aloud.
> - More than $n/3$ occurrences: at most two values can qualify, so keep two candidates with two counters and verify both. For more than $n/k$, keep $k - 1$ candidates.
> - A sorted array: the middle element is the only candidate; check it.
> - A stream too large for memory: the first pass finds the candidate, a second pass over the data confirms it.
>
> **Classic mistakes.** Skipping the confirming pass when a majority is not guaranteed. Using `>=` instead of `>`, which accepts a tie of exactly half. Starting a new candidate without setting its counter to 1. Writing `2 * total > n`, which can overflow. Believing that the vote finds the most frequent value: it finds only a value above half.

<Quiz id="q4" />

<Quiz id="q5" />

## What each problem remembers {#remembered}

The three problems use three amounts of memory. The palindrome keeps one count for each letter and needs only the parity and the halves of the counts. The digit walk keeps a set of the values it has visited, which is enough to recognise a circle. The majority vote keeps only a candidate and a counter, because cancelling pairs makes the full table of counts unnecessary.

To practise, write all three again from memory and test each against a brute force on small random inputs. Then run the vote by hand on {2, 2, 1, 1, 1, 2, 2} and write the candidate and the counter after every step. The last step leaves candidate 2 with counter 1, and the second loop counts four 2s among seven elements.
