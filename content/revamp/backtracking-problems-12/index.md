---
title: "Backtracking, Round 2, 12: Settling Debts with Fewest Transfers"
slug: "backtracking-problems-12"
date: "2026-12-24"
updated: "2026-12-24"
description: "How to find the fewest payments that settle a group of loans, by reducing the loans to net balances and searching with backtracking and an exact-match shortcut."
tags: [data-structures, algorithms, interview-problems, backtracking, c]
series: "Data Structures and Algorithms"
series_order: 328
teaches: [lc465-optimal-account-balancing]
mentions: [state-space-tree, backtracking, pruning, subsets-permutations-generation]
prerequisites: [backtracking, advanced-dynamic-programming, backtracking-problems-11]
merged_from: []
---

Backtracking builds an answer one choice at a time on a single shared state. It makes a choice, explores everything that follows, and then undoes the choice so that the next option starts from the same state ([choose, explore, unchoose](/backtracking#choose-explore-unchoose)). Together the choices form a [tree](/backtracking#state-space-tree), and a good solution keeps that tree small by skipping branches that cannot win.

This last backtracking chapter has one hard problem about money. A group of friends has lent each other various amounts, and we want the fewest payments after which nobody owes anything. The choice at each step is who the first person with an open balance should settle with.

## Settling shared debts with the fewest payments {#lc465}

Practise it on LeetCode: 465. Optimal Account Balancing.

People are numbered from 0 up to p - 1, and p is at most 12. Each loan says that person a gave person b a positive whole amount x, with a different from b. A payment is one person giving any amount to another person. We want the smallest number of payments after which nobody is owed anything and nobody owes anything.

Our example has 6 people and 6 loans:

- person 0 gave person 2 the amount 5,
- person 2 gave person 0 the amount 2,
- person 0 gave person 3 the amount 3,
- person 1 gave person 4 the amount 4,
- person 5 gave person 1 the amount 2,
- person 1 gave person 5 the amount 2.

Only the net result of the loans matters. For each person we add the amount for every loan they gave and subtract it for every loan they received. A positive balance means the person is owed money and a negative balance means the person owes money.

- Person 0: 5 - 2 + 3 = 6.
- Person 1: 4 - 2 + 2 = 4.
- Person 2: -5 + 2 = -3.
- Person 3: -3.
- Person 4: -4.
- Person 5: 2 - 2 = 0.

The loans between persons 1 and 5 cancel each other, so person 5 is already even. The balances are 6, 4, -3, -3, -4 and 0, and they always add up to 0 because every loan adds an amount to one balance and subtracts the same amount from another. From here on the problem is a list of numbers that add up to zero. A payment moves an amount from someone who owes to someone who is owed.

A tempting greedy rule is to let the person who owes the most pay the person who is owed the most. On our balances person 4 pays 4 to person 0, then person 2 pays 3 to person 1, then person 3 pays 2 to person 0, and finally person 3 pays 1 to person 1. That takes 4 payments. Three payments are enough: person 4 pays 4 to person 1, person 2 pays 3 to person 0, and person 3 pays 3 to person 0. The greedy rule paid person 0 with the 4 that exactly matched person 1, and that spoiled a perfect pair.

<Quiz id="q1" />

### Brute force {#lc465-brute}

The brute force follows the definition of a payment. At every step, any person who owes pays any person who is owed, and the amount is the smaller of the two debts, so at least one of them becomes even. It tries every such pair, recurses, undoes the payment and keeps the smallest count. When nobody owes anything, the answer is 0.

The cost comes from the number of pairs. If q people owe and r people are owed, a step has q times r choices, and the depth is as large as the number of payments. These products multiply from step to step. The program below shows what that means in practice.

<details><summary>Brute force program</summary>

```c title="settle_brute.c"
#include <stdio.h>

#define MAXP 12

long brute_calls;

/* Same task by brute force: anyone who owes pays anyone who is owed
   the smaller of the two amounts (so one of them is settled), try
   every such pair at every step, keep the fewest payments. */
int pay_brute(int b[], int n)
{
    int i, j, x, r, best = -1;
    brute_calls++;
    for (i = 0; i < n; i++) {
        if (b[i] >= 0)
            continue;          /* i owes */
        for (j = 0; j < n; j++) {
            if (b[j] <= 0)
                continue;      /* j is owed */
            x = -b[i] < b[j] ? -b[i] : b[j];
            b[i] += x;
            b[j] -= x;
            r = 1 + pay_brute(b, n);
            b[i] -= x;
            b[j] += x;
            if (best < 0 || r < best)
                best = r;
        }
    }
    return best < 0 ? 0 : best;   /* nobody owes: already settled */
}

int settle_brute(int people, int m, const int from[],
                 const int to[], const int amt[])
{
    int b[MAXP], t;
    for (t = 0; t < people; t++)
        b[t] = 0;
    for (t = 0; t < m; t++) {
        b[from[t]] += amt[t];
        b[to[t]] -= amt[t];
    }
    return pay_brute(b, people);
}

int main(void)
{
    int from[] = {0, 2, 0, 1, 5, 1};
    int to[] = {2, 0, 3, 4, 1, 5};
    int amt[] = {5, 2, 3, 4, 2, 2};
    int b8[] = {1, 2, 3, 4, -1, -2, -3, -4};
    int b10[] = {1, 2, 3, 4, 5, -1, -2, -3, -4, -5};
    int k;
    k = settle_brute(6, 6, from, to, amt);
    printf("fewest payments: %d, %ld calls\n", k, brute_calls);
    brute_calls = 0;
    k = pay_brute(b8, 8);
    printf("8 people: %d payments, %ld calls\n", k, brute_calls);
    brute_calls = 0;
    k = pay_brute(b10, 10);
    printf("10 people: %d payments, %ld calls\n", k, brute_calls);
    return 0;
}
```

```text output-of="settle_brute.c"
fewest payments: 3, 99 calls
8 people: 4 payments, 68653 calls
10 people: 5 payments, 25855846 calls
```

</details>

<Quiz id="q2" />

### The key observation {#lc465-idea}

Start from the net balances and let m be the number of people whose balance is not 0. The following facts lead to a search that is much smaller than the brute force.

1. Any m unsettled people can be settled with m - 1 payments. Let the first person pay or receive everything with the second, the second with the third, and so on along a chain.
2. A group of people whose balances add up to exactly 0 can be settled among themselves with one payment fewer than its size, by the same chain.
3. So if the unsettled people can be split into g groups that each add up to 0, then m - g payments are enough. The answer is m minus the largest possible g.
4. Each payment makes at most 2 people even, so the answer is at least m / 2 rounded up, and it is at most m - 1.

On our example m is 5, because person 5 is at 0. The people 1 and 4 have balances 4 and -4, which add up to 0, and the people 0, 2 and 3 have 6, -3 and -3, which also add up to 0. That is 2 groups, so the answer is 5 - 2 = 3.

Now the search. Take the first person who is not settled and call them start. In any solution, start takes part in some payment. We pretend that start settles with one person j on the opposite side (j owes if start is owed, and the other way round) by adding start's balance onto j. That models the payment: j now carries what is left, and start is finished. Then we recurse on the next unsettled person. Trying every j on the opposite side covers every way of grouping the people.

One rule cuts the tree a lot. If bal[j] + bal[start] is 0, then start and j cancel exactly, and we stop trying other values of j. An exact pair never hurts, for the following reason. Suppose a and -a belong to different zero-sum groups in some best solution. Merge the leftover members of both groups into one group and make {a, -a} a group of its own. The number of groups stays the same, so the solution is still best. If a and -a already belong to the same group, splitting {a, -a} off gives one more group. In both cases some best solution contains the pair.

<Quiz id="q3" />

### The solution in C {#lc465-code}

The function settle_from(start) returns the fewest payments that settle the people from start to the end of the array. Both bal and np are globals, so the whole search works on one shared board.

```c id="lc465-core"
/* fewest payments that settle people start..np-1 */
int settle_from(int start)
{
    int j, best, r;
    while (start < np && bal[start] == 0)
        start++;               /* already settled, skip */
    if (start == np)
        return 0;              /* nobody left */
    best = np;                 /* more than any real answer */
    for (j = start + 1; j < np; j++) {
        if (bal[j] == 0 || (bal[j] < 0) == (bal[start] < 0))
            continue;          /* only someone on the other side */
        bal[j] += bal[start];  /* choose: start settles with j */
        r = 1 + settle_from(start + 1);  /* explore */
        bal[j] -= bal[start];  /* unchoose */
        if (r < best)
            best = r;
        if (bal[j] + bal[start] == 0)
            break;             /* an exact match is never beaten */
    }
    return best;
}
```

The function settle in the Full program box builds the balances. For each loan, bal[from] gains the amount and bal[to] loses it, and then settle_from(0) starts the search. The lines of settle_from work as follows.

- The while loop moves start past everybody who is already at 0, so a settled person costs no call. When start reaches np, nobody is left and the answer is 0.
- best starts at np, which is larger than any real answer (at most m - 1 payments are ever needed).
- The loop over j skips people at 0 and people on the same side as start. The test (bal[j] < 0) == (bal[start] < 0) is true exactly when both owe or both are owed.
- bal[j] += bal[start] is the choice. The recursive call on start + 1 is the exploration, and its result plus 1 counts the payment just made. bal[j] -= bal[start] is the undo that restores the board. The value in bal[start] is never changed, because the recursion looks only at people after start.
- The break at the end is the exact-match rule from the previous section.

<details><summary>Full program</summary>

```c title="settle.c"
#include <stdio.h>

#define MAXP 12                /* people */

int bal[MAXP];                 /* net balance: + is owed, - owes */
int np;                        /* number of people */

/* fewest payments that settle people start..np-1 */
int settle_from(int start)
{
    int j, best, r;
    while (start < np && bal[start] == 0)
        start++;               /* already settled, skip */
    if (start == np)
        return 0;              /* nobody left */
    best = np;                 /* more than any real answer */
    for (j = start + 1; j < np; j++) {
        if (bal[j] == 0 || (bal[j] < 0) == (bal[start] < 0))
            continue;          /* only someone on the other side */
        bal[j] += bal[start];  /* choose: start settles with j */
        r = 1 + settle_from(start + 1);  /* explore */
        bal[j] -= bal[start];  /* unchoose */
        if (r < best)
            best = r;
        if (bal[j] + bal[start] == 0)
            break;             /* an exact match is never beaten */
    }
    return best;
}

/* from[t] gave to[t] the amount amt[t]; returns the fewest
   payments that bring every balance back to 0 */
int settle(int people, int m, const int from[],
           const int to[], const int amt[])
{
    int t;
    np = people;
    for (t = 0; t < np; t++)
        bal[t] = 0;
    for (t = 0; t < m; t++) {
        bal[from[t]] += amt[t];     /* from is owed amt */
        bal[to[t]] -= amt[t];       /* to owes it */
    }
    return settle_from(0);
}

int main(void)
{
    int from[] = {0, 2, 0, 1, 5, 1};
    int to[] = {2, 0, 3, 4, 1, 5};
    int amt[] = {5, 2, 3, 4, 2, 2};
    int k, t;
    k = settle(6, 6, from, to, amt);
    printf("balances:");
    for (t = 0; t < 6; t++)
        printf(" %d", bal[t]);
    printf("\nfewest payments: %d\n", k);
    return 0;
}
```

</details>

```text id="lc465-out" output-of="settle.c"
balances: 6 4 -3 -3 -4 0
fewest payments: 3
```

<SeeLink src="verify/see/settle_see.c" output="lc465-out" label="Step through this in See" />

### Trace on our example {#lc465-trace}

The program prints the balances and the answer, which matches the three payments we found by hand. In See, a 32-bit machine, the program starts with the balances already filled in, so it prints only the line "fewest payments: 3".

The trace box shows all 22 calls. We follow the main path here.

Call 1 has start = 0 with balance 6. Person 1 is on the same side and person 5 is at 0, so the candidates are j = 2, 3 and 4.

- With j = 2 the balance of person 2 becomes -3 + 6 = 3, and call 2 begins at person 1 with balances 6, 4, 3, -3, -4, 0. Person 1 can settle with person 3 or person 4. Person 3 leaves a balance of 1 and the calls that follow need 3 payments in total for this choice. Person 4 is an exact match: -4 + 4 = 0. The loop stops there and call 2 returns 2. Back in call 1 this way costs 1 + 2 = 3 payments, so best becomes 3.
- With j = 3 the board is the same up to the swap of the two -3 balances, and the calls 8 to 13 repeat the story. It again costs 3 payments, and best stays 3.
- With j = 4 the balance of person 4 becomes -4 + 6 = 2. Now person 1 (balance 4) can settle only with persons 2 or 3, and the best that remains costs 3 more payments, so this way costs 4. The rule is clear in the trace: paying person 0 from the person with -4 destroys the perfect pair of 4 and -4. The undo restores -4, and best stays 3.

Call 1 returns 3, and the whole run makes 22 calls. The line "exact match, no other j can beat it, stop" appears 9 times in the trace. Each time it saves the loop from looking at further candidates.

<details><summary>Trace of the run</summary>

```text id="lc465-trace" output-of="settle_trace.c"
balances: [6 4 -3 -3 -4 0]
call 1: settle_from(0) bal = [6 4 -3 -3 -4 0]
        0 settles with 2: bal[2] = -3 + 6 = 3
call 2:   settle_from(1) bal = [6 4 3 -3 -4 0]
          1 settles with 3: bal[3] = -3 + 4 = 1
call 3:     settle_from(2) bal = [6 4 3 1 -4 0]
            2 settles with 4: bal[4] = -4 + 3 = -1
call 4:       settle_from(3) bal = [6 4 3 1 -1 0]
              3 settles with 4: bal[4] = -1 + 1 = 0
call 5:         settle_from(4) bal = [6 4 3 1 0 0], nobody left: 0 payments
              undo bal[4] = -1, this way 1 payments, best 1
              exact match, no other j can beat it, stop
              return 1
            undo bal[4] = -4, this way 2 payments, best 2
            return 2
          undo bal[3] = -3, this way 3 payments, best 3
          1 settles with 4: bal[4] = -4 + 4 = 0
call 6:     settle_from(2) bal = [6 4 3 -3 0 0]
            2 settles with 3: bal[3] = -3 + 3 = 0
call 7:       settle_from(3) bal = [6 4 3 0 0 0], nobody left: 0 payments
            undo bal[3] = -3, this way 1 payments, best 1
            exact match, no other j can beat it, stop
            return 1
          undo bal[4] = -4, this way 2 payments, best 2
          exact match, no other j can beat it, stop
          return 2
        undo bal[2] = -3, this way 3 payments, best 3
        0 settles with 3: bal[3] = -3 + 6 = 3
call 8:   settle_from(1) bal = [6 4 -3 3 -4 0]
          1 settles with 2: bal[2] = -3 + 4 = 1
call 9:     settle_from(2) bal = [6 4 1 3 -4 0]
            2 settles with 4: bal[4] = -4 + 1 = -3
call 10:       settle_from(3) bal = [6 4 1 3 -3 0]
              3 settles with 4: bal[4] = -3 + 3 = 0
call 11:         settle_from(4) bal = [6 4 1 3 0 0], nobody left: 0 payments
              undo bal[4] = -3, this way 1 payments, best 1
              exact match, no other j can beat it, stop
              return 1
            undo bal[4] = -4, this way 2 payments, best 2
            return 2
          undo bal[2] = -3, this way 3 payments, best 3
          1 settles with 4: bal[4] = -4 + 4 = 0
call 12:     settle_from(2) bal = [6 4 -3 3 0 0]
            2 settles with 3: bal[3] = 3 + -3 = 0
call 13:       settle_from(3) bal = [6 4 -3 0 0 0], nobody left: 0 payments
            undo bal[3] = 3, this way 1 payments, best 1
            exact match, no other j can beat it, stop
            return 1
          undo bal[4] = -4, this way 2 payments, best 2
          exact match, no other j can beat it, stop
          return 2
        undo bal[3] = -3, this way 3 payments, best 3
        0 settles with 4: bal[4] = -4 + 6 = 2
call 14:   settle_from(1) bal = [6 4 -3 -3 2 0]
          1 settles with 2: bal[2] = -3 + 4 = 1
call 15:     settle_from(2) bal = [6 4 1 -3 2 0]
            2 settles with 3: bal[3] = -3 + 1 = -2
call 16:       settle_from(3) bal = [6 4 1 -2 2 0]
              3 settles with 4: bal[4] = 2 + -2 = 0
call 17:         settle_from(4) bal = [6 4 1 -2 0 0], nobody left: 0 payments
              undo bal[4] = 2, this way 1 payments, best 1
              exact match, no other j can beat it, stop
              return 1
            undo bal[3] = -3, this way 2 payments, best 2
            return 2
          undo bal[2] = -3, this way 3 payments, best 3
          1 settles with 3: bal[3] = -3 + 4 = 1
call 18:     settle_from(2) bal = [6 4 -3 1 2 0]
            2 settles with 3: bal[3] = 1 + -3 = -2
call 19:       settle_from(3) bal = [6 4 -3 -2 2 0]
              3 settles with 4: bal[4] = 2 + -2 = 0
call 20:         settle_from(4) bal = [6 4 -3 -2 0 0], nobody left: 0 payments
              undo bal[4] = 2, this way 1 payments, best 1
              exact match, no other j can beat it, stop
              return 1
            undo bal[3] = 1, this way 2 payments, best 2
            2 settles with 4: bal[4] = 2 + -3 = -1
call 21:       settle_from(3) bal = [6 4 -3 1 -1 0]
              3 settles with 4: bal[4] = -1 + 1 = 0
call 22:         settle_from(4) bal = [6 4 -3 1 0 0], nobody left: 0 payments
              undo bal[4] = -1, this way 1 payments, best 1
              exact match, no other j can beat it, stop
              return 1
            undo bal[4] = 2, this way 2 payments, best 2
            return 2
          undo bal[3] = -3, this way 3 payments, best 3
          return 3
        undo bal[4] = -4, this way 4 payments, best 3
        return 3
fewest payments: 3, 22 calls
```

</details>

<Quiz id="q4" />

### Cost and edge cases {#lc465-cost}

**Time.** Collapsing the loans into balances takes one pass over the L loans plus one pass over the p people. The search is the expensive part. The first call has at most m - 1 candidates, the next at most m - 2, and so on, so there are at most (m - 1)! leaves, and every call does work proportional to m. For m = 12 that is 11! = 39916800 leaves in the worst case. The exact-match break and the skipping of settled people cut this a great deal on ordinary inputs. On our example the search makes 22 calls where the brute force made 99. The worst case is still factorial, which is why p is at most 12.

**Space.** The recursion is at most m levels deep and the balances need one array of p numbers, so the space is O(p).

**Edge cases.**

- No loans, or loans that cancel exactly (a circle of equal loans, for example): every balance is 0, the while loop reaches np at once and the answer is 0.
- A single loan: two people are unsettled, they cancel exactly, and the answer is 1.
- One lender and four borrowers who owe the same amount: no two balances cancel, nothing can be saved, and the answer is m - 1 = 4.
- Several separate pairs, each with matching balances: every pair needs its own payment, so the answer is m / 2, the lower bound.
- Overflow: balances are sums of loan amounts, so they stay small for the stated limits. With very large amounts, use a wider type for bal.
- People on the same side as start must be skipped. Without that test a payment between two people who both owe would be tried, and the exact-match test would be wrong.

> [!NOTE] Interview corner
> **What to say aloud.** "First I reduce the loans to net balances, so the question is about a list of numbers that add up to zero. A payment between two people can make at least one of them even. I take the first person who is not at zero and try to settle them with every person of the opposite sign by adding their balance onto that person, then I recurse. If some person cancels exactly, I take that one and stop, because pairing a with -a never loses. With p at most 12 a factorial search is fine."
>
> **Usual follow-ups.**
> - A faster solution for bigger p: let dp[mask] be the largest number of zero-sum groups inside the people in mask. The answer is m minus dp for all people. This takes O(2^p times p) time, and the [submask](/advanced-dynamic-programming#submask-dp) version takes O(3^p). The chapter on advanced dynamic programming covers the subset state.
> - Print the payments: remember the j chosen at each level of the best path.
> - Can the answer be below m / 2? No, because each payment makes at most 2 people even.
> - Only some pairs may pay each other: loop over the allowed j only, and note that a solution may no longer exist.
>
> **Classic mistakes.**
> - Using the greedy rule of largest debt against largest credit, which gives 4 payments on our example where 3 are enough.
> - Forgetting the undo line, which leaves the board damaged for the next branch.
> - Not skipping people at 0, which adds useless calls.
> - Trying a j on the same side as start.
> - Searching over the raw loans instead of the net balances.
> - Mixing up m - 1 (the worst case) with the answer.

## Balances first, then pair the first open person {#recap}

Loans collapse into net balances, and the answer is the number of unsettled people minus the largest number of groups that each add up to zero. The backtracking picks the first unsettled person, adds their balance onto one person on the opposite side, recurses, and undoes the change. An exact cancel is always taken, and it ends the loop. The same choose, explore, unchoose shape that solved subsets and queens solves this problem, with the pruning rules doing the work that keeps 12 people feasible.

<Quiz id="q5" />
