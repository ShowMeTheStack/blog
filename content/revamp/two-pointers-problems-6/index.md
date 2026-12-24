---
title: "Two Pointers, Round 2, 6: Triplets Summing to Zero and Triplet Closest to a Target"
slug: "two-pointers-problems-6"
date: "2026-12-24"
updated: "2026-12-24"
description: "Find every set of three numbers that sum to zero, and the three-number sum closest to a target, using a sorted array and two pointers. Each problem has a brute force, the key observation, a trace and the interview points."
tags: [data-structures, algorithms, interview-problems, two-pointers, c]
series: "Data Structures and Algorithms"
series_order: 198
teaches: [lc15-3sum, lc16-3sum-closest]
mentions: [two-sum-sorted, three-sum]
prerequisites: [array-problem-patterns, two-pointers-problems-5]
merged_from: []
---

Two pointers on a sorted array means that one index starts at each end, or two indices walk in the same direction, and every comparison lets one of them move for good. The [theory chapter](/array-problem-patterns#two-sum-sorted) shows it on the pair with a target sum: when the two ends add up to less than the target the left end is useless, and when they add up to more the right end is useless. Round 1 of this group used the pattern for the easier tasks, such as reversing in place, checking a palindrome that ignores punctuation, moving zeros to the end, removing repeats, squaring a sorted array in order, merging sorted arrays and intersecting two arrays. Round 2 starts here and goes from pairs to triples.

The first problem lists every set of three numbers that sum to zero. The second finds the sum of three numbers that lies closest to a given target. Both fix one number and run the pair search on the rest, a shape the theory chapter already met in its section on [three numbers that sum to zero](/array-problem-patterns#three-sum).

## How to recognise this pattern {#recognise}

Several signals point to two pointers. None of them is a proof, but two or three together make the pattern the first thing to try.

- The array is sorted, or sorting it does no harm because the question is about values and not about original positions.
- The question asks about a pair or a triple and some quantity of it: a sum, a difference, a best value.
- Comparing the current quantity with the target tells which end of the range is useless. That is what lets a pointer move without losing any answer.
- The question asks for the sum closest to a target and not only an exact one. The same moves apply, together with a variable that remembers the best sum so far.
- A running time better than quadratic, or constant extra memory, is wanted.

Two situations look similar and need other tools. When the array is unsorted and the answer must report original positions, a hash map is the usual choice, because sorting would lose the positions. When the question is about a run of adjacent elements, a sliding window fits better.

## Every triple that sums to zero {#lc15}

Practise it on LeetCode: 15. 3Sum.

Given $n$ integers in any order, list every set of three values, taken from three different positions, whose sum is 0. The order inside a set does not matter, and each set of values is listed once, even when it can be formed from several choices of positions.

Take a = {2, -1, 0, -4, 5, -1, -4, -4}, so $n = 8$. The value -4 appears three times and -1 appears twice. Two sets of values sum to zero: (-4, -1, 5) and (-1, -1, 2). The first one can be formed from three different positions of -4 and two of -1, but it is one set and is listed once.

### Brute force {#lc15-brute}

The direct method tries every choice of three positions $i < j < k$, keeps those with sum 0, sorts the three values so that equal sets look equal, and adds the set to the answer list when it is not there yet. An array of $n$ elements has $n(n-1)(n-2)/6$ choices of three positions. For our 8 elements that is 56. For $n = 3000$ it is about 4.5 billion, and each hit also searches the list of sets found so far. The time is $\Theta(n^3)$ and the duplicate check adds to it.

<details><summary>Brute force program</summary>

```c title="zero_triples_brute.c"
#include <stdio.h>

/* Brute force: tries every i < j < k, sorts the three values, and
   keeps the triple if it is not in out already. Returns the count. */
int zero_triples_brute(const int a[], int n, int out[][3])
{
    int i, j, k, m, t, cnt = 0;
    for (i = 0; i < n; i++)
        for (j = i + 1; j < n; j++)
            for (k = j + 1; k < n; k++) {
                int v[3], x, y;
                if (a[i] + a[j] + a[k] != 0)
                    continue;
                v[0] = a[i];
                v[1] = a[j];
                v[2] = a[k];
                for (x = 0; x < 2; x++)
                    for (y = 0; y < 2 - x; y++)
                        if (v[y] > v[y + 1]) {
                            t = v[y];
                            v[y] = v[y + 1];
                            v[y + 1] = t;
                        }
                for (m = 0; m < cnt; m++)
                    if (out[m][0] == v[0] && out[m][1] == v[1] && out[m][2] == v[2])
                        break;
                if (m == cnt) {
                    out[cnt][0] = v[0];
                    out[cnt][1] = v[1];
                    out[cnt][2] = v[2];
                    cnt++;
                }
            }
    return cnt;
}

int main(void)
{
    int a[] = {2, -1, 0, -4, 5, -1, -4, -4};
    int out[64][3];
    int k = zero_triples_brute(a, 8, out), t;
    for (t = 0; t < k; t++)
        printf("%d %d %d\n", out[t][0], out[t][1], out[t][2]);
    printf("%d triples\n", k);
    return 0;
}
```

```text output-of="zero_triples_brute.c"
-1 -1 2
-4 -1 5
2 triples
```

</details>

### The key observation {#lc15-idea}

Sort the array. Now fix the smallest element of a triple at position $i$. The other two elements lie to its right, and they must add up to $-a[i]$. Finding two numbers with a given sum in a sorted range is the pair search from the theory chapter: one pointer lo at the left end of the range, one pointer hi at the right end, and a comparison of the current sum with the goal. A sum that is too small makes a[lo] useless, because even its largest possible partner a[hi] falls short. A sum that is too large makes a[hi] useless for the mirror reason. So each fixed $i$ costs one pass over the part of the array after $i$, and the whole search costs $n$ passes instead of $n^2$ pairs.

Duplicates need two rules, and both rest on the order.

- If a[i] equals a[i - 1], skip this $i$. Every triple that starts with this value and uses positions after $i$ was already available when the loop stood on $i - 1$, because that pair search covered everything to the right of $i - 1$, including position $i$. Starting again would list the same sets a second time.
- After a match, move lo forward past every copy of the value just used. Once lo stands on a new value, the partner needed for the zero sum is a different value too, so a copy of the old a[hi] can no longer complete a triple, and the ordinary moves step over it. Only lo needs the extra skip.

Together the two rules list each set once without any structure for remembering which sets exist.

### The solution in C {#lc15-code}

The function sorts the array with qsort, using a comparison that returns -1, 0 or 1 and so cannot overflow the way a plain subtraction can. The loop condition $i + 2 < n$ stops $i$ when fewer than two elements remain to its right. Inside it, lo starts just after $i$ and hi at the last element, and the skip rule for $i$ comes first. The first block holds this setup.

```c id="lc15-core"
/* Sorts a, then stores every triple of values with sum 0 once
   in out[k][0..2], smallest first. Returns the number found. */
int zero_triples(int a[], int n, int out[][3])
{
    int i, k = 0;
    qsort(a, n, sizeof a[0], cmp_int);
    for (i = 0; i + 2 < n; i++) {
        int lo = i + 1, hi = n - 1;
        if (i > 0 && a[i] == a[i - 1])
            continue;
```

The pair search follows. While lo is left of hi it forms the sum s. A negative sum moves lo right and a positive sum moves hi left. On a zero sum the triple is stored, both pointers move inward by one, and lo then skips the copies of the value it just used. The helper put writes three values into one output row, and the function returns how many sets were stored. The second block holds this part.

```c id="lc15-core2"
        while (lo < hi) {
            int s = a[i] + a[lo] + a[hi];
            if (s < 0)
                lo++;
            else if (s > 0)
                hi--;
            else {
                put(out[k++], a[i], a[lo], a[hi]);
                lo++;
                hi--;
                while (lo < hi && a[lo] == a[lo - 1])
                    lo++;
            }
        }
    }
    return k;
}
```

<details><summary>Full program</summary>

```c title="zero_triples.c"
#include <stdio.h>
#include <stdlib.h>

static int cmp_int(const void *x, const void *y)
{
    int u = *(const int *)x, v = *(const int *)y;
    return (u > v) - (u < v);
}

static void put(int t[3], int x, int y, int z)
{
    t[0] = x;
    t[1] = y;
    t[2] = z;
}

/* Sorts a, then stores every triple of values with sum 0 once
   in out[k][0..2], smallest first. Returns the number found. */
int zero_triples(int a[], int n, int out[][3])
{
    int i, k = 0;
    qsort(a, n, sizeof a[0], cmp_int);
    for (i = 0; i + 2 < n; i++) {
        int lo = i + 1, hi = n - 1;
        if (i > 0 && a[i] == a[i - 1])
            continue;
        while (lo < hi) {
            int s = a[i] + a[lo] + a[hi];
            if (s < 0)
                lo++;
            else if (s > 0)
                hi--;
            else {
                put(out[k++], a[i], a[lo], a[hi]);
                lo++;
                hi--;
                while (lo < hi && a[lo] == a[lo - 1])
                    lo++;
            }
        }
    }
    return k;
}

int main(void)
{
    int a[] = {2, -1, 0, -4, 5, -1, -4, -4};
    int out[64][3];
    int k = zero_triples(a, 8, out), t;
    for (t = 0; t < k; t++)
        printf("%d %d %d\n", out[t][0], out[t][1], out[t][2]);
    printf("%d triples\n", k);
    return 0;
}
```

</details>

```text id="lc15-out" output-of="zero_triples.c"
-4 -1 5
-1 -1 2
2 triples
```

<SeeLink src="verify/see/zero_triples.c" output="lc15-out" label="Step through this in See" />

### Trace on our example {#lc15-trace}

After sorting, the array reads -4 -4 -4 -1 -1 0 2 5 at positions 0 to 7. The search runs as follows.

- $i = 0$, a[i] = -4. With lo at position 1 and hi at 7 the sum is -4 - 4 + 5 = -3, which is negative, so lo moves to 2. The sum is -3 again, so lo moves to 3. Now -4 - 1 + 5 = 0, a match, and the set (-4, -1, 5) is stored. The pointers move to 4 and 6, and since a[4] is -1, equal to the value just used, lo skips ahead to 5. The sum -4 + 0 + 2 = -2 is negative, lo moves to 6, and the pointers meet.
- $i = 1$ and $i = 2$. In both cases a[i] equals the previous element, -4, so the loop skips them.
- $i = 3$, a[i] = -1. With lo at 4 and hi at 7 the sum is -1 - 1 + 5 = 3, which is positive, so hi moves to 6. Then -1 - 1 + 2 = 0 is a match, and the set (-1, -1, 2) is stored. Both pointers move to 5 and the search ends.
- $i = 4$. The value -1 equals its predecessor, so it is skipped.
- $i = 5$, a[i] = 0. With lo at 6 and hi at 7 the sum is 0 + 2 + 5 = 7, positive, so hi moves to 6 and the pointers meet.
- $i = 6$. Only one element remains to its right, so the condition $i + 2 < n$ fails and the loop ends.

The function returns 2, in agreement with the output above. The set (-4, -1, 5) appeared once even though three positions hold -4.

### Cost and edge cases {#lc15-cost}

Sorting costs $\Theta(n \log n)$. For a fixed $i$ the gap hi - lo starts at $n - i - 2$ and shrinks by one in every round of the pair search, so there are at most $n - i - 2$ rounds. Adding over $i$ gives fewer than $n^2/2$ rounds, so the pair searches cost $\Theta(n^2)$ and dominate the sort. For $n = 3000$ that is about 4.5 million rounds against 4.5 billion triples in the brute force. The extra memory is $\Theta(1)$ besides the sort and the output rows.

Cases worth checking by hand:

- All zeros, as in 0 0 0 0: one set (0, 0, 0). The first $i$ finds it, and the other values of $i$ are skipped.
- Exactly three values, such as 1 2 -3: after sorting the single triple is (-3, 1, 2).
- Repeated values, as in -2 -2 4 4 0 0: the set (-2, -2, 4) is stored once.
- All positive values, such as 5 6 7: no set, since a sum of positive values is positive.
- Fewer than three values, as in -1 0, or an empty array: the loop condition is false at once and the function returns 0.
- Overflow: the sum of three values near the limit of int can overflow. With values up to a hundred thousand, as in our tests, it fits. For larger values compute the sum in a wider type such as long long.

The output array must have room for every set. A caller that does not know the count in advance needs a growing array.

> [!NOTE] Interview corner
> **What to say aloud.** "I sort the array. For each position $i$ I look for two values to its right that sum to $-a[i]$, using one pointer at each end of that range. A sum below zero moves the left pointer, a sum above zero moves the right one. To avoid duplicate sets I skip an $i$ whose value equals the previous one, and after a match I skip the copies of the left value. Sorting is $O(n \log n)$ and the searches are $O(n^2)$, with $O(1)$ extra space."
>
> **Follow-ups.** The sum closest to a target: the same loop with a best sum kept (the second problem of this chapter). Four numbers: fix two values and search a pair, which gives $O(n^3)$. Stopping early: once a[i] is positive no triple starting there can sum to zero, so the loop can end. Why sort at all: a hash set gives the same quadratic time but makes the duplicate handling harder.
>
> **Classic mistakes.** Forgetting the skip for $i$ and listing sets twice. Skipping copies before the match is stored, which loses a set such as (0, 0, 0). Skipping both lo and hi in a way that moves past the end. Using a loop bound that lets $i$ reach the last two positions.

<Quiz id="q1" />

<Quiz id="q2" />

<Quiz id="q3" />

## The triple sum nearest the target {#lc16}

Practise it on LeetCode: 16. 3Sum Closest.

Given at least three integers in any order and a target, choose three elements from three different positions and report the sum that is closest to the target. When two sums are equally close, either may be reported.

Take a = {2, 7, -1, 5, -6} and target 9. No triple sums to 9. The sum 8 = 2 + 7 + (-1) is at distance 1, the sum 11 = 7 + (-1) + 5 is at distance 2 and the sum 6 is at distance 3, so the answer is 8.

### Brute force {#lc16-brute}

The direct method forms the sum of every choice of three positions and keeps the one with the smallest distance to the target. There are $n(n-1)(n-2)/6$ such choices, which is 10 for our 5 elements and 20708500 for $n = 500$. The time is $\Theta(n^3)$.

<details><summary>Brute force program</summary>

```c title="closest_sum_brute.c"
#include <stdio.h>

static int dist(int s, int target)
{
    return s > target ? s - target : target - s;
}

/* Brute force: every triple i < j < k. n >= 3. */
int closest_sum_brute(const int a[], int n,
                      int target)
{
    int i, j, k, best = a[0] + a[1] + a[2];
    for (i = 0; i < n; i++)
        for (j = i + 1; j < n; j++)
            for (k = j + 1; k < n; k++) {
                int s = a[i] + a[j] + a[k];
                if (dist(s, target) < dist(best, target))
                    best = s;
            }
    return best;
}

int main(void)
{
    int a[] = {2, 7, -1, 5, -6};
    printf("closest sum = %d\n", closest_sum_brute(a, 5, 9));
    return 0;
}
```

```text output-of="closest_sum_brute.c"
closest sum = 8
```

</details>

### The key observation {#lc16-idea}

Sort the array and fix a[i] as the smallest element, exactly as in the previous problem. For the part to its right, run the same two pointers, with one change: a sum that misses the target does not end the search. Every sum s is compared with the best sum so far by its distance to the target, and the better one is kept.

The pointers still move correctly. Suppose s is below the target. Pairing a[lo] with any partner at or left of hi gives a sum no larger than s, so it is at least as far below the target as s, and s has already been recorded. So a[lo] cannot give anything better and lo moves right. When s is above the target, the mirror argument lets hi move left. When s equals the target nothing can be closer, and the function returns at once.

### The solution in C {#lc16-code}

The variable best starts as the sum of the first three sorted elements. That value is a real triple sum, so it is a legal answer if nothing better turns up. Starting from 0 would be wrong, because 0 may not be the sum of any triple, and starting from the largest int would risk overflow in the distance. The helper dist returns the absolute difference of two values. The loop then keeps the pair search for each $i$ and updates best whenever a sum is closer.

```c id="lc16-core"
/* n >= 3. Sorts a, then returns the sum of 3 elements
   (at different positions) closest to target. */
int closest_sum(int a[], int n, int target)
{
    int i, best;
    qsort(a, n, sizeof a[0], cmp_int);
    best = a[0] + a[1] + a[2];
    for (i = 0; i + 2 < n; i++) {
        int lo = i + 1, hi = n - 1;
        while (lo < hi) {
            int s = a[i] + a[lo] + a[hi];
            if (dist(s, target) < dist(best, target))
                best = s;
            if (s == target)
                return s;
            if (s < target)
                lo++;
            else
                hi--;
        }
    }
    return best;
}
```

<details><summary>Full program</summary>

```c title="closest_sum.c"
#include <stdio.h>
#include <stdlib.h>

static int cmp_int(const void *x, const void *y)
{
    int u = *(const int *)x, v = *(const int *)y;
    return (u > v) - (u < v);
}

static int dist(int s, int target)
{
    return s > target ? s - target : target - s;
}

/* n >= 3. Sorts a, then returns the sum of 3 elements
   (at different positions) closest to target. */
int closest_sum(int a[], int n, int target)
{
    int i, best;
    qsort(a, n, sizeof a[0], cmp_int);
    best = a[0] + a[1] + a[2];
    for (i = 0; i + 2 < n; i++) {
        int lo = i + 1, hi = n - 1;
        while (lo < hi) {
            int s = a[i] + a[lo] + a[hi];
            if (dist(s, target) < dist(best, target))
                best = s;
            if (s == target)
                return s;
            if (s < target)
                lo++;
            else
                hi--;
        }
    }
    return best;
}

int main(void)
{
    int a[] = {2, 7, -1, 5, -6};
    printf("closest sum = %d\n", closest_sum(a, 5, 9));
    return 0;
}
```

</details>

```text id="lc16-out" output-of="closest_sum.c"
closest sum = 8
```

<SeeLink src="verify/see/closest_sum.c" output="lc16-out" label="Step through this in See" />

### Trace on our example {#lc16-trace}

The trace shows one row for each sum that is examined. The sorted array is -6 -1 2 5 7, the target is 9, and best starts at -5, the sum of the three smallest values, at distance 14.

- Steps 1 to 3 have $i = 0$, so a[i] is -6, and hi stays at position 4, where a[hi] is 7. The sums are 0, 3 and 6, all below 9, so lo moves right each time. Each sum is closer than the previous best, so best becomes 0, then 3, then 6. When lo reaches hi the search for this $i$ ends.
- Step 4 has $i = 1$, a[i] = -1, lo at 2 and hi at 4. The sum is -1 + 2 + 7 = 8, at distance 1. It becomes the best, and since 8 is below 9, lo moves right.
- Step 5 has lo at 3. The sum is -1 + 5 + 7 = 11, at distance 2. That is worse than the best at distance 1, so best stays 8. The sum is above 9, so hi moves left, meets lo, and the search for this $i$ ends.
- Step 6 has $i = 2$, a[i] = 2, lo at 3 and hi at 4. The sum 2 + 5 + 7 = 14 is at distance 5, which does not improve on the best. It is above 9, so hi moves left and the search ends.

The next value of $i$ would be 3, but then fewer than two elements lie to its right, so the loop stops with best equal to 8. Only 6 sums were examined, out of the 10 triples in the brute force.

<details><summary>Trace of the run</summary>

```text id="lc16-trace" output-of="trace_closest_sum.c"
sorted: -6 -1 2 5 7   target 9
start: best = -5 (distance 14)
step  i lo hi   a[i] a[lo] a[hi]   s  dist  best  action
   1  0  1  4     -6    -1     7    0     9     0  lo++
   2  0  2  4     -6     2     7    3     6     3  lo++
   3  0  3  4     -6     5     7    6     3     6  lo++
   4  1  2  4     -1     2     7    8     1     8  lo++
   5  1  3  4     -1     5     7   11     2     8  hi--
   6  2  3  4      2     5     7   14     5     8  hi--
answer 8
```

</details>

### Cost and edge cases {#lc16-cost}

Sorting costs $\Theta(n \log n)$. As in the previous problem the pair search for a fixed $i$ shrinks the gap by one in each round and starts with a gap of $n - i - 2$, so the rounds add up to at most $(n-1)(n-2)/2$. For $n = 500$ that is at most 124251 rounds against 20708500 triples. The time is $\Theta(n^2)$ and the extra memory is $\Theta(1)$ besides the sort.

Cases worth checking by hand:

- Exactly three values, such as 1 2 3: there is only one triple. Its sum 6 is the answer for every target, for instance 100 or -100.
- All values equal, as in -4 -4 -4 -4: every triple sums to -12.
- An exact hit, as in 0 0 0 with target 0: the function returns 0 at once.
- A small mixed case: for -1 2 1 -4 and target 1 the sum 2 is the closest.
- Fewer than three values is not a valid input, and the function assumes at least three.
- Duplicates need no skipping here, unlike in the previous problem, because the answer is one number and listing a sum twice does no harm.
- Overflow: three values near $10^9$ overflow an int. Use a wider type such as long long for the sums and the distances when the values are large.

> [!NOTE] Interview corner
> **What to say aloud.** "I sort the array, fix the smallest element a[i], and run two pointers on the rest. At each step I compute the sum, update the best sum if its distance to the target is smaller, and move lo if the sum is below the target or hi if it is above. A sum equal to the target is returned at once. The best sum starts as a real triple sum. Sorting is $O(n \log n)$ and the searches are $O(n^2)$ in all, with $O(1)$ extra space."
>
> **Follow-ups.** Four numbers: fix two and run the pair search, which gives $O(n^3)$. Return the three values as well: store the positions or values together with best. Count the triples with a sum below a target: when the sum is below it, every position between lo and hi works as a partner for a[lo]. Duplicates: no skipping is needed because the answer is a single number.
>
> **Classic mistakes.** Starting best at 0 or at a huge constant. Comparing sums with the target by sign instead of by distance. Moving lo and hi after a better sum without checking which side of the target it lies on. Overflow in the sum or in the distance for large values.

<Quiz id="q4" />

<Quiz id="q5" />

## What both problems share {#summary}

Both problems sort the array, fix one value and run the pair search on the part to its right. The pair search is correct because each comparison with the goal shows that one of the two ends can never help. For the zero-sum triples a match is stored and the copies of used values are skipped, so each set appears once without any extra memory. For the closest sum a miss does not end the search; the best sum so far is kept, and an exact hit ends it early. Both run in $\Theta(n^2)$ time against $\Theta(n^3)$ for trying every triple.
