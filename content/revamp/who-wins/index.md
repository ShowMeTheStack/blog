---
title: "Who Wins? Precedence, Associativity, Evaluation Order, and the Comma Operator"
slug: "who-wins"
date: "2023-12-26T01:35:31.904Z"
updated: "2026-12-13"
description: "How C decides which operands belong to which operator, why that decision says nothing about the order in which operands are computed, when modifying a variable inside an expression is undefined behaviour, and how the comma, conditional and assignment operators fit into the rules."
tags: [c-programming, operator-precedence, associativity, evaluation-order, sequence-points, undefined-behaviour, comma-operator, conditional-operator]
series: "c-programming"
series_order: 12
teaches: [operator-precedence, associativity, precedence-vs-evaluation-order, sequence-points-sequenced-before, unsequenced-modification-ub, comma-operator, comma-separator-vs-operator, conditional-operator, assignment-right-associativity, parenthesize-for-clarity]
mentions: [pre-post-increment, compound-assignment, short-circuit-evaluation, relational-operators, bitwise-and-or-xor-not, shift-operators, logical-vs-bitwise-confusion, usual-arithmetic-conversions, signed-unsigned-comparison-pitfall, undefined-behavior-intro, compiler-warnings-wall-wextra, sizeof-operator, explicit-cast, function-macro-double-evaluation, for-loop]
prerequisites: [what-handles-operations-in-c, are-you-logical, type-promotion-in-c]
merged_from: [who-wins, know-your-operator-well]
---

[The previous chapter](/are-you-logical#logical-vs-bitwise) ended with a bug: `if (x & 1 == 0)` never takes its branch, even for an even `x`. C has fixed rules that decide which operands belong to which operator, and in this expression `==` takes the 1 before `&` can. This chapter states those rules, precedence and associativity, and separates them from a question they do not answer: in what order the operands are computed. That question leads to sequence points and to undefined expressions such as `i = i++ + 1`. The comma, conditional and assignment operators close the chapter, since each is defined by exactly these rules.

**Prerequisites:** [Arithmetic and Assignment](/what-handles-operations-in-c) for `/`, `%`, compound assignment and `++`; [Truth, Logic, and Bits](/are-you-logical) for the [relational](/are-you-logical#relational-operators), [logical](/are-you-logical#logical-operators) and [bitwise](/are-you-logical#bitwise-operators) operators and [short-circuit evaluation](/are-you-logical#short-circuit); [Conversions](/type-promotion-in-c) for the usual arithmetic conversions.

## Precedence decides how an expression is grouped {#precedence}

The expression `a + b * c` has two operators and three operands. Before the compiler can compute anything, it must decide whether `b` is an operand of `+` or of `*`. The two readings give different results.

Precedence ranks the operators. When two operators compete for the same operand, the one with higher precedence takes it. Multiplication ranks above addition, so `b` goes to `*`, and `a + b * c` means `a + (b * c)`. The result of this decision is a tree, as in Figure 1: every operator is a node whose children are its operands, and the fully parenthesised form of an expression is that tree written on one line. Parentheses that you write yourself build the tree directly, which is how `(a + b) * c` overrides the ranking.

![Two expression trees with a = 5, b = 3, c = 2: a + b * c with + at the root giving 11, and a / b * c with * at the root and a / b below it giving 2](figures/precedence-trees.svg)

*Figure 1. Precedence and associativity choose the tree; the tree decides the value.*

The program below evaluates a few expressions with $a = 5$, $b = 3$ and $c = 2$.

```c title="who.c"
#include <stdio.h>

int main(void) {
    int a = 5, b = 3, c = 2;

    printf("a + b * c   = %d\n", a + b * c);
    printf("(a + b) * c = %d\n", (a + b) * c);
    printf("a / b * c   = %d\n", a / b * c);
    printf("a * c / b   = %d\n", a * c / b);
    printf("a - b - c   = %d\n", a - b - c);
    printf("a - (b - c) = %d\n", a - (b - c));

    int x, y, z;
    x = y = z = 7;
    printf("x, y, z     = %d, %d, %d\n", x, y, z);
    return 0;
}
```

<SeeLink src="verify/see/who.c" label="Step through this in See" />

| Expression | Grouping | Value |
|---|---|---|
| `a + b * c` | `a + (b * c)` | 11 |
| `(a + b) * c` | as written | 16 |
| `a / b * c` | `(a / b) * c` | 2 |
| `a * c / b` | `(a * c) / b` | 3 |
| `a - b - c` | `(a - b) - c` | 0 |
| `a - (b - c)` | as written | 4 |
| `x = y = z = 7` | `x = (y = (z = 7))` | 7, 7, 7 |

The remaining rows involve operators of equal rank, which the [next section](#associativity) explains.

**Question.** Group `2 + 3 * 4 - 8 / 2` fully and compute its value.

> [!SOLUTION] Show solution
> 1. `*` and `/` rank above `+` and `-`, so each of them takes its neighbours first: `3 * 4` and `8 / 2` become subtrees.
> 2. The remaining operators `+` and `-` have equal rank and group from the left, as the next section explains:
>
>    $$
>    \begin{aligned}
>    &(2 + (3 \times 4)) - (8 / 2)\\
>    &= (2 + 12) - 4\\
>    &= 10
>    \end{aligned}
>    $$

<Quiz id="q1" />

## Associativity settles ties between equal ranks {#associativity}

Precedence cannot decide between two operators of the same rank, such as `/` and `*` in `a / b * c`. Associativity, also called grouping, settles that case. Each precedence level groups either from left to right or from right to left.

The multiplicative operators `*`, `/` and `%` group from left to right, so `a / b * c` means `(a / b) * c`. With the numbers above, the integer division happens first:

$$
\begin{aligned}
(5 / 3) \times 2 &= 1 \times 2\\
&= 2
\end{aligned}
$$

Swapping the operands to `a * c / b` gives $10 / 3 = 3$. With integer division the grouping changes the answer. Subtraction is the same: `a - b - c` is $(5 - 3) - 2 = 0$, while `a - (b - c)` is $5 - 1 = 4$.

Three groups of operators associate from right to left: the unary operators, the conditional operator `?:` and the assignment operators. For assignment this is what makes `x = y = z = 7` work. It means `x = (y = (z = 7))`: the innermost assignment stores 7 in `z`, its value 7 is stored in `y`, and so on outward. Grouping from the left would give `(x = y) = ...`, which does not compile, because an assignment expression is not something you can assign to.

For a chain of prefix operators, right to left means that the operator nearest the operand applies first: `!-x` is `!(-x)`. Postfix operators rank above all prefix ones, so `-x++` means `-(x++)`. With `x` equal to 5 it gives -5 and leaves `x` at 6. The same rule makes `*p++` mean `*(p++)`, which [the pointer arithmetic chapter](/pointer-arithmetic-and-arrays#increment-forms) uses constantly.

> [!NOTE]
> Associativity describes grouping only. It says that `a - b - c` subtracts `c` from the result of `a - b`, and says nothing about whether `a` is fetched before `c`. That question has [its own section](#evaluation-order).

> [!SEE] Practice in See
> - [Which operator goes first?](see:example/basics/operator-precedence) prints each expression next to its fully bracketed form, so you can check your grouping before reading the answer.
> - [A tokenizer that returns token structs](see:example/structs/token-stream) has `term` call `factor` inside `expr`, which is precedence written as a grammar.
> - [Where floating point goes wrong](see:example/math/float-surprises) shows that grouping the same additions differently changes a floating-point sum.

<Quiz id="q2" />

## The precedence table {#precedence-table}

The table lists C's operators in fifteen precedence levels. Level 1 binds most tightly.

| Level | Operators | Groups |
|---|---|---|
| 1 | `()` call, `[]`, `.`, `->`, postfix `++` `--`, compound literal `(type){...}` | left to right |
| 2 | prefix `++` `--`, unary `+` `-` `!` `~` `*` `&`, `sizeof`, `_Alignof`, cast `(type)` | right to left |
| 3 | `*` `/` `%` | left to right |
| 4 | `+` `-` | left to right |
| 5 | `<<` `>>` | left to right |
| 6 | `<` `<=` `>` `>=` | left to right |
| 7 | `==` `!=` | left to right |
| 8 | `&` | left to right |
| 9 | `^` | left to right |
| 10 | `\|` | left to right |
| 11 | `&&` | left to right |
| 12 | `\|\|` | left to right |
| 13 | `?:` | right to left |
| 14 | `=` `+=` `-=` `*=` `/=` `%=` `<<=` `>>=` `&=` `^=` `\|=` | right to left |
| 15 | `,` | left to right |

A few entries need a word of explanation:

- The `()` in level 1 is the function call operator, as in `f(x)`. Parentheses used for grouping, as in `(a + b) * c`, are not an operator at all; they only shape the tree.
- Postfix `++` and `--` sit in level 1 with the other postfix operators. Their prefix forms are unary operators in level 2.
- The cast `(type)` binds like a unary operator, so `(int)2.7 * 2` means `((int)2.7) * 2`, which is 4. In the same way `sizeof x + 1` means `(sizeof x) + 1`, which is 5 for a 4-byte `int` ([Data Types](/types-in-c#sizeof) covers `sizeof`).
- `.` and `->` select structure members, covered in [the structures chapter](/you-need-structures). They bind more tightly than everything else, so `-s.x` negates the member.

The levels form families that are easier to remember than the numbers: postfix, then unary, then arithmetic (multiplicative above additive above shifts), then comparisons (relational above equality), then the bitwise operators in the order `&`, `^`, `|`, then the logical operators `&&` above `||`, then `?:`, assignment and comma.

> [!DEEPER] Going deeper: where the table comes from
> The C standard contains no precedence table. It defines expressions with a grammar, a set of rules such as "a multiplicative expression is a cast expression, or a multiplicative expression followed by `*` and a cast expression", and the table is a summary of that grammar. The summary hides two details. First, the middle operand of `?:` may be any expression, so `a ? b++, c : d` is valid and means `a ? (b++, c) : d`. Second, the left operand of an assignment must come from level 2 or tighter, which matters for `?:` in [the conditional operator section](#conditional-operator). The table lists `_Alignof` at level 2; C23 spells it `alignof`.
>
> The low rank of `&` and `|`, below `==`, is historical. In C's predecessor B and in early C, `&` and `|` also served as the logical operators. When `&&` and `||` were added, the old precedence was kept so that existing code kept its meaning, and Dennis Ritchie later wrote that moving `&` above `==` would have been the better choice. The `x & 1 == 0` bug is a consequence of that decision.

### Classic precedence traps {#precedence-traps}

Most precedence bugs come from a handful of combinations where the table disagrees with what the expression looks like. The program below contains four of them on purpose, and the compiler's warnings about them are part of the lesson.

```c title="traps.c"
#include <stdio.h>

int main(void) {
    int x = 6, y = 10, r;

    printf("x & 1 == 0   : %d\n", x & 1 == 0);
    printf("(x & 1) == 0 : %d\n", (x & 1) == 0);
    printf("1 < y < 5    : %d\n", 1 < y < 5);
    printf("x << 1 + 1   : %d\n", x << 1 + 1);

    r = y - x != 0;
    printf("r = y - x != 0     gives r = %d\n", r);
    if ((r = y - x) != 0)
        printf("(r = y - x) != 0   gives r = %d\n", r);
    return 0;
}
```

| Expression | Grouping | Result |
|---|---|---|
| `x & 1 == 0` | `x & (1 == 0)` = `6 & 0` | 0 |
| `(x & 1) == 0` | as written | 1 |
| `1 < y < 5` | `(1 < y) < 5` = `1 < 5` | 1 |
| `x << 1 + 1` | `x << (1 + 1)` = `6 << 2` | 24 |
| `r = y - x != 0` | `r = ((y - x) != 0)` | r is 1 |
| `(r = y - x) != 0` | as written | r is 4 |

The even test fails because `==` is level 7 and `&` is level 8: `1 == 0` is computed first, gives 0, and `6 & 0` is 0. The [chained comparison](/are-you-logical#chained-comparisons) `1 < y < 5` reads like a range test, but `1 < y` produces 0 or 1, and both are less than 5, so the result is 1 for every `y`. The shift adds before it shifts. The last two rows show why an assignment inside a condition needs its own parentheses: assignment has almost the lowest precedence, so without them `r` receives the result of the comparison.

gcc's `-Wall` flags the first three expressions under `-Wparentheses`, with these messages:

```text
suggest parentheses around comparison in operand of ‘&’
comparisons like ‘X<=Y<=Z’ do not have their mathematical meaning
suggest parentheses around ‘+’ inside ‘<<’
```

Recent clang rejects the chained comparison as an error, and `-Wparentheses` also flags `p || q && s`, which means `p || (q && s)` because `&&` ranks above `||`.

<Quiz id="q3" />

## Precedence does not fix the order of evaluation {#evaluation-order}

The tree tells the compiler which results feed which operators. It does not tell it which subtree to compute first. In `f() + g() * h()` the multiplication needs the results of `g` and `h`, and the addition needs the results of `f` and of the multiplication, but nothing in the tree says whether `f` runs before or after `g` and `h`. The C standard leaves that choice to the compiler, and operands that print make it visible.

```c title="order.c"
#include <stdio.h>

int trace(int n) {
    printf("trace(%d) ", n);
    return n;
}

int main(void) {
    int r = trace(1) + trace(2) * trace(3);
    printf("-> r = %d\n", r);

    printf("-> args %d %d %d\n", trace(1), trace(2), trace(3));
    return 0;
}
```

The value of `r` is always $1 + 2 \times 3 = 7$, because the tree is fixed. The order of the three `trace(...)` lines is not, as Figure 2 shows. The same freedom applies to the arguments of a function call: the commas between arguments are separators and impose no order.

![The expression tree of trace(1) + trace(2) * trace(3), with notes that the multiplication waits for trace(2) and trace(3) and the addition waits for trace(1) and the product, while the order of the three calls is not fixed](figures/evaluation-order.svg)

*Figure 2. The tree orders each operator after its own operands and leaves everything else open.*

> [!REALRUN] On a real machine
> `order.c` built with gcc (`./order_gcc`) and with clang (`./order_clang`) on an x86-64 Linux machine:
>
> ```text
> $ ./order_gcc
> trace(1) trace(2) trace(3) -> r = 7
> trace(3) trace(2) trace(1) -> args 1 2 3
> $ ./order_clang
> trace(1) trace(2) trace(3) -> r = 7
> trace(1) trace(2) trace(3) -> args 1 2 3
> ```
>
> Both compilers happened to call the operands of `+` from left to right, but gcc computed the `printf` arguments from the last to the first. The values printed after `args` are the same in both runs; only the order of the side effects differs.

The C standard calls this order **unspecified**: the compiler must pick one of the possible orders, need not document which, and may choose differently at different places. Without side effects the choice cannot be seen. The program remains valid, which makes this milder than undefined behaviour, but output that depends on the choice is not portable.

Four operators do fix the order. `&&`, `||`, `?:` and the comma operator evaluate their left (or first) operand completely, including its side effects, before they start on the rest. For `&&` and `||` this is the short-circuit rule from [Truth, Logic, and Bits](/are-you-logical#short-circuit), and it is what makes `p != 0 && 10 / p > 1` safe.

**Question.** `trace` is the function above. What does `int d = trace(10) - trace(4);` store in `d`, and what may it print?

> [!SOLUTION] Show solution
> 1. The tree is `-` with `trace(10)` on the left and `trace(4)` on the right. The subtraction uses the left result minus the right result, whichever call ran first:
>
>    $$
>    d = 10 - 4 = 6
>    $$
>
> 2. The two calls may run in either order, so the program may print `trace(10) trace(4) ` or `trace(4) trace(10) `. Both outputs are correct behaviour.
> 3. To force an order, write the calls as separate statements: `int t = trace(10); int d = t - trace(4);`.

<Quiz id="q4" />

## Sequence points and sequenced before {#sequencing}

To say precisely which orders are allowed, the C standard splits the work of an expression into two kinds. A **value computation** works out a value, such as the 5 that `x++` produces when `x` is 5. A **side effect** changes the state of the program: storing into an object, as the `++` in `x++` does, or performing input or output. [Arithmetic and Assignment](/what-handles-operations-in-c#increment) showed that `x++` has both: its value is the old `x`, and updating `x` is a side effect.

For any two evaluations A and B in a program, the standard says one of three things:

1. A is **sequenced before** B: A, including all its side effects, is complete before B starts.
2. A and B are **indeterminately sequenced**: one of them is complete before the other starts, but the standard does not say which. Two function calls in one expression, such as the `trace` calls above, are in this relation; their bodies never interleave.
3. A and B are **unsequenced**: no order at all. The compiler may do them in either order or interleave their machine instructions.

C89 and C99 expressed these rules with **sequence points**, positions in the program where all earlier side effects are complete and no later ones have started. Later standards still use the term. The list of places where an order is guaranteed is the same in both descriptions:

- At the end of each full expression: an expression statement ending in `;`, the condition of an `if`, `switch`, `while` or `do`, each of the three expressions in a `for` header, the expression in a `return`, and an initialiser such as the `= 5` in `int x = 5;`.
- After the left operand of `&&`, `||` and the comma operator, and after the first operand of `?:`.
- After the function and all its arguments have been evaluated, just before the function body starts.

Inside a single operator, the value computations of the operands are sequenced before the value computation of its result, since the operator needs them. For postfix `++` and `--`, the value computation of the result is sequenced before the store. For assignment, the store into the left operand is sequenced after the value computations of both operands, which is why `i = i + 1` is well defined: `i` is read before it is written. That rule says nothing about side effects inside the operands, and everything not listed here is unsequenced. In particular, the two operands of `+` or `*` are unsequenced with each other.

## Unsequenced side effects are undefined behaviour {#unsequenced-ub}

Freedom of order becomes a real problem when two unsequenced evaluations touch the same variable. The C standard does not merely leave the result open in that case. It declares the whole program [undefined](/compile-time-versus-run-time#undefined-behaviour).

> [!DEFINITION] The unsequenced-modification rule
> If a side effect on a scalar object (a variable of integer, floating or pointer type) is unsequenced relative to another side effect on the same object, or relative to a value computation that uses the value of the same object, the behaviour is undefined.

Apply it to `i = i++ + 1` with `i` equal to 5, as in Figure 3. The postfix `++` reads 5 and stores 6 into `i`. The addition gives 6, and the assignment stores 6 into `i`. The assignment's store comes after the value computations of its operands, but nothing orders it against the store made by `++`, a side effect inside an operand. Two unsequenced stores to `i` break the rule.

![i = i++ + 1 with i equal to 5: reading 5 leads to the addition and the assignment store, and separately to the ++ store; no arrow joins the two stores](figures/unsequenced-writes.svg)

*Figure 3. Both stores into i come after the read, but neither comes before the other.*

The program below contains four expressions that break the rule. Its last part uses a small array of the kind introduced in [the tour](/a-very-gentle-introduction-to-c#arrays).

```c title="ub.c"
#include <stdio.h>

int main(void) {
    int i = 5;
    i = i++ + 1;
    printf("i = %d\n", i);

    int j = 5;
    printf("j, j++ = %d %d\n", j, j++);

    int k = 2;
    int m = k++ * k++;
    printf("m = %d, k = %d\n", m, k);

    int a[2] = {0, 0}, n = 0;
    a[n] = 10 + n++;
    printf("a = {%d, %d}\n", a[0], a[1]);
    return 0;
}
```

Each line has its own reason:

1. `i = i++ + 1`: two unsequenced stores to `i`, as in Figure 3.
2. `printf("%d %d", j, j++)`: the first argument reads `j`, the second stores into it, and arguments are unsequenced.
3. `k++ * k++`: two unsequenced stores to `k`.
4. `a[n] = 10 + n++`: the left side reads `n` to choose the element, the right side stores into `n`, and the assignment orders neither against the other.

> [!REALRUN] On a real machine
> gcc on x86-64 Linux, compiling `ub.c` with `-Wall`, finds all four lines; then the program built by gcc and by clang:
>
> ```text
> $ gcc -Wall ub.c -o ub_gcc
> ub.c: In function ‘main’:
> ub.c:5:7: warning: operation on ‘i’ may be undefined [-Wsequence-point]
> ub.c:9:36: warning: operation on ‘j’ may be undefined [-Wsequence-point]
> ub.c:12:20: warning: operation on ‘k’ may be undefined [-Wsequence-point]
> ub.c:16:18: warning: operation on ‘n’ may be undefined [-Wsequence-point]
> $ ./ub_gcc
> i = 6
> j, j++ = 6 5
> m = 6, k = 4
> a = {0, 10}
> $ ./ub_clang
> i = 6
> j, j++ = 5 5
> m = 6, k = 4
> a = {0, 10}
> ```
>
> clang reports the same four lines under `-Wunsequenced`, with messages that begin `multiple unsequenced modifications` and `unsequenced modification and access`. The two builds disagree on the `j` line, matching the argument orders seen with `order.c`: gcc computed `j++` first. Their agreement on the other lines proves nothing, since another compiler version or optimisation level may produce something else.

None of these lines has a correct output. The repair is to decide what you meant and write it with one side effect per variable per statement: `i = i + 2;` or `i++;`, then `printf("%d %d\n", j, j + 1); j++;`, and so on.

Many similar-looking expressions are well defined. With `i` at 5 and `j` at 1, `i = i + 1;` reads and then writes `i`, and `x = i++ + j++;` modifies two different variables, so after both statements `i` is 7, `j` is 2 and `x` is 7. In `(k++, k++, k)` the comma operators put a sequence point between the parts, so starting from 0 it leaves `k` at 2 and has the value 2. `n++ == 0 && n == 1` is guaranteed to be 1 when `n` starts at 0, because `&&` finishes its left operand before the right one starts.

**Interview question.** What does `int x = 5; x = x++; printf("%d\n", x);` print?

> [!SOLUTION] Show solution
> 1. `x++` has the value 5 and, as a side effect, stores 6 into `x`.
> 2. The assignment stores the value 5 into `x`. Its store is sequenced after the value computation of `x++`, but not after the side effect of `x++`.
> 3. The two stores into `x` are unsequenced, so the behaviour is undefined. Printing 5 or 6 are both possible, as is anything else; gcc and clang both warn about the line, and both in fact print 5.
> 4. The expected interview answer is "undefined behaviour", followed by the rule and the fix: write `x++;` alone if you want 6.

> [!DEEPER] Going deeper: what the warnings cannot see, and C++
> - The warnings work only when the compiler can see that both operations touch the same variable by name. In `*p = (*q)++;` with `p` and `q` both pointing at the same `int`, the behaviour is undefined but no compiler can warn, because it does not know where the pointers point. The [undefined-behaviour sanitizer](/simple-debugging-with-gdb#sanitizers) does not check this rule either. Writing simple statements is the only reliable defence.
> - `i = ++i + 1` is undefined in C for the same reason as `i = i++ + 1`: the store made by `++` is not ordered against the store made by `=`. gcc and clang warn about it.
> - C++ has tightened its rules. In C++11, `i = ++i + 1` became well defined, and C++17 also defined `i = i++ + 1`, `x = x++` and `a[n] = n++` by sequencing the right operand of an assignment before the left. None of that applies to C, so an answer that is correct for C++ can be wrong for C.

> [!SEE] Practice in See
> - [Which argument is read first](see:example/bugs/argument-order) is a program whose two `read_int()` calls in one argument list run in an order you did not expect.
> - [++, -- and compound assignment](see:example/basics/increment-operators) separates the value of `i++` from its side effect, which is the distinction behind the rule above.

<Quiz id="q5" />

## The comma operator {#comma-operator}

Sometimes the grammar allows one expression where you need two, for example in the third part of a `for` header when a loop moves two indices at once. The comma operator combines two expressions into one.

> [!DEFINITION] The comma operator
> In `E1, E2`, the left operand `E1` is evaluated and its value discarded. There is a sequence point after it, so all its side effects are complete. Then `E2` is evaluated, and its type and value become the type and value of the whole expression. The result is a value and cannot be assigned to.

The comma operator has the lowest precedence of all and groups from left to right.

```c title="comma.c"
#include <stdio.h>

void show(int v) {
    printf("show got %d\n", v);
}

int main(void) {
    int a = 5, b = 10, c;

    c = (a++, b++, a + b);
    printf("a = %d, b = %d, c = %d\n", a, b, c);

    show((a++, b));
    printf("a = %d\n", a);

    int v[5] = {1, 2, 3, 4, 5};
    for (int i = 0, j = 4; i < j; i++, j--) {
        int t = v[i];
        v[i] = v[j];
        v[j] = t;
    }
    printf("%d %d %d %d %d\n", v[0], v[1], v[2], v[3], v[4]);
    return 0;
}
```

<SeeLink src="verify/see/comma.c" label="Step through this in See" />

The program prints `a = 6, b = 11, c = 17`, then `show got 11`, then `a = 7`, and finally the reversed array `5 4 3 2 1`. In the first statement `a++` completes, then `b++`, and only then is `a + b` computed from the new values, $6 + 11 = 17$. The [loop header](/loops-in-c#for-loop) uses both kinds of comma, which the next section separates: `int i = 0, j = 4` is one declaration of two variables, and `i++, j--` is the comma operator.

Because the comma operator ranks below assignment, the parentheses in `c = (a++, b++, a + b)` are essential. Without them, `x = 1, 2;` means `(x = 1), 2;`, which stores 1 and then evaluates a useless 2; gcc warns that the right-hand operand of the comma expression has no effect. With them, `y = (1, 2);` stores 2, and gcc points out that the left-hand 1 has no effect: a left operand is worth writing only for its side effects.

The comma operator groups from the left, so `(a + b, b * c, c - a)` means `((a + b, b * c), c - a)`, and with $a = 1$, $b = 2$ and $c = 3$ its value is $c - a = 2$. The left-to-right order in which the parts run comes from the sequence point after each left operand; associativity only shapes the tree.

### Separator or operator {#comma-separator}

Most commas in a C program are not the comma operator. In a declaration such as `int a = 5, b = 10;`, in the argument list of `printf("%d %d\n", a, b)`, in a parameter list, in an initialiser list such as `{1, 2, 3}` and between macro arguments, the comma is punctuation that separates items. A separator comma has no value and creates no sequence point of its own. A declaration is still handled in order, because each initialiser is a full expression: `int i = n++, j = n;` is well defined and gives `j` the incremented `n`. Arguments and the items of a braced initialiser list get no such order.

Where a comma would be read as a separator, a comma operator can only appear inside parentheses. Figure 4 compares the two calls of `show`. `show(a, b)` would pass two arguments, which `show` does not accept, while `show((a++, b))` passes one: the inner parentheses make an expression whose value is `b`. In the same way `f(a, (t = 3, t + 2), c)` calls `f` with three arguments, the second of which is 5.

![Left: show(a, b) with a separator comma passes two arguments in no fixed order. Right: show((a++, b)) with a comma operator evaluates a++, drops its value, and passes b as the only argument](figures/comma-separator-operator.svg)

*Figure 4. The same character, two roles: a separator between arguments, or an operator inside an expression.*

**Interview question.** Compare `int x = (1, 2, 3);` with `int x = 1, 2, 3;`.

> [!SOLUTION] Show solution
> 1. In `int x = (1, 2, 3);` the parentheses make the initialiser one expression with two comma operators, grouped as `((1, 2), 3)`. Each comma discards its left value, so
>
>    $$
>    x = 3
>    $$
>
>    gcc and clang warn that the discarded constants have no effect.
> 2. In `int x = 1, 2, 3;` the commas are declaration separators. After `int x = 1,` the compiler expects the name of another variable, and `2` is not a name, so the line is a syntax error.
> 3. The same confusion causes a classic bug with arrays: `m[i, j]` is a single subscript containing a comma operator, so it means `m[j]`. A two-dimensional element is written `m[i][j]`, as [the arrays chapter](/introduction-to-arrays#multidimensional) shows.

<Quiz id="q6" />

## The conditional operator {#conditional-operator}

The conditional operator `?:` chooses between two values inside an expression, where an `if` statement cannot appear. It is C's only operator with three operands, hence its other name, the ternary operator.

> [!DEFINITION] The conditional operator
> In `E1 ? E2 : E3`, the first operand `E1` is evaluated, and there is a sequence point after it. If `E1` compares unequal to 0, `E2` is evaluated and its value is the result; otherwise `E3` is evaluated and its value is the result. Exactly one of `E2` and `E3` is evaluated. When both are arithmetic, the result has the type that the usual arithmetic conversions give for the two of them. In C the result is a value and cannot be assigned to.

```c title="cond.c"
#include <stdio.h>

int sign(int x) {
    return x > 0 ? 1 : x < 0 ? -1 : 0;
}

int main(void) {
    printf("sign: %d %d %d\n", sign(-4), sign(0), sign(7));

    int a = 3, b = 8, c = 5;
    int big = a > b ? (a > c ? a : c) : (b > c ? b : c);
    printf("largest of 3, 8, 5: %d\n", big);

    int n = 1;
    printf("n > 0 ? 1 : 0.5  is %g, size %zu\n",
           n > 0 ? 1 : 0.5, sizeof(n > 0 ? 1 : 0.5));

    *(a > b ? &a : &b) = 0;
    printf("a = %d, b = %d\n", a, b);
    return 0;
}
```

The program prints `sign: -1 0 1`, `largest of 3, 8, 5: 8`, `n > 0 ? 1 : 0.5  is 1, size 8` and `a = 3, b = 0`.

Right-to-left grouping makes the chain in `sign` read like an else-if ladder: `x > 0 ? 1 : x < 0 ? -1 : 0` means `x > 0 ? 1 : (x < 0 ? -1 : 0)`. The precedence of `?:` sits just above assignment and below `||`, so `big = a > b ? ... : ...` needs no parentheses around the condition. It also means that the third operand extends as far as it can: `c > b ? a : b + 10` means `c > b ? a : (b + 10)`.

The third line shows the type rule. One operand is the `int` 1 and the other is the `double` 0.5, so the result is a `double` whichever branch is taken: it prints as 1 with `%g`, has size 8, and must not be passed to `%d`.

Because the result is a value, `(a > b ? a : b) = 0` does not compile: gcc says that an lvalue is required as the left operand of assignment. The last statement of `cond.c` gets the effect another way. It chooses between two addresses and stores through the chosen one, and since 3 is not greater than 8, it sets `b` to 0. [The pointer chapter](/an-introduction-to-pointers) explains `&` and `*`.

**Question.** With `int score = 85;`, what is the value of this expression?

```text
score >= 90 ? 'A' : score >= 80 ? 'B' : score >= 70 ? 'C' : 'F'
```

> [!SOLUTION] Show solution
> 1. Write $s$ for `score`. The operator groups from right to left, so the expression is a ladder:
>
>    $$
>    \begin{aligned}
>    &s \ge 90\ ?\ A :\\
>    &\quad (s \ge 80\ ?\ B :\\
>    &\quad\quad (s \ge 70\ ?\ C : F))
>    \end{aligned}
>    $$
>
> 2. The first condition, $85 \ge 90$, is false, so only the third operand is evaluated.
> 3. Inside it, $85 \ge 80$ is true, so the result is `'B'`, and the innermost conditional is never evaluated.

> [!DEEPER] Going deeper: type rules and dialects
> - The type rule causes a sign trap like those in [the conversions chapter](/type-promotion-in-c#signed-unsigned-comparison): with an `unsigned int u`, `n ? -1 : u` has type `unsigned int`, so the -1 becomes 4294967295 with a 32-bit `unsigned int`, and `(n ? -1 : u) > 0` is 1. gcc's `-Wextra` reports that an operand of `?:` changes signedness from `int` to `unsigned int`.
> - `a > b ? a : b = 5;` does not compile in C. The left operand of `=` must be a level-2 expression, so the only way to read the line is `(a > b ? a : b) = 5`, which assigns to a value. C++ has a different grammar: there the line means `a > b ? a : (b = 5)`, and a conditional whose operands are both variables of the same type can even be assigned to.
> - gcc and clang accept `x ?: y` as an extension. It means `x ? x : y` but evaluates `x` only once. It is not standard C.

<Quiz id="q7" />

## Assignment groups from right to left {#assignment-associativity}

Chained assignments are common in initialisation code, and they hide a conversion at every link. The value of an assignment expression is the value stored in its left operand, after conversion to the left operand's type, and the next assignment in the chain receives that converted value.

<details><summary>Full program</summary>

```c title="assign.c"
#include <stdio.h>

int main(void) {
    int i;
    double d, src = 7.9;

    d = i = src;
    printf("d = i = 7.9  : i = %d, d = %g\n", i, d);

    i = d = src;
    printf("i = d = 7.9  : i = %d, d = %g\n", i, d);

    int a = 2, b = 3;
    a += b *= 4;
    printf("a += b *= 4  : a = %d, b = %d\n", a, b);
    return 0;
}
```

</details>

<SeeLink src="verify/see/assign.c" label="Step through this in See" />

The program prints `i = 7, d = 7` for the first chain and `i = 7, d = 7.9` for the second. In `d = i = src` the inner assignment converts 7.9 to the `int` 7, and that 7 is what `d` receives. Reversing the chain keeps the fraction in `d`. The compound assignments group the same way: `a += b *= 4` means `a += (b *= 4)`, so `b` becomes 12 and `a` becomes $2 + 12 = 14$. [Arithmetic and Assignment](/what-handles-operations-in-c#compound-assignment) covers the conversion rules of the compound forms.

Assignment ranks below everything except the comma operator. That is why `x = a + b` needs no parentheses and why an assignment inside a larger expression almost always does, as the `r = y - x != 0` trap showed. The pattern `if ((r = compute()) != 0)` assigns and then tests, and the extra parentheses are part of the idiom. [The decisions chapter](/if-you-are-bored-with-if-then-else-just-switch#assignment-in-condition) covers the related bug of writing `=` for `==` in a condition.

<Quiz id="q8" />

## Parenthesise for the reader {#parenthesize}

You need the table to read other people's code, but your own code should not force the reader to consult it. A few rules cover nearly all real cases:

1. Parenthesise a bitwise operator that meets a comparison: `(x & MASK) == 0`.
2. Parenthesise shifts mixed with arithmetic: `(x << 2) + 1`.
3. Parenthesise `&&` inside `||`, even when the default grouping is the one you want.
4. Put an assignment used as a value in its own parentheses and compare it explicitly.
5. Prefer `if` statements to deeply nested `?:` chains.
6. Leave the well-known cases alone: `a + b * c` and `x = a + b` read best without extra brackets.
7. Parentheses cannot fix an evaluation-order problem. `(i++) + (i++)` is as undefined as `i++ + i++`; only separate statements help.

gcc's `-Wall` enables `-Wparentheses`, which enforces the first four rules, and `-Wsequence-point`, which catches the simple cases of the last one. Building with `-Wall -Wextra`, as every program in this series does, turns most of this chapter's bugs into warnings. [The preprocessor chapter](/the-c-preprocessor#function-like-macros) shows why macro bodies need parentheses everywhere.

## Exercise: parenthesise and predict {#exercise}

Each expression starts from `int a = 2, b = 3, c = 4;`. Write each one fully parenthesised and give its value. Item 6 changes `a` and `b`.

1. `a + b * c % 5`
2. `a < b == c > b`
3. `a & b | c ^ a`
4. `c > b ? a : b + 10`
5. `!a + 1`
6. `(a = b = c - 1, a + b)`

> [!SOLUTION] Show solution
> 1. `*` and `%` share level 3 and group from the left, and both rank above `+`: `a + ((b * c) % 5)`, so
>
>    $$
>    \begin{aligned}
>    2 + (12 \bmod 5) &= 2 + 2\\
>    &= 4
>    \end{aligned}
>    $$
>
> 2. Relational operators rank above equality: `(a < b) == (c > b)`. Both comparisons are true, so the value is $1 == 1$, which is 1.
> 3. `&` ranks above `^`, which ranks above `|`: `(a & b) | (c ^ a)`. In binary, $2 \mathbin{\&} 3 = 2$ and $4 \oplus 2 = 6$, so
>
>    $$
>    \begin{aligned}
>    2 \mid 6 &= 010_2 \mid 110_2\\
>    &= 110_2 = 6
>    \end{aligned}
>    $$
>
> 4. The third operand takes everything after the colon: `(c > b) ? a : (b + 10)`. Since $4 > 3$, only `a` is evaluated, and the value is 2.
> 5. `!` is unary and binds tighter than `+`: `(!a) + 1`. Since `a` is not 0, `!a` is 0 and the value is 1.
> 6. The comma operator is lowest, and assignment groups from the right: `((a = (b = (c - 1))), (a + b))`. First $b = 3$ and $a = 3$, then after the sequence point
>
>    $$
>    a + b = 3 + 3 = 6
>    $$
>
> gcc's `-Wall` asks for parentheses in items 2 and 3.

Every expression in this chapter could be read once its operators were placed in a tree. [The next chapter](/if-you-are-bored-with-if-then-else-just-switch) uses these expressions as conditions in `if`, `else` and `switch` statements.
