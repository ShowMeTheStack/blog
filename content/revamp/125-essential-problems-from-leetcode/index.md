---
title: "Practice Roadmap: All 516 Problems by Pattern"
slug: "125-essential-problems-from-leetcode"
date: "2025-10-22T07:00:12.561Z"
updated: "2026-12-28"
description: "The index of all 516 practice problems in the series, grouped into 34 patterns and linked to their theory chapters and problem chapters, with a guide to recognising patterns, a practice plan and a way to check your progress."
tags: [dsa, leetcode, interview-preparation, problem-solving, data-structures, algorithms, practice]
series: "Data Structures and Algorithms"
series_order: 51
teaches: [problem-solving-roadmap, pattern-recognition-by-technique, interview-practice-plan, self-assessment]
mentions: [two-pointers, sliding-window-fixed, sliding-window-variable, binary-search, binary-search-on-answer, prefix-sums, subarray-sum-equals-k-with-hashmap, frequency-counting, next-greater-element-monotonic-stack, monotonic-deque, lru-cache-hash-plus-dll, tree-recursion-pattern, top-k-with-min-heap, trie, bfs, topological-sort-dfs, union-find, dijkstra-array, greedy-choice-property, backtracking, bitmask-subsets, memoization, tabulation, dp-state-design]
prerequisites: [array-problem-patterns, hashing, binary-tree-problems, graph-traversal, dynamic-programming]
merged_from: [125-essential-problems-from-leetcode]
---

The series teaches each technique in a theory chapter and then practises it on LeetCode problems, one problem chapter per small group of problems. This chapter is the index of all 516 of them. They fall into 34 patterns, and each pattern has its own section below with a link to its theory chapter and the list of its problems. Every problem has its own page, with the statement in our words, a brute force, the key observation, a complete C solution and a trace on a small example.

**Prerequisites:** the theory chapter behind each pattern, before you start that pattern.

## How the roadmap is organised {#organised}

The patterns follow the order of the series. Each problem appears once, under the pattern of its standard solution, and a problem that fits a second technique says so on its own page.

Every pattern is practised in two rounds. Round 1 is a set of problems you can attempt right after the theory chapter of the pattern, and it uses only what that chapter and the ones before it taught. Round 2 comes after the last theory chapter, when every technique is known, and its problems are harder or combine ideas from several patterns. In each list the Round 1 problems come first.

Each row of a list gives a title of our own that links to the problem chapter, the level LeetCode assigns, and the LeetCode number, so that you can also open the problem on the LeetCode site. Of the 516 problems, 121 are Easy, 300 are Medium and 95 are Hard. The levels are labels that LeetCode changes now and then. The lists sit inside boxes that open with a click, so the chapter reads quickly and the full lists are one click away.

On a first attempt, open the problem chapter and read only its statement. The title says what the problem asks and gives no hint of the method, so you can still choose the technique yourself and check your choice afterwards.

<Quiz id="q1" />

## Recognising the pattern {#recognising}

Most of the work on an unfamiliar problem is choosing the technique. Before thinking about code, note what the input is, what is asked (one answer, a count, every solution, the best one) and how large the input may be. The table pairs common signals with the technique to try first.

| The statement says | Try first | Pattern |
|---|---|---|
| sorted input, or a yes/no test that flips once | binary search | [Binary Search](#binary-search) |
| sorted array, pair or triple with a given sum | pointers from both ends | [Two Pointers](#two-pointers) |
| longest or shortest contiguous run, values not negative | sliding window | [Sliding Window](#sliding-window) |
| contiguous subarray with a given sum, negatives allowed | prefix sums and a hash map | [Prefix Sums](#prefix-sums) |
| seen before, how many times, which belong together | hash map or set | [Hash Maps](#hash-maps) |
| a structure with a list of operations and time limits | hash map plus a list | [Design](#design) |
| middle, cycle, or k-th from the end of a list | fast and slow pointers | [Linked Lists](#linked-lists) |
| matching brackets, undo | stack | [Stacks and Queues](#stacks-and-queues) |
| next larger or smaller element | monotonic stack | [Monotonic Stack](#monotonic-stack) |
| k largest, running median, k sorted inputs | heap | [Heaps](#heaps) |
| many words sharing prefixes | trie | [Tries](#tries) |
| tree answer built from subtree answers | recursion returning a value | [Binary Trees](#binary-trees) |
| connected regions on a grid | flood fill | [Grid Flood Fill](#grid-flood-fill) |
| fewest steps, every step the same cost | breadth-first search | [Shortest Steps by BFS](#shortest-steps-by-bfs) |
| prerequisites, an order of tasks | topological sort | [Topological Sort](#topological-sort) |
| groups merging as connections arrive | union-find | [Union-Find](#union-find) |
| cheapest route, edges with costs | Dijkstra's algorithm | [Weighted Graphs](#weighted-graphs) |
| overlapping ranges, schedules | sort by an endpoint, or sweep | [Intervals and Sweep Line](#intervals-and-sweep-line) |
| a choice that can be shown safe | greedy | [Greedy](#greedy) |
| every subset, arrangement or placement | backtracking | [Backtracking](#backtracking) |
| count of ways or best value, repeated subproblems | dynamic programming | [DP One Dimension](#dp-one-dimension) |
| reach a target amount from items | knapsack table | [DP Knapsack](#dp-knapsack) |
| two strings compared position by position | table over both strings | [DP Strings and Sequences](#dp-strings-and-sequences) |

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

Two signals can point to different patterns, and a constraint settles which one applies. A contiguous stretch with a target sum suggests a window when every value is non-negative, because growing then never lowers the sum and shrinking never raises it. When negative values are allowed the window loses that property, and prefix sums with a hash map are the pattern to use. Fewest steps on a grid with equal costs suggests breadth-first search, and the same question with different costs suggests Dijkstra's algorithm. A count of ways over small choices suggests dynamic programming, and a request to list every way suggests backtracking, because the list itself is exponentially long.

<Quiz id="q2" />

<Quiz id="q3" />

<Quiz id="q4" />

## The problems by pattern {#problems}

Each section names the pattern and its theory chapter. Open the box to see the problems.

### Array Basics {#array-basics}

Arrays are the base of most other patterns, and these problems practise index arithmetic, in-place updates and careful handling of the ends. The theory is in [dynamic arrays and amortized analysis](/dynamic-arrays-and-amortized-analysis).

> [!DEEPER] Problem list
>
> <details><summary>The 17 problems</summary>
>
> **Round 1**
>
> | Problem | Level | LeetCode |
> |---|---|---|
> | [The best single trade](/array-basics-problems-1#lc121) | Easy | LeetCode 121 |
> | [Add one to a number held in a digit array](/array-basics-problems-1#lc66) | Easy | LeetCode 66 |
> | [The sum triangle, row by row](/array-basics-problems-1#lc118) | Easy | LeetCode 118 |
> | [Merge into the spare room](/array-basics-problems-1#lc88) | Easy | LeetCode 88 |
> | [Numbers that never appear](/array-basics-problems-2#lc448) | Easy | LeetCode 448 |
> | [A sorted array, turned round?](/array-basics-problems-2#lc1752) | Easy | LeetCode 1752 |
> | [Stretches of consecutive values](/array-basics-problems-2#lc228) | Easy | LeetCode 228 |
> | [The third largest distinct value](/array-basics-problems-3#lc414) | Easy | LeetCode 414 |
> | [Shortest stretch of full degree](/array-basics-problems-3#lc697) | Easy | LeetCode 697 |
> | [Closest positions of two words](/array-basics-problems-3#lc243) | Easy | LeetCode 243 |
>
> **Round 2**
>
> | Problem | Level | LeetCode |
> |---|---|---|
> | [Shift k places round the end](/array-basics-problems-4#lc189) | Medium | LeetCode 189 |
> | [Numbers that appear twice](/array-basics-problems-4#lc442) | Medium | LeetCode 442 |
> | [The next arrangement in dictionary order](/array-basics-problems-5#lc31) | Medium | LeetCode 31 |
> | [The next bigger number from the same digits](/array-basics-problems-5#lc556) | Medium | LeetCode 556 |
> | [The seat farthest from everyone](/array-basics-problems-6#lc849) | Medium | LeetCode 849 |
> | [The shortest stretch that must be sorted](/array-basics-problems-6#lc581) | Medium | LeetCode 581 |
> | [The smallest positive number that is missing](/array-basics-problems-7#lc41) | Hard | LeetCode 41 |
>
> </details>

### Matrix and Simulation {#matrix-and-simulation}

A matrix is an array with two indices, and many of these problems ask you to follow a set of rules step by step without a clever formula. The background is in [matrix and simulation](/matrix-and-simulation).

> [!DEEPER] Problem list
>
> <details><summary>The 11 problems</summary>
>
> **Round 1**
>
> | Problem | Level | LeetCode |
> |---|---|---|
> | [Labels for the numbers 1 to n](/matrix-and-simulation-problems-1#lc412) | Easy | LeetCode 412 |
> | [Drinks from exchanging empties](/matrix-and-simulation-problems-1#lc1518) | Easy | LeetCode 1518 |
> | [Reading a matrix in a spiral](/matrix-and-simulation-problems-2#lc54) | Medium | LeetCode 54 |
> | [Turning a matrix in place](/matrix-and-simulation-problems-2#lc48) | Medium | LeetCode 48 |
> | [Filling a matrix in a spiral](/matrix-and-simulation-problems-3#lc59) | Medium | LeetCode 59 |
> | [Reading a matrix by diagonals](/matrix-and-simulation-problems-3#lc498) | Medium | LeetCode 498 |
>
> **Round 2**
>
> | Problem | Level | LeetCode |
> |---|---|---|
> | [Zero out the row and the column of every 0](/matrix-and-simulation-problems-4#lc73) | Medium | LeetCode 73 |
> | [The next generation of a grid of live and dead cells](/matrix-and-simulation-problems-4#lc289) | Medium | LeetCode 289 |
> | [Crush runs of 3 or more candies and let the rest fall, again and again](/matrix-and-simulation-problems-5#lc723) | Medium | LeetCode 723 |
> | [Does the robot that repeats its instructions stay inside a circle](/matrix-and-simulation-problems-5#lc1041) | Medium | LeetCode 1041 |
> | [The product of two mostly empty (sparse) matrices](/matrix-and-simulation-problems-6#lc311) | Medium | LeetCode 311 |
>
> </details>

### Binary Search {#binary-search}

Binary search halves a range that is sorted, or that changes from false to true exactly once, including a range of possible answers. See [binary search](/binary-search) for the invariant that keeps the loop correct.

> [!DEEPER] Problem list
>
> <details><summary>The 26 problems</summary>
>
> **Round 1**
>
> | Problem | Level | LeetCode |
> |---|---|---|
> | [Find a value in a sorted array](/binary-search-problems-1#lc704) | Easy | LeetCode 704 |
> | [Where does this value belong](/binary-search-problems-1#lc35) | Easy | LeetCode 35 |
> | [The first broken build](/binary-search-problems-1#lc278) | Easy | LeetCode 278 |
> | [Guess the hidden number](/binary-search-problems-2#lc374) | Easy | LeetCode 374 |
> | [Whole-number square root](/binary-search-problems-2#lc69) | Easy | LeetCode 69 |
> | [The k-th missing number](/binary-search-problems-2#lc1539) | Easy | LeetCode 1539 |
> | [First and last place of a value in a sorted array](/binary-search-problems-3#lc34) | Medium | LeetCode 34 |
> | [Find a value in a rotated sorted list](/binary-search-problems-3#lc33) | Medium | LeetCode 33 |
> | [Smallest value in a rotated sorted list](/binary-search-problems-4#lc153) | Medium | LeetCode 153 |
> | [Find a value in a rotated list that has repeats](/binary-search-problems-4#lc81) | Medium | LeetCode 81 |
>
> **Round 2**
>
> | Problem | Level | LeetCode |
> |---|---|---|
> | [Find any peak](/binary-search-problems-5#lc162) | Medium | LeetCode 162 |
> | [The top of a mountain list](/binary-search-problems-5#lc852) | Medium | LeetCode 852 |
> | [The one value without a partner](/binary-search-problems-6#lc540) | Medium | LeetCode 540 |
> | [A sorted grid as one line](/binary-search-problems-6#lc74) | Medium | LeetCode 74 |
> | [Find a number in a grid sorted both ways](/binary-search-problems-7#lc240) | Medium | LeetCode 240 |
> | [The k values closest to a target in a sorted list](/binary-search-problems-7#lc658) | Medium | LeetCode 658 |
> | [Smallest radius so every house is warm](/binary-search-problems-8#lc475) | Medium | LeetCode 475 |
> | [Slowest speed that finishes in time](/binary-search-problems-8#lc875) | Medium | LeetCode 875 |
> | [Smallest daily capacity that ships everything in time](/binary-search-problems-9#lc1011) | Medium | LeetCode 1011 |
> | [Smallest divisor that keeps the rounded-up sum under a limit](/binary-search-problems-9#lc1283) | Medium | LeetCode 1283 |
> | [Earliest day for the bouquets](/binary-search-problems-10#lc1482) | Medium | LeetCode 1482 |
> | [Largest smallest gap for balls](/binary-search-problems-10#lc1552) | Medium | LeetCode 1552 |
> | [K-th smallest in a sorted grid](/binary-search-problems-11#lc378) | Medium | LeetCode 378 |
> | [Weighted random pick](/binary-search-problems-11#lc528) | Medium | LeetCode 528 |
> | [One cut through two sorted arrays: the median](/binary-search-problems-12#lc4) | Hard | LeetCode 4 |
> | [k balanced pieces of an array](/binary-search-problems-13#lc410) | Hard | LeetCode 410 |
>
> </details>

### Math and Number Theory {#math-and-number-theory}

Digits, divisors, powers and remainders show up in short problems whose answer follows from a property of the numbers. The properties are collected in [math and number theory](/math-and-number-theory).

> [!DEEPER] Problem list
>
> <details><summary>The 16 problems</summary>
>
> **Round 1**
>
> | Problem | Level | LeetCode |
> |---|---|---|
> | [Is the number a palindrome?](/math-and-number-theory-problems-1#lc9) | Easy | LeetCode 9 |
> | [Add the digits down to one digit](/math-and-number-theory-problems-1#lc258) | Easy | LeetCode 258 |
> | [Add two ints, or report overflow](/math-and-number-theory-problems-1#lc2235) | Easy | LeetCode 2235 |
> | [Does n equal its divisor sum?](/math-and-number-theory-problems-2#lc507) | Easy | LeetCode 507 |
> | [Only the factors 2, 3 and 5](/math-and-number-theory-problems-2#lc263) | Easy | LeetCode 263 |
> | [Reverse the digits of an int](/math-and-number-theory-problems-3#lc7) | Medium | LeetCode 7 |
> | [x to the power n by squaring](/math-and-number-theory-problems-3#lc50) | Medium | LeetCode 50 |
>
> **Round 2**
>
> | Problem | Level | LeetCode |
> |---|---|---|
> | [Primes below a limit with a sieve](/math-and-number-theory-problems-4#lc204) | Medium | LeetCode 204 |
> | [Lamps still on after every round](/math-and-number-theory-problems-4#lc319) | Medium | LeetCode 319 |
> | [Levelling by raising all but one](/math-and-number-theory-problems-5#lc453) | Medium | LeetCode 453 |
> | [A fraction as a repeating decimal](/math-and-number-theory-problems-5#lc166) | Medium | LeetCode 166 |
> | [How far apart are the hands?](/math-and-number-theory-problems-6#lc1344) | Medium | LeetCode 1344 |
> | [The last friend left in a circle](/math-and-number-theory-problems-6#lc1823) | Medium | LeetCode 1823 |
> | [Can One Pair Grow into Another?](/math-and-number-theory-problems-7#lc780) | Hard | LeetCode 780 |
> | [Most Points on One Straight Line](/math-and-number-theory-problems-8#lc149) | Hard | LeetCode 149 |
> | [The Best Meeting Cell on a Grid](/math-and-number-theory-problems-9#lc296) | Hard | LeetCode 296 |
>
> </details>

### Two Pointers {#two-pointers}

Two indices move through the input, from both ends or one behind the other, so that a pass over the data replaces a nested loop. The idea is taught in [array problem patterns](/array-problem-patterns).

> [!DEEPER] Problem list
>
> <details><summary>The 32 problems</summary>
>
> **Round 1**
>
> | Problem | Level | LeetCode |
> |---|---|---|
> | [Reverse the letters in place](/two-pointers-problems-1#lc344) | Easy | LeetCode 344 |
> | [Same forwards and backwards?](/two-pointers-problems-1#lc125) | Easy | LeetCode 125 |
> | [Push the zeros to the end](/two-pointers-problems-1#lc283) | Easy | LeetCode 283 |
> | [One of each, in a sorted array](/two-pointers-problems-2#lc26) | Easy | LeetCode 26 |
> | [Remove every copy of one value, in place](/two-pointers-problems-2#lc27) | Easy | LeetCode 27 |
> | [Squares in sorted order](/two-pointers-problems-2#lc977) | Easy | LeetCode 977 |
> | [Common values, with repeats](/two-pointers-problems-3#lc350) | Easy | LeetCode 350 |
> | [Swap the vowels from both ends](/two-pointers-problems-3#lc345) | Easy | LeetCode 345 |
> | [Weave two strings together](/two-pointers-problems-3#lc1768) | Easy | LeetCode 1768 |
> | [Palindrome after one deletion](/two-pointers-problems-4#lc680) | Easy | LeetCode 680 |
> | [One string hidden inside another](/two-pointers-problems-4#lc392) | Easy | LeetCode 392 |
> | [Balanced blocks of 0s and 1s](/two-pointers-problems-4#lc696) | Easy | LeetCode 696 |
> | [Keep at most two copies](/two-pointers-problems-5#lc80) | Medium | LeetCode 80 |
> | [A pair with the target sum](/two-pointers-problems-5#lc167) | Medium | LeetCode 167 |
>
> **Round 2**
>
> | Problem | Level | LeetCode |
> |---|---|---|
> | [Every triple that sums to zero](/two-pointers-problems-6#lc15) | Medium | LeetCode 15 |
> | [The triple sum nearest the target](/two-pointers-problems-6#lc16) | Medium | LeetCode 16 |
> | [Quadruples with a given sum](/two-pointers-problems-7#lc18) | Medium | LeetCode 18 |
> | [The tank between two walls](/two-pointers-problems-7#lc11) | Medium | LeetCode 11 |
> | [Triples that make a triangle](/two-pointers-problems-8#lc611) | Medium | LeetCode 611 |
> | [Pairs with a sum in a range](/two-pointers-problems-8#lc2563) | Medium | LeetCode 2563 |
> | [Fewest boats, two seats each](/two-pointers-problems-9#lc881) | Medium | LeetCode 881 |
> | [Compressing runs in place](/two-pointers-problems-9#lc443) | Medium | LeetCode 443 |
> | [Words in reverse order, in place](/two-pointers-problems-10#lc151) | Medium | LeetCode 151 |
> | [Comparing dotted versions](/two-pointers-problems-10#lc165) | Medium | LeetCode 165 |
> | [Exactly one edit apart](/two-pointers-problems-11#lc161) | Medium | LeetCode 161 |
> | [The longest mountain run](/two-pointers-problems-11#lc845) | Medium | LeetCode 845 |
> | [Counting all palindromes](/two-pointers-problems-12#lc647) | Medium | LeetCode 647 |
> | [The longest palindrome](/two-pointers-problems-12#lc5) | Medium | LeetCode 5 |
> | [Cut once, keep it sorted](/two-pointers-problems-13#lc1574) | Medium | LeetCode 1574 |
> | [Stones in a tipped box](/two-pointers-problems-13#lc1861) | Medium | LeetCode 1861 |
> | [Who is the celebrity?](/two-pointers-problems-14#lc277) | Medium | LeetCode 277 |
> | [Water trapped between walls](/two-pointers-problems-15#lc42) | Hard | LeetCode 42 |
>
> </details>

### Sliding Window {#sliding-window}

A window over a contiguous stretch grows on one side and shrinks on the other while a running quantity is kept up to date. The fixed and the variable window are both in [array problem patterns](/array-problem-patterns).

> [!DEEPER] Problem list
>
> <details><summary>The 27 problems</summary>
>
> **Round 1**
>
> | Problem | Level | LeetCode |
> |---|---|---|
> | [The best stretch of k days](/sliding-window-problems-1#lc643) | Easy | LeetCode 643 |
> | [A repeat within distance k](/sliding-window-problems-1#lc219) | Easy | LeetCode 219 |
> | [The longest run of 1s](/sliding-window-problems-1#lc485) | Easy | LeetCode 485 |
> | [The shortest stretch to the target](/sliding-window-problems-2#lc209) | Medium | LeetCode 209 |
> | [The longest run without a repeat](/sliding-window-problems-2#lc3) | Medium | LeetCode 3 |
> | [The longest run after k repaints](/sliding-window-problems-3#lc424) | Medium | LeetCode 424 |
> | [The longest run of 1s after k flips](/sliding-window-problems-3#lc1004) | Medium | LeetCode 1004 |
> | [Counting the windows whose product stays below a limit](/sliding-window-problems-4#lc713) | Medium | LeetCode 713 |
> | [The longest window with at most 2 kinds](/sliding-window-problems-4#lc904) | Medium | LeetCode 904 |
> | [The longest substring with at most k different characters](/sliding-window-problems-5#lc340) | Medium | LeetCode 340 |
> | [A window that is a rearrangement of the pattern](/sliding-window-problems-5#lc567) | Medium | LeetCode 567 |
> | [Every window that is a rearrangement of the pattern](/sliding-window-problems-6#lc438) | Medium | LeetCode 438 |
> | [The best total from k cards taken at the two ends](/sliding-window-problems-6#lc1423) | Medium | LeetCode 1423 |
>
> **Round 2**
>
> | Problem | Level | LeetCode |
> |---|---|---|
> | [Fewest swaps to gather every 1 into one block on a circle](/sliding-window-problems-7#lc2134) | Medium | LeetCode 2134 |
> | [The best sum of a fixed window with no repeated value](/sliding-window-problems-7#lc2461) | Medium | LeetCode 2461 |
> | [Most copies of one value after at most k increments](/sliding-window-problems-8#lc1838) | Medium | LeetCode 1838 |
> | [Counting the windows that hold exactly k odd numbers](/sliding-window-problems-8#lc1248) | Medium | LeetCode 1248 |
> | [The longest stretch where every letter present appears at least k times](/sliding-window-problems-9#lc395) | Medium | LeetCode 395 |
> | [The longest window whose values stay within a given spread](/sliding-window-problems-9#lc1438) | Medium | LeetCode 1438 |
> | [Longest run of 1s after one deletion](/sliding-window-problems-10#lc1493) | Medium | LeetCode 1493 |
> | [The shortest window covering the pattern](/sliding-window-problems-11#lc76) | Hard | LeetCode 76 |
> | [Windows made of all the words glued together](/sliding-window-problems-12#lc30) | Hard | LeetCode 30 |
> | [Counting the windows with exactly k different values](/sliding-window-problems-13#lc992) | Hard | LeetCode 992 |
> | [The largest value in every window](/sliding-window-problems-14#lc239) | Hard | LeetCode 239 |
> | [Counting the windows whose smallest value is lo and largest value is hi](/sliding-window-problems-15#lc2444) | Hard | LeetCode 2444 |
> | [The median of every window](/sliding-window-problems-16#lc480) | Hard | LeetCode 480 |
> | [Close values in a short window](/sliding-window-problems-17#lc220) | Hard | LeetCode 220 |
>
> </details>

### Linked Lists {#linked-lists}

Linked-list problems come down to careful pointer updates, often with a slow and a fast pointer or a dummy head. The list operations are in [sparse matrices and polynomials](/sparse-matrices-and-polynomials).

> [!DEEPER] Problem list
>
> <details><summary>The 26 problems</summary>
>
> **Round 1**
>
> | Problem | Level | LeetCode |
> |---|---|---|
> | [Turn a chain around](/linked-lists-problems-1#lc206) | Easy | LeetCode 206 |
> | [One of each in a sorted chain](/linked-lists-problems-1#lc83) | Easy | LeetCode 83 |
> | [Zip two sorted chains into one](/linked-lists-problems-1#lc21) | Easy | LeetCode 21 |
> | [Find the centre of a chain](/linked-lists-problems-2#lc876) | Easy | LeetCode 876 |
> | [Does the chain loop back?](/linked-lists-problems-2#lc141) | Easy | LeetCode 141 |
> | [Reads the same from both ends](/linked-lists-problems-2#lc234) | Easy | LeetCode 234 |
> | [Where do two chains meet?](/linked-lists-problems-3#lc160) | Easy | LeetCode 160 |
> | [Drop every node holding x](/linked-lists-problems-3#lc203) | Easy | LeetCode 203 |
> | [A chain of bits as a number](/linked-lists-problems-3#lc1290) | Easy | LeetCode 1290 |
> | [Delete a node without the head](/linked-lists-problems-4#lc237) | Medium | LeetCode 237 |
> | [Drop the n-th from the end](/linked-lists-problems-4#lc19) | Medium | LeetCode 19 |
>
> **Round 2**
>
> | Problem | Level | LeetCode |
> |---|---|---|
> | [Where does the loop start?](/linked-lists-problems-5#lc142) | Medium | LeetCode 142 |
> | [The repeated number as a loop](/linked-lists-problems-5#lc287) | Medium | LeetCode 287 |
> | [Flip a stretch of the list](/linked-lists-problems-6#lc92) | Medium | LeetCode 92 |
> | [Flip the groups of even length](/linked-lists-problems-6#lc2074) | Medium | LeetCode 2074 |
> | [Add two digit chains](/linked-lists-problems-7#lc2) | Medium | LeetCode 2 |
> | [Add chains, biggest digit first](/linked-lists-problems-7#lc445) | Medium | LeetCode 445 |
> | [Copy a list with extra links](/linked-lists-problems-8#lc138) | Medium | LeetCode 138 |
> | [Sort a list with merge sort](/linked-lists-problems-8#lc148) | Medium | LeetCode 148 |
> | [Odd positions, then even ones](/linked-lists-problems-9#lc328) | Medium | LeetCode 328 |
> | [Rotate a chain right by k places](/linked-lists-problems-9#lc61) | Medium | LeetCode 61 |
> | [Weave the two halves](/linked-lists-problems-10#lc143) | Medium | LeetCode 143 |
> | [Drop every value that repeats](/linked-lists-problems-10#lc82) | Medium | LeetCode 82 |
> | [Splice one chain into another](/linked-lists-problems-11#lc1669) | Medium | LeetCode 1669 |
> | [Swap the nodes 2 by 2](/linked-lists-problems-12#lc24) | Medium | LeetCode 24 |
> | [Reverse the list k nodes at a time](/linked-lists-problems-12#lc25) | Hard | LeetCode 25 |
>
> </details>

### Stacks and Queues {#stacks-and-queues}

A stack gives last-in first-out order for matching and undoing, and a queue gives first-in first-out order for processing in arrival order. See [queues](/dsa-queues) for both structures.

> [!DEEPER] Problem list
>
> <details><summary>The 21 problems</summary>
>
> **Round 1**
>
> | Problem | Level | LeetCode |
> |---|---|---|
> | [Do the brackets close properly?](/stacks-and-queues-problems-1#lc20) | Easy | LeetCode 20 |
> | [Same text after the back key](/stacks-and-queues-problems-1#lc844) | Easy | LeetCode 844 |
> | [Knock out equal neighbours](/stacks-and-queues-problems-1#lc1047) | Easy | LeetCode 1047 |
> | [A queue made of two stacks](/stacks-and-queues-problems-1#lc232) | Easy | LeetCode 232 |
> | [A stack made of one queue](/stacks-and-queues-problems-2#lc225) | Easy | LeetCode 225 |
> | [Pings in a sliding time window](/stacks-and-queues-problems-2#lc933) | Easy | LeetCode 933 |
> | [Average of the last k readings](/stacks-and-queues-problems-2#lc346) | Easy | LeetCode 346 |
> | [A stack that knows its minimum](/stacks-and-queues-problems-3#lc155) | Medium | LeetCode 155 |
> | [Shortest form of a folder path](/stacks-and-queues-problems-3#lc71) | Medium | LeetCode 71 |
> | [Remove the fewest brackets](/stacks-and-queues-problems-4#lc1249) | Medium | LeetCode 1249 |
> | [Delete a pattern repeatedly](/stacks-and-queues-problems-4#lc1910) | Medium | LeetCode 1910 |
>
> **Round 2**
>
> | Problem | Level | LeetCode |
> |---|---|---|
> | [Erase k equal letters in a row, again and again](/stacks-and-queues-problems-5#lc1209) | Medium | LeetCode 1209 |
> | [Rocks flying along a line](/stacks-and-queues-problems-5#lc735) | Medium | LeetCode 735 |
> | [Each function's own run time](/stacks-and-queues-problems-6#lc636) | Medium | LeetCode 636 |
> | [Expand a repeat pattern](/stacks-and-queues-problems-6#lc394) | Medium | LeetCode 394 |
> | [Value of a postfix formula](/stacks-and-queues-problems-7#lc150) | Medium | LeetCode 150 |
> | [A calculator with plus, minus, times and divide](/stacks-and-queues-problems-8#lc227) | Medium | LeetCode 227 |
> | [A calculator with brackets](/stacks-and-queues-problems-8#lc224) | Hard | LeetCode 224 |
> | [A calculator with the four operations and brackets](/stacks-and-queues-problems-9#lc772) | Hard | LeetCode 772 |
> | [Counting atoms in a chemical formula](/stacks-and-queues-problems-10#lc726) | Hard | LeetCode 726 |
> | [Longest balanced bracket stretch](/stacks-and-queues-problems-11#lc32) | Hard | LeetCode 32 |
>
> </details>

### Monotonic Stack {#monotonic-stack}

A stack whose values stay in sorted order answers questions of the form next greater or next smaller in one pass. The technique is part of [queues](/dsa-queues).

> [!DEEPER] Problem list
>
> <details><summary>The 12 problems</summary>
>
> **Round 1**
>
> | Problem | Level | LeetCode |
> |---|---|---|
> | [First larger value to the right](/monotonic-stack-problems-1#lc496) | Easy | LeetCode 496 |
> | [Days until a warmer day](/monotonic-stack-problems-1#lc739) | Medium | LeetCode 739 |
> | [The next larger value in a circle](/monotonic-stack-problems-2#lc503) | Medium | LeetCode 503 |
> | [Groups of cars at the finish line](/monotonic-stack-problems-2#lc853) | Medium | LeetCode 853 |
> | [Delete k digits, smallest number](/monotonic-stack-problems-3#lc402) | Medium | LeetCode 402 |
> | [Smallest word, every letter once](/monotonic-stack-problems-3#lc316) | Medium | LeetCode 316 |
>
> **Round 2**
>
> | Problem | Level | LeetCode |
> |---|---|---|
> | [Adding up subarray minimums](/monotonic-stack-problems-4#lc907) | Medium | LeetCode 907 |
> | [Adding up subarray ranges](/monotonic-stack-problems-4#lc2104) | Medium | LeetCode 2104 |
> | [Widest ramp in an array](/monotonic-stack-problems-5#lc962) | Medium | LeetCode 962 |
> | [Largest rectangle under bars](/monotonic-stack-problems-6#lc84) | Hard | LeetCode 84 |
> | [Biggest rectangle of ones](/monotonic-stack-problems-7#lc85) | Hard | LeetCode 85 |
> | [How many people ahead can each person see?](/monotonic-stack-problems-8#lc1944) | Hard | LeetCode 1944 |
>
> </details>

### Hash Maps {#hash-maps}

A hash map or set answers membership and counting questions in constant expected time, which turns many nested loops into a single pass. The mechanics are in [open addressing](/open-addressing).

> [!DEEPER] Problem list
>
> <details><summary>The 26 problems</summary>
>
> **Round 1**
>
> | Problem | Level | LeetCode |
> |---|---|---|
> | [A pair that sums to the target](/hash-maps-problems-1#lc1) | Easy | LeetCode 1 |
> | [Does any value repeat?](/hash-maps-problems-1#lc217) | Easy | LeetCode 217 |
> | [Same letters, new order?](/hash-maps-problems-1#lc242) | Easy | LeetCode 242 |
> | [The first letter that stands alone](/hash-maps-problems-1#lc387) | Easy | LeetCode 387 |
> | [Values common to two arrays](/hash-maps-problems-2#lc349) | Easy | LeetCode 349 |
> | [Letter by letter rewriting](/hash-maps-problems-2#lc205) | Easy | LeetCode 205 |
> | [Words that follow a pattern](/hash-maps-problems-2#lc290) | Easy | LeetCode 290 |
> | [A note from magazine letters](/hash-maps-problems-3#lc383) | Easy | LeetCode 383 |
> | [Counting pairs of equal values](/hash-maps-problems-3#lc1512) | Easy | LeetCode 1512 |
> | [Elements with the top count](/hash-maps-problems-3#lc3005) | Easy | LeetCode 3005 |
> | [A palindrome from given letters](/hash-maps-problems-4#lc409) | Easy | LeetCode 409 |
> | [The digit square walk](/hash-maps-problems-4#lc202) | Easy | LeetCode 202 |
> | [The value that fills more than half](/hash-maps-problems-4#lc169) | Easy | LeetCode 169 |
>
> **Round 2**
>
> | Problem | Level | LeetCode |
> |---|---|---|
> | [Words with the same letters](/hash-maps-problems-5#lc49) | Medium | LeetCode 49 |
> | [Values that fill more than a third](/hash-maps-problems-5#lc229) | Medium | LeetCode 229 |
> | [The longest consecutive run](/hash-maps-problems-6#lc128) | Medium | LeetCode 128 |
> | [The k most frequent values](/hash-maps-problems-6#lc347) | Medium | LeetCode 347 |
> | [Repeats on a sudoku board](/hash-maps-problems-7#lc36) | Medium | LeetCode 36 |
> | [Fewest changes to match letters](/hash-maps-problems-7#lc1347) | Medium | LeetCode 1347 |
> | [Fewest animals behind answers](/hash-maps-problems-8#lc781) | Medium | LeetCode 781 |
> | [Smallest rectangle from points](/hash-maps-problems-8#lc939) | Medium | LeetCode 939 |
> | [Counting blocks by marked cells](/hash-maps-problems-9#lc2768) | Medium | LeetCode 2768 |
> | [Triples whose sum d divides](/hash-maps-problems-9#lc2964) | Medium | LeetCode 2964 |
> | [Rebuilding a row from its neighbour pairs](/hash-maps-problems-10#lc1743) | Medium | LeetCode 1743 |
> | [Most palindromes from a shared pool of letters](/hash-maps-problems-10#lc3035) | Medium | LeetCode 3035 |
> | [Counting the words hidden inside a text](/hash-maps-problems-11#lc792) | Medium | LeetCode 792 |
>
> </details>

### Design {#design}

Design problems ask for a data structure with a stated set of operations, each within a time bound, built from hash maps, lists and arrays. The building blocks are in [open addressing](/open-addressing).

> [!DEEPER] Problem list
>
> <details><summary>The 28 problems</summary>
>
> **Round 1**
>
> | Problem | Level | LeetCode |
> |---|---|---|
> | [A message once in 10 seconds](/design-problems-1#lc359) | Easy | LeetCode 359 |
> | [A hash map built on one array](/design-problems-1#lc706) | Easy | LeetCode 706 |
> | [A cache that forgets the oldest](/design-problems-2#lc146) | Medium | LeetCode 146 |
> | [A set with a random pick](/design-problems-2#lc380) | Medium | LeetCode 380 |
> | [A store of every version](/design-problems-3#lc981) | Medium | LeetCode 981 |
> | [Hits in the last 5 minutes](/design-problems-3#lc362) | Medium | LeetCode 362 |
> | [A queue in a ring of fixed size](/design-problems-4#lc622) | Medium | LeetCode 622 |
> | [Back and forward in a browser](/design-problems-4#lc1472) | Medium | LeetCode 1472 |
> | [Snapshots of an array](/design-problems-5#lc1146) | Medium | LeetCode 1146 |
> | [A small bank](/design-problems-5#lc2043) | Medium | LeetCode 2043 |
> | [A memory allocator with first fit](/design-problems-6#lc2502) | Medium | LeetCode 2502 |
> | [Login tokens that expire](/design-problems-6#lc1797) | Medium | LeetCode 1797 |
>
> **Round 2**
>
> | Problem | Level | LeetCode |
> |---|---|---|
> | [A leaderboard with add, top K and reset](/design-problems-7#lc1244) | Medium | LeetCode 1244 |
> | [Tic-tac-toe with an O(1) win check](/design-problems-7#lc348) | Medium | LeetCode 348 |
> | [Snake on a grid](/design-problems-8#lc353) | Medium | LeetCode 353 |
> | [A news feed from followed users](/design-problems-8#lc355) | Medium | LeetCode 355 |
> | [A file system keyed by paths](/design-problems-9#lc1166) | Medium | LeetCode 1166 |
> | [Short links for long URLs](/design-problems-9#lc535) | Medium | LeetCode 535 |
> | [Packing strings into one text](/design-problems-10#lc271) | Medium | LeetCode 271 |
> | [An iterator over a nested list](/design-problems-10#lc341) | Medium | LeetCode 341 |
> | [Dot product of sparse vectors](/design-problems-11#lc1570) | Medium | LeetCode 1570 |
> | [Evict the least used key](/design-problems-12#lc460) | Hard | LeetCode 460 |
> | [A bag with a fair random pick](/design-problems-13#lc381) | Hard | LeetCode 381 |
> | [A counter table that knows its least and most counted key](/design-problems-14#lc432) | Hard | LeetCode 432 |
> | [A stack that pops the most frequent value](/design-problems-15#lc895) | Hard | LeetCode 895 |
> | [A stack that can also remove its largest value](/design-problems-16#lc716) | Hard | LeetCode 716 |
> | [A text editor with a moving cursor](/design-problems-17#lc2296) | Hard | LeetCode 2296 |
> | [A sorted list with express lanes](/design-problems-18#lc1206) | Hard | LeetCode 1206 |
>
> </details>

### Prefix Sums {#prefix-sums}

Running totals let the sum of any stretch be read off as a difference of two stored values, and a hash map extends the idea to counting stretches. See [prefix sums and subarray problems](/prefix-sums-and-subarray-problems).

> [!DEEPER] Problem list
>
> <details><summary>The 13 problems</summary>
>
> **Round 1**
>
> | Problem | Level | LeetCode |
> |---|---|---|
> | [The sum of any stretch](/prefix-sums-problems-1#lc303) | Easy | LeetCode 303 |
> | [The balance point](/prefix-sums-problems-1#lc724) | Easy | LeetCode 724 |
> | [The smallest safe starting value](/prefix-sums-problems-1#lc1413) | Easy | LeetCode 1413 |
> | [The stretch with the largest sum](/prefix-sums-problems-2#lc53) | Medium | LeetCode 53 |
> | [The largest sum on a circle](/prefix-sums-problems-2#lc918) | Medium | LeetCode 918 |
> | [Stretches that add up to k](/prefix-sums-problems-3#lc560) | Medium | LeetCode 560 |
> | [Sums that are multiples of k](/prefix-sums-problems-3#lc974) | Medium | LeetCode 974 |
>
> **Round 2**
>
> | Problem | Level | LeetCode |
> |---|---|---|
> | [A stretch of 2 or more whose sum is a multiple of k](/prefix-sums-problems-4#lc523) | Medium | LeetCode 523 |
> | [The longest balanced stretch of 0s and 1s](/prefix-sums-problems-4#lc525) | Medium | LeetCode 525 |
> | [The sum of any rectangle](/prefix-sums-problems-5#lc304) | Medium | LeetCode 304 |
> | [Words with vowels at both ends](/prefix-sums-problems-5#lc2559) | Medium | LeetCode 2559 |
> | [The product of all the others](/prefix-sums-problems-6#lc238) | Medium | LeetCode 238 |
> | [Products of the last k numbers](/prefix-sums-problems-6#lc1352) | Medium | LeetCode 1352 |
>
> </details>

### Binary Trees {#binary-trees}

Most tree problems are solved by a recursive function that combines the answers of the left and right subtrees, or by a level-by-level traversal. See [binary tree problems](/binary-tree-problems).

> [!DEEPER] Problem list
>
> <details><summary>The 29 problems</summary>
>
> **Round 1**
>
> | Problem | Level | LeetCode |
> |---|---|---|
> | [How deep is the tree](/binary-trees-problems-1#lc104) | Easy | LeetCode 104 |
> | [Shortest way down to a leaf](/binary-trees-problems-1#lc111) | Easy | LeetCode 111 |
> | [Keys in left to right order](/binary-trees-problems-1#lc94) | Easy | LeetCode 94 |
> | [Flip the tree left to right](/binary-trees-problems-1#lc226) | Easy | LeetCode 226 |
> | [Are two trees the same?](/binary-trees-problems-2#lc100) | Easy | LeetCode 100 |
> | [Is the tree its own mirror?](/binary-trees-problems-2#lc101) | Easy | LeetCode 101 |
> | [A tree inside a tree](/binary-trees-problems-2#lc572) | Easy | LeetCode 572 |
> | [A path with the target sum](/binary-trees-problems-2#lc112) | Easy | LeetCode 112 |
> | [Every root to leaf path](/binary-trees-problems-3#lc257) | Easy | LeetCode 257 |
> | [Is the tree balanced?](/binary-trees-problems-3#lc110) | Easy | LeetCode 110 |
> | [The longest path in a tree](/binary-trees-problems-3#lc543) | Easy | LeetCode 543 |
> | [Read the tree level by level](/binary-trees-problems-4#lc102) | Medium | LeetCode 102 |
> | [Levels in zigzag order](/binary-trees-problems-4#lc103) | Medium | LeetCode 103 |
>
> **Round 2**
>
> | Problem | Level | LeetCode |
> |---|---|---|
> | [What you see from the right](/binary-trees-problems-5#lc199) | Medium | LeetCode 199 |
> | [Next pointers on each level](/binary-trees-problems-5#lc116) | Medium | LeetCode 116 |
> | [Every root to leaf path with the target sum](/binary-trees-problems-6#lc113) | Medium | LeetCode 113 |
> | [Counting downward paths with the target sum](/binary-trees-problems-6#lc437) | Medium | LeetCode 437 |
> | [The lowest common boss of two nodes](/binary-trees-problems-7#lc236) | Medium | LeetCode 236 |
> | [Common ancestor when every node knows its parent](/binary-trees-problems-7#lc1650) | Medium | LeetCode 1650 |
> | [Rebuild a tree from two orders](/binary-trees-problems-8#lc105) | Medium | LeetCode 105 |
> | [Walking the boundary of a tree](/binary-trees-problems-8#lc545) | Medium | LeetCode 545 |
> | [Nodes exactly k steps away](/binary-trees-problems-9#lc863) | Medium | LeetCode 863 |
> | [Time to reach every node](/binary-trees-problems-9#lc2385) | Medium | LeetCode 2385 |
> | [Straighten a tree into a chain](/binary-trees-problems-10#lc114) | Medium | LeetCode 114 |
> | [Widest level, gaps included](/binary-trees-problems-10#lc662) | Medium | LeetCode 662 |
> | [Tree to text and back](/binary-trees-problems-11#lc297) | Hard | LeetCode 297 |
> | [Biggest path sum in a tree](/binary-trees-problems-12#lc124) | Hard | LeetCode 124 |
> | [Columns of a tree, top to bottom](/binary-trees-problems-13#lc314) | Medium | LeetCode 314 |
> | [Columns, ties broken by key](/binary-trees-problems-13#lc987) | Hard | LeetCode 987 |
>
> </details>

### Binary Search Trees {#binary-search-trees}

The ordering of a binary search tree lets a search discard a whole subtree at each step, and an in-order walk visits the keys in sorted order. The rules are in [binary search trees](/binary-search-trees).

> [!DEEPER] Problem list
>
> <details><summary>The 10 problems</summary>
>
> **Round 1**
>
> | Problem | Level | LeetCode |
> |---|---|---|
> | [Is this key in the tree?](/binary-search-trees-problems-1#lc700) | Easy | LeetCode 700 |
> | [Build a balanced tree from sorted keys](/binary-search-trees-problems-1#lc108) | Easy | LeetCode 108 |
> | [Sum of the keys between two limits](/binary-search-trees-problems-1#lc938) | Easy | LeetCode 938 |
> | [2 keys with a given sum](/binary-search-trees-problems-1#lc653) | Easy | LeetCode 653 |
> | [Is this tree a valid search tree?](/binary-search-trees-problems-2#lc98) | Medium | LeetCode 98 |
> | [The k-th smallest key](/binary-search-trees-problems-2#lc230) | Medium | LeetCode 230 |
> | [Where do two keys part ways?](/binary-search-trees-problems-3#lc235) | Medium | LeetCode 235 |
> | [Taking a key out of a search tree](/binary-search-trees-problems-3#lc450) | Medium | LeetCode 450 |
>
> **Round 2**
>
> | Problem | Level | LeetCode |
> |---|---|---|
> | [Search tree from a sorted list](/binary-search-trees-problems-4#lc109) | Medium | LeetCode 109 |
> | [The next key over a search tree](/binary-search-trees-problems-4#lc173) | Medium | LeetCode 173 |
>
> </details>

### Heaps {#heaps}

A heap keeps the smallest or largest item available in logarithmic time, which suits top-k questions, streams and merging sorted inputs. See [heaps, priority queues and heapsort](/heaps-priority-queues-and-heapsort).

> [!DEEPER] Problem list
>
> <details><summary>The 16 problems</summary>
>
> **Round 1**
>
> | Problem | Level | LeetCode |
> |---|---|---|
> | [Smash the two heaviest stones](/heaps-problems-1#lc1046) | Easy | LeetCode 1046 |
> | [The k-th largest so far](/heaps-problems-1#lc703) | Easy | LeetCode 703 |
> | [The k-th largest in an array](/heaps-problems-2#lc215) | Medium | LeetCode 215 |
> | [The k points nearest the origin](/heaps-problems-2#lc973) | Medium | LeetCode 973 |
> | [The k most common words](/heaps-problems-3#lc692) | Medium | LeetCode 692 |
> | [The k smallest pair sums](/heaps-problems-3#lc373) | Medium | LeetCode 373 |
> | [The n-th 2-3-5 number](/heaps-problems-4#lc264) | Medium | LeetCode 264 |
> | [Rearrange so neighbours differ](/heaps-problems-4#lc767) | Medium | LeetCode 767 |
>
> **Round 2**
>
> | Problem | Level | LeetCode |
> |---|---|---|
> | [The longest string with no 3 equal letters in a row](/heaps-problems-5#lc1405) | Medium | LeetCode 1405 |
> | [Farthest rooftop with bricks and ladders](/heaps-problems-5#lc1642) | Medium | LeetCode 1642 |
> | [Attend the most events, one per day](/heaps-problems-6#lc1353) | Medium | LeetCode 1353 |
> | [Merge k sorted lists into one](/heaps-problems-7#lc23) | Hard | LeetCode 23 |
> | [The running median of a stream](/heaps-problems-8#lc295) | Hard | LeetCode 295 |
> | [The shortest range that touches every list](/heaps-problems-9#lc632) | Hard | LeetCode 632 |
> | [Growing capital with affordable projects](/heaps-problems-10#lc502) | Hard | LeetCode 502 |
> | [Which room holds the most meetings](/heaps-problems-11#lc2402) | Hard | LeetCode 2402 |
>
> </details>

### Sorting {#sorting}

Sorting first often makes the remaining work easy, and the counting and bucket methods avoid comparisons altogether. The methods and their limits are in [the sorting lower bound and linear sorts](/sorting-lower-bound-and-linear-sorts).

> [!DEEPER] Problem list
>
> <details><summary>The 9 problems</summary>
>
> **Round 1**
>
> | Problem | Level | LeetCode |
> |---|---|---|
> | [Evens first, odds after](/sorting-problems-1#lc905) | Easy | LeetCode 905 |
> | [Closest pairs in a list](/sorting-problems-1#lc1200) | Easy | LeetCode 1200 |
> | [Rare values first](/sorting-problems-1#lc1636) | Easy | LeetCode 1636 |
> | [Largest product of three values](/sorting-problems-1#lc628) | Easy | LeetCode 628 |
> | [Sort it yourself](/sorting-problems-2#lc912) | Medium | LeetCode 912 |
> | [Sort three kinds in one pass](/sorting-problems-2#lc75) | Medium | LeetCode 75 |
> | [Join the numbers into the largest number](/sorting-problems-3#lc179) | Medium | LeetCode 179 |
> | [Group the letters, most frequent first](/sorting-problems-3#lc451) | Medium | LeetCode 451 |
>
> **Round 2**
>
> | Problem | Level | LeetCode |
> |---|---|---|
> | [The closest two clock times](/sorting-problems-4#lc539) | Medium | LeetCode 539 |
>
> </details>

### Tries {#tries}

A trie stores words along shared paths, so every prefix query costs time proportional to the length of the prefix. See [tries](/tries).

> [!DEEPER] Problem list
>
> <details><summary>The 10 problems</summary>
>
> **Round 1**
>
> | Problem | Level | LeetCode |
> |---|---|---|
> | [The longest shared beginning](/tries-problems-1#lc14) | Easy | LeetCode 14 |
> | [Prefix dictionary](/tries-problems-1#lc208) | Medium | LeetCode 208 |
> | [Dictionary with wildcard dots](/tries-problems-2#lc211) | Medium | LeetCode 211 |
> | [Shared prefix of two number lists](/tries-problems-2#lc3043) | Medium | LeetCode 3043 |
> | [Three suggestions per keystroke](/tries-problems-3#lc1268) | Medium | LeetCode 1268 |
> | [Dropping nested folders](/tries-problems-3#lc1233) | Medium | LeetCode 1233 |
>
> **Round 2**
>
> | Problem | Level | LeetCode |
> |---|---|---|
> | [Many words in a letter grid](/tries-problems-4#lc212) | Hard | LeetCode 212 |
> | [A folder tree in memory: mkdir, write, read and ls](/tries-problems-5#lc588) | Hard | LeetCode 588 |
> | [Completions by search count](/tries-problems-6#lc642) | Hard | LeetCode 642 |
> | [Pairs forming a palindrome](/tries-problems-7#lc336) | Hard | LeetCode 336 |
>
> </details>

### Strings {#strings}

String problems mix scanning, comparison and construction, and some call for a matching algorithm that avoids restarting after a mismatch. The matching methods are in [string matching](/string-matching).

> [!DEEPER] Problem list
>
> <details><summary>The 19 problems</summary>
>
> **Round 1**
>
> | Problem | Level | LeetCode |
> |---|---|---|
> | [Reading a Roman numeral](/strings-problems-1#lc13) | Easy | LeetCode 13 |
> | [Adding two binary strings](/strings-problems-1#lc67) | Easy | LeetCode 67 |
> | [Adding two decimal strings](/strings-problems-1#lc415) | Easy | LeetCode 415 |
> | [The label of a spreadsheet column](/strings-problems-2#lc168) | Easy | LeetCode 168 |
> | [The number of a spreadsheet column](/strings-problems-2#lc171) | Easy | LeetCode 171 |
> | [Vowel stretches with all 5 vowels](/strings-problems-2#lc2062) | Easy | LeetCode 2062 |
> | [The first place a word appears in a text](/strings-problems-3#lc28) | Easy | LeetCode 28 |
> | [Is one word a rotation of the other](/strings-problems-3#lc796) | Easy | LeetCode 796 |
> | [Is the word a block written again and again](/strings-problems-3#lc459) | Easy | LeetCode 459 |
>
> **Round 2**
>
> | Problem | Level | LeetCode |
> |---|---|---|
> | [A number as a Roman numeral](/strings-problems-4#lc12) | Medium | LeetCode 12 |
> | [Reading an integer from text](/strings-problems-4#lc8) | Medium | LeetCode 8 |
> | [Writing a string in zigzag rows and reading them back](/strings-problems-5#lc6) | Medium | LeetCode 6 |
> | [Describing the previous term aloud, n times](/strings-problems-5#lc38) | Medium | LeetCode 38 |
> | [Multiplying two numbers given as digit strings](/strings-problems-6#lc43) | Medium | LeetCode 43 |
> | [Checking whether text is a valid IPv4 or IPv6 address](/strings-problems-6#lc468) | Medium | LeetCode 468 |
> | [Justifying lines of text to a fixed width](/strings-problems-7#lc68) | Hard | LeetCode 68 |
> | [A number in English words](/strings-problems-8#lc273) | Hard | LeetCode 273 |
> | [A palindrome by adding in front](/strings-problems-9#lc214) | Hard | LeetCode 214 |
> | [The largest block arrangement](/strings-problems-10#lc761) | Hard | LeetCode 761 |
>
> </details>

### Segment and Fenwick Trees {#segment-and-fenwick-trees}

These two trees answer range queries and point updates in logarithmic time, which is what a plain prefix array cannot do once values change. See [segment trees and Fenwick trees](/segment-trees-and-fenwick-trees).

> [!DEEPER] Problem list
>
> <details><summary>The 4 problems</summary>
>
> **Round 1**
>
> | Problem | Level | LeetCode |
> |---|---|---|
> | [Closest value at least x away](/segment-and-fenwick-trees-problems-1#lc2817) | Medium | LeetCode 2817 |
> | [Left more than double the right](/segment-and-fenwick-trees-problems-2#lc493) | Hard | LeetCode 493 |
> | [Planks between posts on a road](/segment-and-fenwick-trees-problems-3#lc3161) | Hard | LeetCode 3161 |
>
> **Round 2**
>
> | Problem | Level | LeetCode |
> |---|---|---|
> | [The outline of a row of buildings](/segment-and-fenwick-trees-problems-4#lc218) | Hard | LeetCode 218 |
>
> </details>

### Grid Flood Fill {#grid-flood-fill}

A grid is a graph whose cells are joined to their neighbours, and a flood fill from one cell finds its whole region. The traversals are taught in [graph traversal](/graph-traversal).

> [!DEEPER] Problem list
>
> <details><summary>The 11 problems</summary>
>
> **Round 1**
>
> | Problem | Level | LeetCode |
> |---|---|---|
> | [Repaint a region](/grid-flood-fill-problems-1#lc733) | Easy | LeetCode 733 |
> | [Fence around the land](/grid-flood-fill-problems-1#lc463) | Easy | LeetCode 463 |
> | [How many separate patches?](/grid-flood-fill-problems-2#lc200) | Medium | LeetCode 200 |
> | [How big is the biggest patch?](/grid-flood-fill-problems-2#lc695) | Medium | LeetCode 695 |
> | [How many ships are on the board?](/grid-flood-fill-problems-3#lc419) | Medium | LeetCode 419 |
> | [How many different island shapes?](/grid-flood-fill-problems-3#lc694) | Medium | LeetCode 694 |
>
> **Round 2**
>
> | Problem | Level | LeetCode |
> |---|---|---|
> | [Capture the enclosed regions](/grid-flood-fill-problems-4#lc130) | Medium | LeetCode 130 |
> | [Rain that reaches both seas](/grid-flood-fill-problems-4#lc417) | Medium | LeetCode 417 |
> | [One click on a mine board](/grid-flood-fill-problems-5#lc529) | Medium | LeetCode 529 |
> | [The biggest island after one flip](/grid-flood-fill-problems-6#lc827) | Hard | LeetCode 827 |
> | [Longest climbing path in a grid](/grid-flood-fill-problems-7#lc329) | Hard | LeetCode 329 |
>
> </details>

### Shortest Steps by BFS {#shortest-steps-by-bfs}

When every move costs the same, breadth-first search reaches each cell or state in the fewest steps, and starting from several sources at once is a common variation. See [graph traversal](/graph-traversal).

> [!DEEPER] Problem list
>
> <details><summary>The 15 problems</summary>
>
> **Round 1**
>
> | Problem | Level | LeetCode |
> |---|---|---|
> | [When has every fruit spoiled?](/shortest-steps-by-bfs-problems-1#lc994) | Medium | LeetCode 994 |
> | [How far is the nearest zero?](/shortest-steps-by-bfs-problems-1#lc542) | Medium | LeetCode 542 |
> | [How far is the nearest door?](/shortest-steps-by-bfs-problems-2#lc286) | Medium | LeetCode 286 |
> | [A clear path with diagonals](/shortest-steps-by-bfs-problems-2#lc1091) | Medium | LeetCode 1091 |
> | [The nearest exit of a maze](/shortest-steps-by-bfs-problems-3#lc1926) | Medium | LeetCode 1926 |
> | [A board game with jumps](/shortest-steps-by-bfs-problems-3#lc909) | Medium | LeetCode 909 |
>
> **Round 2**
>
> | Problem | Level | LeetCode |
> |---|---|---|
> | [Fewest knight moves to a square](/shortest-steps-by-bfs-problems-4#lc1197) | Medium | LeetCode 1197 |
> | [Fewest turns to open a combination lock](/shortest-steps-by-bfs-problems-4#lc752) | Medium | LeetCode 752 |
> | [Can the rolling ball stop at the target?](/shortest-steps-by-bfs-problems-5#lc490) | Medium | LeetCode 490 |
> | [Shortest bridge between two islands](/shortest-steps-by-bfs-problems-5#lc934) | Medium | LeetCode 934 |
> | [Fewest one-letter changes from one word to another](/shortest-steps-by-bfs-problems-6#lc127) | Hard | LeetCode 127 |
> | [Every shortest chain of one-letter changes](/shortest-steps-by-bfs-problems-6#lc126) | Hard | LeetCode 126 |
> | [Fewest buses from one stop to another](/shortest-steps-by-bfs-problems-7#lc815) | Hard | LeetCode 815 |
> | [Shortest path through a grid when you may break k walls](/shortest-steps-by-bfs-problems-8#lc1293) | Hard | LeetCode 1293 |
> | [Best empty plot by total walking distance](/shortest-steps-by-bfs-problems-9#lc317) | Hard | LeetCode 317 |
>
> </details>

### Graph Traversal {#graph-traversal}

These problems visit a graph by depth-first or breadth-first search to test reachability, copy a structure or find connected groups. The two searches are in [graph traversal](/graph-traversal).

> [!DEEPER] Problem list
>
> <details><summary>The 9 problems</summary>
>
> **Round 1**
>
> | Problem | Level | LeetCode |
> |---|---|---|
> | [Is there a route between two junctions](/graph-traversal-problems-1#lc1971) | Easy | LeetCode 1971 |
> | [Copy a whole network](/graph-traversal-problems-1#lc133) | Medium | LeetCode 133 |
> | [How many friend circles?](/graph-traversal-problems-2#lc547) | Medium | LeetCode 547 |
> | [Can every room be opened?](/graph-traversal-problems-2#lc841) | Medium | LeetCode 841 |
> | [Two sides for a network](/graph-traversal-problems-3#lc785) | Medium | LeetCode 785 |
> | [Split people into two groups](/graph-traversal-problems-3#lc886) | Medium | LeetCode 886 |
>
> **Round 2**
>
> | Problem | Level | LeetCode |
> |---|---|---|
> | [Answering ratio questions from a chain of known ratios](/graph-traversal-problems-4#lc399) | Medium | LeetCode 399 |
> | [One trip that uses every ticket, alphabetically first](/graph-traversal-problems-5#lc332) | Hard | LeetCode 332 |
> | [Links whose failure splits the network](/graph-traversal-problems-6#lc1192) | Hard | LeetCode 1192 |
>
> </details>

### Topological Sort {#topological-sort}

When tasks depend on other tasks, a topological order puts every task after the ones it needs, and a cycle shows that no order exists. See [topological sort and strongly connected components](/topological-sort-and-scc).

> [!DEEPER] Problem list
>
> <details><summary>The 7 problems</summary>
>
> **Round 1**
>
> | Problem | Level | LeetCode |
> |---|---|---|
> | [Can all tasks be finished?](/topological-sort-problems-1#lc207) | Medium | LeetCode 207 |
> | [An order for the tasks](/topological-sort-problems-1#lc210) | Medium | LeetCode 210 |
> | [Recipes we can cook](/topological-sort-problems-2#lc2115) | Medium | LeetCode 2115 |
> | [The alphabet behind a sorted list](/topological-sort-problems-3#lc269) | Hard | LeetCode 269 |
>
> **Round 2**
>
> | Problem | Level | LeetCode |
> |---|---|---|
> | [Earliest finish of tasks with prerequisites, run in parallel](/topological-sort-problems-4#lc2050) | Hard | LeetCode 2050 |
> | [Shortest round trip that picks up every coin, reaching 2 steps away](/topological-sort-problems-5#lc2603) | Hard | LeetCode 2603 |
> | [A spreadsheet whose formulas follow their inputs](/topological-sort-problems-6#lc631) | Hard | LeetCode 631 |
>
> </details>

### Union-Find {#union-find}

Union-find keeps track of groups that merge over time, answering whether two items are already together in almost constant time. See [union-find](/union-find).

> [!DEEPER] Problem list
>
> <details><summary>The 8 problems</summary>
>
> **Round 1**
>
> | Problem | Level | LeetCode |
> |---|---|---|
> | [The road that closes a loop](/union-find-problems-1#lc684) | Medium | LeetCode 684 |
> | [Do these edges make a tree](/union-find-problems-1#lc261) | Medium | LeetCode 261 |
> | [The fewest cables to move](/union-find-problems-2#lc1319) | Medium | LeetCode 1319 |
> | [Taking stones off the board](/union-find-problems-2#lc947) | Medium | LeetCode 947 |
> | [Records of the same person](/union-find-problems-3#lc721) | Medium | LeetCode 721 |
> | [The smallest string by swaps](/union-find-problems-3#lc1202) | Medium | LeetCode 1202 |
>
> **Round 2**
>
> | Problem | Level | LeetCode |
> |---|---|---|
> | [Islands that appear one square at a time](/union-find-problems-4#lc305) | Hard | LeetCode 305 |
> | [Which infected machine to clean](/union-find-problems-5#lc924) | Hard | LeetCode 924 |
>
> </details>

### Weighted Graphs {#weighted-graphs}

Edges with costs call for Dijkstra's algorithm, Bellman-Ford or a minimum spanning tree, depending on whether the goal is a route or a connection of everything. The tree algorithms are in [minimum spanning trees](/minimum-spanning-trees).

> [!DEEPER] Problem list
>
> <details><summary>The 6 problems</summary>
>
> **Round 1**
>
> | Problem | Level | LeetCode |
> |---|---|---|
> | [When every city has heard](/weighted-graphs-problems-1#lc743) | Medium | LeetCode 743 |
> | [The route with the smallest effort](/weighted-graphs-problems-1#lc1631) | Medium | LeetCode 1631 |
> | [Cheapest trip, at most k stops](/weighted-graphs-problems-2#lc787) | Medium | LeetCode 787 |
> | [Cheapest wiring of all the points](/weighted-graphs-problems-2#lc1584) | Medium | LeetCode 1584 |
> | [Water trapped on a 2D height map](/weighted-graphs-problems-3#lc407) | Hard | LeetCode 407 |
>
> **Round 2**
>
> | Problem | Level | LeetCode |
> |---|---|---|
> | [Fewest arrow changes to reach the corner](/weighted-graphs-problems-4#lc1368) | Hard | LeetCode 1368 |
>
> </details>

### Greedy {#greedy}

A greedy method takes the locally best choice at each step, and the work lies in knowing why that choice is safe. See [greedy algorithms](/greedy-algorithms).

> [!DEEPER] Problem list
>
> <details><summary>The 17 problems</summary>
>
> **Round 1**
>
> | Problem | Level | LeetCode |
> |---|---|---|
> | [Match cookies to children](/greedy-problems-1#lc455) | Easy | LeetCode 455 |
> | [Most units in the truck](/greedy-problems-1#lc1710) | Easy | LeetCode 1710 |
> | [Plant more flowers](/greedy-problems-1#lc605) | Easy | LeetCode 605 |
> | [Change at a lemonade stall](/greedy-problems-1#lc860) | Easy | LeetCode 860 |
> | [Can the frog reach the end?](/greedy-problems-2#lc55) | Medium | LeetCode 55 |
> | [Fewest hops to the end](/greedy-problems-2#lc45) | Medium | LeetCode 45 |
> | [Collect every price rise](/greedy-problems-3#lc122) | Medium | LeetCode 122 |
> | [Which stop starts the trip?](/greedy-problems-3#lc134) | Medium | LeetCode 134 |
>
> **Round 2**
>
> | Problem | Level | LeetCode |
> |---|---|---|
> | [Fewest slots with a cool-down](/greedy-problems-4#lc621) | Medium | LeetCode 621 |
> | [Cut into parts that share no letter](/greedy-problems-4#lc763) | Medium | LeetCode 763 |
> | [One swap for the largest number](/greedy-problems-5#lc670) | Medium | LeetCode 670 |
> | [Brackets with wildcards](/greedy-problems-5#lc678) | Medium | LeetCode 678 |
> | [Fewest swaps to balance a bracket string](/greedy-problems-6#lc1963) | Medium | LeetCode 1963 |
> | [Fewest candies for a row of rated children](/greedy-problems-7#lc135) | Hard | LeetCode 135 |
> | [Fewest taps that water the whole garden](/greedy-problems-8#lc1326) | Hard | LeetCode 1326 |
> | [Cheapest swaps to equalise 2 baskets](/greedy-problems-9#lc2561) | Hard | LeetCode 2561 |
> | [Guess the hidden word by elimination](/greedy-problems-10#lc843) | Hard | LeetCode 843 |
>
> </details>

### Intervals and Sweep Line {#intervals-and-sweep-line}

Intervals are sorted by an endpoint, or swept from left to right while a count of open intervals is kept. See [intervals and sweep line](/intervals-and-sweep-line).

> [!DEEPER] Problem list
>
> <details><summary>The 12 problems</summary>
>
> **Round 1**
>
> | Problem | Level | LeetCode |
> |---|---|---|
> | [Can I attend every meeting?](/intervals-and-sweep-line-problems-1#lc252) | Easy | LeetCode 252 |
> | [Join overlapping time ranges](/intervals-and-sweep-line-problems-1#lc56) | Medium | LeetCode 56 |
> | [Add a range to a sorted list](/intervals-and-sweep-line-problems-2#lc57) | Medium | LeetCode 57 |
> | [Common parts of two lists](/intervals-and-sweep-line-problems-2#lc986) | Medium | LeetCode 986 |
> | [Earliest common free slot](/intervals-and-sweep-line-problems-3#lc1229) | Medium | LeetCode 1229 |
> | [Fewest ranges to remove](/intervals-and-sweep-line-problems-3#lc435) | Medium | LeetCode 435 |
>
> **Round 2**
>
> | Problem | Level | LeetCode |
> |---|---|---|
> | [How many meeting rooms?](/intervals-and-sweep-line-problems-4#lc253) | Medium | LeetCode 253 |
> | [Fewest groups of ranges](/intervals-and-sweep-line-problems-4#lc2406) | Medium | LeetCode 2406 |
> | [Does the shuttle ever overflow?](/intervals-and-sweep-line-problems-5#lc1094) | Medium | LeetCode 1094 |
> | [Booking without a clash](/intervals-and-sweep-line-problems-5#lc729) | Medium | LeetCode 729 |
> | [Fewest arrows for all balloons](/intervals-and-sweep-line-problems-6#lc452) | Medium | LeetCode 452 |
> | [Gaps when nobody is busy](/intervals-and-sweep-line-problems-7#lc759) | Hard | LeetCode 759 |
>
> </details>

### Bit Manipulation {#bit-manipulation}

Bit operations test, set and clear single bits, and XOR cancels equal values, which gives compact answers to counting and pairing problems. See [bit manipulation](/bit-manipulation).

> [!DEEPER] Problem list
>
> <details><summary>The 10 problems</summary>
>
> **Round 1**
>
> | Problem | Level | LeetCode |
> |---|---|---|
> | [The value with no partner](/bit-manipulation-problems-1#lc136) | Easy | LeetCode 136 |
> | [The absent number in 0 to n](/bit-manipulation-problems-1#lc268) | Easy | LeetCode 268 |
> | [How many bits are on](/bit-manipulation-problems-1#lc191) | Easy | LeetCode 191 |
> | [A table of bits on, 0 to n](/bit-manipulation-problems-1#lc338) | Easy | LeetCode 338 |
> | [Is it a power of 2?](/bit-manipulation-problems-2#lc231) | Easy | LeetCode 231 |
> | [Mirror the 32 bits](/bit-manipulation-problems-2#lc190) | Easy | LeetCode 190 |
> | [Is it a power of 4?](/bit-manipulation-problems-2#lc342) | Easy | LeetCode 342 |
> | [Adding 2 numbers without plus](/bit-manipulation-problems-3#lc371) | Medium | LeetCode 371 |
> | [Division by shifting](/bit-manipulation-problems-3#lc29) | Medium | LeetCode 29 |
>
> **Round 2**
>
> | Problem | Level | LeetCode |
> |---|---|---|
> | [Fewest power-of-2 steps to 0](/bit-manipulation-problems-4#lc2571) | Medium | LeetCode 2571 |
>
> </details>

### Backtracking {#backtracking}

Backtracking builds every candidate one choice at a time and abandons a partial candidate as soon as it cannot work. See [backtracking](/backtracking).

> [!DEEPER] Problem list
>
> <details><summary>The 20 problems</summary>
>
> **Round 1**
>
> | Problem | Level | LeetCode |
> |---|---|---|
> | [Every case variant of a string](/backtracking-problems-1#lc784) | Medium | LeetCode 784 |
> | [Every selection from a list](/backtracking-problems-1#lc78) | Medium | LeetCode 78 |
> | [Every different selection from a list with repeats](/backtracking-problems-2#lc90) | Medium | LeetCode 90 |
> | [Every set of k numbers out of 1 to n](/backtracking-problems-2#lc77) | Medium | LeetCode 77 |
> | [Every arrangement of distinct numbers](/backtracking-problems-3#lc46) | Medium | LeetCode 46 |
> | [Every different arrangement when values repeat](/backtracking-problems-3#lc47) | Medium | LeetCode 47 |
> | [Coin piles that add up to a target, each coin value reusable](/backtracking-problems-4#lc39) | Medium | LeetCode 39 |
> | [Coin piles from a list with repeats, each coin used once](/backtracking-problems-4#lc40) | Medium | LeetCode 40 |
>
> **Round 2**
>
> | Problem | Level | LeetCode |
> |---|---|---|
> | [Every letter string that a row of phone digits can spell](/backtracking-problems-5#lc17) | Medium | LeetCode 17 |
> | [Every well formed string of n bracket pairs](/backtracking-problems-5#lc22) | Medium | LeetCode 22 |
> | [Every way to cut a digit string into a valid IP address](/backtracking-problems-6#lc93) | Medium | LeetCode 93 |
> | [Every way to cut a string into palindrome pieces](/backtracking-problems-6#lc131) | Medium | LeetCode 131 |
> | [A word hidden in a letter grid](/backtracking-problems-7#lc79) | Medium | LeetCode 79 |
> | [Four equal sides from all the sticks](/backtracking-problems-7#lc473) | Medium | LeetCode 473 |
> | [Queens that never attack each other](/backtracking-problems-8#lc51) | Hard | LeetCode 51 |
> | [Count the queen layouts](/backtracking-problems-8#lc52) | Hard | LeetCode 52 |
> | [Complete a 9 by 9 digit grid](/backtracking-problems-9#lc37) | Hard | LeetCode 37 |
> | [Fewest removals to valid brackets](/backtracking-problems-10#lc301) | Hard | LeetCode 301 |
> | [Every way to cut a string into dictionary words](/backtracking-problems-11#lc140) | Hard | LeetCode 140 |
> | [Settling shared debts with the fewest payments](/backtracking-problems-12#lc465) | Hard | LeetCode 465 |
>
> </details>

### DP One Dimension {#dp-one-dimension}

When the answer for size n depends on a few smaller answers, one array indexed by size is enough, and often only the last few entries need to be kept. See [dynamic programming](/dynamic-programming).

> [!DEEPER] Problem list
>
> <details><summary>The 15 problems</summary>
>
> **Round 1**
>
> | Problem | Level | LeetCode |
> |---|---|---|
> | [Ways to climb the stairs](/dp-one-dimension-problems-1#lc70) | Easy | LeetCode 70 |
> | [The n-th Fibonacci number, by memo and by table](/dp-one-dimension-problems-1#lc509) | Easy | LeetCode 509 |
> | [Loot without touching neighbours](/dp-one-dimension-problems-2#lc198) | Medium | LeetCode 198 |
> | [Loot in a circle of houses](/dp-one-dimension-problems-2#lc213) | Medium | LeetCode 213 |
> | [Picking values whose neighbours vanish](/dp-one-dimension-problems-3#lc740) | Medium | LeetCode 740 |
> | [Reading a digit string as letters](/dp-one-dimension-problems-3#lc91) | Medium | LeetCode 91 |
>
> **Round 2**
>
> | Problem | Level | LeetCode |
> |---|---|---|
> | [Cheapest passes to cover the travel days](/dp-one-dimension-problems-4#lc983) | Medium | LeetCode 983 |
> | [Painting a row of houses so that neighbours differ](/dp-one-dimension-problems-4#lc256) | Medium | LeetCode 256 |
> | [The largest product of a contiguous block](/dp-one-dimension-problems-5#lc152) | Medium | LeetCode 152 |
> | [Taxi rides along a road for the most money](/dp-one-dimension-problems-5#lc2008) | Medium | LeetCode 2008 |
> | [Buying and selling shares with a rest day](/dp-one-dimension-problems-6#lc309) | Medium | LeetCode 309 |
> | [Choosing jobs that do not overlap for the most pay](/dp-one-dimension-problems-7#lc1235) | Hard | LeetCode 1235 |
> | [Best profit with at most 2 trades](/dp-one-dimension-problems-8#lc123) | Hard | LeetCode 123 |
> | [Best profit with at most k trades](/dp-one-dimension-problems-8#lc188) | Hard | LeetCode 188 |
> | [Frog crossing a river of stones](/dp-one-dimension-problems-9#lc403) | Hard | LeetCode 403 |
>
> </details>

### DP Knapsack {#dp-knapsack}

These problems choose items, with or without repetition, to reach a target amount, and the table is indexed by the amount. The pattern is in [dynamic programming patterns](/dynamic-programming-patterns).

> [!DEEPER] Problem list
>
> <details><summary>The 7 problems</summary>
>
> **Round 1**
>
> | Problem | Level | LeetCode |
> |---|---|---|
> | [Fewest coins for an amount](/dp-knapsack-problems-1#lc322) | Medium | LeetCode 322 |
> | [Fewest perfect squares that add up to a number](/dp-knapsack-problems-1#lc279) | Medium | LeetCode 279 |
> | [Ways to pay an amount](/dp-knapsack-problems-2#lc518) | Medium | LeetCode 518 |
> | [Cutting a string into dictionary words](/dp-knapsack-problems-2#lc139) | Medium | LeetCode 139 |
> | [Two equal halves](/dp-knapsack-problems-3#lc416) | Medium | LeetCode 416 |
> | [Signs that reach a target](/dp-knapsack-problems-3#lc494) | Medium | LeetCode 494 |
>
> **Round 2**
>
> | Problem | Level | LeetCode |
> |---|---|---|
> | [Two equal groups with the closest sums](/dp-knapsack-problems-4#lc2035) | Hard | LeetCode 2035 |
>
> </details>

### DP Strings and Sequences {#dp-strings-and-sequences}

The table is indexed by positions in one or two sequences, and each cell depends on its neighbours in the table. See [dynamic programming patterns](/dynamic-programming-patterns).

> [!DEEPER] Problem list
>
> <details><summary>The 12 problems</summary>
>
> **Round 1**
>
> | Problem | Level | LeetCode |
> |---|---|---|
> | [The longest rising run](/dp-strings-and-sequences-problems-1#lc300) | Medium | LeetCode 300 |
> | [Growing a word one letter at a time](/dp-strings-and-sequences-problems-1#lc1048) | Medium | LeetCode 1048 |
> | [What two words share, in order](/dp-strings-and-sequences-problems-2#lc1143) | Medium | LeetCode 1143 |
> | [The fewest edits](/dp-strings-and-sequences-problems-2#lc72) | Medium | LeetCode 72 |
> | [Shuffling two words into a third](/dp-strings-and-sequences-problems-3#lc97) | Medium | LeetCode 97 |
>
> **Round 2**
>
> | Problem | Level | LeetCode |
> |---|---|---|
> | [Boxes inside boxes](/dp-strings-and-sequences-problems-4#lc354) | Hard | LeetCode 354 |
> | [Counting ways to spell a word](/dp-strings-and-sequences-problems-5#lc115) | Hard | LeetCode 115 |
> | [Matching with ? and *](/dp-strings-and-sequences-problems-6#lc44) | Hard | LeetCode 44 |
> | [Does the pattern with dots and stars match the whole text?](/dp-strings-and-sequences-problems-7#lc10) | Hard | LeetCode 10 |
> | [Cutting a word into palindromes with the fewest cuts](/dp-strings-and-sequences-problems-8#lc132) | Hard | LeetCode 132 |
> | [Palindromes of length five hidden in a digit string](/dp-strings-and-sequences-problems-9#lc2484) | Hard | LeetCode 2484 |
> | [Ways to build a target from columns](/dp-strings-and-sequences-problems-10#lc1639) | Hard | LeetCode 1639 |
>
> </details>

### DP Grids {#dp-grids}

The table is the grid itself, and each cell is computed from the cell above and the cell to the left. See [dynamic programming patterns](/dynamic-programming-patterns).

> [!DEEPER] Problem list
>
> <details><summary>The 6 problems</summary>
>
> **Round 1**
>
> | Problem | Level | LeetCode |
> |---|---|---|
> | [Paths across a grid](/dp-grids-problems-1#lc62) | Medium | LeetCode 62 |
> | [Paths across a grid with blocked cells](/dp-grids-problems-1#lc63) | Medium | LeetCode 63 |
> | [Cheapest route across a grid](/dp-grids-problems-2#lc64) | Medium | LeetCode 64 |
> | [Best path down a triangle](/dp-grids-problems-2#lc120) | Medium | LeetCode 120 |
> | [The largest square of ones](/dp-grids-problems-3#lc221) | Medium | LeetCode 221 |
>
> **Round 2**
>
> | Problem | Level | LeetCode |
> |---|---|---|
> | [Most cherries on a round trip](/dp-grids-problems-4#lc741) | Hard | LeetCode 741 |
>
> </details>

### DP Intervals and Trees {#dp-intervals-and-trees}

The state is a range of the input, or a node of a tree, and larger states combine the answers of smaller ranges or of the children. See [dynamic programming patterns](/dynamic-programming-patterns).

> [!DEEPER] Problem list
>
> <details><summary>The 9 problems</summary>
>
> **Round 1**
>
> | Problem | Level | LeetCode |
> |---|---|---|
> | [How many search trees can n keys form?](/dp-intervals-and-trees-problems-1#lc96) | Medium | LeetCode 96 |
> | [Robbing houses on a tree](/dp-intervals-and-trees-problems-1#lc337) | Medium | LeetCode 337 |
> | [A palindrome hidden in a word](/dp-intervals-and-trees-problems-2#lc516) | Medium | LeetCode 516 |
> | [Pop a row of bulbs for the most coins](/dp-intervals-and-trees-problems-3#lc312) | Hard | LeetCode 312 |
>
> **Round 2**
>
> | Problem | Level | LeetCode |
> |---|---|---|
> | [Fewest turns of a stamping printer](/dp-intervals-and-trees-problems-4#lc664) | Hard | LeetCode 664 |
> | [Most points when removing coloured boxes](/dp-intervals-and-trees-problems-5#lc546) | Hard | LeetCode 546 |
> | [Fewest cameras to watch every node](/dp-intervals-and-trees-problems-6#lc968) | Hard | LeetCode 968 |
> | [Fewest roads to turn round, for every capital](/dp-intervals-and-trees-problems-7#lc2858) | Hard | LeetCode 2858 |
> | [Cheapest order of stick cuts](/dp-intervals-and-trees-problems-8#lc1547) | Hard | LeetCode 1547 |
>
> </details>
## A practice plan {#practice-plan}

**Order.** Take the patterns in order, since later ones lean on earlier ones: graph searches use queues and hash sets, and DP on trees needs tree recursion. Read the theory chapter, do Round 1 of its pattern, and move on. Start Round 2 only after the last theory chapter. Within a list, do the Easy problems first, and leave the 95 Hard problems until the Medium ones feel routine.

**Pace.** Three new problems a day, six days a week, covers the 516 problems in 29 weeks. Round 1 holds 265 problems and takes about 15 weeks, and Round 2 holds 251 and takes about 14. Give a new problem about 25 minutes to find an approach. With none by then, read its chapter up to the key observation, close it and try again the next day; if still stuck, read the whole solution, close it and write your own from memory.

**Spacing.** Solve each problem again from a blank file 1, 7 and 30 days after the first solve (Figure 1). A smooth re-solve takes a few minutes, and a rough one sends the problem back to the start of the schedule. At three new problems a day, this adds about 9 short re-solves a day.

![A timeline with four points: day 0, first solve; day 1, re-solve; day 7, re-solve; day 30, re-solve. Below the segments, the gaps: plus 1 day, plus 6 days, plus 23 days.](figures/review-schedule.svg)

*Figure 1. The re-solve schedule for one problem. The gaps grow as the problem becomes familiar.*

**Notes.** After each problem, write two lines: the signal that points to the technique, and the mistake you made. Before an interview, reread these notes.

**Mock interviews.** Once a week, take an unseen Medium problem on a finished pattern and solve it in 45 minutes, thinking aloud: restate the problem, give a brute force and its cost, improve it, code it, and test it by hand on a small case. Interviewers judge the explanation as well as the code.

**Language.** This series uses C, which LeetCode accepts, but C has no library hash map or heap, so many people interview in C++, Java or Python. See [Java interview and viva questions](/java-interview-and-viva-questions) for Java and the [C practice workbook](/c-practice-workbook) for more C.

<Quiz id="q5" />

<Quiz id="q6" />

## Checking yourself {#self-assessment}

Solving a problem once says little about an interview. After each attempt, ask four questions:

1. Did I name the technique before coding?
2. Did I finish within about 25 minutes, without a hint?
3. Can I state the time and space cost, and why?
4. Did my code pass the edge cases on its first run?

A yes scores a point. A problem is learned when it scores 4 on two re-solves in a row, and a pattern is done when you can name the technique of each of its problems from the statement within a couple of minutes.

The same edge cases recur across the lists: an empty input or one element, all values equal, zeros and negatives, overflow of a fixed-width integer, duplicates, sorted or reverse-sorted input, a list with a cycle, a disconnected graph, a tree that is a single path.

To test yourself on a whole pattern, hide the titles, open five of its problem pages at random and name the technique from the statement alone. Hesitating on one pattern tells you which theory chapter to reread.

<Quiz id="q7" />

**Exercise.** Name the technique for each situation, and the signal that points to it.

1. An online game receives scores all day and must show the best few at any moment.
2. A school lists pairs of classes where the first must be taken before the second, and wants one valid order for a whole programme.
3. A search box must say at once whether any word in a dictionary starts with the letters typed so far.
4. A shop owner has daily sales for a year and answers many questions of the form "how much was sold between day $a$ and day $b$?".

> [!SOLUTION] Show solution
>
> 1. A [heap](#heaps) that holds the best few scores. Each new score is compared with the smallest kept one, and the signal is a request for the largest few in a stream.
> 2. A [topological sort](#topological-sort). "First before second" describes a directed graph, and the sort fails exactly when the graph has a cycle, in which case no order exists.
> 3. A [trie](#tries). Many prefix queries on shared words point to a trie, and each query costs the length of what was typed.
> 4. [Prefix sums](#prefix-sums). The total up to each day is stored once, and any range is then the difference of two stored values.

The [exam practice chapter](/dsa-exam-practice) comes next, with mixed exam-style problems from the whole series and worked solutions.
