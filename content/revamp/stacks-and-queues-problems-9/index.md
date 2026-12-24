---
title: "Stacks and Queues, Round 2, 9: Calculator with Everything"
slug: "stacks-and-queues-problems-9"
date: "2026-12-24"
updated: "2026-12-24"
description: "A formula with the four operations and round brackets can be evaluated in one left-to-right pass with two stacks, one for values and one for waiting operators. The chapter builds it from the shunting-yard rule, compares it with a bracket-rewriting brute force and traces it on a worked example."
tags: [data-structures, algorithms, interview-problems, stacks-and-queues, c]
series: "Data Structures and Algorithms"
series_order: 231
teaches: [lc772-basic-calculator-iii]
mentions: [deque-adt, circular-array-deque, input-restricted-deque, output-restricted-deque]
prerequisites: [dsa-queues, stacks-and-queues-problems-8]
merged_from: []
---

The [chapter on infix, prefix and postfix](/infix-prefix-postfix-expressions#infix-to-postfix) turned a formula with brackets into postfix form by keeping the operators on a [stack](/introduction-to-stacks). An operator waits on that stack until something arrives that binds less tightly, a closing bracket is read, or the formula ends. The previous chapter, [Calculator with Four Operations and Calculator with Brackets](/stacks-and-queues-problems-8), evaluated formulas of two simpler kinds by keeping partial results on a stack.

This chapter combines the two ideas into the hard version of the calculator: one formula with all four operations, round brackets and spaces, evaluated directly. The postfix text is never written down. Whenever the conversion would move an operator to the output, the program applies the operator at once to the values waiting beside it.

## A calculator with the four operations and brackets {#lc772}

Practise it on LeetCode: 772. Basic Calculator III.

A text `s` holds a valid formula. It contains whole numbers that are not negative, the operators `+`, `-`, `*` and `/`, round brackets and spaces. No sign stands in front of a number. The task is to return the value of the formula under the usual rules. Brackets are worked out first, `*` and `/` come before `+` and `-`, and operators of the same kind go from left to right. Division cuts toward zero, as it does in C. The formula has at most 100 characters and its value fits in an `int`.

Our example is

2 * (3 + 4) - 20 / (1 + 4) * 3

Work it out by hand. The first bracket is $3 + 4 = 7$, and then $2 \times 7 = 14$. The second bracket is $1 + 4 = 5$. The division and the multiplication that follow are done from left to right, so $20 / 5 = 4$ and then $4 \times 3 = 12$. The answer is $14 - 12 = 2$. Going from right to left in the last step would give $20 / 15 = 1$ and a different result, so the order of equal operators is part of the problem.

### Brute force {#lc772-brute}

A direct method rewrites the text. Find the first closing bracket. The opening bracket that belongs to it is the last one before it, and between them is a formula without brackets. Work that flat formula out, write its value in place of the bracket pair, and shift the rest of the text to the left. Repeat until no bracket is left, and then work out the flat formula that remains.

A flat formula is worked out by repeatedly collapsing the leftmost `*` or `/` with its two neighbours, and when none is left, collapsing `+` and `-` from the left. A value written back into the text can be negative, so a flat formula may contain something like `2*-3`. The program treats a `+` or `-` that stands where a number is expected as the sign of that number.

On the example the text changes like this: `2*(3+4)-20/(1+4)*3`, then `2*7-20/(1+4)*3`, then `2*7-20/5*3`. This flat formula goes to `14-20/5*3`, then `14-4*3`, then `14-12`, and finally `2`.

Each bracket pair costs a scan and a shift of up to $n$ characters, and a flat formula with $k$ numbers costs up to $k$ collapses that each move up to $k$ items. In total the work is $\Theta(n^2)$. For $n = 1000$ characters that is about a million steps, which is acceptable, but the cost grows with the square of the length.

<details><summary>Brute force program</summary>

```c title="calc_full_brute.c"
#include <stdio.h>
#include <string.h>

#define MAXN 100

/* Brute force: rewrite the text. Find the first ), its ( is the last (
   before it, work out the flat formula between them, write the value in
   place of the bracket and shift the rest down. Repeat until no bracket
   is left, then work out the flat formula that remains. A flat formula
   is cut into numbers v[] and operators op[]; a + or - that comes where
   a number is expected is a sign of that number (values written back
   can be negative, so "2*-3" happens). Then the leftmost * or / is
   collapsed again and again, and finally + and - from the left. */
static int b_apply(int a, char c, int b)
{
    if (c == '+')
        return a + b;
    if (c == '-')
        return a - b;
    if (c == '*')
        return a * b;
    return a / b;
}

static void b_collapse(int v[], char op[], int *k, int j)
{
    int i;
    v[j] = b_apply(v[j], op[j], v[j + 1]);
    for (i = j + 1; i < *k; i++) {
        v[i] = v[i + 1];
        op[i - 1] = op[i];
    }
    (*k)--;
}

static int b_flat(const char *t, int from, int to)
{
    int v[MAXN], sign[MAXN];
    char op[MAXN];
    int k = 0, expect = 1, i, j;
    v[0] = 0;
    sign[0] = 1;
    for (i = from; i < to; i++) {
        if (t[i] >= '0' && t[i] <= '9') {
            v[k] = v[k] * 10 + (t[i] - '0');
            expect = 0;
        } else if (expect) {   /* a sign */
            if (t[i] == '-')
                sign[k] = -sign[k];
        } else {
            op[k++] = t[i];
            v[k] = 0;
            sign[k] = 1;
            expect = 1;
        }
    }
    for (i = 0; i <= k; i++)
        v[i] = sign[i] * v[i];
    for (;;) {
        for (j = 0; j < k; j++)
            if (op[j] == '*' || op[j] == '/')
                break;
        if (j == k)
            break;
        b_collapse(v, op, &k, j);
    }
    while (k > 0)
        b_collapse(v, op, &k, 0);
    return v[0];
}

int calc_full_brute(const char *s)
{
    char t[MAXN + 1], val[16];
    int n, i, j, close, open, len, v;
    /* copy without spaces */
    for (i = 0, n = 0; s[i] != '\0'; i++)
        if (s[i] != ' ')
            t[n++] = s[i];
    t[n] = '\0';
    for (;;) {
        close = 0;
        while (close < n && t[close] != ')')
            close++;
        if (close == n)
            break;
        open = close;
        while (t[open] != '(')
            open--;
        v = b_flat(t, open + 1, close);
        sprintf(val, "%d", v);
        len = (int)strlen(val);
        for (j = 0; j < len; j++)
            t[open + j] = val[j];
        for (j = close + 1; j <= n; j++)
            t[open + len + (j - close - 1)] = t[j];
        n = n - (close - open + 1) + len;
    }
    return b_flat(t, 0, n);
}

int main(void)
{
    const char *s = "2 * (3 + 4) - 20 / (1 + 4) * 3";
    printf("\"%s\" = %d\n", s, calc_full_brute(s));
    return 0;
}
```

```text output-of="calc_full_brute.c"
"2 * (3 + 4) - 20 / (1 + 4) * 3" = 2
```

</details>

### The key observation {#lc772-idea}

An operator cannot be applied when it is read, because something to its right may bind more tightly. In `2 * 3 + 4` the `*` can be applied when `+` arrives, but in `2 + 3 * 4` the `+` has to wait until the `*` is done. The rule that decides it is the one from the conversion to postfix, and it is the sentence to say to an interviewer.

1. Keep two stacks. `vals` holds numbers and finished parts of the formula. `ops` holds the operators and the opening brackets that are still waiting.
2. A number is pushed on `vals`. A multi-digit number is read whole before it is pushed.
3. An opening bracket is pushed on `ops` as a fence. Its precedence is 0, the lowest, so no operator ever pops it by the rule in step 5.
4. A closing bracket applies the operators on `ops` one after another until the fence is on top, and then removes the fence.
5. An operator `c` first applies every operator on top of `ops` whose precedence is at least that of `c`, and then pushes `c`. The precedence of `*` and `/` is 2, and that of `+` and `-` is 1.
6. At the end the operators left on `ops` are applied. The one value left on `vals` is the answer.

Applying an operator, which the code calls `reduce`, pops one operator and two values and pushes the result. The value popped first is the right operand, the same order as in postfix evaluation.

The words "at least" in step 5 make equal operators go from left to right. When the `*` in `20 / 5 * 3` arrives, the `/` on top has the same precedence 2, so it is applied first, and the result is $4 \times 3$. If the rule said "greater than", the `/` would stay on the stack and the `*` would be applied first, which gives $5 \times 3 = 15$ and then $20 / 15$.

<Quiz id="q1" />

### The solution in C {#lc772-code}

The program keeps both stacks in one structure `Calc` with arrays `vals` and `ops` and the two counters `vt` and `ot`, which are the numbers of entries. Three small helpers are in the full program below. `digit` tests for a digit character. `prec` returns 2 for `*` and `/`, 1 for `+` and `-`, and 0 for anything else, which in practice means the opening bracket. `reduce` pops an operator and two values and pushes the result, with `b` popped first and `a` second, so the result is `a op b`.

The main function reads the text from left to right. Its first part sets up the stacks and handles spaces, numbers and the opening bracket.

```c id="lc772-core"
int calc_full(const char *s)
{
    Calc k;
    int i;
    k.vt = 0;
    k.ot = 0;
    for (i = 0; s[i] != '\0'; i++) {
        char c = s[i];
        if (c == ' ')
            continue;
        if (digit(c)) {
            int num = c - '0';
            while (digit(s[i + 1]))
                num = 10 * num + s[++i] - '0';
            k.vals[k.vt++] = num;
        } else if (c == '(') {
            k.ops[k.ot++] = c;
```

The second part handles the closing bracket, the four operators and the end of the formula.

```c id="lc772-core-2"
        } else if (c == ')') {
            while (k.ops[k.ot - 1] != '(')
                reduce(&k);
            k.ot--;   /* drop the ( */
        } else {      /* + - * / */
            while (k.ot > 0 &&
                   prec(k.ops[k.ot - 1]) >= prec(c))
                reduce(&k);
            k.ops[k.ot++] = c;
        }
    }
    while (k.ot > 0)
        reduce(&k);
    return k.vals[0];
}
```

The number branch is the only place that uses a loop inside the loop. After reading the first digit, `while (digit(s[i + 1]))` keeps consuming digits with `s[++i]`, so `20` is pushed once as the value 20 and the main loop continues after its last digit. The opening bracket is pushed without reducing anything, because it is a fence and not an operator.

In the closing-bracket branch the loop `while (k.ops[k.ot - 1] != '(')` applies operators until the fence is on top, and `k.ot--` throws the fence away. In the operator branch the loop is the rule of step 5: while some operator is on `ops` and its precedence is at least that of the new operator, apply it. The fence has precedence 0, below every real operator, so the loop stops there. The new operator is pushed afterwards. The last loop, after the text is finished, applies what is left. The answer is `vals[0]`.

<details><summary>Full program</summary>

```c title="calc_full.c"
#include <stdio.h>

#define MAXN 100

/* s is a valid formula of at most MAXN characters: non-negative whole
   numbers, the operators + - * /, round brackets and spaces; no sign
   stands in front of a number. * and / are done before + and -, equal
   operators from left to right, division cuts toward 0 as C does.
   Returns the value.
   Two stacks: vals holds the numbers and the finished parts, ops holds
   the operators and the ( that are still waiting. An operator waits
   until something that binds less tightly, or a ), or the end comes. */
typedef struct {
    int vals[MAXN];
    int vt;
    char ops[MAXN];
    int ot;
} Calc;

static int digit(char c)
{
    return c >= '0' && c <= '9';
}

static int prec(char c)
{
    if (c == '*' || c == '/')
        return 2;
    if (c == '+' || c == '-')
        return 1;
    return 0;   /* the ( */
}

/* pop one operator and its two values, push the result */
static void reduce(Calc *k)
{
    int b = k->vals[--k->vt];
    int a = k->vals[--k->vt];
    char op = k->ops[--k->ot];
    int r;
    if (op == '+')
        r = a + b;
    else if (op == '-')
        r = a - b;
    else if (op == '*')
        r = a * b;
    else
        r = a / b;
    k->vals[k->vt++] = r;
}

int calc_full(const char *s)
{
    Calc k;
    int i;
    k.vt = 0;
    k.ot = 0;
    for (i = 0; s[i] != '\0'; i++) {
        char c = s[i];
        if (c == ' ')
            continue;
        if (digit(c)) {
            int num = c - '0';
            while (digit(s[i + 1]))
                num = 10 * num + s[++i] - '0';
            k.vals[k.vt++] = num;
        } else if (c == '(') {
            k.ops[k.ot++] = c;
        } else if (c == ')') {
            while (k.ops[k.ot - 1] != '(')
                reduce(&k);
            k.ot--;   /* drop the ( */
        } else {      /* + - * / */
            while (k.ot > 0 &&
                   prec(k.ops[k.ot - 1]) >= prec(c))
                reduce(&k);
            k.ops[k.ot++] = c;
        }
    }
    while (k.ot > 0)
        reduce(&k);
    return k.vals[0];
}

int main(void)
{
    const char *s = "2 * (3 + 4) - 20 / (1 + 4) * 3";
    printf("\"%s\" = %d\n", s, calc_full(s));
    return 0;
}
```

</details>

```text id="lc772-out" output-of="calc_full.c"
"2 * (3 + 4) - 20 / (1 + 4) * 3" = 2
```

<SeeLink src="verify/see/calc_full.c" output="lc772-out" label="Step through this in See" />

### Trace on our example {#lc772-trace}

The trace shows, after each token that does something, the contents of both stacks, with the bottom on the left. Only the first character of a number is shown in the column `c`, so the entry for the number 20 starts with `2`.

1. The number `2` is pushed on `vals`: `vals=[2]`, `ops=[]`.
2. The `*` finds `ops` empty, so nothing is reduced and it is pushed: `ops=[*]`.
3. The `(` is pushed as a fence: `ops=[* (]`. Then `3` is pushed, the `+` is pushed on top of the fence, and `4` is pushed. Now `vals=[2 3 4]` and `ops=[* ( +]`. When the `+` arrived, the top of `ops` was the fence with precedence 0, which is below 1, so the `*` underneath was protected and stayed.
4. The `)` applies operators until the fence is on top. It applies `+` to 3 and 4, giving 7, and removes the fence. Now `vals=[2 7]` and `ops=[*]`.
5. The `-` arrives with `*` on top. The precedence 2 is at least 1, so `*` is applied to 2 and 7, giving 14. Then `-` is pushed: `vals=[14]`, `ops=[-]`.
6. The number 20 is read whole and pushed. The `/` arrives with `-` on top. The precedence 1 is smaller than 2, so nothing is reduced and `/` waits above the `-`: `vals=[14 20]`, `ops=[- /]`.
7. The next `(` is pushed, `1` is pushed, the `+` goes on top of the fence, and `4` is pushed. Now `vals=[14 20 1 4]` and `ops=[- / ( +]`.
8. The `)` applies `1 + 4 = 5` and removes the fence: `vals=[14 20 5]`, `ops=[- /]`.
9. The `*` arrives with `/` on top. Both have precedence 2, so the `/` is applied first: $20 / 5 = 4$. The `*` is pushed, and then `3` is pushed. Now `vals=[14 4 3]` and `ops=[- *]`.
10. The text has ended. The first reduce applies `*` to 4 and 3, giving 12, and the second applies `-` to 14 and 12, giving 2.

The program prints 2, the value found by hand and by the brute force. The order of the steps matches the reasoning. The `+` inside a bracket never touches the `*` outside it. The `/` waits for its right operand, which is a whole bracket. The two final reduces come out in stack order, with the tighter operator first.

<Quiz id="q2" />

<details><summary>Trace of the run</summary>

```text id="lc772-trace" output-of="calc_full_trace.c"
s = "2 * (3 + 4) - 20 / (1 + 4) * 3"
i=0  c='2'  number 2: push on vals; vals=[2] ops=[]
i=2  c='*'  push * on ops; vals=[2] ops=[*]
i=4  c='('  push ( on ops; vals=[2] ops=[* (]
i=5  c='3'  number 3: push on vals; vals=[2 3] ops=[* (]
i=7  c='+'  push + on ops; vals=[2 3] ops=[* ( +]
i=9  c='4'  number 4: push on vals; vals=[2 3 4] ops=[* ( +]
i=10 c=')'  reduce 3 + 4 = 7; drop the (; vals=[2 7] ops=[*]
i=12 c='-'  reduce 2 * 7 = 14; push - on ops; vals=[14] ops=[-]
i=14 c='2'  number 20: push on vals; vals=[14 20] ops=[-]
i=17 c='/'  push / on ops; vals=[14 20] ops=[- /]
i=19 c='('  push ( on ops; vals=[14 20] ops=[- / (]
i=20 c='1'  number 1: push on vals; vals=[14 20 1] ops=[- / (]
i=22 c='+'  push + on ops; vals=[14 20 1] ops=[- / ( +]
i=24 c='4'  number 4: push on vals; vals=[14 20 1 4] ops=[- / ( +]
i=25 c=')'  reduce 1 + 4 = 5; drop the (; vals=[14 20 5] ops=[- /]
i=27 c='*'  reduce 20 / 5 = 4; push * on ops; vals=[14 4] ops=[- *]
i=29 c='3'  number 3: push on vals; vals=[14 4 3] ops=[- *]
end: reduce 4 * 3 = 12; reduce 14 - 12 = 2; vals=[2] ops=[]
answer vals[0] = 2
```

</details>

### Cost and edge cases {#lc772-cost}

**Time.** The loop reads every character once. The loops inside it look nested, but each of their turns removes something from a stack, and every item is pushed only once. Each number is pushed once and popped at most once as an operand, each operator is pushed once and popped once by a reduce, and each opening bracket is pushed once and removed once. A reduce pops three things and pushes one. Together the stack operations are a small constant multiple of the number of tokens, so the running time is $\Theta(n)$ for a formula of $n$ characters. The brute force needed $\Theta(n^2)$.

On the example there are 6 operators, so there are 6 reduce calls: $3 + 4$, $2 \times 7$, $1 + 4$, $20 / 5$, $4 \times 3$ and $14 - 12$. The stacks are never deeper than 4 entries each.

**Space.** The two stacks together hold at most one entry for each token, so the space is $\Theta(n)$. The deepest case is a formula of nested brackets such as `((((1))))`, where four fences sit on `ops` at the same time.

**Edge cases.**

- A formula that is a single number, such as `7`, has no operator. The final loop does nothing and `vals[0]` is the answer. The same holds for `(7)`, where the fence is pushed and then dropped.
- In `6 - 4 / 2` the `/` waits above the `-`, and the value is $6 - 2 = 4$.
- Equal operators go from left to right. `100 / 10 / 5` is $10 / 5 = 2$, and not $100 / 2 = 50$. `8 / 3 * 3` is $2 \times 3 = 6$, and not 8, because the division is done first and cuts the 8 / 3 down to 2.
- A bracket can have a negative value even if no number does. `(0 - 7) / 2` is $-7 / 2 = -3$ and `7 / (0 - 2)` is also $-3$, because division cuts toward zero. A language whose integer division rounds down would give $-4$ for both.
- `((((1))))` pushes four fences and drops four, and the value is 1.
- Spaces are skipped. Several digits in a row make one number, so `1000 * (1000 - 1)` gives 999000.
- A product can exceed an `int`. The problem promises that the value fits; a larger range needs `long` values.

**A sign in front of a number.** The statement allows no sign at the start or just after an opening bracket, so `-7 / 2` is outside it. The usual extension adds a flag that is 1 whenever a number or an opening bracket is expected, which is at the start, after an opening bracket and after an operator. When an operator is read while the flag is 1, a 0 is pushed on `vals` first, so `-7 / 2` is read as `0 - 7 / 2`. This is correct because $(-a) \times b = -(a \times b)$ and $(-a) / b = -(a / b)$ with the cut toward zero of C.

> [!NOTE] Interview corner
> **What to say aloud.** "I keep two stacks, one for values and one for operators that are still waiting. An operator may be applied only when something that binds less tightly, a closing bracket or the end of the text arrives. So a new operator first applies every operator on top whose precedence is at least its own, and then it is pushed. The opening bracket is a fence with precedence 0 and the closing bracket applies operators down to the fence. Every token is pushed once and popped once, so it is $O(n)$ time and $O(n)$ space."
>
> **Usual follow-ups.** How are signs in front of numbers handled? Push a 0 when an operator appears where a number is expected, as described above. What about a power operator `^`, which is right associative? Pop only the operators with strictly higher precedence when `^` arrives, as in the [chapter on infix and postfix](/infix-prefix-postfix-expressions#right-assoc). Can recursion replace the operator stack? Yes, a recursive version has a function for a sum of terms, one for a product of factors and one for a factor that is a number or a bracketed sum; the call stack takes the place of `ops`, and the time is still $O(n)$. What if the input can be invalid? Check that two values are present before each reduce, that a closing bracket finds a fence, that no fence is left at the end, and that no division by zero happens, and return an error status.
>
> **Classic mistakes.** Using "greater than" in place of "at least", which makes `20 / 5 * 3` and `20 - 5 - 3` come out wrong. Letting the opening bracket take part in the precedence test, or forgetting to remove it at the closing bracket. Swapping the operands in `reduce`, which turns `a - b` into `b - a`. Applying an operator when it is read in place of when it is popped. Reading `20` as the digits 2 and 0. Forgetting the final loop that applies the remaining operators.

<Quiz id="q3" />

<Quiz id="q4" />

<Quiz id="q5" />

## What the two stacks achieve {#summary}

The calculator is the conversion to postfix with the output replaced by immediate evaluation. Numbers go on one stack and operators on another, an operator acts only when it is clear that nothing to its right can bind more tightly, and a bracket is a fence that protects what lies below it. The comparison "at least" makes equal operators go from left to right. Every token is pushed and popped once, so the time is linear, compared with the quadratic cost of rewriting the text.

The same two-stack structure extends to signs, to a right-associative power operator and to error checking, and the recursive version moves the operator stack into the call stack.
