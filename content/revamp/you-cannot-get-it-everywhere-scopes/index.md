---
title: "Scope, Lifetime, and Where Variables Live"
slug: "you-cannot-get-it-everywhere-scopes"
date: "2023-12-30T17:17:54.693Z"
updated: "2026-12-13"
description: "Every name in C has a scope, the part of the source text where it can be used, and every object has a lifetime, the part of the run during which it exists. This chapter covers the four kinds of scope, automatic and static storage, static local variables, and the region of a running process where each kind of variable lives."
tags: [c-programming, scope, shadowing, storage-duration, static-variables, memory-layout, stack, heap]
series: "c-programming"
series_order: 18
teaches: [block-scope, file-scope, function-scope-labels, prototype-scope, shadowing, storage-duration, automatic-storage, static-storage, static-local-variables, initialization-of-statics, process-memory-layout, stack-vs-heap]
mentions: [linkage, translation-unit, goto, name-spaces, thread-storage-duration, allocated-storage-duration, malloc, free, calloc, dangling-pointer, indeterminate-value, auto-keyword, register-keyword, variable-length-arrays, recursion, stack-frame, stack-overflow, reentrancy, data-race, aslr, virtual-memory, nm, mmap]
prerequisites: [how-do-functions-work-in-c, recursion-in-c, compile-time-versus-run-time, loops-in-c]
merged_from: [you-cannot-get-it-everywhere-scopes, functions-can-leave-ghosts-static-variables, where-do-your-variables-live, c-programs-in-memory]
---

Whether a use of a variable is correct depends on two questions. The first is about the source text: at this point in the file, which declaration, if any, does the name refer to? The second is about the running program: at this moment, does the object behind the name exist and still hold the value stored in it? The C standard calls the first the **scope** of an identifier and the second the **storage duration** of an object, which decides its lifetime.

This chapter covers the four kinds of scope and how an inner declaration hides an outer one, then automatic and static storage and the static locals that keep their value between calls. It ends with the region of a process where each kind of object lives: text, data, bss, heap or stack.

**Prerequisites:** [Functions and the Call Stack](/how-do-functions-work-in-c) for stack frames and local variables; [Recursion](/recursion-in-c) for one frame per active call; [Compile Time vs Run Time](/compile-time-versus-run-time#size) for the text, data and bss sections and the `nm` and `size` tools; [Loops](/loops-in-c#goto) for `goto`.

## Scope and lifetime are different questions {#scope-and-lifetime}

Interviewers often ask how scope differs from lifetime. For most local variables both end at the same closing brace, which makes them easy to confuse; the static local, later in this chapter, is the classic case where they differ.

> [!DEFINITION] Scope
> The scope of an identifier is the region of the program text in which it is visible: a use of the name there refers to this particular declaration. The compiler works out scope from the text alone, before the program runs.

> [!DEFINITION] Storage duration and lifetime
> The storage duration of an object determines its lifetime, the portion of the program's execution during which storage is guaranteed to be reserved for it. Throughout its lifetime an object has a constant address and keeps the last value stored in it. Using an object outside its lifetime is undefined behaviour.

Scope belongs to names: variable names, function names, labels and the tags of structures. Lifetime belongs to objects, the pieces of memory that hold values. One object can exist while no name for it is in scope: while `main` calls another function, `main`'s local variables still exist and keep their values, although the called function cannot name them.

C has four kinds of scope; the sections below explain each row of the table.

| kind of scope | which identifiers | starts | ends |
|---|---|---|---|
| block | names declared inside a block, and parameters in a function definition | at the end of the declarator | at the closing `}` of the block |
| file | names declared outside every function | at the end of the declarator | at the end of the translation unit |
| function | labels, the targets of `goto` | at the opening `{` of the function | at its closing `}` |
| function prototype | parameter names in a declaration that is not a definition | at the end of the declarator | at the end of the declaration |

A **translation unit** is one source file after the preprocessor has inserted its `#include` files, the unit the compiler translates in one go.

## Block scope {#block-scope}

A block is a group of declarations and statements between braces: a function body, usually the body of a loop or an `if`, or a block opened anywhere a statement may appear. A name declared inside a block can be used from the end of its declarator to the block's closing brace. The declarator is the part that names the variable, such as `x` in `int x = 10;`, so the scope begins just before the initialiser.

The parameters of a function definition have block scope too: they belong to the same block as the outermost declarations of the body. So `void f(int n) { int n = 5; }` does not compile; gcc reports that `n` is redeclared as a different kind of symbol. Declaring `n` again in a nested block of `f` is allowed, because a nested block is a new scope.

Loops and `if` statements form blocks of their own, even without braces. In a `for` loop that declares `i` in its header and `y` in its body, the scope of `i` is the whole `for` statement and that of `y` the loop body, so a statement after the loop that uses either name does not compile; gcc reports both as undeclared. Declarations in a `for` clause and in the middle of a block arrived in C99.

**Interview question.** A function body declares `int x = 10;`, and a nested block inside it declares `int x = x + 1;` and then prints `x`. What does it print?

> [!SOLUTION] Show solution
> 1. The scope of the inner `x` begins at the end of its declarator, before the initialiser, so inside `x + 1` the name `x` already refers to the inner `x`.
> 2. Writing $x_{\text{in}}$ for the inner variable and $x_{\text{out}}$ for the outer one, the declaration means
>
>    $$
>    x_{\text{in}} \leftarrow x_{\text{in}} + 1
>    $$
>
>    and $x_{\text{out}} = 10$ plays no part. The right side reads $x_{\text{in}}$ while it is still indeterminate, so the behaviour is undefined.
> 3. Both compilers warn under `-Wall`: gcc says `‘x’ is used uninitialized`, and clang that the variable is uninitialised when used within its own initialisation. The program does not reliably print 11 or any other value.

## Shadowing {#shadowing}

When two declarations of the same name are in scope, one of them in an inner block, the inner one hides the outer one until the inner block ends. This is **shadowing**, and it usually happens by accident, for example with a second loop counter called `i`.

The program below has three variables called `x`, at file scope, in `main` and in an inner block, plus a function `show` outside `main`.

```c title="shadow.c"
#include <stdio.h>

int x = 1;                          /* file scope */

void show(void) {
    printf("show:  x = %d\n", x);
}

int main(void) {
    printf("main:  x = %d\n", x);
    int x = 10;                     /* hides the file-scope x */
    printf("main:  x = %d\n", x);
    {
        printf("block: x = %d\n", x);
        int x = 30;                 /* hides main's x */
        int y = 20;
        printf("block: x = %d, y = %d\n", x, y);
    }
    printf("main:  x = %d\n", x);
    show();
    return 0;
}
```

The program prints these six lines:

```text output-of="shadow.c"
main:  x = 1
main:  x = 10
block: x = 10
block: x = 30, y = 20
main:  x = 10
show:  x = 1
```

![The shadow.c program with bars showing the scope of each x and of y](figures/scope-regions.svg)

*Figure 1. Each declaration is visible from its declarator to the end of its block or file, except where an inner x hides it.*

The first `printf` of `main` and the first of the inner block each come before their own block declares `x`, so they print the outer values, the file-scope 1 and then `main`'s 10. After the inner block closes, `main`'s `x` still holds 10, because the 30 went to a different object.

The last line shows that scope is decided by the text. `show` runs while `main`'s `x` holds 10, yet it prints 1, because its body lies outside `main`, where only the file-scope `x` is in scope. This is lexical scoping: a called function cannot see its caller's local variables by name.

C has no syntax for reaching a hidden local variable. A hidden file-scope variable can be reached through a block-scope `extern` declaration, as [the next chapter](/global-variables-are-one-of-a-kind#block-extern) shows. gcc and clang warn about shadowing with `-Wshadow`, which neither `-Wall` nor `-Wextra` turns on; for `shadow.c`, gcc reports that `main`'s `x` shadows a global and the block's `x` shadows a previous local.

<Quiz id="q1" />

> [!SEE] Practice in See
> - [Scope and lifetime](see:lesson/scope-lifetime) steps into a block and shows its variable disappear when the block closes.
> - [Same name, different boxes](see:example/memory/shadowing) shows each same-named variable as its own box in memory.
> - [Same name, three different variables](see:example/functions/scope-shadowing) puts a file-scope name, a parameter and a local side by side.

## File scope {#file-scope}

A name declared outside every function has file scope. It is visible from the end of its declarator to the end of the translation unit, in every function written after it, and in none written above it, as [the next chapter](/global-variables-are-one-of-a-kind#declaration-point) shows. Function names have file scope too, which is why a call above a function's definition needs a [prototype](/how-do-functions-work-in-c#prototypes) first.

Programmers call such variables "global", but the C standard has no global scope. A typical global has three properties: file scope, static storage duration (described below), and external linkage, which lets other files refer to the same object. The keyword `static` at file level changes only the linkage, to internal: `static int counter = 0;` still has file scope, and other translation units cannot refer to it. [Globals, extern, and static](/global-variables-are-one-of-a-kind#internal-linkage) covers linkage.

This explains a common mistake. Suppose `file1.c` defines `static int fileScopedVariable = 40;` and `main.c` begins with `#include "file1.c"`. The preprocessor pastes `file1.c` into `main.c`, making one translation unit, so a `main` that prints `fileScopedVariable` compiles and prints 40. Internal linkage hides a name only from other translation units, so the files must be compiled separately and linked.

<Quiz id="q2" />

## Function scope: labels only {#function-scope}

The only identifiers with function scope are labels, the names followed by a colon that `goto` jumps to, as in the cleanup jumps of [Loops](/loops-in-c#goto-cleanup). A label is visible in the entire function body, including the part before it appears, which makes a forward jump possible. Parameters and local variables have block scope, even at a function's outermost level.

Labels also live in a separate name space, so a label and a variable may share a name.

```c title="labels.c"
#include <stdio.h>

int find(int target) {
    int found = 0;
    for (int i = 1; i <= 9; i++)
        for (int j = 1; j <= 9; j++)
            if (i * j == target) {
                printf("%d = %d x %d\n", target, i, j);
                found = 1;
                goto found;         /* label used before it appears */
            }
found:                              /* same name as the variable */
    return found;
}

int main(void) {
    printf("find(12) returns %d\n", find(12));
    printf("find(13) returns %d\n", find(13));
    return 0;
}
```

The program prints `12 = 2 x 6` and `find(12) returns 1`, then `find(13) returns 0`, since 13 is not a product of two digits from 1 to 9. `goto found;` names the label and `return found;` the variable. Because a label's scope is the whole function, two same-named labels in one function are an error even in different blocks, and a `goto` cannot reach a label in another function.

> [!DEEPER] Going deeper: jumping into a block
> A `goto` may jump into a block, past a declaration. The object declared there already exists, because an automatic object's lifetime starts at block entry (see [automatic storage](#automatic-storage)), but its initialiser is skipped, so its value is indeterminate. The one hard rule concerns variable length arrays: jumping from outside a variable length array's scope to a point inside it is a constraint violation, which the compiler rejects.

## Function prototype scope {#prototype-scope}

In a function declaration that is not a definition, such as `int area(int width, int height);`, the parameter names have function prototype scope, which ends at the end of the declaration. The names document the parameters for the reader, and the compiler forgets them right away. They may differ from the definition's names, or be left out:

- `int area(int width, int height);`
- `int area(int, int);`
- `int area(int w, int h) { return w * h; }`

All three declare the same function, and gcc accepts them together without a diagnostic. Because the names end with the declaration, they cannot clash with other names in the file.

The scope still matters inside the parameter list, where a later parameter may refer to an earlier one. The declaration `void fill(int n, int a[n]);` uses `n` in the type of `a`, a variable length array parameter that [Arrays](/introduction-to-arrays#vla) introduces.

> [!DEEPER] Going deeper: tags in a parameter list, and name spaces
> A structure tag that first appears inside a parameter list also gets prototype scope. After `void print_point(struct point *p);` with no earlier mention of `struct point`, gcc warns that the structure is declared inside the parameter list and will not be visible outside it. A `struct point` defined later in the file is then a different type, so passing a pointer to it draws an incompatible-pointer-types diagnostic. Declaring the structure at file scope before the prototype fixes it.
>
> C also keeps four name spaces apart: labels; tags of structures, unions and enumerations; the members of each structure or union; and all other identifiers. A name in one name space does not hide a name in another, which is why `struct point point;` declares a variable `point` of type `struct point`.

<Quiz id="q3" />

## Storage duration: how long an object lives {#storage-duration}

Storage duration decides whether a value survives a function call, whether an address stays valid after a function returns, and what a variable holds before anything is stored in it. C has four storage durations.

| storage duration | which objects | lifetime |
|---|---|---|
| automatic | block-scope variables declared without `static` or `extern`, and parameters | from entry into the block until the block is left |
| static | every file-scope variable, and block-scope variables declared `static` | the whole run of the program |
| allocated | objects created by `malloc`, `calloc` or `realloc` | from the allocation until `free` |
| thread | variables declared `_Thread_local` (`thread_local` in C23) | the whole run of one thread |

This chapter covers the first two. Allocated storage belongs to [Dynamic Memory](/dynamic-memory-in-c#allocated-storage), and thread storage, one copy of the variable per thread, matters only in programs that start threads.

### Automatic storage {#automatic-storage}

An object with automatic storage duration belongs to a block. Its lifetime starts when execution enters the block and ends when execution leaves it in any way: the closing brace, `return`, `break`, or a `goto` out. Calling a function suspends the block without ending it, so the caller's variables survive the call.

Each entry into the block creates a new object. In [recursion](/recursion-in-c#frames), each active call has its own copy of every local variable. In a loop, each pass is a new entry into the body, so a body that declares `int loop_var = 100;`, prints it and increments it prints 100 every time: the initialiser runs whenever execution reaches the declaration.

A local declaration without an initialiser, such as `int a;`, leaves the object indeterminate, and reading it before storing a value is undefined behaviour, as [Functions and the Call Stack](/how-do-functions-work-in-c#local-lifetime) showed. An object with static storage starts at 0 instead, as the next section explains.

When the block ends, the memory becomes free for reuse, and a pointer that still holds the object's address is **dangling**; the functions chapter showed what gcc does with `return &local;`. [const, void and invalid pointers](/const-void-and-invalid-pointers#dangling-pointers) shows how a dangling pointer can appear to work.

> [!DEEPER] Going deeper: auto, register and the start of a lifetime
> - The keyword `auto` asks for automatic storage, the default for local variables, so up to C17 `auto int n;` means `int n;` and the keyword is almost never written. C23 gives `auto` a new job: `auto x = 5;` declares `x` with the type of its initialiser, `int` here. gcc accepts this in C23 mode and rejects it in C17 mode, where `auto` is only a storage class and the declaration names no type.
> - The keyword `register` also requests automatic storage and forbids taking the variable's address. [Performance tuning](/profiling-for-performance-tuning-in-c#register) discusses whether it still does anything.
> - The lifetime of an automatic object begins at block entry, before its declaration is reached. A variable length array is the exception: its lifetime begins at its declaration, because its size is known only then.

<Quiz id="q4" />

### Static storage {#static-storage}

An object with static storage duration exists for the whole run of the program. Every file-scope variable has static storage, with or without the keyword `static`, and so does a block-scope variable declared `static`. Three rules follow.

1. **It is initialised once, before the program starts.** The C standard says it is initialised before program startup, that is, before `main` begins. A nonzero initial value is stored in the executable file, and the loader brings it into memory with the code.
2. **Without an initialiser it starts at zero.** An integer starts at 0, a floating object at 0.0 and a pointer as a null pointer; in an array or a structure, the rule applies to each element and member.
3. **The initialiser must be a constant expression.** The value must be known at compile time: constants, arithmetic on them, `sizeof`, enumeration constants, or the address of another static object. `static int start = read_limit();` in a function does not compile, and neither does `int limit = read_limit();` at file scope; gcc reports `initializer element is not constant` for both.

The third rule is a frequent interview point because C++ differs: there, a static local's initialiser may call a function and runs the first time execution reaches the declaration. In C that is a compile error.

<Quiz id="q5" />

## Static local variables {#static-locals}

Sometimes a function must remember something between calls, such as how many times it has run. A local variable is recreated on every call, and a file-scope variable can be changed by every function in the file; a static local variable has the long lifetime of the second and the narrow scope of the first.

```c title="counter.c"
#include <stdio.h>

void count(void) {
    int calls_auto = 0;
    static int calls_static = 0;
    calls_auto++;
    calls_static++;
    printf("auto = %d, static = %d\n", calls_auto, calls_static);
}

int main(void) {
    for (int i = 0; i < 3; i++)
        count();
    return 0;
}
```

<SeeLink src="verify/see/counter.c" label="Step through this in See" />

![A time line with calls_static existing for the whole run, i for the loop, and calls_auto for each of three calls](figures/lifetime-timeline.svg)

*Figure 2. In counter.c, calls_static lives for the whole run, while each call of count creates and destroys its own calls_auto.*

The program prints `auto = 1, static = 1`, `auto = 1, static = 2` and `auto = 1, static = 3`. As Figure 2 shows, `calls_auto` is a new object set to 0 on every call, while `calls_static` is one object for the whole run: it held 0 before `main` started, and its `= 0` is part of that initialisation, so no call resets it.

Here scope and lifetime clearly differ: `main` cannot name `calls_static`, yet the object and its value persist between calls. The same pattern gives an identifier generator, where `next_id` holds `static int id = 0;` and returns `++id`, giving 1, 2, 3 on successive calls, and a cache that keeps an expensive result.

**Interview question.** The function `f` below counts its calls in a static local, and `main` calls `f(3)` twice. What does the program print?

```c title="static_rec.c"
#include <stdio.h>

int f(int n) {
    static int calls = 0;
    calls++;
    if (n <= 1)
        return calls;
    return f(n - 1);
}

int main(void) {
    int first = f(3);
    int second = f(3);
    printf("%d %d\n", first, second);
    return 0;
}
```

<SeeLink src="verify/see/static_rec.c" label="Step through this in See" />

> [!SOLUTION] Show solution
> 1. The first call `f(3)` recurses to `f(2)` and then `f(1)`. All three calls share the one `calls` object, since a static local is not created per call, and each increments it once:
>
>    $$
>    \text{calls} = 0 + 3 = 3
>    $$
>
>    and `f(1)` returns 3, which `f(2)` and `f(3)` pass back up.
> 2. The second call `f(3)` makes three more calls. `calls` is not reset, because its initialiser ran once before startup:
>
>    $$
>    \text{calls} = 3 + 3 = 6
>    $$
>
> 3. So the program prints `3 6`. Recursion and static locals combine badly: every level of the recursion sees, and changes, the same variable.

### What a static local costs {#static-costs}

A static local makes a function depend on its own history: the same call can return different results, which makes testing harder.

- **Reentrancy.** A function is reentrant if it works when a second call starts before the first has finished, as in recursion or a signal handler. State in a static local usually breaks this.
- **Threads.** Two threads calling the function at once use the same static object without coordination, a data race, which is undefined behaviour.
- **Shared results.** Returning the address of a static local is valid, since the object outlives the call, but every call returns the same address and overwrites the previous result. `strtok` from [the string library](/string-functions-and-text-processing#strtok) keeps hidden static state of this kind.

The usual alternative makes the state explicit: the caller owns a variable and passes its address, so two callers keep independent states.

Inside a block, `static` changes the storage duration and leaves the scope alone; at [file level](#file-scope) it changes only the linkage. A static local has no linkage, so two functions may each have a static local called `calls`, and they are separate objects.

<Quiz id="q6" />

> [!SEE] Practice in See
> - [static locals](see:lesson/static-locals) shows the static variable sitting outside every frame while calls come and go.
> - [static locals remember, automatic locals forget](see:example/memory/static-vs-automatic) is `counter.c` with the two kinds side by side.
> - [The static buffer trap](see:example/memory/static-buffer) shows two results sharing one static array, so the second call overwrites the first.

## Where variables live: the process memory layout {#memory-layout}

The C standard says nothing about where objects are placed, but real implementations share one arrangement, which interviewers expect you to draw and which explains why a static variable costs nothing per call and a large local array can crash a program. On Linux and similar systems, a running program, a process, sees its memory as one long range of addresses divided into regions, from low to high:

1. **text**, the machine code of the functions, read-only and executable.
2. **rodata**, read-only data: string literals and file-scope `const` objects.
3. **data**, objects with static storage duration whose initial value is not zero.
4. **bss**, objects with static storage duration that start at zero, with no initialiser or an explicit `= 0`. The file records only its size, and the loader fills it with zeros.
5. **heap**, from which `malloc` hands out blocks. It starts above bss, after a random gap, and grows upward.
6. a large unused range, where shared libraries such as the C library are mapped.
7. **stack**, near the top, holding the frames of the active calls and growing downward.

The operating system keeps the addresses above the stack for itself, as [the kernel's half of the address space](/understanding-memory-in-computing-from-physical-to-virtual#kernel-half) explains. Text, rodata, data and bss come from the executable file, as the [`size` command](/compile-time-versus-run-time#size) showed; the heap and the stack exist only at run time.

![A column of memory regions with friendly addresses: text 1000, rodata 2000, data 3000, bss 4000, heap 5000, a gap, and the stack near 9000](figures/memory-layout.svg)

*Figure 3. The regions of a process, with the objects of layout.c placed in them.*

The program below creates one object of each kind and prints its address.

```c title="layout.c"
#include <stdio.h>
#include <stdlib.h>

int g_init = 5;
int g_zero;
const int g_const = 7;

int main(void) {
    static int s_init = 3;
    static int s_zero;
    int local = 4;
    int *heap = malloc(sizeof *heap);
    if (heap == NULL)
        return 1;

    printf("main      %p\n", (void *)main);
    printf("g_const   %p\n", (void *)&g_const);
    printf("literal   %p\n", (void *)"hello");
    printf("g_init    %p\n", (void *)&g_init);
    printf("s_init    %p\n", (void *)&s_init);
    printf("g_zero    %p\n", (void *)&g_zero);
    printf("s_zero    %p\n", (void *)&s_zero);
    printf("heap      %p\n", (void *)heap);
    printf("local     %p\n", (void *)&local);
    free(heap);
    return 0;
}
```

<SeeLink src="verify/see/layout.c" label="Step through this in See" />

In See, a simulated 32-bit machine, the same program prints addresses that rise region by region, from `0x8048400` for `main` to just below `0xc0000000` for `local`. Inside rodata, See happens to place the literal below `g_const`; either order is allowed, because the C standard says nothing about placement.

`malloc(sizeof *heap)` returns the address of a heap block big enough for one `int`, or a null pointer, and `free` gives the block back; [Dynamic Memory](/dynamic-memory-in-c#malloc-free) covers both. `%p` expects a `void *`, hence the casts. The C standard does not define converting a function's address such as `main` to `void *`, but POSIX systems such as Linux support it.

> [!REALRUN] On a real machine
> `layout.c` built with gcc on x86-64 Linux and run, then the program's own symbols as `nm` lists them:
>
> ```text
> $ ./layout
> main      0x64256e2781a9
> g_const   0x64256e279004
> literal   0x64256e279024
> g_init    0x64256e27b010
> s_init    0x64256e27b014
> g_zero    0x64256e27b01c
> s_zero    0x64256e27b020
> heap      0x6425aa2bb010
> local     0x7fffbdc3dc3c
> $ nm layout
> 0000000000002004 R g_const
> 0000000000004010 D g_init
> 000000000000401c B g_zero
> 00000000000011a9 T main
> 0000000000004014 d s_init.1
> 0000000000004020 b s_zero.0
> ```
>
> The addresses rise in the order of the regions: `g_init` and `s_init` sit side by side in data, `g_zero` and `s_zero` follow in bss, the heap block is about 960 MiB higher, and `local` is near the top. A second run, with the program and stack loaded at new random positions, moved every address, but `main` again ended in `1a9` and the static objects kept their distances.
>
> In the `nm` listing, `R`, `D`, `B` and `T` mean read-only data, data, bss and text, and lowercase marks symbols that other files cannot use. `s_init` is in data with its 3 stored in the file, so no code runs on a first call to set it. The suffixes `.1` and `.0` keep same-named static locals of different functions apart.

The table lists where gcc on Linux places each kind of declaration.

| declaration | storage duration | region |
|---|---|---|
| `int g_init = 5;` at file scope | static | data |
| `int g_zero;` or `int g = 0;` at file scope | static | bss |
| `const int g_const = 7;` at file scope | static | rodata |
| the string literal `"hello"` | static | rodata |
| `static int s_init = 3;` in a function | static | data |
| `static int s_zero;` in a function | static | bss |
| `int local = 4;` in a function | automatic | stack, or only a register |
| the block returned by `malloc` | allocated | heap |

An optimising compiler keeps many local variables in registers throughout their lifetime, giving a variable stack memory only when registers run out or its address is taken, as in `layout.c`.

<Quiz id="q7" />

> [!SEE] Practice in See
> - [The map of memory](see:lesson/memory-map) places one variable in each of text, rodata, data, bss, heap and stack and prints their addresses.
> - [Zero for free: .bss versus .data](see:example/memory/bss-and-data) shows which globals start at zero without a stored value.
> - [Where variables live](see:example/basics/variables-in-memory) marks each variable's region in the memory picture.

### Stack frames {#stack-frames}

Each function call gets a frame on the stack, as [Functions and the Call Stack](/how-do-functions-work-in-c#stack-frame) described, holding the return address, saved registers and the automatic variables. On x86-64 the first arguments arrive in registers ([calling conventions](/how-do-functions-work-in-c#calling-convention)), and an unoptimised build copies them into the frame. Figure 4 shows memory during the call `example(2)` in the program below.

```c title="regions.c"
#include <stdio.h>
#include <stdlib.h>

int global_var = 5;
int global_uninit;
static int static_var = 10;

void example(int param) {
    static int static_local = 3;
    int local_var = 4;
    int *dynamic = malloc(sizeof *dynamic);
    if (dynamic == NULL)
        return;
    *dynamic = param + local_var + static_local;
    printf("*dynamic = %d\n", *dynamic);
    free(dynamic);
}

int main(void) {
    const char *str = "Hello, World!";
    printf("%s %d %d %d\n", str, global_var, global_uninit, static_var);
    example(2);
    return 0;
}
```

<SeeLink src="verify/see/regions.c" label="Step through this in See" />

It prints `Hello, World! 5 0 10` and then `*dynamic = 9`, since $2 + 4 + 3 = 9$; `global_uninit` is 0 because it has static storage and no initialiser.

![The stack with main's frame holding str and example's frame holding the return address, param, local_var and dynamic, with arrows to the heap block and the string literal](figures/stack-frames.svg)

*Figure 4. During example(2), the frames of main and example are on the stack; the objects they point to live elsewhere.*

`dynamic` sits in `example`'s frame, while the `int` it points to, at 5000, is on the heap; `str` sits in `main`'s frame and points to the literal at 2000. `static_local` is in no frame: it is one object in data, before and after the call. When `example` returns, moving the stack pointer back releases its frame, but the heap block would survive, so `example` must `free` it before losing the only copy of its address.

## Stack versus heap {#stack-vs-heap}

Choosing between the stack and the heap comes down to lifetime and size.

| | stack | heap |
|---|---|---|
| holds | automatic objects, return addresses | blocks from `malloc`, `calloc`, `realloc` |
| lifetime | ends when the block or call ends | ends at `free` |
| managed by | code the compiler generates | the C library, at the program's request |
| cost of creating an object | adjusting the stack pointer | a search through the allocator's records |
| typical size limit | 8 MiB for the main thread on Linux | most of the machine's free memory |
| what happens when it runs out | the program is killed | `malloc` returns a null pointer |

Unlike a failed `malloc`, running out of stack cannot be detected or handled by the program; the system kills it, usually with a segmentation fault. Deep [recursion](/recursion-in-c#stack-overflow) causes this, and so does a large local array. A function that declares `int table[4000000];`, 16 MB of automatic storage, crashes when it touches the array, while the same declaration with `static` works, because the array then lives in bss.

The heap suits objects that must outlive their creating function, whose size is known only at run time, or that are too large for the stack. Each block needs exactly one `free`, and every `malloc` result must be checked. `calloc` returns zero-filled memory; use it when you need the zeros, as [Dynamic Memory](/dynamic-memory-in-c#calloc) explains.

> [!REALRUN] On a real machine
> Built with gcc on x86-64 Linux under a stack limit of 8 MiB, the static version of the 16 MB array printed `static: 1`, and the local version was killed by a segmentation fault (exit status 139). [Recursion](/recursion-in-c#frames) measured on the same kind of machine how each frame of a recursive call sits a fixed distance below the last.

> [!DEEPER] Going deeper: what the picture leaves out
> - The GNU C library serves large requests, by default 128 KiB and more, with a separate mapping in the unused range. A 100-byte block comes from the heap above bss, while a 1 MiB block lands near the C library's own code, far above the heap.
> - Every thread has its own stack; only the main thread's stack sits at the top.
> - Printed addresses are virtual: each process has its own address space, which the operating system maps to physical memory, so two processes can use the same address without conflict. The operating-systems chapter on [logical and physical addresses](/understanding-memory-in-computing-from-physical-to-virtual#mmu) explains the mapping.
> - The C standard requires none of this. Some embedded systems have no heap, and some architectures grow the stack upward. A program that relies only on lifetimes, and not on where objects sit, works everywhere.

<Quiz id="q8" />

## Exercise: place every variable {#exercise}

For each of `total`, `greeting`, the string `"hi"`, `calls`, `amount`, `before` and `a` in the program below, give its scope, its storage duration, the region where gcc on Linux places it, and its value before `main` starts or when it is created. Then predict the output.

```c title="exercise.c"
#include <stdio.h>

int total;
static const char *greeting = "hi";

int add(int amount) {
    static int calls;
    int before = total;
    total += amount;
    calls++;
    return total - before + calls;
}

int main(void) {
    int a = add(5);
    int b = add(5);
    printf("%s %d %d %d\n", greeting, a, b, total);
    return 0;
}
```

> [!SOLUTION] Show solution
> The table classifies each name.
>
> | name | scope | storage | region | starts as |
> |---|---|---|---|---|
> | `total` | file | static | bss | 0 |
> | `greeting` | file | static | data | address of `"hi"` |
> | `"hi"` | no name | static | rodata | `h`, `i`, `\0` |
> | `calls` | block | static | bss | 0 |
> | `amount` | block | automatic | stack or register | 5, the argument |
> | `before` | block | automatic | stack or register | `total` at entry |
> | `a` | block | automatic | stack or register | the result of `add(5)` |
>
> 1. `greeting` is a pointer with a nonzero initial value, an address, so it goes to data even though it points to read-only data. The `const` applies to the characters, and the pointer itself can change. Its `static` changes only the linkage. `calls` has block scope in `add` and static storage, so it lives in bss next to `total`.
> 2. Trace the first call. `before` is 0, `total` becomes 5 and `calls` becomes 1:
>
>    $$
>    a = 5 - 0 + 1 = 6
>    $$
>
> 3. Trace the second call. `before` is 5, `total` becomes 10 and `calls`, which kept its value, becomes 2:
>
>    $$
>    b = 10 - 5 + 2 = 7
>    $$
>
> 4. The program prints `hi 6 7 10`. Running `nm` on the executable confirms the regions: `total` is listed with `B`, `calls.0` with `b` and `greeting` with `d`.

Every program in this chapter fits in one file. [Globals, extern, and static](/global-variables-are-one-of-a-kind) takes up the property that matters once a program has several files: linkage, which decides whether two declarations in different files name the same object.
