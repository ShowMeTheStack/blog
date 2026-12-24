---
title: "Stacks and Queues, Round 2, 8: Calculator with Four Operations and Calculator with Brackets"
slug: "stacks-and-queues-problems-8"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two calculators that read a formula once from left to right and keep what is still waiting on a stack. The first handles plus, minus, times and divide with the usual precedence, and the second handles plus and minus with nested brackets."
tags: [data-structures, algorithms, interview-problems, stacks-and-queues, c]
series: "Data Structures and Algorithms"
series_order: 230
teaches: [lc227-basic-calculator-ii, lc224-basic-calculator]
mentions: [deque-adt, circular-array-deque, input-restricted-deque, output-restricted-deque]
prerequisites: [dsa-queues, stacks-and-queues-problems-7]
merged_from: []
---

[Stacks](/introduction-to-stacks) are the tool for anything that must be finished in the reverse order of its start, and the chapter on [infix, prefix and postfix expressions](/infix-prefix-postfix-expressions#postfix-evaluation) used one to evaluate a formula. The [previous chapter](/stacks-and-queues-problems-7) evaluated a postfix formula with a stack of values. People write formulas in infix form, so this chapter evaluates infix text directly, without first converting it to postfix. In the first problem the stack holds the terms of a sum, and in the second it holds the state that is waiting outside an opening bracket.

## A calculator with plus, minus, times and divide {#lc227}

Practise it on LeetCode: 227. Basic Calculator II.

A text holds a formula made of whole numbers that are not negative, the four operators `+`, `-`, `*` and `/`, and spaces. There are no brackets. The task is to return the value of the formula. Multiplication and division are done before addition and subtraction, operators of the same kind go from left to right, and division cuts toward zero as it does in C, so 20 / 6 is 3. The text has at most 100 characters and the value fits in an `int`.

Our example is `14 - 3 * 4 + 20 / 6`. The product 3 * 4 is 12 and the quotient 20 / 6 is 3, so the value is 14 - 12 + 3 = 5. Applying every operator at the moment it is read gives 14 - 3 = 11 and then 11 * 4 = 44, which is wrong, so the program has to delay the subtraction until it knows what follows the 3.

### Brute force {#lc227-brute}

The direct approach cuts the text into numbers and operators. It then looks for the leftmost `*` or `/`, replaces that operation and its two numbers by one number, and shifts the rest of the lists down. When no `*` or `/` is left, it does the same from the left with `+` and `-`. On our example the formula goes through `14 - 3 * 4 + 20 / 6`, then `14 - 12 + 20 / 6`, then `14 - 12 + 3`, then `2 + 3`, and finally 5.

Each collapse scans and shifts up to as many items as there are operators, and there is one collapse per operator. With about half as many operators as characters, a text of 100000 characters has about 50000 operators and the work is about 50000 * 50000 steps, roughly 2.5 billion. The time is $\Theta(n^2)$.

<details><summary>Brute force program</summary>

```c title="calc_four_brute.c"
#include <stdio.h>

#define MAXN 100

/* Brute force: cut the formula into numbers v[0..k] and the operators
   op[0..k-1] between them. Then collapse the leftmost * or / again and
   again (v[j] op[j] v[j+1] becomes one number, the rest shifts down),
   and when none is left, collapse from the left with + and -. */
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

static void b_collapse(int v[], char op[],
                       int *k, int j)
{
    int i;
    v[j] = b_apply(v[j], op[j], v[j + 1]);
    for (i = j + 1; i < *k; i++) {
        v[i] = v[i + 1];
        op[i - 1] = op[i];
    }
    (*k)--;
}

int calc_four_brute(const char *s)
{
    int v[MAXN];
    char op[MAXN];
    int k = 0, i, j;
    v[0] = 0;
    for (i = 0; s[i] != '\0'; i++) {
        if (s[i] >= '0' && s[i] <= '9')
            v[k] = v[k] * 10 + (s[i] - '0');
        else if (s[i] != ' ') {
            op[k++] = s[i];
            v[k] = 0;
        }
    }
    /* k operators, k + 1 numbers */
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

int main(void)
{
    const char *s = "14 - 3 * 4 + 20 / 6";
    printf("\"%s\" = %d\n", s, calc_four_brute(s));
    return 0;
}
```

```text output-of="calc_four_brute.c"
"14 - 3 * 4 + 20 / 6" = 5
```

</details>

### The key observation {#lc227-idea}

A formula without brackets is a sum of terms, and `*` and `/` only act inside one term. In `14 - 3 * 4 + 20 / 6` the terms are 14, -(3 * 4) and 20 / 6, which are 14, -12 and 3. So the program can collect the terms on a stack and add them up at the end.

The point to say aloud is when each decision is made. A number is complete only when the next operator (or the end of the text) arrives, so the program remembers the operator that came before the number, starting with `+`. If that operator was `+`, the number is a new term and is pushed. If it was `-`, the number is a new negative term and its negative is pushed. If it was `*` or `/`, the number belongs to the term on top of the stack, so the top is multiplied or divided by it.

Pushing a negative term and changing it later stays correct. For multiplication, (-3) * 4 = -12 = -(3 * 4). For division, C cuts toward zero, so (-a) / b = -(a / b) and the sign may travel with the term.

<Quiz id="q2" />

### The solution in C {#lc227-code}

The function reads the text one character at a time. Spaces are skipped. A digit extends the number being read: `num = num * 10 + digit` turns 1 and then 4 into 14. The first half of the code below sets up the variables and handles these two cases.

The loop has no end test in its header because the terminating `'\0'` is handled inside the loop like an operator: it finishes the last term and then breaks out.

```c id="lc227-core"
/* s is a valid formula of at most MAXN characters: non-negative whole
   numbers, the operators + - * /, and spaces; no brackets. * and / are
   done before + and -, equal operators from left to right, and division
   cuts toward 0 as C does. Returns the value.
   The terms of the sum are collected on a stack: after + the number is
   pushed, after - its negative is pushed, and * or / change the term
   on top. The answer is the sum of the stack. */
int calc_four(const char *s)
{
    int st[MAXN];
    int top = 0, num = 0, sum = 0, i;
    char op = '+';
    for (i = 0; ; i++) {
        char c = s[i];
        if (c == ' ')
            continue;
        if (c >= '0' && c <= '9') {
            num = num * 10 + (c - '0');
            continue;
        }
```

The second half handles the moment a term ends: it looks at the operator that came before the number, changes the stack, remembers the new operator and finally adds up the stack.

```c id="lc227-core2"
        /* operator or the end: term ends */
        if (op == '+')
            st[top++] = num;
        else if (op == '-')
            st[top++] = -num;
        else if (op == '*')
            st[top - 1] = st[top - 1] * num;
        else
            st[top - 1] = st[top - 1] / num;
        if (c == '\0')
            break;
        op = c;
        num = 0;
    }
    for (i = 0; i < top; i++)
        sum += st[i];
    return sum;
}
```

<details><summary>Full program</summary>

```c title="calc_four.c"
#include <stdio.h>

#define MAXN 100

/* s is a valid formula of at most MAXN characters: non-negative whole
   numbers, the operators + - * /, and spaces; no brackets. * and / are
   done before + and -, equal operators from left to right, and division
   cuts toward 0 as C does. Returns the value.
   The terms of the sum are collected on a stack: after + the number is
   pushed, after - its negative is pushed, and * or / change the term
   on top. The answer is the sum of the stack. */
int calc_four(const char *s)
{
    int st[MAXN];
    int top = 0, num = 0, sum = 0, i;
    char op = '+';
    for (i = 0; ; i++) {
        char c = s[i];
        if (c == ' ')
            continue;
        if (c >= '0' && c <= '9') {
            num = num * 10 + (c - '0');
            continue;
        }
        /* operator or the end: term ends */
        if (op == '+')
            st[top++] = num;
        else if (op == '-')
            st[top++] = -num;
        else if (op == '*')
            st[top - 1] = st[top - 1] * num;
        else
            st[top - 1] = st[top - 1] / num;
        if (c == '\0')
            break;
        op = c;
        num = 0;
    }
    for (i = 0; i < top; i++)
        sum += st[i];
    return sum;
}

int main(void)
{
    const char *s = "14 - 3 * 4 + 20 / 6";
    printf("\"%s\" = %d\n", s, calc_four(s));
    return 0;
}
```

</details>

```text id="lc227-out" output-of="calc_four.c"
"14 - 3 * 4 + 20 / 6" = 5
```

<SeeLink src="verify/see/calc_four.c" output="lc227-out" label="Step through this in See" />

### Trace on our example {#lc227-trace}

The listing below shows the program on our example. It prints one line for every character that matters, with the operator that was waiting (`op`), the number `num` and the stack.

In the first two lines the digits 1 and 4 build `num` = 14, while `op` is still the starting `+`. At the `-` the waiting operator is `+`, so 14 is pushed, `op` becomes `-` and `num` restarts at 0. The digit 3 gives `num` = 3. At the `*` the waiting operator is `-`, so -3 is pushed and the stack is 14, -3. The digit 4 gives `num` = 4. At the `+` the waiting operator is `*`, so the top is changed to -3 * 4 = -12, and the stack is 14, -12.

The digits 2 and 0 build `num` = 20. At the `/` the waiting operator is `+`, so 20 is pushed and the stack is 14, -12, 20. The digit 6 gives `num` = 6. At the end of the text the waiting operator is `/`, so the top becomes 20 / 6 = 3 and the stack is 14, -12, 3. The final loop adds the entries one by one: the running sum is 14, then 2, then 5, and the function returns 5.

<details><summary>Trace of the run</summary>

```text id="lc227-trace" output-of="calc_four_trace.c"
s = "14 - 3 * 4 + 20 / 6"
i=0  c='1'  digit: num=1  op='+'  st=[] top=0
i=1  c='4'  digit: num=14  op='+'  st=[] top=0
i=3  c='-'  op '+': push 14  then op='-' num=0  st=[14] top=1
i=5  c='3'  digit: num=3  op='-'  st=[14] top=1
i=7  c='*'  op '-': push -3  then op='*' num=0  st=[14 -3] top=2
i=9  c='4'  digit: num=4  op='*'  st=[14 -3] top=2
i=11 c='+'  op '*': top -3 * 4 = -12  then op='+' num=0  st=[14 -12] top=2
i=13 c='2'  digit: num=2  op='+'  st=[14 -12] top=2
i=14 c='0'  digit: num=20  op='+'  st=[14 -12] top=2
i=16 c='/'  op '+': push 20  then op='/' num=0  st=[14 -12 20] top=3
i=18 c='6'  digit: num=6  op='/'  st=[14 -12 20] top=3
i=19 end      op '/': top 20 / 6 = 3  st=[14 -12 3] top=3
sum after st[0]: 14
sum after st[1]: 2
sum after st[2]: 5
answer 5
```

</details>

### Cost and edge cases {#lc227-cost}

Every character is read once. A digit does one multiplication and one addition, and an operator does one push or one change of the top. Each of these takes constant time, so the whole run takes $\Theta(n)$ time for $n$ characters, against $\Theta(n^2)$ for the brute force. For a text of 100000 characters that is about 100000 steps instead of about 2.5 billion. The stack holds one `int` for each term, and the number of terms is at most about half the number of characters, so the space is $\Theta(n)$.

Edge cases: a single number such as `7` is finished by the end of the text, which pushes it. In `3 / 2` the division cuts and the answer is 1. A chain of `*` and `/` stays inside one term and goes from left to right, so `2 * 3 * 4 / 5` is 24 / 5 = 4, and `100 / 10 / 5` is 10 / 5 = 2 and not 100 / 2. A negative term can be multiplied, so `1 - 2 * 3 - 4` is 1 - 6 - 4 = -9. Spaces may stand anywhere, including at the start and the end, so ` 42   -  0 ` is 42. If the statement did not promise that the value fits in an `int`, the products could overflow and a wider type would be needed.

> [!NOTE] Interview corner
> **What to say aloud.** Without brackets the formula is a sum of terms, and `*` and `/` only change the current term. I keep the terms on a stack and decide what to do with a number when the operator after it arrives: after `+` push the number, after `-` push its negative, after `*` or `/` change the top. The answer is the sum of the stack. One pass, $O(n)$ time. Division cuts toward zero, so the sign can travel with the term.
>
> **Follow-ups.** Constant extra space is possible with two variables: the sum of the finished terms and the term being built. On `+` or `-` add the term being built to the sum and start a new one, and on `*` or `/` change it. For negative numbers or a unary minus, treat a minus where a number is expected as a sign. Numbers that do not fit in an `int` need a wider type. Invalid input needs checks for two operators in a row, a trailing operator and division by zero.
>
> **Classic mistakes.** Applying every operator at once from left to right gives 44 for the start of the example. Acting on an operator when it is read, before the number after it is complete, is another. Forgetting the last term, which has no operator after it, loses part of the sum. Not resetting `num` to 0 after an operator, and dividing the whole sum instead of the top term, are the remaining usual slips.

<Quiz id="q1" />

## A calculator with brackets {#lc224}

Practise it on LeetCode: 224. Basic Calculator.

A text holds a formula made of whole numbers that are not negative, `+`, `-`, round brackets and spaces. A minus right at the start or right after an opening bracket is a sign, so `-(2 + 3)` and `(-3)` are allowed. The task is to return the value. The text has at most 100 characters and the value fits in an `int`.

Our example is `12 - (4 + (6 - 10) - 3)`. The inner bracket is 6 - 10 = -4. The middle bracket is 4 + (-4) - 3 = -3. The whole formula is 12 - (-3) = 15.

### Brute force {#lc224-brute}

The direct approach rewrites the text. It finds the first closing bracket, the opening bracket that belongs to it is the last opening bracket before it, and the flat formula between them (only numbers, `+` and `-`) is easy to evaluate. The value is written in place of the bracket, the rest of the text is shifted down, and the process repeats until no bracket is left. A written value may be negative, so the flat formula may contain `4+-4`, and a sign that comes where no number has started yet flips the sign of the next number. On our example the text goes through `12-(4+(6-10)-3)`, then `12-(4+-4-3)`, then `12--3`, and finally 15.

Every bracket costs a scan and a shift of up to $n$ characters, and a text can hold about half as many bracket pairs as characters, as `((((1))))` shows. The time is $\Theta(n^2)$.

<details><summary>Brute force program</summary>

```c title="calc_brackets_brute.c"
#include <stdio.h>
#include <string.h>

#define MAXN 100

/* Brute force: rewrite the text. Find the first ), the ( that belongs
   to it is the last ( before it. Work out the flat formula between them
   (only numbers, + and -), write that value in place of the bracket and
   shift the rest of the text down. Repeat until no bracket is left, then
   work out the flat formula that remains. A value written back may be
   negative, so the flat text may hold "+-4" or "--4": a sign that comes
   where no number has started yet flips the sign of the next number. */
static int b_flat(const char *t, int from, int to)
{
    int res = 0, sign = 1, num = 0, have = 0, i;
    for (i = from; i < to; i++) {
        if (t[i] >= '0' && t[i] <= '9') {
            num = num * 10 + (t[i] - '0');
            have = 1;
        } else {             /* + or - */
            if (have) {      /* a number ended */
                res += sign * num;
                num = 0;
                have = 0;
                sign = 1;
            }
            if (t[i] == '-')
                sign = -sign;
        }
    }
    return res + sign * num;
}

int calc_brackets_brute(const char *s)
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
        /* val replaces t[open..close] */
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
    const char *s = "12 - (4 + (6 - 10) - 3)";
    printf("\"%s\" = %d\n", s, calc_brackets_brute(s));
    return 0;
}
```

```text output-of="calc_brackets_brute.c"
"12 - (4 + (6 - 10) - 3)" = 15
```

</details>

### The key observation {#lc224-idea}

Inside a bracket the program needs only two things: the value so far (`res`) and the sign of the next number (`sign`). An opening bracket starts a new, separate formula, so the old `res` and `sign` are saved on a stack and both start fresh. A closing bracket finishes the inner formula. Its value is `res`, and it goes back into the outer formula as the saved sign times `res`, added to the saved value.

A stack fits because brackets nest: the bracket opened last is the first to close. The program makes two pushes for each opening bracket and two pops for each closing bracket, in the reverse order (the sign comes off first, then the value). A unary minus needs no extra code. At the start of the text or right after `(`, both `res` and `num` are 0, so a `-` just sets `sign` to -1 and the next number is added negatively.

### The solution in C {#lc224-code}

The function keeps three numbers: `res`, `sign` and `num`, the number being read. A number is added to `res` only when the next `+`, `-`, `)` or the end of the text arrives, and it is added with the sign that stood before it. The first half of the code reads digits and handles `+` and `-`; a space matches no branch and is skipped.

```c id="lc224-core"
/* s is a valid formula of at most MAXN characters: non-negative whole
   numbers, + and -, round brackets and spaces. A minus right at the
   start or right after ( is a sign. Returns the value.
   res is the value so far of the bracket we are inside, sign is the
   sign of the next number. At ( both are saved on a stack and start
   fresh; at ) the bracket's value is multiplied by the saved sign
   (osign, the sign outside the bracket) and added to the saved res. */
int calc_brackets(const char *s)
{
    int st[MAXN];
    int top = 0, i;
    int res = 0, sign = 1, num = 0;
    for (i = 0; s[i] != '\0'; i++) {
        char c = s[i];
        if (c >= '0' && c <= '9') {
            num = num * 10 + (c - '0');
        } else if (c == '+' || c == '-') {
            res += sign * num;
            num = 0;
            sign = (c == '+') ? 1 : -1;
```

The second half handles the three kinds of bracket events. An opening bracket saves the state and starts fresh, a closing bracket finishes the inner value and merges it back, and the final return adds the last pending number.

```c id="lc224-core2"
        } else if (c == '(') {
            st[top++] = res;
            st[top++] = sign;
            res = 0;
            sign = 1;
        } else if (c == ')') {
            int osign;   /* sign outside */
            res += sign * num;
            num = 0;
            osign = st[--top];
            res = st[--top] + osign * res;
            sign = 1;
        }
    }
    return res + sign * num;
}
```

<details><summary>Full program</summary>

```c title="calc_brackets.c"
#include <stdio.h>

#define MAXN 100

/* s is a valid formula of at most MAXN characters: non-negative whole
   numbers, + and -, round brackets and spaces. A minus right at the
   start or right after ( is a sign. Returns the value.
   res is the value so far of the bracket we are inside, sign is the
   sign of the next number. At ( both are saved on a stack and start
   fresh; at ) the bracket's value is multiplied by the saved sign
   (osign, the sign outside the bracket) and added to the saved res. */
int calc_brackets(const char *s)
{
    int st[MAXN];
    int top = 0, i;
    int res = 0, sign = 1, num = 0;
    for (i = 0; s[i] != '\0'; i++) {
        char c = s[i];
        if (c >= '0' && c <= '9') {
            num = num * 10 + (c - '0');
        } else if (c == '+' || c == '-') {
            res += sign * num;
            num = 0;
            sign = (c == '+') ? 1 : -1;
        } else if (c == '(') {
            st[top++] = res;
            st[top++] = sign;
            res = 0;
            sign = 1;
        } else if (c == ')') {
            int osign;   /* sign outside */
            res += sign * num;
            num = 0;
            osign = st[--top];
            res = st[--top] + osign * res;
            sign = 1;
        }
    }
    return res + sign * num;
}

int main(void)
{
    const char *s = "12 - (4 + (6 - 10) - 3)";
    printf("\"%s\" = %d\n", s, calc_brackets(s));
    return 0;
}
```

</details>

```text id="lc224-out" output-of="calc_brackets.c"
"12 - (4 + (6 - 10) - 3)" = 15
```

<SeeLink src="verify/see/calc_brackets.c" output="lc224-out" label="Step through this in See" />

### Trace on our example {#lc224-trace}

The listing below shows `res`, `sign`, `num` and the stack after each important character. The digits 1 and 2 build `num` = 12. At the `-`, the program adds 1 * 12 to `res`, so `res` = 12, and sets `sign` to -1. At the first `(` it pushes `res` = 12 and `sign` = -1, and starts fresh with `res` = 0 and `sign` = 1. The stack is 12, -1.

The digit 4 gives `num` = 4. At the `+` the program adds 4, so `res` = 4, and `sign` is 1. At the second `(` it pushes 4 and 1, starts fresh, and the stack is 12, -1, 4, 1. The digit 6 gives `num` = 6, the `-` adds it so `res` = 6 and sets `sign` to -1, and the digits 1 and 0 give `num` = 10.

At the first `)` the program adds -1 * 10, so the inner bracket is 6 - 10 = -4. It pops the sign 1 and the value 4 and computes 4 + 1 * (-4) = 0, so `res` = 0 and the stack is 12, -1 again. The `-` then sets `sign` to -1, and the digit 3 gives `num` = 3. At the last `)` the program adds -1 * 3, so this bracket is 0 - 3 = -3. It pops the sign -1 and the value 12 and computes 12 + (-1) * (-3) = 15. The stack is empty, `num` is 0, and the function returns 15.

<Quiz id="q3" />

<details><summary>Trace of the run</summary>

```text id="lc224-trace" output-of="calc_brackets_trace.c"
s = "12 - (4 + (6 - 10) - 3)"
i=0  c='1'  digit: num=1                res=0   sign=1  num=1  st=[] top=0
i=1  c='2'  digit: num=12                res=0   sign=1  num=12 st=[] top=0
i=3  c='-'  add 1*12: res=12, sign=-1   res=12  sign=-1 num=0  st=[] top=0
i=5  c='('  push res=12, sign=-1; fresh    res=0   sign=1  num=0  st=[12 -1] top=2
i=6  c='4'  digit: num=4                res=0   sign=1  num=4  st=[12 -1] top=2
i=8  c='+'  add 1*4: res=4, sign=1   res=4   sign=1  num=0  st=[12 -1] top=2
i=10 c='('  push res=4, sign=1; fresh    res=0   sign=1  num=0  st=[12 -1 4 1] top=4
i=11 c='6'  digit: num=6                res=0   sign=1  num=6  st=[12 -1 4 1] top=4
i=13 c='-'  add 1*6: res=6, sign=-1   res=6   sign=-1 num=0  st=[12 -1 4 1] top=4
i=15 c='1'  digit: num=1                res=6   sign=-1 num=1  st=[12 -1 4 1] top=4
i=16 c='0'  digit: num=10                res=6   sign=-1 num=10 st=[12 -1 4 1] top=4
i=17 c=')'  bracket=-4: 4 + 1*-4 = 0  res=0   sign=1  num=0  st=[12 -1] top=2
i=19 c='-'  add 1*0: res=0, sign=-1   res=0   sign=-1 num=0  st=[12 -1] top=2
i=21 c='3'  digit: num=3                res=0   sign=-1 num=3  st=[12 -1] top=2
i=22 c=')'  bracket=-3: 12 + -1*-3 = 15  res=15  sign=1  num=0  st=[] top=0
end: res + sign*num = 15 + 1*0 = 15
answer 15
```

</details>

### Cost and edge cases {#lc224-cost}

Every character is read once and does a constant amount of work: a digit is one multiplication and one addition, an operator is one addition, an opening bracket is two pushes and a closing bracket is two pops with one multiplication. The time is $\Theta(n)$ for $n$ characters, against $\Theta(n^2)$ for the brute force. The stack holds two `int` values for each bracket that is open. A valid text of 100 characters has at most 50 opening brackets, since each one needs a closing bracket, so the stack needs at most 100 cells and `st[MAXN]` is enough. In general the space is $\Theta(n)$ in the worst case and constant when the brackets do not nest.

Edge cases: a single number such as `7` is added by the final `return`. Brackets around a number change nothing, so `(7)` and `((7))` are 7. A minus does not swallow the rest, so `2 - 1 + 2` is 3. A sign at the start works because `res` is 0: `-(2 + 3)` gives the bracket value 5 the sign -1 and the answer is -5. A sign right after an opening bracket works the same way, so `1 - (-2)` is 3. Deep nesting such as `((((1))))` is 1, and when the digit 1 is read the stack holds 8 values. After a closing bracket `num` is 0, so the final `return` adds nothing for a text that ends with `)`.

> [!NOTE] Interview corner
> **What to say aloud.** Only plus and minus occur, so inside a bracket I need just the value so far and the sign of the next number. On `(` I save both on a stack and start fresh. On `)` the value of the bracket is multiplied by the saved sign and added to the saved value. Brackets nest, the one opened last closes first, so a stack is the right structure. One pass, $O(n)$ time and $O(d)$ space for nesting depth $d$.
>
> **Follow-ups.** With `*` and `/` as well, precedence has to be added on top of this idea, for example with the operator stack of the [infix chapter](/infix-prefix-postfix-expressions#infix-to-postfix). Without an explicit stack, a recursive function can evaluate from position `i` up to the matching `)` and return the value and the new position, so the call stack replaces `st`. A unary minus is already handled by the starting sign.
>
> **Classic mistakes.** Forgetting to multiply by the saved sign on `)` gives wrong answers whenever a bracket follows a minus. Popping the value before the sign swaps the two pops. Forgetting to reset `sign` to 1 after `(` or `)` carries a minus into the next number. Leaving out the final `return res + sign * num` drops the last number when the text does not end with `)`.

<Quiz id="q4" />

## What the two calculators share {#shared}

Both programs read the text once and delay each decision until the information is there. In the first problem a number is acted on when the next operator arrives, and the stack holds the terms that are still open to change. In the second problem a bracket is acted on when it closes, and the stack holds the outside value and sign that were waiting for it. In both cases the brute force rewrites the text again and again, which costs quadratic time, and the stack brings it down to one pass.

As practice, change each problem a little. Make the first calculator use two variables instead of a stack. Make the second one return an error for a text whose brackets do not match. Write a random tester that compares each solution with its brute force on a few thousand generated formulas.

<Quiz id="q5" />
