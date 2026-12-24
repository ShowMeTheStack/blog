---
title: "Two Pointers, Round 2, 14: Finding the Celebrity by Elimination"
slug: "two-pointers-problems-14"
date: "2026-12-24"
updated: "2026-12-24"
description: "Find the one person at a party who knows nobody and is known by everybody, using only yes/no questions, by letting two pointers at the ends eliminate one person per question."
tags: [data-structures, algorithms, interview-problems, two-pointers, c]
series: "Data Structures and Algorithms"
series_order: 206
teaches: [lc277-find-the-celebrity]
mentions: [two-pointers, opposite-end-pointers, read-write-pointers, two-sum-sorted]
prerequisites: [array-problem-patterns, two-pointers-problems-13]
merged_from: []
---

The [two-pointers pattern](/array-problem-patterns#two-sum-sorted) puts one index at each end of an array and moves them inwards. Every comparison tells us that one of the two ends cannot be part of the answer, so we drop it and the range shrinks by one. In the earlier chapters the comparison was a sum against a target or the height of a wall. Here the "array" is a row of people at a party, and the comparison is a yes/no question put to a host. The idea is the same: one question, one person eliminated.

This chapter has a single problem, finding the celebrity, and the cost we count is the number of questions asked, since each question is a call to the host.

## Who is the celebrity? {#lc277}

Practise it on LeetCode: 277. Find the Celebrity.

Five people are at a party, numbered 0 to 4. A celebrity is a person who knows nobody else at the party, while everybody else knows them. We cannot see who knows whom. The only thing we can do is ask the host one question at a time, "does person a know person b?", and the host answers yes or no. We must name the celebrity, or report that there is none, using as few questions as possible.

In our program the host is the function `knows(a, b)`. It looks up a hidden table `K`, where `K[a][b]` is 1 when a knows b, and it counts every call in `asked`. In the real problem the table is hidden, and our program keeps it in the file only so that it can run.

In our party person 0 knows persons 1 and 3, person 1 knows only person 3, person 2 knows persons 0 and 3, person 3 knows nobody, and person 4 knows persons 0, 1 and 3. Person 3 knows nobody, and every other person knows person 3, so person 3 is the celebrity. Two celebrities can never exist together, because each would have to know the other, and a celebrity knows nobody.

### Brute force {#lc277-brute}

Test every person x against the whole rule. For each other person y, ask `knows(x, y)`, which must be no, and `knows(y, x)`, which must be yes. Stop at the first failure. The first person who passes every test is the celebrity.

A person who passes needs 2 questions for each of the 4 other people, which is 8 questions. For n people the worst case is about 2 * n * (n - 1) questions. With n = 1000 that is nearly two million calls to the host, which is far too many when each call may be slow or expensive. On our example the brute force asks 14 questions and finds person 3, as the program below shows.

<details><summary>Brute force program</summary>

```c title="celebrity_brute.c"
#include <stdio.h>
#define MAXN 16

/* The same judge as in celebrity.c. */
static int K[MAXN][MAXN] = {
    {0, 1, 0, 1, 0},
    {0, 0, 0, 1, 0},
    {1, 0, 0, 1, 0},
    {0, 0, 0, 0, 0},
    {1, 1, 0, 1, 0}
};
static int asked = 0;

int knows(int a, int b)
{
    asked++;
    return K[a][b];
}

/* Brute force: test every person x against the whole rule, asking
   about every other person y. Up to 2 * n * (n - 1) questions. */
int find_celebrity_brute(int n)
{
    int x, y, ok;
    for (x = 0; x < n; x++) {
        ok = 1;
        for (y = 0; y < n && ok; y++) {
            if (y == x)
                continue;
            if (knows(x, y) || !knows(y, x))
                ok = 0;
        }
        if (ok)
            return x;
    }
    return -1;
}

int main(void)
{
    int c;
    c = find_celebrity_brute(5);
    printf("celebrity: %d, questions asked: %d\n", c, asked);
    return 0;
}
```

```text output-of="celebrity_brute.c"
celebrity: 3, questions asked: 14
```

</details>

### The key observation {#lc277-idea}

Suppose we ask whether a knows b. There are only two answers, and each one removes a person for certain.

- If the answer is yes, a knows somebody, so a cannot be the celebrity, because a celebrity knows nobody.
- If the answer is no, a does not know b, so b cannot be the celebrity, because everybody knows the celebrity.

So one question always eliminates one person, and we do not even have to look at the other one. Put `lo` at person 0 and `hi` at the last person. Ask whether `lo` knows `hi`. On yes, discard `lo` and move it up by one. On no, discard `hi` and move it down by one. After n - 1 questions the pointers meet, and exactly one person is left.

That person is only a candidate. The questions proved that everybody else is not the celebrity. They did not prove that the survivor is one. If nobody at the party knows anybody, every answer is no, `hi` walks down to person 0, and person 0 is not known by anyone. So we finish with a check: ask about the candidate and each other person in both directions, which costs 2 * (n - 1) more questions. The total is at most 3 * n - 3 questions.

<Quiz id="q1" />

### The solution in C {#lc277-code}

The function below is the whole algorithm. The first loop is the elimination, and the second loop is the check. The judge, `knows` and the table, appears in the full program.

The guard `n <= 0` returns -1 at once, because with no people `hi` would start at -1. In the loop `lo < hi` holds, so we never ask a person about themselves. In the check, `i == lo` is skipped for the same reason. The test `knows(lo, i) || !knows(i, lo)` is true when the candidate knows someone, or when someone does not know the candidate. Either one breaks the rule, so we return -1.

```c id="lc277-core"
/* The celebrity among people 0..n-1, or -1 if there is none. A
   celebrity knows nobody and is known by everybody else. */
int find_celebrity(int n)
{
    int lo = 0, hi = n - 1, i;
    if (n <= 0)
        return -1;
    while (lo < hi) {
        if (knows(lo, hi))
            lo++;   /* lo knows hi: lo is out */
        else
            hi--;   /* hi is not known by lo: out */
    }
    /* one is left: check the whole rule */
    for (i = 0; i < n; i++) {
        if (i == lo)
            continue;
        if (knows(lo, i) || !knows(i, lo))
            return -1;
    }
    return lo;
}
```

<details><summary>Full program</summary>

```c title="celebrity.c"
#include <stdio.h>
#define MAXN 16

/* The judge. K[a][b] is 1 when person a knows person b. The only
   way to look at it is the question knows(a, b), and asked counts
   the questions. */
static int K[MAXN][MAXN] = {
    {0, 1, 0, 1, 0},
    {0, 0, 0, 1, 0},
    {1, 0, 0, 1, 0},
    {0, 0, 0, 0, 0},
    {1, 1, 0, 1, 0}
};
static int asked = 0;

int knows(int a, int b)
{
    asked++;
    return K[a][b];
}

/* The celebrity among people 0..n-1, or -1 if there is none. A
   celebrity knows nobody and is known by everybody else. */
int find_celebrity(int n)
{
    int lo = 0, hi = n - 1, i;
    if (n <= 0)
        return -1;
    while (lo < hi) {
        if (knows(lo, hi))
            lo++;   /* lo knows hi: lo is out */
        else
            hi--;   /* hi is not known by lo: out */
    }
    /* one is left: check the whole rule */
    for (i = 0; i < n; i++) {
        if (i == lo)
            continue;
        if (knows(lo, i) || !knows(i, lo))
            return -1;
    }
    return lo;
}

int main(void)
{
    int c;
    c = find_celebrity(5);
    printf("celebrity: %d, questions asked: %d\n", c, asked);
    return 0;
}
```

</details>

```text id="lc277-out" output-of="celebrity.c"
celebrity: 3, questions asked: 12
```

<SeeLink src="verify/see/celebrity.c" output="lc277-out" label="Step through this in See" />

### Trace on our example {#lc277-trace}

The program printed 12 questions on our example. Here is where they come from, one question at a time.

Start with `lo = 0` and `hi = 4`. Question 1 asks whether 0 knows 4. The answer is no, so 4 is out and `hi` becomes 3. Question 2 asks whether 0 knows 3. The answer is yes, so 0 is out and `lo` becomes 1. Question 3 asks whether 1 knows 3. Yes, so 1 is out and `lo` becomes 2. Question 4 asks whether 2 knows 3. Yes again, so 2 is out and `lo` becomes 3. Now `lo` and `hi` are both 3, and the candidate is person 3 after 4 questions, which is n - 1 as promised.

The check takes the remaining 8 questions, two for each of the other four people. Does 3 know 0? No, good. Does 0 know 3? Yes, good. The same pair of answers appears for persons 1, 2 and 4. All eight answers agree with the rule, so the result is that person 3 is the celebrity, with 12 questions in all, against 14 for the brute force. Notice how little of the table was read: most of it was never touched.

<details><summary>Trace of the run</summary>

```text id="lc277-trace" output-of="celebrity_trace.c"
start: lo = 0, hi = 4
question 1: does 0 know 4? no -> 0 does not know 4, so 4 is out, hi = 3
question 2: does 0 know 3? yes -> 0 knows someone, so 0 is out, lo = 1
question 3: does 1 know 3? yes -> 1 knows someone, so 1 is out, lo = 2
question 4: does 2 know 3? yes -> 2 knows someone, so 2 is out, lo = 3
candidate: 3 after 4 questions
question 5: does 3 know 0? no, good
question 6: does 0 know 3? yes, good
question 7: does 3 know 1? no, good
question 8: does 1 know 3? yes, good
question 9: does 3 know 2? no, good
question 10: does 2 know 3? yes, good
question 11: does 3 know 4? no, good
question 12: does 4 know 3? yes, good
result: 3 is the celebrity, 12 questions in all
```

</details>

<Quiz id="q2" />

### Cost and edge cases {#lc277-cost}

**Questions asked.** Each question in the first loop moves `lo` up or `hi` down by one, and the loop stops when they meet. The pointers start n - 1 apart, so the loop asks exactly n - 1 questions. The check asks at most 2 questions for each of the other n - 1 people. The total is at most (n - 1) + 2 * (n - 1) = 3 * n - 3 questions, which is O(n). A random test on parties of up to 16 people never saw more than 45 questions, which is 3 * 15, the bound for n = 16. The brute force needs up to 2 * n * (n - 1) questions, which is O(n^2).

**Memory.** Only `lo`, `hi` and `i` are stored, so the extra space is O(1).

**Edge cases.**

- No people (n = 0): return -1 straight away; the guard exists for this case.
- One person: the loop does not run, the check has nobody to ask about, and person 0 is the celebrity after 0 questions. This follows the usual convention that a lone person trivially satisfies the rule.
- Two people who know each other: nobody is a celebrity. The one question gets yes, the candidate is person 1, and the check finds that person 1 knows person 0, so the answer is -1.
- Nobody knows anybody: every answer is no, the candidate is person 0, and the check fails because nobody knows the candidate.
- Everybody knows everybody: the candidate fails at once, because it knows someone.
- A party where person 1 knows nobody but person 2 does not know person 1: the elimination still ends on person 1. Only the check discovers that the rule is broken. This is the case that shows why the check cannot be skipped.
- Nothing is added or multiplied, so nothing can overflow.

> [!NOTE] Interview corner
> **Say aloud.** "Every question eliminates exactly one person. If lo knows hi, lo is out. Otherwise hi is out. After n - 1 questions one candidate remains, and 2 * (n - 1) more questions confirm or reject it. That is at most 3 * n - 3 questions and constant memory."
>
> **Follow-ups.** Interviewers often expect the one-sweep form: keep a candidate `c = 0`, and for each `i` from 1 to n - 1 set `c = i` when `knows(c, i)` is yes. This is the same elimination with a single moving index, and it also asks n - 1 questions before the check. You can ask fewer questions by remembering answers already given during the elimination, since some of them repeat the check, and a cache is the right answer when each call to `knows` is costly: never ask the same question twice. Finding every person who knows nobody is a different problem, because you must read every row.
>
> **Classic mistakes.** Skipping the final check, which returns a wrong person on a party like person 0 knows person 1 and nobody else. Asking `knows(x, x)`. Reading the table directly instead of asking the host. Forgetting that -1 is a legal answer. Offering the O(n^2) brute force as the final answer when the question budget is the whole point.

<Quiz id="q3" />

## One question, one person out {#wrapup}

The celebrity problem is the two-pointers shape from the array chapter with a question in place of a comparison. Two pointers start at the ends, each answer discards one end, and after n - 1 questions a single candidate is left. A survivor of an elimination is only a candidate, so a final check of 2 * (n - 1) questions decides. At most 3 * n - 3 questions are needed, against about 2 * n^2 for the brute force.

The next chapter closes the pattern with one hard problem, the rain water trapped between walls of different heights.

<Quiz id="q4" />
