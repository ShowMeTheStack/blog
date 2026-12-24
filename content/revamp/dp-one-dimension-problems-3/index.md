---
title: "DP One Dimension 3: Picking Values Whose Neighbours Vanish and Counting Decodings"
slug: "dp-one-dimension-problems-3"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two one-dimension dynamic programming problems that reduce to the house robber loop: picking values whose neighbours vanish, and counting the ways to read a digit string as letters."
tags: [data-structures, algorithms, interview-problems, dp-one-dimension, c]
series: "Data Structures and Algorithms"
series_order: 159
teaches: [lc740-delete-and-earn, lc91-decode-ways]
mentions: [coin-change-count-ways]
prerequisites: [dynamic-programming, dp-one-dimension-problems-2]
merged_from: []
---

Dynamic programming on one dimension names the answer for a prefix of the input, writes the answer for the next prefix in terms of one or two earlier answers, and keeps only those one or two values. The [chapter on dynamic programming](/dynamic-programming#state-design) set out the four parts of such a solution: the state, the recurrence, the base case and the order of filling. The [house robber](/dynamic-programming#house-robber) loop and its [two variants](/dp-one-dimension-problems-2#lc198) are the template for this chapter, because both problems below turn out to be that loop wearing a different story.

The first problem is a game in which picking a number deletes its neighbours from the list. The second asks in how many ways a string of digits can be read as letters.

## Picking values whose neighbours vanish {#lc740}

Practise it on LeetCode: 740. Delete and Earn.

You are given a list of positive integers, each between 1 and 1000. A move picks a value `v` that is still in the list and earns `v` points. After the pick, every copy of `v - 1` and every copy of `v + 1` is removed from the list. The other copies of `v` stay, so they can be picked later and each earns `v` again. The game continues until the list is empty, and the task is to find the largest total of points.

Take the list 5, 1, 3, 5, 3, 3, 6. Picking 3 three times earns 9 points and removes nothing, because the list holds no 2 and no 4. Picking 5 twice earns 10 points and removes the 6, and picking 1 earns 1 point. The total is 9 + 10 + 1 = 20. Picking 6 first looks tempting, but it removes both 5s, and then 6 + 9 + 1 = 16 is all that remains reachable.

### Brute force {#lc740-brute}

The direct approach plays the game in every possible way. For each value still present, take its points, delete the neighbours, play on recursively, put everything back and remember the best result. This is correct because it tries every order of picks.

The cost is the problem. Two different orders of picking the same set of values are explored separately, so with `k` different values that are not neighbours of each other the number of calls grows like the number of orderings of `k` values. The program below counts the calls: the list above takes 27 calls, 4 different values take 65, 6 take 1957, 8 take 109601, and 10 different values already need 9864101 calls. A list can hold up to 1000 different values, so this approach stops being usable almost at once.

<details><summary>Brute force program</summary>

```c title="pick_earn_brute.c"
#include <stdio.h>

#define MAXV 1000

static unsigned long calls;

/* play the game every possible way: pick a value still present,
   earn all its copies, its neighbours vanish, then play on */
int play(int cnt[], int top)
{
    int best = 0, v, c, cm, cp, got;

    calls++;
    for (v = 1; v <= top; v++)
        if (cnt[v] > 0) {
            c = cnt[v];
            cm = cnt[v - 1];
            cp = cnt[v + 1];
            cnt[v] = 0;
            cnt[v - 1] = 0;
            cnt[v + 1] = 0;
            got = v * c + play(cnt, top);
            cnt[v] = c;
            cnt[v - 1] = cm;
            cnt[v + 1] = cp;
            if (got > best)
                best = got;
        }
    return best;
}

int pick_earn_brute(const int a[], int n)
{
    int cnt[MAXV + 2], v, i, top = 0;

    for (v = 0; v <= MAXV + 1; v++)
        cnt[v] = 0;
    for (i = 0; i < n; i++) {
        cnt[a[i]]++;
        if (a[i] > top)
            top = a[i];
    }
    return play(cnt, top);
}

int main(void)
{
    int a[] = {5, 1, 3, 5, 3, 3, 6};
    int b[12], k, m, best;

    calls = 0;
    best = pick_earn_brute(a, 7);
    printf("pick_earn_brute = %d, %lu calls\n", best, calls);
    for (m = 4; m <= 10; m += 2) {
        for (k = 0; k < m; k++)
            b[k] = 2 * k + 1;     /* 1 3 5 ... no two neighbours */
        calls = 0;
        pick_earn_brute(b, m);
        printf("%d different values: %lu calls\n", m, calls);
    }
    return 0;
}
```

```text output-of="pick_earn_brute.c"
pick_earn_brute = 20, 27 calls
4 different values: 65 calls
6 different values: 1957 calls
8 different values: 109601 calls
10 different values: 9864101 calls
```

</details>

### The key observation {#lc740-idea}

Two observations remove almost all of that work.

First, the order of the picks does not matter, and once a value `v` is picked, all of its copies should be taken together. Its neighbours `v - 1` and `v + 1` are gone after the first pick, so nothing can stop the other copies from being picked, and each earns `v`. Every value `v` is therefore worth `v` times the number of its copies. Call this `points[v]`. For our list, the values 1 to 6 are worth 1, 0, 9, 0, 10 and 6.

Second, picking value `v` rules out `v - 1` and `v + 1`. This is the house robber rule: robbing house `v` rules out its two neighbouring houses. Put the values in a row indexed from 1 to the largest value, with `points[v]` as the loot in house `v`, and the game is the house robber problem. With `best(v)` the most points available from the values up to `v`, the recurrence is

$$\text{best}(v) = \max\bigl(\text{best}(v-1),\ \text{best}(v-2) + \text{points}[v]\bigr).$$

The first choice skips value `v`. The second takes it, which is allowed only if `v - 1` was skipped, so it builds on `best(v - 2)`. The recurrence reads two earlier answers, so two variables are enough.

<Quiz id="q1" />

### The solution in C {#lc740-code}

The solution runs two passes. The first pass fills an array `pts` indexed by value, adding each number to its own cell so that `pts[v]` ends up as `v` times the count, and it records the largest value `top`. The second pass is the house robber loop over the values 1 to `top`. The variable `prev1` holds `best(v - 1)` and `prev2` holds `best(v - 2)`. In the loop, `now` first becomes the take option `prev2 + pts[v]`, then the skip option `prev1` replaces it when that is larger, and finally the two variables slide forward by one value.

The initialiser `= {0}` sets every cell of `pts` to zero, so values that do not occur are worth nothing and are skipped automatically. The loop stops at `top` instead of at `MAXV`, which makes a list of three small numbers cost only a few steps.

```c id="lc740-core"
#define MAXV 1000

/* pick a value v: earn v, and every v-1 and v+1 vanishes.
   Values are 1..MAXV; the best total of points. */
int pick_earn(const int a[], int n)
{
    int pts[MAXV + 1] = {0};    /* no points yet */
    int prev2 = 0, prev1 = 0, now, v, top = 0, i;

    for (i = 0; i < n; i++) {
        pts[a[i]] += a[i];    /* copies together */
        if (a[i] > top)
            top = a[i];
    }
    for (v = 1; v <= top; v++) {
        now = prev2 + pts[v];     /* take value v */
        if (prev1 > now)
            now = prev1;          /* or skip it */
        prev2 = prev1;
        prev1 = now;
    }
    return prev1;
}
```

<details><summary>Full program</summary>

```c title="pick_earn.c"
#include <stdio.h>

#define MAXV 1000

/* pick a value v: earn v, and every v-1 and v+1 vanishes.
   Values are 1..MAXV; the best total of points. */
int pick_earn(const int a[], int n)
{
    int pts[MAXV + 1] = {0};    /* no points yet */
    int prev2 = 0, prev1 = 0, now, v, top = 0, i;

    for (i = 0; i < n; i++) {
        pts[a[i]] += a[i];    /* copies together */
        if (a[i] > top)
            top = a[i];
    }
    for (v = 1; v <= top; v++) {
        now = prev2 + pts[v];     /* take value v */
        if (prev1 > now)
            now = prev1;          /* or skip it */
        prev2 = prev1;
        prev1 = now;
    }
    return prev1;
}

int main(void)
{
    int a[] = {5, 1, 3, 5, 3, 3, 6};

    printf("pick_earn = %d\n", pick_earn(a, 7));
    return 0;
}
```

</details>

```text id="lc740-out" output-of="pick_earn.c"
pick_earn = 20
```

<SeeLink src="verify/see/pick_earn.c" output="lc740-out" label="Step through this in See" />

### Trace on our example {#lc740-trace}

Pass 1 adds each number into its cell. The 5 at position 0 makes `pts[5]` equal 5, and the second 5 at position 3 raises it to 10. The three 3s raise `pts[3]` through 3, 6 and 9, and `top` ends at 6 because of the last element. The points per value are therefore 1, 0, 9, 0, 10 and 6.

Pass 2 starts with both variables at 0 and walks over the values.

- At `v = 1`, take gives 0 + 1 = 1 and skip gives 0, so `now` is 1.
- At `v = 2`, the cell is empty. Take gives 0 and skip gives 1, so the answer stays 1.
- At `v = 3`, take gives `prev2` plus 9, which is 1 + 9 = 10 and beats the skip value 1.
- At `v = 4`, the cell is empty again. Here `prev2` is 1, so take gives 1 and skip keeps 10.
- At `v = 5`, take gives 10 + 10 = 20 and skip gives 10, so the answer becomes 20.
- At `v = 6`, take gives 10 + 6 = 16 and skip gives 20, so the 6 is skipped and the answer stays 20.

The final value of `prev1` is 20, which matches the hand count. The trace below shows the same steps as the program prints them.

<details><summary>Trace of the run</summary>

```text id="lc740-trace" output-of="pick_earn_trace.c"
i=0 a[i]=5: pts[5]=5 top=5
i=1 a[i]=1: pts[1]=1 top=5
i=2 a[i]=3: pts[3]=3 top=5
i=3 a[i]=5: pts[5]=10 top=5
i=4 a[i]=3: pts[3]=6 top=5
i=5 a[i]=3: pts[3]=9 top=5
i=6 a[i]=6: pts[6]=6 top=6
points per value: pts[1]=1 pts[2]=0 pts[3]=9 pts[4]=0 pts[5]=10 pts[6]=6
start: prev2=0 prev1=0
v=1 pts[v]=1: take=0+1=1 skip=0 now=1  then prev2=0 prev1=1
v=2 pts[v]=0: take=0+0=0 skip=1 now=1  then prev2=1 prev1=1
v=3 pts[v]=9: take=1+9=10 skip=1 now=10  then prev2=1 prev1=10
v=4 pts[v]=0: take=1+0=1 skip=10 now=10  then prev2=10 prev1=10
v=5 pts[v]=10: take=10+10=20 skip=10 now=20  then prev2=10 prev1=20
v=6 pts[v]=6: take=10+6=16 skip=20 now=20  then prev2=20 prev1=20
answer: 20
```

</details>

### Cost and edge cases {#lc740-cost}

**Time and space.** The first pass visits each of the `n` numbers once. The second pass visits the values 1 to `top`, and `top` is at most 1000, with constant work per value. The total time is $O(n + \text{MAXV})$. The array `pts` needs 1001 cells and the loop adds two variables, so the memory is $O(\text{MAXV})$. For a list of 20000 numbers that is about 21000 steps, against the factorial growth of the brute force. The second pass does not depend on `n`, so 20000 copies of one value still use a single cell.

**Edge cases.**

- An empty list gives 0, because `top` stays 0 and the loop never runs.
- A single value gives itself: the list 7 gives 7.
- Copies never block each other. The list 3, 3, 3 gives 9.
- Neighbouring values exclude each other. For 2 and 3 the larger one wins, so the answer is 3.
- Values that are not neighbours are all taken. For 4, 4, 6, 6 the answer is 20.
- A greedy rule that always takes the biggest bucket fails. For 1, 1, 1, 2, 2, 3 the buckets are worth 3, 4 and 3, and taking the 4 removes both others. The best choice skips the 2s and takes 3 + 3 = 6.
- Overflow does not occur. At most 20000 copies of 1000 give at most 20 million, far below the largest `int`.

> [!NOTE] Interview corner
> **What to say aloud.** Group the copies, since value `v` is worth `v` times its count. Picking `v` forbids `v - 1` and `v + 1`, so the problem is the house robber over the values, with $\text{best}(v) = \max(\text{best}(v-1),\ \text{best}(v-2) + \text{points}[v])$. Two variables, one pass over the values up to `top`, time $O(n + \text{top})$ and memory $O(\text{top})$.
>
> **Usual follow-ups.** What if the values go up to a billion? Sort the distinct values. When the previous distinct value is not `v - 1`, the two values do not interact and the answer simply adds. How do you report which values were picked? Keep the whole table instead of two variables and walk back from the end. What if picking `v` also removed `v - 2` and `v + 2`? The take option then builds on the answer three values back. What about negative numbers? Drop them, since picking them never helps.
>
> **Classic mistakes.** Treating each copy as its own house, which makes equal copies forbid each other. Counting copies instead of points when filling the buckets, which forgets the factor `v`. Making the bucket array one cell too small: values up to `MAXV` need `MAXV + 1` cells. Starting the loop at 0 when the statement excludes 0.

<Quiz id="q2" />

## Reading a digit string as letters {#lc91}

Practise it on LeetCode: 91. Decode Ways.

A string of digits is to be read as a message in which 1 stands for A, 2 for B and so on up to 26 for Z. The string is cut into pieces of one or two digits, each piece must be a number from 1 to 26, and a piece may not start with 0. The task is to count the different ways to cut the string.

Take the string 11106. It can be read as 1, 1, 10, 6 and also as 11, 10, 6, so there are 2 readings. Cutting it as 1, 1, 1, 0, 6 fails, since 0 alone is not a letter, and 1, 1, 1, 06 fails because 06 starts with a zero. The zeros are the trap in this problem: a 0 is only usable as the second digit of 10 or 20.

### Brute force {#lc91-brute}

Try every cut from the left. At position `i`, read one digit and continue from `i + 1`, and when two digits form a number up to 26, read both and continue from `i + 2`. A 0 at the current position ends that branch with no readings, and reaching the end of the string counts as one complete reading.

The recursion branches twice at most positions, and the same suffix is solved again and again, as in the Fibonacci recursion. For 11106 the program makes 11 calls. For a string of twenty 1s it makes 28656 calls to find 10946 readings, and every extra digit multiplies the work by roughly 1.6.

<details><summary>Brute force program</summary>

```c title="decode_brute.c"
#include <stdio.h>

static unsigned long calls;

/* ways to read s[i..]: try one digit, then two digits */
int count_from(const char *s, int i)
{
    int ways = 0, v;

    calls++;
    if (s[i] == '\0')
        return 1;
    if (s[i] == '0')
        return 0;
    ways = count_from(s, i + 1);
    if (s[i + 1] != '\0') {
        v = (s[i] - '0') * 10 + (s[i + 1] - '0');
        if (v <= 26)
            ways += count_from(s, i + 2);
    }
    return ways;
}

int decode_brute(const char *s)
{
    return count_from(s, 0);
}

int main(void)
{
    const char *t = "11111111111111111111";
    int ways;

    calls = 0;
    ways = decode_brute("11106");
    printf("11106: %d ways, %lu calls\n", ways, calls);
    calls = 0;
    ways = decode_brute(t);
    printf("twenty 1s: %d ways, %lu calls\n", ways, calls);
    return 0;
}
```

```text output-of="decode_brute.c"
11106: 2 ways, 11 calls
twenty 1s: 10946 ways, 28656 calls
```

</details>

### The key observation {#lc91-idea}

Look at how any reading ends. Its last piece is either the last digit alone or the last two digits together. Let `ways(i)` be the number of readings of the first `i` digits. Then

- the last digit alone adds `ways(i - 1)`, provided that digit is not 0;
- the last two digits add `ways(i - 2)`, provided they form a number from 10 to 26.

The two cases cover every reading exactly once, so `ways(i)` is the sum of the contributions that are allowed. An empty prefix has one reading, the empty one, so `ways(0)` is 1. Each value depends on the two before it, which is the same shape as the stairs and the houses.

<Quiz id="q3" />

### The solution in C {#lc91-code}

The code keeps `prev1` as `ways(i - 1)` and `prev2` as `ways(i - 2)`. It starts with `prev1` equal to 1 for the empty prefix and `prev2` equal to 0 as a harmless value, since no pair exists for the first digit. Each iteration builds `now` from zero. The test `s[i - 1] != '0'` adds the single-digit case. The pair case builds the two-digit number `v` from the last two characters, and the condition `v >= 10 && v <= 26` rejects a leading zero and anything above Z. Then the variables slide.

It decodes four strings, and the last two show the zero trap: 06 has no reading, and 100 has none either, because the final 0 can only pair with a 1 or a 2 and the 10 would leave a 0 behind.

```c id="lc91-core"
int decode(const char *s)
{
    int n = (int)strlen(s), prev1 = 1, prev2 = 0;
    int now, v, i;
    /* prev1: ways for i-1 digits, prev2: for i-2 */

    for (i = 1; i <= n; i++) {
        now = 0;
        if (s[i - 1] != '0')    /* digit alone */
            now += prev1;
        if (i >= 2) {           /* last two digits */
            v = (s[i - 2] - '0') * 10
                + (s[i - 1] - '0');
            if (v >= 10 && v <= 26)
                now += prev2;
        }
        prev2 = prev1;
        prev1 = now;
    }
    return prev1;
}
```

<details><summary>Full program</summary>

```c title="decode.c"
#include <stdio.h>
#include <string.h>

/* ways to read digits as letters, 1 is A, 26 is Z */
int decode(const char *s)
{
    int n = (int)strlen(s), prev1 = 1, prev2 = 0;
    int now, v, i;
    /* prev1: ways for i-1 digits, prev2: for i-2 */

    for (i = 1; i <= n; i++) {
        now = 0;
        if (s[i - 1] != '0')    /* digit alone */
            now += prev1;
        if (i >= 2) {           /* last two digits */
            v = (s[i - 2] - '0') * 10
                + (s[i - 1] - '0');
            if (v >= 10 && v <= 26)
                now += prev2;
        }
        prev2 = prev1;
        prev1 = now;
    }
    return prev1;
}

int main(void)
{
    printf("decode(11106) = %d\n", decode("11106"));
    printf("decode(226) = %d\n", decode("226"));
    printf("decode(06) = %d\n", decode("06"));
    printf("decode(100) = %d\n", decode("100"));
    return 0;
}
```

</details>

```text id="lc91-out" output-of="decode.c"
decode(11106) = 2
decode(226) = 3
decode(06) = 0
decode(100) = 0
```

<SeeLink src="verify/see/decode.c" output="lc91-out" label="Step through this in See" />

### Trace on our example {#lc91-trace}

The loop begins with `prev1` equal to 1 and `prev2` equal to 0. The string is 11106.

- The first digit is 1. It stands alone, so `now` is 1.
- The second digit is 1. Alone it adds `prev1`, which is 1. The pair 11 is allowed and adds `prev2`, which is 1, so `now` is 2.
- The third digit is 1. Alone it adds 2 and the pair 11 adds 1, so `now` is 3.
- The fourth digit is 0. Alone it is not allowed. The pair 10 is allowed and adds `prev2`, which is 2, so `now` is 2. The readings that survive are exactly those where this 0 is glued to the 1 before it.
- The fifth digit is 6. Alone it adds `prev1`, which is 2. The pair would be the number 6 with a leading zero, which is rejected, so `now` stays 2.

The answer is 2, matching the two readings found by hand.

<details><summary>Trace of the run</summary>

```text id="lc91-trace" output-of="decode_trace.c"
start: prev1=1 prev2=0
i=1 digit=1: alone ok, now=1  then prev2=1 prev1=1
i=2 digit=1: alone ok, now=1 pair=11 ok, now=2  then prev2=1 prev1=2
i=3 digit=1: alone ok, now=2 pair=11 ok, now=3  then prev2=2 prev1=3
i=4 digit=0: alone no (zero) pair=10 ok, now=2  then prev2=3 prev1=2
i=5 digit=6: alone ok, now=2 pair=6 no  then prev2=2 prev1=2
answer: 2
```

</details>

### Cost and edge cases {#lc91-cost}

**Time and space.** The loop makes one pass over the `n` digits with constant work per digit, so the time is $O(n)$ and the memory is $O(1)$: two variables. The brute force needed 28656 calls for twenty digits, while this loop needs 20 steps.

**Edge cases.**

- A single digit from 1 to 9 has one reading, and "0" alone has none.
- A leading zero ruins the whole string. "06" gives 0, because the zero cannot stand alone and "06" is not a valid piece.
- A zero is only usable after a 1 or a 2. "10" gives 1 and "100" gives 0, because the second 0 has no partner left. "301" gives 0, since the 0 follows a 3.
- Pairs above 26 do not count. "27" gives 1, as 2 and 7, while "226" gives 3.
- A run of ones grows like the Fibonacci numbers: "1111" gives 5.
- Overflow is possible for long strings. A string of 44 ones already has 1134903170 readings, and a few more digits pass the largest `int`, so use a wider type when the length is large.

> [!NOTE] Interview corner
> **What to say aloud.** Every reading ends with a single digit or a pair. Let `ways(i)` count the readings of the first `i` digits. The single digit adds `ways(i - 1)` when it is not 0, and the pair adds `ways(i - 2)` when it lies between 10 and 26. This is the stairs recurrence with two conditions, so two variables give $O(n)$ time and $O(1)$ memory.
>
> **Usual follow-ups.** How would you list every reading? Backtrack along the same two choices, and the count tells you how many to expect. What if the answer must be given modulo a large prime? Reduce after each addition. What if a `*` may stand for any digit? The two conditions then become small tables of counts, but the loop keeps its shape.
>
> **Classic mistakes.** Forgetting that a 0 can never stand alone. Accepting a pair such as 06 because its value is 6, which is why the test is `v >= 10`. Starting `prev1` at 0 instead of 1, which makes every answer 0. Allowing 27 to 99 as pairs.

<Quiz id="q4" />

## Two loops with two variables {#pattern-close}

Both problems reduce to a recurrence that looks back one or two steps. In the first problem the reduction needed an idea: grouping equal values into one cell, after which picking a value excludes its two neighbours just as robbing a house does. In the second problem the idea was to look at how a reading ends and to count the two possible endings. The code that results is short in each case, and its cost is linear in the size of the input after the brute force, which grows like a factorial or a Fibonacci number, has been replaced.

A question to try next: in the first problem, how would the loop change if picking a value `v` also removed `v - 2` and `v + 2`?

<Quiz id="q5" />
