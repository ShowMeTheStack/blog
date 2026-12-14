---
title: "Compile Time vs Run Time: How gcc Turns Source into a Running Process"
slug: "compile-time-versus-run-time"
date: "2023-12-27T20:07:03.761Z"
updated: "2026-12-13"
description: "gcc turns a C file into a program in four steps: preprocessing, compiling, assembling and linking. This chapter follows one program through each step, sorts errors by the step that catches them, and introduces undefined behaviour and the size command."
tags: [c-programming, gcc, compilation, linking, object-files, compiler-warnings, undefined-behaviour, size-command]
series: "c-programming"
series_order: 5
teaches: [translation-phases, gcc-stage-flags, object-files, linking-overview, compiler-warnings-wall-wextra, compile-time-vs-run-time-errors, undefined-behavior-intro, size-command]
mentions: [preprocessor, translation-unit, assembly-language, symbol-table, relocation, startup-code, dynamic-loader, shared-library, constant-folding, as-if-rule, static-assert, sigfpe, sanitizers, implementation-defined-behaviour, unspecified-behaviour, process-memory-layout, bss-segment]
prerequisites: [your-first-steps-into-c-programming, a-very-gentle-introduction-to-c, structure-of-a-c-program]
merged_from: [compile-time-versus-run-time]
---

In [the first chapter](/your-first-steps-into-c-programming#compile-and-run) you typed `gcc -Wall -Wextra hello.c -o hello` and then `./hello`. The first command reads your source code once and writes a file. The second command starts that file as a program, and you can repeat it as often as you like, with different input each time. Whatever happens during the first command happens at compile time, and whatever happens while the program runs happens at run time.

Knowing on which side of that line something is decided explains most messages you will meet. This chapter follows one small program through each step gcc takes, looks at the file each step produces, and then sorts mistakes by the step that catches them, ending with undefined behaviour, which no step is required to catch.

**Prerequisites:** [Your First Steps](/your-first-steps-into-c-programming) for compiling and running a program; [A Gentle Tour of C](/a-very-gentle-introduction-to-c) for functions and `printf`; [Anatomy of a C Program](/structure-of-a-c-program) for declarations, definitions and `main(int argc, char *argv[])`.

## From source file to running process {#pipeline}

The wording of an error message tells you which step found the problem, and that tells you where to look.

The command `gcc` is a driver: it does little work itself and instead runs other programs in turn. Four steps turn a `.c` file into an executable file, and a fifth, at run time, turns the file into a running process. Figure 1 shows the chain.

![A chain of boxes: square.c, square.i, square.s, square.o, square and a process, joined by the preprocessor, compiler, assembler, linker and loader](figures/pipeline.svg)

*Figure 1. The four compile-time steps and the loader, with the gcc option that stops after each step.*

The program below is the example for the whole chapter. It squares a number known when the program is written, 6, and a number known only when the program runs, the argument count `argc`.

```c title="square.c"
#include <stdio.h>

#define SIDE 6  /* replaced by 6 before compilation */

int square(int n) {
    return n * n;
}

int main(int argc, char *argv[]) {
    (void)argv;  /* argv is not used */
    printf("%d %d\n", square(SIDE), square(argc));
    return 0;
}
```

<SeeLink src="verify/see/square.c" label="Step through this in See" />

See cannot pass arguments, but you can watch both calls to `square` get their own frame.

Run without arguments, the program prints `36 1`, because `argc` counts the program name, so it is 1. Run as `./square a b`, it prints `36 9`, because `argc` is 3. The first number is the same in every run, while the second depends on the command line. The line `(void)argv;` is explained in the section on [warnings](#warnings).

You can ask gcc to stop after any step and keep the file that step wrote. The option `-E` stops after preprocessing, `-S` after compiling, and `-c` after assembling. Without any of them gcc goes all the way and links. gcc also looks at the suffix of each input file to decide where to start, so the four commands below each pick up the previous step's output and run exactly one step.

```bash
gcc -E square.c -o square.i   # 1. preprocess
gcc -S square.i -o square.s   # 2. compile to assembly
gcc -c square.s -o square.o   # 3. assemble
gcc square.o -o square        # 4. link
./square a b                  # 5. load and run: prints 36 9
```

A single `gcc -save-temps square.c -o square` does all four steps and leaves the three intermediate files `square.i`, `square.s` and `square.o` next to the executable. Adding `-v` to any gcc command prints each program that gcc runs.

### Preprocessing with gcc -E {#preprocess}

The preprocessor works on text. It carries out the lines that begin with `#`: `#include <stdio.h>` is replaced by the whole text of the header file, which declares `printf` and much else, and `#define SIDE 6` makes every later `SIDE` turn into `6`. Each comment is replaced by a single space. The result, `square.i`, is still C, but the 13-line file has grown to several hundred lines, almost all of them from `stdio.h`. Your own code appears at the end, with `square(6)` where you wrote `square(SIDE)`.

Lines in `square.i` that begin with `#`, such as `# 5 "square.c"`, are line markers. They record which file and line each part came from, so that later error messages can name `square.c` and its line numbers. The preprocessor knows nothing about types or functions; it only rearranges text. [The C Preprocessor](/the-c-preprocessor) covers macros and directives in detail.

### Compiling to assembly with gcc -S {#compile}

The compiler proper, a program called `cc1`, reads the preprocessed text, checks its grammar and its types, and translates each function into assembly language, a readable text form of the processor's instructions. Most error messages come from this step, because this is where the meaning of the program is checked.

The compiler also does at compile time whatever work it can. When optimisation is switched on with `-O2`, it sees that `square(6)` always gives 36, puts the constant 36 directly into `main`, and leaves only `argc * argc` to be computed when the program runs. [Profiling and performance](/profiling-for-performance-tuning-in-c) discusses the optimisation levels.

### Assembling an object file with gcc -c {#assemble}

The assembler, `as`, turns the assembly text into machine code and writes an object file, `square.o`. An object file holds the bytes of the instructions, but it cannot run, because it has gaps: `main` calls `printf`, and the address of `printf` is not known yet. The object file lists every gap so that a later step can fill it. The section on [object files](#object-files) looks inside one.

### Linking and loading {#link-load}

The linker, `ld`, combines `square.o` with a small piece of startup code and with the C library, fills the gaps, and writes the executable `square`. gcc starts the linker for you and passes it the startup files and the C library, which is why you never name them yourself.

When you type `./square`, the shell asks the operating system to run the file ([the processes chapter](/processes-creating-processes#exec) shows how). The kernel maps the executable into memory. On Linux, an ordinary executable uses the shared C library, `libc.so.6`, so the kernel also starts the dynamic loader, which maps the library into memory and connects the call to `printf` with the library's code. Control then passes to the startup code, which calls `main` with `argc` and `argv`, and passes the value that `main` returns to `exit`. That value becomes the exit status that the shell shows as `$?`, as in [Anatomy of a C Program](/structure-of-a-c-program#exit-status).

> [!NOTE]
> The steps are logical. Modern gcc preprocesses and compiles inside the same program, `cc1`, and writes a `.i` file only when you ask for one with `-E` or `-save-temps`.

> [!REALRUN] On a real machine
> The steps applied to `square.c` with gcc on x86-64 Linux. The `-E` and `-S` steps also had `-std=c17 -Wall -Wextra`, the `-S` step was run with `-O2`, and assembler directives have been removed from the listing of `main`.
>
> ```text
> $ gcc -E square.c -o square.i
> $ wc -l < square.i
> 570
> $ gcc -O2 -S square.i -o square.s
> main:
> 	endbr64
> 	imull	%edi, %edi
> 	subq	$8, %rsp
> 	movl	$36, %esi
> 	xorl	%eax, %eax
> 	movl	%edi, %edx
> 	leaq	.LC0(%rip), %rdi
> 	call	printf@PLT
> 	xorl	%eax, %eax
> 	addq	$8, %rsp
> 	ret
> $ gcc -c square.s -o square.o
> $ nm square.o
> 0000000000000000 r .LC0
> 0000000000000000 T main
>                  U printf
> 0000000000000000 T square
> $ gcc square.o -o square
> $ size square.o square
>    text	   data	    bss	    dec	    hex	filename
>     160	      0	      0	    160	     a0	square.o
>    1426	    600	      8	   2034	    7f2	square
> ```
>
> The first argument arrives in register `%edi`, so `imull %edi, %edi` computes `argc * argc` at run time, while `movl $36, %esi` loads a 36 that the compiler worked out. `main` no longer calls `square` at all. The `nm` and `size` lines are explained in the sections on [object files](#object-files) and [the size command](#size).

**Question.** What does `./square a b c` print? Built with `-O2`, which of the two printed numbers was computed at compile time?

> [!SOLUTION] Show solution
> 1. The command line has four words, the program name and three arguments, so `argc` is 4.
> 2. The program prints $\text{square}(6)$ and $\text{square}(4)$:
>
>    $$
>    \begin{aligned}
>    6 \times 6 &= 36\\
>    4 \times 4 &= 16
>    \end{aligned}
>    $$
>
>    so the output is `36 16`.
> 3. The 36 depends only on the constant `SIDE`, so the optimiser computed it and wrote it into the machine code. The 16 depends on `argc`, which exists only once the program runs, so it is computed by a multiply instruction at run time.

<Quiz id="q1" />

## The translation phases in the C standard {#translation-phases}

gcc's steps are one way to implement C. The C standard itself never mentions `cc1`, assembly or object files. It describes translation as eight phases, and any compiler must behave as if they happen in this order. Knowing the phases answers classic interview questions about comments, backslashes and string literals.

| Phase | What happens | gcc step |
|---|---|---|
| 1 | Characters of the source file are mapped to the source character set | preprocessing |
| 2 | A backslash at the very end of a line is deleted together with the newline, joining the two lines | preprocessing |
| 3 | The text is split into tokens; each comment becomes one space | preprocessing |
| 4 | Directives run, macros expand, included files go through phases 1 to 4 | preprocessing |
| 5 | Escape sequences such as `\n` in character constants and string literals are converted | compiling |
| 6 | Adjacent string literals are joined into one | compiling |
| 7 | Tokens are checked for grammar and meaning and translated | compiling and assembling |
| 8 | References to functions and objects in other units and in libraries are resolved | linking |

One source file together with everything it includes, after preprocessing (phases 1 to 4), is called a translation unit, and that is exactly what `square.i` contains. Each `.c` file is translated on its own into its own object file, and only phase 8 brings the units together. [Multi-File Programs](/my-c-file-is-too-big-multifile-source-compilation) builds programs from several units.

**Question.** A program contains `int a = 12, b = 3, *p = &b;`. Why must `int q = a / *p;` keep its space between `/` and `*`? What do `printf("one " "string\n");` and a call `printf("%d\n", 1\` followed on the next line by `0);` print?

> [!SOLUTION] Show solution
> 1. Comments are recognised in phase 3, before any meaning is attached to the text. Written without the space, `a/*p` contains `/*`, which opens a comment that swallows the rest of the line and everything up to the next `*/`. With the space, `/` is division and `*p` follows the pointer to `b`:
>
>    $$
>    q = 12 / 3 = 4
>    $$
>
> 2. In phase 6 the two adjacent literals become the single literal `"one string\n"`, so the call prints `one string`.
> 3. In phase 2 the backslash and the newline after `1` are deleted, so the compiler sees `1` and `0` as one token, the number 10, and the call prints `10`.
> 4. The complete program prints `4`, `one string` and `10` on three lines:
>
> ```c title="phases.c"
> #include <stdio.h>
>
> int main(void) {
>     int a = 12, b = 3, *p = &b;
>     int q = a / *p;   /* the space keeps / and * apart */
>     printf("%d\n", q);
>     printf("one " "string\n");
>     printf("%d\n", 1\
> 0);
>     return 0;
> }
> ```

> [!DEEPER] Going deeper: trigraphs and the as-if rule
> - Up to C17, phase 1 also replaced trigraphs, three-character sequences such as `??=` for `#`, invented for keyboards that lacked some characters. C23 removed them. gcc ignores them in its default GNU mode but replaces them in strict ISO modes such as `-std=c17`, the mode this series uses, so there `printf("what??!\n");` prints `what|`. With `-Wall`, gcc warns about each trigraph it meets in either mode.
> - The standard describes the behaviour a program must have and leaves the method to the compiler. Under the "as-if" rule a compiler may change, merge or remove any work as long as the observable behaviour (output, files written, accesses to `volatile` objects) is the same as the phases would give. Computing `square(6)` at compile time is allowed for exactly this reason.

<Quiz id="q2" />

## Inside an object file {#object-files}

Link errors talk about symbols and object files. On Linux an object file uses the ELF format and holds several sections and two tables:

- `.text`, the machine code of the functions;
- `.data`, variables that start with a value other than zero;
- `.rodata`, read-only data such as the string `"%d %d\n"`;
- `.bss`, variables that start at zero, recorded only as a size, because there is nothing to store;
- a symbol table, listing the names this file defines and the names it needs from elsewhere;
- relocation entries, one for each gap, saying which address must be written where.

The tool `nm` prints the symbol table. Each line has an address, a letter for the kind of symbol, and a name. The letters you will see most are:

| Letter | Meaning |
|---|---|
| `T` | defined in the text section (code) |
| `D` | defined in the data section |
| `B` | defined in the bss section |
| `R` | defined in read-only data |
| `U` | undefined here: used, but must come from another file |

An uppercase letter means the symbol is visible to other files; a lowercase letter, such as the `r` on `.LC0`, means it is local to this file. In `square.o`, `main` and `square` are `T`, and `printf` is `U`, because `square.c` calls `printf` but does not define it. `.LC0` is a name the compiler made up for the format string. In an object file each address is only an offset within its section, and final addresses are chosen by the linker; here every offset is 0 because at `-O2` each defined symbol starts its own section, with `main` in `.text.startup` (without `-O2`, `main` follows `square` in `.text` at a small nonzero offset). The command `objdump -d -r square.o` disassembles the code and prints, under the call instruction in `main`, a relocation entry naming `printf`: the instruction holds a placeholder that the linker will replace.

## What the linker does {#linking}

The linker has two jobs. Symbol resolution matches every undefined symbol with exactly one definition, and relocation chooses final addresses and writes them into the gaps. Figure 2 shows the matching for `square`.

![Three boxes, crt1.o, square.o and libc.so.6, with arrows from each U symbol to the T symbol that defines it](figures/linking.svg)

*Figure 2. The startup code needs main, square.o needs printf, and the C library supplies printf and the function that calls main.*

Three kinds of input meet here. The startup object file (`crt1.o`, or its position-independent twin `Scrt1.o`) defines `_start`, the first instruction of the program, and needs `main`; this is why every program must define `main`. Your object files define your functions. The C library defines `printf` and `__libc_start_main`, the function that prepares the environment and calls `main`. By default the C library is linked dynamically: the linker checks that `libc.so.6` provides `printf` and records the dependency, and the dynamic loader supplies the actual address when the program starts or when `printf` is first called. [Libraries and Linking](/what-is-the-c-library#shared-objects) covers static and shared libraries, `ldd` and the loader.

Linking fails when a match is missing or ambiguous. Suppose `square.c` keeps the declaration `int square(int n);` but loses the definition of `square`. Compiling with `gcc -c` still succeeds, because a declaration is a promise that a definition exists somewhere, as [Anatomy of a C Program](/structure-of-a-c-program#declarations-vs-definitions) explained, and the compiler trusts it. `nm` now shows `U square` as well as `U printf`. The link step then fails with `undefined reference to 'square'`, followed by an error from `collect2`, the helper through which gcc runs `ld`, saying that `ld returned 1 exit status`. If two files both define `square`, the linker reports a `multiple definition of 'square'`. Both messages come from the linker, so they name symbols and object files, and without debugging information they locate the call by a section offset such as `(.text+0xe)` instead of a source line. [Globals, extern, and static](/global-variables-are-one-of-a-kind#linker-errors) explains how names are shared between files and how to avoid these errors.

<Quiz id="q3" />

## What is fixed at compile time and what waits for run time {#compile-vs-run}

Every fact about a program becomes known at some moment, from compilation to the middle of a run, and the earlier it is fixed, the earlier a mistake about it can be reported.

| Fixed at compile time | Known only at run time |
|---|---|
| the type of every variable and expression | values typed by the user, `argc` and `argv` |
| `sizeof` of every type (variable-length arrays are the exception) | whether `malloc` finds memory or `fopen` finds the file |
| the value of constant expressions such as `60 * 60` | which branch an `if` takes on such values |
| macro expansion and which headers are included | the addresses at which objects end up |

C is a statically typed language: the type of every object is fixed when the program is compiled, and the compiled program carries no type information. A `void *` can hold the address of any object, so `void *any = "Hello";` is valid and compiles without complaint, but nothing at run time records what `any` points at. If the program later treats that address as the address of an `int`, the mistake is not detected at either time; [const, void and invalid pointers](/const-void-and-invalid-pointers) shows how `void *` is used correctly.

When the compiler can see a value, it may make a decision early. In a program that sets `int x = 5;` and then tests `if (x > 0)`, the value of `x` is visible in the source, so with `-O2` gcc removes the test and the `"Non-positive"` branch entirely; the string does not even appear in the assembly. The decision whether to print `"Positive"` was taken at compile time. Replace the 5 with a value read from the user, and the test must stay in the program and run every time.

You can also ask for a check at compile time. `static_assert`, from `<assert.h>` since C11, takes a constant expression and a message:

```c id="static-assert"
static_assert(sizeof(int) == 4, "this program needs a 4-byte int");
```

If the expression is false, compilation stops with `static assertion failed` and the message. Its run-time relative `assert(n > 0)` is checked each time the program reaches it, and it stops the program with a message if the condition is false; defining the macro `NDEBUG` removes every `assert` at compile time. Prefer the compile-time check whenever the condition is a constant expression.

> [!DEEPER] Going deeper: when the compiler must compute, and when it may
> Some expressions must be evaluated during translation: the size of an array declared outside any function, `case` labels, the operand of `static_assert`, and the initial values of variables defined outside functions. The C standard calls these constant expressions, and a program that puts a non-constant expression there does not compile. Folding `square(6)` into 36 is different: it is an optimisation that the as-if rule permits and nothing requires, and at `-O0` gcc still calls `square` at run time. `sizeof` is the usual interview example of compile-time evaluation: its operand is not evaluated, so `sizeof(i++)` leaves `i` unchanged, except when the operand is a variable-length array. [Data Types](/types-in-c#sizeof) treats `sizeof` in detail.

<Quiz id="q4" />

## Errors sorted by the step that catches them {#errors}

Each step checks different things and reports its findings in its own way.

| Step | Typical mistake | What you see |
|---|---|---|
| Preprocessing | `#include <stdoi.h>` | a `fatal error` that names the missing file, and nothing else is compiled |
| Compiling | missing `;`, wrong types | `error:` with file, line and column |
| Linking | a declared function is never defined | `undefined reference`, naming a symbol |
| Run time | dividing by zero (undefined behaviour), a missing file | the program is stopped by a signal, or a library function reports failure |
| No step | signed overflow, an uninitialised variable | possibly nothing at all, or a wrong answer |

### Compile-time errors: syntax and constraints {#compile-errors}

A syntax error breaks the grammar, like the missing semicolon of [Your First Steps](/your-first-steps-into-c-programming#compiler-errors): gcc points at the end of the `printf` line, where the semicolon belongs, but noticed the problem only on reaching the next token, `return`. With other mistakes, such as a missing `}`, the message can appear several lines after the real error.

A program can follow the grammar and still break one of the rules that the C standard calls constraints. Here is the classic case.

```c title="type_error.c"
#include <stdio.h>

int main(void) {
    int x = "Hello";  /* an int cannot hold a pointer */
    printf("%d\n", x);
    return 0;
}
```

In this initialisation the string literal `"Hello"` becomes the address of its first character, a `char *`, and C does not convert a pointer to an `int` without a cast. The C standard requires a diagnostic for every constraint violation, and a warning satisfies that requirement. gcc before version 14 printed only a warning and built a program anyway; from version 14 on, gcc and current clang stop with the error `initialization of 'int' from 'char *'`, tagged `-Wint-conversion`. The option `-fpermissive` turns it back into a warning, for building old code only.

### Run-time failures that the program must check {#runtime-failures}

Some operations depend on the world outside the program. `fopen("nonexistent_file.txt", "r")` returns `NULL` when the file does not exist, and `perror("fopen")` then prints `fopen: No such file or directory`. `malloc` returns `NULL` when it cannot provide the requested memory. Neither is an error in the program. Both are results that a correct program checks before using the pointer. C has no exceptions: library functions report failure through their return values and the variable `errno`. [Working with Files](/files-as-databases-writing-and-reading-files) and [Dynamic Memory](/dynamic-memory-in-c) build on this pattern.

**Interview question.** On 64-bit Linux, a program calls `malloc(sizeof(int) * -1)` and checks the result for `NULL`. Is the program asking for a negative amount of memory? What happens?

> [!SOLUTION] Show solution
> 1. `sizeof(int)` has type `size_t`, an unsigned type that is 64 bits wide on 64-bit Linux. In `sizeof(int) * -1`, the `int` value -1 is converted to that unsigned type, which gives the largest `size_t` value:
>
>    $$
>    -1 \to 2^{64} - 1
>    $$
>
> 2. Unsigned arithmetic is done modulo $2^{64}$, so with `sizeof(int)` equal to 4 the product $p$ is
>
>    $$
>    \begin{aligned}
>    p &= 4 \cdot (2^{64} - 1)\\
>      &= 4 \cdot 2^{64} - 4\\
>      &\equiv 2^{64} - 4
>    \end{aligned}
>    $$
>
>    which is 18446744073709551612. Nothing negative is ever passed: `malloc` takes a `size_t`.
> 3. No system can supply that much memory, so `malloc` returns `NULL` and the check catches it. The behaviour is fully defined, and gcc even warns at compile time that the argument exceeds the maximum object size (`-Walloc-size-larger-than=`). [Conversions](/type-promotion-in-c#integer-conversions) explains how signed values are converted to unsigned types.

<Quiz id="q5" />

## Warnings: compile-time help with run-time bugs {#warnings}

Many bugs are legal C, but the compiler can still point out code that is probably wrong. Warnings do not stop compilation, which makes them easy to ignore. The program below compiles, and five of its lines have a problem.

```c title="warnings.c"
#include <stdio.h>

int scale(int value, int factor) {
    return value * 2;              /* factor is never used */
}

int main(void) {
    int total;                     /* never given a value */
    int n = -1;
    unsigned int limit = 10;

    if (n < limit)
        printf("n is below the limit\n");
    if (n = 5)                     /* meant n == 5 */
        printf("%d\n", scale(n, 3));
    printf("%d\n", total);
    printf("%d\n", 2.5);
    return 0;
}
```

The table shows which option makes gcc report each line.

| Code | Problem | Option |
|---|---|---|
| `int factor` | parameter never used | `-Wall -Wextra` |
| `n < limit` | -1 becomes a huge unsigned value | `-Wextra` |
| `if (n = 5)` | assignment used as a condition | `-Wall` |
| `total` | read before it has a value | `-Wall` |
| `"%d\n", 2.5` | `%d` given a `double` | `-Wall` |

Each message ends with the name of the individual warning in brackets, such as `[-Wsign-compare]`, and that name is also an option that turns on just that warning. On Ubuntu, gcc checks `printf` formats even without `-Wall`, so the last warning appears with no options at all; that is the only one. With `-Wall` you get three, and with `-Wall -Wextra` all five. The comparison deserves a second look: it is false, so the first `printf` never runs, because `n` is converted to `unsigned int` before the comparison and becomes 4294967295. [Conversions](/type-promotion-in-c#signed-unsigned-comparison) explains the rule.

Despite its name, `-Wall` enables a common set of warnings, and `-Wextra` adds more; options such as `-Wconversion` and `-Wshadow` are in neither. This series compiles every program with `gcc -std=c17 -Wall -Wextra` and treats each warning as a bug report. Adding `-Werror` turns warnings into errors, so a build with any warning fails; it is common in projects that keep their code warning-free. The `(void)argv;` line in `square.c` exists for the same reason: casting a parameter to `void` tells `-Wextra` that leaving it unused is intentional.

> [!SEE] Practice in See
> - [Reading a variable before setting it](see:lesson/uninitialised) steps through the case of `total` and shows the variable in red when it is read.
> - [A total that starts from rubbish](see:example/bugs/uninit-sum) is a sum with the same mistake, so you can find which line should have set the value.

<Quiz id="q6" />

## Undefined behaviour {#undefined-behaviour}

Some mistakes are caught by no step: the program compiles without a warning, links, runs and prints a wrong answer, or a different answer on another day. The C standard names the reason.

> [!DEFINITION] Four kinds of behaviour
> - **Defined:** the standard says exactly what happens.
> - **Implementation-defined:** each compiler chooses and documents what happens, such as the number of bytes in an `int`.
> - **Unspecified:** several outcomes are allowed and the compiler need not say which, such as whether `f()` or `g()` is called first in `f() + g()`.
> - **Undefined:** the standard places no requirements at all on what the program does.

Integer division by zero, signed integer overflow, reading an array outside its bounds and following a null pointer are all undefined behaviour. Undefined behaviour has two consequences. Nothing is required to report it, at compile time or at run time. And the optimiser may assume that it never happens, which can change what a program does in ways that look impossible from the source.

### Division by zero {#division-by-zero}

The program below divides 100 by a number taken from the command line, so the compiler cannot know the divisor. `atoi`, from `<stdlib.h>`, converts a string such as `"4"` into the `int` 4.

```c title="divide.c"
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char *argv[]) {
    if (argc < 2) {
        printf("usage: %s divisor\n", argv[0]);
        return 1;
    }
    int b = atoi(argv[1]);  /* "4" becomes the int 4 */
    printf("100 / %d = %d\n", b, 100 / b);
    return 0;
}
```

`./divide 4` prints `100 / 4 = 25`. The program compiles without a warning, yet `./divide 0` divides by zero, which is undefined behaviour. On x86-64 Linux the division instruction raises a hardware exception, the kernel stops the process with the signal `SIGFPE`, and bash reports `Floating point exception`, with exit status 136, which is 128 plus the signal number 8. The name is historical: `SIGFPE` covers every arithmetic error, including integer ones. This outcome belongs to the processor and the operating system, and the C standard does not promise it. On 64-bit ARM, for example, the integer division instruction returns 0 for a zero divisor and the program carries on with a wrong result. The fix is to test `b == 0` before dividing.

Floating-point division follows other rules. On systems that use IEEE 754 arithmetic, which is almost all of them, `1.0 / 0.0` gives infinity and `printf("%f")` prints `inf`. [Floating-Point Numbers](/know-your-floats-better#special-values) explains infinities and NaNs.

> [!DEEPER] Going deeper: when the compiler can see the zero
> If the divisor is a constant, as in `int q = 100 / 0;`, gcc warns `division by zero [-Wdiv-by-zero]` even without `-Wall`, and still builds the program. With `int zero = 0;` followed by `100 / zero`, there is no warning. Built without optimisation, that program stops with `SIGFPE` like `divide.c`. Built with `-O2`, gcc sees that `main` always divides by zero, and because that is undefined behaviour it replaces the body of `main` with a single trap instruction (`ud2` on x86-64); the program stops with `Illegal instruction` (`SIGILL`) and never reaches the division at all. Both outcomes are allowed, since the standard sets no requirement.

### Signed overflow and the optimiser {#signed-overflow}

The largest `int`, `INT_MAX` from `<limits.h>`, is 2147483647 on systems with a 32-bit `int`. Adding 1 to it is signed overflow, which is undefined behaviour. The function `bigger` below asks whether `x + 1` is larger than `x`.

```c title="overflow.c"
#include <limits.h>
#include <stdio.h>

int bigger(int x) {
    int y = x + 1;      /* overflows when x is INT_MAX */
    return y > x;
}

int main(int argc, char *argv[]) {
    (void)argv;
    int x = INT_MAX - 1 + argc;   /* INT_MAX with no arguments */
    printf("%d\n", bigger(x));
    return 0;
}
```

<SeeLink src="verify/see/overflow.c" label="Step through this in See" />

In See, the line that overflows also gets a run-time note.

Without optimisation, the processor adds 1 and the result wraps around to the most negative `int`, so `y > x` is false and the program prints 0. With `-O2`, the compiler reasons that if no overflow happens, $x + 1 > x$ is always true, and if overflow happens, nothing is required, so it compiles `bigger` into "return 1". Both programs are correct translations of the source, because the source has no defined meaning for this input. Unsigned arithmetic is different: it is defined to wrap around, as [Conversions](/type-promotion-in-c#overflow) shows.

The undefined behaviour sanitizer makes the compiler add checks that run with the program. With `-fsanitize=undefined`, each signed overflow and each division by zero is reported at run time with the file and line.

> [!REALRUN] On a real machine
> gcc on x86-64 Linux, building `overflow.c` three ways with `-std=c17 -Wall -Wextra`, none of which gives a warning. The last block is the `-O2` code for `bigger`, without directives.
>
> ```text
> $ gcc overflow.c -o overflow && ./overflow
> 0
> $ gcc -O2 overflow.c -o overflow && ./overflow
> 1
> $ gcc -fsanitize=undefined overflow.c -o overflow && ./overflow
> overflow.c:5:9: runtime error: signed integer overflow: 2147483647 + 1 cannot be represented in type 'int'
> 0
> bigger:
> 	endbr64
> 	movl	$1, %eax
> 	ret
> ```
>
> clang gives the same pair of answers, 0 without optimisation and 1 with `-O2`. On `divide.c`, the sanitizer reports `runtime error: division by zero` with the file and line, just before the process is stopped by `SIGFPE`.

The sanitizer checks only the operations that a run actually performs, so it finds a problem only when a test run reaches it. [Debugging with gdb](/simple-debugging-with-gdb#sanitizers) uses it together with the address sanitizer, and [Who Wins?](/who-wins) covers another famous source of undefined behaviour, modifying a variable twice in one expression, as in `i = i++ + 1`.

**Interview question.** A colleague says that `bigger` "works at `-O0` and is broken at `-O2`, so the optimiser has a bug". Is that right?

> [!SOLUTION] Show solution
> 1. With a 32-bit `int`, `INT_MAX` is $2^{31} - 1 = 2147483647$. With `x` equal to `INT_MAX`, the true sum does not fit in an `int`:
>
>    $$
>    \begin{aligned}
>    x + 1 &= (2^{31} - 1) + 1\\
>          &= 2^{31}\\
>          &> \texttt{INT\_MAX}
>    \end{aligned}
>    $$
>
>    so `x + 1` is signed overflow, which is undefined behaviour.
> 2. Undefined behaviour places no requirement on the program, so neither 0 nor 1 is "the" correct answer, and the optimiser is entitled to assume that the overflow never happens.
> 3. The bug is in the source. A version with defined behaviour avoids the addition, for example `return x < INT_MAX;`, which gives 0 for `INT_MAX` and 1 for every other value at every optimisation level.

<Quiz id="q7" />

## Code, data and bss: the size command {#size}

The `size` command shows how much memory the contents of an executable will need, split into three parts that become the lower regions of the running process. For each file it prints three columns and their total:

- **text**: machine code plus read-only data, such as string literals and `const` tables, and some read-only tables added by the linker;
- **data**: variables that start with a nonzero value, plus some writable tables from the linker;
- **bss**: variables that start at zero. Only their total size is recorded, the file stores no bytes for them, and the loader provides zero-filled memory.

The `dec` and `hex` columns give the total in decimal and hexadecimal. In the first real-machine box, `square.o` had 160 bytes of text and nothing else, and the linked `square` had more of everything, all of it added by the startup code and the linker.

To see the columns move, give a program a large array declared outside any function. Such a variable, often called a global, exists for the whole run of the program, and if it has no initial value it starts at zero. [Globals, extern, and static](/global-variables-are-one-of-a-kind#global-variables) covers these variables properly.

<details><summary>Full program</summary>

```c title="size_bss.c"
#include <stdio.h>

int table[1000];

int main(void) {
    printf("%d\n", table[0] + table[999]);
    return 0;
}
```

</details>

The program prints 0. With a 4-byte `int`, the array takes $1000 \times 4 = 4000$ bytes. Compared with the same program without the array, here is what changes for three versions of the declaration:

| Declaration | Column that grows | By about | Executable file grows by |
|---|---|---|---|
| `int table[1000];` | bss | 4000 | a few dozen bytes |
| `int table[1000] = {1};` | data | 4000 | about 4000 |
| `const int table[1000] = {1};` | text | 4000 | about 4000 |

The version with `= {1}` prints 1, and so does the `const` version. The bss row shows why that section exists: the array needs memory at run time and almost no space in the file. The extra bytes beyond 4000 in each column come from alignment padding and the slightly longer code of `main`.

The file is always larger than the sum that `size` reports, because it also holds the symbol table, headers and other information that is not loaded as program memory. `strip` removes the symbol table, which makes the file smaller and leaves all three `size` columns unchanged.

When the program runs, the loader maps text, data and bss into memory. Two more regions appear only at run time: the heap, from which `malloc` takes memory, and the stack, which holds the local variables of each function call. Neither appears in `size`, because neither exists in the file.

![A column of memory regions from low to high addresses: text, data, bss, heap, an unused gap and stack](figures/process-image.svg)

*Figure 3. A simplified process image: text, data and bss come from the executable, and the heap and the stack grow at run time.*

This picture is only a preview. [Scope, Lifetime, and Where Variables Live](/you-cannot-get-it-everywhere-scopes#memory-layout) is the home of the process memory layout and places each kind of variable in its region.

<Quiz id="q8" />

## Exercise: name the step {#exercise}

For each mistake below, name the step that reports it (preprocessing, compiling, linking or run time), or say that no step is required to report it. Assume a gcc of version 14 or later with `-std=c17 -Wall -Wextra` on 64-bit Linux.

1. `#include <stdlb.h>` instead of `#include <stdlib.h>`.
2. `int n = "12";`
3. `double area(double r);` is declared and called, but the definition is spelled `aera`.
4. `printf("%d\n", 100 / (argc - 1));` in a program run with no arguments.
5. A `static_assert` that tests whether `sizeof(int) == 8`.

> [!SOLUTION] Show solution
> 1. Preprocessing. The header file does not exist, so the preprocessor stops with a fatal error and nothing is compiled.
> 2. Compiling. A `char *` initialises an `int`, a constraint violation, which current gcc treats as an error.
> 3. Linking. The call compiles against the declaration, so the object file needs `area`, which nothing defines. The linker reports an undefined reference to `area`. Defining `aera` is not a problem in itself; that function is simply never used.
> 4. Run time, and undefined behaviour. With no arguments
>
>    $$
>    \text{argc} - 1 = 1 - 1 = 0
>    $$
>
>    so the program divides by zero. On x86-64 Linux the process is stopped by `SIGFPE`, but the C standard does not require any report.
> 5. Compiling. `int` has 4 bytes on 64-bit Linux, so the constant expression is false and compilation stops with `static assertion failed` and the message that the assertion carries.

Several answers in this chapter depended on how many bytes an `int` occupies and on what happens when a value does not fit in its type. [Data Types](/types-in-c) sets out the sizes and ranges of every basic type and what the C standard guarantees about them.
