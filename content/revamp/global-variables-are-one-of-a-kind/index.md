---
title: "Globals, extern, and static: Linkage Across Files"
slug: "global-variables-are-one-of-a-kind"
date: "2023-12-30T05:45:20.634Z"
updated: "2026-12-13"
description: "A variable declared outside every function lives for the whole run and can be shared between files. This chapter explains linkage: how extern shares one global across files, how static keeps a name private to its file, and which compiler and linker errors enforce the rules."
tags: [c-programming, global-variables, extern, static, linkage, tentative-definitions, linker-errors]
series: "c-programming"
series_order: 19
teaches: [global-variables, external-linkage, internal-linkage, no-linkage, extern-declaration-vs-definition, tentative-definitions, one-definition-per-program, static-functions, linker-errors, when-to-avoid-globals]
mentions: [file-scope, block-scope, static-storage-duration, static-local-variables, shadowing, translation-units, object-files, nm, bss-segment, data-segment, common-symbols, link-time-optimisation, reserved-identifiers, header-files, data-race, encapsulation]
prerequisites: [you-cannot-get-it-everywhere-scopes, compile-time-versus-run-time, how-do-functions-work-in-c]
merged_from: [global-variables-are-one-of-a-kind, let-only-one-global-live-the-extern-keyword, need-globals-without-name-collisions-static-at-file-level]
---

A program that grows past one source file runs into two questions at once. How can a function in one file use a variable that another file defines, and how can a file keep its own helper variables and functions from clashing with names chosen in other files? C answers both with one property of a name, its linkage.

[Scope, Lifetime, and Where Variables Live](/you-cannot-get-it-everywhere-scopes) gave every declared name a scope, the region of the source text where the name can be used, and every object a storage duration, the part of the run during which it exists. Linkage is the third property. It decides whether two declarations of the same name, in the same file or in different files, refer to the same object or function. This chapter starts with variables declared outside every function, then shares one of them between two files with `extern`, makes names private with `static`, and ends with the errors the compiler and the linker report when the rules are broken.

**Prerequisites:** [Scope, Lifetime, and Where Variables Live](/you-cannot-get-it-everywhere-scopes) for file scope, block scope and static storage duration; [Compile Time vs Run Time](/compile-time-versus-run-time#object-files) for object files, `gcc -c`, `nm` and the link step; [Functions and the Call Stack](/how-do-functions-work-in-c#prototypes) for function declarations and prototypes.

## Variables declared outside every function {#global-variables}

Some data belongs to the whole program rather than to one call of one function: a counter of how often something happened, a limit read once at startup, a table that many functions consult. Passing such a value through every function that needs it works, but it can mean threading a parameter through functions that never use it themselves.

A variable declared outside every function is what most programmers call a global variable. The C standard does not use the word "global"; it describes such a variable by three properties, each of which matters below.

1. It has file scope: its name can be used from the point where it is declared to the end of the file.
2. It has static storage duration: the object exists for the whole run of the program, and it is initialised before `main` starts.
3. Unless the keyword `static` says otherwise, it has external linkage: other files can refer to the same object.

The program below declares two such variables and uses them from two functions.

```c title="globals.c"
#include <stdio.h>

int calls;               /* no initializer: starts at 0 */
int limit = 3;

void visit(void) {
    calls++;
    if (calls > limit)
        printf("visit %d is over the limit\n", calls);
}

int main(void) {
    printf("calls = %d, limit = %d\n", calls, limit);
    for (int i = 0; i < 4; i++)
        visit();
    printf("calls = %d\n", calls);
    return 0;
}
```

<SeeLink src="verify/see/globals.c" label="Step through this in See" />

It prints `calls = 0, limit = 3`, then `visit 4 is over the limit`, then `calls = 4`. Neither `visit` nor `main` receives `calls` as a parameter; both read and write the one object directly.

The rules of [static storage](/you-cannot-get-it-everywhere-scopes#static-storage) from the previous chapter apply. With no initialiser the object starts as zero, which is why `calls` is 0 without an `= 0`, while a local variable without an initialiser holds an indeterminate value. The initialiser must be a constant expression, so `int limit = read_limit();` at file scope does not compile. And the object keeps its value across calls, so every change made in `visit` is still there when `main` reads it.

As [the previous chapter](/you-cannot-get-it-everywhere-scopes#memory-layout) showed, the compiler usually places an initialised object with static storage duration in the `.data` section of the program and a zero-initialised one in `.bss`, which takes no space in the executable file and is filled with zeros when the program is loaded. Here `limit` goes to `.data` and `calls` to `.bss`.

> [!SEE] Practice in See
> - [Globals in .data and .bss](see:lesson/data-bss) shows the two kinds of global side by side in memory.
> - [Zero for free: .bss versus .data](see:example/memory/bss-and-data) compares a global that starts at zero with one that has an initial value.
> - [Same name, three different variables](see:example/functions/scope-shadowing) follows a global, a local and an inner-block local that share one name.

### Visible from the declaration onward {#declaration-point}

File scope starts where the declaration is, so a function written above the declaration cannot use the name. If `show` uses `total` and `int total = 5;` appears only after `show`, gcc stops with an error that says `'total' undeclared` and adds that this is the first use in the function. The object would exist for the whole run, but the name is not yet in scope at that point of the text. The usual fix is to declare globals near the top of the file. The same rule makes a global usable in another file only after that file declares it, which is the job of `extern` in the [section on sharing](#extern).

> [!NOTE]
> A local variable with the same name as a global hides the global inside its block, as the [shadowing rules](/you-cannot-get-it-everywhere-scopes#shadowing) of the previous chapter describe. The section on [`extern` inside a function](#block-extern) shows how to reach the hidden global anyway.

<Quiz id="q1" />

## Linkage: does this name mean the same thing elsewhere? {#linkage}

Every `.c` file is compiled on its own. The compiler sees one source file together with the headers it includes, a unit the C standard calls a [translation unit](/my-c-file-is-too-big-multifile-source-compilation#translation-units), and produces one object file. When two translation units both mention `count`, something has to decide whether they mean one object or two. That decision is the linkage of the name.

![Three panels. External linkage: a.c's int count = 0 and b.c's extern int count both lead to one object at 1000. Internal linkage: each file's static int count is its own object, at 1000 and 1004. No linkage: local count variables in f and g are separate objects in their frames.](figures/linkage-kinds.svg)

*Figure 1. The same name with external, internal and no linkage.*

> [!DEFINITION] Linkage
> An identifier with **external linkage** denotes the same object or function in every translation unit of the program that declares it with external linkage. An identifier with **internal linkage** denotes the same object or function throughout one translation unit, and different translation units get different entities. An identifier with **no linkage** denotes a unique entity: each declaration creates its own.

Scope and linkage answer different questions. Scope asks where in the text a name can be used. Linkage asks whether two declarations of a name, possibly in different files, refer to the same entity. A file-scope variable declared `static` still has file scope; `static` changes only its linkage, from external to internal.

The kind of linkage follows from where a name is declared and which storage-class keyword, if any, the declaration uses:

| Declaration | Where | Linkage |
|---|---|---|
| `int n;` or `int n = 1;` | outside every function | external |
| `int f(void);` | anywhere | external, unless an earlier declaration made it internal |
| a definition of `f` | outside every function | external, unless an earlier declaration made it internal |
| `static int n;` or `static int f(void)` | outside every function | internal |
| `extern int n;` | anywhere | the linkage of an earlier visible declaration that has linkage; otherwise external |
| `int n;` or `static int n;` | inside a block | none |
| function parameters | parameter list | none |

Names that are not objects or functions, such as `typedef` names, structure tags, enumeration constants and `goto` labels, also have no linkage.

The table explains a classic interview question about the two meanings of `static`. Inside a block, `static` gives a variable static storage duration, so it keeps its value between calls, and the variable has no linkage. Outside every function, every variable already has static storage duration, and `static` gives the name internal linkage instead.

<Quiz id="q2" />

## Sharing one variable between files with extern {#extern}

Suppose a counter lives in its own file, together with the function that advances it, and `main` in another file wants to read and adjust the same counter. Two separate files must name one object, and exactly one of them must create it.

The file `counter.c` creates the object and defines `tick`:

```c title="counter.c"
int count = 0;           /* the definition: storage lives here */

void tick(void) {
    count++;
}
```

The file `main.c` only announces that `count` and `tick` exist somewhere in the program:

```c title="main.c"
#include <stdio.h>

extern int count;        /* a declaration: defined elsewhere */
void tick(void);         /* a function declaration is extern already */

int main(void) {
    tick();
    tick();
    count += 10;
    printf("count = %d\n", count);
    tick();
    printf("count = %d\n", count);
    return 0;
}
```

<SeeLink src="verify/see/extern" label="Step through this in See" />

Compile each file into an object file with `gcc -c counter.c` and `gcc -c main.c`, then link them with `gcc main.o counter.o -o program` (or give both `.c` files to a single `gcc` command, which does the same steps). The program prints `count = 12` and then `count = 13`: two ticks, plus 10 in `main`, plus one more tick. Every access in both files reaches the same `int`.

### Declarations and definitions {#declaration-vs-definition}

The two files use `count` in two different ways. A declaration tells the compiler that a name exists and what its type is, so that code using the name can be compiled. A definition is a declaration that also creates the entity: for a variable it sets aside storage, and for a function it supplies the body. A name can be declared many times, but in the whole program an object or function with external linkage has one definition.

| Line outside every function | What it is |
|---|---|
| `extern int count;` | declaration only, no storage |
| `int count = 0;` | definition |
| `int count;` | tentative definition, explained [below](#tentative-definitions) |
| `extern int count = 0;` | definition: the initialiser wins, and compilers warn |
| `void tick(void);` | function declaration; `extern` is implied |
| `void tick(void) { count++; }` | function definition |

A function declaration without a body is always just a declaration, so writing `extern void tick(void);` is legal but adds nothing. For variables the keyword matters, because `int count;` on its own would be a tentative definition and would create storage. If a file both declares `extern int count;` and later defines `int count = 0;`, the two lines agree and the file is fine; this is exactly what happens when a file includes a header that declares its own globals.

When `main.c` is compiled, the compiler does not know where `count` will live. It emits code that refers to the symbol `count` and records in `main.o` that the symbol is needed but not defined there. The object file `counter.o` records that it defines `count` and `tick`. The linker matches the needs of one object file with the definitions in the others and fixes every reference to point at the single object.

![main.o's undefined count and tick symbols are matched by arrows to counter.o's definitions; both object files feed the linker, which makes one program where count is one int at address 1000.](figures/extern-linker.svg)

*Figure 2. The linker resolves each undefined symbol to the one definition.*

> [!REALRUN] On a real machine
> The `nm` tool from GNU binutils lists the symbols of an object file. `U` means used but undefined here, `B` means defined in `.bss`, and `T` means defined in the code section, `.text`. The numbers are offsets within each section of the object file.
>
> ```text
> $ nm counter.o
> 0000000000000000 B count
> 0000000000000000 T tick
> $ nm main.o
>                  U count
> 0000000000000000 T main
>                  U printf
>                  U tick
> ```
>
> `count` appears as `B` even though the source says `= 0`: gcc places an object initialised to zero in `.bss`. After linking, `nm program` lists one `count` at a single address, `0x4014` in this build, which every access from both files uses.

The extern declaration in `main.c` is a promise that the compiler cannot check. It compiles `main.c` without ever seeing `counter.c`, and the linker matches symbols by name only, without comparing their C types. If one file defines `double ratio = 0.5;` and another declares `extern int ratio;`, both files compile and the program links without a single warning, but reading `ratio` through the `int` declaration is undefined behaviour. On a typical x86-64 machine the program prints `ratio = 0`: it reads the first four bytes of the `double`, and in the encoding of 0.5 those low-order bytes are all zero. Writing the declaration once, in a header file that both the defining file and the using files include, is how real projects keep the two in step. Headers and their include guards are the subject of [Multi-File Programs](/my-c-file-is-too-big-multifile-source-compilation#what-goes-in-a-header).

> [!DEEPER] Going deeper: catching type mismatches across files
> With link-time optimisation, `gcc -flto`, the compiler keeps a description of each file's declarations in the object files and compares them when linking. For the `ratio` example gcc then warns with `-Wlto-type-mismatch` that the `type of 'ratio'` does not match its original declaration. clang's link-time optimisation built the same program without a warning, so the header file remains the dependable defence.

### extern inside a function {#block-extern}

An `extern` declaration can also appear inside a block. It then declares a name with linkage whose scope is that block only. Its classic use is a puzzle: reaching a global that a local variable hides.

```c title="levels.c"
#include <stdio.h>

int level = 1;           /* file scope, external linkage */

int main(void) {
    int level = 2;       /* block scope, no linkage: hides the global */
    printf("inner level = %d\n", level);
    {
        extern int level;    /* external linkage: the global again */
        level += 10;
        printf("extern level = %d\n", level);
    }
    printf("inner level = %d\n", level);
    return 0;
}
```

<SeeLink src="verify/see/levels.c" label="Step through this in See" />

The program prints `inner level = 2`, then `extern level = 11`, then `inner level = 2`. Inside the inner block, the visible earlier declaration of `level` is the local one, which has no linkage. The rule for `extern` from the [linkage table](#linkage) then says that the new declaration gets external linkage, so it names the same object as the file-scope `level`, which it increases from 1 to 11. When the inner block ends, the local `level` is visible again, still holding 2.

> [!DEEPER] Going deeper: what a block-scope declaration may not do
> - A block-scope `extern` declaration cannot have an initialiser. `extern int answer = 42;` inside a function is an error, because a block cannot define an object with linkage. Outside every function the same line is a definition, and gcc and clang only warn.
> - A function declared inside a block can only be `extern`, written or implied. `static int helper(void);` inside `main` is an error, so a private helper must be declared `static` at file scope.

> [!SEE] Practice in See
> - [extern and static](see:lesson/extern-static) goes through one definition with several declarations, and what the linker says when there are two or none.
> - [extern globals shared by three files](see:example/multifile/extern-globals) defines the globals once and uses them from two other files.

<Quiz id="q3" />

## static at file level: private names for each file {#internal-linkage}

External names share one namespace for the whole program, including every library the program links. Two files written by different people will sooner or later both want a variable called `count` or a helper called `bump`, and two external definitions of one name break the link. Most file-level helpers are never meant to be used elsewhere, so they should not occupy that shared namespace at all.

Declaring a file-scope variable or function `static` gives it internal linkage. The name refers to the same entity throughout its translation unit and is invisible to the linker's matching of names across files. The file `ticker.c` below keeps its counter private and lets other files read it only through a function:

```c title="ticker.c"
static int count = 0;    /* internal linkage: private to ticker.c */

static void bump(int by) {
    count += by;
}

void tick(void) {
    bump(1);
}

int tick_count(void) {
    return count;
}
```

A second module, `log.c`, numbers the events it logs. It begins with the same two private names, `static int count = 0;` and `static void bump(int by)`, and exports one function, `log_event`, which bumps its own `count` and prints it with the event code. The program `app.c` uses both modules:

```c title="app.c"
#include <stdio.h>

void tick(void);
int tick_count(void);
void log_event(int code);

int main(void) {
    tick();
    tick();
    tick();
    log_event(7);
    log_event(9);
    printf("ticks = %d\n", tick_count());
    return 0;
}
```

<SeeLink src="verify/see/static" label="Step through this in See" />

<details><summary>Full program</summary>

```c title="log.c"
#include <stdio.h>

static int count = 0;    /* a different object from ticker.c's count */

static void bump(int by) {
    count += by;
}

void log_event(int code) {
    bump(1);
    printf("[%d] event %d\n", count, code);
}
```

</details>

Built with `gcc app.c ticker.c log.c -o app`, the program prints `[1] event 7`, `[2] event 9` and `ticks = 3`. The program contains two variables named `count` and two functions named `bump`, and they do not collide, because each pair has internal linkage. This is the middle panel of Figure 1: with friendly numbers, `ticker.c`'s `count` would sit at 1000 and `log.c`'s at 1004. `nm` shows the difference in the object files: in `ticker.o`, `count` is listed as `b` and `bump` as `t`, and the lower-case letters mean local symbols that the linker does not match against other files. The executable `app` contains two separate `b count` entries at addresses 4 bytes apart.

Calling a function through `tick_count` instead of reading the variable directly is a small piece of encapsulation. Nothing outside `ticker.c` can change `count`, so every change to it can be found by reading one file.

### static functions {#static-functions}

Making a helper function `static` brings three benefits besides avoiding name clashes. It documents that the function is part of this file's implementation and is not called from elsewhere. It lets the compiler warn about dead code: a `static` function that is never called draws the warning `'helper' defined but not used` from gcc with `-Wall` (the option behind it is `-Wunused-function`), while an unused function with external linkage draws nothing, because another file might call it. And because the compiler sees every call of a `static` function, it is free to inline the function at those calls and then drop its separate copy.

> [!WARNING]
> A file-scope `const` variable has external linkage in C. If two files both contain `const int max = 10;`, linking them fails with `multiple definition of 'max'`, exactly as for a plain `int`. Write `static const int max = 10;` when each file should have its own constant. C++ gives file-scope `const` variables internal linkage by default, which is why code copied from C++ sometimes breaks this way.

### Mixing static and extern in one file {#static-and-extern}

Within one translation unit, a name cannot have both internal and external linkage; the C standard makes that undefined behaviour, and gcc and clang reject the common cases. The order of the declarations decides which case you are in. After `static int mode = 1;`, a later `extern int mode;` in the same file takes the earlier internal linkage, by the `extern` rule in the [linkage table](#linkage), and refers to the same private `mode`. In the opposite order, `extern int mode;` first gives `mode` external linkage, and a later `static int mode = 1;` is rejected with the error `static declaration of 'mode'` followed by the words "follows non-static declaration".

> [!DEEPER] Going deeper: what internal linkage does and does not hide
> - Internal linkage covers a whole translation unit, which can contain more than one source file: a `.c` file pulled in with `#include` shares its `static` names with the file that includes it, as the [file-scope example](/you-cannot-get-it-everywhere-scopes#file-scope) of the previous chapter showed. That is one reason to include only header files.
> - Linkage controls only which names refer to an object; the object itself can still be reached in other ways. A function in `ticker.c` could return the address of `count`, and code in any file could then change `count` through that pointer. [Pointers in C](/an-introduction-to-pointers) covers addresses.
> - Using a name that another file defines `static` fails in one of two ways. If the using file has no declaration of the name, the compiler reports that it is undeclared. If the using file declares it `extern`, the file compiles and the linker reports an undefined reference, as the [section on linker errors](#linker-errors) shows.

> [!SEE] Practice in See
> - [static functions private to a file](see:example/multifile/static-functions) has two modules that each keep a helper of the same name, which do not collide.
> - [Sharing a const table between files](see:example/const/shared-constants) defines a table once and declares it `extern const` for the other files.

<Quiz id="q4" />

## Tentative definitions {#tentative-definitions}

The line `int calls;` in `globals.c` has no initialiser and no `extern`. It is neither a plain declaration nor an ordinary definition. The C standard calls it a tentative definition, and its rules explain a link error that surprises many programmers.

> [!DEFINITION] Tentative definition
> A declaration of an object at file scope without an initialiser, and either without a storage-class keyword or with `static`, is a tentative definition. A translation unit may contain several tentative definitions of the same name and at most one definition with an initialiser. If it ends without such a definition, the compiler behaves as if the file ended with a definition of the name initialised to zero.

Inside one file, then, all of the following lines are allowed together, and they define two objects with external linkage and one with internal linkage:

| Line | Effect |
|---|---|
| `int x;` | tentative |
| `int x;` | tentative again, allowed |
| `int x = 3;` | the definition of `x` |
| `int y;` | tentative only, so `y` is defined as 0 at the end |
| `static int z;` | tentative, internal linkage, defined as 0 |

A program with these lines prints `x = 3, y = 0, z = 0`. Two definitions with initialisers, such as `int x = 1;` followed by `int x = 2;`, are a compile error, `redefinition of 'x'`.

Across files the story is different. If `a.c` and `b.c` each contain `int shared;`, each file ends with a definition of `shared`, so the program contains two external definitions of one name, which the C standard makes undefined behaviour. Current gcc and clang put each `shared` in `.bss` as an ordinary definition, and the link fails with `multiple definition of 'shared'`. Older compilers, gcc before version 10 and clang before version 11, instead emitted each tentative definition as a common symbol, which the linker merged into one object, so the same two files linked and silently shared one variable. The option `-fcommon` restores the old behaviour. Code that relied on it is one of the most frequent causes of new link errors when an old project is built with a current compiler, and the fix is to keep exactly one `int shared;` and turn the other into `extern int shared;`.

![Left column, default: a.o and b.o each have B shared, giving a multiple-definition link error. Right column, with -fcommon: each has C shared, and the linker merges them into one object at 1000.](figures/tentative-common.svg)

*Figure 3. Two tentative definitions of one name in two files.*

> [!DEEPER] Going deeper: common symbols and incomplete arrays
> - Common symbols come from Fortran's `COMMON` blocks and from early Unix C compilers, which let every file declare a shared variable the same way. The C standard lists this merging as a common extension. Its danger is that two unrelated variables that happen to share a name, even with different types, silently become one object; the default changed in gcc version 10 and clang version 11 for that reason.
> - A tentative definition of an array with no size, `int table[];`, completes the type at the end of the file with one element. gcc warns `'table' assumed to have one element`. A tentative definition with internal linkage, such as `static int table[];`, may not have an incomplete type at all.

<Quiz id="q5" />

## One definition per program, and the errors that enforce it {#linker-errors}

Building a C program runs two tools that check different things, and recognising which one is complaining tells you where to look. The compiler checks each translation unit on its own: every name used must have been declared earlier in that unit. The linker checks the program as a whole: every external symbol that is used must be defined exactly once.

> [!IMPORTANT]
> The C standard's rule is that if an identifier with external linkage is used in an expression, the whole program must contain exactly one external definition of it. If the identifier is never used, there may be at most one. The operand of `sizeof` does not count as a use when the result is a constant, so `extern int phantom[4];` followed by `sizeof phantom` links even if `phantom` is defined nowhere.

The common mistakes and who reports them:

| Mistake | Reported by | Typical message |
|---|---|---|
| using a name with no declaration in this file | compiler | `'count' undeclared` |
| declaring and using a name that no file defines with external linkage | linker | ``undefined reference to `count'`` |
| defining the same external name in two files | linker | ``multiple definition of `limit'`` |
| declaring a name with a different type than its definition | nobody, by default | none; the behaviour is undefined |

The second row includes a case that looks harmless. Link the `main.c` from the [extern section](#extern) with `ticker.c` instead of `counter.c`. `ticker.c` defines `tick`, so that reference resolves, but its `count` is `static`, so no external `count` exists anywhere, and the link fails although a variable called `count` is defined in one of the files.

> [!REALRUN] On a real machine
> The relevant lines from linking `main.c` with `ticker.c`, and then two files that both contain `int limit = 5;`, with gcc and GNU ld on x86-64 Linux:
>
> ```text
> /usr/bin/x86_64-linux-gnu-ld.bfd: /tmp/ccMcFA9W.o: in function `main':
> main.c:(.text+0x14): undefined reference to `count'
> collect2: error: ld returned 1 exit status
> ```
>
> ```text
> /usr/bin/x86_64-linux-gnu-ld.bfd: /tmp/ccK3vYLH.o:(.data+0x0): multiple definition of `limit'; /tmp/ccexr3di.o:(.data+0x0): first defined here
> collect2: error: ld returned 1 exit status
> ```
>
> The names under `/tmp` are temporary object files that `gcc` created for each source file. The first message names the function and the source file that use `count`, which is where to add the missing definition or remove the wrong `static`. In the full output the undefined-reference line appears four times, once for each place in `main`'s machine code that refers to `count`. The `collect2` line, `error: ld returned 1 exit status`, shows that the failure happened in the link step, after both files had compiled. clang prints the same linker lines and ends with `linker command failed with exit code 1`.

Another mistake can go unreported. The names of the standard library's external functions and variables, such as `printf`, `exit` or `malloc`, are reserved for that purpose; a program that defines its own external `exit` has undefined behaviour, even if it links. [Anatomy of a C Program](/structure-of-a-c-program#reserved-identifiers) lists the reserved identifiers, and [Libraries and Linking](/what-is-the-c-library#link-order) explains how the linker searches libraries.

<Quiz id="q6" />

## When a global is the right tool, and when it is not {#when-to-avoid-globals}

A global variable is convenient precisely because every function can reach it, and that same reach is what makes programs with many globals hard to work with.

- **Hidden inputs.** A function that reads a global depends on something its parameter list does not show. To know what `visit()` will do you must know the current value of `calls`, and to know that you must read every function that writes it.
- **Testing.** A test of such a function must first put the globals into a known state, and a test that forgets to reset them can pass or fail depending on which tests ran before it.
- **Reuse.** A function that keeps its state in a global can do only one job at a time. The standard function `strtok`, covered in [the string library chapter](/string-functions-and-text-processing#strtok), keeps its position in hidden static state, so two strings cannot be tokenised in an interleaved way.
- **Threads.** If two threads update the same global at the same time without synchronisation, the result is a data race, which C makes undefined behaviour.
- **Names.** Every external global occupies a name in the program-wide namespace that it shares with every other file and library.

These costs grow with the number of functions that can write the variable, so the usual advice is to give each piece of state the narrowest home that works:

| Home | Who can use it | Lifetime |
|---|---|---|
| local variable | one call of one function | the call |
| `static` local variable | one function | the whole run |
| `static` file-scope variable | one file | the whole run |
| global with external linkage | every file that declares it | the whole run |

Passing values as parameters, and returning results, keeps every input and output of a function visible. When several functions share a group of values, collecting them in a structure and passing that around, which [Structures, typedef, and Unions](/you-need-structures) shows, keeps the sharing explicit. When a module needs state that survives between calls, a `static` file-scope variable with access functions, as in `ticker.c`, limits the writers to one file.

Some data really is one per program, and a global is the honest way to store it: a table of constants written as `static const`, a configuration value set once in `main` before anything reads it, a logging level, or the state of a hardware device in an embedded system. In those cases, keep the number of files that write it small, give it a descriptive name, and declare it once in a header.

<Quiz id="q7" />

## Exercise: predict the build {#exercise}

The two files below are compiled and linked together with `gcc ex_a.c ex_b.c -o ex`.

```c title="ex_a.c"
int n = 1;
static int m = 2;

int get_m(void) {
    return m;
}
```

```c title="ex_b.c"
#include <stdio.h>

extern int n;
static int m = 5;
int get_m(void);

int main(void) {
    n += m;
    printf("%d %d %d\n", n, m, get_m());
    return 0;
}
```

Answer three questions. What does the program print? What happens if `static int m = 5;` in `ex_b.c` is replaced by `extern int m;`? What happens if, instead, `extern int n;` in `ex_b.c` is replaced by `int n = 7;`?

> [!SOLUTION] Show solution
> 1. `n` has external linkage in both files. `ex_a.c` defines it and `ex_b.c` only declares it, so there is one `n`, starting at 1.
> 2. Each file declares its own `static int m`, so there are two objects with internal linkage: `ex_a.c`'s `m` holds 2 and `ex_b.c`'s `m` holds 5. In `main`, the name `m` means `ex_b.c`'s object, while `get_m` returns `ex_a.c`'s.
> 3. `main` adds its own `m` to the shared `n`:
>
>    $$
>    n = 1 + 5 = 6
>    $$
>
>    so the program prints `6 5 2`.
> 4. With `extern int m;`, `ex_b.c` asks for an `m` with external linkage. The only definition of `m` in the program is the one in `ex_a.c`, which has internal linkage and is invisible to the linker, so linking fails with ``undefined reference to `m'``. Both files still compile.
> 5. With `int n = 7;`, both files define an external `n`, which breaks the one-definition rule, and linking fails with ``multiple definition of `n'``.

<Quiz id="q8" />

Every program in this chapter declared the functions and variables it needed from other files by hand, at the top of each file. Real projects write those declarations once in a header and bring them in with `#include`. [The C preprocessor](/the-c-preprocessor#include), the subject of the next chapter, explains what `#include` does, and [Multi-File Programs](/my-c-file-is-too-big-multifile-source-compilation#header-and-source) then builds the headers themselves.
