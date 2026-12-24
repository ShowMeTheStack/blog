---
title: "Two Pointers 1: Reversing in Place, Palindrome Ignoring Punctuation and More"
slug: "two-pointers-problems-1"
date: "2026-12-24"
updated: "2026-12-24"
description: "Three warm-up problems for the two-pointer pattern: reverse a string in place, test a phrase for a palindrome while skipping punctuation, and move zeros to the end of an array. Each is solved in linear time with constant extra space."
tags: [data-structures, algorithms, interview-problems, two-pointers, c]
series: "Data Structures and Algorithms"
series_order: 29
teaches: [lc344-reverse-string, lc125-valid-palindrome, lc283-move-zeroes]
mentions: [two-pointers, opposite-end-pointers, read-write-pointers, two-sum-sorted]
prerequisites: [array-problem-patterns]
merged_from: []
---

[Two pointers](/array-problem-patterns#two-sum-sorted) is the pattern in which two indices walk over an array and no index ever moves backwards. Each step uses what is already known to settle part of the answer, so the work grows with the length of the array and not with the number of pairs of positions. The pattern has two shapes. In the first, the indices start at the two ends and move towards each other. In the second, a [read pointer and a write pointer](/array-problem-patterns#read-write) both move to the right, with the write pointer never ahead of the read pointer.

## How to recognise this pattern {#recognise}

A few signals in a problem statement point to two pointers.

- The statement says "in place" or asks for constant extra space. The answer is then a rearrangement of the array or string itself, or a yes or no about it.
- The property is symmetric, such as reversing or reading the same in both directions. Two ends moving inwards fit this.
- The statement says to keep the order of the other elements, to remove something or to compact the array. A reader and a writer, both moving right, fit this.

Two pointers does not suit every array problem. When an unsorted array must yield a pair with a given sum, a hash table is the usual tool, and when the question asks for the best run of neighbouring elements, a sliding window or prefix sums fit better.

The chapter has three problems. The first two use the shape with two ends and the third uses a reader and a writer. All three run in $O(n)$ time with $O(1)$ extra space, and each beats a brute force that is either slower or needs a second array.

<Quiz id="q1" />

## Reverse the letters in place {#lc344}

Practise it on LeetCode: 344. Reverse String.

A character array `s` holds `n` letters, and `n` is given. The task is to reverse the array in place, which rules out a second array. For the word `stressed`, with $n = 8$, the answer is `desserts`.

### Brute force {#lc344-brute}

The first idea is to copy the letters backwards into a helper array `tmp` and then copy `tmp` back over `s`. Each loop makes $n$ steps, so the time is $O(n)$ and perfectly fine. The cost is the helper array of $n$ characters, which the statement forbids. The idea is right and only the memory use has to go.

<details><summary>Brute force program</summary>

```c title="reverse_chars_brute.c"
#include <stdio.h>
#include <string.h>
#define MAXLEN 200

/* Brute force: copy the characters backwards into a second array,
   then copy that back. n steps, but n extra characters of memory. */
void reverse_brute(char s[], int n)
{
    char tmp[MAXLEN];
    int i;
    for (i = 0; i < n; i++)
        tmp[i] = s[n - 1 - i];
    for (i = 0; i < n; i++)
        s[i] = tmp[i];
}

int main(void)
{
    char s[] = "stressed";
    reverse_brute(s, (int)strlen(s));
    printf("%s\n", s);
    return 0;
}
```

```text output-of="reverse_chars_brute.c"
desserts
```

</details>

### The key observation {#lc344-idea}

Look at where each letter ends up. The first letter and the last letter trade places, then the second and the second to last, and so on towards the middle. Two indices do this. Index `i` starts at the left end and index `j` at the right end. They swap the two letters they point to and move one step inwards, and the process stops when they meet or cross.

The loop keeps one fact true. At the start of every round, `s[0..i-1]` and `s[j+1..n-1]` already hold their final letters, and the letters between `i` and `j` are still untouched. When `i` reaches `j`, nothing is left in between, or a single letter in the middle remains, and that letter stays where it is.

### The solution in C {#lc344-code}

The function needs the two indices and one temporary character `t`. The loop runs while `i < j`. Its body is the usual three-step swap: save `s[i]` in `t`, copy `s[j]` into `s[i]`, then put `t` into `s[j]`. Afterwards `i` moves right and `j` moves left. The test `i < j` stops the loop at the middle. Once the indices meet, no pair is left to swap.

```c title="reverse_chars.c"
#include <stdio.h>
#include <string.h>

/* Reverses the n characters s[0..n-1] in place. */
void reverse_chars(char s[], int n)
{
    int i = 0, j = n - 1;
    char t;
    while (i < j) {
        t = s[i];
        s[i] = s[j];
        s[j] = t;
        i++;
        j--;
    }
}

int main(void)
{
    char s[] = "stressed";
    reverse_chars(s, (int)strlen(s));
    printf("%s\n", s);
    return 0;
}
```

```text id="lc344-out" output-of="reverse_chars.c"
desserts
```

<SeeLink src="verify/see/reverse_chars.c" output="lc344-out" label="Step through this in See" />

### Trace on our example {#lc344-trace}

The trace below follows `stressed`. At the start, `i` is 0 and `j` is 7, so the first swap exchanges `s` and `d`, and the word becomes `dtresses`. In step 2 the indices are 1 and 6 and the letters `t` and `e` trade places. Step 3 swaps `r` with the `s` at index 5. In step 4 the indices are 3 and 4, next to each other, and the swap of `e` and `s` produces `desserts`. Now `i` is 4 and `j` is 3, the test `i < j` fails and the loop stops. Four swaps were enough for eight letters, because every swap fixes two letters at once.

<details><summary>Trace of the run</summary>

```text id="lc344-trace" output-of="reverse_chars_trace.c"
start: i = 0, j = 7, s = stressed
step 1: swap s[0] = 's' and s[7] = 'd' -> s = dtresses; now i = 1, j = 6
step 2: swap s[1] = 't' and s[6] = 'e' -> s = deressts; now i = 2, j = 5
step 3: swap s[2] = 'r' and s[5] = 's' -> s = desesrts; now i = 3, j = 4
step 4: swap s[3] = 'e' and s[4] = 's' -> s = desserts; now i = 4, j = 3
stop: i = 4, j = 3
```

</details>

### Cost and edge cases {#lc344-cost}

Each round moves `i` one step right and `j` one step left, so the gap `j - i` shrinks by 2. The loop therefore runs about $n/2$ times, and each round does a constant amount of work: one comparison and three assignments. The time is $O(n)$. The extra memory is `i`, `j` and `t`, which is $O(1)$, so the solution is in place. The brute force has the same time and uses $O(n)$ extra memory.

Edge cases follow from the loop test. With an empty array, `j` starts at $-1$, so `i < j` is false and nothing happens. With one letter, `i` and `j` are both 0 and again nothing happens. With an odd length the middle letter is never touched, and a word such as `level` comes back unchanged. The function only moves characters and never adds them, so there is no overflow to worry about.

> [!NOTE] Interview corner
> **Say aloud:** "Two pointers from the two ends, swap and move inwards, $O(n)$ time and $O(1)$ space."
>
> **Follow-ups:** reversing the words of a sentence, which can be done by reversing the whole line and then each word; reversing only the vowels, where each pointer also skips letters that are not vowels, just as the palindrome test below skips punctuation.
>
> **Classic mistakes:** looping `i` up to `n` instead of stopping at the middle, which swaps every pair twice and leaves the array as it started; calling `strlen` in the loop condition, which makes the loop quadratic; trying to reverse a string literal, which cannot be modified, so the program uses a character array.

<Quiz id="q2" />

## Same forwards and backwards? {#lc125}

Practise it on LeetCode: 125. Valid Palindrome.

A phrase is a line of text. Ignore every character that is not a letter or a digit, and ignore the difference between capital and small letters. The function returns 1 if what remains reads the same forwards and backwards, and 0 otherwise. The phrase `No lemon, no melon` gives 1, and `Not a palindrome` gives 0.

### Brute force {#lc125-brute}

Build a clean copy that holds only the letters and digits, all in small letters, and then compare that copy with its own reverse. Building the copy takes one pass and the comparison takes another, so the time is $O(n)$. The copy needs $O(n)$ extra memory. The answer is correct, and the only complaint is the second array.

<details><summary>Brute force program</summary>

```c title="palindrome_brute.c"
#include <ctype.h>
#include <stdio.h>
#include <string.h>
#define MAXLEN 200

/* Brute force: build a clean lower case copy of the letters and
   digits, then compare it with its own reverse. */
int is_palindrome_brute(const char s[])
{
    char t[MAXLEN];
    int n = 0, i, len = (int)strlen(s);
    for (i = 0; i < len; i++)
        if (isalnum((unsigned char)s[i]))
            t[n++] = (char)tolower((unsigned char)s[i]);
    for (i = 0; i < n; i++)
        if (t[i] != t[n - 1 - i])
            return 0;
    return 1;
}

int main(void)
{
    int r;
    r = is_palindrome_brute("No lemon, no melon");
    printf("%d\n", r);
    r = is_palindrome_brute("Not a palindrome");
    printf("%d\n", r);
    return 0;
}
```

```text output-of="palindrome_brute.c"
1
0
```

</details>

### The key observation {#lc125-idea}

The clean copy is not needed. The two ends can walk inwards exactly as in the reversal, and they can skip the junk as they go. While `s[i]` is not a letter or a digit, move `i` to the right. While `s[j]` is not, move `j` to the left. Then compare the two characters in small letters. If they differ, the answer is 0. If they agree, move both indices inwards and repeat.

Both skipping loops need the guard `i < j`. Without it, a phrase made only of punctuation would send `i` past the end of the string.

### The solution in C {#lc125-code}

The function uses `isalnum` to test for a letter or a digit and `tolower` to ignore case, both from `ctype.h`. Each call casts the character to `unsigned char` first, because these functions are defined only for values that an `unsigned char` can hold, and a plain `char` may be negative. The comparison happens after the two skip loops, and the loop ends as soon as the indices meet. The core of the function is shown first, and the complete program sits below it.

```c id="lc125-core"
int is_palindrome(const char s[])
{
    int i = 0, j = (int)strlen(s) - 1;
    while (i < j) {
        /* skip what is not a letter or a digit */
        while (i < j && !isalnum((unsigned char)s[i]))
            i++;
        while (i < j && !isalnum((unsigned char)s[j]))
            j--;
        if (tolower((unsigned char)s[i]) !=
            tolower((unsigned char)s[j]))
            return 0;
        i++;
        j--;
    }
    return 1;
}
```

<details><summary>Full program</summary>

```c title="palindrome.c"
#include <ctype.h>
#include <stdio.h>
#include <string.h>

/* 1 if s reads the same backwards when only letters and digits are
   kept and upper and lower case are treated as equal, else 0. */
int is_palindrome(const char s[])
{
    int i = 0, j = (int)strlen(s) - 1;
    while (i < j) {
        /* skip what is not a letter or a digit */
        while (i < j && !isalnum((unsigned char)s[i]))
            i++;
        while (i < j && !isalnum((unsigned char)s[j]))
            j--;
        if (tolower((unsigned char)s[i]) !=
            tolower((unsigned char)s[j]))
            return 0;
        i++;
        j--;
    }
    return 1;
}

int main(void)
{
    int r;
    r = is_palindrome("No lemon, no melon");
    printf("%d\n", r);
    r = is_palindrome("Not a palindrome");
    printf("%d\n", r);
    return 0;
}
```

</details>

```text id="lc125-out" output-of="palindrome.c"
1
0
```

<SeeLink src="verify/see/palindrome.c" output="lc125-out" label="Step through this in See" />

### Trace on our example {#lc125-trace}

Take `No lemon, no melon`. It has 18 characters, so `j` starts at 17. In step 1 the characters are `N` and `n`, which agree in small letters, and the indices move to 1 and 16. Step 2 compares `o` with `o`. The next character on the left is a space, so `i` skips it and reaches 3 for step 3, where `l` meets `l`. Steps 4 and 5 compare `e` with `e` and `m` with `m`. Now `j` points at a space, and it skips to 11. Step 6 compares `o` with `o` and step 7 compares `n` with `n`, after which `i` is 8 and `j` is 9. The comma at index 8 is skipped, so `i` becomes 9 and meets `j`. In step 8 both indices point at the same space, which trivially equals itself, and they cross: `i` is 10 and `j` is 8. The loop ends and the function returns 1.

The second phrase, `Not a palindrome`, needs a single step. The first character is `N`, the last is `e`, and `n` differs from `e`, so the function returns 0 at once.

<details><summary>Trace of the run</summary>

```text id="lc125-trace" output-of="palindrome_trace.c"
"No lemon, no melon"
start: i = 0, j = 17, n = 18
step 1: i = 0, j = 17, s[i] = 'N', s[j] = 'n', lower case 'n' and 'n' -> same, i = 1, j = 16
step 2: i = 1, j = 16, s[i] = 'o', s[j] = 'o', lower case 'o' and 'o' -> same, i = 2, j = 15
  s[2] = ' ' is not a letter or digit, i moves to 3
step 3: i = 3, j = 15, s[i] = 'l', s[j] = 'l', lower case 'l' and 'l' -> same, i = 4, j = 14
step 4: i = 4, j = 14, s[i] = 'e', s[j] = 'e', lower case 'e' and 'e' -> same, i = 5, j = 13
step 5: i = 5, j = 13, s[i] = 'm', s[j] = 'm', lower case 'm' and 'm' -> same, i = 6, j = 12
  s[12] = ' ' is not a letter or digit, j moves to 11
step 6: i = 6, j = 11, s[i] = 'o', s[j] = 'o', lower case 'o' and 'o' -> same, i = 7, j = 10
step 7: i = 7, j = 10, s[i] = 'n', s[j] = 'n', lower case 'n' and 'n' -> same, i = 8, j = 9
  s[8] = ',' is not a letter or digit, i moves to 9
step 8: i = 9, j = 9, s[i] = ' ', s[j] = ' ', lower case ' ' and ' ' -> same, i = 10, j = 8
stop: i = 10, j = 8 -> return 1
result 1

"Not a palindrome"
start: i = 0, j = 15, n = 16
step 1: i = 0, j = 15, s[i] = 'N', s[j] = 'e', lower case 'n' and 'e' -> different, return 0
result 0
```

</details>

### Cost and edge cases {#lc125-cost}

Every step moves `i` to the right or `j` to the left, and neither ever moves back. Together they make at most $n$ moves, so the time is $O(n)$, and the extra memory is $O(1)$. The brute force has the same time and needs $O(n)$ memory.

The edge cases need some thought. A phrase with nothing left after cleaning, such as an empty string or only punctuation, counts as a palindrome and the function returns 1. A single character also returns 1. Digits count as characters, so `12 21` is a palindrome and `1a2` is not. There is a trap with the phrase `0P`: if capital letters are made small by adding 32 to the character code, the digit 0 has code 48 and turns into 80, which is the code of `P`, and the two would wrongly look equal. The function `tolower` changes letters only, so `0P` correctly gives 0.

> [!NOTE] Interview corner
> **Say aloud:** "Two pointers from both ends skip the junk and compare in lower case. I do not build a cleaned copy, so it is $O(n)$ time and $O(1)$ space."
>
> **Follow-ups:** the version in which one character may be deleted, where a first mismatch makes you try skipping the left character and then the right one and test the rest; what the function returns for an empty phrase or one with only punctuation.
>
> **Classic mistakes:** leaving out the `i < j` guard on the skip loops, which runs off the end of the string; making letters small by adding 32, which breaks digits; passing a possibly negative `char` to `isalnum` without the cast.

<Quiz id="q3" />

## Push the zeros to the end {#lc283}

Practise it on LeetCode: 283. Move Zeroes.

An array `a` holds `n` integers. Move every 0 to the end of the array and keep the other values in the order in which they appeared, working in place. The array 0 3 0 5 8 0 2 becomes 3 5 8 2 0 0 0.

### Brute force {#lc283-brute}

Make repeated passes over the array. In each pass, swap every 0 with the non-zero value right after it, and stop after a pass that changes nothing. This works, but a value that has to pass many zeros moves one cell per pass. If an array starts with $n - 1$ zeros and ends with one non-zero value, that value needs about $n$ passes of about $n$ steps each. The cost is $\Theta(n^2)$, which is about 10 billion steps for $n = 100000$.

<details><summary>Brute force program</summary>

```c title="move_zeroes_brute.c"
#include <stdio.h>

/* Brute force: pass after pass, swap every zero with the value
   after it, until a whole pass changes nothing. About n * n steps. */
void move_zeroes_brute(int a[], int n)
{
    int i, t, changed = 1;
    while (changed) {
        changed = 0;
        for (i = 0; i + 1 < n; i++)
            if (a[i] == 0 && a[i + 1] != 0) {
                t = a[i];
                a[i] = a[i + 1];
                a[i + 1] = t;
                changed = 1;
            }
    }
}

int main(void)
{
    int a[] = {0, 3, 0, 5, 8, 0, 2};
    int i;
    move_zeroes_brute(a, 7);
    for (i = 0; i < 7; i++)
        printf("%d%c", a[i], i < 6 ? ' ' : '\n');
    return 0;
}
```

```text output-of="move_zeroes_brute.c"
3 5 8 2 0 0 0
```

</details>

### The key observation {#lc283-idea}

The non-zero values must come out in their original order, so read them from left to right with a pointer `r`. They must also pile up at the front, so write them from left to right with a second pointer `w`. The writer is never ahead of the reader.

The invariant says what the array looks like at any moment. The cells `a[0..w-1]` hold the non-zero values seen so far, in order. The cells `a[w..r-1]` are all zeros. The cells from `r` onwards have not been looked at. When `a[r]` is not zero, it belongs right after the kept values, at position `w`. That cell holds a zero, or `w` equals `r`, so swapping `a[r]` with `a[w]` puts the value in place and carries the zero to the right. After the swap `w` moves one step. The zeros are carried to the end by the swaps themselves, so there is no separate step to fill them in.

### The solution in C {#lc283-code}

The program is a single `for` loop over `r`. A zero at `a[r]` is left alone, since the reader simply walks past it. A non-zero value is swapped with `a[w]` and `w` grows by one. When the loop ends, `w` is the number of non-zero values.

```c title="move_zeroes.c"
#include <stdio.h>

/* Moves every zero of a[0..n-1] to the end. The other values keep
   their order. One pass, no extra array. */
void move_zeroes(int a[], int n)
{
    int w = 0, r, t;
    for (r = 0; r < n; r++)
        if (a[r] != 0) {
            /* a[w] is a zero, or w == r */
            t = a[r];
            a[r] = a[w];
            a[w] = t;
            w++;
        }
}

int main(void)
{
    int a[] = {0, 3, 0, 5, 8, 0, 2};
    int i;
    move_zeroes(a, 7);
    for (i = 0; i < 7; i++)
        printf("%d%c", a[i], i < 6 ? ' ' : '\n');
    return 0;
}
```

```text id="lc283-out" output-of="move_zeroes.c"
3 5 8 2 0 0 0
```

<SeeLink src="verify/see/move_zeroes.c" output="lc283-out" label="Step through this in See" />

### Trace on our example {#lc283-trace}

On 0 3 0 5 8 0 2 the writer starts at 0. At `r = 0` the value is 0 and nothing changes. At `r = 1` the value 3 is swapped with `a[0]`, giving 3 0 0 5 8 0 2, and `w` becomes 1. At `r = 2` there is another zero. At `r = 3` the value 5 swaps with `a[1]`, which holds a zero, and `w` becomes 2. At `r = 4` the value 8 swaps with `a[2]` and `w` becomes 3. At `r = 5` a zero is skipped. At `r = 6` the value 2 swaps with `a[3]`, and the array is 3 5 8 2 0 0 0 with `w` equal to 4. Four swaps happened, one for each non-zero value, and the order 3, 5, 8, 2 was kept.

<details><summary>Trace of the run</summary>

```text id="lc283-trace" output-of="move_zeroes_trace.c"
start: w = 0, a = 0 3 0 5 8 0 2
r = 0, a[r] = 0, w = 0: zero, leave it; a = 0 3 0 5 8 0 2
r = 1, a[r] = 3, w = 0: not zero, swap a[1] and a[0], w becomes 1; a = 3 0 0 5 8 0 2
r = 2, a[r] = 0, w = 1: zero, leave it; a = 3 0 0 5 8 0 2
r = 3, a[r] = 5, w = 1: not zero, swap a[3] and a[1], w becomes 2; a = 3 5 0 0 8 0 2
r = 4, a[r] = 8, w = 2: not zero, swap a[4] and a[2], w becomes 3; a = 3 5 8 0 0 0 2
r = 5, a[r] = 0, w = 3: zero, leave it; a = 3 5 8 0 0 0 2
r = 6, a[r] = 2, w = 3: not zero, swap a[6] and a[3], w becomes 4; a = 3 5 8 2 0 0 0
done: w = 4 nonzero values in front
```

</details>

### Cost and edge cases {#lc283-cost}

The reader visits every cell once and the writer moves only when the reader finds a non-zero value, so the time is $O(n)$ and the extra memory is $O(1)$. The brute force costs $O(n^2)$.

Edge cases: an empty array and an array with no zeros are handled without any special code. When there are no zeros, `w` equals `r` at every step, so every swap exchanges a cell with itself and the array does not change. An array of only zeros never swaps. Negative values are fine, since the values are compared only with 0 and moved, never added, so no overflow can occur. The array -1 0 -2 0 0 3 becomes -1 -2 3 0 0 0.

> [!NOTE] Interview corner
> **Say aloud:** "A reader `r` and a writer `w`. Every non-zero value is swapped to `a[w]`, the order of the others is kept, $O(n)$ time and $O(1)$ space."
>
> **Follow-ups:** reducing the number of writes by skipping the swap when `r` equals `w`; moving the zeros to the front, which is the same loop run from the right end; moving every copy of some other value, such as 7, to the end by changing the test.
>
> **Classic mistakes:** swapping when `a[r]` is 0, which mixes up the order of the other values; repeated bubbling passes, which are quadratic; copying with `a[w++] = a[r]` and forgetting to fill the rest of the array with zeros afterwards.

<Quiz id="q4" />

## Two ends or reader and writer {#two-shapes}

The three problems used two shapes of the same idea. Reversing and the palindrome test use pointers that start at the two ends and meet in the middle. The test and the work at each step involve a pair of positions that mirror each other, and skipping unwanted characters only means moving one pointer a few extra cells. Moving the zeros uses a reader and a writer that both go right. The kept part of the array grows behind the writer, and the reader decides what to keep.

In every case an invariant says what is already finished, each pointer moves in one direction only, and the total number of moves is at most about $n$. That is why all three solutions take $O(n)$ time and $O(1)$ extra space, while the brute forces either use a helper array or need about $n^2$ steps. A good way to practise is to change the programs: reverse only the vowels of a word, move every 7 to the end of an array, or decide whether a phrase becomes a palindrome after deleting one character.

<Quiz id="q5" />
