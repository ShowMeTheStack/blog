---
title: "Binary Search 4: Smallest Element of a Rotated Array and Rotated Search with Duplicates"
slug: "binary-search-problems-4"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two binary searches on a sorted list that has been rotated: finding the position of its smallest value in logarithmic time, and deciding whether a value is present when the list may contain repeats, where the worst case grows to linear time."
tags: [data-structures, algorithms, interview-problems, binary-search, c]
series: "Data Structures and Algorithms"
series_order: 18
teaches: [lc153-find-minimum-in-rotated-sorted-array, lc81-search-in-rotated-sorted-array-ii]
mentions: [binary-search, sorted-precondition, search-insert-position, binary-search-on-answer]
prerequisites: [binary-search, binary-search-problems-3]
merged_from: []
---

Binary search keeps a range of positions that must contain the answer, asks one question about the middle position, and throws away the half that cannot hold the answer. The [binary search chapter](/binary-search) introduced the [rotated array](/binary-search#rotated), a sorted list whose last $r$ values were moved to the front, where $r$ is unknown and $0 \le r < n$. Such a list climbs, drops once and climbs again. The [previous chapter](/binary-search-problems-3#lc33) searched for a key in a rotated list of distinct values by using one fact: at every middle position, one of the two halves is in order.

Two more rotated-list problems follow. The first asks for the position of the smallest value, which is also the number of places the list was rotated. The second asks whether a key is present when values may repeat. Repeats take away the fact that the previous chapter relied on in one special case, and the second problem is about handling that case.

## Smallest value in a rotated sorted list {#lc153}

Practise it on LeetCode: 153. Find Minimum in Rotated Sorted Array.

The array `a` holds $n \ge 1$ different integers. It was sorted in increasing order and then rotated by some unknown amount. Return the index of the smallest value. That index is also the number of places the list was rotated, because the smallest value started at index 0. Our example is

`22 27 35 41 48 2 8 13 17`

with $n = 9$. The list climbs to 48, drops to 2 and climbs again, so the smallest value is 2 at index 5, and the list was rotated by 5 places. As a small check, take `7 8 9 1 2 3` and find its smallest value before reading on; it is the 1 at index 3.

### Brute force {#lc153-brute}

Scan the whole list and remember the position of the smallest value seen so far. This makes $n - 1$ comparisons, so it takes $\Theta(n)$ time and $\Theta(1)$ extra space. It is correct for any list, which also shows its weakness: it ignores that the list consists of two sorted runs, and that structure should let us skip most of the list.

<details><summary>Brute force program</summary>

```c title="rot_min_brute.c"
#include <stdio.h>

int rot_min_brute(const int a[], int n)
{
    int i, best = 0;
    for (i = 1; i < n; i++)
        if (a[i] < a[best])
            best = i;
    return best;
}

int main(void)
{
    int a[] = {22, 27, 35, 41, 48, 2, 8, 13, 17};
    int k = rot_min_brute(a, 9);
    printf("smallest %d at index %d\n", a[k], k);
    return 0;
}
```

```text output-of="rot_min_brute.c"
smallest 2 at index 5
```

</details>

### The key observation {#lc153-idea}

We need a yes or no question about the middle position that tells us which half to keep. The smallest value is the first value after the drop. The useful question compares the middle value with the value at the right end of the current range, $a[\text{hi}]$.

- If $a[\text{mid}] > a[\text{hi}]$, the middle value is larger than the right end. In a list with distinct values and a single drop, that can only happen when mid lies in the first run and the drop sits somewhere between mid and hi. The smallest value is then to the right of mid, so we set `lo = mid + 1`.
- Otherwise $a[\text{mid}] < a[\text{hi}]$ (the values are distinct), so there is no drop between mid and hi and that stretch is in increasing order. The smallest value of the range is then at mid or to its left. Mid itself may be the answer, so we keep it and set `hi = mid`.

The invariant is that the smallest value always lies in positions lo to hi. Each step keeps it true and shrinks the range. When lo equals hi one position is left, and it holds the answer.

It matters that we compare with $a[\text{hi}]$ and not with $a[\text{lo}]$. The test $a[\text{mid}] > a[\text{lo}]$ is true for a list that was not rotated at all, where the answer is on the left, and it is also true when the drop lies to the right of mid, where the answer is on the right. One test with two opposite meanings cannot decide. The test against $a[\text{hi}]$ has a single meaning: when it is true, the drop lies to the right of mid.

### The solution in C {#lc153-code}

The function below follows the two cases directly. Because of `hi = mid`, the loop condition is `lo < hi`. With `lo <= hi` and `hi = mid`, a range of one position would set hi to itself and the loop would never end. With `lo < hi` the midpoint is always smaller than hi, so both updates shrink the range. The midpoint is written as `lo + (hi - lo) / 2`, which cannot overflow for any array size.

```c title="rot_min.c"
#include <stdio.h>

/* a holds n >= 1 distinct values: a sorted array that was
   rotated. Returns the index of the smallest value, which
   is also the number of places the array was rotated. */
int rot_min(const int a[], int n)
{
    int lo = 0, hi = n - 1, mid;
    while (lo < hi) {
        mid = lo + (hi - lo) / 2;
        if (a[mid] > a[hi])
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo;
}

int main(void)
{
    int a[] = {22, 27, 35, 41, 48, 2, 8, 13, 17};
    int k = rot_min(a, 9);
    printf("smallest %d at index %d\n", a[k], k);
    return 0;
}
```

```text id="lc153-out" output-of="rot_min.c"
smallest 2 at index 5
```

<SeeLink src="verify/see/rot_min.c" output="lc153-out" label="Step through this in See" />

### Trace on our example {#lc153-trace}

On our example the run has three steps. At the start lo is 0 and hi is 8, and the right end holds 17.

1. The midpoint is 4 and holds 48. Since 48 is larger than 17, the drop lies to the right of mid, so lo becomes 5. The range shrinks from 9 positions to 4.
2. Now lo is 5 and hi is 8. The midpoint is 6 and holds 8, which is not larger than the right end 17. So positions 6 to 8 are in order, and the smallest value is at 6 or to its left. The program sets hi to 6.
3. Now lo is 5 and hi is 6. The midpoint is 5 and holds 2, which is not larger than $a[6] = 8$. So hi becomes 5.

Now lo and hi are both 5, the loop stops, and the answer is the 2 at index 5. The range sizes were 9, 4, 2 and 1.

The same function does not work when values repeat, because the test cannot decide when $a[\text{mid}] = a[\text{hi}]$. The list `2 0 2 2 2` and the list `2 2 2 0 2` both have 2 at mid and at hi, yet the smallest value, 0, lies on opposite sides of mid. A safe move is to drop only the right end, `hi--`. That loses nothing, because the value at mid is equal to the dropped one and stays in the range. The second trace shows this version, `rot_min_dups`, on the list `2 2 2 0 1 2`, which returns the smallest value instead of its index. Its first step finds 2 at mid and 2 at hi, which are equal, so hi moves from 5 to 4. Its second step has 2 at mid and 1 at hi, so lo becomes 3. Its third step has 0 at mid and 1 at hi, so hi becomes 3, and the answer is 0.

<details><summary>Trace of the run</summary>

```text id="lc153-trace"
rot_min: start lo=0 hi=8
 step 1: lo=0 hi=8 mid=4 a[mid]=48 a[hi]=17, a[mid] > a[hi] is yes -> lo=5
 step 2: lo=5 hi=8 mid=6 a[mid]=8 a[hi]=17, a[mid] > a[hi] is no -> hi=6
 step 3: lo=5 hi=6 mid=5 a[mid]=2 a[hi]=8, a[mid] > a[hi] is no -> hi=5
 stop: lo=hi=5, smallest a[5]=2
rot_min_dups: start lo=0 hi=5
 step 1: lo=0 hi=5 mid=2 a[mid]=2 a[hi]=2 -> equal, hi=4
 step 2: lo=0 hi=4 mid=2 a[mid]=2 a[hi]=1 -> lo=3
 step 3: lo=3 hi=4 mid=3 a[mid]=0 a[hi]=1 -> hi=3
 stop: lo=hi=3, smallest 0
```

</details>

### Cost and edge cases {#lc153-cost}

**Complexity.** Each step keeps at most half of the range, rounded up, so the sizes shrink like 9, 5, 3, 2, 1 in the worst case. The number of steps is at most $\lceil \log_2 n \rceil$, which is 4 for $n = 9$; our run needed 3. For a million values the bound is 20 steps. Each step does a constant amount of work and the function keeps three integers, so the time is $\Theta(\log n)$ and the space is $\Theta(1)$. The variant for repeated values shrinks the range by only one position when $a[\text{mid}] = a[\text{hi}]$, so with a list in which all values are equal it takes $\Theta(n)$ steps.

Edge cases to check by hand:

- One value, such as `7`. Then lo equals hi at the start, the loop does not run and the answer is index 0.
- Two values. For `9 4` the answer is index 1, and for `4 9`, which is not rotated, it is index 0.
- A list that was not rotated, such as `1 2 3 4 5`. Every test sends hi leftwards and the answer is index 0, with no special case in the code.
- A rotation by $n - 1$, such as `2 3 4 5 6 7 1`. The answer is the last index, 6.
- Extreme values, such as `2147483647 -2147483648 0`. The code only compares values and never adds them, so there is no overflow, and the answer is index 1.

An empty list is excluded by the statement, because a smallest value must exist.

> [!NOTE] Interview corner
> **What to say aloud.** "I compare the middle with the right end. If the middle is larger, the drop is to its right, so `lo = mid + 1`. Otherwise the stretch from mid to hi is in order, the minimum is at mid or to its left, so `hi = mid`. I stop when lo equals hi. That is $O(\log n)$ time and $O(1)$ space. I use the right end, because comparing with the left end gives the same answer for two opposite situations."
>
> **Follow-ups.** What if values repeat? When $a[\text{mid}] = a[\text{hi}]$, do `hi--`; the worst case becomes $O(n)$. How many times was the list rotated? It is the returned index. Where is the largest value? One place before the smallest, wrapping to the last index when the smallest is at index 0; in our example the largest is 48 at index 4.
>
> **Classic mistakes.** Writing `hi = mid - 1`, which can discard the answer. Writing `while (lo <= hi)` together with `hi = mid`, which never ends. Comparing with `a[lo]`. Forgetting that the list may not be rotated at all.

> [!STRUX] Practice in Strux
> - [Search a rotated sorted array](strux:topic/binary-rotated) shows the drop as a vertical line; search for the smallest value of a preset and compare the index it reports with what `rot_min` returns, then try the preset with no rotation.
> - [Binary search](strux:topic/binary-search) runs the same halving on a list with no drop; compare how quickly its range shrinks with the three steps of our trace.

<Quiz id="q1" />

<Quiz id="q2" />

## Find a value in a rotated list that has repeats {#lc81}

Practise it on LeetCode: 81. Search in Rotated Sorted Array II.

A list of $n$ integers was sorted in increasing order, with repeats allowed, and then rotated: its last $r$ values were moved to the front, with $r$ unknown. Given a key, answer yes or no: is the key in the list? The answer is yes or no and not an index, because with repeated values an index is not unique. Our example is

`5 5 6 9 1 5 5 5 5`

with $n = 9$. It is the sorted list `1 5 5 5 5 5 5 6 9` with its last four values, `5 5 6 9`, moved to the front. The key 6 gives yes and the key 2 gives no. Work out the key 9 yourself before reading the trace section: it is present.

### Brute force {#lc81-brute}

Look at every value until the key is found or the list ends. That takes up to $n$ looks, which is $\Theta(n)$ time and $\Theta(1)$ extra space; for a list of 5000 values that is 5000 looks. The search from the previous chapter cannot be used unchanged. It decides which half is sorted with the test $a[\text{lo}] \le a[\text{mid}]$, and with repeated values that test can say the wrong thing.

<details><summary>Brute force program</summary>

```c title="rot_search_dups_brute.c"
#include <stdio.h>

/* Brute force: look at every value. n steps. */
int rot_search_dups_brute(const int a[], int n,
                          int key)
{
    int i;
    for (i = 0; i < n; i++)
        if (a[i] == key)
            return 1;
    return 0;
}

int main(void)
{
    int a[] = {5, 5, 6, 9, 1, 5, 5, 5, 5};
    int r;
    r = rot_search_dups_brute(a, 9, 6);
    printf("6: %s\n", r ? "yes" : "no");
    r = rot_search_dups_brute(a, 9, 2);
    printf("2: %s\n", r ? "yes" : "no");
    return 0;
}
```

```text output-of="rot_search_dups_brute.c"
6: yes
2: no
```

</details>

### The key observation {#lc81-idea}

The plan is the search from the previous chapter, with one extra case. At every middle position we ask which half is sorted, and then whether the key lies inside the range of that half. If it does we keep that half, otherwise we keep the other one.

The extra case is $a[\text{lo}] = a[\text{mid}] = a[\text{hi}]$. Take the lists `5 5 5 1 5` and `5 1 5 5 5`. In both, lo, mid and hi point at a 5, yet the 1 is in the left half of the first list and in the right half of the second. Nothing seen so far tells us on which side the drop lies. What we do know is that mid is not the key (it was tested first) and therefore neither are $a[\text{lo}]$ and $a[\text{hi}]$, since they have the same value. So we may drop both ends: `lo++` and `hi--`.

In every other situation the old argument holds. To see why, suppose the drop lay inside the left half, so that mid is in the second run. Every value of the second run is at most every value of the first run, so $a[\text{mid}] \le a[\text{hi}] \le a[\text{lo}]$. If also $a[\text{lo}] \le a[\text{mid}]$, all three values are equal, which is exactly the case we handle separately. So when the three values are not all equal, $a[\text{lo}] \le a[\text{mid}]$ means that the left half is sorted, and otherwise the right half is sorted.

The cost of the special case is that a step removes two positions instead of half of the range. Many repeats can therefore make the search slow, and we say so before an interviewer asks.

### The solution in C {#lc81-code}

The code tests the equality with the key first. Then it handles the case of three equal values. After that it picks the sorted half. If the left half is sorted, the key lies inside it when $a[\text{lo}] \le \text{key} < a[\text{mid}]$; the upper end is strict because $a[\text{mid}]$ is not the key. If the right half is sorted, the key lies inside it when $a[\text{mid}] < \text{key} \le a[\text{hi}]$. The loop uses the closed range `lo <= hi`, and an empty range means the key is absent. The first listing shows the function and the second shows the full program.

```c id="lc81-core"
int rot_search_dups(const int a[], int n, int key)
{
    int lo = 0, hi = n - 1, mid;
    while (lo <= hi) {
        mid = lo + (hi - lo) / 2;
        if (a[mid] == key)
            return 1;
        if (a[lo] == a[mid] && a[mid] == a[hi]) {
            lo++; hi--;
        } else if (a[lo] <= a[mid]) {
            if (a[lo] <= key && key < a[mid])
                hi = mid - 1;
            else
                lo = mid + 1;
        } else {                /* mid..hi sorted */
            if (a[mid] < key && key <= a[hi])
                lo = mid + 1;
            else
                hi = mid - 1;
        }
    }
    return 0;
}
```

<details><summary>Full program</summary>

```c title="rot_search_dups.c"
#include <stdio.h>

/* a is a sorted array that was rotated (its last r values moved
   to the front); values MAY repeat. Returns 1 if key is in a,
   else 0. When a[lo], a[mid] and a[hi] are all equal we cannot
   tell which half is sorted, so both ends shrink by one. */
int rot_search_dups(const int a[], int n, int key)
{
    int lo = 0, hi = n - 1, mid;
    while (lo <= hi) {
        mid = lo + (hi - lo) / 2;
        if (a[mid] == key)
            return 1;
        if (a[lo] == a[mid] && a[mid] == a[hi]) {
            lo++; hi--;
        } else if (a[lo] <= a[mid]) {
            if (a[lo] <= key && key < a[mid])
                hi = mid - 1;
            else
                lo = mid + 1;
        } else {                /* mid..hi sorted */
            if (a[mid] < key && key <= a[hi])
                lo = mid + 1;
            else
                hi = mid - 1;
        }
    }
    return 0;
}

int main(void)
{
    int a[] = {5, 5, 6, 9, 1, 5, 5, 5, 5};
    int r;
    r = rot_search_dups(a, 9, 6);
    printf("6: %s\n", r ? "yes" : "no");
    r = rot_search_dups(a, 9, 2);
    printf("2: %s\n", r ? "yes" : "no");
    return 0;
}
```

</details>

```text id="lc81-out" output-of="rot_search_dups.c"
6: yes
2: no
```

<SeeLink src="verify/see/rot_search_dups.c" output="lc81-out" label="Step through this in See" />

### Trace on our example {#lc81-trace}

For the key 6 the run takes three steps.

1. With lo 0 and hi 8, the midpoint is 4. The values at lo, mid and hi are 5, 1 and 5. They are not all equal, and $a[\text{lo}] > a[\text{mid}]$, so the right half from mid to hi is sorted. The key must lie in the range from 1 (exclusive) to 5 (inclusive), and 6 does not, so hi becomes 3.
2. With lo 0 and hi 3, the midpoint is 1 and the values are 5, 5 and 9. The left half is sorted, but the range from 5 (inclusive) to 5 (exclusive) is empty, so the key cannot be there and lo becomes 2.
3. With lo 2 and hi 3, the midpoint is 2 and holds 6, which equals the key, so the answer is yes.

For the key 2 the first step is the same, but now 2 does lie between 1 and 5, so lo becomes 5. Then lo is 5 and hi is 8, and the values at lo, mid and hi (the midpoint is 6) are 5, 5 and 5. They are all equal, so both ends move and lo becomes 6 and hi becomes 7. The next step has again three 5s, so lo becomes 7 and hi becomes 6. The range is empty and the answer is no, after three steps. The key 9 takes four steps and ends with a hit at index 3.

The worst case is a list of eight 5s with a key that is absent, such as 3. The three values are equal at every step, the range loses two positions per step, and the loop runs 4 times before lo passes hi.

<details><summary>Trace of the run</summary>

```text id="lc81-trace"
rot_search_dups(key 6): start lo=0 hi=8
 step 1: lo=0 hi=8 mid=4 a[lo]=5 a[mid]=1 a[hi]=5, mid..hi sorted, key in (1,5] is no -> hi=3
 step 2: lo=0 hi=3 mid=1 a[lo]=5 a[mid]=5 a[hi]=9, lo..mid sorted, key in [5,5) is no -> lo=2
 step 3: lo=2 hi=3 mid=2 a[lo]=6 a[mid]=6 a[hi]=9 -> a[mid] == key, return 1
rot_search_dups(key 2): start lo=0 hi=8
 step 1: lo=0 hi=8 mid=4 a[lo]=5 a[mid]=1 a[hi]=5, mid..hi sorted, key in (1,5] is yes -> lo=5
 step 2: lo=5 hi=8 mid=6 a[lo]=5 a[mid]=5 a[hi]=5, all three equal -> lo=6 hi=7
 step 3: lo=6 hi=7 mid=6 a[lo]=5 a[mid]=5 a[hi]=5, all three equal -> lo=7 hi=6
 stop: lo=7 > hi=6, return 0 (3 steps)
rot_search_dups(key 9): start lo=0 hi=8
 step 1: lo=0 hi=8 mid=4 a[lo]=5 a[mid]=1 a[hi]=5, mid..hi sorted, key in (1,5] is no -> hi=3
 step 2: lo=0 hi=3 mid=1 a[lo]=5 a[mid]=5 a[hi]=9, lo..mid sorted, key in [5,5) is no -> lo=2
 step 3: lo=2 hi=3 mid=2 a[lo]=6 a[mid]=6 a[hi]=9, lo..mid sorted, key in [6,6) is no -> lo=3
 step 4: lo=3 hi=3 mid=3 a[lo]=9 a[mid]=9 a[hi]=9 -> a[mid] == key, return 1
rot_search_dups(key 3): start lo=0 hi=7
 step 1: lo=0 hi=7 mid=3 a[lo]=5 a[mid]=5 a[hi]=5, all three equal -> lo=1 hi=6
 step 2: lo=1 hi=6 mid=3 a[lo]=5 a[mid]=5 a[hi]=5, all three equal -> lo=2 hi=5
 step 3: lo=2 hi=5 mid=3 a[lo]=5 a[mid]=5 a[hi]=5, all three equal -> lo=3 hi=4
 step 4: lo=3 hi=4 mid=3 a[lo]=5 a[mid]=5 a[hi]=5, all three equal -> lo=4 hi=3
 stop: lo=4 > hi=3, return 0 (4 steps)
trace matches the real functions: yes
```

</details>

### Cost and edge cases {#lc81-cost}

**Complexity.** A step in which the three values are not all equal keeps about half of the range, so there are at most about $\log_2 n$ of those. A step with three equal values removes two positions, so there are at most $n/2$ of those. When values are distinct, or nearly so, the equal case rarely happens and the time is $O(\log n)$. In the worst case, a list in which all values are equal and the key is absent, the time is $\Theta(n)$. In our example of eight 5s the loop makes $n/2 = 4$ steps. The space is $\Theta(1)$.

This linear worst case cannot be avoided. Take a list of 5s that holds a single 1, such as `5 5 5 5 1 5 5 5`, and search for 1. Wherever the 1 is placed, the list is still a rotated sorted list. A search that skips a position cannot know whether the 1 is hiding there, so every correct search must look at almost every position.

Edge cases:

- An empty list. Then hi is $-1$, the loop does not run and the answer is no.
- One value. The answer is yes if it equals the key and no otherwise.
- All values equal. If the key matches, the first test `a[mid] == key` answers at once. If it differs, we get the linear case above.
- Repeats around the drop, such as `1 0 1 1 1` and `1 1 1 0 1`, both with the key 0. Lo, mid and hi all hold 1 in each, but the 0 is on a different side. The equal case handles both.
- Two values, such as `3 1` and `1 3`. The comparison $a[\text{lo}] \le a[\text{mid}]$ must keep the equals sign, because lo and mid can be the same position.
- Extreme values. The code only compares values, so the smallest and largest int cause no overflow.

> [!NOTE] Interview corner
> **What to say aloud.** "This is the rotated search with one extra case. When $a[\text{lo}]$, $a[\text{mid}]$ and $a[\text{hi}]$ are all equal, I cannot tell which half is sorted, so I drop both ends. Otherwise one half is sorted and I test the key against its range. With few repeats this is $O(\log n)$ and in the worst case it is $O(n)$. I return yes or no, because an index is not unique when values repeat."
>
> **Follow-ups.** Why not shrink only one end? That is correct too, and the worst case is still linear. Can it be $O(\log n)$ in every case? No, because of the single 1 hidden among 5s. What is the smallest value of such a list? That is the repeated-values version of the first problem, where we do `hi--` on equal values. How to return an index? Return `mid` instead of 1 and -1 instead of 0, and say that it is the index of some copy of the key.
>
> **Classic mistakes.** Using the distinct-values code unchanged, which treats the three-equal case as a sorted left half and can throw away the half that holds the key. Writing `<` instead of `<=` in the test of the left half. Testing `a[mid] == key` after the shrinking, which can lose the key. Claiming that the worst case is $O(\log n)$.

<Quiz id="q3" />

<Quiz id="q4" />

## What decides the half to keep {#decide}

Both problems rely on the same picture: a rotated list is two sorted runs, so a single comparison at the middle can tell where the drop is, and the answer lies on one definite side. In the first problem the comparison of $a[\text{mid}]$ with $a[\text{hi}]$ decides in every step, so the search takes about $\log_2 n$ steps. In the second problem the comparisons decide in every step except one, the three equal values, and that step costs a linear worst case. A good habit with any binary search is to look for the inputs on which the question has no clear answer, and to ask how the code should behave there.

A last exercise: change `rot_min` so that it returns the largest value, and run it by hand on `22 27 35 41 48 2 8 13 17`. Then run `rot_search_dups` by hand on `1 0 1 1 1` with the key 0, and on `3 1 1 1 1 1` with the key 3, and write down which branch is taken at each step.

<Quiz id="q5" />
