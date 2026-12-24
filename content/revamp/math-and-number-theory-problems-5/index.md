---
title: "Math and Number Theory, Round 2, 5: Equalising by Raising All but One and Decimal Expansion with a Repeating Part"
slug: "math-and-number-theory-problems-5"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two number problems whose answers come from structure instead of simulation: the fewest moves that level an array when every move raises all elements but one, and a fraction written as a decimal with the repeating digits in brackets."
tags: [data-structures, algorithms, interview-problems, math-and-number-theory, c]
series: "Data Structures and Algorithms"
series_order: 193
teaches: [lc453-minimum-moves-to-equal-array-elements, lc166-fraction-to-recurring-decimal]
mentions: [math-and-number-theory]
prerequisites: [math-and-number-theory, math-and-number-theory-problems-4]
merged_from: []
---

The [math and number theory chapter](/math-and-number-theory) collects a small set of tools: integer division and remainders ([modular arithmetic](/math-and-number-theory#modular)), the greatest common divisor, primes, fast powers and [digit manipulation](/math-and-number-theory#digits). Problems of this pattern look like simulations, and the working answer comes from looking at the structure of the numbers: a formula, or a fact about remainders, replaces the step-by-step process. The first problem here reduces a long sequence of moves to a sum of differences. The second turns long division into a loop that stops as soon as a remainder comes back, using the fact that only a few remainders exist. Both are medium problems, and both are decided by the observation, since the code that follows is short.

## Levelling by raising all but one {#lc453}

Practise it on LeetCode: 453. Minimum Moves to Equal Array Elements.

You are given `n` whole numbers. One move chooses one element and adds 1 to every other element. The task is to find the fewest moves after which all elements are equal. In our version `n` is at most 1000 and every element lies between -100000 and 100000.

Take the array 3, 8, 5, 6. After one move that skips the 8, the array is 4, 8, 6, 7. The target is to reach a state like 13, 13, 13, 13, and the answer for this array turns out to be 10 moves.

### Brute force {#lc453-brute}

The brute force carries out the moves. As long as the elements are not all equal, it leaves the largest element alone and adds 1 to all the others, and it counts the moves. Skipping the largest is a sensible choice because that element is already furthest ahead, and raising it would only widen the gap.

Each move touches all `n` elements, and the number of moves can be as large as the gap between the elements allows. For one element at -100000 and 999 elements at 100000 the answer is 199800000 moves, and each move updates 999 elements, so the simulation needs roughly 200 billion operations. That is far too slow.

<details><summary>Brute force program</summary>

```c title="min_moves_brute.c"
#include <stdio.h>

/* Brute force: do the moves. Each move leaves the
   largest element alone and raises all others. */
int min_moves_brute(const int a0[], int n)
{
    int a[1000], i, big, moves = 0, equal;
    for (i = 0; i < n; i++)
        a[i] = a0[i];
    for (;;) {
        equal = 1;
        big = 0;
        for (i = 1; i < n; i++) {
            if (a[i] != a[0])
                equal = 0;
            if (a[i] > a[big])
                big = i;
        }
        if (equal)
            return moves;
        for (i = 0; i < n; i++)
            if (i != big)
                a[i]++;
        moves++;
    }
}

int main(void)
{
    int a[] = {3, 8, 5, 6};
    printf("%d moves\n", min_moves_brute(a, 4));
    return 0;
}
```

```text output-of="min_moves_brute.c"
10 moves
```

</details>

### The key observation {#lc453-idea}

Adding 1 to every element of an array changes no difference between two elements. Therefore, adding 1 to all elements except one changes the differences in the same way as subtracting 1 from that one element would. One move is the same as lowering one element by 1, if we only care about how the elements compare with each other.

The elements are equal exactly when all differences are 0, and lowering can only go down. So the common value can never end below the smallest element, and the cheapest target is the smallest element itself. Every element `a[i]` has to come down by `a[i] - smallest`, and these amounts add up to the answer.

For 3, 8, 5, 6 the smallest value is 3. The gaps to it are 0, 5, 2 and 3, and their sum is 10. This agrees with the brute force. The common value that the real array ends on is the smallest value plus the number of moves, 3 + 10 = 13, which is also the final value in the trace below.

<Quiz id="q1" />

### The solution in C {#lc453-code}

The function makes two passes. The first pass finds the smallest element, and the second pass adds `a[i] - smallest` to `moves`. The test `n == 0` comes first because the function reads `a[0]` right afterwards. Each gap is at most 200000 and there are at most 1000 of them, so `moves` never exceeds 200000000 and fits in an `int`.

```c title="min_moves.c"
#include <stdio.h>

/* One move raises every element except one by 1.
   Returns the fewest moves that make all n
   elements equal (n >= 0, |a[i]| <= 100000,
   n <= 1000, so the answer fits in an int). */
int min_moves(const int a[], int n)
{
    int i, smallest, moves = 0;
    if (n == 0)
        return 0;
    smallest = a[0];
    for (i = 1; i < n; i++)
        if (a[i] < smallest)
            smallest = a[i];
    for (i = 0; i < n; i++)
        moves += a[i] - smallest;
    return moves;
}

int main(void)
{
    int a[] = {3, 8, 5, 6};
    printf("%d moves\n", min_moves(a, 4));
    return 0;
}
```

```text id="lc453-out" output-of="min_moves.c"
10 moves
```

<SeeLink src="verify/see/min_moves.c" output="lc453-out" label="Step through this in See" />

### Trace on our example {#lc453-trace}

The trace box below has two parts. The first part replays the brute force, one line per move, with the skipped index in brackets. In the first three moves the element at index 1, the 8, is skipped, and the others rise from 3, 5, 6 to 6, 8, 9. After move 10 all four elements are 13.

The second part follows the solution. In the first pass `smallest` starts at 3, and the values 8, 5 and 6 do not lower it. In the second pass `moves` grows by 0, 5, 2 and 3, taking the values 0, 5, 7 and 10. The last line shows that the smallest value plus the moves, 3 + 10, is the 13 that the brute force reached.

<details><summary>Trace of the run</summary>

```text id="lc453-trace" output-of="min_moves_trace.c"
start         3  8  5  6
move  1 (skip index 1)  4  8  6  7
move  2 (skip index 1)  5  8  7  8
move  3 (skip index 1)  6  8  8  9
move  4 (skip index 3)  7  9  9  9
move  5 (skip index 1)  8  9 10 10
move  6 (skip index 2)  9 10 10 11
move  7 (skip index 3) 10 11 11 11
move  8 (skip index 1) 11 11 12 12
move  9 (skip index 2) 12 12 12 13
move 10 (skip index 3) 13 13 13 13
all equal to 13 after 10 moves
pass 1: smallest starts at 3
  i=1 a[i]=8 smallest=3
  i=2 a[i]=5 smallest=3
  i=3 a[i]=6 smallest=3
pass 2: moves += a[i] - 3
  i=0 a[i]=3 a[i]-smallest=0 moves=0
  i=1 a[i]=8 a[i]-smallest=5 moves=5
  i=2 a[i]=5 a[i]-smallest=2 moves=7
  i=3 a[i]=6 a[i]-smallest=3 moves=10
answer 10, final value would be smallest + moves = 13
```

</details>

### Cost and edge cases {#lc453-cost}

The first pass makes `n - 1` comparisons and the second pass makes `n` additions, so the running time is $O(n)$. The function uses a few `int` variables, which is $O(1)$ extra space. The brute force costs $O(n)$ per move and needs as many moves as the answer, which grows with both `n` and the spread of the values.

Edge cases the function handles:

- An empty array returns 0 because of the first test.
- One element, such as 7, returns 0, and so does an array of equal elements such as 4, 4, 4, because every gap is 0.
- Negative values need no special treatment. For -3 and 5 the smallest is -3, the gap is 8, and the answer is 8.
- The largest allowed case, one element at -100000 and 999 at 100000, gives 199800000, which fits in an `int`.

> [!NOTE] Interview corner
> **Say aloud.** "Raising n - 1 elements by 1 changes the differences exactly as lowering one element by 1. The target is the minimum, so the answer is the sum of the gaps to the minimum. I check n = 0 and the case where all elements are equal."
>
> **Follow-ups.** If a move adds or subtracts 1 on a single element, the best target changes to the median, since the total distance to a target is smallest there (see [the median section](/math-and-number-theory#median)). To report the final common value, return the minimum plus the answer. If a move lowers n - 1 elements, the situation is mirrored and the target is the maximum.
>
> **Classic mistakes.** The one-line form `sum - n * smallest` is correct, but with values up to a billion and 100000 elements the sum needs a 64-bit type, while adding the gaps one by one keeps each term small. Another mistake is taking the average as the target. Reading `a[0]` before the test for an empty array is a third, and simulating the moves runs out of time.

<Quiz id="q2" />

## A fraction as a repeating decimal {#lc166}

Practise it on LeetCode: 166. Fraction to Recurring Decimal.

You are given two integers, a numerator `num` and a nonzero denominator `den`. Write the fraction as text: the whole part, and if needed a decimal point followed by the digits. When the digits after the point repeat for ever, the repeating block goes in round brackets, so 1 / 3 is written 0.(3). There are no trailing zeros and a minus sign appears when the value is negative. In our version `num` can be any `int`, including -2147483648, and `den` satisfies 1 <= |den| <= 10000.

Our example is 5 / 12, which is 0.41666... and is written 0.41(6). A second example, -50 / 8, is -6.25 and has no repeating part.

### Brute force {#lc166-brute}

The brute force does the long division for a fixed number of digits, 3 * |den| + 10 of them, and stores the digits in a string. It then looks for the first position `s` and the shortest length `p` such that the digits repeat with period `p` from position `s` on. This needs three nested loops over the digit string, and each check compares many digits. It works, and it is useful as a reference, but it does far more work than the problem needs. The key observation below shows that the long division itself already tells us when the repeat starts.

<details><summary>Brute force program</summary>

```c title="fraction_str_brute.c"
#include <stdio.h>
#include <string.h>

/* Brute force: write out 3 * |den| + 10 digits of the
   long division, then look for the first place s and the
   shortest length p such that the digits repeat with
   period p from s on. No remainder table. */
void fraction_str_brute(int num, int den, char out[])
{
    static char d[30100];
    unsigned a = num < 0 ? 0u - (unsigned)num : (unsigned)num;
    unsigned b = den < 0 ? 0u - (unsigned)den : (unsigned)den;
    unsigned r = a % b;
    int len = 0, i, s, p, L = 3 * (int)b + 10, ok;
    if ((num < 0) != (den < 0) && num != 0)
        out[len++] = '-';
    len += sprintf(out + len, "%u", a / b);
    for (i = 0; i < L; i++) {
        r *= 10;
        d[i] = (char)('0' + r / b);
        r %= b;
    }
    for (s = 0; s < L; s++)
        for (p = 1; p <= (int)b; p++) {
            ok = 1;
            for (i = s; i + p < L && ok; i++)
                if (d[i] != d[i + p])
                    ok = 0;
            if (!ok)
                continue;
            if (p == 1 && d[s] == '0') {        /* zeros for ever */
                if (s > 0) {
                    out[len++] = '.';
                    memcpy(out + len, d, (size_t)s);
                    len += s;
                }
            } else {
                out[len++] = '.';
                memcpy(out + len, d, (size_t)s);
                len += s;
                out[len++] = '(';
                memcpy(out + len, d + s, (size_t)p);
                len += p;
                out[len++] = ')';
            }
            out[len] = '\0';
            return;
        }
}

int main(void)
{
    char out[10100];
    fraction_str_brute(5, 12, out);
    printf("5 / 12 = %s\n", out);
    return 0;
}
```

```text output-of="fraction_str_brute.c"
5 / 12 = 0.41(6)
```

</details>

### The key observation {#lc166-idea}

Long division produces one digit per step. With the current remainder `r`, the next digit is `r * 10 / den` and the next remainder is `r * 10 % den`. The next digit and the next remainder depend on `r` alone. Two facts follow.

If a remainder is 0, the division ends and the decimal terminates. Otherwise the remainder is one of the numbers 1, 2, ..., `den - 1`, so after at most `den - 1` steps some remainder has to come back, which is the pigeonhole principle. When a remainder comes back, everything after it repeats, because the future depends only on the remainder.

So the program remembers, for each remainder, the position in the output where the digit made from it was written. When a remainder shows up a second time, the repeating block starts at the remembered position of that remainder and ends at the end of the output. Remainders are small whole numbers below `den`, so an array with one cell per remainder works as the lookup table, and no hash map is needed.

The program stores remainders and not digits. The same digit can come from different remainders. For 1 / 17 the digits are 0.0588235294117647 and then repeat, and the digit 8 appears twice in a row inside one block, so a repeated digit proves nothing. Only a repeated remainder does.

### The solution in C {#lc166-code}

The function has two parts. The first part prepares the sign and the whole part. The magnitudes `a` and `b` are stored as `unsigned` values. Negating -2147483648 as an `int` would overflow, while `0u - (unsigned)num` is well defined because unsigned arithmetic wraps around, and it gives 2147483648. The minus sign is written when exactly one of the two numbers is negative and `num` is not 0, so 0 / -7 is written as 0. The whole part `a / b` is written with `sprintf`, and if `r = a % b` is 0 the function is already finished.

```c id="lc166-core"
/* Writes num / den as text into out, repeating digits in
   brackets: 5 / 12 gives 0.41(6). den != 0, |den| <= 10000.
   out needs 10100 chars. */
void fraction_str(int num, int den, char out[])
{
    int seen[MAXDEN];   /* seen[r]: where the digit
                           of remainder r is in out */
    unsigned a, b, r;
    int len = 0, k;
    a = num < 0 ? 0u - (unsigned)num : (unsigned)num;
    b = den < 0 ? 0u - (unsigned)den : (unsigned)den;
    if ((num < 0) != (den < 0) && num != 0)
        out[len++] = '-';
    len += sprintf(out + len, "%u", a / b);
    r = a % b;
    if (r == 0) {
        out[len] = '\0';
        return;
    }
```

The second part is the long division with the table. It writes the point, clears `seen`, and then repeats one step per digit until the remainder is 0 or has been seen. Each step records the position of the digit it is about to write, multiplies the remainder by 10, writes the digit and keeps the new remainder. Because `seen[r]` is 0 for an unseen remainder, the table works with the position stored directly, as the position of any digit is at least 2 (the whole part and the point come first).

```c id="lc166-core2"
    out[len++] = '.';
    for (k = 0; k < (int)b; k++)
        seen[k] = 0;
    while (r != 0 && seen[r] == 0) {
        seen[r] = len;
        r = r * 10;
        out[len++] = (char)('0' + r / b);
        r = r % b;
    }
    if (r != 0) {   /* r came before */
        for (k = len; k > seen[r]; k--)
            out[k] = out[k - 1];
        out[seen[r]] = '(';
        out[len + 1] = ')';
        len += 2;
    }
    out[len] = '\0';
}
```

After the loop, `r != 0` means the loop stopped because `r` was seen before. The digits from position `seen[r]` to the end are the repeating block. The `for` loop shifts them one place to the right, `(` goes into the gap at `seen[r]`, and `)` goes after the last digit.

<details><summary>Full program</summary>

```c title="fraction_str.c"
#include <stdio.h>

#define MAXDEN 10000

/* Writes num / den as text into out, repeating digits in
   brackets: 5 / 12 gives 0.41(6). den != 0, |den| <= 10000.
   out needs 10100 chars. */
void fraction_str(int num, int den, char out[])
{
    int seen[MAXDEN];   /* seen[r]: where the digit
                           of remainder r is in out */
    unsigned a, b, r;
    int len = 0, k;
    a = num < 0 ? 0u - (unsigned)num : (unsigned)num;
    b = den < 0 ? 0u - (unsigned)den : (unsigned)den;
    if ((num < 0) != (den < 0) && num != 0)
        out[len++] = '-';
    len += sprintf(out + len, "%u", a / b);
    r = a % b;
    if (r == 0) {
        out[len] = '\0';
        return;
    }
    out[len++] = '.';
    for (k = 0; k < (int)b; k++)
        seen[k] = 0;
    while (r != 0 && seen[r] == 0) {
        seen[r] = len;
        r = r * 10;
        out[len++] = (char)('0' + r / b);
        r = r % b;
    }
    if (r != 0) {   /* r came before */
        for (k = len; k > seen[r]; k--)
            out[k] = out[k - 1];
        out[seen[r]] = '(';
        out[len + 1] = ')';
        len += 2;
    }
    out[len] = '\0';
}

int main(void)
{
    char out[10100];
    fraction_str(5, 12, out);
    printf("5 / 12 = %s\n", out);
    fraction_str(-50, 8, out);
    printf("-50 / 8 = %s\n", out);
    return 0;
}
```

</details>

```text id="lc166-out" output-of="fraction_str.c"
5 / 12 = 0.41(6)
-50 / 8 = -6.25
```

### Trace on our example {#lc166-trace}

For 5 / 12 the whole part is 0 and the remainder is 5, so the output starts as `0.` and the first digit goes to position 2.

1. Step 1: the remainder 5 is new, so `seen[5]` is set to 2. Then 50 / 12 gives the digit 4 and the new remainder is 2. The output is `0.4`.
2. Step 2: the remainder 2 is new and `seen[2]` is 3. Then 20 / 12 gives the digit 1 and the remainder is 8. The output is `0.41`.
3. Step 3: the remainder 8 is new and `seen[8]` is 4. Then 80 / 12 gives the digit 6, and the new remainder is 80 - 72 = 8 again. The output is `0.416`.
4. The loop test now sees `seen[8]` set to 4. The remainder 8 was seen at position 4, so the repeat starts at the digit 6.

The insertion step shifts the 6 one place right, writes `(` at position 4 and `)` after the 6. The result is `0.41(6)`.

<Quiz id="q3" />

<details><summary>Trace of the run</summary>

```text id="lc166-trace" output-of="fraction_str_trace.c"
integer part 0, remainder r=5, out="0."
step 1: r=5 not seen, seen[5]=2; r*10=50; digit=50/12=4; new r=2, out="0.4"
step 2: r=2 not seen, seen[2]=3; r*10=20; digit=20/12=1; new r=8, out="0.41"
step 3: r=8 not seen, seen[8]=4; r*10=80; digit=80/12=6; new r=8, out="0.416"
step 4: r=8 was seen at index 4: repeat starts there
result 0.41(6)
```

</details>

### Cost and edge cases {#lc166-cost}

Only the nonzero remainders 1 to `den - 1` can be stored, and each one is stored at most once, so the loop makes at most `den - 1` passes. Clearing the table costs `den`, and the bracket shift moves at most `den - 1` digits. The time is $O(den)$ and the table needs $O(den)$ space. The output has at most about `den` digits after the point.

Some results that exercise the cases:

- 1 / 2 is 0.5 and 1 / 8 is 0.125. For 1 / 8 the remainders are 1, 2, 4 and then 0, so the decimal ends.
- 1 / 6 is 0.1(6) and 22 / 7 is 3.(142857). The block for 22 / 7 has 6 digits, the largest possible for a denominator of 7, and the whole part 3 comes from `a / b` before the loop.
- 3 / 9999 is 0.(0003): zeros can start a repeating block, which is why the table stores positions and not digit values.
- 1 / 10000 is 0.0001, and 7 / 1 is 7 with no point at all.
- 0 / -7 is 0 and 1 / -6 is -0.1(6), which follows from the sign rule.
- -2147483648 / -1 is 2147483648, which does not fit in an `int`. The unsigned magnitudes make this safe, since the text is written with `%u`.

> [!NOTE] Interview corner
> **Say aloud.** "This is long division. The remainder decides everything that comes next, so a repeated remainder means a repeating block. I store the output position of the first time each remainder appears. I handle the sign first, work with unsigned magnitudes so that the smallest int does not overflow, and treat a remainder of 0 as the end."
>
> **Follow-ups.** Why does it finish within `den` steps? Because there are only `den` possible remainders. How long can the block be? At most `den - 1` digits. Which fractions end? After dividing both numbers by their gcd (see [Euclid's algorithm](/math-and-number-theory#euclid)), the denominator has no prime factors other than 2 and 5. For a large denominator a hash map from remainder to position replaces the array. To save memory, Floyd's cycle detection finds the cycle in the remainder sequence without a table.
>
> **Classic mistakes.** The position of the bracket is off by one if the point is not counted. The sign goes wrong for 0 / -7 or for two negative numbers. Negating the smallest `int` overflows. Storing digits in the table, as explained above, gives wrong blocks. Forgetting the whole part when `|num| > |den|` gives a wrong start.

<Quiz id="q4" />

<Quiz id="q5" />

## Differences and remainders as working tools {#tools}

Both problems replace a process by a fact about numbers. In the first problem the fact is that adding 1 to everything changes no difference, so the process of raising all but one element is the same as lowering a single element, and the answer is a sum of gaps in two passes. In the second problem the fact is that the remainder determines the rest of the long division, so a table indexed by remainder finds the repeat in at most `den - 1` steps.

Try next: change the first problem so that one move lowers every element except one by 1, and find the answer for 3, 8, 5, 6 by the mirrored argument. Then change the second problem to base 2 and write 1 / 10 in binary with a bracketed block. The same loop works with 2 in place of 10.
