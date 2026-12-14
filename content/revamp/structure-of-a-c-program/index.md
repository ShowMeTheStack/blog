---
title: "Anatomy of a C Program: Structure, main, Identifiers, and Keywords"
slug: "structure-of-a-c-program"
date: "2023-12-24T15:42:53.141Z"
updated: "2026-12-13"
description: "How a C source file is laid out, how main receives its command-line arguments and reports an exit status, which names a program may define, and which words C keeps as keywords."
tags: [c-programming, program-structure, comments, main-function, argc-argv, exit-status, identifiers, naming-conventions, keywords]
series: "c-programming"
series_order: 4
teaches: [program-structure, comments, declarations-vs-definitions, main-signatures, argc-argv, envp-extension, identifier-rules, reserved-identifiers, naming-conventions, keywords-c23]
mentions: [preprocessor, include-search-order, macro, function-prototype, implicit-function-declaration, global-variables, exit-status, exit-success-failure, shell-and-or, getenv, environ, freestanding-environment, string-literals, null-pointer, c23]
prerequisites: [your-first-steps-into-c-programming, a-very-gentle-introduction-to-c]
merged_from: [structure-of-a-c-program, different-mains, what-does-main-get, what-to-name, c-naming-convention, reserved-keywords]
---

A C program is a text file that the compiler reads from the top down. [Your First Steps](/your-first-steps-into-c-programming) showed how to compile and run one, and [A Gentle Tour of C](/a-very-gentle-introduction-to-c) showed small programs that work. This chapter gives the rules behind their shape: the layout of a source file, how `main` starts the program and reports back to the shell, which names you may invent, and which words C keeps for itself.

Interviewers often test these rules with one line of code, for example by asking whether `void main` is legal or whether a program may define a variable called `_Count`.

## The parts of a source file {#program-structure}

Compiler messages use the vocabulary of this section: a name is "undeclared", a function is "defined" twice, an "identifier" is expected. The program below computes the area and circumference of a circle and contains every part of a typical single-file C program.

```c title="circle.c"
/* circle.c: area and circumference of a circle.
   Shows the usual layout of a C source file. */
#include <stdio.h>

#define PI 3.14159

double area(double radius);
double circumference(double radius);

int main(void) {
    double r = 10.0;
    printf("radius        %.2f\n", r);
    printf("area          %.2f\n", area(r));
    printf("circumference %.2f\n", circumference(r));
    return 0;
}

double area(double radius) {
    return PI * radius * radius;
}

double circumference(double radius) {
    return 2 * PI * radius;
}
```

Running it prints:

```text
$ ./circle
radius        10.00
area          314.16
circumference 62.83
```

<SeeLink src="verify/see/circle.c" label="Step through this in See" />

Stepping into `area(r)` shows a new frame in which `radius` holds a copy of `r`; the frame disappears when the function returns.

![The five regions of circle.c from top to bottom, with an arrow from the call area(r) in main up to the declaration of area](figures/file-layout.svg)

*Figure 1. The layout of circle.c. Every name is declared before the code that uses it.*

Reading Figure 1 from the top:

1. A **comment** says what the file is for.
2. **Preprocessor directives**, the lines starting with `#`, which the preprocessor, a text-editing step, handles before compilation proper.
3. **Declarations** giving the return and parameter types of `area` and `circumference`, so that `main` may call them before their bodies appear.
4. The **definition of `main`**, where the program starts.
5. The **definitions** of the other functions.

This layout is a convention; the C standard names no sections. After preprocessing, a file is a sequence of declarations and function definitions in any order, under one rule: **a name must be declared before it is used**. That is why the declarations sit above `main`. Defining `area` and `circumference` above `main`, with no separate declarations, is equally common.

Only `main` is required. A program that runs under an operating system, which the C standard calls a hosted environment, must define exactly one function named `main`, so `int main(void) { return 0; }` alone is a complete program. Code that runs without an operating system, such as a kernel or microcontroller firmware, is in a freestanding environment, where the implementation chooses the name and type of the starting function.

C is free-form: spaces, tabs and line breaks only separate tokens, the smallest units the compiler reads, such as `double`, `area`, `(` and `10.0`. Line breaks matter in three places: a directive and a `//` comment end at the end of their line, and a string literal may not contain a raw line break. Semicolons end every declaration and every simple statement: an expression such as `r = 10.0;`, `return`, `break`, `continue`, `goto` and the `while (...)` that closes a `do` loop. A block `{ ... }`, the statements `if`, `while`, `for` and `switch`, function definitions and directives take none.

### Comments {#comments}

Comments are for human readers, and a good one says why the code does something. C has two forms:

- `/* ... */`, a block comment, which may span several lines;
- `// ...`, a line comment, which runs to the end of the line (added in C99).

Three rules decide what counts as a comment:

1. **Block comments do not nest.** A block comment ends at the first `*/`; a `/*` inside it is ordinary text, so commenting out code that contains a block comment ends the outer comment early.
2. **A comment is replaced by one space** before the text is split into tokens. So `int/**/x;` declares `x`, while `in/**/t x;` is the tokens `in`, `t` and `x`, an error.
3. **Comment markers inside a string are just characters.** `printf("/* not a comment */\n");` prints the slashes and stars.

To disable code that contains comments, surround it with `#if 0` and `#endif` ([the preprocessor chapter](/the-c-preprocessor)).

> [!DEEPER] Going deeper: comments and the backslash
> Before comments are removed, the compiler joins every line that ends with a backslash to the line after it. A line comment that ends with a backslash therefore swallows the next line:
>
> <details><summary>Full program</summary>
>
> ```c title="splice.c"
> #include <stdio.h>
>
> int main(void) {
>     int n = 1;
>     // add one more \
>     n = n + 1;
>     printf("n = %d\n", n);
>     return 0;
> }
> ```
>
> </details>
>
> This prints `n = 1`, because `n = n + 1;` has become part of the comment; gcc's `-Wall` warns about a multi-line comment. A second puzzle uses rule 2: in `int/**/x = 8/**// 2;` the first comment separates `int` from `x`, and the second ends just before `/ 2`, so the line declares `x` with the value $8 / 2 = 4$.

<Quiz id="q1" />

### Preprocessor directives {#directives}

`#include <stdio.h>` replaces that line with the text of the header `stdio.h`, whose declarations of `printf`, `scanf` and the other input and output functions tell the compiler how to call them. Their compiled code lives in the C library, which the linker joins to your program later, as [Compile Time vs Run Time](/compile-time-versus-run-time#link-load) shows.

`#define PI 3.14159` defines a macro: from that line on, the preprocessor replaces each token `PI` with the text `3.14159`, leaving `PI` inside a string literal or a longer name such as `PIE` alone. The replacement is exact text, so `#define PI 3.14159;` would turn `PI * 2` into `3.14159; * 2`, and gcc reports an error on the `*`.

The two forms of `#include` differ in where the file is looked for:

| Form | Used for | Where gcc looks |
|---|---|---|
| `#include <stdio.h>` | system and library headers | the `-I` directories, then the system directories |
| `#include "circle.h"` | your own headers | the including file's directory first, then as for `<...>` |

So if you compile `src/prog.c` from its parent directory, `#include "config.h"` finds `src/config.h`, even if the parent has its own `config.h`. The C standard leaves both search orders to the implementation; gcc and clang follow the table. [The preprocessor chapter](/the-c-preprocessor) covers macros, and [Multi-File Programs](/my-c-file-is-too-big-multifile-source-compilation) shows how to write your own headers.

### Declarations and definitions {#declarations-vs-definitions}

A compiler error about an implicit declaration means a name was used before being declared; a linker error about an undefined reference means a name was declared but never defined.

> [!DEFINITION] Declaration and definition
> A **declaration** tells the compiler that a name exists and what its type is. A **definition** is a declaration that also creates the thing it names: for a variable it sets aside storage, and for a function it supplies the body.

In `circle.c`, `double area(double radius);` is only a declaration, while `double area(double radius) { ... }` and `double r = 10.0;` are definitions. A name may be declared many times if the declarations agree, but each function and variable a program uses is defined once. `extern` declares a variable defined elsewhere, usually in another file ([Globals, extern, and static](/global-variables-are-one-of-a-kind)).

A declaration that lists the parameter types, such as `double area(double radius);` or `double area(double);`, is a **prototype**, and lets the compiler check every call. C99 removed implicit declaration, the C89 rule that accepted a call to an undeclared function and assumed it returned `int`; current gcc and clang reject such a call, as [Your First Steps](/your-first-steps-into-c-programming#compiler-errors) showed. Before C23, `void show_menu();` left the parameters unspecified, so calls went unchecked; C23 makes `()` mean `(void)`, which this series writes everywhere. [Functions and the Call Stack](/how-do-functions-work-in-c#prototypes) covers prototypes, and its [section on empty parentheses](/how-do-functions-work-in-c#empty-parens) compiles one file as C17 and as C23.

> [!DEEPER] Going deeper: finding () in old code
> gcc's `-Wstrict-prototypes` flags every declaration written with `()`, whose meaning changes when older code moves to C23.

A variable declared outside every function, a global, exists for the whole run and is visible from its declaration to the end of the file. Globals hide which function changes what, so prefer locals ([Scope, Lifetime, and Where Variables Live](/you-cannot-get-it-everywhere-scopes)). Since C99 a declaration may appear anywhere in a block, including `for (int i = 0; ...)`, and this series declares each variable near its first use.

**Question.** For each line, say whether it is a declaration, a definition, or neither, and count the definitions.

```text
(a) #define LIMIT 10
(b) int sum_to(int n);
(c) int sum_to(int n) { return n * (n + 1) / 2; }
(d) extern int scale;
(e) int scale = 3;
```

> [!SOLUTION] Show solution
> 1. Line (a) is a directive, removed by the preprocessor before the compiler runs: neither.
> 2. Line (b) is a prototype with no body: a declaration only.
> 3. Line (c) has a body: a definition, and every definition is also a declaration.
> 4. Line (d) uses `extern`, which declares `scale` without creating it: a declaration only.
> 5. Line (e) creates `scale` with the value 3, so it is a definition. Of the four lines the compiler sees:
>
>    $$
>    \begin{aligned}
>    \text{declarations} &= 4\\
>    \text{definitions} &= 2
>    \end{aligned}
>    $$

<Quiz id="q2" />

## main, where the program starts {#main}

When you type `./circle`, the operating system loads the program, start-up code from the C library prepares the arguments and calls `main`, and whatever `main` returns goes back to the operating system as the program's exit status.

In a hosted environment the C standard lists two forms of `main`:

- `int main(void)`, for a program that ignores its command-line arguments;
- `int main(int argc, char *argv[])`, for a program that reads them.

Equivalent spellings are allowed: the names `argc` and `argv` are a convention, and `char **argv` means `char *argv[]` in a parameter list, because an [array parameter is really a pointer](/pointer-arithmetic-and-arrays#array-parameters). An implementation may accept other forms, which it must document, but a program relying on them is not portable.

The return type is `int`. `void main(void)` appears in old textbooks and some compilers accept it, but the standard does not list it, and where it is accepted the exit status is unspecified, as the run below shows.

> [!REALRUN] On a real machine
> `void_main.c` defines `void main(void)` containing only `printf("hi\n");`. gcc on x86-64 Linux, with `-Wall -Wextra`, compiles it with one warning:
>
> ```text
> void_main.c:3:6: warning: return type of ‘main’ is not ‘int’ [-Wmain]
> ```
>
> Running it and asking the shell for its status:
>
> ```text
> $ ./void_main; echo "status $?"
> hi
> status 3
> ```
>
> The status is whatever was left in the return-value register, here most likely the result of the output call, which wrote three characters: `h`, `i` and the newline. clang refuses the file, reporting that `main` must return `int`.

If `main` reaches its closing brace without a `return`, it returns 0 (since C99). This applies only to `main`: if another `int` function falls off its end and the caller uses the result, the behaviour is undefined. Compilers also accept `int main()`, common in books, although before C23 it is not a prototype.

> [!DEEPER] Going deeper: main is an ordinary name
> - `main` is not a keyword, and the implementation declares no prototype for it, which is why two forms are allowed.
> - In C, unlike C++, `main` may call itself, for example with `return main();`.
> - The start-up code finds `main` by its external name. `static int main(void)` hides it, so gcc warns that `main` is normally non-static and the link fails with an undefined reference. The C standard also forbids `inline` and `_Noreturn` on `main` in a hosted environment.
> - `return n;` in the first call of `main` has the same effect as `exit(n)` from `<stdlib.h>`, which flushes output buffers and closes open files.

<Quiz id="q3" />

### Command-line arguments: argc and argv {#argc-argv}

Command-line tools take input from the words typed after their name: `gcc -o circle circle.c` passes three words to gcc, and a C program receives them through the parameters of `main`.

```c title="args.c"
#include <stdio.h>

int main(int argc, char *argv[]) {
    printf("argc = %d\n", argc);
    for (int i = 0; i < argc; i++)
        printf("argv[%d] = \"%s\"\n", i, argv[i]);
    if (argv[argc] == NULL)
        printf("argv[%d] is a null pointer\n", argc);
    return 0;
}
```

```text
$ ./args red "green tea"
argc = 3
argv[0] = "./args"
argv[1] = "red"
argv[2] = "green tea"
argv[3] is a null pointer
```

<SeeLink src="verify/see/args.c" label="See argv as an array of pointers" />

See starts the program without arguments, so it prints `argc = 1`, `argv[0]` and the null pointer; the memory view still shows the array of pointers and their strings.

`argc`, the argument count, is the number of strings, including the program name. `argv`, the argument vector, points to an array of pointers, each to one null-terminated string. Figure 2 draws that array with friendly addresses: the array starts at 2000, and each pointer takes 8 bytes, as on a typical 64-bit machine.

![argv holds 2000, the address of an array of four pointers; the first three point to the strings ./args, red and green tea, stored from address 3000, and the fourth is NULL](figures/argv-layout.svg)

*Figure 2. argc and argv for ./args red "green tea", with friendly addresses.*

The C standard guarantees the following:

1. `argc` is never negative.
2. When `argc` is at least 1, `argv[0]` represents the program name, usually as typed, here `./args`, or is an empty string if the name is not available.
3. `argv[1]` to `argv[argc - 1]` are the arguments, in order.
4. `argv[argc]` is a null pointer, so a loop may also stop at the first `NULL`.
5. The program may modify `argc`, `argv` and the strings, and they last until the program ends.

The program never sees the command line itself: the shell splits it into words, removes quotes and backslashes, replaces patterns such as `*.txt` with matching file names, and handles redirections such as `> out.txt` itself. So `./args 'a  b' c\ d ""` gives `argc` 4, with the arguments `a  b` (both spaces kept), `c d` and an empty string.

Every argument arrives as a string: `"42"` is the characters `'4'`, `'2'` and `'\0'`, and a library function such as `strtol` converts it to the number 42.

**Interview question.** A directory contains exactly two files ending in `.txt`, `a.txt` and `b.txt`. What is `argc` for the command `./prog -n 5 "a b" *.txt`, and what is `argv[3]`?

> [!SOLUTION] Show solution
> 1. The quotes keep `a b` together as one word.
> 2. The shell replaces `*.txt` with two words, `a.txt` and `b.txt`.
> 3. Count the program name, the three words `-n`, `5` and `a b`, and the two file names:
>
>    $$
>    \text{argc} = 1 + 3 + 2 = 6
>    $$
>
> 4. After `argv[0]`, `./prog`, come `-n`, `5` and `a b`, so `argv[3]` is `a b`, and `argv[6]` is the null pointer.

> [!DEEPER] Going deeper: argc can be 0
> The guarantee is only that `argc` is not negative. A program started through the POSIX `execve` call receives exactly the list its caller passes, which may be empty, giving `argc` 0 and a null `argv[0]`. Printing `argv[0]` in a usage message, as [`greet.c`](#exit-status) does, would then pass a null pointer to `%s`, which is undefined behaviour. Since 2022 Linux replaces an empty list with one empty string, so such a program sees `argc` 1 and `argv[0]` equal to `""`. A fully defensive program checks `argc > 0` first.

<Quiz id="q4" />

### The environment and envp {#envp}

Every process also receives an environment, a list of strings such as `HOME=/home/ada` and `PATH=/usr/bin:/bin`, from which programs read settings. The portable way to read one variable is `getenv` from `<stdlib.h>`, which returns a pointer to the value, or a null pointer if the variable is not set.

<details><summary>Full program</summary>

```c title="env.c"
#include <stdio.h>
#include <stdlib.h>

int main(void) {
    char *greeting = getenv("GREETING");
    if (greeting != NULL)
        printf("GREETING = %s\n", greeting);
    else
        printf("GREETING is not set\n");
    return 0;
}
```

```text
$ ./env
GREETING is not set
$ GREETING=namaste ./env
GREETING = namaste
```

</details>

Writing `NAME=value` before a command sets the variable for that one command only.

Many programs and older books add a third parameter, `char *envp[]`, pointing to the environment strings, ended by a null pointer. Unix systems pass it and gcc and clang accept it silently, but ISO C mentions it only as a common extension. POSIX instead offers a global that the program declares itself, `extern char **environ;`. Use `getenv` for one variable and `environ` for the whole list. [The processes chapter](/processes-creating-processes#exec) shows how a parent passes an environment to the program it starts.

> [!DEEPER] Going deeper: envp can go stale
> `envp` and `environ` give the same list at start-up, but they can drift apart. With glibc, after `setenv("ADDED", "yes", 1)`, `getenv` finds `ADDED` and a loop over `envp` does not, because adding a variable built a new list that only `environ` points to.

### Exit status {#exit-status}

Shell scripts, `make` and test systems judge whether a program worked by its exit status, the number that `main` returns.

The program below greets the person named on its command line. Without exactly one name it prints a usage message to [`stderr`](/basic-inputoutput-channels), the stream for error messages, and reports failure.

```c title="greet.c"
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char *argv[]) {
    if (argc != 2) {
        fprintf(stderr, "usage: %s NAME\n", argv[0]);
        return EXIT_FAILURE;
    }
    printf("hello, %s\n", argv[1]);
    return EXIT_SUCCESS;
}
```

In bash, the special parameter `$?` holds the exit status of the last command:

```text
$ ./greet
usage: ./greet NAME
$ echo $?
1
$ ./greet Ada
hello, Ada
$ echo $?
0
```

The C standard defines three values: `0` and `EXIT_SUCCESS` mean success, and `EXIT_FAILURE` means failure. The macros come from `<stdlib.h>`; `EXIT_FAILURE` is 1 on Linux, but its value is left to the implementation. The shell builds on this: `./greet Ada && echo next` runs `echo` only if `greet` succeeded, and `./greet || echo failed` only if it failed, as the [bash chapter](/bash-strings-arrays-and-functions) uses in scripts.

[Your First Steps](/your-first-steps-into-c-programming#exit-status) found that `return 300;` reaches the shell as 44. The reason is that `main` returns an `int`, but a parent that waits with `wait` or `waitpid`, as the shell does, receives only the low 8 bits of it, a number from 0 to 255. Figure 3 follows the value 300 on its way to the shell on Linux.

![Four boxes connected by arrows: return 300 in main, exit(300), the Linux kernel keeping the low 8 bits to give 44, and the shell setting $? to 44](figures/exit-status.svg)

*Figure 3. On Linux, only the low 8 bits of main's return value reach the shell.*

In the same way `return -1;` arrives as 255. Windows passes the full 32-bit value, so the same program can report different statuses on different systems. Keep exit statuses between 0 and 125: bash uses 126 and 127 for a command that cannot be run or cannot be found, and reports a program killed by signal $n$ as $128 + n$. [The processes chapter](/processes-creating-processes#wait-waitpid) shows how a parent waits for its child and reads this number.

**Question.** A program ends with `return 1000;`. What does `echo $?` print afterwards on Linux? What would it print for `return 256;`, and why is that value dangerous?

> [!SOLUTION] Show solution
> 1. The shell sees the remainder of the returned value after division by 256. Divide 1000 by 256:
>
>    $$
>    \begin{aligned}
>    1000 &= 3 \times 256 + 232\\
>    1000 \bmod 256 &= 232
>    \end{aligned}
>    $$
>
>    so `echo $?` prints 232.
> 2. For 256 the remainder is zero:
>
>    $$
>    256 = 1 \times 256 + 0
>    $$
>
>    so `echo $?` prints 0.
> 3. A status of 0 means success, so a program returning its error count would report success after exactly 256 errors. Return `EXIT_FAILURE` instead.

<Quiz id="q5" />

> [!SEE] Practice in See
> - [echo and the argv array](see:example/classic/echo) prints its arguments by index and then with a moving pointer; watch `argv` advance along the array.
> - [Walking argv with a char **](see:example/pointers/argv-walk) follows `ap` and `c` through the words; `argv[argc]` is the null pointer that ends the loop.
> - [Exit codes, exit and EXIT_SUCCESS](see:example/stdlib/exit-status) shows `exit` called from inside a function, and the status the program ends with.
> - [A function that forgets to return](see:example/bugs/missing-return) is the non-`main` case where falling off the end is a mistake.

## Identifiers {#identifiers}

Every variable, function, macro, structure tag and label needs a name, an identifier, and the compiler rejects names that break the rules, often confusingly.

> [!DEFINITION] Identifier
> An identifier is a sequence of letters, digits and underscores that does not start with a digit and is not a keyword. Letters are `a` to `z` and `A` to `Z`; digits are `0` to `9`.

Four further facts complete the rules:

1. **Case matters.** `count`, `Count` and `COUNT` are three different identifiers.
2. **Keywords are excluded.** `int for = 1;` fails, while `int For = 1;` compiles, because `For` is not a keyword.
3. **Length.** There is no maximum. A compiler must treat at least the first 63 characters of an internal name, such as a local variable or a macro, as significant, and at least 31 of an external name, one the linker sees. C89 promised only 31 and 6; gcc treats every character as significant.
4. **Other letters.** Since C99 letters from other alphabets are allowed; gcc and clang accept `int café = 2;` in UTF-8, though most projects keep to ASCII.

| Name | Valid? | Reason |
|---|---|---|
| `count2` | yes | letters and a digit, not at the start |
| `max_size` | yes | underscores are allowed anywhere |
| `For` | yes | differs from the keyword `for` in case |
| `2count` | no | starts with a digit; gcc reads `2` as a number with an invalid suffix |
| `max-size` | no | `-` is the minus operator, so this is `max - size` |
| `for` | no | keyword |
| `$sign` | not in ISO C | gcc and clang accept `$` as an extension on most targets |
| `_temp` | yes, with a catch | allowed inside a function, reserved at file scope (next section) |

<Quiz id="q6" />

### Reserved identifiers {#reserved-identifiers}

A valid name can still be off limits, because the C standard reserves some names for the compiler and the library. Using one is undefined behaviour that the compiler rarely reports, so the problem appears later as a clash with a header or library.

> [!DEFINITION] Reserved identifiers
> 1. Names that begin with an underscore followed by an uppercase letter, or with two underscores, are reserved for every use. Examples: `_Count`, `__total`, `_MAX`.
> 2. Names that begin with an underscore are reserved at file scope, for anything declared outside a function. Inside a function, `_temp` is allowed.
> 3. Standard library function and variable names, such as `printf`, `log`, `exit` and `errno`, are reserved as names visible to the linker, whether or not the header is included. A header's macros and other names are reserved in a file that includes it.
> 4. Future library names. Names that begin with `str`, `mem`, `wcs`, `is` or `to` followed by a lowercase letter are reserved as names with external linkage (global functions and variables), and at file scope when the matching header is included. Macros that begin with `E` followed by a digit or an uppercase letter are reserved in a file that includes `<errno.h>`.

Rule 4 catches ordinary-looking global names such as `stream_id`, `isready` and even `total`, although a local variable called `total` is fine. C23 relaxed these into potentially reserved names, which clash only if your library provides them, but another library or a later version may. POSIX, the standard behind Linux and macOS, also reserves every name that ends in `_t`.

The compiler checks almost none of this: a file that defines `int _count`, `int __total` and a header guard `_CIRCLE_H` compiles with `-Wall -Wextra` without a warning. Compilers tend to notice only the standard functions they know, as the run below shows.

> [!REALRUN] On a real machine
> `reserved_log.c` defines and prints a global `int log = 3;` without including `<math.h>`, which declares `log`, the natural logarithm. gcc on x86-64 Linux, with `-Wall -Wextra`, warns and builds it:
>
> ```text
> reserved_log.c:3:5: warning: built-in function ‘log’ declared as non-function [-Wbuiltin-declaration-mismatch]
> $ ./reserved_log
> log = 3
> ```
>
> clang, with the same options, stops with an error:
>
> ```text
> reserved_log.c:3:5: error: redefinition of 'log' as different kind of symbol
> ```
>
> Both compilers know the standard math functions as built-ins even when no header declares them.

Interviewers often ask how C++ differs here: it reserves every name containing two consecutive underscores anywhere, so `count__` is reserved in C++ and allowed in C. A habit safe in both languages is to start no name with an underscore and never write two underscores together.

**Question.** How many of these names may a program define as global names with external linkage, outside every function, without breaking a reservation? `_count`, `__count`, `count__`, `_Count`, `count_`, `stream_id`, `is_ready`, `isready`.

> [!SOLUTION] Show solution
> 1. Rule 1 reserves `__count` and `_Count` everywhere.
> 2. Rule 2 reserves `_count` at file scope.
> 3. Rule 4 reserves `stream_id` (`str` then `e`) and `isready` (`is` then `r`).
> 4. `count__` does not begin with its two underscores, which C allows, and `count_` is harmless. In `is_ready` an underscore follows `is`, so rule 4 does not apply.
> 5. Five of the eight names are reserved, so
>
>    $$
>    8 - 5 = 3
>    $$
>
>    names are safe: `count__`, `count_` and `is_ready`. `count_` and `is_ready` follow the habit of the previous paragraph and are also safe in C++, while `count__` is allowed in C but reserved in C++.

<Quiz id="q7" />

## Naming conventions {#naming-conventions}

A consistent style lets a reader tell a macro from a variable at a glance. The C standard library and most large C projects, such as the Linux kernel and the GNU tools, use lowercase names, so this series joins lowercase words with underscores, a style called snake_case:

| Kind of name | Style | Examples |
|---|---|---|
| variables and parameters | snake_case | `radius`, `line_count` |
| functions | snake_case, usually a verb or a result | `print_args`, `area` |
| macros and enumeration constants | upper case with underscores | `PI`, `MAX_SIZE`, `RED` |
| structure, union and enumeration tags, `typedef` names | snake_case | `struct point`, `point` |
| source and header files | lowercase with underscores | `file_ops.c`, `file_ops.h` |
| header guards | the file name in capitals | `FILE_OPS_H` |

- **Macros stand out.** Capitals warn that a name is [text substitution](/the-c-preprocessor), which can surprise.
- **The star goes with the name.** In `int *a, b;` only `a` is a [pointer](/an-introduction-to-pointers#declarator-star), so the series writes `int *p`.
- **Length follows scope.** A loop counter used in three lines can be `i`, a variable shared by several functions deserves a name such as `buffer_size`, and conditions read well as `is_empty`.
- **A prefix acts as a namespace.** External names share one space, so a module's functions share a prefix: `circle_area`, `circle_draw`.
- **No types in names.** Hungarian prefixes such as `iCount` go stale when the type changes.
- **No reserved patterns.** Avoid a leading underscore, `_t` at the end of your own type names, and guards such as `_FILE_OPS_H`.

When you join a project, follow its style.

> [!DEEPER] Going deeper: other styles in existing code
> The Windows API names functions in PascalCase, as in `CreateFileW`, and GTK uses PascalCase for types such as `GtkWidget` but snake_case for functions such as `gtk_widget_show`. Some projects mark globals with a `g_` prefix, which can clash with GLib, whose own functions use it.

## Keywords {#keywords}

A keyword is a word whose meaning the grammar of C fixes, such as `int`, `if` or `return`, so it can never be an identifier. The keywords of C23, the current standard, fall into these groups:

| Group | Keywords |
|---|---|
| basic types | `char`, `short`, `int`, `long`, `float`, `double`, `signed`, `unsigned`, `void`, `bool` |
| building types | `struct`, `union`, `enum`, `typedef`, `typeof`, `typeof_unqual` |
| constants | `true`, `false`, `nullptr` |
| qualifiers | `const`, `volatile`, `restrict`, `_Atomic` |
| storage classes | `auto`, `register`, `static`, `extern`, `thread_local`, `constexpr` |
| control flow | `if`, `else`, `switch`, `case`, `default`, `for`, `while`, `do`, `break`, `continue`, `goto`, `return` |
| sizes, alignment and checks | `sizeof`, `alignof`, `alignas`, `static_assert` |
| function specifiers | `inline`, `_Noreturn` |
| special types and selection | `_BitInt`, `_Complex`, `_Imaginary`, `_Decimal32`, `_Decimal64`, `_Decimal128`, `_Generic` |

That makes 54 keywords. C23 also keeps the older spellings `_Alignas`, `_Alignof`, `_Bool`, `_Static_assert` and `_Thread_local` as alternatives, so 59 spellings in all are keywords. C23 promoted `bool`, `true` and `false`, until then macros from `<stdbool.h>`, to keywords, so an older program that declares `int bool = 1;` stops compiling in C23 mode. Recent versions of gcc compile as C23 by default and reject it with a note that `bool` is a keyword from C23 onward.

> [!DEEPER] Going deeper: how the keyword list grew
> | Standard | Keyword spellings | Added |
> |---|---|---|
> | C89 (C90) | 32 | the original set, from `auto` to `while` |
> | C99 | 37 | `inline`, `restrict`, `_Bool`, `_Complex`, `_Imaginary` |
> | C11 and C17 | 44 | `_Alignas`, `_Alignof`, `_Atomic`, `_Generic`, `_Noreturn`, `_Static_assert`, `_Thread_local` |
> | C23 | 59 | `alignas`, `alignof`, `bool`, `constexpr`, `false`, `nullptr`, `static_assert`, `thread_local`, `true`, `typeof`, `typeof_unqual`, `_BitInt`, `_Decimal32`, `_Decimal64`, `_Decimal128` |
>
> The odd spellings of C99 and C11 follow from the reservation rules. Names such as `_Bool` begin with an underscore and a capital letter, so no correct program could already be using them, and headers such as `<stdbool.h>` supplied friendly macros named `bool`, `true` and `false`.

The program below uses five new keywords with no header other than `<stdio.h>`, and needs a compiler in C23 mode.

<details><summary>Full program</summary>

```c title="c23_keywords.c"
#include <stdio.h>

int main(void) {
    bool ready = true;
    int *p = nullptr;
    constexpr int size = 4;
    static_assert(size == 4, "size must be 4");
    typeof(size) copy = size;
    printf("ready = %d\n", ready);
    printf("p is %s\n", p == nullptr ? "null" : "not null");
    printf("copy = %d\n", copy);
    return 0;
}
```

</details>

It prints `ready = 1`, `p is null` and `copy = 4`. `constexpr` makes `size` a compile-time constant, `static_assert` checks a condition while compiling, and `typeof(size)` names the type of `size`. In C17 mode the file fails to compile.

Several words that look built in are not keywords. `main`, `printf` and `NULL` are ordinary identifiers: a function name, a library function and a macro. `include` and `define` mean something only after `#`. `asm` is a gcc extension, and `__func__`, the current function's name, is a predefined identifier. Conversely, `sizeof` is a keyword and an operator, so `sizeof x` works without parentheses for a variable `x` ([Data Types](/types-in-c#sizeof)).

<Quiz id="q8" />

## Exercise: repair a broken program {#exercise-repair}

The program below should print its arguments one per line and then their count. It contains one harmless oddity and four real problems from this chapter. Find all five and correct them.

```c title="report_broken.c"
/* report.c: prints its arguments /* and how many there are */
#include <stdio.h>

void print_args();

void main(int argc, char *argv[]) {
    int 1st = 1;
    int _Count = argc - 1;
    print_args(argc, argv, 1st);
    printf("%d arguments\n", _Count);
}

void print_args(int n, char *v[], int from) {
    for (int i = from; i < n; i++)
        printf("%s\n", v[i]);
}
```

> [!SOLUTION] Show solution
> 1. The first line has a `/*` inside a block comment. Block comments do not nest, so the inner `/*` is plain text and the comment ends at the only `*/`. This is the harmless oddity: the line is legal, although gcc warns until the inner `/*` is removed.
> 2. `void print_args();` is not a prototype before C23, so the compiler cannot check the call; in C23 it declares a function with no parameters, which conflicts with the definition. Write the full prototype, repeating the definition's parameter list.
> 3. `void main` is not one of the standard forms, and the exit status it reports is unspecified. Use `int main(int argc, char *argv[])` and return 0.
> 4. `1st` starts with a digit, so it is not an identifier, and compilation stops at it. Rename it `first`.
> 5. `_Count` begins with an underscore and a capital letter, which is reserved for every use. Rename it `count`.
>
> <details><summary>Full program</summary>
>
> ```c title="report.c"
> /* report.c: prints its arguments and how many there are */
> #include <stdio.h>
>
> void print_args(int n, char *v[], int from);
>
> int main(int argc, char *argv[]) {
>     int first = 1;
>     int count = argc - 1;
>     print_args(argc, argv, first);
>     printf("%d arguments\n", count);
>     return 0;
> }
>
> void print_args(int n, char *v[], int from) {
>     for (int i = from; i < n; i++)
>         printf("%s\n", v[i]);
> }
> ```
>
> </details>
>
> For `./report red green` the program prints `red`, `green` and `2 arguments`, and exits with status 0. The count leaves out the program name:
>
> $$
> \begin{aligned}
> \text{argc} &= 3\\
> \text{count} &= 3 - 1 = 2
> \end{aligned}
> $$

The corrected program compiles without warnings, but you have not yet seen what the compiler does with it between the source text and the running process. [Compile Time vs Run Time](/compile-time-versus-run-time#pipeline) follows a program like it through the preprocessor, the compiler, the assembler and the linker.
