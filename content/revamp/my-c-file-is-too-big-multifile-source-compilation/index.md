---
title: "Multi-File Programs: Header Files, Include Guards, and Makefiles"
slug: "my-c-file-is-too-big-multifile-source-compilation"
date: "2023-12-14T20:30:14.620Z"
updated: "2026-12-13"
description: "A C program grows into modules: headers that declare, source files that define, include guards that keep a header from being processed twice, and a Makefile that rebuilds only what changed."
tags: [c-programming, header-files, include-guards, separate-compilation, linking, makefile, make, build-systems]
series: "c-programming"
series_order: 21
teaches: [translation-units, header-vs-source-split, include-guards, separate-compilation, linking-object-files, extern-declarations-in-headers, make-targets-prerequisites-recipes, make-variables-automatic-vars, pattern-rules, phony-targets, auto-dependencies-mmd-mp, incremental-builds]
mentions: [object-files, nm, external-linkage, internal-linkage, static-functions, tentative-definitions, common-symbols, declarations-vs-definitions, include-search-paths, headers-vs-libraries, pragma-once, reserved-identifiers, link-time-optimization, compiler-warnings-wall-wextra, debug-info-g, enum-declaration, static-inline-functions, parallel-make, libraries-and-ldlibs]
prerequisites: [compile-time-versus-run-time, global-variables-are-one-of-a-kind, the-c-preprocessor]
merged_from: [my-c-file-is-too-big-multifile-source-compilation, do-you-really-understand-include, a-simple-makefile]
---

A C program in one file works until the file grows. Past a few thousand lines it is hard to navigate, two people editing it collide, and every change recompiles everything. Real projects are split into modules, usually a header that says what the module offers and a source file that implements it.

This chapter builds a temperature-conversion program from three modules, showing what the compiler sees when it compiles one file, what belongs in a header, how include guards stop a header being processed twice, and how a Makefile rebuilds only what an edit affects.

**Prerequisites:** [Compile Time vs Run Time](/compile-time-versus-run-time) for object files, linking and the `nm` tool; [Globals, extern, and static](/global-variables-are-one-of-a-kind) for external and internal linkage; [The C Preprocessor](/the-c-preprocessor) for `#include`, `#define` and `#ifndef`.

## The compiler sees one translation unit at a time {#translation-units}

Almost every rule in this chapter follows from one fact: when gcc compiles a `.c` file, it reads that file and the headers it includes, and nothing else.

The [preprocessor](/the-c-preprocessor#preprocessing-phase) runs first. It replaces each `#include` line with the named file's text, expands macros, and drops lines that conditionals such as `#ifndef` exclude. The result is a translation unit, which the compiler turns into an object file (`.o`): machine code plus a table of the names the code defines and the names it uses without defining. The linker then reads all the object files, connects each used name to its definition, and writes the executable.

![main.c and temp.c both include temp.h; gcc -c turns each into an object file; the linker joins main.o, temp.o and the C library into temps](figures/separate-compilation.svg)

*Figure 1. Each source file becomes its own translation unit and object file, and the linker joins the object files.*

> [!DEFINITION] Translation unit
> A translation unit is a source file together with every header it includes, directly or through other headers, after preprocessing. The compiler translates each one separately; a program is a set of translation units linked together.

Two consequences follow. A translation unit that calls a function must contain a declaration of it, because the compiler cannot look into another file for the parameter and return types. And the definition, the function's body, must exist in exactly one translation unit, giving the linker a single body to connect every call to.

Only names with external linkage take part in this matching. A function or file-scope variable declared `static` has internal linkage: the linker never connects it outside its own translation unit, so two files can each have a private `to_celsius` without a clash. [Globals, extern, and static](/global-variables-are-one-of-a-kind#linkage) covers linkage, and [Anatomy of a C Program](/structure-of-a-c-program#declarations-vs-definitions) the difference between a declaration and a definition.

<Quiz id="q1" />

## Splitting a program into a header and a source file {#header-and-source}

A program converts temperatures between Celsius, Fahrenheit and Kelvin. The conversion code is useful on its own, so it becomes a module, `temp`, whose interface goes in the header `temp.h`.

```c title="temp.h"
#ifndef TEMP_H
#define TEMP_H

enum scale { CELSIUS, FAHRENHEIT, KELVIN };

extern int conversions;

double convert(double t, enum scale from, enum scale to);

#endif
```

The first two lines and the last form an include guard, explained [later](#include-guards). Between them are three declarations: the type `enum scale`, which the module and its users both need ([Making Decisions](/if-you-are-bored-with-if-then-else-just-switch#enums) introduces enums); `extern int conversions;`, which declares the module's counter without creating it; and the prototype of `convert`, with its parameter and return types.

The implementation goes in `temp.c`.

<details><summary>Full program</summary>

```c title="temp.c"
#include "temp.h"

int conversions = 0;

static double to_celsius(double t, enum scale s) {
    switch (s) {
    case FAHRENHEIT: return (t - 32.0) * 5.0 / 9.0;
    case KELVIN:     return t - 273.15;
    default:         return t;
    }
}

static double from_celsius(double c, enum scale s) {
    switch (s) {
    case FAHRENHEIT: return c * 9.0 / 5.0 + 32.0;
    case KELVIN:     return c + 273.15;
    default:         return c;
    }
}

double convert(double t, enum scale from, enum scale to) {
    conversions++;
    return from_celsius(to_celsius(t, from), to);
}
```

</details>

This file holds the definitions: the counter `conversions` and the body of `convert` are created here, once. The two helpers are `static`, private to this file and absent from the header, so the module can change them later without breaking any caller.

The third file, `main.c`, uses the module.

```c title="main.c" id="main-v1"
#include <stdio.h>
#include "temp.h"

int main(void) {
    double f = convert(100.0, CELSIUS, FAHRENHEIT);
    double k = convert(100.0, CELSIUS, KELVIN);
    double c = convert(98.6, FAHRENHEIT, CELSIUS);

    printf("100 C = %.2f F\n", f);
    printf("100 C = %.2f K\n", k);
    printf("98.6 F = %.2f C\n", c);
    printf("conversions: %d\n", conversions);
    return 0;
}
```

<SeeLink src="verify/see/temps" label="Step through this in See" />

After preprocessing, `main.c`'s translation unit contains the enum, the `extern` declaration and the prototype, against which the compiler checks every call. The body of `convert` arrives at link time, from `temp.o`; both object files mention `convert` and `conversions`, but only `temp.o` defines them.

### Headers declare, libraries define {#headers-and-libraries}

`#include <stdio.h>` works the same way: `stdio.h` holds declarations, among them the prototype of `printf`, but no code. The compiled code lives in the C library, which gcc passes to the linker automatically. Other libraries must be named when linking, as `-lm` names the maths library `libm`; [Libraries and Linking](/what-is-the-c-library#headers-vs-libraries) explains how.

> [!DEEPER] Going deeper: where #include searches
> `#include` pastes whatever file it names; the `.h` suffix is only a convention. `"temp.h"` is searched for first in the directory of the including file and then along the `<stdio.h>` path, as [The C Preprocessor](/the-c-preprocessor#include) showed; gcc also has `-iquote` directories, searched only for the quoted form.

### Why temp.c includes its own header {#own-header}

`temp.c` needs `enum scale` from its header, but there is a second reason. With the header included, the compiler sees the prototype and the definition in one translation unit and compares them. If someone changes `convert` to take and return `float` and forgets the header, compiling `temp.c` stops with `conflicting types for 'convert'`, pointing at both lines. Without the include, each file would compile cleanly against its own idea of the function.

> [!DEEPER] Going deeper: declarations that disagree across files
> Suppose `main.c` skips the header and writes its own prototype, `int convert(int t, int from, int to);`. Both files compile without a warning, the link succeeds, and the program prints a wrong number: the linker matches names only, since symbol tables record no types, and the C standard makes the call undefined behaviour (on x86-64 the integers and the `double` even travel in different registers). Link-time optimisation, which shows the compiler all translation units at the end, can catch it: `gcc -O2 -flto` gives a `-Wlto-type-mismatch` warning for `convert`. The reliable defence is to declare each external name in exactly one header, included by the defining file and by every user.

## What belongs in a header {#what-goes-in-a-header}

A header is pasted into every translation unit that includes it, so everything in a header happens once per including file. That is harmless for declarations, which may be repeated, and harmful for definitions, which must occur once in the whole program.

| Put in a header | Keep in one source file |
|---|---|
| function prototypes | function definitions (bodies) |
| `extern` declarations of variables | variable definitions, with or without an initialiser |
| type definitions: `enum`, `struct`, `typedef` | `static` functions and variables private to the module |
| macros that callers use | |

For a global variable the pattern is fixed: declare it `extern` in the header and define it in exactly one source file, as `temp.h` and `temp.c` do with `conversions`. This is the one-definition rule from [Globals, extern, and static](/global-variables-are-one-of-a-kind#linker-errors): with no definition the linker reports an undefined reference, and with more than one the behaviour is undefined, and the GNU linker reports `` multiple definition of `conversions' ``.

The easiest way to get two definitions is to put one in a header. If the definition moved into `temp.h` as `int conversions = 0;` (and out of `temp.c`), both `main.c` and `temp.c` would contain a definition and the link would fail. Leaving `temp.c`'s definition in place fails earlier, when `temp.c` is compiled: `redefinition of 'conversions'`. Writing `int conversions;` in the header instead, with `temp.c` unchanged, also fails at the link with current gcc: that line is a [tentative definition](/global-variables-are-one-of-a-kind#tentative-definitions), which becomes a real definition at the end of the translation unit, so each object file defines the variable. Older compilers merged such definitions into one common symbol, which is why old code that defined globals in headers once linked; the fix is `extern` in the header.

A `static` variable in a header fails more quietly. With `static int conversions = 0;` in `temp.h` in place of the `extern` declaration, and the definition removed from `temp.c`, every translation unit gets its own private `conversions`. The program builds without a warning, `convert` increments `temp.c`'s copy, and `main` prints `main.c`'s copy, which is still 0.

For the same reason, do not `#include` a `.c` file. Its definitions would land in a second translation unit, and if the `.c` file is also compiled on its own, the program defines each of its functions twice.

> [!DEEPER] Going deeper: inline functions and repeated types
> - A small function meant to be inlined everywhere can be defined in a header as `static inline` ([The C Preprocessor](/the-c-preprocessor#macros-vs-alternatives) compares it with a macro); each translation unit gets its own private copy, which is allowed because the name has internal linkage. A plain `inline` definition in a header follows subtler rules: exactly one source file must also provide an external definition, for example with an `extern inline` declaration.
> - Two identical prototypes in one translation unit are fine. Before C23, two definitions of `enum scale`, or of a structure type from [Structures, typedef, and Unions](/you-need-structures#struct-definition), in the same scope are an error; C23 accepts a redefinition with identical content. A `typedef` may be repeated with the same type since C11.

<Quiz id="q2" />

## Compiling separately and linking {#separate-compilation}

With the code in three files, building takes three commands. `-c` tells gcc to compile one source file into an object file and stop; the last command passes the object files to the linker, which gcc runs.

```text output-of="sep_build"
$ gcc -std=c17 -Wall -Wextra -c temp.c
$ gcc -std=c17 -Wall -Wextra -c main.c
$ gcc main.o temp.o -o temps
$ ./temps
100 C = 212.00 F
100 C = 373.15 K
98.6 F = 37.00 C
conversions: 3
```

The first two commands are independent: `main.c` compiles without `temp.c`, because `temp.h`'s prototype is all it needs. That is the point of separate compilation: after an edit to `main.c`, only it is recompiled, and the link reuses the old `temp.o`; in a project of hundreds of files that turns minutes into seconds.

The single command `gcc main.c temp.c -o temps` also compiles two translation units and links them, but discards the object files, so every build recompiles everything.

The `nm` tool from [Compile Time vs Run Time](/compile-time-versus-run-time#object-files) lists an object file's table of names, one letter per name: `T` for a function defined here, `B` for a zero-initialised variable defined here, `U` for a name used but defined elsewhere, lower case for internal linkage. The two stages fail differently, as [One definition per program](/global-variables-are-one-of-a-kind#linker-errors) showed: a compiler error names a source file and line, and a linker error from `ld` names a symbol, with `undefined reference` when no object file or library defines it and `multiple definition` when more than one does.

> [!REALRUN] On a real machine
> gcc on x86-64 Linux. `nm` shows both helpers as local (`t`) and that `main.o` needs `convert` and `conversions` from elsewhere, so linking `main.o` alone fails. The linker output is abridged: its path is shortened to `ld`, two unrelated warnings are omitted, and `...` marks two more lines like the first.
>
> ```text output-of="realrun_nm"
> $ nm temp.o
> 0000000000000000 B conversions
> 00000000000000ce T convert
> 0000000000000067 t from_celsius
> 0000000000000000 t to_celsius
> $ nm main.o
>                  U conversions
>                  U convert
> 0000000000000000 T main
>                  U printf
> $ gcc main.o -o temps
> ld: main.o: in function `main':
> main.c:(.text+0x23): undefined reference to `convert'
> ...
> ld: main.c:(.text+0xd1): undefined reference to `conversions'
> collect2: error: ld returned 1 exit status
> ```
>
> `printf` is also `U` in `main.o`, but it causes no error, because the linker finds it in the C library.

**Interview question.** A student builds the program with `gcc main.c -o temps` and gets an error. Which stage reports it, what does it say, and what are two ways to fix the build?

> [!SOLUTION] Show solution
> 1. The compiler is satisfied: `main.c` includes `temp.h`, so every use of `convert` and `conversions` matches a declaration.
> 2. The linker receives one object file and the C library. Of the three names that `main.o` needs, the C library supplies one, which leaves
>
>    $$
>    3 - 1 = 2
>    $$
>
>    names undefined, so `ld` reports `` undefined reference to `convert' `` and `` undefined reference to `conversions' ``.
> 3. One fix is to name both sources, `gcc main.c temp.c -o temps`. The other is to compile `temp.c` with `-c` and link both object files, `gcc main.o temp.o -o temps`.

> [!SEE] Practice in See
> - [A program in two .c files](see:lesson/two-files) steps through a call that crosses from one file into the other.
> - [extern and static](see:lesson/extern-static) shows which names the other file can reach and which stay private.
> - [A stack module with hidden data](see:example/multifile/stack-module) keeps its storage inside one file and offers only a header.

<Quiz id="q3" />

## Include guards {#include-guards}

Headers often include other headers. A second module, `report`, prints one table row per temperature. Its function takes an `enum scale`, so its header includes `temp.h`.

```c title="report.h"
#ifndef REPORT_H
#define REPORT_H

#include "temp.h"

void print_row(double t, enum scale from);

#endif
```

The new `main.c` calls `print_row` and prints `conversions`, so it includes both headers, and `temp.h` reaches its translation unit twice: through `report.h` and directly.

<details><summary>Full program</summary>

```c title="report.c"
#include <stdio.h>
#include "report.h"

void print_row(double t, enum scale from) {
    double c = convert(t, from, CELSIUS);
    double f = convert(t, from, FAHRENHEIT);
    double k = convert(t, from, KELVIN);

    printf("%8.2f C %8.2f F %8.2f K\n", c, f, k);
}
```

```c title="main.c" id="main-v2"
#include <stdio.h>
#include "report.h"
#include "temp.h"

int main(void) {
    print_row(-40.0, CELSIUS);
    print_row(37.0, CELSIUS);
    print_row(212.0, FAHRENHEIT);
    printf("conversions: %d\n", conversions);
    return 0;
}
```

`temp.h` and `temp.c` are unchanged. Built with `gcc main.c temp.c report.c -o prog` and the same warning options, the program prints:

```text output-of="stage2"
  -40.00 C   -40.00 F   233.15 K
   37.00 C    98.60 F   310.15 K
  100.00 C   212.00 F   373.15 K
conversions: 9
```

</details>

<SeeLink src="verify/see/report" label="Step through this in See" />

Without its guard, `temp.h` would put `enum scale` into that translation unit twice. Built with `-std=c17`, as throughout this chapter, gcc rejects `main.c` with `redeclaration of 'enum scale'`, followed by `redeclaration of enumerator 'CELSIUS'` and likewise for the other two constants. `temp.c` and `report.c` still compile, since each receives `temp.h` once. The repeated prototype and `extern` declaration are harmless; the repeated type definition is what breaks. C23, the default dialect of recent gcc versions, accepts an identical repeated enum, but a header that defines a function, for example as `static inline`, still fails without a guard, so guards remain standard practice.

The guard makes the second copy disappear. The first time the preprocessor reaches `temp.h` in a translation unit, `TEMP_H` is undefined, so [`#ifndef TEMP_H`](/the-c-preprocessor#conditional-compilation) is true, the lines up to `#endif` are kept, and `#define TEMP_H` defines the macro. The next time, `TEMP_H` is defined, so everything up to `#endif` is skipped.

![The preprocessor walks main.c: report.h is kept and pulls in temp.h, which is kept; the later include of temp.h is skipped because TEMP_H is defined](figures/include-guard-trace.svg)

*Figure 2. In main.c's translation unit, the first inclusion of temp.h defines TEMP_H, and the second is skipped.*

Each `.c` file is preprocessed from a clean state, so a guard works within one translation unit only. That is what the program needs: `main.c` sees `enum scale` once, and `temp.c` and `report.c` each get their own copy. It is also why a guard cannot prevent a `multiple definition` error: a variable defined in a header is still defined once per translation unit.

Some conventions make guards reliable:

- Name the macro after the file, as in `TEMP_H`, with a project prefix in larger code bases, because two headers with the same guard name silently exclude each other.
- Avoid names such as `_TEMP_H` or `__TEMP_H__`. The C standard [reserves](/structure-of-a-c-program#reserved-identifiers) names that begin with an underscore followed by a capital letter or by a second underscore for the compiler and the library.
- Make every header self-contained, including whatever it needs, as `report.h` includes `temp.h`. Including a module's own header first in its `.c` file tests this.
- Include what you use. `main.c` uses `conversions` and `CELSIUS`, so it includes `temp.h` itself and still compiles if `report.h` stops including it.

> [!DEEPER] Going deeper: #pragma once and how fast guards are
> `#pragma once` at the top of a header asks the compiler to process that file once per translation unit, with no macro to name. gcc, clang and Microsoft's compiler support it, but the C standard does not define it, and the compiler must decide whether two paths name the same file, which can fail with copies, symbolic links or network file systems. Guards depend only on the macro name.
>
> Guards also cost almost nothing: gcc notices a header wholly inside one `#ifndef` ... `#endif` pair and, once the macro is defined, does not reopen the file. The `gcc -E` output of `main.c` enters `temp.h` once, through `report.h`.

**Question.** In the three-module program, how many translation units contain the text of `temp.h`, how many times does `enum scale` appear in `main.c`'s translation unit, and how many definitions of `conversions` does the linker see?

> [!SOLUTION] Show solution
> 1. `main.c` includes `temp.h` (twice), `temp.c` directly, and `report.c` through `report.h`, so all three translation units contain its text.
> 2. `temp.h` reaches `main.c`'s unit twice, and the guard skips the second copy, so the number of copies of `enum scale` in that unit is
>
>    $$
>    2 - 1 = 1
>    $$
>
> 3. `temp.h` holds only the declaration `extern int conversions;`, so its three copies define nothing; the linker sees exactly one definition, `int conversions = 0;` in `temp.c`.

> [!SEE] Practice in See
> - [Include guards](see:lesson/include-guards) follows the preprocessor as the second copy of a header is skipped.
> - [Include guards stop double definitions](see:example/multifile/include-guards) is the same idea in a program that fails without the guard.

<Quiz id="q4" />

## Building with make {#make}

Working out by hand which object files an edit made out of date is error-prone, and a mistake gives a program built from old and new pieces. The `make` tool does that bookkeeping: it reads a `Makefile` that says how each file is built from others, compares modification times, and runs only the commands needed. This section describes GNU make.

### Rules: targets, prerequisites and recipes {#make-rules}

A Makefile is a list of rules. Each rule names a target (the file to build), a colon and its prerequisites (the files it is built from), and below that the recipe, the commands that build it.

> [!DEFINITION] When make runs a recipe
> To bring a target up to date, make first brings each prerequisite up to date, recursively. It then runs the target's recipe if the target does not exist or any prerequisite has a later modification time. Running `make` with no arguments builds the first target in the file, not counting special targets such as `.PHONY` and pattern rules.

Here is a first Makefile for the three-module program, with one rule per file.

```makefile title="Makefile" id="makefile-v1"
prog: main.o temp.o report.o
	gcc main.o temp.o report.o -o prog

main.o: main.c
	gcc -std=c17 -Wall -Wextra -c main.c

temp.o: temp.c
	gcc -std=c17 -Wall -Wextra -c temp.c

report.o: report.c
	gcc -std=c17 -Wall -Wextra -c report.c

clean:
	rm -f prog *.o
```

Every recipe line must begin with a tab character. If an editor turns the tab into spaces, make stops at the first recipe line with `*** missing separator.  Stop.`, adding the hint `did you mean TAB instead of 8 spaces?` when there are exactly eight.

The first `make` finds no `prog` and runs all four commands. A second `make` prints `make: 'prog' is up to date.`. After an edit to `temp.c`, make recompiles it, which makes `temp.o` newer than `prog`, so it relinks; `main.c` and `report.c` are left alone.

This Makefile has a flaw: `main.o` depends on everything `main.c` includes, and the rules do not say so. Suppose `temp.h` is edited to list `KELVIN` first, then `CELSIUS` and `FAHRENHEIT`. `make` still reports `'prog' is up to date`. When `main.c` is later touched, make recompiles only `main.c`. The new `main.o` numbers the scales one way, the old `temp.o` and `report.o` the other, and the program prints wrong values with no error:

| Row | Correct output | Output of the mixed build |
|---|---|---|
| `print_row(-40.0, CELSIUS)` | -40.00 C, -40.00 F, 233.15 K | -40.00 C, -40.00 F, 233.15 K |
| `print_row(37.0, CELSIUS)` | 37.00 C, 98.60 F, 310.15 K | 2.78 C, 37.00 F, 275.93 K |
| `print_row(212.0, FAHRENHEIT)` | 100.00 C, 212.00 F, 373.15 K | -61.15 C, -78.07 F, 212.00 K |

`main.o` passes `CELSIUS` as 1, which the old code reads as `FAHRENHEIT`, and `FAHRENHEIT` as 2, which it reads as `KELVIN`. The first row looks right only because -40 is the same in Celsius and Fahrenheit. `make clean` followed by `make` repairs the program; the lasting fix is to list the headers as prerequisites, which [a later section](#auto-dependencies) automates.

**Question.** With the Makefile above, `prog`, `main.o`, `temp.o` and `report.o` were all built at minute 0. At minute 5 you edit `temp.h`, at minute 10 you edit `main.c`, and at minute 12 you run `make`. Which commands run?

> [!SOLUTION] Show solution
> 1. make starts with `prog` and first updates its prerequisites. For `main.o`, the only prerequisite is `main.c`, and the modification times are
>
>    $$
>    \begin{aligned}
>    t(\texttt{main.c}) &= 10\\
>    t(\texttt{main.o}) &= 0
>    \end{aligned}
>    $$
>
>    The prerequisite is newer, so make runs `gcc -std=c17 -Wall -Wextra -c main.c`, and `main.o` now has time 12.
> 2. `temp.o` and `report.o` depend only on `temp.c` and `report.c`, unchanged since minute 0, so neither is rebuilt. The edit to `temp.h` at minute 5 is invisible, because no rule mentions `temp.h`.
> 3. `prog` (time 0) is now older than `main.o` (time 12), so make relinks. Two commands run in total, giving the mixed build from the table above.

<Quiz id="q5" />

### Variables, automatic variables and pattern rules {#make-variables}

The first Makefile repeats the compiler and its options in every rule and needs a rule per source file. Variables and a pattern rule remove the repetition; this version also marks targets that are not files and tracks header dependencies, both explained next.

```makefile title="Makefile" id="makefile-v2"
CC       = gcc
CFLAGS   = -std=c17 -Wall -Wextra -g
CPPFLAGS = -MMD -MP
LDLIBS   =

SRCS = main.c temp.c report.c
OBJS = $(SRCS:.c=.o)
DEPS = $(SRCS:.c=.d)

.PHONY: all clean

all: prog

prog: $(OBJS)
	$(CC) $(LDFLAGS) $^ $(LDLIBS) -o $@

%.o: %.c
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

clean:
	$(RM) prog $(OBJS) $(DEPS)

-include $(DEPS)
```

A line such as `CC = gcc` defines a variable, and `$(CC)` substitutes its value. The names here are the conventional ones that make's built-in rules also use:

- `CC` is the C compiler.
- `CFLAGS` holds compiler options: the standard, the warnings, and `-g`, which stores debugging information for [gdb](/simple-debugging-with-gdb#compile-with-debug-info).
- `CPPFLAGS` holds options for the preprocessor, such as `-I` directories, `-D` macro definitions and the dependency options `-MMD -MP`.
- `LDFLAGS` holds linker options, such as `-L` directories, and `LDLIBS` the libraries, such as `-lm`, placed after the object files for the reason given in [Libraries and Linking](/what-is-the-c-library#link-order); `-lname` links `libname`.

`$(SRCS:.c=.o)` is a substitution reference: it replaces a trailing `.c` with `.o` in each word of `SRCS`, so `OBJS` is `main.o temp.o report.o`, and adding a module means adding one name to `SRCS`. `$(RM)` is predefined as `rm -f`. A variable can be overridden for one run, as in `make CFLAGS='-std=c17 -O2'`.

Inside a recipe, automatic variables refer to the parts of the rule being applied:

| Variable | Meaning | In `prog: main.o temp.o report.o` |
|---|---|---|
| `$@` | the target | `prog` |
| `$<` | the first prerequisite | `main.o` |
| `$^` | all prerequisites, duplicates removed | `main.o temp.o report.o` |
| `$?` | prerequisites newer than the target | only the ones that changed |

The rule `%.o: %.c` is a pattern rule: `%` matches any non-empty stem, so it builds `temp.o` from `temp.c`, `main.o` from `main.c`, and so on. Applied to `temp.o`, `$<` is `temp.c` and `$@` is `temp.o`, so the recipe becomes `gcc` with the options `-MMD -MP -std=c17 -Wall -Wextra -g`, then `-c temp.c -o temp.o`.

> [!DEEPER] Going deeper: built-in rules, warnings, = and :=, and one shell per line
> - GNU make already has a built-in rule of this kind: with no `%.o` rule of your own, it compiles `x.c` into `x.o` with a command equivalent to `$(CC) $(CFLAGS) $(CPPFLAGS) -c`, where `CC` defaults to `cc`. Writing the rule yourself makes the command visible.
> - `-Wall` turns on a common set of warnings, though not all: `-Wextra` adds more, such as unused function parameters, and `-Wconversion` and `-Wshadow` are separate again.
> - `A = $(B)` is recursively expanded: make stores the text `$(B)` and expands it each time `A` is used, so `A` sees whatever `B` holds then, even if `B` is defined further down. `A := $(B)` is simply expanded: `$(B)` is expanded once, at the assignment. `?=` assigns only if the variable has no value yet, and `+=` appends.
> - Each recipe line runs in its own shell, so `cd build` has no effect on the next line; write `cd build && gcc ...` on one line.
> - A line starting with `@` is not echoed before it runs, and a line starting with `-` lets make continue when the command fails.

<Quiz id="q6" />

### Phony targets {#phony-targets}

The targets `all` and `clean` name actions and do not correspond to files. No recipe creates a file called `clean`, so its recipe runs every time it is requested.

That breaks if a file called `clean` appears in the project directory. Without the `.PHONY` line, `make clean` finds the target present, with no prerequisites that could be newer, prints `make: 'clean' is up to date.` and deletes nothing. `.PHONY: all clean` tells make that these targets are not files, so their recipes run whenever requested. It also saves make from searching its implicit rules for a way to build them.

`all`, the first target, is what a plain `make` builds. It names everything the project builds; a project with two programs lists both.

<Quiz id="q7" />

### Header dependencies with -MMD and -MP {#auto-dependencies}

The stale build above happened because the Makefile did not know which headers each object file depends on. Lists written by hand go stale when someone adds an `#include` and forgets the Makefile. The compiler, which reads the includes anyway, can write them itself.

The option `-MMD` makes gcc write a small makefile next to each object file while it compiles. For `main.o` it writes `main.d`:

```text output-of="deps_main_d"
main.o: main.c report.h temp.h
report.h:
temp.h:
```

The first line is a rule with no recipe: it adds `report.h` and `temp.h` to the prerequisites of `main.o`, and the pattern rule still supplies the command. `-MMD` lists the project's own headers but not system headers such as `stdio.h`, which `-MD` would include.

The last two lines come from `-MP`, which adds an empty rule for each header; they matter when a header is renamed or deleted. Suppose `temp.h` becomes `tempconv.h` and every `#include` is updated. The old `main.d` still says `main.o` needs `temp.h`. Without `-MP`, make has no rule to create the missing `temp.h`, so it stops with `No rule to make target 'temp.h'`, needed by `main.o`, until the `.d` files are deleted by hand. With `-MP`, the empty rule `temp.h:` makes the missing file a target that is simply out of date, so make rebuilds `main.o`, and the compiler writes a new `main.d` naming `tempconv.h`.

The Makefile's last line, `-include $(DEPS)`, reads the `.d` files, and the leading `-` ignores those that do not exist yet. That loses nothing on the first build, when every object file is built anyway; afterwards each compile rewrites its own `.d` file, so the lists stay current.

> [!REALRUN] On a real machine
> GNU make with gcc on x86-64 Linux, using the second Makefile. The first `make` builds everything, a second has nothing to do, and after `touch report.h`, which only updates its modification time, make recompiles the two files that include it and relinks. The two spaces after `gcc` in the link line come from the empty `LDFLAGS`.
>
> ```text output-of="realrun_make"
> $ make
> gcc -MMD -MP -std=c17 -Wall -Wextra -g -c main.c -o main.o
> gcc -MMD -MP -std=c17 -Wall -Wextra -g -c temp.c -o temp.o
> gcc -MMD -MP -std=c17 -Wall -Wextra -g -c report.c -o report.o
> gcc  main.o temp.o report.o  -o prog
> $ make
> make: Nothing to be done for 'all'.
> $ touch report.h
> $ make
> gcc -MMD -MP -std=c17 -Wall -Wextra -g -c main.c -o main.o
> gcc -MMD -MP -std=c17 -Wall -Wextra -g -c report.c -o report.o
> gcc  main.o temp.o report.o  -o prog
> ```
>
> `temp.o` was not rebuilt, because `temp.d` lists only `temp.c` and `temp.h`.

## Incremental builds {#incremental-builds}

With the dependency lists in place, make performs incremental builds: after an edit it rebuilds exactly the targets that depend, directly or indirectly, on the edited file. Figure 3 shows the graph make builds from the Makefile and the three `.d` files, and the path of an edit to `report.h`.

![Dependency graph: prog depends on main.o, report.o and temp.o; an edit to report.h rebuilds main.o and report.o and relinks prog, while temp.o is kept](figures/make-dependency-graph.svg)

*Figure 3. An edit to report.h rebuilds the two object files that depend on it and relinks prog; temp.o is kept.*

A widely included header is expensive to change: all three source files include `temp.h`, so touching it recompiles everything, while an edit inside one `.c` file recompiles one. `make -n` prints the commands without running them. `make -j4` runs up to four recipes at once; the compiles are independent, and the link waits for all the object files.

**Question.** Suppose each compile takes 10 seconds and the link takes 2 seconds, and make runs one command at a time. How long does `make` take after an edit to `temp.c`, to `report.h`, and to `temp.h`?

> [!SOLUTION] Show solution
> 1. An edit to `temp.c` makes only `temp.o` out of date, so make runs one compile and the link:
>
>    $$
>    1 \times 10 + 2 = 12 \text{ s}
>    $$
>
> 2. `report.h` is a prerequisite of `main.o` and `report.o` (Figure 3), so make runs two compiles and the link:
>
>    $$
>    2 \times 10 + 2 = 22 \text{ s}
>    $$
>
> 3. `temp.h` is a prerequisite of all three object files, through `main.d`, `report.d` and `temp.d`, so every file is recompiled:
>
>    $$
>    3 \times 10 + 2 = 32 \text{ s}
>    $$
>
> 4. With `make -j3`, the three compiles in the last case could run at once on three free cores, and the build would take about $10 + 2 = 12$ seconds.

> [!DEEPER] Going deeper: what make cannot see
> make knows only files and their modification times. Running `make CFLAGS='-std=c17 -O2'` after a normal build reports `Nothing to be done for 'all'`, because no file changed, so run `make clean` before building with new flags. Editing the Makefile rebuilds nothing unless `Makefile` is listed as a prerequisite. A clock that jumps backwards, or files copied with old times, can make a target look up to date, and with `make -j` a missing dependency can make a build fail only sometimes.

<Quiz id="q8" />

## Exercise: split a program and write its Makefile {#exercise-split}

A single file `rect.c` contains `main` and two functions, `int area(int w, int h)`, which returns `w * h`, and `int perimeter(int w, int h)`, which returns `2 * (w + h)`. `main` prints `area 12, perimeter 14` for a 3 by 4 rectangle. Split it into a module `rect` (a header and a source file) and a `main.c`, adapt the second Makefile so that it builds a program called `shapes`, and say which commands `make` runs after an edit to `rect.h`.

> [!SOLUTION] Show solution
> 1. The header declares the two functions and has a guard. `rect.c` includes it and keeps the two definitions; `main.c` includes `<stdio.h>` and `"rect.h"` and keeps `main`.
>
>    ```c title="rect.h"
>    #ifndef RECT_H
>    #define RECT_H
>
>    int area(int w, int h);
>    int perimeter(int w, int h);
>
>    #endif
>    ```
>
> 2. In the Makefile only the file list and the program name change: `SRCS` becomes `main.c rect.c`, and `prog` becomes `shapes` in three places: in `all: shapes`, in the rule `shapes: $(OBJS)` and in the `clean` recipe. The pattern rule, the variables and `-include $(DEPS)` stay.
> 3. The program still prints the same line, because the functions are unchanged. With area $A$ and perimeter $P$:
>
>    $$
>    \begin{aligned}
>    A &= 3 \times 4 = 12\\
>    P &= 2(3 + 4) = 14
>    \end{aligned}
>    $$
>
> 4. Both `main.c` and `rect.c` include `rect.h`, so `main.d` and `rect.d` list it, and an edit to `rect.h` makes both object files out of date: two compiles, then the link of `shapes`.

The temperature program passed single values between its modules. [Arrays](/introduction-to-arrays) covers storing many values of one type side by side, as a module needs to keep a table of readings.
