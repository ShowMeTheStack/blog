---
title: "Practice Roadmap: Essential LeetCode Problems by Pattern"
slug: "125-essential-problems-from-leetcode"
date: "2025-10-22T07:00:12.561Z"
updated: "2026-12-14"
description: "A practice list of 162 LeetCode problems grouped by the technique that solves them, each linked to the chapter that teaches it, with a guide to recognising patterns, a study plan and a way to check your progress."
tags: [dsa, leetcode, interview-preparation, problem-solving, data-structures, algorithms, practice]
series: "Data Structures and Algorithms"
series_order: 51
teaches: [problem-solving-roadmap, pattern-recognition-by-technique, interview-practice-plan, self-assessment]
mentions: [two-pointers, sliding-window-fixed, sliding-window-variable, binary-search, binary-search-on-answer, prefix-sums, subarray-sum-equals-k-with-hashmap, kadane-maximum-subarray, frequency-counting, floyd-cycle-detection, next-greater-element-monotonic-stack, monotonic-deque, lru-cache-hash-plus-dll, tree-recursion-pattern, top-k-with-min-heap, quickselect, trie, bfs, topological-sort-dfs, kahn-algorithm, union-find, dijkstra-array, greedy-choice-property, backtracking, bitmask-subsets, xor-tricks-single-number, memoization, tabulation, dp-state-design, greedy-failure-coin-change, dutch-national-flag]
prerequisites: [array-problem-patterns, hashing, binary-tree-problems, graph-traversal, dynamic-programming]
merged_from: [125-essential-problems-from-leetcode]
---

Each chapter of this series ends with the interview questions on its topic. This chapter picks 162 core LeetCode problems from them and from the standard interview lists, and groups them by the technique that solves them; the topic chapters add further problems beyond this list. It gives no solutions: each row names the pattern and links the chapter that teaches it. The last two sections give a plan for working through the list and a way to check your progress.

**Prerequisites:** the chapter behind each part, before you start that part.

## How the roadmap is organised {#organised}

The parts follow the order of the series, so a part needs only its own chapter and the ones before it. Each problem appears once, under the pattern of its standard solution, and the text of each part names second techniques where they also fit.

In each table, **No.** is the LeetCode number, **Problem** links the problem page, **Pattern** names the technique and links the chapter that teaches it, and **Level** is the difficulty LeetCode assigns, a label that changes now and then. Meeting Rooms II is open only to Premium subscribers; it is marked, and a free problem with the same question sits next to it.

Of the 162 problems, 70 are Easy, 86 Medium and 6 Hard. The Easy problems each teach one move, and the Medium problems combine two or three. Figure 1 shows how they spread over the parts.

![Seventeen horizontal bars, one per part, each split into Easy, Medium and Hard segments, with the total in brackets: Array basics (6), Two pointers and sliding windows (16), Binary search (10), Sorting and divide and conquer (4), Linked lists (12), Stacks and queues (11), Hash maps and sets (14), Prefix sums (5), Binary trees (15), Binary search trees (6), Heaps (6), Tries (2), Graphs (15), Greedy (12), Backtracking (9), Bit manipulation (4), Dynamic programming (15).](figures/problems-per-part.svg)

*Figure 1. Problems per part, split by the level LeetCode assigns. The Hard problems sit in stacks and queues, heaps, backtracking and dynamic programming.*

The pattern column gives the main idea away. On a first attempt, open the problem from its link without reading the rest of the row, and use the column afterwards to check your choice.

## Recognising the pattern {#recognising}

Most of the work on an unfamiliar problem is choosing the technique. Before thinking about code, note what the input is, what is asked (one answer, a count, every solution, the best one) and how large the input may be. The table pairs common signals with the technique to try first.

| The statement says | Try first | Part |
|---|---|---|
| sorted array, pair or triple with a given sum | pointers from both ends | [two pointers](#two-pointers) |
| longest or shortest contiguous run, values not negative | sliding window | [two pointers](#two-pointers) |
| contiguous subarray with a given sum, negatives allowed | prefix sums and a hash map | [prefix sums](#prefix-sums-part) |
| seen before, how many times, which belong together | hash map or set | [hashing](#hashing-part) |
| sorted input, or a yes/no test that flips once | binary search | [binary search](#binary-search-part) |
| middle, cycle, or k-th from the end of a list | fast and slow pointers, or two with a gap | [lists](#linked-lists-part) |
| matching brackets, next larger element | stack, often monotonic | [stacks](#stacks-queues-part) |
| k largest, running median, k sorted inputs | heap | [heaps](#heaps-part) |
| many words sharing prefixes | trie | [tries](#tries-part) |
| tree answer built from subtree answers | recursion returning a value | [trees](#trees-part) |
| fewest steps, every step the same cost | breadth-first search | [graphs](#graphs-part) |
| prerequisites, an order of tasks | topological sort | [graphs](#graphs-part) |
| groups merging as connections arrive | union-find | [graphs](#graphs-part) |
| intervals, schedules, a choice shown safe | sort, then greedy | [greedy](#greedy-part) |
| every subset, arrangement or placement | backtracking | [backtracking](#backtracking-part) |
| count of ways or best value, repeated subproblems | dynamic programming | [DP](#dp-part) |

The input size decides how much time you can afford. A judge usually allows about a second, and a rough rule is that a compiled program does around $10^8$ simple steps in that time. From the largest $n$ allowed, the next table gives a first guess ([how functions grow](/performance-of-algorithms#growth) explains the order of the costs).

| Largest $n$ | Affordable cost | Typical technique |
|---|---|---|
| 10 | $O(n!)$ | permutations by backtracking |
| 20 | $O(2^n \cdot n)$ | subsets, bitmask DP |
| 500 | $O(n^3)$ | interval DP, Floyd-Warshall |
| 5,000 | $O(n^2)$ | DP over two strings |
| $10^5$ | $O(n \log n)$ | sorting, heaps, binary search |
| $10^6$ | $O(n)$ | one pass, two pointers, hashing |

With $n = 10^5$, a method that takes $n^2$ steps needs $10^{10}$ of them, 100 times the budget, while $n \log_2 n$ is about $1.7 \times 10^6$.

### An example: a window that fails {#window-fails}

Subarray Sum Equals K asks how many contiguous subarrays have sum $k$. The word *contiguous* suggests a window that grows on the right and shrinks on the left while its sum is too large. The program compares that window with a brute-force count on $[2, -1, 2, 1]$ with $k = 3$.

```c title="window_check.c"
#include <stdio.h>

int brute(const int *a, int n, int k) {      // every start i, every end j
    int count = 0;
    for (int i = 0; i < n; i++)
        for (int j = i, sum = 0; j < n; j++)
            if ((sum += a[j]) == k) count++;
    return count;
}

int window(const int *a, int n, int k) {     // grow right, shrink left while too big
    int count = 0, sum = 0, left = 0;
    for (int right = 0; right < n; right++) {
        sum += a[right];
        while (sum > k && left <= right) sum -= a[left++];
        if (sum == k) count++;
    }
    return count;
}

int main(void) {
    int a[] = {2, -1, 2, 1};
    printf("brute force %d, window %d\n", brute(a, 4, 3), window(a, 4, 3));
    return 0;
}
```

```text output-of="window_check.c"
brute force 2, window 1
```

Two subarrays have sum 3, $2 - 1 + 2$ and $2 + 1$, but the window finds only the first. At the end it holds $-1, 2, 1$ with sum 2, and to reach $2, 1$ it would have to drop the $-1$, which raises the sum, so it never shrinks that far. A sum window needs growing never to lower the sum and shrinking never to raise it, which holds when no value is negative; counting every subarray with an exact sum needs strictly positive values. This problem allows negative values, and that one constraint rules the window out.

Prefix sums handle any signs. With $P_0 = 0$ and $P_j$ the sum of the first $j$ elements, the elements from index $i$ to $j - 1$ sum to $P_j - P_i$, so the task is to count pairs $i < j$ with $P_j - P_i = k$. Figure 2 shows the prefix sums 0, 2, 1, 3, 4 and the two pairs that differ by 3. A hash map of the prefix sums seen so far finds every such pair in one pass; the [prefix sums chapter](/prefix-sums-and-subarray-problems#subarray-sum-k) builds it.

![Top: the array 2, -1, 2, 1 in four cells, with k = 3. An orange bar under the last three cells marks where the window ends, holding -1, 2, 1 with sum 2. A dashed green bar under the last two cells marks the subarray 2, 1 with sum 3, which the window misses. Bottom: the prefix sums 0, 2, 1, 3, 4 in five cells. One green arc joins 0 and 3, labelled 3 − 0 = 3, and another joins 1 and 4, labelled 4 − 1 = 3.](figures/window-vs-prefix.svg)

*Figure 2. The window cannot drop the −1 without raising its sum. Each pair of prefix sums that differ by k is one subarray with sum k.*

The program shows a habit worth keeping: test a fast idea against a slow brute force on small inputs. A four-element counterexample is found in minutes, long before a judge's hidden tests report it.

<Quiz id="q1" />

<Quiz id="q2" />

## Arrays, searching and sorting {#arrays-part}

### Array basics {#array-basics}

These need care with indices rather than a named technique. Best Time to Buy and Sell Stock keeps the lowest price so far, and Find All Numbers Disappeared in an Array marks a value as seen by negating the entry at that index, since each value $v$, from 1 to $n$, names the index $v - 1$.

| No. | Problem | Pattern | Level |
|---:|---|---|---|
| 121 | [Best Time to Buy and Sell Stock](https://leetcode.com/problems/best-time-to-buy-and-sell-stock/) | [running minimum](/dsa-arrays) | Easy |
| 66 | [Plus One](https://leetcode.com/problems/plus-one/) | [carry from the right](/dsa-arrays) | Easy |
| 118 | [Pascal's Triangle](https://leetcode.com/problems/pascals-triangle/) | [build from the row above](/dsa-arrays) | Easy |
| 88 | [Merge Sorted Array](https://leetcode.com/problems/merge-sorted-array/) | [merge from the back](/dsa-arrays#interview) | Easy |
| 189 | [Rotate Array](https://leetcode.com/problems/rotate-array/) | [three reversals](/dsa-arrays#rotate) | Medium |
| 448 | [Find All Numbers Disappeared in an Array](https://leetcode.com/problems/find-all-numbers-disappeared-in-an-array/) | [index as a marker](/dsa-arrays) | Easy |

### Two pointers and sliding windows {#two-pointers}

Two pointers replace nested loops when the input is sorted or the answer is a contiguous range ([choosing a pattern](/array-problem-patterns#choosing) compares the three kinds): pointers from both ends find pairs, a read and a write pointer compact an array in place, and a window keeps a running sum or count. 3Sum sorts and runs the pair scan once per fixed element, $O(n^2)$ in total. Intersection of Two Arrays II is also a hash-map problem; the two-pointer version answers its follow-up, where both arrays are sorted.

| No. | Problem | Pattern | Level |
|---:|---|---|---|
| 344 | [Reverse String](https://leetcode.com/problems/reverse-string/) | [ends moving inward](/array-problem-patterns) | Easy |
| 125 | [Valid Palindrome](https://leetcode.com/problems/valid-palindrome/) | [ends moving inward](/array-problem-patterns) | Easy |
| 283 | [Move Zeroes](https://leetcode.com/problems/move-zeroes/) | [read and write pointers](/array-problem-patterns#read-write) | Easy |
| 26 | [Remove Duplicates from Sorted Array](https://leetcode.com/problems/remove-duplicates-from-sorted-array/) | [read and write pointers](/array-problem-patterns#read-write) | Easy |
| 80 | [Remove Duplicates from Sorted Array II](https://leetcode.com/problems/remove-duplicates-from-sorted-array-ii/) | [write pointer, lag two](/array-problem-patterns#read-write) | Medium |
| 977 | [Squares of a Sorted Array](https://leetcode.com/problems/squares-of-a-sorted-array/) | [ends, fill backward](/array-problem-patterns#interview) | Easy |
| 350 | [Intersection of Two Arrays II](https://leetcode.com/problems/intersection-of-two-arrays-ii/) | [sort, walk both](/array-problem-patterns) | Easy |
| 167 | [Two Sum II - Input Array Is Sorted](https://leetcode.com/problems/two-sum-ii-input-array-is-sorted/) | [pair sum, sorted](/array-problem-patterns#two-sum-sorted) | Medium |
| 15 | [3Sum](https://leetcode.com/problems/3sum/) | [fix one, pair sum](/array-problem-patterns#three-sum) | Medium |
| 16 | [3Sum Closest](https://leetcode.com/problems/3sum-closest/) | [fix one, pair sum](/array-problem-patterns#three-sum) | Medium |
| 11 | [Container With Most Water](https://leetcode.com/problems/container-with-most-water/) | [move the shorter side](/array-problem-patterns#container) | Medium |
| 75 | [Sort Colors](https://leetcode.com/problems/sort-colors/) | [Dutch national flag](/array-problem-patterns#dutch-flag) | Medium |
| 643 | [Maximum Average Subarray I](https://leetcode.com/problems/maximum-average-subarray-i/) | [fixed window](/array-problem-patterns#fixed-window) | Easy |
| 209 | [Minimum Size Subarray Sum](https://leetcode.com/problems/minimum-size-subarray-sum/) | [variable window](/array-problem-patterns#variable-window) | Medium |
| 3 | [Longest Substring Without Repeating Characters](https://leetcode.com/problems/longest-substring-without-repeating-characters/) | [window and set](/array-problem-patterns#no-repeats) | Medium |
| 424 | [Longest Repeating Character Replacement](https://leetcode.com/problems/longest-repeating-character-replacement/) | [window with counts](/array-problem-patterns#interview) | Medium |

### Binary search {#binary-search-part}

Binary search applies whenever a yes/no test is false up to some point and true after it. First Bad Version asks for that point directly. Sqrt(x) and Koko Eating Bananas [search over the possible answers](/binary-search#on-the-answer), the rotated-array problems first find the sorted half, and Find Peak Element works on unsorted input because moving toward a larger neighbour always reaches a peak.

| No. | Problem | Pattern | Level |
|---:|---|---|---|
| 704 | [Binary Search](https://leetcode.com/problems/binary-search/) | [halve a sorted range](/binary-search#algorithm) | Easy |
| 35 | [Search Insert Position](https://leetcode.com/problems/search-insert-position/) | [lower bound](/binary-search#lower-upper) | Easy |
| 278 | [First Bad Version](https://leetcode.com/problems/first-bad-version/) | [first true of a predicate](/binary-search#on-the-answer) | Easy |
| 374 | [Guess Number Higher or Lower](https://leetcode.com/problems/guess-number-higher-or-lower/) | [halve by feedback](/binary-search) | Easy |
| 69 | [Sqrt(x)](https://leetcode.com/problems/sqrtx/) | [search on the answer](/binary-search#on-the-answer) | Easy |
| 34 | [Find First and Last Position of Element in Sorted Array](https://leetcode.com/problems/find-first-and-last-position-of-element-in-sorted-array/) | [first and last match](/binary-search#first-last) | Medium |
| 33 | [Search in Rotated Sorted Array](https://leetcode.com/problems/search-in-rotated-sorted-array/) | [find the sorted half](/binary-search#rotated) | Medium |
| 153 | [Find Minimum in Rotated Sorted Array](https://leetcode.com/problems/find-minimum-in-rotated-sorted-array/) | [find the sorted half](/binary-search#rotated) | Medium |
| 162 | [Find Peak Element](https://leetcode.com/problems/find-peak-element/) | [follow the rising side](/binary-search#interview) | Medium |
| 875 | [Koko Eating Bananas](https://leetcode.com/problems/koko-eating-bananas/) | [search on the answer](/binary-search#on-the-answer) | Medium |

### Sorting and divide and conquer {#sorting-part}

Sort an Array asks for your own $O(n \log n)$ sort: merge sort and heapsort meet the bound on every input, while a quicksort that always picks the last element as pivot falls to $O(n^2)$ on sorted input. Search a 2D Matrix II can be split into quadrants, but a walk from the top-right corner that drops a row or a column per comparison is simpler and takes $O(m + n)$ steps. Kth Largest Element in an Array, often solved by quickselect, is listed with the heaps.

| No. | Problem | Pattern | Level |
|---:|---|---|---|
| 912 | [Sort an Array](https://leetcode.com/problems/sort-an-array/) | [merge sort, heapsort](/merge-sort) | Medium |
| 148 | [Sort List](https://leetcode.com/problems/sort-list/) | [merge sort on a list](/merge-sort#linked-lists) | Medium |
| 905 | [Sort Array By Parity](https://leetcode.com/problems/sort-array-by-parity/) | [partition](/quick-sort#partitioning) | Easy |
| 240 | [Search a 2D Matrix II](https://leetcode.com/problems/search-a-2d-matrix-ii/) | [walk from a corner](/divide-and-conquer-and-recurrences#interview) | Medium |

> [!STRUX] Practice in Strux
> - [Arrays, cell by cell](strux:course/arrays) ends with the pair sum and a sliding window; predict each pointer move.
> - [Searching](strux:course/searching) includes the first-occurrence and rotated searches; watch what each probe discards.
> - [Sorting, from simple to clever](strux:course/sorting) runs merge sort, quicksort and heapsort; try sorted input.

## Linked lists, stacks and queues {#linear-part}

### Linked lists {#linked-lists-part}

List problems test pointer surgery more than ideas. Draw the nodes first, and use a dummy head whenever the first node might change. Most of these use [fast and slow pointers](/dsa-linked-lists#middle), two pointers with a gap, or reversal in place; Palindrome Linked List finds the middle with fast and slow pointers and then reverses the second half. Copy List with Random Pointer maps each node to its copy in a hash map, or weaves the copies between the originals to save the map. Sort List is listed with sorting.

| No. | Problem | Pattern | Level |
|---:|---|---|---|
| 206 | [Reverse Linked List](https://leetcode.com/problems/reverse-linked-list/) | [three-pointer reversal](/dsa-linked-lists#reverse) | Easy |
| 92 | [Reverse Linked List II](https://leetcode.com/problems/reverse-linked-list-ii/) | [reverse a sublist](/dsa-linked-lists#reverse-groups) | Medium |
| 83 | [Remove Duplicates from Sorted List](https://leetcode.com/problems/remove-duplicates-from-sorted-list/) | [skip equal neighbours](/dsa-linked-lists#rotate-dedup) | Easy |
| 21 | [Merge Two Sorted Lists](https://leetcode.com/problems/merge-two-sorted-lists/) | [dummy head merge](/dsa-linked-lists#merge) | Easy |
| 876 | [Middle of the Linked List](https://leetcode.com/problems/middle-of-the-linked-list/) | [fast and slow pointers](/dsa-linked-lists#middle) | Easy |
| 141 | [Linked List Cycle](https://leetcode.com/problems/linked-list-cycle/) | [Floyd's cycle test](/dsa-linked-lists#floyd) | Easy |
| 142 | [Linked List Cycle II](https://leetcode.com/problems/linked-list-cycle-ii/) | [Floyd, cycle start](/dsa-linked-lists#cycle-start) | Medium |
| 234 | [Palindrome Linked List](https://leetcode.com/problems/palindrome-linked-list/) | [middle, reverse, compare](/dsa-linked-lists#palindrome) | Easy |
| 160 | [Intersection of Two Linked Lists](https://leetcode.com/problems/intersection-of-two-linked-lists/) | [switch heads](/dsa-linked-lists#intersection) | Easy |
| 19 | [Remove Nth Node From End of List](https://leetcode.com/problems/remove-nth-node-from-end-of-list/) | [pointers with a gap](/dsa-linked-lists#nth-from-end) | Medium |
| 2 | [Add Two Numbers](https://leetcode.com/problems/add-two-numbers/) | [digits with carry](/dsa-linked-lists#practice) | Medium |
| 138 | [Copy List with Random Pointer](https://leetcode.com/problems/copy-list-with-random-pointer/) | [copy map, interleave](/dsa-linked-lists#practice) | Medium |

### Stacks and queues {#stacks-queues-part}

A stack fits when the most recent unfinished item decides what happens next: an open bracket, an operand, a day waiting for a warmer one. In a [monotonic stack](/introduction-to-stacks#monotonic-amortized) each index is pushed once and popped at most once, so the scan is $O(n)$. A queue built from two stacks costs $O(1)$ amortized per operation, since each element moves across once. Sliding Window Maximum keeps a [monotonic deque](/dsa-queues#monotonic-deque).

| No. | Problem | Pattern | Level |
|---:|---|---|---|
| 20 | [Valid Parentheses](https://leetcode.com/problems/valid-parentheses/) | [bracket stack](/introduction-to-stacks#balanced-brackets) | Easy |
| 844 | [Backspace String Compare](https://leetcode.com/problems/backspace-string-compare/) | [stack, or scan backward](/introduction-to-stacks#interview) | Easy |
| 155 | [Min Stack](https://leetcode.com/problems/min-stack/) | [stack of minimums](/introduction-to-stacks#min-stack) | Medium |
| 394 | [Decode String](https://leetcode.com/problems/decode-string/) | [stack of partial strings](/introduction-to-stacks#interview) | Medium |
| 496 | [Next Greater Element I](https://leetcode.com/problems/next-greater-element-i/) | [monotonic stack](/introduction-to-stacks#monotonic-stack) | Easy |
| 739 | [Daily Temperatures](https://leetcode.com/problems/daily-temperatures/) | [monotonic stack](/introduction-to-stacks#monotonic-stack) | Medium |
| 150 | [Evaluate Reverse Polish Notation](https://leetcode.com/problems/evaluate-reverse-polish-notation/) | [postfix evaluation](/infix-prefix-postfix-expressions#postfix-evaluation) | Medium |
| 232 | [Implement Queue using Stacks](https://leetcode.com/problems/implement-queue-using-stacks/) | [two stacks, amortized](/introduction-to-queues#interview) | Easy |
| 225 | [Implement Stack using Queues](https://leetcode.com/problems/implement-stack-using-queues/) | [rotate after push](/introduction-to-queues#interview) | Easy |
| 933 | [Number of Recent Calls](https://leetcode.com/problems/number-of-recent-calls/) | [queue as time window](/introduction-to-queues#interview) | Easy |
| 239 | [Sliding Window Maximum](https://leetcode.com/problems/sliding-window-maximum/) | [monotonic deque](/dsa-queues#monotonic-deque) | Hard |

<Quiz id="q3" />

> [!STRUX] Practice in Strux
> - [Pointer puzzles](strux:course/pointer-tricks) animates the middle node, the k-th from the end, Floyd's test and the palindrome check; predict where the slow pointer stops.
> - [Stacks and queues](strux:course/stacks-queues) includes bracket matching and postfix evaluation; write the stack down before each step.

## Hashing and prefix sums {#hashing-prefix-part}

### Hash maps and sets {#hashing-part}

A hash map replaces a search through everything seen so far with a lookup of expected $O(1)$ cost, which removes one loop: Two Sum drops from $O(n^2)$ to expected $O(n)$, and [counting with a map](/hashing#frequency-counting) handles the anagram and frequency problems. A lookup still costs $O(n)$ in the worst case, when keys collide. Longest Consecutive Sequence is linear only because a count starts at a value whose predecessor is missing. Happy Number also yields to fast and slow pointers, and the two majority problems to the Boyer-Moore vote in $O(1)$ space, with one candidate (two for Majority Element II, whose counts a second pass then checks) and a counter that rises on a match and falls on a mismatch.

| No. | Problem | Pattern | Level |
|---:|---|---|---|
| 1 | [Two Sum](https://leetcode.com/problems/two-sum/) | [value-to-index map](/hashing#two-sum) | Easy |
| 217 | [Contains Duplicate](https://leetcode.com/problems/contains-duplicate/) | [seen set](/hashing#interview) | Easy |
| 242 | [Valid Anagram](https://leetcode.com/problems/valid-anagram/) | [letter counts](/hashing#interview) | Easy |
| 387 | [First Unique Character in a String](https://leetcode.com/problems/first-unique-character-in-a-string/) | [counts, second pass](/hashing#interview) | Easy |
| 349 | [Intersection of Two Arrays](https://leetcode.com/problems/intersection-of-two-arrays/) | [set membership](/hashing#interview) | Easy |
| 205 | [Isomorphic Strings](https://leetcode.com/problems/isomorphic-strings/) | [two-way map](/hashing#interview) | Easy |
| 290 | [Word Pattern](https://leetcode.com/problems/word-pattern/) | [two-way map](/hashing#interview) | Easy |
| 202 | [Happy Number](https://leetcode.com/problems/happy-number/) | [seen set, or Floyd](/hashing#interview) | Easy |
| 169 | [Majority Element](https://leetcode.com/problems/majority-element/) | [counts, or voting](/hashing#frequency-counting) | Easy |
| 229 | [Majority Element II](https://leetcode.com/problems/majority-element-ii/) | [two-candidate voting](/hashing#frequency-counting) | Medium |
| 49 | [Group Anagrams](https://leetcode.com/problems/group-anagrams/) | [sorted word as key](/hashing#interview) | Medium |
| 128 | [Longest Consecutive Sequence](https://leetcode.com/problems/longest-consecutive-sequence/) | [set, count from run starts](/hashing#interview) | Medium |
| 347 | [Top K Frequent Elements](https://leetcode.com/problems/top-k-frequent-elements/) | [counts, then buckets](/hashing#interview) | Medium |
| 146 | [LRU Cache](https://leetcode.com/problems/lru-cache/) | [map plus linked list](/hashing#lru-cache) | Medium |

<Quiz id="q4" />

### Prefix sums {#prefix-sums-part}

Prefix sums answer a range-sum question with one subtraction. Product of Array Except Self uses products from both sides and so avoids division. Maximum Subarray is [Kadane's algorithm](/prefix-sums-and-subarray-problems#kadane), and its follow-up asks for a [divide-and-conquer solution](/divide-and-conquer-and-recurrences#max-subarray), which takes $O(n \log n)$.

| No. | Problem | Pattern | Level |
|---:|---|---|---|
| 303 | [Range Sum Query - Immutable](https://leetcode.com/problems/range-sum-query-immutable/) | [prefix sums](/prefix-sums-and-subarray-problems#prefix-sums) | Easy |
| 724 | [Find Pivot Index](https://leetcode.com/problems/find-pivot-index/) | [prefix against total](/prefix-sums-and-subarray-problems) | Easy |
| 238 | [Product of Array Except Self](https://leetcode.com/problems/product-of-array-except-self/) | [prefix and suffix](/prefix-sums-and-subarray-problems#interview) | Medium |
| 560 | [Subarray Sum Equals K](https://leetcode.com/problems/subarray-sum-equals-k/) | [prefix sums and a map](/prefix-sums-and-subarray-problems#subarray-sum-k) | Medium |
| 53 | [Maximum Subarray](https://leetcode.com/problems/maximum-subarray/) | [Kadane's algorithm](/prefix-sums-and-subarray-problems#kadane) | Medium |

## Trees, heaps and tries {#tree-part}

### Binary trees {#trees-part}

A tree problem is usually one recursive function that passes information down (Path Sum passes the remaining sum) or returns it up (Maximum Depth returns a height); decide which first. [Recursive tree problems](/binary-tree-problems#pattern) sets out both shapes. Diameter and Balanced Binary Tree return a height and record a second answer on the way, which keeps them $O(n)$, where recomputing heights at every node costs $O(n^2)$ on a path-shaped tree. Lowest Common Ancestor of a Binary Tree belongs here because a general tree gives the search no order to follow.

| No. | Problem | Pattern | Level |
|---:|---|---|---|
| 104 | [Maximum Depth of Binary Tree](https://leetcode.com/problems/maximum-depth-of-binary-tree/) | [height from children](/introduction-to-trees#height-code) | Easy |
| 111 | [Minimum Depth of Binary Tree](https://leetcode.com/problems/minimum-depth-of-binary-tree/) | [BFS to the first leaf](/binary-tree-traversals#level-order) | Easy |
| 94 | [Binary Tree Inorder Traversal](https://leetcode.com/problems/binary-tree-inorder-traversal/) | [in-order with a stack](/binary-tree-traversals#iterative-inorder) | Easy |
| 102 | [Binary Tree Level Order Traversal](https://leetcode.com/problems/binary-tree-level-order-traversal/) | [BFS by levels](/binary-tree-traversals#level-order) | Medium |
| 199 | [Binary Tree Right Side View](https://leetcode.com/problems/binary-tree-right-side-view/) | [last node per level](/binary-tree-problems#top-down) | Medium |
| 226 | [Invert Binary Tree](https://leetcode.com/problems/invert-binary-tree/) | [swap the children](/binary-tree-problems#mirror-identical-symmetric) | Easy |
| 100 | [Same Tree](https://leetcode.com/problems/same-tree/) | [walk both together](/binary-tree-problems#mirror-identical-symmetric) | Easy |
| 101 | [Symmetric Tree](https://leetcode.com/problems/symmetric-tree/) | [mirror walk](/binary-tree-problems#mirror-identical-symmetric) | Easy |
| 572 | [Subtree of Another Tree](https://leetcode.com/problems/subtree-of-another-tree/) | [same-tree at each node](/binary-tree-problems#interview) | Easy |
| 112 | [Path Sum](https://leetcode.com/problems/path-sum/) | [pass the remainder down](/binary-tree-problems#top-down) | Easy |
| 257 | [Binary Tree Paths](https://leetcode.com/problems/binary-tree-paths/) | [extend path, undo](/binary-tree-problems) | Easy |
| 110 | [Balanced Binary Tree](https://leetcode.com/problems/balanced-binary-tree/) | [height or failure mark](/binary-tree-problems#balanced) | Easy |
| 543 | [Diameter of Binary Tree](https://leetcode.com/problems/diameter-of-binary-tree/) | [heights, best so far](/binary-tree-problems#diameter) | Easy |
| 236 | [Lowest Common Ancestor of a Binary Tree](https://leetcode.com/problems/lowest-common-ancestor-of-a-binary-tree/) | [report found nodes up](/binary-tree-problems#lca) | Medium |
| 105 | [Construct Binary Tree from Preorder and Inorder Traversal](https://leetcode.com/problems/construct-binary-tree-from-preorder-and-inorder-traversal/) | [root splits in-order](/binary-tree-problems#rebuild) | Medium |

### Binary search trees {#bst-part}

In a search tree every operation follows one path, and an in-order walk gives the keys in sorted order. Validate Binary Search Tree is [the classic trap](/binary-search-trees#validate): comparing each node with its children is not enough, so pass the allowed range down. Lowest Common Ancestor of a Binary Search Tree uses the order to find where the paths to the two keys part.

| No. | Problem | Pattern | Level |
|---:|---|---|---|
| 700 | [Search in a Binary Search Tree](https://leetcode.com/problems/search-in-a-binary-search-tree/) | [one path down](/binary-search-trees#search) | Easy |
| 108 | [Convert Sorted Array to Binary Search Tree](https://leetcode.com/problems/convert-sorted-array-to-binary-search-tree/) | [middle as the root](/binary-search-trees#from-sorted) | Easy |
| 938 | [Range Sum of BST](https://leetcode.com/problems/range-sum-of-bst/) | [prune by the range](/binary-search-trees#order-queries) | Easy |
| 98 | [Validate Binary Search Tree](https://leetcode.com/problems/validate-binary-search-tree/) | [pass bounds down](/binary-search-trees#validate) | Medium |
| 230 | [Kth Smallest Element in a BST](https://leetcode.com/problems/kth-smallest-element-in-a-bst/) | [in-order, count to k](/binary-search-trees#order-queries) | Medium |
| 235 | [Lowest Common Ancestor of a Binary Search Tree](https://leetcode.com/problems/lowest-common-ancestor-of-a-binary-search-tree/) | [where the paths split](/binary-search-trees#interview) | Medium |

<Quiz id="q5" />

### Heaps {#heaps-part}

For the $k$ largest of $n$ elements, keep a [min-heap of size $k$](/heaps-priority-queues-and-heapsort#top-k); its top is the $k$-th largest, and the scan costs $O(n \log k)$. [Quickselect](/quick-sort#quickselect) finds the $k$-th largest in expected $O(n)$ time. Find Median from Data Stream keeps a [max-heap for the lower half and a min-heap for the upper half](/heaps-priority-queues-and-heapsort#median).

| No. | Problem | Pattern | Level |
|---:|---|---|---|
| 1046 | [Last Stone Weight](https://leetcode.com/problems/last-stone-weight/) | [max-heap simulation](/heaps-priority-queues-and-heapsort#interview) | Easy |
| 703 | [Kth Largest Element in a Stream](https://leetcode.com/problems/kth-largest-element-in-a-stream/) | [min-heap of size k](/heaps-priority-queues-and-heapsort#top-k) | Easy |
| 215 | [Kth Largest Element in an Array](https://leetcode.com/problems/kth-largest-element-in-an-array/) | [heap or quickselect](/heaps-priority-queues-and-heapsort#top-k) | Medium |
| 973 | [K Closest Points to Origin](https://leetcode.com/problems/k-closest-points-to-origin/) | [max-heap of size k](/heaps-priority-queues-and-heapsort#top-k) | Medium |
| 23 | [Merge k Sorted Lists](https://leetcode.com/problems/merge-k-sorted-lists/) | [k-way merge](/heaps-priority-queues-and-heapsort#k-way-merge) | Hard |
| 295 | [Find Median from Data Stream](https://leetcode.com/problems/find-median-from-data-stream/) | [two heaps](/heaps-priority-queues-and-heapsort#median) | Hard |

### Tries {#tries-part}

A trie answers a prefix query in time proportional to the prefix length, however many words it holds. A wildcard letter turns the single path into a search over every child.

| No. | Problem | Pattern | Level |
|---:|---|---|---|
| 208 | [Implement Trie (Prefix Tree)](https://leetcode.com/problems/implement-trie-prefix-tree/) | [trie insert, search](/tries#insert) | Medium |
| 211 | [Design Add and Search Words Data Structure](https://leetcode.com/problems/design-add-and-search-words-data-structure/) | [trie, wildcard search](/tries#interview) | Medium |

> [!STRUX] Practice in Strux
> - [Binary trees](strux:course/trees) covers the traversals, height and diameter; keep the Calls tab open to see what each call returns.
> - [Binary search trees](strux:course/bst) includes validation; name the allowed range at each node before the step does.
> - [Heaps and tries](strux:course/heaps-tries) shows sift-up, sift-down and prefix search; predict each swap.

## Graphs {#graphs-part}

A grid is a graph whose cells are joined to their four neighbours. Use [breadth-first search](/graph-traversal#bfs-shortest) for the fewest steps when every step costs the same (Rotting Oranges starts from all rotten oranges at once), either search for reachability and components, a topological order for prerequisites, and union-find when edges arrive one at a time. Pacific Atlantic Water Flow searches backward from the oceans. Network Delay Time has weighted edges and needs Dijkstra's algorithm, and Cheapest Flights Within K Stops limits the edges on a path, which suits Bellman-Ford stopped after that many rounds, each round relaxing from a copy of the previous round's costs. Island Perimeter needs only a count of land cells and shared edges.

| No. | Problem | Pattern | Level |
|---:|---|---|---|
| 733 | [Flood Fill](https://leetcode.com/problems/flood-fill/) | [DFS on a grid](/graph-traversal#flood-fill) | Easy |
| 463 | [Island Perimeter](https://leetcode.com/problems/island-perimeter/) | [count shared edges](/graph-traversal#interview) | Easy |
| 1971 | [Find if Path Exists in Graph](https://leetcode.com/problems/find-if-path-exists-in-graph/) | [BFS or DFS reach](/graph-traversal#interview) | Easy |
| 200 | [Number of Islands](https://leetcode.com/problems/number-of-islands/) | [count components](/graph-traversal#flood-fill) | Medium |
| 695 | [Max Area of Island](https://leetcode.com/problems/max-area-of-island/) | [component sizes](/graph-traversal#flood-fill) | Medium |
| 994 | [Rotting Oranges](https://leetcode.com/problems/rotting-oranges/) | [multi-source BFS](/graph-traversal#multi-source) | Medium |
| 417 | [Pacific Atlantic Water Flow](https://leetcode.com/problems/pacific-atlantic-water-flow/) | [search from the edges](/graph-traversal#interview) | Medium |
| 133 | [Clone Graph](https://leetcode.com/problems/clone-graph/) | [traversal, copy map](/graph-traversal#interview) | Medium |
| 207 | [Course Schedule](https://leetcode.com/problems/course-schedule/) | [cycle test by Kahn](/topological-sort-and-scc#course-schedule) | Medium |
| 210 | [Course Schedule II](https://leetcode.com/problems/course-schedule-ii/) | [topological order](/topological-sort-and-scc#course-schedule) | Medium |
| 547 | [Number of Provinces](https://leetcode.com/problems/number-of-provinces/) | [union-find components](/union-find#interview) | Medium |
| 684 | [Redundant Connection](https://leetcode.com/problems/redundant-connection/) | [edge inside a set](/union-find#interview) | Medium |
| 743 | [Network Delay Time](https://leetcode.com/problems/network-delay-time/) | [Dijkstra's algorithm](/shortest-paths#interview) | Medium |
| 787 | [Cheapest Flights Within K Stops](https://leetcode.com/problems/cheapest-flights-within-k-stops/) | [Bellman-Ford, few rounds](/shortest-paths#interview) | Medium |
| 1584 | [Min Cost to Connect All Points](https://leetcode.com/problems/min-cost-to-connect-all-points/) | [Prim on a dense graph](/minimum-spanning-trees#interview) | Medium |

<Quiz id="q6" />

> [!STRUX] Practice in Strux
> - [Graphs](strux:course/graphs) runs BFS, DFS, topological order, Dijkstra, Bellman-Ford and union-find; predict the order in which vertices are reached.
> - [Recursion everywhere](strux:course/recursion) ends with depth-first search; compare its call stack with the tree recursions.

## Greedy, backtracking and bits {#techniques-part}

### Greedy {#greedy-part}

A greedy algorithm never revisits a choice, so it needs a reason the choice is safe, usually an [exchange argument](/greedy-algorithms#exchange-argument). Interval problems sort first: by start to merge, by end to keep the most disjoint intervals. Meeting Rooms II asks for the most meetings in progress at once, found by sweeping the sorted start and end times. It is Premium; Divide Intervals Into Minimum Number of Groups asks the same for free, except that its intervals include both endpoints, so touching intervals overlap. Jump Game II is breadth-first search in disguise.

| No. | Problem | Pattern | Level |
|---:|---|---|---|
| 455 | [Assign Cookies](https://leetcode.com/problems/assign-cookies/) | [sort both, match](/greedy-algorithms#interview) | Easy |
| 1710 | [Maximum Units on a Truck](https://leetcode.com/problems/maximum-units-on-a-truck/) | [best boxes first](/greedy-algorithms#interview) | Easy |
| 605 | [Can Place Flowers](https://leetcode.com/problems/can-place-flowers/) | [plant when allowed](/greedy-algorithms#interview) | Easy |
| 860 | [Lemonade Change](https://leetcode.com/problems/lemonade-change/) | [give large bills first](/greedy-algorithms#interview) | Easy |
| 55 | [Jump Game](https://leetcode.com/problems/jump-game/) | [farthest reach](/greedy-algorithms#jump-game) | Medium |
| 45 | [Jump Game II](https://leetcode.com/problems/jump-game-ii/) | [reach by levels](/greedy-algorithms#jump-game) | Medium |
| 134 | [Gas Station](https://leetcode.com/problems/gas-station/) | [restart at a deficit](/greedy-algorithms#gas-station) | Medium |
| 56 | [Merge Intervals](https://leetcode.com/problems/merge-intervals/) | [sort by start, merge](/greedy-algorithms#merge-intervals) | Medium |
| 435 | [Non-overlapping Intervals](https://leetcode.com/problems/non-overlapping-intervals/) | [sort by end, keep](/greedy-algorithms#activity-selection) | Medium |
| 253 | [Meeting Rooms II](https://leetcode.com/problems/meeting-rooms-ii/) (Premium) | [sweep the endpoints](/greedy-algorithms#meeting-rooms) | Medium |
| 2406 | [Divide Intervals Into Minimum Number of Groups](https://leetcode.com/problems/divide-intervals-into-minimum-number-of-groups/) | [sweep the endpoints](/greedy-algorithms#meeting-rooms) | Medium |
| 621 | [Task Scheduler](https://leetcode.com/problems/task-scheduler/) | [most frequent first](/greedy-algorithms#task-scheduler) | Medium |

### Backtracking {#backtracking-part}

Backtracking makes one choice at a time and undoes it when the recursive call returns. Every problem here uses that skeleton; what changes is the set of choices and the test that cuts a branch early. Count the leaves before coding: Subsets has $2^n$ and Permutations $n!$, which tells you how large $n$ can be.

| No. | Problem | Pattern | Level |
|---:|---|---|---|
| 784 | [Letter Case Permutation](https://leetcode.com/problems/letter-case-permutation/) | [branch on each letter](/backtracking#interview) | Medium |
| 78 | [Subsets](https://leetcode.com/problems/subsets/) | [take or skip](/backtracking#choose-explore-unchoose) | Medium |
| 77 | [Combinations](https://leetcode.com/problems/combinations/) | [increasing choices](/backtracking#combinations) | Medium |
| 46 | [Permutations](https://leetcode.com/problems/permutations/) | [used flags](/backtracking#permutations) | Medium |
| 39 | [Combination Sum](https://leetcode.com/problems/combination-sum/) | [reuse, prune by sum](/backtracking#interview) | Medium |
| 22 | [Generate Parentheses](https://leetcode.com/problems/generate-parentheses/) | [prune by counts](/backtracking#interview) | Medium |
| 79 | [Word Search](https://leetcode.com/problems/word-search/) | [grid DFS, unmark](/backtracking#word-search) | Medium |
| 51 | [N-Queens](https://leetcode.com/problems/n-queens/) | [column and diagonal sets](/backtracking#n-queens) | Hard |
| 37 | [Sudoku Solver](https://leetcode.com/problems/sudoku-solver/) | [fill a cell, undo](/backtracking#sudoku) | Hard |

### Bit manipulation {#bits-part}

These rest on two facts: $x \oplus x = 0$, so XOR cancels pairs, and `x & (x - 1)` clears the lowest set bit. Missing Number can also use $n(n + 1)/2$, with care for overflow.

| No. | Problem | Pattern | Level |
|---:|---|---|---|
| 136 | [Single Number](https://leetcode.com/problems/single-number/) | [XOR cancels pairs](/bit-manipulation#xor-tricks) | Easy |
| 268 | [Missing Number](https://leetcode.com/problems/missing-number/) | [XOR or sum formula](/bit-manipulation#xor-tricks) | Easy |
| 191 | [Number of 1 Bits](https://leetcode.com/problems/number-of-1-bits/) | [clear lowest set bit](/bit-manipulation#popcount) | Easy |
| 338 | [Counting Bits](https://leetcode.com/problems/counting-bits/) | [reuse count of half](/bit-manipulation#interview) | Easy |

## Dynamic programming {#dp-part}

Dynamic programming fits a count or a best value whose subproblems repeat. [State what a table entry means](/dynamic-programming#state-design) in one sentence, such as "the fewest coins that make amount $a$", write the recurrence, and fill the table in an order where every entry it needs is ready. The first 8 problems use one index or a grid and belong to [Dynamic programming](/dynamic-programming); the other 7 use two strings, knapsacks, intervals and trees and belong to [DP patterns](/dynamic-programming-patterns). Coin Change is the standard case where a [greedy choice fails](/greedy-algorithms#coin-change).

| No. | Problem | Pattern | Level |
|---:|---|---|---|
| 70 | [Climbing Stairs](https://leetcode.com/problems/climbing-stairs/) | [Fibonacci recurrence](/dynamic-programming#climbing-stairs) | Easy |
| 198 | [House Robber](https://leetcode.com/problems/house-robber/) | [take or skip](/dynamic-programming#house-robber) | Medium |
| 62 | [Unique Paths](https://leetcode.com/problems/unique-paths/) | [grid paths](/dynamic-programming#grid-paths) | Medium |
| 91 | [Decode Ways](https://leetcode.com/problems/decode-ways/) | [one digit or two](/dynamic-programming#interview) | Medium |
| 139 | [Word Break](https://leetcode.com/problems/word-break/) | [breakable prefixes](/dynamic-programming#interview) | Medium |
| 322 | [Coin Change](https://leetcode.com/problems/coin-change/) | [fewest coins by amount](/dynamic-programming#coin-min) | Medium |
| 518 | [Coin Change II](https://leetcode.com/problems/coin-change-ii/) | [count ways](/dynamic-programming#coin-ways) | Medium |
| 300 | [Longest Increasing Subsequence](https://leetcode.com/problems/longest-increasing-subsequence/) | [best ending at i](/dynamic-programming#lis) | Medium |
| 1143 | [Longest Common Subsequence](https://leetcode.com/problems/longest-common-subsequence/) | [two-string table](/dynamic-programming-patterns#lcs) | Medium |
| 72 | [Edit Distance](https://leetcode.com/problems/edit-distance/) | [two-string table](/dynamic-programming-patterns#edit-distance) | Medium |
| 416 | [Partition Equal Subset Sum](https://leetcode.com/problems/partition-equal-subset-sum/) | [subset-sum knapsack](/dynamic-programming-patterns#interview) | Medium |
| 494 | [Target Sum](https://leetcode.com/problems/target-sum/) | [knapsack that counts](/dynamic-programming-patterns#interview) | Medium |
| 516 | [Longest Palindromic Subsequence](https://leetcode.com/problems/longest-palindromic-subsequence/) | [interval table](/dynamic-programming-patterns#interview) | Medium |
| 337 | [House Robber III](https://leetcode.com/problems/house-robber-iii/) | [DP on a tree](/dynamic-programming-patterns#tree-dp) | Medium |
| 312 | [Burst Balloons](https://leetcode.com/problems/burst-balloons/) | [interval DP](/dynamic-programming-patterns#matrix-chain) | Hard |

<Quiz id="q7" />

## A practice plan {#practice-plan}

**Order.** Take the parts in order, since later parts lean on earlier ones: graph searches use queues and hash sets, and DP on trees needs tree recursion. Within a part, do the Easy problems first, and leave the 6 Hard ones for a second round.

**Pace.** Three new problems a day, six days a week, covers the 162 problems in 9 weeks. Give a new problem about 25 minutes to find an approach. With none by then, read the pattern, reread its chapter and try again the next day; if still stuck, read a solution, close it and write your own from memory.

**Spacing.** Solve each problem again from a blank file 1, 7 and 30 days after the first solve (Figure 3). A smooth re-solve takes a few minutes, and a rough one sends the problem back to the start of the schedule. At three new problems a day, this adds about 9 short re-solves a day.

![A timeline with four points: day 0, first solve; day 1, re-solve; day 7, re-solve; day 30, re-solve. Below the segments, the gaps: plus 1 day, plus 6 days, plus 23 days.](figures/review-schedule.svg)

*Figure 3. The re-solve schedule for one problem. The gaps grow as the problem becomes familiar.*

**Notes.** After each problem, write two lines: the signal that points to the technique, and the mistake you made. Before an interview, reread these notes.

**Mock interviews.** Once a week, take an unseen Medium problem on a finished topic and solve it in 45 minutes, thinking aloud: restate the problem, give a brute force and its cost, improve it, code it, and test it by hand on a small case. Interviewers judge the explanation as well as the code.

**Language.** This series uses C, which LeetCode accepts, but C has no library hash map or heap, so many people interview in C++, Java or Python. See [Java interview and viva questions](/java-interview-and-viva-questions) for Java and the [C practice workbook](/c-practice-workbook) for more C.

## Checking yourself {#self-assessment}

Solving a problem once says little about an interview. After each attempt, ask four questions:

1. Did I name the technique before coding?
2. Did I finish within about 25 minutes, without a hint?
3. Can I state the time and space cost, and why?
4. Did my code pass the edge cases on its first run?

A yes scores a point. A problem is learned when it scores 4 on two re-solves in a row, and a part is done when you can name the technique of each problem from its statement within a couple of minutes.

The same edge cases recur across the list: an empty input or one element, all values equal, zeros and negatives, overflow of a fixed-width integer, duplicates, sorted or reverse-sorted input, a list with a cycle, a disconnected graph, a tree that is a single path.

To test yourself on the whole roadmap, pick ten rows at random, hide the pattern column and name each technique from the statement. Hesitating on one part tells you which chapter to reread.

<Quiz id="q8" />

**Exercise.** Name the technique for each statement, and the signal that points to it.

1. Find the length of the longest substring of a string with at most two distinct characters.
2. Given an integer array that may hold negative numbers and an integer $k$, find the length of the longest subarray with sum $k$.
3. Given $n$ courses and pairs $(a, b)$ meaning course $a$ comes before course $b$, return an order in which all can be taken, or report that none exists.
4. Given a list of words and many prefix queries, report how many words start with each prefix.

> [!SOLUTION] Show solution
>
> 1. A [sliding window](/array-problem-patterns#variable-window) with letter counts. The substring is contiguous, the task asks for the longest, and the condition only gets harder to meet as the window grows, since a longer window never has fewer distinct letters.
> 2. [Prefix sums with a hash map](/prefix-sums-and-subarray-problems#longest-sum-k) that keeps the first index at which each prefix sum appears. The subarray is contiguous, but negative values rule out a window; asking for the longest means keeping the earliest index of each sum.
> 3. A topological sort, for example [Kahn's algorithm](/topological-sort-and-scc#kahn). "Comes before" describes a directed graph, and the algorithm outputs fewer than $n$ courses exactly when the graph has a cycle, so no order exists.
> 4. A [trie](/tries#prefix) that stores at each node the number of words passing through it. Many queries on shared prefixes point to a trie, and each query costs the length of its prefix.

The [exam practice chapter](/dsa-exam-practice) comes next, with mixed exam-style problems from the whole series and worked solutions.
