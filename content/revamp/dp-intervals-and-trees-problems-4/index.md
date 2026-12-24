---
title: "DP Intervals and Trees, Round 2, 4: Printing Strange Strings"
slug: "dp-intervals-and-trees-problems-4"
date: "2026-12-24"
updated: "2026-12-24"
description: "Finds the fewest turns a stamping printer needs to produce a word, where each turn stamps one letter over a run of places. The chapter compares a search over all papers with an interval table and derives its cubic cost."
tags: [data-structures, algorithms, interview-problems, dp-intervals-and-trees, c]
series: "Data Structures and Algorithms"
series_order: 344
teaches: [lc664-strange-printer]
mentions: [zero-one-knapsack, unbounded-knapsack, longest-common-subsequence, edit-distance]
prerequisites: [dynamic-programming-patterns, dp-intervals-and-trees-problems-3]
merged_from: []
---

An interval DP keeps one answer for every stretch $s[i..j]$ of the input, fills the stretches from short to long, and reads the final answer off the stretch that covers everything. The chapter on [dynamic programming patterns](/dynamic-programming-patterns#matrix-chain) introduced it with matrix-chain multiplication. The [previous chapter](/dp-intervals-and-trees-problems-3) used it to pop bulbs for coins by asking which bulb goes last. This chapter has one hard problem, in which the interesting choice is which later letter shares a stroke with the first letter of a stretch.

## How to recognise this pattern {#recognise}

An interval DP is a good guess when the following signs appear together.

- The input is one string or array, and the answer for the whole input is built from answers for stretches of it.
- The best way to handle a stretch comes from choosing one position inside it, such as a split point, a last move, or a partner position for the first element.
- The task asks for a minimum or a maximum cost to print, erase, merge or pop a range, or it involves brackets, palindromes or similar nested structure.
- The limit on $n$ is a few hundred, which suits $n^2$ stretches with $n$ choices each.

Two nearby cases look similar and are different. If only a prefix of the input matters, a one-dimensional table over prefixes is enough. If two strings advance together, the table has one index per string, as in [longest common subsequence](/dynamic-programming-patterns#lcs), and no interval appears.

## Fewest turns of a stamping printer {#lc664}

Practise it on LeetCode: 664. Strange Printer.

A stamping machine has a row of $n$ empty places. In one turn it stamps a single letter on a run of consecutive places: you choose the first place, the last place and the letter, and every place in the run receives that letter, covering whatever was there before. Given the word $s$ that should appear at the end, find the fewest turns. The word has lowercase letters and a length from 0 to 100.

For the word ab the machine can stamp a on both places and then b on the second one, so 2 turns are enough. Our main example is $s = $ abcaab, with $n = 6$ places numbered 0 to 5. One plan with 4 turns is the following.

| Turn | Stamp | Paper afterwards |
|---|---|---|
| 1 | a on places 0 to 5 | a a a a a a |
| 2 | b on places 1 to 5 | a b b b b b |
| 3 | c on place 2 | a b c b b b |
| 4 | a on places 3 to 4 | a b c a a b |

The later stamps are laid on top of earlier ones, so a long stroke can be used as a background that is partly covered. The answer for abcaab is 4, and the table below shows why 3 turns are impossible.

### Brute force {#lc664-brute}

The direct method searches over papers. A state is the whole row, with each place blank or holding a letter. One turn picks a first place, a last place and a letter, which gives $n(n+1)/2$ runs and $d$ letters, where $d$ is the number of different letters in $s$. Starting from the blank row, a breadth first search looks at all rows reachable in one turn, then in two turns, and so on. The round in which the row equals $s$ gives the fewest turns.

For abcaab there are $d = 3$ letters and $6 \cdot 7 / 2 = 21$ runs, so every paper has 63 successors. A paper has 6 places with 4 possible contents each (blank or one of 3 letters), so there are at most $4^6 = 4096$ papers. The program below finds 4 turns after looking at 4044 papers. That is fine for 6 places. For a word of 100 places with 26 different letters the number of papers is $27^{100}$, about $1.4 \cdot 10^{143}$, and no computer can look at them.

<details><summary>Brute force program</summary>

```c title="print_turns_brute.c"
#include <stdio.h>
#include <string.h>

#define MAXB 7          /* the brute force handles up to 7 letters */
#define MAXD 4          /* and up to 4 different letters */

/* Brute force with no dp idea: breadth first search over the
   paper. A state is the paper (blank or a letter at each of the
   n places); one turn = choose a stretch l..r and a letter, print
   it there over everything. Start blank, stop when the paper
   equals s: the number of rounds is the fewest turns. */
static int states;                      /* distinct papers seen */

int print_turns_brute(const char *s)
{
    static unsigned char seen[78125];   /* (MAXD + 1) to the MAXB */
    static int queue[78125], dist[78125];
    int n = (int)strlen(s), d = 0, i, l, r, c, head = 0, tail = 0;
    int map[256], target = 0, pw[MAXB + 1], cur, nxt, p, size;
    if (n == 0)
        return 0;
    memset(map, 0, sizeof map);
    for (i = 0; i < n; i++)
        if (map[(unsigned char)s[i]] == 0) {
            d++;
            map[(unsigned char)s[i]] = d;
        }
    pw[0] = 1;
    for (i = 1; i <= n; i++)
        pw[i] = pw[i - 1] * (d + 1);
    size = pw[n];
    for (i = 0; i < size; i++)
        seen[i] = 0;
    for (i = 0; i < n; i++)
        target += map[(unsigned char)s[i]] * pw[i];
    queue[tail] = 0;
    dist[tail++] = 0;
    seen[0] = 1;
    states = 1;
    while (head < tail) {
        cur = queue[head];
        if (cur == target)
            return dist[head];
        for (l = 0; l < n; l++)
            for (r = l; r < n; r++)
                for (c = 1; c <= d; c++) {
                    nxt = cur;
                    for (p = l; p <= r; p++)
                        nxt += (c - (cur / pw[p]) % (d + 1)) * pw[p];
                    if (!seen[nxt]) {
                        seen[nxt] = 1;
                        states++;
                        queue[tail] = nxt;
                        dist[tail++] = dist[head] + 1;
                    }
                }
        head++;
    }
    return -1;
}

int main(void)
{
    int v = print_turns_brute("abcaab");
    printf("fewest turns for abcaab: %d (%d papers seen)\n", v, states);
    return 0;
}
```

```text output-of="print_turns_brute.c"
fewest turns for abcaab: 4 (4044 papers seen)
```

</details>

### The key observation {#lc664-idea}

Let $dp[i][j]$ be the fewest turns needed to produce the word $s[i..j]$ on its own places. A stretch of length 1 needs 1 turn. For a longer stretch, look at the first letter $s[i]$ and ask how place $i$ gets its letter.

**The first letter has a stroke of its own.** The stroke that creates place $i$ is used only there, and the places $i+1$ to $j$ are produced afterwards, as if place $i$ were not there. The cost is $1 + dp[i+1][j]$. This is the starting guess for the cell.

**The first letter shares a stroke with a later equal letter.** Suppose $s[k] = s[i]$ for some $k > i$. The machine can stamp this letter from place $i$ to place $k$ in one turn. The places strictly between, $i+1$ to $k-1$, are stamped later on top, and they cost $dp[i+1][k-1]$ by themselves (0 when $k = i + 1$, since nothing lies between). The places from $k$ to $j$ cost $dp[k][j]$. The cell uses $dp[k][j]$ and not $dp[k+1][j]$ because the long stroke already put the right letter on place $k$ at no extra charge. The stretch $s[k..j]$ starts with that same letter, so its best plan can be taken as is, with the stroke of $s[i]$ playing the role of its first stroke.

The cell takes the smallest value over the own-stroke option and every $k$ with $s[k] = s[i]$ in the range $i < k \le j$. A cell uses only shorter stretches, so filling the table by increasing length works.

An interviewer will ask why these two options are enough. In some optimal plan any two strokes are either nested (one lies inside the other) or disjoint. If two strokes crossed, the one that was laid first could be shortened to end where the second starts, and the final paper would not change. Given that, the stroke that creates place $i$ either stays on place $i$ or ends at a place $k$ with the same letter. Whatever is stamped strictly inside is independent of whatever lies outside, which is why the two subproblems can be solved separately.

<Quiz id="q1" />

### The solution in C {#lc664-code}

The function fills the table by length. Its first part sets up the loops and handles stretches of length 1.

```c id="lc664-core"
/* A printer prints, in one turn, a run of ONE letter on any
   stretch of the paper, over what is already there. Fewest turns
   to print the string s? dp[i][j] = fewest turns for s[i..j].
   The first letter s[i] is either printed alone (1 turn, then
   dp[i+1][j] for the rest), or it shares one stroke with a later
   equal letter s[k]: the part between them is printed on top
   afterwards (dp[i+1][k-1]) and s[k..j] costs dp[k][j], because
   the stroke of s[i] reaches s[k] for free. */
int print_turns(const char *s)
{
    static int dp[MAXS][MAXS];
    int n = (int)strlen(s);
    int len, i, j, k, best, mid;
    for (len = 1; len <= n; len++) {
        for (i = 0; i + len <= n; i++) {
            j = i + len - 1;
            if (len == 1) {
                dp[i][j] = 1;
                continue;
            }
```

The second part tries the two options for each cell. The own-stroke guess comes first, and the loop over $k$ looks only at places with the same letter as $s[i]$.

```c id="lc664-core-2"
            best = dp[i + 1][j] + 1;  /* s[i] alone */
            for (k = i + 1; k <= j; k++) {
                if (s[k] != s[i])
                    continue;
                mid = k == i + 1 ? 0 : dp[i + 1][k - 1];
                if (mid + dp[k][j] < best)
                    best = mid + dp[k][j];
            }
            dp[i][j] = best;
        }
    }
    return n == 0 ? 0 : dp[0][n - 1];
}
```

<details><summary>Full program</summary>

```c title="print_turns.c"
#include <stdio.h>
#include <string.h>

#define MAXS 100        /* letters in the string */

/* A printer prints, in one turn, a run of ONE letter on any
   stretch of the paper, over what is already there. Fewest turns
   to print the string s? dp[i][j] = fewest turns for s[i..j].
   The first letter s[i] is either printed alone (1 turn, then
   dp[i+1][j] for the rest), or it shares one stroke with a later
   equal letter s[k]: the part between them is printed on top
   afterwards (dp[i+1][k-1]) and s[k..j] costs dp[k][j], because
   the stroke of s[i] reaches s[k] for free. */
int print_turns(const char *s)
{
    static int dp[MAXS][MAXS];
    int n = (int)strlen(s);
    int len, i, j, k, best, mid;
    for (len = 1; len <= n; len++) {
        for (i = 0; i + len <= n; i++) {
            j = i + len - 1;
            if (len == 1) {
                dp[i][j] = 1;
                continue;
            }
            best = dp[i + 1][j] + 1;  /* s[i] alone */
            for (k = i + 1; k <= j; k++) {
                if (s[k] != s[i])
                    continue;
                mid = k == i + 1 ? 0 : dp[i + 1][k - 1];
                if (mid + dp[k][j] < best)
                    best = mid + dp[k][j];
            }
            dp[i][j] = best;
        }
    }
    return n == 0 ? 0 : dp[0][n - 1];
}

int main(void)
{
    printf("fewest turns for abcaab: %d\n", print_turns("abcaab"));
    return 0;
}
```

</details>

```text id="lc664-out" output-of="print_turns.c"
fewest turns for abcaab: 4
```

<SeeLink src="verify/see/print_turns.c" output="lc664-out" label="Step through this in See" />

### Trace on our example {#lc664-trace}

The trace prints every cell with every candidate. The table below collects the results, with row $i$ and column $j$, and the trace in the box has the details.

| $i$ | $j=0$ | 1 | 2 | 3 | 4 | 5 |
|---|---|---|---|---|---|---|
| 0 | 1 | 2 | 3 | 3 | 3 | 4 |
| 1 |  | 1 | 2 | 3 | 3 | 3 |
| 2 |  |  | 1 | 2 | 2 | 3 |
| 3 |  |  |  | 1 | 1 | 2 |
| 4 |  |  |  |  | 1 | 2 |
| 5 |  |  |  |  |  | 1 |

The diagonal holds the stretches of length 1, and each costs 1 turn. Most cells of length 2 and 3 have no equal letter to share with, so they cost the own-stroke guess $1 + dp[i+1][j]$. For example, $dp[0][2]$ for abc is $1 + dp[1][2] = 1 + 2 = 3$.

The first interesting cell is $dp[3][4]$ for aa. The own-stroke guess is $1 + dp[4][4] = 2$. Place 4 holds the same letter, so $k = 4$ is a candidate with $0 + dp[4][4] = 1$, and the cell becomes 1: one stroke covers both places. The cell $dp[3][5]$ for aab uses the same pair. The own-stroke guess gives $1 + dp[4][5] = 3$, while sharing with $k = 4$ gives $0 + dp[4][5] = 2$, a stroke of a over places 3 and 4 followed by b.

The cell $dp[0][3]$ for abca is the first one where the middle part matters. The own-stroke guess gives $1 + dp[1][3] = 4$. Sharing with $k = 3$ gives $dp[1][2] + dp[3][3] = 2 + 1 = 3$: a stroke of a over places 0 to 3, then b and c on top of it in 2 turns.

The last cell is $dp[0][5]$ for abcaab. The own-stroke guess is $1 + dp[1][5] = 1 + 3 = 4$. Sharing with $k = 3$ costs $dp[1][2] + dp[3][5] = 2 + 2 = 4$, and sharing with $k = 4$ costs $dp[1][3] + dp[4][5] = 3 + 2 = 5$. The smallest value is 4, and no option gives 3, so the table agrees with the brute force. The route through $k = 3$ matches the plan in the opening table: a long a stroke, then b, then c on top, then the last a over places 3 and 4.

<details><summary>Trace of the run</summary>

```text id="lc664-trace" output-of="print_turns_trace.c"
s = abcaab (n = 6)
length 1
  dp[0][0] (a): 1
  dp[1][1] (b): 1
  dp[2][2] (c): 1
  dp[3][3] (a): 1
  dp[4][4] (a): 1
  dp[5][5] (b): 1
length 2
  dp[0][1] (ab): alone 1 + dp[1][1] = 2 -> 2
  dp[1][2] (bc): alone 1 + dp[2][2] = 2 -> 2
  dp[2][3] (ca): alone 1 + dp[3][3] = 2 -> 2
  dp[3][4] (aa): alone 1 + dp[4][4] = 2; share with k = 4: 0 + dp[4][4] = 0 + 1 = 1 -> 1
  dp[4][5] (ab): alone 1 + dp[5][5] = 2 -> 2
length 3
  dp[0][2] (abc): alone 1 + dp[1][2] = 3 -> 3
  dp[1][3] (bca): alone 1 + dp[2][3] = 3 -> 3
  dp[2][4] (caa): alone 1 + dp[3][4] = 2 -> 2
  dp[3][5] (aab): alone 1 + dp[4][5] = 3; share with k = 4: 0 + dp[4][5] = 0 + 2 = 2 -> 2
length 4
  dp[0][3] (abca): alone 1 + dp[1][3] = 4; share with k = 3: 2 + dp[3][3] = 2 + 1 = 3 -> 3
  dp[1][4] (bcaa): alone 1 + dp[2][4] = 3 -> 3
  dp[2][5] (caab): alone 1 + dp[3][5] = 3 -> 3
length 5
  dp[0][4] (abcaa): alone 1 + dp[1][4] = 4; share with k = 3: 2 + dp[3][4] = 2 + 1 = 3; share with k = 4: 3 + dp[4][4] = 3 + 1 = 4 -> 3
  dp[1][5] (bcaab): alone 1 + dp[2][5] = 4; share with k = 5: 2 + dp[5][5] = 2 + 1 = 3 -> 3
length 6
  dp[0][5] (abcaab): alone 1 + dp[1][5] = 4; share with k = 3: 2 + dp[3][5] = 2 + 2 = 4; share with k = 4: 3 + dp[4][5] = 3 + 2 = 5 -> 4
answer dp[0][5] = 4
```

</details>

<Quiz id="q2" />

### Cost and edge cases {#lc664-cost}

**Time.** The table has one cell for each pair $i \le j$, which is $n(n+1)/2$ cells, and a cell tries at most $j - i$ values of $k$. A stretch of length $\ell$ has $\ell - 1$ values of $k$, and there are $n - \ell + 1$ stretches of that length, so the number of candidate steps is at most
$$\sum_{\ell=2}^{n} (n - \ell + 1)(\ell - 1) = \binom{n+1}{3} = \frac{(n+1)\,n\,(n-1)}{6}.$$
For $n = 6$ this is $7 \cdot 6 \cdot 5 / 6 = 35$ steps. For $n = 100$ it is $101 \cdot 100 \cdot 99 / 6 = 166650$ steps, which takes a fraction of a millisecond. The time is $O(n^3)$. Only the $k$ with $s[k] = s[i]$ do any work, so a typical word costs less, and the worst case is a word with few different letters.

**Space.** The table has $100 \cdot 100$ cells for the largest word, and in general $O(n^2)$ cells.

**Overflow.** The answer is at most $n$, so an int is always enough.

**Edge cases.**
- The empty word needs 0 turns. The function returns 0 before it reads the table.
- A single letter needs 1 turn.
- A word of equal letters, such as aaaa, needs 1 turn.
- A word of different letters needs one turn per place: ab needs 2.
- The answer is at least the number of different letters and at most $n$.
- Nested pairs are cheap: abcba needs 3 turns, for a, then b, then c.
- Crossing pairs do not help: abcabc needs 5 of the 6 possible turns, since only one pair of a letters can share a stroke.
- Equal neighbours can be merged first: aabbaa needs 2 turns, the same as aba.
- The number of groups of equal letters is not the answer: aba has 3 groups and needs 2 turns.

<Quiz id="q3" />

> [!NOTE] Interview corner
> **Say aloud.** This is an interval DP on the word: $dp[i][j]$ is the fewest turns for $s[i..j]$. The first letter either has a stroke of its own, which costs $1 + dp[i+1][j]$, or it shares a stroke with a later equal letter $s[k]$. In that case the middle part $s[i+1..k-1]$ is stamped on top and costs $dp[i+1][k-1]$, and the rest costs $dp[k][j]$. Some optimal plan has strokes that nest or are disjoint, so these are the only choices. There are $O(n^2)$ cells with $O(n)$ choices each, so the time is $O(n^3)$ and the space is $O(n^2)$.
>
> **Follow-ups.** Merge equal neighbours first, which gives the same answer for a shorter word. Speed up the loop by linking each position to the next position with the same letter, so cells with few equal letters are cheap, while the worst case stays cubic. Print the turns: store the chosen $k$ for every cell and rebuild the plan recursively. Ask what changes if the machine may stamp non-adjacent places, where the answer is simply the number of different letters. Name the relatives, such as the previous chapter's bulb popping and the next chapter's box removal.
>
> **Classic mistakes.** Using $dp[k+1][j]$ instead of $dp[k][j]$, which loses the shared stroke. Filling the table by increasing $i$, when $dp[i+1][j]$ is not ready yet; fill by length or let $i$ run downwards. Skipping the length-1 base case and reading $dp[i+1][i]$. Treating $k = i + 1$ wrongly instead of using 0 for the empty middle. Counting groups of equal letters. Greedy rules such as stamping the most frequent letter first.

## One stroke for two equal letters {#wrap}

The word abcaab looks like a search over papers, and the table avoids it by asking one question about the first letter of each stretch: does it share a stroke with a later equal letter, and if so, which one. The shared stroke splits the stretch into the part inside, which is done afterwards on top, and the part from the partner onwards. Filling the stretches by increasing length gives about $n^3/6$ steps, 35 for our word and 166650 for a word of 100 places, where the search over papers has $4^6 = 4096$ states for our word alone and an impossible number for long ones. The same shape, with a different choice inside the stretch, appears in the next problems of this pattern.

<Quiz id="q4" />
