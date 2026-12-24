---
title: "DP One Dimension, Round 2, 7: Scheduling Jobs for Maximum Profit"
slug: "dp-one-dimension-problems-7"
date: "2026-12-24"
updated: "2026-12-24"
description: "Choose non-overlapping jobs, each with a start, an end and a pay, for the largest total pay. Sort by end time, make the best pay of a prefix the state, and find the look-back cell with a binary search."
tags: [data-structures, algorithms, interview-problems, dp-one-dimension, c]
series: "Data Structures and Algorithms"
series_order: 332
teaches: [lc1235-maximum-profit-in-job-scheduling]
mentions: [overlapping-subproblems, optimal-substructure, memoization, tabulation]
prerequisites: [dynamic-programming, dp-one-dimension-problems-6]
merged_from: []
---

Every dynamic programming problem in this series starts by naming a **state**, the smallest piece of the problem whose answer can be stored, and a recurrence that builds a bigger state from smaller ones (see [designing the state](/dynamic-programming#state-design) and [memoization and tabulation](/dynamic-programming#memo-and-table)). In the [previous chapter](/dp-one-dimension-problems-6#lc309) the state was a position together with one of three situations, and each cell read only the cell just before it, so a few variables were enough. In this chapter the cell for one job has to read a cell far back in the table, and the position of that cell is found with a [binary search](/binary-search#lower-upper). The chapter has one problem, scheduling jobs for the largest total pay.

## Choosing jobs that do not overlap for the most pay {#lc1235}

Practise it on LeetCode: 1235. Maximum Profit in Job Scheduling.

There are $m$ jobs, and $m$ can be as large as 50000. Job $i$ runs from time $s_i$ to time $e_i$ with $s_i < e_i$, and it pays $p_i$ rupees. Times can be as large as one billion, and every pay is between 1 and 10000. Only one job can be done at a time, so two chosen jobs must not overlap in time. A job may start at the exact moment another one ends. The task is to choose jobs for the largest total pay.

Our example has five jobs, written as (start, end, pay): (4, 7, 40), (1, 4, 30), (7, 10, 60), (3, 5, 25) and (6, 9, 45). After sorting them by end time we name them A = (1, 4, 30), B = (3, 5, 25), C = (4, 7, 40), D = (6, 9, 45) and E = (7, 10, 60). The best choice is A, C and E, which pay 30 + 40 + 60 = 130 and touch each other at times 4 and 7. Job D pays 45, more than C, but it runs until time 9 and blocks E, so A with D gives only 75 and B with D gives 70.

When every job pays the same, the [greedy rule for activity selection](/greedy-algorithms#activity-selection) (always finish the job that ends first) is enough. With different pays that rule breaks, because a job that ends early can be worth much less than a longer one. A table is needed, and the first question is what its index should be.

### Brute force {#lc1235-brute}

For each job in turn, the brute force tries both choices: skip it, or take it if it does not overlap a job already taken. Two jobs overlap when each one starts before the other ends, so touching jobs are allowed. The answer is the better of the two branches. Every subset of the jobs is explored, so the search tree has $2^m$ leaves, and the overlap test costs up to $m$ more steps at each take.

The program in the box below counts calls. On our five jobs it makes 38 calls. For the counting test it builds chains in which every job overlaps its neighbours, and the calls grow by a factor of about 11 for every 5 extra jobs: 375 calls for 10 jobs, 4179 for 15 and 46366 for 20. With 50000 jobs the number of subsets is far beyond anything a computer can enumerate.

<details><summary>Brute force program</summary>

```c title="jobs_brute.c"
#include <stdio.h>

#ifndef JOB_DEFINED
#define JOB_DEFINED
struct job {
    int s, e, pay;   /* from s to e */
};
#endif

static long calls;    /* how many times choose() was entered */

/* does job i overlap a job already taken? (end == start is fine) */
static int overlaps(const struct job j[], const int taken[],
                    int m, int i)
{
    int k;

    for (k = 0; k < m; k++)
        if (taken[k] && j[k].s < j[i].e && j[i].s < j[k].e)
            return 1;
    return 0;
}

/* job i onwards: skip it, or take it when it fits; the best of both */
static int choose(const struct job j[], int taken[],
                  int m, int i)
{
    int skip, take;

    calls++;
    if (i == m)
        return 0;
    skip = choose(j, taken, m, i + 1);
    if (overlaps(j, taken, m, i))
        return skip;
    taken[i] = 1;
    take = j[i].pay + choose(j, taken, m, i + 1);
    taken[i] = 0;
    return take > skip ? take : skip;
}

int best_pay_brute(const struct job j[], int m)
{
    int taken[64], k;

    for (k = 0; k < m; k++)
        taken[k] = 0;
    return choose(j, taken, m, 0);
}

int main(void)
{
    struct job j[] = {{4, 7, 40}, {1, 4, 30}, {7, 10, 60}, {3, 5, 25}, {6, 9, 45}};
    struct job many[25];
    int m, k, got;

    got = best_pay_brute(j, 5);
    printf("best_pay_brute = %d, %ld calls\n", got, calls);
    for (m = 10; m <= 20; m += 5) {
        for (k = 0; k < m; k++) {
            many[k].s = k;
            many[k].e = k + 2;    /* every job overlaps its neighbours */
            many[k].pay = 1;
        }
        calls = 0;
        got = best_pay_brute(many, m);
        printf("%d jobs: %ld calls (best %d)\n", m, calls, got);
    }
    return 0;
}
```

```text output-of="jobs_brute.c"
best_pay_brute = 130, 38 calls
10 jobs: 375 calls (best 5)
15 jobs: 4179 calls (best 8)
20 jobs: 46366 calls (best 10)
```

</details>

<Quiz id="q1" />

### The key observation {#lc1235-idea}

Sort the jobs by **end time**. Then the state can be a prefix of that order: $\text{best}[i]$ is the largest pay that can be earned using only the first $i$ jobs of the sorted list, and $\text{best}[0] = 0$.

To fill $\text{best}[i]$, look at the $i$-th job. There are two choices. If it is skipped, the best pay is $\text{best}[i-1]$. If it is taken, the pay is its own pay plus the best pay from jobs that finish by its start time. Because the list is sorted by end time, the jobs that end by time $s$ are exactly the first $k$ jobs of the list for some $k$. A single number $k$ therefore describes everything that is compatible with the job, and the take branch is $\text{best}[k] + p$. The recurrence is

$$\text{best}[i] = \max\bigl(\text{best}[i-1],\ \text{best}[k] + p_i\bigr), \qquad k = \text{number of jobs with } e \le s_i.$$

The answer is $\text{best}[m]$. Sorting by start time would not work, because the jobs compatible with a given job would then be scattered through the list instead of forming a prefix.

Two details matter. The test is $e \le s$ because a job that ends exactly when another starts is allowed. And the cell $\text{best}[k]$ can be far from $\text{best}[i-1]$, so the whole table has to be kept. Times reach one billion, so the table cannot be indexed by time as in a problem about days; the sorted jobs themselves are the index. To find $k$ quickly, note that the end times of the sorted jobs are in increasing order, so $k$ can be found by a binary search that counts how many end times are at most $s_i$.

<Quiz id="q2" />

### The solution in C {#lc1235-code}

The function sorts the jobs by end time with `qsort`, fills the table from $i = 1$ to $m$, and returns the last cell. The helper `ended_by` is the binary search that counts the jobs among `j[0..m-1]` that end by time `t`; it is in the Full program box below, with the comparator `by_end` and the helper `big`.

The binary search in `ended_by` differs slightly from the one that looks for a key. It does not look for a value; it counts the entries that are at most `t`. The count is always somewhere in `lo..hi`. When `j[mid].e <= t`, job `mid` and every job before it end in time, so the count is at least `mid + 1` and `lo` moves there. Otherwise job `mid` and every job after it end too late, so the count is at most `mid` and `hi` moves there. The loop stops when `lo == hi`, and that common value is the count. This is the same idea as a [lower bound search](/binary-search#lower-upper), written for the condition "ends by `t`". Each round halves the range, so a search over $m$ entries takes about $\log_2 m$ rounds.

Two index conventions need care. The table `best` is 1-based, so `best[i]` covers the first $i$ jobs, while the array `j` is 0-based, so the $i$-th job is `j[i - 1]`. The search is given only the jobs before it, `j[0..i-2]`, which is why it is called with `i - 1`. Jobs after job $i$ in sorted order end no earlier than it does, so they could never end by its start, and leaving them out changes nothing.

```c id="lc1235-core"
/* the most pay from jobs that do not overlap (end == start is fine) */
int best_pay(struct job j[], int m)
{
    int *best = malloc((m + 1) * sizeof *best);
    int i, k, take, ans;

    qsort(j, m, sizeof j[0], by_end);  /* by end */
    best[0] = 0;               /* best[i]: first i jobs */
    for (i = 1; i <= m; i++) {
        k = ended_by(j, i - 1, j[i - 1].s);
        take = best[k] + j[i - 1].pay;  /* take it */
        best[i] = big(best[i - 1], take);
    }
    ans = best[m];
    free(best);
    return ans;
}
```

<details><summary>Full program</summary>

```c title="jobs.c"
#include <stdio.h>
#include <stdlib.h>

#ifndef JOB_DEFINED
#define JOB_DEFINED
struct job {
    int s, e, pay;   /* from s to e */
};
#endif

static int by_end(const void *p, const void *q)
{
    const struct job *a = p, *b = q;

    return a->e - b->e;
}

static int big(int a, int b)
{
    return a > b ? a : b;
}

/* how many of the sorted jobs j[0..m-1] end by time t (end <= t) */
static int ended_by(const struct job j[], int m, int t)
{
    int lo = 0, hi = m, mid;  /* count in lo..hi */

    while (lo < hi) {
        mid = (lo + hi) / 2;
        if (j[mid].e <= t)
            lo = mid + 1;  /* mid ends in time */
        else
            hi = mid;      /* mid runs too late */
    }
    return lo;
}

/* the most pay from jobs that do not overlap (end == start is fine) */
int best_pay(struct job j[], int m)
{
    int *best = malloc((m + 1) * sizeof *best);
    int i, k, take, ans;

    qsort(j, m, sizeof j[0], by_end);  /* by end */
    best[0] = 0;               /* best[i]: first i jobs */
    for (i = 1; i <= m; i++) {
        k = ended_by(j, i - 1, j[i - 1].s);
        take = best[k] + j[i - 1].pay;  /* take it */
        best[i] = big(best[i - 1], take);
    }
    ans = best[m];
    free(best);
    return ans;
}

int main(void)
{
    struct job j[] = {{4, 7, 40}, {1, 4, 30}, {7, 10, 60}, {3, 5, 25}, {6, 9, 45}};

    printf("best_pay = %d\n", best_pay(j, 5));
    return 0;
}
```

</details>

```text id="lc1235-out" output-of="jobs.c"
best_pay = 130
```

<SeeLink src="verify/see/jobs.c" output="lc1235-out" label="Step through this in See" />

### Trace on our example {#lc1235-trace}

Sorted by end time, the ends are 4, 5, 7, 9 and 10. Here is what the loop does for each job.

1. Job A = (1, 4, 30). No job precedes it, so $k = 0$. Taking it gives $0 + 30 = 30$, skipping gives 0, and $\text{best}[1] = 30$.
2. Job B = (3, 5, 25). Only A precedes it and A ends at 4, which is after B starts at 3, so $k = 0$. Taking B gives 25 and skipping gives 30, so $\text{best}[2] = 30$.
3. Job C = (4, 7, 40). A ends at 4, and B ends at 5. The search ends with $k = 1$, so only A fits before C. Taking C gives $30 + 40 = 70$, against 30 for skipping, so $\text{best}[3] = 70$.
4. Job D = (6, 9, 45). A and B end by 6 and C ends at 7, so $k = 2$. Taking D gives $30 + 45 = 75$, against 70 for skipping, so $\text{best}[4] = 75$.
5. Job E = (7, 10, 60). A, B and C all end by 7, so $k = 3$ and C counts because its end equals E's start. Taking E gives $70 + 60 = 130$, against 75 for skipping, so $\text{best}[5] = 130$.

The table is $0, 30, 30, 70, 75, 130$, and the program prints 130 as the answer. For job E the binary search starts with the four earlier end times 4, 5, 7 and 9. The middle probe looks at 7, which is at most 7, so the count is at least 3. The next probe looks at 9, which is too late, so the count is exactly 3. The trace box shows every probe of every search.

<details><summary>Trace of the run</summary>

```text id="lc1235-trace" output-of="jobs_trace.c"
sorted by end: (1,4,30) (3,5,25) (4,7,40) (6,9,45) (7,10,60)
start: best[0]=0
i=1 job (1,4,30):
  ended_by(first 0 jobs, t=1): lo=0 hi=0 | k=0
  take=best[0]+30=0+30=30 skip=best[0]=0 -> best[1]=30
i=2 job (3,5,25):
  ended_by(first 1 jobs, t=3): lo=0 hi=1 | mid=0 end=4 > t -> lo=0 hi=0 | k=0
  take=best[0]+25=0+25=25 skip=best[1]=30 -> best[2]=30
i=3 job (4,7,40):
  ended_by(first 2 jobs, t=4): lo=0 hi=2 | mid=1 end=5 > t -> lo=0 hi=1 | mid=0 end=4 <= t -> lo=1 hi=1 | k=1
  take=best[1]+40=30+40=70 skip=best[2]=30 -> best[3]=70
i=4 job (6,9,45):
  ended_by(first 3 jobs, t=6): lo=0 hi=3 | mid=1 end=5 <= t -> lo=2 hi=3 | mid=2 end=7 > t -> lo=2 hi=2 | k=2
  take=best[2]+45=30+45=75 skip=best[3]=70 -> best[4]=75
i=5 job (7,10,60):
  ended_by(first 4 jobs, t=7): lo=0 hi=4 | mid=2 end=7 <= t -> lo=3 hi=4 | mid=3 end=9 > t -> lo=3 hi=3 | k=3
  take=best[3]+60=70+60=130 skip=best[4]=75 -> best[5]=130
answer: 130
```

</details>

<Quiz id="q3" />

### Cost and edge cases {#lc1235-cost}

**Time.** Sorting costs $O(m \log m)$. The loop runs $m$ times, and each round does one binary search over at most $m$ end times, which is about $\log_2 m$ halving steps, followed by constant work. The loop is also $O(m \log m)$, so the total is $O(m \log m)$. For $m = 50000$ the logarithm is about 16, so the work is below one million steps. Replacing the binary search by a scan backwards for the last job that ends by the start would cost up to $m$ steps per job, which is about $m^2 = 2.5 \times 10^9$ steps for 50000 jobs and is too slow for most limits. The binary search is what makes this problem fast.

**Space.** The table has $m + 1$ cells, so the extra memory is $O(m)$.

**Edge cases.**

- No jobs: the loop does not run and the answer is $\text{best}[0] = 0$.
- One job: the answer is its pay.
- Two overlapping jobs, such as (1, 3, 5) and (2, 4, 9): the better one, 9.
- Two jobs that touch, such as (1, 3, 5) and (3, 4, 9): both can be taken, giving 14.
- The same job three times, such as three copies of (2, 5, 7): only one copy fits, so the answer is 7.
- One long job against several short ones: (1, 10, 100) against (1, 3, 30), (4, 6, 30) and (7, 9, 30) gives 100, because 100 beats 90. The table compares these two values directly.
- Several jobs with the same end time: the order among them after sorting is arbitrary, and the answer does not change.
- Large values: times up to one billion fit in an `int`, and the code never computes $e - s$ for the data. With the comparator `a->e - b->e` the difference of two ends below one billion also fits. The total pay of 50000 jobs of 10000 each is $5 \times 10^8$, which fits in an `int` as well.

> [!NOTE] Interview corner
> **What to say aloud.** "Sort the jobs by end time. Let best[i] be the most pay from the first i sorted jobs. For job i I either skip it, giving best[i - 1], or take it, giving its pay plus best[k], where k is the number of jobs that end by its start, found with a binary search on the end times. That gives O(m log m) time and O(m) memory, and the answer is best[m]."
>
> **Usual follow-ups.**
> 1. All pays equal: the greedy rule of finishing the earliest-ending job first is enough, and no table is needed.
> 2. Which jobs were chosen: record in each cell whether taking won, then walk back from $i = m$. After a take, move to $k$. After a skip, move to $i - 1$.
> 3. Sorting by start time instead: a symmetric table from the right, where each cell is the better of skipping the job or taking it and then continuing from the first job that starts at or after its end. This also needs a binary search.
> 4. Why not index by time as in the day-by-day problems: times reach one billion, so a table by time cannot be allocated, and the jobs themselves must be the index.
>
> **Classic mistakes.** Sorting by start time and expecting a prefix. Using $e < s$ in the search, which stops a job from following another that ends exactly when it starts; on the example this would make E lose C and give 90 in place of 130. Mixing the 1-based table with the 0-based array. Scanning backwards instead of using a binary search, which gives $O(m^2)$. Forgetting $\text{best}[0] = 0$.

<Quiz id="q4" />

## Making the past a prefix {#closing}

The problem looked like a choice among subsets, with $2^m$ possibilities. Sorting by end time turned the compatible jobs of every job into a prefix of the list, and the state became the number of jobs considered so far. The recurrence takes the larger of skipping a job and taking it on top of the best prefix that ends in time, and a binary search finds that prefix in $O(\log m)$ steps. The result is an $O(m \log m)$ algorithm for a problem whose brute force is exponential.

The same order trick appears wherever items have a start and an end: choose an order that makes the earlier part of the problem a prefix, and the state follows from it.

<Quiz id="q5" />
