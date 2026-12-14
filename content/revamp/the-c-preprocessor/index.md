---
title: "The C Preprocessor: #include, #define, Macros, Conditional Compilation, #error, and #pragma"
slug: "the-c-preprocessor"
date: "2026-12-13"
updated: "2026-12-13"
description: "Before the compiler reads your program, the preprocessor rewrites it as text: it copies in headers, expands macros and keeps or drops blocks of code. This chapter shows what it produces, where macros go wrong, and how to control a build from the command line."
tags: [c-programming, preprocessor, macros, define, conditional-compilation, ifdef, pragma, error-directive, gcc]
series: "c-programming"
series_order: 20
teaches: [preprocessing-phase, gcc-preprocess-output, include-search-paths, object-like-macros, function-like-macros, macro-parenthesization, double-evaluation-pitfall, macros-vs-const-vs-inline, stringize-token-paste, ifdef-ifndef-if-defined, command-line-macro-definitions, undef, error-directive, pragma-gcc-diagnostic]
mentions: [linemarkers, predefined-macros, variadic-macros, do-while-zero, static-inline-functions, enum-constants, integer-constant-expressions, assert-and-ndebug, static-assert, warning-directive, pragma-once, include-guards, pragma-pack, pragma-operator, line-directive, unsequenced-modification-ub]
prerequisites: [compile-time-versus-run-time, who-wins, how-do-functions-work-in-c, global-variables-are-one-of-a-kind]
merged_from: [define-should-be-used-more-often, how-does-preprocessed-code-look, pros-use-conditional-compilation, tell-them-if-you-cannot-compile-error, pragmas-are-all-about-hints]
---

Every line of C that starts with `#` is an instruction to a program that runs before the compiler proper: the preprocessor. It copies header files into your source, replaces macro names with their definitions, and decides which blocks of code the compiler will see at all. It works on the text of the program and knows nothing about types, variables or functions, which explains both its usefulness and its classic traps.

This chapter shows what the preprocessor produces, how `#define` macros expand and where they go wrong, how to build different versions of one program from the command line, and how `#error` and `#pragma` talk to the compiler.

**Prerequisites:** [Compile Time vs Run Time](/compile-time-versus-run-time#pipeline) for the stages of a gcc build; [Who Wins?](/who-wins) for precedence and unsequenced modifications; [Functions and the Call Stack](/how-do-functions-work-in-c) for function calls; [Globals, extern, and static](/global-variables-are-one-of-a-kind) for `static` functions.

## What the preprocessor does {#preprocessing-phase}

When you run `gcc circle.c`, the first stage reads the file as a sequence of characters and produces a new stream of C text called a translation unit. Only that output goes on to be parsed and compiled. Knowing exactly what happens in this stage lets you predict what your macros turn into, which is where most preprocessor bugs hide.

The C standard describes the work in a fixed order:

1. A backslash at the very end of a line joins that line to the next one. This lets a long macro definition span several lines.
2. The text is split into preprocessing tokens: identifiers, numbers, string and character literals, and punctuators such as `+` and `(`. Each comment is replaced by a single space.
3. Directives are executed and macros are expanded. A directive is a line whose first token is `#`. An `#include` directive is replaced by the contents of the named file, which then goes through steps 1 to 3 itself.

![circle.c and stdio.h flow into the preprocessor, which produces a translation unit for the compiler](figures/preprocess-pipeline.svg)

*Figure 1. The preprocessor turns a source file and its headers into one translation unit of plain C.*

Because comments disappear in step 2, before any directive runs, the preprocessor never mistakes `#define` inside a comment for a directive. And because it works on tokens, it will not replace `PI` inside the identifier `PIE` or inside the string literal `"PI"`.

### Reading the preprocessed output {#gcc-e}

The `-E` option tells gcc to stop after preprocessing and print the translation unit. It is the most useful tool for debugging a macro, because it shows exactly what the compiler receives. Here is a small program to try it on.

```c title="circle.c"
#include <stdio.h>

#define PI 3.14159
#define SQUARE(x) ((x) * (x))

int main(void) {
    double radius = 5.0;
    /* the compiler never sees this comment */
    double area = PI * SQUARE(radius);
    printf("area = %f\n", area);
    return 0;
}
```

The program prints `area = 78.539750`, which is $3.14159 \times 25$. The end of the output of `gcc -E circle.c` is the function `main`, rewritten:

```text output-of="circle-tail"
int main(void) {
    double radius = 5.0;

    double area = 3.14159 * ((radius) * (radius));
    printf("area = %f\n", area);
    return 0;
}
```

Three things changed. The comment became blank space. `PI` became the token `3.14159` and `SQUARE(radius)` became `((radius) * (radius))`; the preprocessor substituted text and computed nothing, so the multiplication still happens when the program runs. The two `#define` lines and the `#include` line are gone, because a directive is consumed when it is executed.

Above `main` sits the whole of `<stdio.h>`, with the files it includes in turn, as plain declarations such as `int printf(const char *, ...);`. A header supplies declarations; the code of `printf` is added later, by the linker. Lines that begin with `#` and a number, such as `# 1 "circle.c"`, are linemarkers: they record which file and line each part of the output came from, so that error messages can name the right place. The option `-P` leaves them out, and `-C` keeps the comments.

To keep the output, write `gcc -E circle.c -o circle.i`; `.i` is the conventional suffix for a preprocessed C file.

> [!REALRUN] On a real machine
> gcc 15 on x86-64 Linux. The 12-line `circle.c` turns into 569 lines of preprocessed output, 113 of them linemarkers, because `#include <stdio.h>` leads to 31 header inclusions, counting `stdio.h` itself and repeats. The first lines show the linemarkers, and a search finds the declaration of `printf` on line 378.
>
> ```text
> $ gcc -std=c17 -E circle.c | head -7
> # 0 "circle.c"
> # 0 "<built-in>"
> # 0 "<command-line>"
> # 1 "/usr/include/stdc-predef.h" 1 3 4
> # 0 "<command-line>" 2
> # 1 "circle.c"
> # 1 "/usr/include/stdio.h" 1 3 4
> $ gcc -std=c17 -E circle.c | grep -n "printf (" | head -3
> 372:extern int fprintf (FILE *__restrict __stream,
> 378:extern int printf (const char *__restrict __format, ...);
> 380:extern int sprintf (char *__restrict __s,
> ```
>
> After the file name, flag 1 means "entering this file", 2 means "returning to it", and 3 marks a system header.

<Quiz id="q1" />

## #include copies a file into the translation unit {#include}

The directive `#include "file"` or `#include <file>` is replaced by the entire contents of that file; nothing is compiled separately and no library is linked. The two spellings differ only in where the preprocessor looks.

- `#include <stdio.h>` searches a list of system directories. On a typical Linux machine this list includes `/usr/local/include` and `/usr/include`, and `gcc -v -E -x c /dev/null` prints the full list.
- `#include "config.h"` first searches the directory that contains the file with the `#include` line, and then the same list as the angle-bracket form.

The option `-I dir` adds a directory to the front of the angle-bracket list, which is how a project tells gcc where its headers live.

The quoted form starts in the including file's directory, which need not be the directory you run gcc from. Suppose a project has `config.h` at the top and another `config.h` next to `src/main.c`, and `main.c` contains `#include "config.h"`. Running `gcc src/main.c` from the top directory uses `src/config.h`, and so does `gcc -I. src/main.c`, because the including file's own directory is searched before any `-I` directory. With `#include <config.h>`, the plain command fails because neither directory is in the system list, and `-I.` selects the top-level copy.

Splitting a program into headers and source files, and stopping a header from being pasted in twice, is the subject of [Multi-File Programs](/my-c-file-is-too-big-multifile-source-compilation#header-and-source).

<Quiz id="q2" />

## Object-like macros {#object-like-macros}

A program that writes the number 100 in a dozen places is hard to change and hard to read. Giving the number a name with `#define` solves both problems.

> [!DEFINITION] Object-like macro
> The directive `#define NAME replacement` defines `NAME` as a macro. From that line to the end of the translation unit, or to an `#undef NAME`, every later token `NAME` is replaced by the token sequence `replacement`, which may be empty. The replacement is then scanned again for further macro names.

After `#define SIZE 10`, the declaration `int table[SIZE];` reaches the compiler as `int table[10];`. Several consequences follow from the fact that the replacement is text:

- The replacement is everything after the name, so `#define SIZE 10;` makes `int table[SIZE];` read `int table[10;];`, a syntax error reported at the place where `SIZE` is used. A `#define` line takes no `=` and no semicolon.
- A macro ignores C's scopes. A `#define` written inside a function stays in force for the rest of the file, including later functions. Capital letters for macro names warn the reader that a substitution happens.
- Defining a macro again with a different replacement breaks a rule of the C standard, which requires a diagnostic. gcc and clang issue a warning that the macro was redefined and then use the new value. An identical redefinition is allowed, which is what lets two headers both define the same constant.

> [!DEEPER] Going deeper: rescanning and self-reference
> Because the result is rescanned at the point of use, `#define TWO_SIZES (2 * SIZE)` may appear before `SIZE` is defined. A macro name that appears inside its own expansion is not replaced a second time, so expansion always terminates. With `int count = 2;` declared first and then `#define count (count + 1)`, the expression `count` becomes `(count + 1)`, which reads the variable and gives 3.

## Function-like macros {#function-like-macros}

A macro can take parameters. `#define SQUARE(x) ((x) * (x))` defines a function-like macro: `SQUARE(radius)` becomes the replacement list with every `x` replaced by the argument's tokens. The parenthesis must follow the macro name with no space between them: `#define SQUARE (x) ((x) * (x))` defines an object-like macro whose replacement begins with `(x)`, and the first use fails with an error about an undeclared `x`.

Commas separate arguments, except inside parentheses: `SQUARE(f(a, b))` has one argument, but `ID({1, 2})` has two, because braces do not protect a comma.

The parentheses in that definition protect the expression. The program below compares two macros written without them against the same macros written with them.

```c title="parens.c"
#include <stdio.h>

#define SQUARE_BAD(x) x * x
#define SQUARE(x) ((x) * (x))
#define DOUBLE_BAD(x) (x) + (x)
#define DOUBLE(x) ((x) + (x))

int main(void) {
    printf("SQUARE_BAD(1 + 2)  = %d\n", SQUARE_BAD(1 + 2));
    printf("SQUARE(1 + 2)      = %d\n", SQUARE(1 + 2));
    printf("10 * DOUBLE_BAD(3) = %d\n", 10 * DOUBLE_BAD(3));
    printf("10 * DOUBLE(3)     = %d\n", 10 * DOUBLE(3));
    return 0;
}
```

<SeeLink src="verify/see/parens.c" label="Step through this in See" />

It prints 5, 9, 33 and 60. Running `gcc -E` shows why: `SQUARE_BAD(1 + 2)` becomes `1 + 2 * 1 + 2`, and `10 * DOUBLE_BAD(3)` becomes `10 * (3) + (3)`. Precedence is applied by the compiler, after substitution, to whatever tokens end up next to each other.

![SQUARE_BAD(1 + 2) becomes 1 + 2 * 1 + 2, which is 5; SQUARE(1 + 2) becomes ((1 + 2) * (1 + 2)), which is 9](figures/square-expansion.svg)

*Figure 2. Without parentheses, the multiplication inside the macro captures the 2 and the 1 from the neighbouring arguments.*

Two rules prevent both failures:

1. Put parentheses around every use of a parameter in the replacement, so that an argument such as `1 + 2` stays one operand.
2. Put parentheses around the whole replacement, so that an operator next to the call, such as the `10 *`, cannot take part of it.

**Question.** A header defines `#define SQUARE(x) (x) * (x)`, which follows rule 1 but not rule 2. What is the value of `100 / SQUARE(5)`?

> [!SOLUTION] Show solution
> 1. Substitute the argument for each `x`. The expression the compiler sees is `100 / (5) * (5)`.
> 2. `/` and `*` have the same precedence and group from left to right, so the division happens first:
>
>    $$
>    \begin{aligned}
>    100 / 5 \times 5 &= 20 \times 5\\
>    &= 100
>    \end{aligned}
>    $$
>
> 3. The intended value is $100 / 25 = 4$, which `((x) * (x))` gives. Compiling both forms confirms it: the first prints 100 and the second prints 4.

<Quiz id="q3" />

### Arguments evaluated twice {#double-evaluation}

A function evaluates each argument exactly once, before the call. A macro pastes the argument's text wherever the parameter appears, so an argument used twice in the replacement is evaluated twice. That is harmless for `radius` and wrong for anything with a side effect.

```c title="twice.c"
#include <stdio.h>

#define MAX(a, b) ((a) > (b) ? (a) : (b))

static int calls = 0;

static int next_value(void) {
    calls++;
    return 10 * calls;
}

static inline int max_int(int a, int b) {
    return a > b ? a : b;
}

int main(void) {
    int m = MAX(next_value(), 5);
    printf("MAX:     m = %d, calls = %d\n", m, calls);
    calls = 0;
    m = max_int(next_value(), 5);
    printf("max_int: m = %d, calls = %d\n", m, calls);
    return 0;
}
```

<SeeLink src="verify/see/twice.c" label="Step through this in See" />

The program prints `m = 20, calls = 2` for the macro and `m = 10, calls = 1` for the function. The macro line expands to a conditional expression with the condition `(next_value()) > (5)`, the true branch `(next_value())` and the false branch `(5)`, all inside one more pair of parentheses. The first call returns 10, which is greater than 5, so the conditional operator evaluates its second operand, which calls `next_value` again and returns 20. The macro returned a value that neither argument had when the call began.

With an increment the result is worse. `SQUARE(i++)` expands to `((i++) * (i++))`, which modifies `i` twice with nothing ordering the two modifications. As [Who Wins?](/who-wins#unsequenced-ub) explains, that is undefined behaviour, so the program may print anything. gcc's `-Wall` warns that the operation on `i` may be undefined (`-Wsequence-point`), and clang warns about multiple unsequenced modifications. `MAX(n++, 5)` is defined, because the conditional operator orders the evaluation of its condition before the chosen operand, but it still increments `n` once or twice depending on the comparison.

> [!SEE] Practice in See
> - [#define and macro arguments](see:lesson/macros) follows a call through its expansion, so you can watch where the parentheses go.
> - [Macros versus functions with side effects](see:example/preproc/macro-vs-function) shows the argument evaluated twice.
> - [A square macro without parentheses](see:example/bugs/macro-precedence) has the wrong result for you to explain.

<Quiz id="q4" />

## Macros, enum constants, const and inline functions {#macros-vs-alternatives}

Macros were once the only way to name a constant or to avoid the cost of a function call. C now has tools that keep the benefit without the traps, and interviewers expect you to know when each fits.

A `static inline` function, such as `max_int` in `twice.c`, is a real function: its parameters have types, the arguments are converted and evaluated once, it obeys scope, and a debugger can step into it. The keyword `inline` invites the compiler to substitute the body at the call site, which an optimising compiler usually does for a small `static` function anyway. Making it `static` gives it internal linkage, as in [Globals, extern, and static](/global-variables-are-one-of-a-kind#internal-linkage), so a header can define it without clashing across files.

For constants, the choice is more subtle, because some places in C require an integer constant expression: the size of an array at file scope, a `case` label, a bit-field width.

| Way to name 10 | Has a type | Has an address | Integer constant expression |
|---|---|---|---|
| `#define N 10` | after substitution, the literal's | no | yes |
| `enum { N = 10 };` | `int` | no | yes |
| `const int N = 10;` | `const int` | yes | no |

A `const int` is a read-only variable. With `const int N = 3;` at file scope, gcc rejects `int table[N];` as a variably modified array at file scope and rejects `case N:` ([case labels](/if-you-are-bored-with-if-then-else-just-switch#case-labels) need an integer constant expression), while clang accepts both as an extension, so such code is not portable. Inside a function, `int a[N];` compiles as a [variable-length array](/introduction-to-arrays#vla). An `enum` constant works in every one of these places and has a real name that the debugger knows, which makes it a good default for integer constants; [Making Decisions](/if-you-are-bored-with-if-then-else-just-switch#enums) introduces enums. A macro remains the tool for non-integer constants such as `PI`, for code that the preprocessor itself must test, and for the jobs in the rest of this chapter.

> [!DEEPER] Going deeper: inline without static
> A plain `inline int square(int x) { ... }`, without `static` or `extern`, is only an inline definition. If the compiler decides not to inline a call, for example with optimisation off, it emits a call to an external `square` that no file defines, and the link fails with an undefined reference. Writing `static inline` avoids the problem. A related trick: a function-like macro name not followed by `(` is not expanded, so if `max` is both a macro and a function, `(max)(3, 4)` calls the function.

<Quiz id="q5" />

## Turning arguments into strings and new names {#stringize-paste}

Two operators work only inside a macro's replacement list. `#x` turns the argument for parameter `x` into a string literal, and `a##b` glues two tokens into one. They let a macro print an expression next to its value, or build names from a common stem.

```c title="strings.c"
#include <stdio.h>

#define STR(x) #x
#define XSTR(x) STR(x)
#define CAT(a, b) a##b
#define LIMIT 100

int main(void) {
    int value1 = 7;
    puts(STR(LIMIT));
    puts(XSTR(LIMIT));
    puts(STR(a  +   b));
    printf("%d\n", CAT(value, 1));
    printf("%s:%d in %s\n", __FILE__, __LINE__, __func__);
    return 0;
}
```

The output is shown below.

<details><summary>Output of strings.c</summary>

```text output-of="strings"
LIMIT
100
a + b
7
strings.c:14 in main
```

</details>

`STR(a  +   b)` gives `"a + b"`: stringizing keeps the argument's tokens, collapses the white space between them to single spaces, and adds a backslash before any `"` or `\` inside a string or character literal in the argument. `CAT(value, 1)` produces the single identifier `value1`, which names the variable.

The first two lines need a closer look. An argument is normally macro-expanded before it is substituted, but there is one exception: when the parameter appears next to `#` or `##`, the argument is used exactly as written. So `STR(LIMIT)` gives `"LIMIT"`. `XSTR` adds a second level: its parameter is not next to `#`, so `LIMIT` is expanded to `100` first, and `STR(100)` then gives `"100"`.

![STR(LIMIT) goes straight to "LIMIT"; XSTR(LIMIT) first becomes STR(100) and then "100"](figures/stringize-two-levels.svg)

*Figure 3. One level of macro stringizes the argument as written; two levels stringize its expansion.*

The last line uses predefined names. `__FILE__` expands to the file name as it was given to the compiler (`gcc c/strings.c` would print `c/strings.c`), and `__LINE__` to the current line number. `__DATE__` and `__TIME__` give the time of compilation, and `__STDC_VERSION__` the version of the C standard: `201112L` for C11, `201710L` for C17 and `202311L` for C23. `__func__` looks similar but is a variable that the compiler declares inside each function, holding its name. The preprocessor does not know about it, so `#ifdef __func__` is false and `XSTR(__func__)` gives `"__func__"`.

> [!DEEPER] Going deeper: #line and the linemarkers
> The directive `#line 100 "fake.c"` makes the next line number 100 of a file called `fake.c`, for `__LINE__`, `__FILE__` and error messages alike. Programs that generate C, such as parser generators, use it to point errors back at their own input; gcc's linemarkers carry the same information.

<Quiz id="q6" />

## A debug-logging macro {#debug-macro}

A message such as `log.c:19: i = 2, total = 3` on the error stream tells you where the program was and what it held. Only a macro can add the file and line automatically, because a function would report its own position instead of the caller's.

```c title="log.c"
#include <stdio.h>

#ifdef DEBUG
#define LOG(...)                                        \
    do {                                                \
        fprintf(stderr, "%s:%d: ", __FILE__, __LINE__); \
        fprintf(stderr, __VA_ARGS__);                   \
        fputc('\n', stderr);                            \
    } while (0)
#else
#define LOG(...) do { } while (0)
#endif

int main(void) {
    int total = 0;
    for (int i = 1; i <= 3; i++) {
        total += i;
        if (total > 2)
            LOG("i = %d, total = %d", i, total);
        else
            LOG("total is still small");
    }
    printf("total = %d\n", total);
    return 0;
}
```

Four details make this macro work.

1. The `...` makes `LOG` variadic: `__VA_ARGS__` stands for all the arguments, commas included, and passing them to `fprintf` keeps its format checking.
2. `__FILE__` and `__LINE__` are expanded where `LOG` is used, so each message names the line of the call: 19 or 21.
3. The backslashes at the line ends join the definition into one logical line, as in [step 1 above](#preprocessing-phase).
4. The body is wrapped in `do { ... } while (0)`.

The last point is a classic interview question. A macro that expands to several statements must behave like one statement, because users write `LOG(...);` with a semicolon, often as the body of an `if`. Suppose a simpler `LOG` wrapped its two statements, `fprintf` and `fputc`, in plain braces `{ ... }`. An `if`/`else` like the one above would then become

```text
if (total > 2)
    { fprintf(stderr, "total = %d", total); fputc('\n', stderr); };
else
```

and the `;` after the closing brace is an empty statement that ends the `if`, so the `else` no longer has an `if` to belong to and the compiler rejects it. `do { ... } while (0)` is one statement that requires exactly that trailing semicolon, runs its body once, and costs nothing after optimisation.

Compiled with `gcc -DDEBUG log.c`, which defines `DEBUG` (the next section explains `-D`), the program writes three messages to `stderr` and then `total = 6` to `stdout`.

<details><summary>Output of log.c with -DDEBUG</summary>

```text output-of="log-debug"
log.c:21: total is still small
log.c:19: i = 2, total = 3
log.c:19: i = 3, total = 6
total = 6
```

</details>

Compiled without `-DDEBUG`, each `LOG` becomes an empty `do { } while (0);`, the program prints only `total = 6`, and the arguments are never evaluated. A side effect inside a `LOG` call, such as `LOG("%d", n++)`, would therefore happen in the debug build and vanish in the release build. The standard `assert` macro from `<assert.h>` behaves in the same way: defining `NDEBUG` removes the check together with its side effects.

> [!DEEPER] Going deeper: a message without arguments
> The common form `#define LOG(fmt, ...)`, whose body is `fprintf(stderr, fmt "\n", __VA_ARGS__)`, breaks for `LOG("start")`: `__VA_ARGS__` is empty and the call ends in a stray comma, and before C23 the C standard even required at least one argument for the `...`. GCC offers `##__VA_ARGS__` to delete the comma, and C23 adds `__VA_OPT__(,)`. Declaring the macro as `LOG(...)`, as in `log.c`, avoids the problem in every version of C.

## Conditional compilation {#conditional-compilation}

One source file often has to produce several programs: a debug and a release build, a Linux and a Windows version, a build with an optional feature. Conditional directives choose which lines the compiler sees, so unused variants cost nothing.

> [!DEFINITION] Conditional directives
> A conditional group starts with `#if expression`, `#ifdef NAME` or `#ifndef NAME`, may contain any number of `#elif expression` lines and one `#else`, and ends with `#endif`. The preprocessor keeps the lines of the first branch whose condition holds and discards all the others. `#ifdef NAME` is true when `NAME` is defined as a macro, whatever its replacement, and `#ifndef NAME` is the opposite. In `#if`, the operator `defined NAME` or `defined(NAME)` gives 1 or 0, so `#ifdef NAME` means the same as `#if defined(NAME)`.

The expression after `#if` or `#elif` is evaluated by the preprocessor, which has no knowledge of C declarations. That leads to rules that are easy to forget:

- Macros in the expression are expanded first. Then every identifier that is left, including keywords and enumeration constants, is replaced by 0. A misspelled `#if DEBUG_LEVL > 0` is silently false; the option `-Wundef` warns about this.
- The expression must be an integer constant expression built from integer and character constants. Casts, `sizeof` and floating constants are not allowed, so `#if sizeof(int) == 4` is an error.
- Arithmetic is done in the widest integer types, `intmax_t` and `uintmax_t`, so an unsigned operand still changes the result: `#if -1 > 0u` is true.

The program below has one group that tests whether a macro is defined and one that compares a number, with a default value.

```c title="feature.c"
#include <stdio.h>

#ifndef LEVEL
#define LEVEL 1
#endif

int main(void) {
#ifdef ENABLE_FEATURE
    puts("feature: enabled");
#else
    puts("feature: disabled");
#endif

#if LEVEL >= 2
    puts("level: verbose");
#elif LEVEL == 1
    puts("level: normal");
#else
    puts("level: quiet");
#endif
    return 0;
}
```

<SeeLink src="verify/see/feature.c" label="Step through this in See" />

Built with plain `gcc feature.c`, it prints `feature: disabled` and `level: normal`. The `#ifndef LEVEL` at the top is the same pattern that an include guard uses to make a header safe to include twice, as [Multi-File Programs](/my-c-file-is-too-big-multifile-source-compilation#include-guards) shows.

![The source block with #ifdef ENABLE_FEATURE, and the single puts line the compiler sees with and without -DENABLE_FEATURE](figures/ifdef-branches.svg)

*Figure 4. Only one branch of the group reaches the compiler; which one depends on the macros defined at that point.*

To disable a block of code temporarily, `#if 0` ... `#endif` is safer than a comment, because comments do not nest and the block may already contain one. The skipped lines are still split into tokens, though, and comments are removed before any directive runs, so an unterminated `/*` inside `#if 0` swallows the `#endif` and the build fails.

### Defining macros on the command line {#command-line-macros}

The macros tested by `#ifdef` usually come from the build command, so that one unchanged source file gives different programs. gcc and clang accept three options:

| Option | Same as writing at the top of the file |
|---|---|
| `-DNAME` | `#define NAME 1` |
| `-DNAME=value` | `#define NAME value` |
| `-UNAME` | `#undef NAME` |

The options are processed from left to right, so `-DLEVEL=2 -ULEVEL` leaves `LEVEL` undefined, and `-ULEVEL -DLEVEL=2` defines it as 2. Each of these builds runs `feature.c`; the output of four of them is listed below.

<details><summary>Four builds of feature.c</summary>

```text output-of="feature-builds"
$ gcc -DENABLE_FEATURE -DLEVEL=2 feature.c -o feature && ./feature
feature: enabled
level: verbose
$ gcc -DLEVEL=0 feature.c -o feature && ./feature
feature: disabled
level: quiet
$ gcc -DENABLE_FEATURE=0 feature.c -o feature && ./feature
feature: enabled
level: normal
$ ENABLE_FEATURE=true gcc feature.c -o feature && ./feature
feature: disabled
level: normal
```

</details>

In the third build, `#ifdef` asks only whether the name is defined, so a value of 0 still enables the feature; use `#if ENABLE_FEATURE` if the value should matter. The fourth build shows that a shell environment variable is not a macro. The preprocessor reads the source, the included files and the command-line options, never the environment, so setting or exporting `ENABLE_FEATURE=true` changes nothing. A build script must pass the setting as `-D`.

The compiler also predefines macros. `gcc -dM -E -x c /dev/null` lists them, several hundred on a typical system. A few are fixed by the C standard, such as `__STDC_VERSION__`; the rest describe the compiler and the target, and on an x86-64 Linux machine they include `__GNUC__`, `__x86_64__` and `__linux__`. Portable code tests these, as in `#if defined(_WIN32)` ... `#elif defined(__linux__)`.

> [!DEEPER] Going deeper: a variable called linux
> In its default GNU mode, gcc also defines the plain names `linux` and `unix` as 1, so `int linux = 5;` fails with a puzzling message about a numeric constant. Under `-std=c17` these names are not defined, because the C standard lets the implementation predefine only reserved names, such as those beginning with two underscores or with an underscore and a capital letter.

<Quiz id="q7" />

### Removing a macro with #undef {#undef}

`#undef NAME` ends the definition of `NAME` from that line on, and does nothing if `NAME` was not a macro. Afterwards `#ifdef NAME` is simply false and its group is skipped without any message, and a use of `NAME` in code is no longer replaced. A header can `#undef` a helper macro after using it so that it does not leak into every includer, and `#undef` before a new `#define` gives a macro a different value without the redefinition warning.

> [!DEEPER] Going deeper: C23 additions to the conditional directives
> C23 adds `#elifdef NAME` and `#elifndef NAME` as shorthands for `#elif defined(NAME)` and its negation, and `__has_include(<file>)`, which lets `#if` test whether a header exists before including it. gcc accepts them with `-std=c23`.

## Stopping the build with #error {#error-directive}

Some programs need a newer C standard, a 32-bit `int`, or a configuration macro that the build may forget to set. Stopping at compile time with a clear message beats producing a program that misbehaves later. `#error message` makes the preprocessor issue the message as a diagnostic, and the build fails.

`#error` sits inside a conditional group so that it fires only when a requirement is not met. In a skipped branch it is never executed, so a file that itself defines the macro being tested can never trigger it.

<details><summary>Full program</summary>

```c title="checks.c"
#include <assert.h>
#include <limits.h>
#include <stdio.h>

#if !defined(__STDC_VERSION__) || __STDC_VERSION__ < 201112L
#error "this program needs C11 or later"
#endif

#if INT_MAX < 2147483647
#error "int must have at least 32 bits"
#endif

static_assert(sizeof(long) >= 8, "long must have at least 64 bits");

int main(void) {
    printf("C version %ld, INT_MAX %d\n", __STDC_VERSION__, INT_MAX);
    return 0;
}
```

</details>

Built with `-std=c17` on a 64-bit Linux machine, it passes every check and prints `C version 201710, INT_MAX 2147483647`.

The second check works because `INT_MAX` from [`<limits.h>`](/types-in-c#integer-types) is a macro, so `#if` can see its value. The third cannot be written with `#if`, since the preprocessor knows nothing about `sizeof`. For conditions on types, C11 added `_Static_assert(condition, "message")`, which the compiler checks after preprocessing; `<assert.h>` defines `static_assert` as a friendlier name, and C23 makes it a keyword. On a system where `long` has 32 bits, such as 32-bit Linux or 64-bit Windows, this check fails.

> [!REALRUN] On a real machine
> gcc 15 on x86-64 Linux. With `-std=c99`, `__STDC_VERSION__` is `199901L`, so the first `#error` fires; C99 has no `static_assert` either, so line 13 produces further errors (not shown). With `-m32`, which builds a 32-bit program in which `long` has 4 bytes, the static assertion fails.
>
> ```text
> $ gcc -std=c99 -Wall -Wextra -c checks.c -o /dev/null
> checks.c:6:2: error: #error "this program needs C11 or later"
>     6 | #error "this program needs C11 or later"
>       |  ^~~~~
> $ gcc -m32 -std=c17 -Wall -Wextra -o /dev/null checks.c
> In file included from checks.c:1:
> checks.c:13:1: error: static assertion failed: "long must have at least 64 bits"
>    13 | static_assert(sizeof(long) >= 8, "long must have at least 64 bits");
>       | ^~~~~~~~~~~~~
> ```
>
> The line "In file included from checks.c:1" appears because `static_assert` is a macro defined in `<assert.h>`.

Its milder relative `#warning message` prints the message and lets the build continue. gcc and clang have long supported it, and C23 made it standard; under `-std=c17 -Wpedantic` gcc notes that it is an extension.

> [!SEE] Practice in See
> - [#if and #ifdef](see:lesson/conditional-compilation) steps through which lines each branch keeps.
> - [Feature flags with #ifdef, #ifndef and #undef](see:example/preproc/feature-flags) turns features on and off by name.
> - [Macros follow the file, not the braces](see:example/preproc/macro-scope) shows a macro outliving the block that defined it.
> - [Configuration checks with #error](see:example/preproc/error-directive) is a build that stops on purpose.

## Compiler-specific requests with #pragma {#pragma}

Sometimes you need to tell one compiler something that C has no syntax for: silence one warning in one place, pack a structure without padding, include a header only once. `#pragma` is the standard doorway for such requests. Its meaning is implementation-defined, and a compiler ignores a pragma it does not recognise, so the source still compiles elsewhere. Because a misspelled pragma would then be ignored too, gcc and clang warn about unknown pragmas under `-Wall` (`-Wunknown-pragmas`).

The pragma family you will meet most often controls gcc's diagnostics. `push` saves the current warning settings, `ignored "-Wname"` turns off one warning, and `pop` restores the saved settings, so the exception applies only to the lines in between. clang understands the same pragmas.

<details><summary>Full program</summary>

```c title="pragma.c"
#include <stdio.h>

static void helper(void) {
    puts("never called");
}

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
static void spare(void) {
    puts("never called either");
}
#pragma GCC diagnostic pop

int main(void) {
    puts("hello");
    return 0;
}
```

</details>

With `-Wall`, gcc warns that `helper` is defined but not used and says nothing about `spare`. Without the pragmas, it warns about both. Three facts about this example are worth checking in an interview:

1. `-Wunused-function` reports only `static` functions. A function with external linkage might be called from another file, so silencing this warning around one changes nothing.
2. The pragma affects only the warning it names. An unused local variable elsewhere still produces `-Wunused-variable`.
3. The settings are restored by `pop`, so `helper`, defined before the `push`, and any code after the `pop` are still checked.

Suppressing a warning should be a last resort, with a comment saying why; usually the better fix is to change the code. A few other pragmas appear often:

- `#pragma once` at the top of a header asks the compiler to include that file at most once per translation unit. gcc, clang and MSVC support it, though the C standard does not; [Multi-File Programs](/my-c-file-is-too-big-multifile-source-compilation#include-guards) compares it with include guards.
- `#pragma pack(push, 1)` ... `#pragma pack(pop)` removes the padding between structure members. A structure holding a `char` and an `int` shrinks from 8 bytes to 5, at the price of slow or even faulting access to misaligned members on some processors. [Structures, typedef, and Unions](/you-need-structures#padding-alignment) explains padding.
- The C standard itself defines a few pragmas, all starting with `STDC`, which control floating-point behaviour, such as `#pragma STDC FP_CONTRACT OFF`. gcc does not implement that one and, with `-Wall`, warns that it ignores it.

> [!DEEPER] Going deeper: a pragma inside a macro
> A macro expansion cannot produce a directive, so `#pragma` cannot appear in a `#define`. The operator `_Pragma("text")`, added in C99, does the same job as `#pragma text` and may appear in a macro, so `#define QUIET_END` with the body `_Pragma("GCC diagnostic pop")` gives a pragma a short name.

<Quiz id="q8" />

## Exercise: a SWAP macro {#exercise-swap-macro}

Write a macro `SWAP(type, a, b)` that exchanges the values of two variables of the given type. It must work as the body of an `if` that has an `else`, as in `if (x < y) SWAP(int, x, y);` followed by `else puts("already in order");`. With `int x = 1, y = 2;` and `double u = 0.5, v = 2.5;`, swapping both pairs should print `x = 2, y = 1` and `u = 2.5, v = 0.5`. Then find a call for which your macro silently does nothing.

> [!SOLUTION] Show solution
> 1. A swap needs a temporary of the right type, and the caller supplies the type as the first argument, so the body declares `type swap_tmp_ = (a);`. Each argument is used in parentheses.
> 2. The body has three statements and a declaration, and it must act as one statement in front of an `else`, so it goes inside `do { ... } while (0)`. The braces also give the temporary its own block, so two `SWAP`s in one function do not clash.
> 3. The arguments must be variables, or other lvalues, because the macro assigns to them. Each is evaluated twice, so `SWAP(int, a[i++], b)` would be wrong.
> 4. The temporary's name can collide with an argument. `SWAP(int, swap_tmp_, y)` expands to `int swap_tmp_ = (swap_tmp_);`, which initialises the new inner variable from itself (reading an uninitialised variable, which is undefined behaviour), and both assignments then use the inner variable. The caller's `swap_tmp_` is never touched, nothing is swapped, and neither gcc nor clang warns with `-Wall -Wextra`. An unusual name makes the collision unlikely; a `static inline` function per type avoids it.

<details><summary>Full program</summary>

```c title="swap_macro.c"
#include <stdio.h>

#define SWAP(type, a, b)       \
    do {                       \
        type swap_tmp_ = (a);  \
        (a) = (b);             \
        (b) = swap_tmp_;       \
    } while (0)

int main(void) {
    int x = 1, y = 2;
    double u = 0.5, v = 2.5;
    if (x < y)
        SWAP(int, x, y);
    else
        puts("already in order");
    SWAP(double, u, v);
    printf("x = %d, y = %d\n", x, y);
    printf("u = %.1f, v = %.1f\n", u, v);
    return 0;
}
```

</details>

The next chapter, [Multi-File Programs](/my-c-file-is-too-big-multifile-source-compilation), puts `#include` and `#ifndef` to work: it splits a program into headers and source files, protects each header with an include guard, and builds the pieces with a Makefile.
