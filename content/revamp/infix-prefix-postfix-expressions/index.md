---
title: "Infix, Prefix and Postfix: Converting and Evaluating Expressions with Stacks"
slug: "infix-prefix-postfix-expressions"
date: "2026-12-14"
updated: "2026-12-14"
description: "Prefix and postfix notation write an expression so that the order of the symbols alone fixes what is computed. This chapter converts ordinary infix to both with an operator stack, handles right-associative powers, evaluates the result with a value stack, and rejects malformed input."
tags: [data-structures, algorithms, stack, expressions, postfix, prefix, shunting-yard, c]
series: "Data Structures and Algorithms"
series_order: 20
teaches: [infix-prefix-postfix-notation, right-associative-exponent, shunting-yard-infix-to-postfix, infix-to-prefix-by-reversal, postfix-evaluation, prefix-evaluation, multi-digit-tokenising, error-detection-in-expressions]
mentions: [stack-adt, array-stack, overflow-underflow, error-signalling-vs-sentinel-values, balanced-brackets, operator-precedence, associativity, expression-tree, build-expression-tree-from-postfix, recursive-descent, signed-overflow-ub, strux-workbench]
prerequisites: [introduction-to-stacks, who-wins]
merged_from: []
---

A calculator that reads `3 + 4 * 2` has to know that the multiplication comes first, and one that reads `(3 + 4) * 2` has to know that the brackets change that. Such rules make ordinary notation comfortable for people and awkward for programs. This chapter introduces two other ways of writing the same expressions, prefix and postfix, in which the order of the symbols alone decides what is computed. It then puts the stack from the [previous chapter](/introduction-to-stacks) to work twice: an operator stack converts ordinary notation to postfix, and a value stack evaluates postfix in one left-to-right scan. Calculators and interpreters use these two steps directly, and compilers use close relatives of them.

**Prerequisites:** [Stacks](/introduction-to-stacks) for push, pop, underflow and the habit of returning a status; [precedence and associativity](/who-wins#precedence) for the vocabulary of operators.

## Three ways to write an expression {#notations}

In **infix** notation, the one taught in school, a binary operator stands between its two operands: `A + B`. In **prefix** notation the operator comes first, `+ A B`, and in **postfix** notation it comes last, `A B +`. Prefix is also called Polish notation, after the logician Jan Łukasiewicz, who introduced it; postfix is called reverse Polish notation, or RPN.

With one operator the three forms differ only in where the operator stands. With several operators they differ in a more useful way. Take `(A + B) * (C - D)`. The multiplication is applied last, to the sum and to the difference, so it is the outermost operator: it comes first in prefix and last in postfix.

![A tree for (A+B) times (C-D): the root is the multiplication, its left child is the addition of A and B, and its right child is the subtraction of D from C. Below it the same expression is written three ways, as infix, prefix and postfix, and the operands appear in the order A, B, C, D in all three.](figures/notations.svg)

*Figure 1. One expression, three notations. Each operator node joins the two subexpressions below it.*

The programs in this chapter write single-letter operands without spaces, so `A B + C D - *` appears as `AB+CD-*`. Three facts hold for every expression built from binary operators.

- **The operands keep their order.** A, B, C and D appear in the same order in all three forms. Only the operators move.
- **Prefix and postfix need no brackets and no precedence rules.** In postfix each operator applies to the two values just before it, where a value may be the result of an earlier operator. Reading `AB+CD-*` from the left, the `+` combines A and B, the `-` combines C and D, and the `*` combines the two results. There is only one way to read it.
- **There is one more operand than operators.** Each operator joins two values into one, so $n$ operators need $n + 1$ operands. This gives a quick check on any converted string.

Infix needs brackets because the same sequence of symbols can be grouped in more than one way. `A + B * C` could mean $A + (B \times C)$ or $(A + B) \times C$; the precedence rules pick the first, and brackets ask for the second. In postfix the two meanings are different strings, `ABC*+` and `AB+C*`, so nothing has to be decided while reading.

<Quiz id="q1" />

## Precedence and associativity {#precedence}

Every conversion in this chapter follows two rules from [the precedence chapter](/who-wins#precedence), applied to five operators.

- **Precedence** ranks the operators. Here `^` (power) ranks highest, then `*` and `/`, then `+` and `-`. A higher operator binds more tightly, so in `A + B * C` the `*` takes B and C.
- **Associativity** settles a tie between operators of the same rank. `+`, `-`, `*` and `/` group from left to right, so `A - B - C` means $(A - B) - C$. Power groups from right to left, so `A ^ B ^ C` means $A^{(B^C)}$, as in mathematics: $2^{3^2} = 2^9 = 512$, whereas $(2^3)^2 = 64$. The rule is explained in [associativity](/who-wins#associativity).

![Two trees side by side. On the left, A-B-C groups left to right: the root subtraction has the subtraction of A and B as its left child and C as its right child, so it means (A-B)-C, postfix AB-C-. On the right, A^B^C groups right to left: the root has A as its left child and the power of B and C as its right child, so it means A^(B^C), postfix ABC^^.](figures/associativity.svg)

*Figure 2. A left-associative chain leans left and a right-associative chain leans right. The postfix strings differ in where the second operator stands.*

C itself has no power operator: in C, `^` is the bitwise exclusive or, and powers come from `pow` in `<math.h>`. This chapter uses `^` for powers, as textbooks and calculators do, and only inside the expressions that the programs read.

**Converting by hand.** Put in every bracket that the two rules imply, one pair per operator. Then, for postfix, move each operator to just after its closing bracket, or for prefix, to just before its opening bracket, and erase the brackets. Take `A * (B + C) / D - E`. The `*` and `/` have equal precedence and group from left to right, so the `*` applies first:

$$
((A \times (B + C)) / D) - E.
$$

The postfix form is `ABC+*D/E-` and the prefix form is `-/*A+BCDE`. In prefix the `/` comes before the `*` because it applies later and so is the outer of the two. A common slip is to treat `*` as ranking above `/`; they rank the same, and only their left-to-right order puts the `*` inside.

<Quiz id="q2" />

## Infix to postfix with an operator stack {#infix-to-postfix}

Bracketing by hand works for one expression on paper. A program needs a single left-to-right scan, and E. W. Dijkstra gave one, called the **shunting-yard algorithm** after the railway yard where wagons wait on a side track before joining a train.

The idea comes from the first fact above. Operands keep their order, so each one can go to the output the moment it is read. An operator cannot: its right operand has not been read yet. So operators wait on a stack, and one leaves when it is certain that its right operand is complete. That happens when an operator arrives that binds no more tightly, when a closing bracket ends its group, or when the input ends.

> [!DEFINITION] The operator-stack conversion
>
> Scan the infix expression from left to right.
>
> 1. An operand goes straight to the output.
> 2. A `(` is pushed. It acts as a fence: it has the lowest precedence, so no operator pops it.
> 3. A `)` pops operators to the output until the `(` is on top, then pops the `(` and discards it.
> 4. An operator `c` first pops to the output every operator on top of the stack that binds at least as tightly as `c`, then is pushed.
> 5. At the end of the input, the operators still on the stack are popped to the output.

Rule 4 pops on **equal** precedence too, and that is what makes `+ - * /` left associative. In `a-b+c` the `-` is waiting when the `+` arrives. They rank the same, and the `-` must be applied first, so it leaves before the `c` is read, and the output is `ab-c+`, which means $(a - b) + c$.

<StruxReplay input="verify/strux/infix-left-to-right.json" label="Watch a-b+c in Strux" />

The trace below converts `a+b*(c-d)/e`. The stack is written bottom to top.

| Read | Action | Output | Stack |
|:--|:--|:--|:--|
| `a` | output | `a` | |
| `+` | push | `a` | `+` |
| `b` | output | `ab` | `+` |
| `*` | push, it binds more tightly than `+` | `ab` | `+*` |
| `(` | push the fence | `ab` | `+*(` |
| `c` | output | `abc` | `+*(` |
| `-` | push, `(` stops the popping | `abc` | `+*(-` |
| `d` | output | `abcd` | `+*(-` |
| `)` | pop `-`, drop `(` | `abcd-` | `+*` |
| `/` | pop `*` (equal), push | `abcd-*` | `+/` |
| `e` | output | `abcd-*e` | `+/` |
| end | pop `/`, then `+` | `abcd-*e/+` | |

The `-` inside the brackets is pushed on top of the `*` although it binds less tightly, because the `(` fences off everything below it. When the `/` arrives, the `*` leaves because the two rank the same, while the `+` stays because it ranks lower. The result `abcd-*e/+` reads as $a + ((b \times (c - d)) / e)$.

<StruxReplay input="verify/strux/infix-default.json" label="Watch this conversion in Strux" />

Strux runs the same C function as the program below. Here it is, with `prec` returning 2 for `*` and `/`, 1 for `+` and `-`, and 0 for `(`.

```c id="topostfix-core"
// write the postfix form of the infix expression in into out
void to_postfix(const char *in, char *out) {
    int k = 0;
    for (int i = 0; in[i] != '\0'; i++) {
        char c = in[i];
        if (isalnum((unsigned char)c))
            out[k++] = c;                  // operands go straight out
        else if (c == '(')
            ops[++top] = c;                // a fence on the stack
        else if (c == ')') {
            while (ops[top] != '(')        // empty the brackets
                out[k++] = ops[top--];
            top--;                         // drop the '('
        } else {
            while (top >= 0 && prec(ops[top]) >= prec(c))
                out[k++] = ops[top--];     // binds at least as tightly
            ops[++top] = c;
        }
    }
    while (top >= 0)                       // the input is finished
        out[k++] = ops[top--];
    out[k] = '\0';
}
```

<details><summary>Full program</summary>

```c title="topostfix.c"
#include <ctype.h>
#include <stdio.h>

#define MAX 64

char ops[MAX];      // operators waiting to be written
int top = -1;

// how tightly an operator binds; '(' is lowest, so nothing pops it
int prec(char op) {
    if (op == '*' || op == '/')
        return 2;
    if (op == '+' || op == '-')
        return 1;
    return 0;
}

// write the postfix form of the infix expression in into out
void to_postfix(const char *in, char *out) {
    int k = 0;
    for (int i = 0; in[i] != '\0'; i++) {
        char c = in[i];
        if (isalnum((unsigned char)c))
            out[k++] = c;                  // operands go straight out
        else if (c == '(')
            ops[++top] = c;                // a fence on the stack
        else if (c == ')') {
            while (ops[top] != '(')        // empty the brackets
                out[k++] = ops[top--];
            top--;                         // drop the '('
        } else {
            while (top >= 0 && prec(ops[top]) >= prec(c))
                out[k++] = ops[top--];     // binds at least as tightly
            ops[++top] = c;
        }
    }
    while (top >= 0)                       // the input is finished
        out[k++] = ops[top--];
    out[k] = '\0';
}

int main(void) {
    const char *tests[] = {"a+b*(c-d)/e", "a-b+c", "(A+B)*(C-D)", "A*(B+C)/D-E"};
    char out[MAX];
    for (int i = 0; i < 4; i++) {
        to_postfix(tests[i], out);
        printf("%-12s -> %s\n", tests[i], out);
    }
    return 0;
}
```

```text output-of="topostfix.c"
a+b*(c-d)/e  -> abcd-*e/+
a-b+c        -> ab-c+
(A+B)*(C-D)  -> AB+CD-*
A*(B+C)/D-E  -> ABC+*D/E-
```

</details>

The last two lines of its output are the strings derived by hand in the previous sections. This version trusts its input: a `)` without a matching `(` makes it read below the bottom of the stack. The section on [malformed expressions](#errors) adds the checks.

**Cost.** Each symbol is read once, and each operator is pushed once and popped once; in the trace, the four operators of `a+b*(c-d)/e` are each pushed and popped exactly once. The conversion therefore takes $\Theta(n)$ time for an expression of $n$ symbols. The stack can hold every operator and bracket at once, as in `a^(b^(c^d))`, so it needs $\Theta(n)$ space in the worst case.

<Quiz id="q3" />

### Right associativity: the power operator {#right-assoc}

Rule 4 pops on equal precedence, which is right for the four left-associative operators and wrong for `^`. With the rule as it stands, `A^B^C` would become `AB^C^`, which means $(A^B)^C$. A right-associative operator must wait behind an equal one, so an incoming `^` pops only operators that rank **strictly higher**. Only the comparison changes.

```c id="shunt-core"
int prec(char op) {
    switch (op) {
    case '^': return 3;
    case '*': case '/': return 2;
    case '+': case '-': return 1;
    default:  return 0;            // '(' is a fence: nothing pops it
    }
}

// does the operator on top leave before c is pushed?
bool pops(char top_op, char c) {
    if (c == '^')                  // right associative: only higher leaves
        return prec(top_op) > prec(c);
    return prec(top_op) >= prec(c);    // left associative: equal leaves too
}
```

The loop of rule 4 becomes `while (top >= 0 && pops(ops[top], c))`. Now in `A^B^C` the second `^` finds an equal `^` on top and does not pop it. Both wait until the end, and the output is `ABC^^`: the second power is applied first, to B and C. The same rule turns `2^3^2` into `232^^`, whose value is 512.

<details><summary>Full program</summary>

```c title="shunt.c"
#include <ctype.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#define MAX 64

int prec(char op) {
    switch (op) {
    case '^': return 3;
    case '*': case '/': return 2;
    case '+': case '-': return 1;
    default:  return 0;            // '(' is a fence: nothing pops it
    }
}

// does the operator on top leave before c is pushed?
bool pops(char top_op, char c) {
    if (c == '^')                  // right associative: only higher leaves
        return prec(top_op) > prec(c);
    return prec(top_op) >= prec(c);    // left associative: equal leaves too
}

// postfix of in into out; false if in is not a well-formed expression
bool to_postfix(const char *in, char *out) {
    char ops[MAX];
    int top = -1, k = 0;
    bool want_operand = true;      // an operand or '(' must come next
    if (strlen(in) >= MAX)
        return false;
    for (int i = 0; in[i] != '\0'; i++) {
        char c = in[i];
        if (isalnum((unsigned char)c)) {
            if (!want_operand)
                return false;      // two operands in a row
            out[k++] = c;
            want_operand = false;
        } else if (c == '(') {
            if (!want_operand)
                return false;      // an operand right before '('
            ops[++top] = c;
        } else if (c == ')') {
            if (want_operand)
                return false;      // "()" or an operator before ')'
            while (top >= 0 && ops[top] != '(')
                out[k++] = ops[top--];
            if (top < 0)
                return false;      // no '(' to match
            top--;
        } else if (strchr("+-*/^", c)) {
            if (want_operand)
                return false;      // no left operand
            while (top >= 0 && pops(ops[top], c))
                out[k++] = ops[top--];
            ops[++top] = c;
            want_operand = true;
        } else
            return false;          // a character we do not know
    }
    if (want_operand)
        return false;              // empty, or ends with an operator
    while (top >= 0) {
        if (ops[top] == '(')
            return false;          // a bracket never closed
        out[k++] = ops[top--];
    }
    out[k] = '\0';
    return true;
}

int main(void) {
    const char *tests[] = {"A^B^C", "2^3^2", "A+B*(C^D-E)", "(A+B)+C-(D-E)^F",
                           "a+b*c-d/e", "a+*b", "(a+b", "a+b)", "ab+"};
    char out[MAX];
    for (int i = 0; i < 9; i++) {
        if (to_postfix(tests[i], out))
            printf("%-16s -> %s\n", tests[i], out);
        else
            printf("%-16s -> error\n", tests[i]);
    }
    return 0;
}
```

```text output-of="shunt.c"
A^B^C            -> ABC^^
2^3^2            -> 232^^
A+B*(C^D-E)      -> ABCD^E-*+
(A+B)+C-(D-E)^F  -> AB+C+DE-F^-
a+b*c-d/e        -> abc*+de/-
a+*b             -> error
(a+b             -> error
a+b)             -> error
ab+              -> error
```

</details>

<SeeLink src="verify/see/shunt.c" label="Step through the power rule in See" />

In `A+B*(C^D-E)` the `^` is pushed above the `(` and then popped by the `-`, which ranks lower, so the output is `ABCD^E-*+`. The last four inputs are malformed, and the program rejects them; [the section on errors](#errors) explains how.

> [!DEEPER] Going deeper: why the stack is enough
>
> Between two fences, the operators on the stack rank strictly upward from bottom to top, except that a run of `^` may repeat. Rule 4 keeps this true: before `c` is pushed, everything that ranks at least as high (for `^`, higher) has been popped. Each waiting operator still needs its right operand, and the operator just above it is part of that right operand, because it binds more tightly. When an operator that binds no more tightly arrives, the top operator's right operand is complete, so it can be written, and the same then holds for the next one down. The output is the postfix form of the tree that a [recursive-descent parser](/having-fun-with-parsers) would build with the same precedence table.
>
> Two changes turn the converter into other tools. If the output step builds a tree node from the two most recent subtrees, the result is an [expression tree](/binary-tree-traversals#expression-trees). If it applies the operator to the two most recent values on a second stack, the converter evaluates infix directly with two stacks, which is one general way to solve the calculator questions at the end; their solutions below use shorter special-purpose methods.
>
> A unary minus, as in `-a*b`, needs one more rule: a `-` read where an operand is expected (at the start, after `(`, or after another operator) is a different operator, often written `~` internally, with its own precedence and right associativity. Most languages rank it above `*`; mathematics usually reads $-2^2$ as $-(2^2) = -4$, so a calculator ranks it below `^`.

<Quiz id="q4" />

## Infix to prefix by reversal {#infix-to-prefix}

Prefix can be produced with the same operator stack by running it on the expression backwards.

1. Reverse the infix string and swap every `(` with `)`.
2. Convert the result with the operator stack, with the tie rule **turned around**: a left-associative operator pops only operators that rank strictly higher, and `^` also pops an equal `^`.
3. Reverse the output.

Reversal works because a prefix string read backwards is a postfix string of the mirrored expression. The prefix form of $L \mathbin{op} R$ is $op$, then the prefix of $L$, then the prefix of $R$. Read backwards, it is the prefix of $R$ backwards, then the prefix of $L$ backwards, then $op$. By the same argument applied to $R$ and $L$, that is the postfix form of the mirror image, with $R$ on the left and $L$ on the right, each mirrored in turn: the expression with its two operands exchanged at every level. For example, `-AB` read backwards is `BA-`, the postfix form of `B-A`. Mirroring an expression also mirrors its grouping. $(A - B) - C$ leans left, and its mirror $C - (B - A)$ leans right. So in the reversed pass a left-associative chain has to be grouped from the right, which is exactly the strict rule that `^` used before, and `^` gets the equal-pops rule.

Here is the conversion of `(A+B)+C-(D-E)^F`. Reversing and swapping the brackets gives `F^(E-D)-C+(B+A)`.

| Read | Action | Output | Stack |
|:--|:--|:--|:--|
| `F` `^` `(` `E` | output, push, push, output | `FE` | `^(` |
| `-` `D` | push, output | `FED` | `^(-` |
| `)` | pop `-`, drop `(` | `FED-` | `^` |
| `-` | pop `^` (higher), push | `FED-^` | `-` |
| `C` | output | `FED-^C` | `-` |
| `+` | push: equal, so `-` stays | `FED-^C` | `-+` |
| `(` `B` `+` `A` | push, output, push, output | `FED-^CBA` | `-+(+` |
| `)` | pop `+`, drop `(` | `FED-^CBA+` | `-+` |
| end | pop `+`, then `-` | `FED-^CBA++-` | |

Reversing the output gives the prefix form `-++ABC^-DEF`. It has five operators and six operands, one more operand as it must. Reading it back, the first `-` applies to `++ABC`, which is $(A + B) + C$, and to `^-DEF`, which is $(D - E)^F$.

![Four boxes from top to bottom joined by arrows. The infix (A+B)+C-(D-E)^F is reversed with its brackets swapped, giving F^(E-D)-C+(B+A). The operator-stack conversion with the tie rule turned around gives FED-^CBA++-. Reversing that gives the prefix -++ABC^-DEF.](figures/prefix-reversal.svg)

*Figure 3. Prefix by reversal. Only the middle step uses a stack, and it is the postfix conversion with its tie rule swapped.*

### The associativity trap {#reversal-trap}

The most common mistake is to keep the ordinary tie rule in step 2. In `A-B+C` the reversed string is `C+B-A`. With the ordinary rule the `-` pops the `+`, the reversed pass gives `CB+A-`, and the prefix is `-A+BC`, which means $A - (B + C)$. With $A = 5$, $B = 3$ and $C = 1$ the correct value is 3 and the wrong one is 1. The turned-around rule leaves the `+` on the stack and gives `+-ABC`, which is $(A - B) + C$.

The program below implements the three steps; `convert` is the conversion loop of [the postfix program](#infix-to-postfix) with `pops(ops[top], c, turn_ties)` as its loop test.

```c id="toprefix-core"
bool pops(char top_op, char c, bool turn_ties) {
    bool right = (c == '^');
    bool ties_leave = turn_ties ? right : !right;    // turned around for the reversed pass
    if (prec(top_op) == prec(c))
        return ties_leave;
    return prec(top_op) > prec(c);
}

// prefix by reversal: reverse and swap brackets, convert, reverse back
void to_prefix(const char *in, char *out, bool turn_ties) {
    char rev[MAX], post[MAX];
    int n = (int)strlen(in);
    for (int i = 0; i < n; i++) {
        char c = in[n - 1 - i];
        rev[i] = c == '(' ? ')' : c == ')' ? '(' : c;
    }
    rev[n] = '\0';
    convert(rev, post, turn_ties);
    int m = (int)strlen(post);
    for (int i = 0; i < m; i++)
        out[i] = post[m - 1 - i];
    out[m] = '\0';
}
```

<details><summary>Full program</summary>

```c title="toprefix.c"
#include <ctype.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#define MAX 64

int prec(char op) {
    switch (op) {
    case '^': return 3;
    case '*': case '/': return 2;
    case '+': case '-': return 1;
    default:  return 0;
    }
}

void convert(const char *in, char *out, bool turn_ties);

// does the operator on top leave before c is pushed?
bool pops(char top_op, char c, bool turn_ties) {
    bool right = (c == '^');
    bool ties_leave = turn_ties ? right : !right;    // turned around for the reversed pass
    if (prec(top_op) == prec(c))
        return ties_leave;
    return prec(top_op) > prec(c);
}

// prefix by reversal: reverse and swap brackets, convert, reverse back
void to_prefix(const char *in, char *out, bool turn_ties) {
    char rev[MAX], post[MAX];
    int n = (int)strlen(in);
    for (int i = 0; i < n; i++) {
        char c = in[n - 1 - i];
        rev[i] = c == '(' ? ')' : c == ')' ? '(' : c;
    }
    rev[n] = '\0';
    convert(rev, post, turn_ties);
    int m = (int)strlen(post);
    for (int i = 0; i < m; i++)
        out[i] = post[m - 1 - i];
    out[m] = '\0';
}

// the operator-stack conversion of a well-formed expression
void convert(const char *in, char *out, bool turn_ties) {
    char ops[MAX];
    int top = -1, k = 0;
    for (int i = 0; in[i] != '\0'; i++) {
        char c = in[i];
        if (isalnum((unsigned char)c))
            out[k++] = c;
        else if (c == '(')
            ops[++top] = c;
        else if (c == ')') {
            while (ops[top] != '(')
                out[k++] = ops[top--];
            top--;
        } else {
            while (top >= 0 && pops(ops[top], c, turn_ties))
                out[k++] = ops[top--];
            ops[++top] = c;
        }
    }
    while (top >= 0)
        out[k++] = ops[top--];
    out[k] = '\0';
}

int main(void) {
    const char *tests[] = {"(A+B)+C-(D-E)^F", "A-B+C", "A^B^C", "A*(B+C)/D-E", "(A+B)*(C-D)"};
    char good[MAX], naive[MAX];
    printf("%-16s %-12s %s\n", "infix", "prefix", "ordinary rule");
    for (int i = 0; i < 5; i++) {
        to_prefix(tests[i], good, true);
        to_prefix(tests[i], naive, false);
        printf("%-16s %-12s %s\n", tests[i], good, naive);
    }
    return 0;
}
```

</details>

It prints each expression's prefix form next to what the ordinary rule would give:

```text output-of="toprefix.c"
infix            prefix       ordinary rule
(A+B)+C-(D-E)^F  -++ABC^-DEF  ++AB-C^-DEF
A-B+C            +-ABC        -A+BC
A^B^C            ^A^BC        ^^ABC
A*(B+C)/D-E      -/*A+BCDE    -*A/+BCDE
(A+B)*(C-D)      *+AB-CD      *+AB-CD
```

The wrong column is wrong in four rows out of five, and in the first row the mistake hides. `++AB-C^-DEF` means $(A + B) + (C - (D - E)^F)$, which has the same value as the correct form only because a `+` followed by a `-` can be regrouped. In the fourth row the regrouping $A \times ((B + C) / D)$ even gives a different value in integer arithmetic. Only the bracketed `(A+B)*(C-D)` has no tie to break, so both rules agree. To check a prefix answer, read it back into brackets as above; evaluating it on one example can miss the mistake.

<Quiz id="q5" />

## Evaluating postfix with a value stack {#postfix-evaluation}

Postfix is easy to evaluate because every operator finds its operands already computed. Scan from left to right with a stack of values.

1. A number is pushed.
2. An operator pops two values, applies itself, and pushes the result. The **first value popped is the right operand**, because it was pushed last.
3. At the end, the stack holds exactly one value, the result.

For `52-3*1+` the 5 and the 2 are pushed, the `-` computes $5 - 2 = 3$, the next 3 is pushed, the `*` computes $3 \times 3 = 9$, the 1 is pushed, and the `+` computes $9 + 1 = 10$.

![Seven columns, one per symbol of the postfix string 5 2 minus 3 times 1 plus, each showing the stack after that symbol with the bottom at the floor line. 5 is pushed, then 2. The minus pops 2 and 5 and pushes 3. Then 3 is pushed. The times pops both 3s and pushes 9. Then 1 is pushed. The plus pops 1 and 9 and pushes 10. Under each operator column the step is written out: 5 minus 2, 3 times 3 and 9 plus 1. The value is 10.](figures/eval-stack.svg)

*Figure 4. The value stack after each symbol of `52-3*1+`. A green box is a result an operator has just pushed.*

<StruxReplay input="verify/strux/postfix-eval-default.json" label="Watch this evaluation in Strux" />

The order of the two pops matters for `-` and `/`. In `82-` the first pop gives `b = 2` and the second `a = 8`, so the result is $8 - 2 = 6$. Swapping them gives $-6$, a classic bug that tests with only `+` and `*` never catch. The function below is the one Strux animates. It handles one-digit numbers; a later section reads longer ones.

```c id="evalpost-core"
int stack[MAX];     // values waiting for an operator
int top = -1;

void push(int v) { stack[++top] = v; }
int pop(void) { return stack[top--]; }

// the value of a postfix expression of one-digit numbers
int eval(const char *expr) {
    for (int i = 0; expr[i] != '\0'; i++) {
        char c = expr[i];
        if (isdigit((unsigned char)c))
            push(c - '0');
        else {
            int b = pop();          // the right operand: pushed last
            int a = pop();          // the left operand
            switch (c) {
            case '+': push(a + b); break;
            case '-': push(a - b); break;
            case '*': push(a * b); break;
            case '/': push(a / b); break;
            }
        }
    }
    return pop();
}
```

<details><summary>Full program</summary>

```c title="evalpost.c"
#include <ctype.h>
#include <stdio.h>

#define MAX 64

int stack[MAX];     // values waiting for an operator
int top = -1;

void push(int v) { stack[++top] = v; }
int pop(void) { return stack[top--]; }

// the value of a postfix expression of one-digit numbers
int eval(const char *expr) {
    for (int i = 0; expr[i] != '\0'; i++) {
        char c = expr[i];
        if (isdigit((unsigned char)c))
            push(c - '0');
        else {
            int b = pop();          // the right operand: pushed last
            int a = pop();          // the left operand
            switch (c) {
            case '+': push(a + b); break;
            case '-': push(a - b); break;
            case '*': push(a * b); break;
            case '/': push(a / b); break;
            }
        }
    }
    return pop();
}

int main(void) {
    const char *tests[] = {"52-3*1+", "231*+9-", "82-"};
    for (int i = 0; i < 3; i++)
        printf("%-8s = %d\n", tests[i], eval(tests[i]));
    return 0;
}
```

```text output-of="evalpost.c"
52-3*1+  = 10
231*+9-  = -4
82-      = 6
```

</details>

In `231*+9-` the `*` computes $3 \times 1 = 3$, the `+` gives $2 + 3 = 5$, and the `-` gives $5 - 9 = -4$. Each symbol costs constant time, so evaluation takes $\Theta(n)$ time, and the stack holds at most one value per number.

<Quiz id="q6" />

## Evaluating prefix {#prefix-evaluation}

A prefix expression is evaluated with the same value stack, scanning from **right to left**. Seen from the right end, every operator again finds its two operands already computed. One detail flips: the first value popped is now the **left** operand, because the left operand is nearer to the operator and so was pushed last.

For `-*34/82`, scanning from the right: 2 and 8 are pushed, the `/` pops 8 then 2 and pushes $8 / 2 = 4$, then 4 and 3 are pushed, the `*` pops 3 then 4 and pushes $3 \times 4 = 12$, and the `-` pops 12 then 4 and pushes $12 - 4 = 8$. In infix this is $3 \times 4 - 8 / 2$.

```c id="evalprefix-core"
// the value of a prefix expression of one-digit numbers
int eval_prefix(const char *expr) {
    for (int i = (int)strlen(expr) - 1; i >= 0; i--) {   // right to left
        char c = expr[i];
        if (isdigit((unsigned char)c))
            push(c - '0');
        else {
            int a = pop();          // the left operand: pushed last
            int b = pop();          // the right operand
            switch (c) {
            case '+': push(a + b); break;
            case '-': push(a - b); break;
            case '*': push(a * b); break;
            case '/': push(a / b); break;
            }
        }
    }
    return pop();
}
```

<details><summary>Full program</summary>

```c title="evalprefix.c"
#include <ctype.h>
#include <stdio.h>
#include <string.h>

#define MAX 64

int stack[MAX];
int top = -1;

void push(int v) { stack[++top] = v; }
int pop(void) { return stack[top--]; }

// the value of a prefix expression of one-digit numbers
int eval_prefix(const char *expr) {
    for (int i = (int)strlen(expr) - 1; i >= 0; i--) {   // right to left
        char c = expr[i];
        if (isdigit((unsigned char)c))
            push(c - '0');
        else {
            int a = pop();          // the left operand: pushed last
            int b = pop();          // the right operand
            switch (c) {
            case '+': push(a + b); break;
            case '-': push(a - b); break;
            case '*': push(a * b); break;
            case '/': push(a / b); break;
            }
        }
    }
    return pop();
}

int main(void) {
    const char *tests[] = {"-*34/82", "+*-5231", "-82"};
    for (int i = 0; i < 3; i++)
        printf("%-8s = %d\n", tests[i], eval_prefix(tests[i]));
    return 0;
}
```

```text output-of="evalprefix.c"
-*34/82  = 8
+*-5231  = 10
-82      = 6
```

</details>

The second test is the prefix form of `52-3*1+`, and it gives the same 10. The third, `-82`, is $8 - 2 = 6$ as in postfix, which confirms the order of the pops.

A prefix expression can also be evaluated from left to right by recursion: read a symbol; if it is a number, return it; otherwise evaluate the next two subexpressions and combine them. The [call stack](/introduction-to-stacks#call-stack) then does the work of the value stack.

> [!STRUX] Practice in Strux
> - [Infix to postfix](strux:topic/app-infix-postfix) has presets for precedence, brackets and digits; predict the output string before playing each one.
> - [Infix to postfix against evaluate postfix](strux:compare/app-infix-postfix,app-postfix-eval) runs both on one expression; type `9-4/2*3+1` and the left side converts it to `942/3*-1+`, while the right side refuses it, because in infix order the `-` arrives with only one value before it.
> - [Evaluate postfix](strux:topic/app-postfix-eval) has presets for order, deep stacks and division; before each operator, say which value becomes the right operand.

## Numbers with several digits {#tokenising}

The evaluators so far read one character as one number. Real input has numbers such as 12 and 100, and then `123+` is ambiguous: it could be 1, 23 and `+`, or 12, 3 and `+`. Postfix with longer numbers therefore separates its **tokens**, the numbers and operators, with spaces: `12 3 +` is 15.

A **tokeniser** turns the characters into tokens. When it meets a digit, it keeps reading digits and builds the value with $v = 10v + d$: for `123` that gives $0 \to 1 \to 12 \to 123$. A space ends a token and is otherwise skipped. The evaluator below does this and also returns a status, in the style of [the stack chapter](/introduction-to-stacks#error-signalling), so that every kind of bad input has its own answer.

```c id="calc-core"
Status eval(const char *s, long *result) {
    long st[MAX];
    int top = -1;
    for (int i = 0; s[i] != '\0'; i++) {
        char c = s[i];
        if (isdigit((unsigned char)c)) {
            long v = c - '0';
            while (isdigit((unsigned char)s[i + 1]))   // more digits follow
                v = 10 * v + (s[++i] - '0');
            if (top == MAX - 1) return TOO_DEEP;
            st[++top] = v;
        } else if (c != ' ') {                         // a space ends a token
            if (!strchr("+-*/", c)) return BAD_CHAR;
            if (top < 1) return UNDERFLOW;             // needs two values
            long b = st[top--], a = st[top--];
            if (c == '/' && b == 0) return DIV_ZERO;
            st[++top] = apply(a, c, b);
        }
    }
    if (top != 0)                                      // no value, or too many
        return top < 0 ? EMPTY : LEFTOVER;
    *result = st[0];
    return OK;
}
```

<details><summary>Full program</summary>

```c title="calc.c"
#include <ctype.h>
#include <stdio.h>
#include <string.h>

#define MAX 64

typedef enum { OK, UNDERFLOW, LEFTOVER, DIV_ZERO, BAD_CHAR, EMPTY, TOO_DEEP } Status;

const char *names[] = {"ok", "underflow", "leftover values", "division by zero",
                       "bad character", "empty", "too deep"};

long apply(long a, char op, long b) {
    switch (op) {
    case '+': return a + b;
    case '-': return a - b;
    case '*': return a * b;
    default:  return a / b;        // the caller has checked b != 0
    }
}

// evaluate a postfix expression of whole numbers separated by spaces
Status eval(const char *s, long *result) {
    long st[MAX];
    int top = -1;
    for (int i = 0; s[i] != '\0'; i++) {
        char c = s[i];
        if (isdigit((unsigned char)c)) {
            long v = c - '0';
            while (isdigit((unsigned char)s[i + 1]))   // more digits follow
                v = 10 * v + (s[++i] - '0');
            if (top == MAX - 1) return TOO_DEEP;
            st[++top] = v;
        } else if (c != ' ') {                         // a space ends a token
            if (!strchr("+-*/", c)) return BAD_CHAR;
            if (top < 1) return UNDERFLOW;             // needs two values
            long b = st[top--], a = st[top--];
            if (c == '/' && b == 0) return DIV_ZERO;
            st[++top] = apply(a, c, b);
        }
    }
    if (top != 0)                                      // no value, or too many
        return top < 0 ? EMPTY : LEFTOVER;
    *result = st[0];
    return OK;
}

int main(void) {
    const char *tests[] = {"12 3 +", "123+", "100 7 /", "2 9 - 2 /",
                           "3 4 + -", "3 4 5 +", "8 0 /", "2 x +", ""};
    for (int i = 0; i < 9; i++) {
        long v;
        Status st = eval(tests[i], &v);
        if (st == OK)
            printf("\"%s\" = %ld\n", tests[i], v);
        else
            printf("\"%s\": %s\n", tests[i], names[st]);
    }
    return 0;
}
```

</details>

Its output on nine inputs, four good and five bad:

```text output-of="calc.c"
"12 3 +" = 15
"123+": underflow
"100 7 /" = 14
"2 9 - 2 /" = -3
"3 4 + -": underflow
"3 4 5 +": leftover values
"8 0 /": division by zero
"2 x +": bad character
"": empty
```

Without spaces, `123+` is one number followed by an operator with nothing to combine, and the evaluator says so. The fourth line shows how C divides integers: the C standard says the quotient is truncated toward zero, so $-7 / 2$ is $-3$. Python's `//` rounds down and gives $-4$, and LeetCode 150 asks for truncation, as C does.

<Quiz id="q7" />

## Rejecting malformed expressions {#errors}

The first evaluator trusted its input. Given `34+-`, it would [pop from an empty stack](/introduction-to-stacks#overflow-underflow) and read memory below the array, which is undefined behaviour in C. A robust evaluator checks every way the input can be wrong and reports which one it found.

**Postfix: count the values.** Keep a count of the values on the stack. A number adds one; an operator removes two and adds one, a net change of $-1$. A postfix string is well formed exactly when the count is at least 2 before every operator and exactly 1 at the end. In `3 4 + -` the count goes 1, 2, 1, and the `-` finds only one value: **underflow**. In `3 4 5 +` it goes 1, 2, 3, 2 and ends with two values: **leftover values**, meaning an operator is missing. These two rules are the stack form of the operand count from [the first section](#notations).

**Postfix: values that cannot be computed.** A division whose right operand is zero is rejected before it happens, since integer division by zero is undefined behaviour in C. A symbol that is neither a digit, a space nor an operator is a **bad character**, and an empty string has no value at all. Each case returns its own status and leaves `*result` untouched, so a caller cannot mistake an error for a value.

**Infix: brackets and alternation.** The conversion has its own failures, which `shunt.c` in [the power section](#right-assoc) catches. A `)` that pops the whole stack without finding a `(` has no partner, and a `(` still on the stack at the end was never closed. These are the [bracket-matching](/introduction-to-stacks#balanced-brackets) checks, done on the operator stack. The other errors, such as `a+*b`, `ab+` or `()`, break the alternation of operands and operators. A flag `want_operand` catches them all: it is true at the start and after an operator or `(`, where only an operand or `(` may follow, and false after an operand or `)`, where only an operator or `)` may follow. The input must end with the flag false.

> [!DEEPER] Going deeper: overflow
>
> A product such as `100000 100000 *` fits in a 64-bit integer but not in a 32-bit `int`, and signed overflow is undefined behaviour in C. An evaluator that must not trust its input checks before multiplying, for example with `__builtin_mul_overflow` in gcc and clang, or, for positive operands, by checking `a > LONG_MAX / b` before multiplying (negative operands need more cases). Division can overflow too: `LONG_MIN / -1` does not fit in a `long`. LeetCode 150 promises that every intermediate value fits in 32 bits, so its solutions skip the check.

<Quiz id="q8" />

## Interview questions {#interview}

**Convert `a+b*c-d/e` to postfix and to prefix.** This is the most common form of the question.

> [!SOLUTION] Show solution
>
> 1. Postfix with the operator stack: `a` goes out, `+` is pushed, `b` goes out, `*` is pushed above the `+` because it binds more tightly, and `c` goes out. The `-` pops `*` (higher) and `+` (equal), then is pushed. `d` goes out, `/` is pushed above the `-`, `e` goes out, and the end pops `/` and `-`. The result is `abc*+de/-`.
> 2. Prefix by bracketing: the expression is $(a + (b \times c)) - (d / e)$, so the outermost operator is the `-`, and the prefix form is `-+a*bc/de`.
> 3. Check: both strings have four operators and five operands.

**Evaluate Reverse Polish Notation (LeetCode 150).** The input is an array of tokens such as `["4","13","5","/","+"]`, where numbers may be negative and have several digits. Return the value.

> [!SOLUTION] Show solution
>
> 1. The tokens are already separated, so no tokeniser is needed. A token is an operator only if it is exactly one of `+ - * /`; a token such as `-11` is a negative number, which is why the test cannot look only at the first character.
> 2. Use the value stack: push numbers; for an operator, pop `b`, then `a`, and push `a op b`, with division truncating toward zero, which is what C's `/` does.
> 3. For the example: $13 / 5 = 2$, then $4 + 2 = 6$. The time is $\Theta(n)$ and the stack holds at most $n$ values.

**Basic Calculator II (LeetCode 227).** Evaluate a string such as `"3+2*2"` with non-negative integers, `+ - * /` and spaces, but no brackets.

> [!SOLUTION] Show solution
>
> 1. A full conversion to postfix works, but there is a one-pass method. Keep a stack of terms that will be added at the end, the number being read, and the operator that came before it, starting with `+`.
> 2. When a number ends, look at the operator before it: after `+`, push the number; after `-`, push its negative; after `*` or `/`, pop the top term, combine it with the number and push the result. Multiplication and division are thus done at once, and addition waits until the end.
> 3. For `3+2*2`: push 3, push 2, then the `*` turns the 2 into $2 \times 2 = 4$. The sum is $3 + 4 = 7$. The time is $\Theta(n)$.

**Basic Calculator (LeetCode 224).** Evaluate a string with `+`, `-`, brackets and a unary minus, such as `"2-(5-(1+3))"`.

> [!SOLUTION] Show solution
>
> 1. Only `+` and `-` occur, so every number is added with a sign, and the sign depends on the minus signs in front of the brackets that enclose it. Keep a running `result` and the current `sign`. At `(`, push `result` and `sign` and start a fresh result inside the brackets. At `)`, pop them and set the result to the popped result plus the popped sign times the inner result.
> 2. For `2-(5-(1+3))`: the innermost brackets give $1 + 3 = 4$, the middle ones $5 - 4 = 1$, and the whole $2 - 1 = 1$.
> 3. A unary minus at the start or right after `(` works without a special case, because the running result there is 0. The time is $\Theta(n)$, and the stack depth is the bracket nesting depth.

The tree behind Figure 1 is built from a postfix string in [the chapter on binary tree traversals](/binary-tree-traversals#build-postfix), with a stack of subtrees in place of the value stack. Its preorder and postorder traversals read the prefix and postfix forms back out, and its inorder traversal gives the infix form once it puts a bracket pair around every operator node.
