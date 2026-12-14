---
title: "Making Decisions: if, else, switch, and enums"
slug: "if-you-are-bored-with-if-then-else-just-switch"
date: "2023-12-26T01:23:12.062Z"
updated: "2026-12-13"
description: "How a C program chooses what to do next: if and else, else-if ladders and the dangling else, the switch statement with its fall-through rules, and enumerations that give names to the values a switch tests."
tags: [c-programming, if-else, switch-case, fall-through, enum, compiler-warnings]
series: "c-programming"
series_order: 13
teaches: [if-else, else-if-ladder, dangling-else, assignment-in-condition-bug, switch-statement, case-labels-constant-expressions, fall-through, default-placement, enum-declaration, enum-explicit-values, enum-switch-pairing, wswitch-warning]
mentions: [truth-values-in-c, short-circuit-evaluation, scanf-return-value, misleading-indentation, empty-statement, integer-promotion, integer-constant-expressions, constexpr, fallthrough-attribute, case-ranges-extension, jump-table, enum-underlying-type, typedef, bit-masks-set-clear-toggle-test, break]
prerequisites: [are-you-logical, who-wins, basic-inputoutput-channels]
merged_from: [if-you-are-bored-with-if-then-else-just-switch, lets-name-our-integer-values-enums]
---

A program that only runs its statements in order, from the first line of `main` to the last, cannot react to its input. Real programs have to reject a score of 101, print a different message for an odd number, or carry out whichever operation the user typed. C has two statements for choosing a path, `if` and `switch`, and one kind of type, the enumeration, that gives readable names to the values a program chooses between.

Along the way the chapter covers the classic mistakes: the dangling `else`, an `=` written for `==`, and a `switch` that falls from one case into the next.

**Prerequisites:** [Truth, Logic, and Bits](/are-you-logical#truth-values) for what C treats as true and for `&&` and `||`; [Who Wins?](/who-wins) for why `x & 1 == 0` groups the way it does; [Talking to the Terminal](/basic-inputoutput-channels#scanf-return) for the return value of `scanf`.

## if and else {#if-else}

The simplest decision runs a statement only when a condition holds, and the next simplest picks one of two statements. The program below reads a number and says whether it is odd or even.

```c title="parity.c"
#include <stdio.h>

int main(void) {
    int n;
    if (scanf("%d", &n) != 1) {
        printf("not a number\n");
        return 1;
    }
    if (n % 2 != 0)
        printf("%d is odd\n", n);
    else
        printf("%d is even\n", n);
    return 0;
}
```

With input 7 it prints `7 is odd`, with -7 it prints `-7 is odd`, and with 12 it prints `12 is even`. With the input `abc`, `scanf` assigns nothing and returns 0, so the first `if` prints `not a number` and `main` returns 1 before `n` is ever read. Without that check the program would go on to read an uninitialised `n`, which is undefined behaviour.

The second `if` tests `n % 2 != 0` and avoids `n % 2 == 1`. For -7 the remainder is -1, because the remainder takes the sign of the dividend, so the test `== 1` would call -7 even. [Arithmetic and Assignment](/what-handles-operations-in-c#odd-test) explains this rule.

> [!DEFINITION] The if statement
> `if (expression) statement` evaluates the expression, which must have a scalar type (an arithmetic type or a pointer type). If the value compares unequal to 0, the statement runs; otherwise it is skipped. Adding `else statement2` gives two branches: `statement` runs when the value compares unequal to 0 and `statement2` runs when it equals 0. Exactly one of the two runs.

The condition is an ordinary expression, and C asks only whether it equals zero, as [What C treats as true](/are-you-logical#truth-values) explained, so the common idiom `if (count)` means `if (count != 0)`.

### A block makes one statement out of several {#braces}

The grammar allows exactly one statement after `if (...)` and one after `else`. To run several statements you group them in braces, `{ ... }`, which form a compound statement, also called a block. The first `if` in `parity.c` needs braces because it both prints and returns.

Indentation means nothing to the compiler. Suppose `x` is -4, `count` is 0, and the code says `if (x > 0)` followed by two lines indented to the same depth, `printf("positive\n");` and `count = count + 1;`. Only the `printf` belongs to the `if`. The increment is the next statement after the `if`, so it always runs, and the program prints `count = 1`. gcc's `-Wmisleading-indentation`, enabled by `-Wall`, flags exactly this layout.

A stray semicolon causes a related bug. In `if (x == 5);` the semicolon is an empty statement, and that empty statement is all the `if` controls. A `printf("x is 5\n");` on the next line then runs for every `x`: with `x` equal to 2 the program still prints `x is 5`. gcc reports it under `-Wempty-body`, which `-Wextra` enables.

Many style guides, including the CERT C coding standard, therefore ask for braces around every controlled statement, even a single one, so that the statements an `if` controls are exactly those between its braces.

<Quiz id="q1" />

## Choosing among ranges with else if {#else-if}

Many decisions have more than two outcomes. A grade depends on which range a score falls in, and C expresses this with a chain of tests called an else-if ladder.

```c title="grade.c"
#include <stdio.h>

int main(void) {
    int score;
    if (scanf("%d", &score) != 1 || score < 0 || score > 100) {
        printf("enter a score from 0 to 100\n");
        return 1;
    }
    char grade;
    if (score >= 90)
        grade = 'A';
    else if (score >= 80)
        grade = 'B';
    else if (score >= 70)
        grade = 'C';
    else if (score >= 60)
        grade = 'D';
    else
        grade = 'F';
    printf("score %d: grade %c\n", score, grade);
    return 0;
}
```

| Input | Output |
|---|---|
| 95 | `score 95: grade A` |
| 90 | `score 90: grade A` |
| 89 | `score 89: grade B` |
| 60 | `score 60: grade D` |
| 59 | `score 59: grade F` |
| 101, -3 or `abc` | `enter a score from 0 to 100` |

C has no `elseif` keyword. Each `else if` is an `else` whose single statement happens to be another `if`, so the ladder is a set of nested `if` statements laid out flat. The tests run from the top, and the first one that is true chooses the branch; the rest are not evaluated at all.

![A flowchart of the grade ladder: score at least 90, 80, 70 and 60 tested in turn, with the path for 85 highlighted to grade B](figures/else-if-ladder.svg)

*Figure 1. For score 85 the first test fails, the second succeeds, and the last two are never evaluated.*

Because the first true test wins, each test may assume that all earlier tests failed. The branch `score >= 80` does not need to say `&& score < 90`, since a score of 90 or more never reaches it. The same reasoning makes the order of the tests part of the program's meaning. Where only a value has to be chosen, the [conditional operator](/who-wins#conditional-operator) writes the same ladder inside an expression.

The validation line relies on [short-circuit evaluation](/are-you-logical#short-circuit). When `scanf` fails, `scanf(...) != 1` is true and `||` stops there, so the uninitialised `score` is not compared with anything.

**Question.** Someone writes the ladder upside down. The tests come in the order `score >= 60`, `score >= 70`, `score >= 80` and `score >= 90`, with the grades D, C, B and A assigned in that order, and a final `else` assigns `'F'`. What grade does a score of 95 get, and which scores can ever get an A?

> [!SOLUTION] Show solution
> 1. The tests run from the top. For 95 the first test, `95 >= 60`, is true, so the program stores `'D'` and skips every other branch. Run with 95, this version prints `score 95: grade D`.
> 2. A score reaches the `score >= 70` test only if `score >= 60` was false, that is, only if the score is below 60. Such a score, call it $s$, also fails `score >= 70`:
>
>    $$
>    s < 60 \;\Rightarrow\; s < 70
>    $$
>
> 3. The same holds for the later tests, so the branches for C, B and A are unreachable. Every score from 60 to 100 gets a D, and no score gets an A.
> 4. With tests of the form "at least", list the thresholds from the highest down; with tests of the form "below", list them from the lowest up.

A range check copied from mathematics, `0 <= x <= 100`, is always true, because C groups it as `(0 <= x) <= 100`, as [Chained comparisons](/are-you-logical#chained-comparisons) showed. The correct test is `0 <= x && x <= 100`, and gcc with `-Wall` warns about the chained form.

<Quiz id="q2" />

## The dangling else {#dangling-else}

When `if` statements are nested and only one of them has an `else`, the reader has to work out which `if` that `else` belongs to. The indentation in the program below suggests one answer, and the compiler uses another.

```c title="dangling.c"
#include <stdio.h>

int main(void) {
    int a = 0, b = 1;
    if (a == 1)
        if (b == 1)
            printf("a and b are 1\n");
    else
        printf("a is not 1\n");
    printf("done\n");
    return 0;
}
```

The program prints only `done`. The `else` is indented to line up with the outer `if`, and the author evidently expected `a is not 1`, since `a` is 0.

> [!DEFINITION] Matching else with if
> An `else` belongs to the nearest preceding `if` in the same block that does not already have an `else`.

![Five lines of code with arrows from the else to the outer if, labelled what the indentation suggests, and to the inner if, labelled how C pairs it](figures/dangling-else.svg)

*Figure 2. The else pairs with the inner if, whatever the indentation says.*

By that rule the `else` pairs with `if (b == 1)`, so the whole inner `if`-`else` is the single statement that the outer `if` controls. Since `a == 1` is false, the outer `if` skips all of it. The problem is called the dangling else, and it is a genuine ambiguity in the grammar that C settles with this rule.

To attach the `else` to the outer `if`, put the inner `if` in braces, so that the statement reads `if (a == 1) { ... } else ...` with the `if (b == 1)` test and its `printf` inside the braces. The closing brace ends the inner statement, so the nearest unmatched `if` is now the outer one, and the program prints `a is not 1` and then `done`. gcc's `-Wdangling-else`, part of `-Wall`, suggests explicit braces for the original layout. Braces on every branch, as recommended above, rule the problem out.

<Quiz id="q3" />

## Assignment where a comparison was meant {#assignment-in-condition}

One mistyped character turns a comparison into an assignment, and the result still compiles. In `if (x = 5)` the condition is an assignment expression. It stores 5 in `x`, and its value is the value stored, 5, which is nonzero, so the branch always runs. With `x` starting at 3, the program prints `x is 5` and afterwards `x` really is 5. The opposite case is quieter: `if (y = 0)` stores 0, its value is 0, so the branch never runs, and `y` has been changed to 0 as a side effect.

An assignment inside a larger condition needs its own parentheses, because `=` has lower precedence than `!=`: `n = f() != 0` stores the 0 or 1 produced by the comparison, while `(n = f()) != 0` stores first and then compares. [Classic precedence traps](/who-wins#precedence-traps) works through the same case.

Compilers catch the plain mistake. When an assignment is the whole condition, gcc's `-Wparentheses` (in `-Wall`) asks for an extra pair of parentheses, and writing `if ((x = 5))` is the accepted way to tell the compiler that the assignment is deliberate.

> [!REALRUN] On a real machine
> gcc on x86-64 Linux, compiling the two conditions above (`assign.c`) and `dangling.c` from the previous section with `-Wall` and `-Wextra`. Only the warnings are shown; both programs still compile.
>
> ```text
> assign.c:5:9: warning: suggest parentheses around assignment used as truth value [-Wparentheses]
>     5 |     if (x = 5)
>       |         ^
> assign.c:10:9: warning: suggest parentheses around assignment used as truth value [-Wparentheses]
>    10 |     if (y = 0)
>       |         ^
> dangling.c:5:8: warning: suggest explicit braces to avoid ambiguous ‘else’ [-Wdangling-else]
>     5 |     if (a == 1)
>       |        ^
> ```
>
> clang reports the same two problems as "using the result of an assignment as a condition without parentheses" and "add explicit braces to avoid dangling else".

An older defence, still asked about in interviews, puts the constant on the left: `if (5 == x)`. If an `=` is dropped, `5 = x` does not compile, because the left operand of `=` must be a modifiable lvalue. These "Yoda conditions" protect only comparisons with a constant, since `if (x = y)` is legal in either order, while the warning covers every condition.

<Quiz id="q4" />

> [!SEE] Practice in See
> - [if, else, and conditions are numbers](see:lesson/if-else) steps through both branches and shows a condition as the number it is.
> - [Marks to letter grades](see:example/control/grade-letter) is an else-if ladder to step through; watch the first true test end the chain.
> - [FizzBuzz, two ways](see:example/control/fizzbuzz) compares an if ladder with a switch on the same loop.

## The switch statement {#switch}

An else-if ladder that compares one value with a list of constants, as in the tests `op == '+'` and `op == '-'` one after the other, repeats the same variable in every test. The `switch` statement names the value once. The program below is a one-line calculator: it reads an expression such as `6 * 7` and switches on the operator character.

```c title="calc.c"
#include <stdio.h>

int main(void) {
    double a, b;
    char op;
    if (scanf("%lf %c %lf", &a, &op, &b) != 3) {
        printf("usage: number op number\n");
        return 1;
    }
    switch (op) {
    case '+': printf("%g\n", a + b); break;
    case '-': printf("%g\n", a - b); break;
    case '*':
    case 'x': printf("%g\n", a * b); break;
    case '/':
        if (b == 0) {
            printf("division by zero\n");
            return 1;
        }
        printf("%g\n", a / b); break;
    default:
        printf("unknown operator %c\n", op);
        return 1;
    }
    return 0;
}
```

<SeeLink src="verify/see/calc.c" label="Step through this in See" />

| Input | Output |
|---|---|
| `6 * 7` or `6 x 7` | `42` |
| `7 / 2` | `3.5` |
| `10 - 12` | `-2` |
| `1 / 0` | `division by zero` |
| `2 ^ 3` | `unknown operator ^` |
| `two + 2` | `usage: number op number` |

The space before `%c` in the format makes `scanf` skip blanks before reading the operator, as [the newline pitfall](/basic-inputoutput-channels#newline-pitfall) explains. A character constant such as `'+'` is an integer (43 in ASCII), so characters can be compared in a `switch` like any other integer.

> [!DEFINITION] The switch statement
> In `switch (expression) statement`, the controlling expression must have an integer type; `char`, `_Bool` and enumeration types count as integer types. The integer promotions are applied to it, and each case value is converted to the promoted type. If a case value equals the controlling value, control jumps to the statement after that `case` label. Otherwise, if there is a `default` label, control jumps there. Otherwise no part of the body runs.

The body of a `switch` is one statement, almost always a block, and `case 1:` and `default:` are labels inside it. A label only marks a place to jump to. It does not start a separate block or end the code before it, so once control has jumped to a label it continues downward until something sends it elsewhere. The `break` statement does that: it leaves the innermost enclosing `switch` (or loop). A `return` also leaves, since it leaves the whole function. Two consecutive labels, as in `case '*': case 'x':`, are two names for the same place.

### Case labels are integer constant expressions {#case-labels}

The compiler must know every case value at compile time, both to check that no two are equal and to build an efficient search. The C standard therefore requires each case value to be an integer constant expression: an integer expression the compiler can evaluate, built from integer and character constants, enumeration constants, `sizeof` and casts, combined with operators.

- `case 3:`, `case 'q':`, `case 2 * 8 + 1:` and `case LIMIT:` after `#define LIMIT 2` are all valid.
- Two labels with the same value are an error even when they are written differently. With `case 2:` and `case LIMIT:` in the same switch, gcc reports a duplicate case value.
- A `switch` on a `double` or a string does not compile; gcc reports that the switch quantity is not an integer. For strings you compare with `strcmp` in an else-if ladder, as the [string library chapter](/string-functions-and-text-processing#comparing) shows.
- A variable cannot be a case value, and in C that includes a `const` variable. After `const int k = 3;`, the label `case k:` is rejected by gcc because the label does not reduce to an integer constant. A `const` object is a read-only variable, and C does not count its value as a constant expression. clang accepts `case k:` as an extension and C++ allows it, which surprises many programmers. C23 adds `constexpr int k = 3;`, which does make `k` usable in a case label.
- Ranges such as `case 1 ... 5:` are a GNU extension that gcc and clang accept. With `-Wpedantic`, gcc warns that ISO C does not support range expressions "before C2Y", the working name of the next revision of the standard.

**Interview question.** `unsigned u = 4294967295u;` (the largest 32-bit `unsigned`) is the controlling expression of a `switch` that has `case -1:` and a `default`. Which branch runs?

> [!SOLUTION] Show solution
> 1. The controlling expression has type `unsigned int`. Integer promotion leaves it unchanged, so its promoted type is `unsigned int`.
> 2. The case value -1 is converted to that type. Conversion to an unsigned type wraps modulo $2^{32}$:
>
>    $$
>    \begin{aligned}
>    -1 &\mapsto -1 + 2^{32}\\
>    &= 4294967295
>    \end{aligned}
>    $$
>
> 3. The converted label equals `u`, so `case -1:` runs. The program prints `matched case -1`. The same conversion is behind the [signed and unsigned comparison trap](/type-promotion-in-c#signed-unsigned-comparison).

<Quiz id="q5" />

### Fall-through and break {#fall-through}

Because the cases are labels in one block, a case without a `break` continues into the code of the next case. This is called fall-through. The program below leaves out every `break` on purpose, and marks each place with a comment.

```c title="fallthrough.c"
#include <stdio.h>

int main(void) {
    int choice;
    if (scanf("%d", &choice) != 1)
        return 1;
    switch (choice) {
    case 1:
        printf("option 1\n");
        /* fall through */
    case 2:
        printf("option 2\n");
        /* fall through */
    case 3:
        printf("option 3\n");
        /* fall through */
    default:
        printf("default\n");
    }
    return 0;
}
```

<SeeLink src="verify/see/fallthrough.c" label="Step through this in See" />

With input 2 the program prints `option 2`, `option 3` and `default`. With 1 it prints all four lines, with 3 the last two, and with 4 only `default`.

![The switch jumps to case 2, then runs the rows for case 2, case 3 and default in order](figures/switch-fall-through.svg)

*Figure 3. With choice 2, control enters at case 2 and runs every later row until the end of the switch.*

The `default` line runs for input 1, 2 and 3 even though one of the cases matched. That is the point to remember: `default` is reached either by a jump when no case matches, or by falling into it from the code above.

Accidental fall-through is a classic bug, so gcc's `-Wimplicit-fallthrough`, enabled by `-Wextra`, warns wherever one case's statements run into the next label. It stays quiet in three situations:

- two labels are adjacent with no statement between them, as in `case '*': case 'x':` in `calc.c`;
- a comment such as `/* fall through */` stands just before the next label, which is how `fallthrough.c` compiles without warnings;
- in C23, the statement `[[fallthrough]];` stands just before the next label. Unlike a comment, this attribute is part of the language. gcc also accepts it in C17 mode, warning only under `-Wpedantic`.

Deliberate fall-through suits cases that share a tail of code. Otherwise every case should end in `break` or `return`, including the last one, so that a case added below it later does not inherit a fall-through.

<Quiz id="q6" />

### Where default can go {#default-placement}

A `switch` may have at most one `default` label, and it can stand anywhere in the body. Its position does not change when it is chosen, only what runs after it. Putting it last is the convention; interviewers use other positions to test the jump model.

**Question.** What does the program below print for the inputs 1, 2 and 5?

<details><summary>Full program</summary>

```c title="default_middle.c"
#include <stdio.h>

int main(void) {
    int n;
    if (scanf("%d", &n) != 1)
        return 1;
    switch (n) {
    default:
        printf("other\n");
        /* fall through */
    case 1:
        printf("one\n");
        break;
    case 2:
        printf("two\n");
    }
    return 0;
}
```

<SeeLink src="verify/see/default_middle.c" label="Step through this in See" />

</details>

> [!SOLUTION] Show solution
> 1. For `n` equal to 1, the label `case 1:` matches, so control jumps past `default` to it, prints `one`, and the `break` leaves the switch. The `default` code above it does not run.
> 2. For `n` equal to 2, control jumps to `case 2:` and prints `two`. That is the last statement in the block, so the switch ends there without a `break`.
> 3. For `n` equal to 5, no case matches, so control jumps to `default`. It prints `other`, falls through into `case 1:`, prints `one`, and leaves at the `break`.
> 4. The output is `one` for 1, `two` for 2, and `other` followed by `one` for 5.

> [!DEEPER] Going deeper: code inside a switch body that is never reached
> - A statement placed in the switch body before the first label, such as a call to `printf`, can be reached only by falling into it from above, and nothing is above it, so it never runs. gcc warns that the statement will never be executed (`-Wswitch-unreachable`, on by default).
> - A declaration in that position, such as `int y = 10;`, does create `y` with a scope covering the rest of the block, but the jump to `case 1:` skips the initialiser. Reading `y` afterwards reads an uninitialised variable, which is undefined behaviour; gcc warns that `y` is used uninitialised.
> - Before C23 a label had to be followed by a statement, and a declaration is not a statement, so `case 1: int y = 10;` was invalid. C23 allows it. Current gcc accepts it silently in C17 mode and warns only with `-Wpedantic`; clang warns that it is a C23 extension. The portable fix is a block, `case 1: { int y = 10; ... break; }`, which also limits `y` to that case.
> - `break` leaves the innermost `switch` or loop. A `break` inside a `switch` that sits inside a loop leaves only the switch; [Loops](/loops-in-c#break-continue) shows how `continue` behaves in the same situation.

### switch or an else-if ladder {#switch-vs-if}

A `switch` fits when one integer value is compared with several constants: the value is written once, the compiler rejects duplicate labels, and with an enumeration it can report missing ones, as [Switching on an enum](#enum-switch) shows. An else-if ladder handles everything else: ranges such as `score >= 90`, floating-point values, strings, and conditions on different variables. A ladder of ranges can sometimes become a switch by first computing a small integer, which is the exercise at the end of this chapter.

> [!DEEPER] Going deeper: jump tables and comparison trees
> Because all case values are known at compile time, the compiler chooses how to find the match. For dense values 0 to 6, gcc at `-O2` on x86-64 makes one range check and then jumps through a table of seven entries indexed by the value, so every case costs the same. When each case only produces a constant, gcc can replace the jumps with a table of the results. For sparse values 1, 100, 10000 and 1000000 a table would be mostly empty, so gcc emits a binary search, a tree of comparisons that starts at 10000. A compiler may optimise a ladder of equality tests on one variable in the same ways, so the choice between the forms can be made for readability.

> [!SEE] Practice in See
> - [switch and fall-through](see:lesson/switch-fallthrough) follows the jump to a label and the run into the next one.
> - [Days in a month with fall-through](see:example/control/days-in-month) uses fall-through on purpose, so watch which labels share a tail.
> - [Shipping costs that fall through](see:example/bugs/switch-fallthrough) has a missing `break` for See to expose.

## Enumerations: names for integer values {#enums}

A program that switches on days of the week as `case 0:` to `case 6:` forces every reader to remember which number is Wednesday. An enumeration declares a set of named integer constants and a type for variables that hold them, so the code can say `WED`.

```c title="enums.c"
#include <stdio.h>

enum day { SUN, MON, TUE, WED, THU, FRI, SAT, DAY_COUNT };
enum month { JAN = 1, FEB, MAR, APR };
enum status { OK = 200, NOT_FOUND = 404, SERVER_ERROR = 500 };
enum perm { PERM_EXEC = 1, PERM_WRITE = 2, PERM_READ = 4 };

int main(void) {
    enum day today = WED;
    printf("today = %d, DAY_COUNT = %d\n", (int)today, DAY_COUNT);
    printf("MAR = %d, NOT_FOUND = %d\n", MAR, NOT_FOUND);
    int p = PERM_READ | PERM_WRITE;
    printf("rw = %d, exec allowed: %d\n", p, (p & PERM_EXEC) != 0);
    printf("sizeof(enum day) = %zu, sizeof WED = %zu\n",
           sizeof(enum day), sizeof WED);
    return 0;
}
```

The program prints `today = 3, DAY_COUNT = 7`, then `MAR = 3, NOT_FOUND = 404`, then `rw = 6, exec allowed: 0`. On x86-64 Linux the last line reports that both `enum day` and the constant `WED` take 4 bytes, the size of an `int`.

The declaration `enum day { ... };` introduces the tag `day`, so `enum day` is a type, and the names inside the braces are enumeration constants. A variable is declared as `enum day today;`, with the keyword `enum` each time. A `typedef` can shorten this to a single name, as in `typedef enum { RED, GREEN, BLUE } color;`, which [Naming types with typedef](/you-need-structures#typedef) covers.

### Values of the enumeration constants {#enum-values}

> [!DEFINITION] Enumeration constant values
> If the first constant has no explicit value, it is 0. A constant written `NAME = expr` gets the value of `expr`, which must be an integer constant expression representable as an `int`. Every other constant gets the value of the one before it plus 1. Values may repeat and may be negative. Each enumeration constant has type `int`.

![enum level with LOW 0, MEDIUM 1, HIGH 10 and MAX 11, and those four values marked on a number line from 0 to 12](figures/enum-values.svg)

*Figure 4. Unnamed constants count up from the last value; an explicit value restarts the count.*

These rules give `enums.c` its output. `WED` is 3, because counting starts at 0. `DAY_COUNT` is 7, so when the values run from 0 without gaps, a final constant counts the others. `enum month` starts at `JAN = 1` so that each month has its usual number and `MAR` is 3; the list is still consecutive. Truly non-sequential values are given one by one, like the HTTP status codes 200, 404 and 500 in `enum status`.

Powers of two make a set of bit flags. `PERM_READ | PERM_WRITE` is 6, which is not itself an enumeration constant, and `p & PERM_EXEC` tests one bit, exactly as with the masks in [Truth, Logic, and Bits](/are-you-logical#bit-masks). Because a combination like 6 has no name of its own, flag sets are usually stored in a plain `int` or `unsigned`.

Compared with `#define`, enumeration constants obey C's scope rules, a debugger such as gdb shows an enumeration variable by name, and the compiler can check a switch over them. Like macros, and unlike a `const int`, they are integer constant expressions, so they work in case labels; [the preprocessor chapter](/the-c-preprocessor#macros-vs-alternatives) compares the options. They share one namespace with variables and functions, so two enumerations in the same scope cannot both contain `RED`, which is why C code often prefixes the names, as in `PERM_READ`.

> [!DEEPER] Going deeper: what type is an enum?
> - Each enumeration constant has type `int`, but the enumerated type itself is compatible with `char` or with some signed or unsigned integer type chosen by the implementation, as long as it can hold every constant. gcc uses `unsigned int` when no constant is negative and `int` otherwise. So with `enum day d = -1;`, gcc stores 4294967295 and `d < 0` is 0 (false), while for `enum temp { COLD = -10, HOT = 40 }` a variable set to -1 compares less than 0. `SUN - 1 < 0` is true either way, because `SUN` itself is an `int`. That is why `enums.c` prints `today` as `(int)today`.
> - C does not check that an enumeration variable holds one of its constants. `enum day weird = 42;` compiles without a warning under `-Wall -Wextra` and stores 42. C++ rejects this without a cast; C accepts it.
> - C23 lets you fix the underlying type, as in `enum small : unsigned char { A, B };`. It also allows, when no type is fixed, constants whose values do not fit in an `int`; if any value does not fit, every constant of that enumeration has the enumerated type instead of `int`.
> - There is no built-in way to print the name of a constant. Programs use a `switch` that returns a string for each value, or an array of strings indexed by the value, as in [Arrays](/introduction-to-arrays#initialization).

**Question.** What are the values of `A` to `F` in `enum e { A, B = 5, C, D = 2, E, F = C };`?

> [!SOLUTION] Show solution
> 1. `A` is the first constant and has no value, so it is 0.
> 2. `B` is given as 5. `C` follows it with no value, so $C = 5 + 1 = 6$.
> 3. `D` is given as 2, which is smaller than earlier values; the count simply restarts. `E` follows it, so $E = 2 + 1 = 3$.
> 4. `F = C` uses an earlier constant, which is an integer constant expression, so $F = 6$. `C` and `F` share a value, which is allowed.
> 5. Collected in order:
>
>    $$
>    \begin{aligned}
>    A, B, C &= 0, 5, 6\\
>    D, E, F &= 2, 3, 6
>    \end{aligned}
>    $$
>
>    A program that prints them shows `0 5 6 2 3 6`.

<Quiz id="q7" />

## Switching on an enum {#enum-switch}

An enumeration lists every value a variable is supposed to hold, and a `switch` handles values one by one, so the compiler can compare the two lists. The program below reads a day number, checks it, converts it to `enum day` and classifies the day.

```c title="weekday.c"
#include <stdio.h>

enum day { SUN, MON, TUE, WED, THU, FRI, SAT };

int main(void) {
    int n;
    if (scanf("%d", &n) != 1 || n < SUN || n > SAT) {
        printf("enter a day number from 0 to 6\n");
        return 1;
    }
    enum day d = n;
    switch (d) {
    case SAT:
    case SUN:
        printf("weekend\n");
        break;
    case MON: case TUE: case WED: case THU: case FRI:
        printf("weekday\n");
        break;
    }
    return 0;
}
```

Input 0 and input 6 print `weekend`, input 3 prints `weekday`, and input 7 or `x` prints the request for a day number. The range check uses the constants `SUN` and `SAT` themselves, so it stays correct if the numbering changes.

The switch has no `default`, and that is deliberate. When the controlling expression has an enumeration type and there is no `default` label, gcc's `-Wswitch`, enabled by `-Wall`, warns about every constant of the enumeration that has no `case`. It also warns about a case value that is not one of the constants. If someone later adds a value to the enumeration, every switch over it that lacks the new case produces a warning, so the compiler finds the places to update.

> [!REALRUN] On a real machine
> A careless version of `weekday.c` drops `case FRI:` and the `break` after the weekend message. gcc on x86-64 Linux, with `-Wall` and `-Wextra`, reports both mistakes:
>
> ```text
> weekday_missing.c:12:5: warning: enumeration value ‘FRI’ not handled in switch [-Wswitch]
>    12 |     switch (d) {
>       |     ^~~~~~
> weekday_missing.c:15:9: warning: this statement may fall through [-Wimplicit-fallthrough=]
>    15 |         printf("weekend\n");
>       |         ^~~~~~~~~~~~~~~~~~~
> ```
>
> Run anyway, the program prints nothing at all for input 5 (Friday), because no label matches and there is no `default`. For input 0 it prints `weekend` and then `weekday`.

Adding `default:` to an enumeration switch silences `-Wswitch`, because the compiler assumes that the `default` handles the missing constants. That suits a switch where most values share one behaviour. When every value deserves its own decision, leave `default` out and reject out-of-range values separately, as `weekday.c` does before the conversion. gcc has two related options that are not part of `-Wall` or `-Wextra`: `-Wswitch-enum` warns about missing constants even when a `default` exists, and `-Wswitch-default` warns about any switch without a `default`.

<Quiz id="q8" />

> [!SEE] Practice in See
> - [Enums and bit-fields](see:lesson/enums-bitfields) shows the integer value behind each name.
> - [A traffic light state machine with enum](see:example/structs/traffic-light) switches on an enum; watch the state change from one pass to the next.
> - [A vending machine menu driven by enums](see:example/structs/vending-menu) pairs each enum constant with a case.

## Exercise: a grade calculator with switch {#exercise-grade-switch}

`grade.c` decided the grade with an else-if ladder over ranges, and a `switch` cannot test ranges. Rewrite the decision as a `switch` that gives the same grades for every score from 0 to 100: 90 and above is A, 80 to 89 is B, 70 to 79 is C, 60 to 69 is D, and below 60 is F.

> [!SOLUTION] Show solution
> 1. Each grade band covers ten scores that share a tens digit, and integer division by 10 extracts it, because it truncates toward zero:
>
>    $$
>    \begin{aligned}
>    95 / 10 &= 9\\
>    89 / 10 &= 8\\
>    59 / 10 &= 5
>    \end{aligned}
>    $$
>
> 2. Switch on `score / 10`. The values 9 and 10 (a score of 100) both mean A, so they share code through two adjacent labels. The values 8, 7 and 6 each get one case, and `default` covers 0 to 5, the F band.
> 3. The validation from `grade.c` stays in front, so `default` never sees a negative score or one above 100.
>
> ```c title="grade_switch.c"
> #include <stdio.h>
>
> int main(void) {
>     int score;
>     if (scanf("%d", &score) != 1 || score < 0 || score > 100) {
>         printf("enter a score from 0 to 100\n");
>         return 1;
>     }
>     char grade;
>     switch (score / 10) {
>     case 10:
>     case 9:  grade = 'A'; break;
>     case 8:  grade = 'B'; break;
>     case 7:  grade = 'C'; break;
>     case 6:  grade = 'D'; break;
>     default: grade = 'F'; break;
>     }
>     printf("score %d: grade %c\n", score, grade);
>     return 0;
> }
> ```
>
> 4. Run with 100, 95, 89, 72, 60 and 59, the program prints grades A, A, B, C, D and F, the same as `grade.c`. The trick works only because every boundary is a multiple of 10; a scale with a boundary at 85 needs the ladder.

Each program in this chapter makes one decision and stops. A calculator that keeps asking for the next expression, or an [input check that asks again](/loops-in-c#input-validation) after a bad answer, needs the decision inside a loop, which is where [Loops](/loops-in-c) begins.
