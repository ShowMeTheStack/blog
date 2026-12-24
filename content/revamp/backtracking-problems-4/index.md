---
title: "Backtracking 4: Combination Sums with Reuse and Combination Sums Without Reuse"
slug: "backtracking-problems-4"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two coin-pile problems solved by backtracking: listing every pile that reaches a target when each coin value can be reused, and listing every different pile when each coin of a list with repeats is used once."
tags: [data-structures, algorithms, interview-problems, backtracking, c]
series: "Data Structures and Algorithms"
series_order: 155
teaches: [lc39-combination-sum, lc40-combination-sum-ii]
mentions: [state-space-tree, backtracking, pruning, subsets-permutations-generation]
prerequisites: [backtracking, backtracking-problems-3]
merged_from: []
---

The [backtracking chapter](/backtracking#choose-explore-unchoose) builds an answer one choice at a time on a shared array: choose a value, explore everything that can follow, then unchoose it. The [section on combinations](/backtracking#combinations) adds the two ideas that this chapter relies on. A selection is built from a start index so that the same set is never produced in two different orders, and a budget lets the search stop a branch as soon as it cannot succeed. The previous chapters used a start index for [subsets with repeated values](/backtracking-problems-2#lc90) and used flags plus a skip rule for [orderings of repeated values](/backtracking-problems-3#lc47).

Both problems here ask for every pile of coins that adds up to a target amount. In the first problem each coin value can be used as often as we like, and in the second problem the coins come in a list with repeated values and each coin can be used once.

## Coin piles that add up to a target, each coin value reusable {#lc39}

Practise it on LeetCode: 39. Combination Sum.

You are given `m` different coin values, all above 0, in any order, and as many coins of each value as you wish. A target amount is also given. List every pile of coins whose total is exactly the target. Two piles that contain the same coins in another order are the same pile, so each pile is written with its values from smallest to largest, and the piles are listed in dictionary order.

Our example has the coin values 4, 2 and 7, deliberately not sorted, and the target 11. The piles are 2 + 2 + 7 and 4 + 7, so the answer has 2 piles. A quick check shows why the 7 must appear: 4 and 2 are both even, and 11 is odd, so some odd coin has to be in every pile.

### Brute force {#lc39-brute}

A pile is fully described by how many coins of each value it holds. For the value `coin[i]` the count can be anything from 0 up to `target / coin[i]`, because more coins would pass the target. The brute force tries every combination of counts like an odometer, adds up the total and keeps the combinations that hit the target.

On our example the value 4 has 3 choices of count (0 to 2), the value 2 has 6 choices (0 to 5) and the value 7 has 2 choices (0 or 1). That makes 3 * 6 * 2 = 36 combinations to add up, of which 2 are kept. In general the number of combinations is the product of `target / coin[i] + 1` over all values. With the coin values 1 to 5 and the target 30 it is 31 * 16 * 11 * 8 * 7 = 305536. The loop never stops early, even when a partial total has already passed the target.

<details><summary>Brute force program</summary>

```c title="coin_piles_brute.c"
#include <stdio.h>

#define MAXLEN 32

/* Tries every way to choose how many times each coin value is
   used (times[i] runs from 0 to target / coin[i], like an
   odometer) and keeps the ways whose total is exactly target. */
int coin_piles_brute(const int coin[], int m,
                     int target, int out[][MAXLEN])
{
    int times[MAXLEN] = {0}, cnt = 0, i, j, t, total;
    for (;;) {
        total = 0;
        for (i = 0; i < m; i++)
            total += times[i] * coin[i];
        if (total == target) {
            t = 0;
            for (i = 0; i < m; i++)
                for (j = 0; j < times[i]; j++)
                    out[cnt][t++] = coin[i];
            out[cnt][t] = 0;
            cnt++;
        }
        i = m - 1;
        while (i >= 0
               && times[i] == target / coin[i])
            times[i--] = 0;
        if (i < 0)
            break;
        times[i]++;
    }
    return cnt;
}

int main(void)
{
    int coin[] = {4, 2, 7};
    int out[16][MAXLEN];
    int cnt = coin_piles_brute(coin, 3, 11, out), r, j;
    for (r = 0; r < cnt; r++) {
        for (j = 0; out[r][j] != 0; j++)
            printf(j ? " + %d" : "%d", out[r][j]);
        printf(" = 11\n");
    }
    printf("%d piles\n", cnt);
    return 0;
}
```

```text output-of="coin_piles_brute.c"
2 + 2 + 7 = 11
4 + 7 = 11
2 piles
```

</details>

### The key observation {#lc39-idea}

Sort the coin values once and build the pile from the smallest coin to the largest. Each recursive call receives a start index and may only use coins from that index on. Because the search never returns to a smaller coin, the pile 7 + 2 + 2 is never built, and 2 + 2 + 7 is built exactly once. This start index removes all the duplicates that come from the order.

Reuse is allowed, so the recursive call passes the same index `i` again, which keeps the current coin available for the next place. The program tracks `left`, the amount still needed. When `left` is exactly 0 the pile is complete and is saved. When a coin is larger than `left`, every later coin is larger still because the values are sorted, so the loop can stop right there. The loop condition `c[i] <= left` performs this pruning.

### The solution in C {#lc39-code}

The function `coin_piles` sorts the values and starts the search with the whole target as `left`, nothing chosen yet, and start index 0. The real work is in the helper `grow` in the full program below. Its loop starts at `start` and runs while `i < m` and `c[i] <= left`, so it tries the coins from `start` on and stops at the first coin that is too big. Inside the loop it writes the coin into `cur[depth]`, which is the choose step, and calls itself with `i`, `left - c[i]` and `depth + 1`, which is the explore step. Nothing needs to be undone after the call, because the next coin overwrites `cur[depth]`. The branch `left == 0` copies the pile into the output and writes a 0 after it as an end mark. That is why the coin values must be above 0.

```c id="lc39-core"
/* Sorts the coin values coin[0..m-1] (all different, all
   above 0), then stores every pile of coins that adds up
   to target, each coin value may be used again and again.
   A pile is stored as its values, smallest first, and a 0
   after the last one. Returns the number of piles. */
int coin_piles(int coin[], int m, int target,
               int out[][MAXLEN])
{
    int cur[MAXLEN], cnt = 0;
    qsort(coin, m, sizeof coin[0], cmp_int);
    grow(coin, m, 0, target, 0, cur, out, &cnt);
    return cnt;
}
```

<details><summary>Full program</summary>

```c title="coin_piles.c"
#include <stdio.h>
#include <stdlib.h>

#define MAXLEN 32

static int cmp_int(const void *x, const void *y)
{
    int u = *(const int *)x, v = *(const int *)y;
    return (u > v) - (u < v);
}

/* Adds more coins to the pile in cur (depth coins so far).
   Only coins from index start on may be used, so a pile
   is never built twice in another order. */
static void grow(const int c[], int m, int start,
                 int left, int depth, int cur[],
                 int out[][MAXLEN], int *cnt)
{
    int i, j;
    if (left == 0) {
        for (j = 0; j < depth; j++)
            out[*cnt][j] = cur[j];
        out[*cnt][depth] = 0;
        (*cnt)++;
        return;
    }
    for (i = start; i < m && c[i] <= left; i++) {
        cur[depth] = c[i];
        grow(c, m, i, left - c[i], depth + 1,
             cur, out, cnt);
    }
}

/* Sorts the coin values coin[0..m-1] (all different, all
   above 0), then stores every pile of coins that adds up
   to target, each coin value may be used again and again.
   A pile is stored as its values, smallest first, and a 0
   after the last one. Returns the number of piles. */
int coin_piles(int coin[], int m, int target,
               int out[][MAXLEN])
{
    int cur[MAXLEN], cnt = 0;
    qsort(coin, m, sizeof coin[0], cmp_int);
    grow(coin, m, 0, target, 0, cur, out, &cnt);
    return cnt;
}

int main(void)
{
    int coin[] = {4, 2, 7};
    int out[16][MAXLEN];
    int cnt = coin_piles(coin, 3, 11, out), r, j;
    for (r = 0; r < cnt; r++) {
        for (j = 0; out[r][j] != 0; j++)
            printf(j ? " + %d" : "%d", out[r][j]);
        printf(" = 11\n");
    }
    printf("%d piles\n", cnt);
    return 0;
}
```

</details>

```text id="lc39-out" output-of="coin_piles.c"
2 + 2 + 7 = 11
4 + 7 = 11
2 piles
```

<SeeLink src="verify/see/coin_piles.c" output="lc39-out" label="Step through this in See" />

### Trace on our example {#lc39-trace}

The trace lists every call of `grow`. Call 1 has the whole target as `left` and an empty pile. It takes the coin 2 and goes down the chain of 2s. Each of the calls 2 to 5 takes another 2, so the pile grows to five 2s and `left` falls from 11 to 1. Call 6 cannot take any coin, because 2 is bigger than 1, so it returns. Call 5 then tries the coin 4, which is bigger than its `left` of 3, and stops as well.

Call 4 goes back to the coin 4 and builds 2 + 2 + 2 + 4, which leaves 1 and is a dead end in call 7. Call 3 tries 4 and leaves 3, a dead end in call 8, and then tries 7. Now `left` is 0 in call 9, and the first pile 2 + 2 + 7 is saved. The same pattern continues with the pile starting 2 + 4 (calls 10 and 11) and 2 + 7 (call 12), which fail. Call 1 then takes the coin 4 and finds 4 + 7 in call 15, the second pile. Its last try, the coin 7 alone in call 16, leaves 4 and has no coin that fits. The whole search takes 16 calls and saves 2 piles, against 36 combinations for the brute force.

<details><summary>Trace of the run</summary>

```text id="lc39-trace" output-of="trace_coin_piles.c"
sorted coins: [2 4 7], target 11
call 1: start=0 left=11 depth=0 cur=[]
  call 1: i=0 c[i]=2 <= left=11, cur[0]=2, next left=9
call 2: start=0 left=9 depth=1 cur=[2]
  call 2: i=0 c[i]=2 <= left=9, cur[1]=2, next left=7
call 3: start=0 left=7 depth=2 cur=[2 2]
  call 3: i=0 c[i]=2 <= left=7, cur[2]=2, next left=5
call 4: start=0 left=5 depth=3 cur=[2 2 2]
  call 4: i=0 c[i]=2 <= left=5, cur[3]=2, next left=3
call 5: start=0 left=3 depth=4 cur=[2 2 2 2]
  call 5: i=0 c[i]=2 <= left=3, cur[4]=2, next left=1
call 6: start=0 left=1 depth=5 cur=[2 2 2 2 2]
  call 6: stop, i=0 c[i]=2 > left=1 (sorted, so all later coins are too big), return
  call 5: back from i=0
  call 5: stop, i=1 c[i]=4 > left=3 (sorted, so all later coins are too big), return
  call 4: back from i=0
  call 4: i=1 c[i]=4 <= left=5, cur[3]=4, next left=1
call 7: start=1 left=1 depth=4 cur=[2 2 2 4]
  call 7: stop, i=1 c[i]=4 > left=1 (sorted, so all later coins are too big), return
  call 4: back from i=1
  call 4: stop, i=2 c[i]=7 > left=5 (sorted, so all later coins are too big), return
  call 3: back from i=0
  call 3: i=1 c[i]=4 <= left=7, cur[2]=4, next left=3
call 8: start=1 left=3 depth=3 cur=[2 2 4]
  call 8: stop, i=1 c[i]=4 > left=3 (sorted, so all later coins are too big), return
  call 3: back from i=1
  call 3: i=2 c[i]=7 <= left=7, cur[2]=7, next left=0
call 9: start=2 left=0 depth=3 cur=[2 2 7] -> left==0, save pile number 1, return
  call 3: back from i=2
  call 3: stop, i=3 = m (no coins left to try), return
  call 2: back from i=0
  call 2: i=1 c[i]=4 <= left=9, cur[1]=4, next left=5
call 10: start=1 left=5 depth=2 cur=[2 4]
  call 10: i=1 c[i]=4 <= left=5, cur[2]=4, next left=1
call 11: start=1 left=1 depth=3 cur=[2 4 4]
  call 11: stop, i=1 c[i]=4 > left=1 (sorted, so all later coins are too big), return
  call 10: back from i=1
  call 10: stop, i=2 c[i]=7 > left=5 (sorted, so all later coins are too big), return
  call 2: back from i=1
  call 2: i=2 c[i]=7 <= left=9, cur[1]=7, next left=2
call 12: start=2 left=2 depth=2 cur=[2 7]
  call 12: stop, i=2 c[i]=7 > left=2 (sorted, so all later coins are too big), return
  call 2: back from i=2
  call 2: stop, i=3 = m (no coins left to try), return
  call 1: back from i=0
  call 1: i=1 c[i]=4 <= left=11, cur[0]=4, next left=7
call 13: start=1 left=7 depth=1 cur=[4]
  call 13: i=1 c[i]=4 <= left=7, cur[1]=4, next left=3
call 14: start=1 left=3 depth=2 cur=[4 4]
  call 14: stop, i=1 c[i]=4 > left=3 (sorted, so all later coins are too big), return
  call 13: back from i=1
  call 13: i=2 c[i]=7 <= left=7, cur[1]=7, next left=0
call 15: start=2 left=0 depth=2 cur=[4 7] -> left==0, save pile number 2, return
  call 13: back from i=2
  call 13: stop, i=3 = m (no coins left to try), return
  call 1: back from i=1
  call 1: i=2 c[i]=7 <= left=11, cur[0]=7, next left=4
call 16: start=2 left=4 depth=1 cur=[7]
  call 16: stop, i=2 c[i]=7 > left=4 (sorted, so all later coins are too big), return
  call 1: back from i=2
  call 1: stop, i=3 = m (no coins left to try), return
2 piles, 16 calls
```

</details>

### Cost and edge cases {#lc39-cost}

Every call stands for a different pile that is still being built, with a total of at most the target, so the number of calls is the number of such partial piles. Each call does work proportional to its loop and, at a leaf, to the copy of the pile. The running time therefore depends on the answer and is exponential in the worst case. With the values 1, 2 and 3 and the target 20 there are 44 piles to report, and the number of calls is larger still. The extra space is the array `cur` and the recursion stack. The depth is at most `target` divided by the smallest coin value, because each level adds one coin, so the space is $O(\text{target} / \text{smallest coin})$ beyond the output.

Edge cases: when no pile exists, for example the values 3 and 5 with target 2, or the single value 2 with the odd target 7, the function returns 0 piles. A target of 0 gives one empty pile, because `left == 0` holds at the first call. A single value that divides the target gives one pile, such as 2 with the target 8. An empty list of values gives no piles. The code requires that all values are different and above 0. A value of 0 would let the loop recurse forever without making progress, and a repeated value would produce a repeated pile. The subtraction `left - c[i]` is safe, since the loop only takes a coin that is at most `left`, so `left` never becomes negative and cannot overflow.

> [!NOTE] Interview corner
> **What to say aloud.** Sort the values. Build the pile from a start index so that order does not create duplicates. Pass the same index to allow reuse, subtract from the remaining amount, and stop the loop at the first value that is larger than what is left, since the values are sorted. A remaining amount of 0 means the pile is complete.
>
> **Follow-ups.** Each coin at most once is the second problem of this chapter: pass `i + 1`, and skip equal neighbours after sorting. If only the number of piles is needed, or the fewest coins, a table indexed by the amount is faster than listing the piles. If the values can be negative, the search may never end unless the pile length is limited.
>
> **Classic mistakes.** Passing 0 instead of `i` as the start index lists 2 + 2 + 7, 2 + 7 + 2 and 7 + 2 + 2 separately. Forgetting to sort breaks the early stop and loses piles. Copying the pile at every call instead of at `left == 0` fills the output with incomplete piles. Leaving a coin of 0 in the input makes the recursion endless.

<Quiz id="q1" />
<Quiz id="q2" />

## Coin piles from a list with repeats, each coin used once {#lc40}

Practise it on LeetCode: 40. Combination Sum II.

You are given a list of `m` coins, all above 0, in which the same value may appear several times. A target amount is given. List every different pile of coins taken from the list whose total is exactly the target, using each coin of the list at most once. Two piles with the same values are the same pile, whichever copies of the coins they came from. Write each pile smallest first and list the piles in dictionary order.

Our example has the six coins 3, 1, 3, 2, 6, 1, again unsorted, with the target 7. The values 1 and 3 each appear twice. The piles are 1 + 1 + 2 + 3, 1 + 3 + 3 and 1 + 6, so there are 3 piles. The pile 1 + 6 can be made from either coin of value 1, but it counts once. The pile 2 + 2 + 3 would be fine in the first problem, but here it is impossible because the list holds only one coin of value 2.

### Brute force {#lc40-brute}

Every coin is either taken or left, so one bit per coin describes a choice, and a bit mask of `m` bits covers all the ways. The brute force sorts the coins, so that the pile of a mask comes out in increasing order, then adds up the coins of each mask and keeps the masks whose total is the target. Because of the repeated values, several masks give the same pile, so each kept pile is compared with the earlier ones and thrown away when it is already there.

On our example there are 64 masks. Six of them add up to 7, and only 3 different piles remain, because each of 1 + 6, 1 + 3 + 3 and 1 + 1 + 2 + 3 comes from two masks. The cost is $2^m$ masks with $O(m)$ work for each one, plus the comparison with the earlier piles. With 20 coins that is 1048576 masks, and with 30 coins it is about 10 to the power 9, each of them added up in full even when its first coins already pass the target.

<details><summary>Brute force program</summary>

```c title="once_piles_brute.c"
#include <stdio.h>
#include <stdlib.h>

#define MAXLEN 32

static int cmp_int(const void *x, const void *y)
{
    int u = *(const int *)x, v = *(const int *)y;
    return (u > v) - (u < v);
}

static int same_pile(const int x[], const int y[])
{
    int j;
    for (j = 0; x[j] == y[j]; j++)
        if (x[j] == 0)
            return 1;
    return 0;
}

/* Sorts the coins, then looks at all 2^m ways to take or
   leave each coin (a bit mask), keeps the ways whose total
   is target, and throws a pile away when an earlier kept
   pile has the same coins. *hits gets how many masks had
   the right total before repeats were removed. */
int once_piles_brute(int coin[], int m, int target,
                     int out[][MAXLEN], int *hits)
{
    int cnt = 0, mask, i, j, r, t, total;
    qsort(coin, m, sizeof coin[0], cmp_int);
    *hits = 0;
    for (mask = 0; mask < (1 << m); mask++) {
        total = 0;
        t = 0;
        for (i = 0; i < m; i++)
            if ((mask >> i) & 1) {
                total += coin[i];
                out[cnt][t++] = coin[i];
            }
        out[cnt][t] = 0;
        if (total != target)
            continue;
        (*hits)++;
        for (r = 0; r < cnt; r++)
            if (same_pile(out[r], out[cnt]))
                break;
        if (r == cnt)
            cnt++;
    }
    for (j = 0; j < MAXLEN; j++)
        out[cnt][j] = 0;
    return cnt;
}

int main(void)
{
    int coin[] = {3, 1, 3, 2, 6, 1};
    int out[64][MAXLEN];
    int hits;
    int cnt = once_piles_brute(coin, 6, 7, out, &hits);
    printf("%d masks, %d add up to 7, %d different piles\n",
           1 << 6, hits, cnt);
    return 0;
}
```

```text output-of="once_piles_brute.c"
64 masks, 6 add up to 7, 3 different piles
```

</details>

### The key observation {#lc40-idea}

The start from problem 1 carries over: sort the coins and build each pile from a start index, with `left` as the budget and the loop stopping at the first coin larger than `left`. Two things change. A coin may be used once, so the recursive call passes `i + 1` and the next place starts after the coin just used.

The second change handles the repeated values. At one place in the pile, trying the coin 1 from the first copy and then again from the second copy would build the same piles twice. So the loop skips the coin at index `i` when `i > start` and `c[i] == c[i - 1]`. The earlier copy has already produced every pile that this copy could produce. The test `i > start` matters. It allows the second 1 to follow the first 1 in the next place of the pile, which is how 1 + 1 + 2 + 3 gets built, and it only blocks the second 1 when a first 1 was skipped over at the same place. Writing `i > 0` here would also block the legal second 1, and piles with two equal coins would be lost.

### The solution in C {#lc40-code}

The function `once_piles` is the same as `coin_piles`: sort, then call `grow` with `start` 0, the whole target as `left` and depth 0. Compare the helper `grow` in the full program with the one from problem 1. It has two differences. The recursive call passes `i + 1` and so each coin is used once, and the new line is a `continue` guarded by `i > start && c[i] == c[i - 1]`, which skips an equal coin at the same place. The early stop in the loop condition and the saving of a pile at `left == 0` are unchanged.

```c id="lc40-core"
/* Sorts the coins coin[0..m-1] (all above 0, values may
   repeat), then stores every different pile that adds up
   to target, each coin used at most once. A pile is its
   values smallest first and a 0 after the last one.
   Returns the number of piles. */
int once_piles(int coin[], int m, int target,
               int out[][MAXLEN])
{
    int cur[MAXLEN], cnt = 0;
    qsort(coin, m, sizeof coin[0], cmp_int);
    grow(coin, m, 0, target, 0, cur, out, &cnt);
    return cnt;
}
```

<details><summary>Full program</summary>

```c title="once_piles.c"
#include <stdio.h>
#include <stdlib.h>

#define MAXLEN 32

static int cmp_int(const void *x, const void *y)
{
    int u = *(const int *)x, v = *(const int *)y;
    return (u > v) - (u < v);
}

/* Adds coins from index start on to the pile in cur
   (depth coins so far). Each coin is used at most once,
   and an equal coin is tried only once at the same place. */
static void grow(const int c[], int m, int start,
                 int left, int depth, int cur[],
                 int out[][MAXLEN], int *cnt)
{
    int i, j;
    if (left == 0) {
        for (j = 0; j < depth; j++)
            out[*cnt][j] = cur[j];
        out[*cnt][depth] = 0;
        (*cnt)++;
        return;
    }
    for (i = start; i < m && c[i] <= left; i++) {
        if (i > start && c[i] == c[i - 1])
            continue;
        cur[depth] = c[i];
        grow(c, m, i + 1, left - c[i], depth + 1,
             cur, out, cnt);
    }
}

/* Sorts the coins coin[0..m-1] (all above 0, values may
   repeat), then stores every different pile that adds up
   to target, each coin used at most once. A pile is its
   values smallest first and a 0 after the last one.
   Returns the number of piles. */
int once_piles(int coin[], int m, int target,
               int out[][MAXLEN])
{
    int cur[MAXLEN], cnt = 0;
    qsort(coin, m, sizeof coin[0], cmp_int);
    grow(coin, m, 0, target, 0, cur, out, &cnt);
    return cnt;
}

int main(void)
{
    int coin[] = {3, 1, 3, 2, 6, 1};
    int out[16][MAXLEN];
    int cnt = once_piles(coin, 6, 7, out), r, j;
    for (r = 0; r < cnt; r++) {
        for (j = 0; out[r][j] != 0; j++)
            printf(j ? " + %d" : "%d", out[r][j]);
        printf(" = 7\n");
    }
    printf("%d piles\n", cnt);
    return 0;
}
```

</details>

```text id="lc40-out" output-of="once_piles.c"
1 + 1 + 2 + 3 = 7
1 + 3 + 3 = 7
1 + 6 = 7
3 piles
```

<SeeLink src="verify/see/once_piles.c" output="lc40-out" label="Step through this in See" />

### Trace on our example {#lc40-trace}

After sorting, the coins are 1, 1, 2, 3, 3, 6. Call 1 takes the first 1 and call 2 takes the second 1, so the pile is 1, 1 with `left` 5. Call 3 takes the 2, and call 4 takes a 3 and reaches `left` 0 in call 5, which saves the first pile 1 + 1 + 2 + 3. Back in call 4 the second 3 is skipped because it equals the 3 that was just tried at that place, and the coin 6 is too big.

Call 3 now tries the 3 as its second choice, and call 6 finds that its `left` of 2 is smaller than the next coin. Call 2 continues with the 2, then with a 3 (call 9), and the pair 3 and 3 reaches `left` 0 in call 10, which saves 1 + 3 + 3 as the second pile. Call 2 skips its second 3 and takes the 6, so call 11 saves 1 + 6 as the third pile. Call 1 skips its second 1, since the first 1 was already tried at that place, and goes on with the coins 2, 3 and 6. None of those lead to a pile. The run has 16 calls and 3 piles, and the skip rule fired 7 times. The brute force added up 64 masks for the same answer.

<details><summary>Trace of the run</summary>

```text id="lc40-trace" output-of="once_piles_trace.c"
sorted coins: [1 1 2 3 3 6], target 7
call 1: start=0 left=7 depth=0 cur=[]
  call 1: i=0 c[i]=1 <= left=7, cur[0]=1, recurse with start 1, left 6
call 2: start=1 left=6 depth=1 cur=[1]
  call 2: i=1 c[i]=1 <= left=6, cur[1]=1, recurse with start 2, left 5
call 3: start=2 left=5 depth=2 cur=[1 1]
  call 3: i=2 c[i]=2 <= left=5, cur[2]=2, recurse with start 3, left 3
call 4: start=3 left=3 depth=3 cur=[1 1 2]
  call 4: i=3 c[i]=3 <= left=3, cur[3]=3, recurse with start 4, left 0
call 5: start=4 left=0 depth=4 cur=[1 1 2 3] -> left==0, save pile number 1, return
  call 4: back from i=3
  call 4: i=4 c[i]=3 equals c[3], already tried at place 3, skip
  call 4: stop, i=5 c[i]=6 > left=3 (sorted, so all later coins are too big), return
  call 3: back from i=2
  call 3: i=3 c[i]=3 <= left=5, cur[2]=3, recurse with start 4, left 2
call 6: start=4 left=2 depth=3 cur=[1 1 3]
  call 6: stop, i=4 c[i]=3 > left=2 (sorted, so all later coins are too big), return
  call 3: back from i=3
  call 3: i=4 c[i]=3 equals c[3], already tried at place 2, skip
  call 3: stop, i=5 c[i]=6 > left=5 (sorted, so all later coins are too big), return
  call 2: back from i=1
  call 2: i=2 c[i]=2 <= left=6, cur[1]=2, recurse with start 3, left 4
call 7: start=3 left=4 depth=2 cur=[1 2]
  call 7: i=3 c[i]=3 <= left=4, cur[2]=3, recurse with start 4, left 1
call 8: start=4 left=1 depth=3 cur=[1 2 3]
  call 8: stop, i=4 c[i]=3 > left=1 (sorted, so all later coins are too big), return
  call 7: back from i=3
  call 7: i=4 c[i]=3 equals c[3], already tried at place 2, skip
  call 7: stop, i=5 c[i]=6 > left=4 (sorted, so all later coins are too big), return
  call 2: back from i=2
  call 2: i=3 c[i]=3 <= left=6, cur[1]=3, recurse with start 4, left 3
call 9: start=4 left=3 depth=2 cur=[1 3]
  call 9: i=4 c[i]=3 <= left=3, cur[2]=3, recurse with start 5, left 0
call 10: start=5 left=0 depth=3 cur=[1 3 3] -> left==0, save pile number 2, return
  call 9: back from i=4
  call 9: stop, i=5 c[i]=6 > left=3 (sorted, so all later coins are too big), return
  call 2: back from i=3
  call 2: i=4 c[i]=3 equals c[3], already tried at place 1, skip
  call 2: i=5 c[i]=6 <= left=6, cur[1]=6, recurse with start 6, left 0
call 11: start=6 left=0 depth=2 cur=[1 6] -> left==0, save pile number 3, return
  call 2: back from i=5
  call 2: stop, i=6 = m (no coins left to try), return
  call 1: back from i=0
  call 1: i=1 c[i]=1 equals c[0], already tried at place 0, skip
  call 1: i=2 c[i]=2 <= left=7, cur[0]=2, recurse with start 3, left 5
call 12: start=3 left=5 depth=1 cur=[2]
  call 12: i=3 c[i]=3 <= left=5, cur[1]=3, recurse with start 4, left 2
call 13: start=4 left=2 depth=2 cur=[2 3]
  call 13: stop, i=4 c[i]=3 > left=2 (sorted, so all later coins are too big), return
  call 12: back from i=3
  call 12: i=4 c[i]=3 equals c[3], already tried at place 1, skip
  call 12: stop, i=5 c[i]=6 > left=5 (sorted, so all later coins are too big), return
  call 1: back from i=2
  call 1: i=3 c[i]=3 <= left=7, cur[0]=3, recurse with start 4, left 4
call 14: start=4 left=4 depth=1 cur=[3]
  call 14: i=4 c[i]=3 <= left=4, cur[1]=3, recurse with start 5, left 1
call 15: start=5 left=1 depth=2 cur=[3 3]
  call 15: stop, i=5 c[i]=6 > left=1 (sorted, so all later coins are too big), return
  call 14: back from i=4
  call 14: stop, i=5 c[i]=6 > left=4 (sorted, so all later coins are too big), return
  call 1: back from i=3
  call 1: i=4 c[i]=3 equals c[3], already tried at place 0, skip
  call 1: i=5 c[i]=6 <= left=7, cur[0]=6, recurse with start 6, left 1
call 16: start=6 left=1 depth=1 cur=[6]
  call 16: stop, i=6 = m (no coins left to try), return
  call 1: back from i=5
  call 1: stop, i=6 = m (no coins left to try), return
3 piles, 16 calls
```

</details>

### Cost and edge cases {#lc40-cost}

Every call is an increasing sub-list of the sorted coins whose total is at most the target, so there are at most $2^m$ calls. Each call does $O(m)$ work in its loop and its copy. The worst case time is $O(m \cdot 2^m)$, the same as the brute force, but the early stop and the skip rule remove most branches: 16 calls against 64 masks in our example. The depth is at most `m`, since each coin is used once, so the extra space is $O(m)$ for `cur` and the stack. In problem 1 the depth could reach `target` divided by the smallest coin.

Edge cases: when the coins cannot reach the target, for example 3 and 5 with target 2, there are 0 piles. For the coins 2 and 2 and the target 4 there is one pile, 2 + 2, and with the target 2 there is one pile, the single 2, even though two different coins give it. With the four coins 4, 4, 4, 4 and the target 8 the answer is one pile, 4 + 4, although six different pairs of coins hit the target. A target of 0 returns one empty pile, and an empty list returns none. The coin values must be above 0 for the end mark to work. The sums stay below the target, so there is no overflow.

> [!NOTE] Interview corner
> **What to say aloud.** Sort so that equal coins sit next to each other. Recurse with `i + 1` because every coin is used once. At one place in the pile, try each distinct value only once: when `i > start` and the coin equals the one before it, skip it. Stop the loop when a coin is bigger than what is left.
>
> **Follow-ups.** The same skip rule solves subsets with repeated values and orderings of repeated values, with a different bookkeeping. A count of the piles only, or the question of whether any pile exists, can be answered with a table indexed by the amount. If the list is very long, say so and explain that the number of piles can be exponential.
>
> **Classic mistakes.** Writing `i > 0` instead of `i > start` in the skip test loses piles that need two equal coins. Dropping the sort makes the skip rule miss equal coins that are not neighbours. Passing `i` instead of `i + 1` reuses a coin. Removing duplicates afterwards by comparing every pair of piles is correct but slow.

<Quiz id="q3" />
<Quiz id="q4" />

## Choosing between reuse and single use {#compare}

The two problems share one search. The start index removes orderings, the sorted values give the early stop, and `left` is the budget. The first problem passes `i` to allow reuse. The second passes `i + 1` and adds one test to skip equal coins at the same place. Before writing code for a new problem, decide two things: may an item be used again, and can equal items appear in the input. The answers tell which of these two lines to copy.

As practice, change each function so that it only counts the piles without storing them. Then allow the first problem to use each value at most three times. Compare each version with its brute force on random inputs to check the pile counts.

<Quiz id="q5" />
