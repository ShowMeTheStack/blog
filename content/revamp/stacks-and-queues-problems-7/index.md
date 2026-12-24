---
title: "Stacks and Queues, Round 2, 7: Evaluating Postfix Expressions"
slug: "stacks-and-queues-problems-7"
date: "2026-12-24"
updated: "2026-12-24"
description: "A postfix formula can be evaluated in one left-to-right pass with a stack of values. This chapter builds the evaluator for formulas with negative numbers and integer division, compares it with a repeated-rewrite brute force, and traces it on a nine-token example."
tags: [data-structures, algorithms, interview-problems, stacks-and-queues, c]
series: "Data Structures and Algorithms"
series_order: 229
teaches: [lc150-evaluate-reverse-polish-notation]
mentions: [reverse-first-k]
prerequisites: [dsa-queues, stacks-and-queues-problems-6]
merged_from: []
---

A [stack](/introduction-to-stacks) holds the values that have been seen and not yet used, and the one that arrived last is the first to leave. The chapter on [postfix evaluation](/infix-prefix-postfix-expressions#postfix-evaluation) used that to evaluate formulas written with the operator after its operands. The earlier problems of this round used the same stack on logs and on nested repeats, where the thing waiting on the stack was an unfinished function or an unfinished repeat. Here the waiting items are plain numbers, and the problem is the interview form of the idea: tokens may have several digits, numbers may be negative, and division has to behave the way C does.

There is one problem in this chapter, the value of a postfix formula. It is short, but the details of the operand order and of the token `-4` are where candidates lose marks.

## Value of a postfix formula {#lc150}

Practise it on LeetCode: 150. Evaluate Reverse Polish Notation.

A formula in postfix form is given as an array of $n$ text tokens. Each token is either a whole number, possibly negative like `-4`, or one of the four operators `+`, `-`, `*` and `/`. In postfix form an operator comes after the two values it works on, so no brackets are needed. The formula is valid, no division by zero occurs, and division cuts toward zero as it does in C, so $-7 / 2$ is $-3$. The task is to return the value of the formula.

Our example has $n = 9$ tokens:

9 3 - -4 * 8 3 / +

Read it from the left. The first operator, `-`, works on the 9 and the 3 before it and gives $9 - 3 = 6$. The `*` works on that 6 and on `-4`, giving $6 \times (-4) = -24$. The `/` works on 8 and 3 and gives 2, because 8 divided by 3 is 2 with the remainder cut off. The last `+` adds $-24$ and 2, so the value is $-22$. In ordinary notation this is $(9 - 3) \times (-4) + 8 / 3$.

The token list contains both a `-` and a `-4`. The first is an operator because it is a single character. The second is a number that happens to start with a minus sign. Any solution has to tell them apart.

### Brute force {#lc150-brute}

The direct way to follow the reading above is to rewrite the formula again and again. Scan from the left for the first operator token. The two tokens before it are its operands, because every earlier token is a number. Replace those three tokens by the single value they produce, shift the rest of the array two places down, and repeat until one value is left.

On the example the formula shrinks as `9 3 - -4 * 8 3 / +`, then `6 -4 * 8 3 / +`, then `-24 8 3 / +`, then `-24 2 +`, and finally `-22`. It takes four rounds, one for each operator, and each round removes two tokens, so the length goes 9, 7, 5, 3, 1.

The cost comes from the repeated scan and the shift. In a formula with $n$ tokens there are about $n/2$ operators, and each round may walk over and move up to $n$ tokens. That is $\Theta(n^2)$ work: for $n = 1000$ it is already around a quarter of a million token moves, and for $n = 10\,000$ it is about 25 million. The program below does exactly this and prints the same value.

<details><summary>Brute force program</summary>

```c title="rpn_brute.c"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAXN 100

/* Brute force: rescan from the left for the first operator, replace "a b op"
   by its value, shift the rest down, and repeat until one number is left. */
static int b_is_op(const char *t)
{
    return t[1] == '\0' &&
           strchr("+-*/", t[0]) != NULL;
}

static int b_apply(int a, int c, int b)
{
    if (c == '+')
        return a + b;
    if (c == '-')
        return a - b;
    if (c == '*')
        return a * b;
    return a / b;
}

int eval_rpn_brute(const char *tok[], int n)
{
    int v[MAXN];    /* the values */
    int op[MAXN];   /* 0 for a number, else the operator */
    int i, k;
    for (i = 0; i < n; i++) {
        op[i] = b_is_op(tok[i]) ? tok[i][0] : 0;
        v[i] = op[i] ? 0 : atoi(tok[i]);
    }
    while (n > 1) {
        for (k = 0; op[k] == 0; k++)
            ;
        v[k - 2] = b_apply(v[k - 2], op[k],
                           v[k - 1]);
        op[k - 2] = 0;
        for (i = k - 1; i + 2 < n; i++) {
            v[i] = v[i + 2];
            op[i] = op[i + 2];
        }
        n -= 2;
    }
    return v[0];
}

int main(void)
{
    const char *e[] = {"9", "3", "-", "-4", "*", "8", "3", "/", "+"};
    printf("value %d\n", eval_rpn_brute(e, 9));
    return 0;
}
```

```text output-of="rpn_brute.c"
value -22
```

</details>

### The key observation {#lc150-idea}

Look at which tokens the brute force picks. At every round the first operator has two operands just before it, and those are the two most recent values that no operator has used yet. The scan from the left therefore never has to go back and look at old material: what it needs is always the newest unused values.

The newest unused values are what a stack keeps at its top. This gives the whole algorithm, and it is also the sentence to say to an interviewer:

1. When a token is a number, push it.
2. When a token is an operator, pop two values, apply the operator and push the result back.
3. When the tokens run out, the one value left on the stack is the answer.

The order of the two pops matters. The value pushed last is the right operand of the operator, so the first pop gives $b$, the right operand, and the second pop gives $a$, the left one. The result is $a - b$ or $a / b$, with $a$ on the left. With the tokens `9 3 -` the first pop gives 3 and the second gives 9, so the result is $9 - 3 = 6$. Swapping the pops would give $-6$.

<Quiz id="q1" />

### The solution in C {#lc150-code}

The function receives the token array and its length. It keeps an array `st` as the stack and an index `top` that is the number of values on the stack, so the next free cell is `st[top]`. The program uses a helper `is_op` that decides whether a token is an operator, and a constant `MAXN` for the size of the array; both are in the full program below.

```c id="lc150-core"
int eval_rpn(const char *tok[], int n)
{
    int st[MAXN];
    int top = 0, i;
    for (i = 0; i < n; i++) {
        if (is_op(tok[i])) {
            int b = st[--top];
            int a = st[--top];
            switch (tok[i][0]) {
            case '+': st[top++] = a + b; break;
            case '-': st[top++] = a - b; break;
            case '*': st[top++] = a * b; break;
            default:  st[top++] = a / b; break;
            }
        } else {
            st[top++] = atoi(tok[i]);
        }
    }
    return st[0];
}
```

The helper `is_op` says that a token is an operator when it has length 1 and its only character is one of `+-*/`. The length test is what separates `-` from `-4`: the token `-4` has a second character, so it is a number. Because only number tokens reach `atoi`, the call always receives a valid number text, with its minus sign if it has one. Calling `atoi` on the token `-` would return 0 and hide the mistake.

In the operator branch, `int b = st[--top];` first decreases `top` and then reads the cell, which is a pop. It runs before `int a = st[--top];`, so `b` is the value pushed last, the right operand. The `switch` picks the operation on the first character of the token and pushes `a op b` with `st[top++]`. The `default` case is the division, and the `/` operator of C cuts toward zero on every compiler that follows the C99 and later standards, which matches the rule in the problem. After the loop `top` is 1, so `st[0]` is the answer.

<details><summary>Full program</summary>

```c title="rpn.c"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAXN 100

/* tok[0..n-1] is a valid postfix expression: numbers, possibly negative like
   "-4", and the operators + - * /. Division cuts toward zero, as C does.
   Returns the value. */
static int is_op(const char *t)
{
    return t[1] == '\0' &&
           strchr("+-*/", t[0]) != NULL;
}

int eval_rpn(const char *tok[], int n)
{
    int st[MAXN];
    int top = 0, i;
    for (i = 0; i < n; i++) {
        if (is_op(tok[i])) {
            int b = st[--top];
            int a = st[--top];
            switch (tok[i][0]) {
            case '+': st[top++] = a + b; break;
            case '-': st[top++] = a - b; break;
            case '*': st[top++] = a * b; break;
            default:  st[top++] = a / b; break;
            }
        } else {
            st[top++] = atoi(tok[i]);
        }
    }
    return st[0];
}

int main(void)
{
    const char *e[] = {"9", "3", "-", "-4", "*", "8", "3", "/", "+"};
    printf("value %d\n", eval_rpn(e, 9));
    return 0;
}
```

</details>

```text id="lc150-out" output-of="rpn.c"
value -22
```

<SeeLink src="verify/see/rpn.c" output="lc150-out" label="Step through this in See" />

### Trace on our example {#lc150-trace}

The trace prints the stack after each token, with the bottom on the left and the top on the right.

1. Tokens `9` and `3` are numbers, so they are pushed and the stack is `[9 3]`.
2. Token `-` is an operator. The first pop gives $b = 3$, the second gives $a = 9$, and $9 - 3 = 6$ is pushed. The stack is `[6]`.
3. Token `-4` is a number. It has length 2, so it is pushed as the value $-4$. The stack is `[6 -4]`.
4. Token `*` pops $b = -4$ and $a = 6$ and pushes $6 \times (-4) = -24$. The stack is `[-24]`.
5. Tokens `8` and `3` are pushed. The stack is `[-24 8 3]`, the deepest it gets in this run, with 3 values.
6. Token `/` pops $b = 3$ and $a = 8$ and pushes $8 / 3 = 2$. The stack is `[-24 2]`.
7. Token `+` pops $b = 2$ and $a = -24$ and pushes $-24 + 2 = -22$. The stack is `[-22]`.

All 9 tokens have been read, one value is left, and the program prints `value -22`, the same as the brute force. Every operator found its two operands waiting at the top of the stack, which is the property the key observation relied on.

<Quiz id="q2" />

<details><summary>Trace of the run</summary>

```text id="lc150-trace" output-of="rpn_trace.c"
i=0 tok=9   number: push 9  stack=[9] top=1
i=1 tok=3   number: push 3  stack=[9 3] top=2
i=2 tok=-   operator: b=3 a=9  a - b = 6  stack=[6] top=1
i=3 tok=-4  number: push -4  stack=[6 -4] top=2
i=4 tok=*   operator: b=-4 a=6  a * b = -24  stack=[-24] top=1
i=5 tok=8   number: push 8  stack=[-24 8] top=2
i=6 tok=3   number: push 3  stack=[-24 8 3] top=3
i=7 tok=/   operator: b=3 a=8  a / b = 2  stack=[-24 2] top=2
i=8 tok=+   operator: b=2 a=-24  a + b = -22  stack=[-22] top=1
answer st[0] = -22
```

</details>

### Cost and edge cases {#lc150-cost}

**Time.** Every token is looked at once. A number costs one push. An operator costs two pops and one push, so three stack operations. Each stack operation is a single array access, so a token costs a constant amount of work, and a formula with $n$ tokens takes $\Theta(n)$ time. On the example, 5 of the 9 tokens are numbers and 4 are operators, which gives $5 + 4 \times 3 = 17$ stack operations in total. The brute force needed $\Theta(n^2)$ for the same input.

**Space.** The stack holds numbers that are waiting for an operator. Each operator removes two values and adds one, so it lowers the count by one, and every operator needs two operands. A formula with $n$ tokens has one more number than it has operators, which means $(n + 1)/2$ numbers. The stack is deepest when all the numbers come first, as in `1 2 3 4 5 + + + +`, where it reaches 5 values for $n = 9$. The space is therefore $\Theta(n)$ in the worst case, and the array size `MAXN` of 100 limits this program to formulas with at most 100 tokens.

**Edge cases.**

- A formula with a single token, such as `42`, has no operator. The loop pushes it and `st[0]` is the answer.
- Negative numbers appear as tokens like `-7`. They are numbers because of their length, and `-7 2 /` gives $-3$.
- Division cuts toward zero, so `7 -2 /` is also $-3$. A language whose integer division rounds down, such as Python with `//`, would give $-4$ for both, so the rule has to be stated when the problem is moved to another language.
- The operand order shows up with `0 5 -`, which is $0 - 5 = -5$. A swapped pop gives 5.
- A longer mixed formula, `3 -4 - 1 -1 * -`, gives $3 - (-4) - (1 \times (-1)) = 8$. It tests a negative operand of `-` and a negative result of `*` together.
- Large products can overflow an `int`. The program keeps `int` values because the problem promises small results; a production version would use a wider type or check before each operation.

> [!NOTE] Interview corner
> **What to say aloud.** "A brute force repeatedly finds the first operator, replaces three tokens by their value and shifts the rest, which is $O(n^2)$. An operator always works on the two newest values that are still unused, and those are the top of a stack. So I push numbers, and on an operator I pop $b$ and then $a$, and push $a$ op $b$. Each token costs a constant number of operations, so it is $O(n)$ time and $O(n)$ space."
>
> **Usual follow-ups.** What if the input is invalid? Before each operator check that the stack holds at least two values, and at the end check that exactly one is left; a divisor of 0 also has to be rejected. What about decimal numbers? Keep a stack of `double` and read tokens with `strtod`. What if the formula is infix? Convert it to postfix first with an operator stack, as in the chapter on [infix, prefix and postfix](/infix-prefix-postfix-expressions#infix-to-postfix), and then run this function. How would prefix be evaluated? Scan from the right, and the first pop becomes the left operand.
>
> **Classic mistakes.** Swapping the operands, so that minus computes $b - a$. Calling `atoi` on every token, which turns `-` into 0. Treating `-4` as an operator because it starts with a minus sign. Expecting division that rounds down for negative numbers. Returning `st[top]`, which is one cell above the answer, in place of `st[0]`.

<Quiz id="q3" />


## Where this stack leads {#next-steps}

The evaluator relies on one fact about postfix: an operator is always preceded by both of its operands, already computed, so a single left-to-right pass with a stack of values is enough. The brute force shows the same computation done by repeated rewriting, and the stack removes the repeated scans by keeping only the newest unused values within reach.

Three things from the problem carry over to other stack problems. The pop order decides the meaning of a non-commutative operator, so the first value out is the right operand. A token has to be classified by its whole text and not by its first character, since `-` and `-4` begin alike. And the cost is counted per token, with a constant number of stack operations each, which gives a linear total.

The formula here was already in postfix form. A formula in ordinary notation, with brackets and precedence, has to be converted to postfix first, using the operator stack from the chapter on [infix, prefix and postfix](/infix-prefix-postfix-expressions#infix-to-postfix).

<Quiz id="q4" />
